/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/11/2026 by @author Tsukini

File Name:
##  @file capture.cpp

File Description:
##  Host: screen capture and stream thread
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xdesk/video/AvCodec.hpp"
#include "xdesk/host/hub/Host.hpp"
#include "xdesk/video/H264.hpp"
#include <QEventLoop>
#include <algorithm>
#include <QBuffer>

void xdesk::host::Host::startStream_(void)
{
    this->_stream = new Stream();
    this->_stream->moveToThread(&this->_streamThread);
    QObject::connect(&this->_streamThread, &QThread::started, this->_stream, &Stream::start, Qt::SingleShotConnection); // a new stream for each sharing
    QObject::connect(&this->_streamThread, &QThread::finished, this->_stream, &QObject::deleteLater, Qt::SingleShotConnection);
    QObject::connect(this->_stream, &Stream::ready, this, [this](const QSize& size, const QString& backend) {
        this->_screen = size;
        this->_captureBackend = backend;
        this->openInjector_();
        this->_log.info("server", "", "Capture " + backend + " " + QString::number(size.width()) + "x" + QString::number(size.height()) + ", input " + this->inputBackend());
        for (Session* s: this->_sessions)
            if (s->state() == State::Active) s->sendJson({{"t", "screen"}, {"w", size.width()}, {"h", size.height()}});
        this->sendInputState_();
        emit this->stateChanged();
    });
    QObject::connect(this->_stream, &Stream::closed, this, [this]() {
        this->_captureBackend = "";
        if (this->_injector) this->_injector->releaseAll();
        this->_injector.reset();
        this->_log.info("server", "", "Capture released (no viewer)");
        emit this->stateChanged();
    });
    QObject::connect(this->_stream, &Stream::failed, this, [this](const QString& error) {
        this->_captureBackend = "none (" + error + ")";
        this->_log.warn("server", "", "Screen capture unavailable: " + error);
        this->sendInputState_();
        emit this->stateChanged();
    });
    QObject::connect(this->_stream, &Stream::frame, this, [this](const QString& id, const QByteArray& message) {
        Session* s = this->_sessions.value(id);
        if (!s || s->state() != State::Active) return;
        if (this->_udp.sendFrame(id, message)) return; // udp when the viewer reached it
        if (this->_lanes.sendFrame(id, message, s->pendingBytes())) s->countFrame(message.size()); // an extra socket less loaded than the main one
        else s->sendBinary(message, true);
    });
    QObject::connect(this->_stream, &Stream::pressure, this, [this](const QString& id, const double pressure) {
        if (this->_udp.describe(id).isEmpty()) this->_lanes.pressure(id, pressure);
    });
    QObject::connect(this->_stream, &Stream::cursor, this, [this](const QPoint& position) {
        this->_cursorAt = position;
        for (Session* s: this->_sessions) {
            const double scale = this->_scales.value(s->id(), 1.0);
            net::ByteWriter w(net::Binary::Cursor, 8);
            if (s->state() != State::Active || !s->permissions().view) continue;
            w.i16(static_cast<std::int16_t>(position.x() * scale)).i16(static_cast<std::int16_t>(position.y() * scale)).u8(position.x() >= 0 ? 1 : 0);
            s->sendBinary(w.data());
        }
    });
    // The cursor drawn by the viewers (its shape once per change): their own mouse moves it, no round trip
    QObject::connect(this->_stream, &Stream::cursorShape, this, [this](const QImage& shape, const QPoint& hotspot) {
        QByteArray png;
        QBuffer buffer(&png);
        if (!buffer.open(QIODevice::WriteOnly) || !shape.save(&buffer, "PNG")) return;
        net::ByteWriter w(net::Binary::CursorShape, static_cast<std::size_t>(png.size()) + 8);
        this->_cursorShape = w.u16(static_cast<std::uint16_t>(std::clamp(hotspot.x(), 0, 0xFFFF))).u16(static_cast<std::uint16_t>(std::clamp(hotspot.y(), 0, 0xFFFF))).bytes(png).data();
        for (Session* s: this->_sessions)
            if (s->state() == State::Active && s->permissions().view) s->sendBinary(this->_cursorShape);
    });
    QObject::connect(this->_stream, &Stream::cursorMode, this, [this](const bool embedded) {
        this->_cursorEmbedded = embedded;
        if (embedded) this->_cursorShape.clear();
        for (Session* s: this->_sessions)
            if (s->state() == State::Active) s->sendJson({{"t", "cursor"}, {"embedded", embedded}});
    });
    QObject::connect(this->_stream, &Stream::resized, this, [this](const QSize& size) {
        this->_screen = size;
        this->openInjector_();
        for (Session* s: this->_sessions)
            if (s->state() == State::Active) s->sendJson({{"t", "screen"}, {"w", size.width()}, {"h", size.height()}});
        this->sendInputState_();
        emit this->stateChanged();
    });
    QObject::connect(this->_stream, &Stream::scaled, this, [this](const QString& id, const double scale) {
        if (this->_sessions.contains(id)) this->_scales[id] = scale;
    });
    QMetaObject::invokeMethod(this->_stream, "setMaxHeight", Qt::QueuedConnection, Q_ARG(int, this->_config.settings().maxHeight));
    QMetaObject::invokeMethod(this->_stream, "setAutoResolution", Qt::QueuedConnection, Q_ARG(bool, this->_config.settings().autoResolution));
    QMetaObject::invokeMethod(this->_stream, "setVideo", Qt::QueuedConnection, Q_ARG(bool, this->_config.settings().h264));
    QMetaObject::invokeMethod(this->_stream, "setVideoCodec", Qt::QueuedConnection, Q_ARG(QString, this->_config.settings().videoCodec), Q_ARG(bool, this->_config.settings().hardwareVideo));
    QObject::connect(this->_stream, &Stream::encoder, this, [this](const QString& id, const QString& name) {
        if (this->_sessions.contains(id)) this->_log.info("session", id, "Video encoder: " + name);
    });
    this->_log.info("server", "", platform::h264_available() ? "H.264 video (cpu) for the far viewers: " + platform::h264_library() : "openh264 missing (" + platform::h264_library() + ")");
    this->_log.info("server", "", platform::av_available() ? "Hardware video (gpu) through " + platform::av_library() : "Hardware video off: " + platform::av_library());
    this->_streamThread.start();
}

void xdesk::host::Host::stopStream_(void)
{
    QEventLoop loop;

    // The capture may wait for the ui thread (Qt grab): keep processing events while the thread stops
    // Forgotten first: a session closing while we wait here must not reach a stream being destroyed
    if (this->_stream) QMetaObject::invokeMethod(this->_stream, &Stream::stop, Qt::QueuedConnection);
    this->_stream = nullptr;
    QObject::connect(&this->_streamThread, &QThread::finished, &loop, &QEventLoop::quit);
    this->_streamThread.quit();
    QTimer::singleShot(3000, &loop, &QEventLoop::quit);
    if (this->_streamThread.isRunning()) loop.exec();
    if (this->_injector) this->_injector->releaseAll();
    this->_injector.reset();
    this->_captureBackend = "";
}
