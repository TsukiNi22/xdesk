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
##  @file Stream.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/host/stream/Stream.hpp"
#include "xdesk/net/Protocol.hpp"
#include "xdesk/host/Bench.hpp"
#include <QDateTime>
#include <QImage>
#include <QHash>
#include <cmath>

//----------------------------------------------------------------//
/* DEFINE */

#define OPEN_DELAY 400 // ms waited after a new client before the capture starts (its pause message comes first)
#define AUTO_MIN_HEIGHT 1080.0 // the automatic resolution never goes under 1080p (native first: the quality goes down, then the frame rate, 1080p last), unless the viewer asked less
#define REFINE_STEP 20 // the still tiles are sent again this much sharper than the asked quality (70 -> 90, at least 90, 95 at most)
#define VIDEO_LINK_SHARE 0.8 // share of the measured bandwidth the video frames are sized for (CBR) once the link is the bottleneck
#define REFINE_SHARE 0.5 // share of the measured bandwidth of a frame interval the sharper passes may use
#define REFINE_MIN_BYTES 8192 // budget of a frame at least (one or two tiles) while the link has room
#define REFINE_START_BYTES 65536 // budget while the bandwidth is not measured yet
#define CHOICE_EVERY 2000 // ms between two looks at the video encoder of a client (from the bench, by its bandwidth)
#define PALETTE_RTT 20.0 // ms of ping from which a viewer is far (its link, not the cpu, is the bottleneck): palette tiles, H.264 for the large moves

xdesk::host::Stream::Stream(QObject* parent)
: QObject(parent)
{
    /* Nothing */
}

xdesk::host::Stream::~Stream()
{
    this->stop();
}

void xdesk::host::Stream::start(void)
{
    // Timers of the stream thread: created here so they belong to it
    this->_timer = new QTimer(this);
    this->_timer->setTimerType(Qt::PreciseTimer);
    QObject::connect(this->_timer, &QTimer::timeout, this, &Stream::tick_);
    this->_idle = new QTimer(this);
    this->_idle->setSingleShot(true);
    QObject::connect(this->_idle, &QTimer::timeout, this, &Stream::closeCapture_);
}

void xdesk::host::Stream::stop(void)
{
    this->_clients.clear();
    if (this->_idle) this->_idle->stop();
    this->closeCapture_();
}

void xdesk::host::Stream::openCapture_(void)
{
    QString error = "";

    if (this->_capture) return;
    this->_capture = platform::create_screen_capture(error);
    if (!this->_capture) {
        emit this->failed(error.isEmpty() ? QString("no screen capture backend on this system") : error);
        return;
    }
    this->_size = this->_capture->size();
    this->_backend = this->_capture->name();
    this->_cursor = {-1, -1};
    this->_shapeSerial = 0;
    emit this->cursorMode(this->_capture->cursorEmbedded());
    if (this->_timer) this->_timer->start(4);
    emit this->ready(this->_size, this->_backend);
}

void xdesk::host::Stream::closeCapture_(void)
{
    if (!this->_capture || !this->_clients.isEmpty()) return;
    if (this->_timer) this->_timer->stop();
    this->_capture->stop();
    this->_capture.reset();
    emit this->closed();
}

void xdesk::host::Stream::addClient(const QString& session, const int quality, const double scale, const int fps, const bool palette, const bool copy, const int codecs)
{
    StreamClient client;

    client.quality = quality;
    client.scale = scale;
    client.fps = fps;
    client.flow.setAutoScale(this->_autoResolution);
    client.palette = palette;
    client.copy = copy;
    client.codecs = codecs;
    client.encoder.setCodecs(codecs, this->_prefer, this->_hardware);
    this->_clients.insert(session, client);
    if (this->_idle) this->_idle->stop();
    if (!this->_capture) QTimer::singleShot(OPEN_DELAY, this, &Stream::openIfWatched_); // a client opening on a terminal pauses at once: no capture for it
    else if (this->_timer && !this->_timer->isActive()) this->_timer->start(4);
}

void xdesk::host::Stream::openIfWatched_(void)
{
    if (this->_capture) return;
    for (const StreamClient& client: this->_clients)
        if (!client.paused) {this->openCapture_(); return;}
}

void xdesk::host::Stream::removeClient(const QString& session)
{
    this->_clients.remove(session);
    if (this->_clients.isEmpty() && this->_idle) this->_idle->start(15000); // a quick reconnect keeps the portal session
}

void xdesk::host::Stream::ack(const QString& session, const std::uint32_t id)
{
    QHash<QString, StreamClient>::iterator it = this->_clients.find(session);

    if (it != this->_clients.end()) it->flow.acked(id, QDateTime::currentMSecsSinceEpoch());
}

void xdesk::host::Stream::setQuality(const QString& session, const int quality, const double scale, const int fps)
{
    QHash<QString, StreamClient>::iterator it = this->_clients.find(session);

    if (it == this->_clients.end()) return;
    it->quality = quality;
    it->scale = scale;
    it->effective = 0.0; // recomputed (and announced) with the next frame
    it->idle = 0; // a higher quality sends the still tiles again
    it->fps = fps;
}

void xdesk::host::Stream::setPaused(const QString& session, const bool paused)
{
    QHash<QString, StreamClient>::iterator it = this->_clients.find(session);

    if (it == this->_clients.end()) return;
    it->paused = paused;
    it->flow.reset(); // the acks of the frames before the pause may never come
    if (!paused) this->openIfWatched_(); // the first look at the screen starts the capture
}

void xdesk::host::Stream::refresh(const QString& session)
{
    QHash<QString, StreamClient>::iterator it = this->_clients.find(session);

    if (it == this->_clients.end()) return;
    it->encoder.reset();
    it->idle = 0;
}

void xdesk::host::Stream::setOrdered(const QString& session, const bool ordered)
{
    QHash<QString, StreamClient>::iterator it = this->_clients.find(session);

    if (it == this->_clients.end() || it->ordered == ordered) return;
    it->ordered = ordered;
    it->settling = ordered;
    if (ordered) return;
    it->encoder.setCopy(false);
    if (it->encoder.orderBound()) it->encoder.reset(); // a frame of another path may overtake a copy / a video frame: everything again (and a key frame), newer than both
    it->idle = 0;
}

void xdesk::host::Stream::setAutoResolution(const bool enabled)
{
    this->_autoResolution = enabled;
    for (StreamClient& client: this->_clients)
        client.flow.setAutoScale(enabled);
}

void xdesk::host::Stream::setView(const QString& session, const QRectF& view)
{
    QHash<QString, StreamClient>::iterator it = this->_clients.find(session);

    if (it == this->_clients.end()) return;
    it->encoder.setView(view);
    it->idle = 0; // the tiles now shown are sent with the next tick
}

void xdesk::host::Stream::setVideoCodec(const QString& prefer, const bool hardware)
{
    this->_prefer = prefer;
    this->_hardware = hardware;
    for (StreamClient& client: this->_clients) {
        client.chosen = "";
        client.chosenMbits = 0.0;
        client.encoder.setCodecs(client.codecs, prefer, hardware);
    }
}

// Who can take a frame now (pacing + frames in flight), and how much the path holds each one back
bool xdesk::host::Stream::pace_(const qint64 now)
{
    bool anyReady = false;

    for (QHash<QString, StreamClient>::iterator it = this->_clients.begin(); it != this->_clients.end(); ++it) {
        StreamClient& client = it.value();
        const bool due = !client.paused && now - client.lastFrame >= 1000 / std::max(1, client.fps);
        client.flow.expire(now); // acks lost: resume
        if (due && client.flow.canSend(client.fps)) anyReady = true;
        else if (due && client.lastTick > 0) client.blocked += std::min<qint64>(now - client.lastTick, 50);
        client.lastTick = now;
        if (client.second == 0) client.second = now;
        if (now - client.second < 1000) continue;
        const double lowered = client.paused ? 0.0 : std::max(0, client.quality - client.flow.ceiling()) / 100.0;
        emit this->pressure(it.key(), std::min(1.0, static_cast<double>(client.blocked) / static_cast<double>(now - client.second) + lowered));
        client.blocked = 0;
        client.second = now;
    }
    return anyReady;
}

// The encoder of the bench that gives this link the most frames, while the link is the bottleneck (its bandwidth is then measured)
void xdesk::host::Stream::chooseEncoder_(StreamClient& client, const int height, const bool linkBound, const qint64 now)
{
    if (this->_prefer != "auto" || client.codecs == 0 || !linkBound || now - client.chosenAt < CHOICE_EVERY) return;
    if (client.flow.queue() < FLOW_QUEUE_LOW && client.flow.ceiling() >= 100) return;
    const double mbits = client.flow.bandwidth() * 8.0 / 1000.0;
    client.chosenAt = now;
    if (mbits > 0.0 && (client.chosenMbits <= 0.0 || std::abs(mbits / client.chosenMbits - 1.0) > 0.3)) {
        const QString name = bench_best_encoder(height, mbits, client.flow.minRtt(), client.codecs);
        client.chosenMbits = mbits;
        if (!name.isEmpty() && name != client.chosen) {
            client.chosen = name;
            client.encoder.setCodecs(client.codecs, name, this->_hardware);
        }
    }
}

// Still tiles sent again sharper, only with the room the link has (no queue): what moves is never held back by them
void xdesk::host::Stream::fitLink_(StreamClient& client, const qint64 interval) const
{
    const bool calm = client.flow.queue() < FLOW_QUEUE_LOW;
    const double bandwidth = client.flow.bandwidth(); // bytes per ms
    const int refine = calm && client.flow.ceiling() >= 100 ? std::min(95, std::max(90, client.quality + REFINE_STEP)) : 0;
    const qsizetype budget = !calm ? 0 : (bandwidth > 0.0 ? std::max<qsizetype>(REFINE_MIN_BYTES, static_cast<qsizetype>(bandwidth * interval * REFINE_SHARE)) : REFINE_START_BYTES);
    client.encoder.setRefine(refine, budget);
    // What the link carries per frame (a larger update is sent lighter at once), and the video sized for the link
    // once it is the bottleneck (CBR at the measured bandwidth, like the rate control of Chrome Remote Desktop)
    const bool bottleneck = client.flow.queue() >= FLOW_QUEUE_LOW || client.flow.ceiling() < 100;
    client.encoder.setLink(bandwidth > 0.0 ? static_cast<qsizetype>(bandwidth * interval) : 0, bottleneck && bandwidth > 0.0 ? static_cast<int>(std::min(2.0e9, bandwidth * 8000.0 * VIDEO_LINK_SHARE)) : 0);
}

// What the encoder of a client may use this frame, from the state of its link
void xdesk::host::Stream::tune_(StreamClient& client, const int height, const qint64 interval, const qint64 now)
{
    // Lossless palette tiles (text, ui) and H.264 for the large moves: far fewer bytes for more cpu, so only while the link is the bottleneck
    const bool linkBound = client.flow.minRtt() > PALETTE_RTT || client.flow.queue() >= FLOW_QUEUE_LOW || client.flow.ceiling() < 100;
    client.encoder.setPalette(client.palette && linkBound);
    // Copy tiles (scroll) and video frames only while the frames keep their order and every frame of the other paths arrived
    if (client.settling && client.flow.queue() == 0) client.settling = false;
    client.encoder.setCopy(client.copy && client.ordered && !client.settling);
    this->chooseEncoder_(client, height, linkBound, now);
    client.encoder.setVideo(client.codecs != 0 && this->_video && linkBound && client.ordered && !client.settling);
    this->fitLink_(client, interval);
}

// One frame for a ready client: its scale, then its own dirty tiles
void xdesk::host::Stream::serve_(const QString& session, StreamClient& client, const QImage& frame, QHash<int, QImage>& scaled, const qint64 now)
{
    const double cap = this->_maxHeight > 0 && frame.height() > this->_maxHeight ? static_cast<double>(this->_maxHeight) / frame.height() : 1.0;
    const double asked = std::min(client.scale, cap);
    const double floor = std::min(1.0, AUTO_MIN_HEIGHT / std::max(1.0, frame.height() * asked)); // the automatic resolution keeps the text readable
    const double effective = asked * std::max(client.flow.scale(), floor); // automatic resolution: lowered while the link cannot follow
    const int key = static_cast<int>(std::lround(effective * 1000));

    const qint64 interval = 1000 / std::max(1, client.fps);
    if (client.paused || !client.flow.canSend(client.fps) || now - client.lastFrame < interval) return;

    // Another size: a complete frame, and the host maps the input with the new scale
    if (std::abs(client.effective - effective) > 0.0005) {
        if (client.effective > 0.0) client.encoder.reset();
        client.effective = effective;
        client.idle = 0;
        emit this->scaled(session, effective);
    }
    if (client.idle == frame.cacheKey() && !client.encoder.pending()) return; // the same capture as the last empty encode: no scaling, no hashing (unless tiles wait to be sent sharper)
    if (!scaled.contains(key))
        scaled.insert(key, key >= 1000 ? frame : frame.scaled(std::max(1, static_cast<int>(frame.width() * effective)), std::max(1, static_cast<int>(frame.height() * effective)), Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    client.lastFrame = now - client.lastFrame < interval * 2 ? client.lastFrame + interval : now; // on the slots of the rate (the 4 ms tick would make 30 fps 27)
    this->tune_(client, static_cast<int>(frame.height() * effective), interval, now);
    const QByteArray message = client.encoder.encode(scaled.value(key), client.flow.quality(client.quality));
    if (client.encoder.videoEncoder() != client.videoName && !client.encoder.videoEncoder().isEmpty()) {
        client.videoName = client.encoder.videoEncoder();
        emit this->encoder(session, client.videoName);
    }
    client.idle = message.isEmpty() && !client.encoder.pending() ? frame.cacheKey() : 0;
    if (message.isEmpty()) return;
    client.flow.sent(client.encoder.lastId(), message.size(), now);
    emit this->frame(session, message);
}

void xdesk::host::Stream::sendCursor_(void)
{
    // Cursor (screen coordinates, scaled by the host per session)
    const QPoint cursor = this->_capture->cursor();
    if (cursor != this->_cursor) {
        this->_cursor = cursor;
        emit this->cursor(cursor);
    }
    QImage shape;
    QPoint hotspot;
    const quint32 serial = this->_capture->cursorShape(shape, hotspot);
    if (serial != 0 && serial != this->_shapeSerial && !shape.isNull()) {
        this->_shapeSerial = serial;
        emit this->cursorShape(shape, hotspot);
    }
}

void xdesk::host::Stream::tick_(void)
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QHash<int, QImage> scaled; // scale (per mille) -> frame
    QImage frame;

    if (!this->_capture || this->_clients.isEmpty()) return;
    if (!this->pace_(now)) return;
    frame = this->_capture->grab();
    if (frame.isNull()) return;

    // Resolution changed: every client gets a complete frame
    if (frame.size() != this->_size) {
        this->_size = frame.size();
        for (StreamClient& client: this->_clients) {
            client.encoder.reset();
            client.idle = 0;
        }
        emit this->resized(this->_size);
    }

    // Encode for every ready client (its own dirty tiles)
    for (QHash<QString, StreamClient>::iterator it = this->_clients.begin(); it != this->_clients.end(); ++it)
        this->serve_(it.key(), it.value(), frame, scaled, now);
    this->sendCursor_();
}
