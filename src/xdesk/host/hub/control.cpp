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
##  @file control.cpp

File Description:
##  Host: control messages of a session and shared clipboard
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xdesk/host/hub/Host.hpp"
#include <QJsonObject>
#include <algorithm>

void xdesk::host::Host::onControl_(Session* session, const QJsonObject& message)
{
    const QString type = message.value("t").toString();
    const Permissions& perms = session->permissions();

    if (type == "quality") {
        const int quality = std::clamp(message.value("quality").toInt(70), 1, 100);
        const double scale = std::clamp(message.value("scale").toDouble(1.0), 0.05, 1.0); // resolution asked by the viewer (1080p of a 4k screen = 0.25, 144p of 1080p = 0.13)
        const int fps = std::clamp(message.value("fps").toInt(30), 1, 60);
        this->_scales[session->id()] = scale;
        if (this->_stream)
            QMetaObject::invokeMethod(this->_stream, "setQuality", Qt::QueuedConnection, Q_ARG(QString, session->id()), Q_ARG(int, quality), Q_ARG(double, scale), Q_ARG(int, fps));
    } else if (type == "pointer_leave") {
        if (perms.control && session->mode() == "control" && !this->_panelFocused) this->parkPointer_(session->id());
    } else if (type == "mode") {
        const QString mode = message.value("mode").toString() == "control" && perms.control ? "control" : "view";
        if (mode != "control" && session->mode() == "control" && this->_injector) {
            this->_injector->releaseAll();
            this->_pointer.released();
            if (!this->_panelFocused) this->parkPointer_(session->id());
        }
        session->setMode(mode);
        this->_log.info("session", session->id(), "Mode " + mode);
        // Input rights given since the capture started (uinput rule): tried again, the viewer shows whether its clicks work (loading while the capture starts)
        if (mode == "control" && !this->_injector && this->_screen.isValid() && !this->_captureBackend.isEmpty()) this->openInjector_();
        if (mode == "control") this->sendInputState_(session);
        this->updateMarker_();
    } else if (type == "focus_request") {
        this->requestFocus_(session);
    } else if (type == "pause") {
        if (this->_stream) QMetaObject::invokeMethod(this->_stream, "setPaused", Qt::QueuedConnection, Q_ARG(QString, session->id()), Q_ARG(bool, message.value("paused").toBool()));
    } else if (type == "view") {
        // Part of the screen the viewer shows (zoomed / scrolled, shares of the screen): only its tiles are sent
        const double x = std::clamp(message.value("x").toDouble(0.0), 0.0, 1.0);
        const double y = std::clamp(message.value("y").toDouble(0.0), 0.0, 1.0);
        const QRectF view(x, y, std::clamp(message.value("w").toDouble(1.0), 0.0, 1.0 - x), std::clamp(message.value("h").toDouble(1.0), 0.0, 1.0 - y));
        if (this->_stream) QMetaObject::invokeMethod(this->_stream, "setView", Qt::QueuedConnection, Q_ARG(QString, session->id()), Q_ARG(QRectF, view));
    } else if (type == "refresh") {
        if (this->_stream) QMetaObject::invokeMethod(this->_stream, "refresh", Qt::QueuedConnection, Q_ARG(QString, session->id()));
    } else if (type == "udp_off") {
        this->_udp.remove(session->id()); // the viewer could not reach the udp port: its video stays on tcp
    } else if (type == "term_open") {
        this->openTerminal_(session, static_cast<std::uint8_t>(message.value("id").toInt()), message.value("cols").toInt(80), message.value("rows").toInt(24));
    } else if (type == "term_resize") {
        for (Terminal& t: this->_terminals)
            if (t.session == session->id() && t.id == message.value("id").toInt()) t.pty->resize(std::clamp(message.value("cols").toInt(80), 2, 1000), std::clamp(message.value("rows").toInt(24), 2, 1000));
    } else if (type == "term_close") {
        this->closeTerminal_(session->id(), static_cast<std::uint8_t>(message.value("id").toInt()));
    } else if (type == "clip") {
        const QString text = message.value("text").toString();
        if (text.size() > XDESK_CLIP_MAX) {session->sendJson({{"t", "info"}, {"text", "Clipboard too big (more than 1048576 characters): not copied"}}); return;}
        if (!perms.clipboard || !this->_clipboard->available() || text.isEmpty() || text == this->_clipboard->text()) return;
        this->_clipboard->setText(text);
        this->sendClipboard_(text, session->id()); // the other viewers get it too
        session->setActivity("clipboard set (" + QString::number(text.size()) + " chars)");
        this->_log.info("input", session->id(), "Clipboard set by the session");
    } else if (type == "clip_sync") {
        if (message.value("on").toBool()) this->_clipSync.insert(session->id());
        else this->_clipSync.remove(session->id());
    } else if (type == "clip_get") {
        const QString text = perms.clipboard ? this->_clipboard->text() : QString();
        if (!perms.clipboard) return;
        if (text.size() > XDESK_CLIP_MAX) {session->sendJson({{"t", "info"}, {"text", "Clipboard of the computer too big (more than 1048576 characters): not copied"}}); return;}
        session->sendJson({{"t", "clip"}, {"text", text}, {"asked", true}});
        session->setActivity("clipboard read (" + QString::number(text.size()) + " chars)");
        this->_log.info("input", session->id(), "Clipboard read by the session");
    }
}

// Copied on this computer (or given by a viewer): every other viewer allowed to and asking for it gets the text
void xdesk::host::Host::sendClipboard_(const QString& text, const QString& except)
{
    for (Session* s: std::as_const(this->_sessions)) {
        if (s->id() == except || s->state() != State::Active || !s->permissions().clipboard || !this->_clipSync.contains(s->id())) continue;
        if (text.size() > XDESK_CLIP_MAX) {s->sendJson({{"t", "info"}, {"text", "Clipboard of the computer too big (more than 1048576 characters): not copied"}}); continue;}
        s->sendJson({{"t", "clip"}, {"text", text}});
        this->_log.info("input", s->id(), "Clipboard sent to the session (" + QString::number(text.size()) + " chars)");
    }
}
