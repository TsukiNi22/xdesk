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
##  @file input.cpp

File Description:
##  Host: remote keyboard and mouse
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xdesk/host/hub/Host.hpp"
#include <QDateTime>
#include <algorithm>

// Human readable input of the activity feed
static QString mouse_button_name(const std::uint8_t button)
{
    static const char* NAMES[] = {"left", "middle", "right", "back", "forward"};

    return button < 5 ? NAMES[button] : "button " + QString::number(button);
}

void xdesk::host::Host::onInput_(Session* session, const QByteArray& message)
{
    const net::Binary type = static_cast<net::Binary>(static_cast<std::uint8_t>(message[0]));
    const double scale = this->_scales.value(session->id(), 1.0);
    net::ByteReader r(message);
    const bool canControl = session->permissions().control && session->mode() == "control" && this->_injector && (!this->_panelFocused || this->_focusOverride == session->id());

    switch (type) {
        case net::Binary::FrameAck: {
            const std::uint32_t id = r.u32();
            if (r.ok() && this->_stream) QMetaObject::invokeMethod(this->_stream, "ack", Qt::QueuedConnection, Q_ARG(QString, session->id()), Q_ARG(std::uint32_t, id));
            if (r.ok()) this->_lanes.acked(session->id(), id);
            return;
        }
        case net::Binary::TermData: {
            const std::uint8_t id = r.u8();
            const QByteArray data = r.rest();
            for (Terminal& t: this->_terminals)
                if (r.ok() && t.session == session->id() && t.id == id) {this->terminalInput_(t, data); return;}
            return;
        }
        default: break;
    }
    if (!canControl) { // view only, panel focused, or no injector: ignored, a text is never lost silently
        if (type == net::Binary::Text) session->sendJson({{"t", "info"}, {"text", "Your text was not typed: the remote control is off or paused"}});
        return;
    }
    switch (type) {
        case net::Binary::MouseMove: {
            const int x = static_cast<int>(r.u16() / scale);
            const int y = static_cast<int>(r.u16() / scale);
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            if (!r.ok()) return;
            this->_injector->mouseMove(x, y);
            this->_pointer.moved(session->id(), {x, y});
            if (now - this->_lastMoveLog > 250) {this->_lastMoveLog = now; session->setActivity("mouse " + QString::number(x) + "," + QString::number(y));}
            break;
        }
        case net::Binary::MouseButton: {
            const std::uint8_t button = r.u8();
            const bool down = r.u8() != 0;
            if (!r.ok() || button > 4) return;
            this->_injector->mouseButton(static_cast<net::MouseButton>(button), down);
            this->_pointer.button(button, down);
            session->setActivity(mouse_button_name(button) + (down ? " press" : " release"));
            if (down) this->_log.info("input", session->id(), "Click " + mouse_button_name(button));
            break;
        }
        case net::Binary::MouseWheel: {
            const int dx = r.i16();
            const int dy = r.i16();
            if (!r.ok()) return;
            this->_injector->mouseWheel(dx, dy);
            session->setActivity("wheel " + QString::number(dx) + "," + QString::number(dy));
            break;
        }
        case net::Binary::Key: {
            const bool down = r.u8() != 0;
            const QString code = QString::fromLatin1(r.bytes(r.u8()));
            if (!r.ok() || code.isEmpty() || code.size() > 32) return;
            this->_injector->key(code, down);
            session->setActivity("key " + code + (down ? " down" : " up"));
            if (down) this->_log.info("input", session->id(), "Key " + code);
            break;
        }
        case net::Binary::Text: {
            const QString whole = QString::fromUtf8(r.rest());
            const QString text = net::cut_text(whole);
            const qsizetype lost = this->_injector->text(text) + (whole.size() - text.size());
            if (lost > 0) session->sendJson({{"t", "info"}, {"text", QString::number(lost) + " characters of your text could not be typed (not on the keyboard of the computer, or refused by it)"}});
            session->setActivity("text \"" + text.left(40) + "\"");
            this->_log.info("input", session->id(), "Text typed (" + QString::number(text.size()) + " chars)", {{"text", text}});
            break;
        }
        default: break;
    }
}

void xdesk::host::Host::openInjector_(void)
{
    QString error = "";

    if (this->_injector) this->_injector->releaseAll();
    this->_injector = platform::create_input_injector(this->_screen, error);
    if (this->_injector) {this->_inputError = ""; return;}
    if (error != this->_inputError) this->_log.warn("server", "", "Remote control unavailable: " + error);
    this->_inputError = error;
}

void xdesk::host::Host::parkPointer_(const QString& session)
{
    const QPoint at = PointerTrack::parking(this->_screen);

    if (!this->_injector || !this->_screen.isValid() || !this->_pointer.leave(session)) return;
    this->_injector->mouseMove(at.x(), at.y());
}

void xdesk::host::Host::sendInputState_(Session* session) const
{
    // No injector yet while the capture starts (it opens on the first frame): loading, not unavailable
    const bool loading = !this->_injector && this->_stream && this->_captureBackend.isEmpty();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QString error = this->_inputError;

    if (error.isEmpty()) error = this->_captureBackend.startsWith("none") ? "screen capture unavailable: " + this->_captureBackend.mid(6).chopped(1) : QString("no input backend");
    for (Session* s: this->_sessions) {
        if ((session != nullptr && s != session) || s->state() != State::Active) continue;
        // Paused for everyone but the viewer whose request was granted; "wait" = ms left of its own request
        const QString state = this->_injector ? (this->_panelFocused && this->_focusOverride != s->id() ? "paused" : "ready") : (loading ? "loading" : "none");
        const qint64 wait = this->_focusRequest == s->id() ? std::max<qint64>(0, this->_focusDeadline - now) : 0;
        s->sendJson({{"t", "input"}, {"state", state}, {"error", state == "none" ? error : QString()}, {"wait", wait}, {"asked", !this->_focusRequest.isEmpty() && this->_focusRequest != s->id()}, {"canAsk", this->_config.settings().focusRequest}, {"delay", this->_config.settings().focusRequestDelay}});
    }
}
