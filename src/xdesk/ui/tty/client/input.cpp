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
##  Keys and mouse of the terminal viewer
\**************************************************************/

// xstyle: ignore-file LU-ANSI (the terminal escapes are the subject of this file)

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/tty/client/ClientTui.hpp"
#include "xdesk/net/Protocol.hpp"
#include <algorithm>

//----------------------------------------------------------------//
/* DEFINE */
#define PREFIX 0x1d // ctrl+]

//----------------------------------------------------------------//
/* TOOLS */

// Keys of the screen tab -> KeyboardEvent.code
static const QHash<QString, QString> REMOTE_KEYS = {
    {"up", "ArrowUp"}, {"down", "ArrowDown"}, {"right", "ArrowRight"}, {"left", "ArrowLeft"}, {"home", "Home"}, {"end", "End"},
    {"pgup", "PageUp"}, {"pgdn", "PageDown"}, {"del", "Delete"}, {"ins", "Insert"}, {"enter", "Enter"}, {"tab", "Tab"},
    {"backspace", "Backspace"}, {"esc", "Escape"}, {"f1", "F1"}, {"f2", "F2"}, {"f3", "F3"}, {"f4", "F4"}, {"f5", "F5"},
    {"f6", "F6"}, {"f7", "F7"}, {"f8", "F8"}, {"f9", "F9"}, {"f10", "F10"}, {"f11", "F11"}, {"f12", "F12"},
};

//----------------------------------------------------------------//
// Input
void xdesk::ui::tty::ClientTui::onInput_(const QByteArray& data)
{
    for (const QByteArray& key: split_keys(data)) {
        const QString name = key_name(key);
        switch (this->_view) {
            case ClientView::Connect: this->connectKey_(name, key); break;
            case ClientView::Status:  this->statusKey_(name, key); break;
            case ClientView::Session: this->sessionKey_(name, key); break;
        }
    }
    this->_dirty = true;
}

void xdesk::ui::tty::ClientTui::statusKey_(const QString& key, const QByteArray& raw)
{
    Mouse mouse;

    if (parse_mouse(raw, mouse)) {
        if (!mouse.press || mouse.motion || mouse.button != 0 || mouse.wheel != 0) return;
        for (qsizetype i = this->_hits.size() - 1; i >= 0; --i)
            if (this->_hits[i].area.contains(mouse.col, mouse.row)) {const std::function<void(void)> action = this->_hits[i].action; action(); return;}
        return;
    }
    if (!this->_fingerprint.isEmpty()) {
        // First connection: y / n; a changed identity: the word yes typed
        if (!this->_fingerprintChanged && (key == "y" || key == "enter")) {this->_fingerprint.clear(); this->_client.acceptFingerprint(true, true); return;}
        if (key == "n" || key == "esc" || key == "ctrl+c") {this->_fingerprint.clear(); this->_client.acceptFingerprint(false); return;}
        if (this->_fingerprintChanged) {
            if (key == "enter") {
                const bool yes = this->_typed.trimmed().compare("yes", Qt::CaseInsensitive) == 0;
                this->_fingerprint.clear();
                this->_client.acceptFingerprint(yes, true);
            } else if (key == "backspace") this->_typed.chop(1);
            else if (key.size() == 1) this->_typed += key;
        }
        return;
    }
    if (key == "ctrl+c" || key == "esc" || key == "q") {
        this->_client.disconnectFromHost();
        if (!this->_fromConnectPage) {this->finish_("Cancelled", 1); return;}
        // Back to the connect page (the client says nothing of a connection it was asked to drop)
        this->_view = ClientView::Connect;
        this->_term.setMouse(true);
        this->_dirty = true;
    }
}

void xdesk::ui::tty::ClientTui::sessionKey_(const QString& key, const QByteArray& raw)
{
    Mouse mouse;
    gui::VtScreen* vt = this->currentVt_();

    // Mouse: the bottom bar is ours, the rest goes to the screen / the remote program, the wheel scrolls back
    if (parse_mouse(raw, mouse)) {
        if (mouse.row == this->_term.size().height() - 1 || this->_help) {
            if (!mouse.press || mouse.motion || mouse.button != 0 || mouse.wheel != 0) return;
            if (this->_help) {this->_help = false; return;}
            for (qsizetype i = this->_hits.size() - 1; i >= 0; --i)
                if (this->_hits[i].area.contains(mouse.col, mouse.row)) {const std::function<void(void)> action = this->_hits[i].action; action(); return;}
            return;
        }
        if (vt) this->terminalMouse_(mouse, raw);
        else this->screenMouse_(mouse);
        return;
    }

    // Prefix
    if (this->_prefix) {
        this->_prefix = false;
        if (raw.size() == 1 && raw[0] == PREFIX) {
            if (vt) this->_client.terminalInput(this->_terminals[this->_tab - 1], raw);
            return;
        }
        this->prefixKey_(key);
        return;
    }
    if (raw.size() == 1 && raw[0] == PREFIX) {this->_prefix = true; return;}
    if (this->_help) {this->_help = false; return;}

    // Terminal tab: the bytes as the remote program expects them
    if (vt) {
        const std::uint8_t id = this->_terminals[this->_tab - 1];
        QByteArray out = raw;
        if (this->_exited.contains(id)) return;
        if (key == "paste") out = vt->bracketedPaste() ? raw : paste_text(raw);
        else if (vt->appCursor() && raw.size() == 3 && raw.startsWith("\x1b[") && QByteArray("ABCDHF").contains(raw[2])) out = "\x1bO" + raw.mid(2); // application cursor keys
        this->_scroll = 0;
        this->_client.terminalInput(id, out);
        return;
    }
    this->screenKey_(key, raw);
}

void xdesk::ui::tty::ClientTui::prefixKey_(const QString& key)
{
    gui::VtScreen* vt = this->currentVt_();

    if (key == "q") {this->_client.disconnectFromHost(); this->finish_("Disconnected", 0);}
    else if (key == "s" || key == "0") this->selectTab_(0);
    else if (key == "t") this->openTerminal_();
    else if (key == "w") this->closeTab_();
    else if (key == "n" || key == "right" || key == "tab") this->selectTab_((this->_tab + 1) % (static_cast<int>(this->_terminals.size()) + 1));
    else if (key == "p" || key == "left" || key == "shift+tab") this->selectTab_((this->_tab + static_cast<int>(this->_terminals.size())) % (static_cast<int>(this->_terminals.size()) + 1));
    else if (key.size() == 1 && key[0] >= '1' && key[0] <= '9') this->selectTab_(key[0].unicode() - '0');
    else if (key == "?" || key == "h") this->_help = true;
    else if (key == "c") {
        if (this->_client.options().viewOnly) {this->note_("View only (asked when connecting)"); return;}
        if (!this->_control && !this->_client.permissions().value("control").toBool()) {this->note_("The host did not allow the control for this session"); return;}
        this->_control = !this->_control;
        this->_client.requestMode(this->_control ? "control" : "view");
        this->note_(this->_control ? "Control on: keys and mouse go to the remote screen" : "View only");
        if (this->_control && this->_tab != 0) this->selectTab_(0);
    } else if (key == "d") {
        if (!this->_control) {this->note_("Take the control first (ctrl+] c)"); return;}
        for (const QString& code: {"ControlLeft", "AltLeft", "Delete"})
            this->_client.key(code, true);
        for (const QString& code: {"Delete", "AltLeft", "ControlLeft"})
            this->_client.key(code, false);
        this->note_("Ctrl+Alt+Del sent");
    } else if (key == "+" || key == "=") {this->_quality = std::min(95, this->_quality + 10); this->sendQuality_(); this->note_("Quality " + QString::number(this->_quality));}
    else if (key == "-") {this->_quality = std::max(20, this->_quality - 10); this->sendQuality_(); this->note_("Quality " + QString::number(this->_quality));}
    else if (key == "f") {this->_fps = this->_fps >= 30 ? 5 : (this->_fps >= 15 ? 30 : 15); this->sendQuality_(); this->note_(QString::number(this->_fps) + " frames per second");}
    else if (key == "pgup" || key == "[" || key == "up") {if (vt) this->_scroll = std::min(vt->scrollbackSize(), this->_scroll + std::max(1, vt->rows() / 2));}
    else if (key == "pgdn" || key == "]" || key == "down") this->_scroll = std::max(0, this->_scroll - std::max(1, vt ? vt->rows() / 2 : 1));
    else if (key == "r") {this->_client.setQuality(this->_quality, 1.0, this->_fps); this->sendQuality_(); this->note_("Refreshed");}
}

void xdesk::ui::tty::ClientTui::screenKey_(const QString& key, const QByteArray& raw)
{
    if (!this->_control) {
        if (key == "enter" || key == "space") this->note_("View only: ctrl+] c takes the control, ctrl+] ? shows the keys");
        return;
    }
    if (REMOTE_KEYS.contains(key)) {this->_client.key(REMOTE_KEYS.value(key), true); this->_client.key(REMOTE_KEYS.value(key), false); return;}
    if (key.startsWith("ctrl+") && key.size() == 6) {
        const QString letter = "Key" + key.right(1).toUpper();
        this->_client.key("ControlLeft", true);
        this->_client.key(letter, true);
        this->_client.key(letter, false);
        this->_client.key("ControlLeft", false);
        return;
    }
    if (key.startsWith("alt+")) {
        this->_client.key("AltLeft", true);
        this->_client.text(key.mid(4));
        this->_client.key("AltLeft", false);
        return;
    }
    if (key == "paste") {this->_client.text(QString::fromUtf8(paste_text(raw))); return;}
    if (key == "space") {this->_client.text(" "); return;}
    if (!raw.startsWith('\x1b') && !raw.isEmpty()) this->_client.text(QString::fromUtf8(raw));
}

void xdesk::ui::tty::ClientTui::screenMouse_(const Mouse& mouse)
{
    const QSize frame = this->_client.canvas().size();

    if (!this->_control || frame.isEmpty() || this->_picture.isEmpty() || !this->_picture.contains(mouse.col, mouse.row)) return;
    // Cell -> frame pixels (a cell = 2 pixels high in the picture)
    const int x = (mouse.col - this->_picture.left()) * frame.width() / std::max(1, this->_picture.width());
    const int y = (mouse.row - this->_picture.top()) * frame.height() / std::max(1, this->_picture.height());
    this->_client.mouseMove(x, y);
    if (mouse.motion) return;
    if (mouse.wheel != 0) {this->_client.mouseWheel(0, mouse.wheel * 120); return;}
    this->_client.mouseButton(static_cast<net::MouseButton>(mouse.button), mouse.press);
}

void xdesk::ui::tty::ClientTui::terminalMouse_(const Mouse& mouse, const QByteArray& raw)
{
    gui::VtScreen* vt = this->currentVt_();
    const std::uint8_t id = this->_terminals.value(this->_tab - 1);

    if (!vt) return;
    // The remote program reads the mouse: given as it asked (SGR or X10)
    if (vt->mouseMode() > 0 && this->_scroll == 0) {
        if (mouse.motion && vt->mouseMode() < 1002) return;
        if (vt->mouseSgr()) this->_client.terminalInput(id, raw);
        else {
            QByteArray x10 = "\x1b[M";
            x10 += static_cast<char>(32 + (mouse.press || mouse.wheel ? mouse.raw : 3 | (mouse.raw & ~3)));
            x10 += static_cast<char>(33 + std::min(222, mouse.col));
            x10 += static_cast<char>(33 + std::min(222, mouse.row));
            this->_client.terminalInput(id, x10);
        }
        return;
    }
    // Else the wheel scrolls back
    if (mouse.wheel != 0) this->_scroll = std::clamp(this->_scroll + mouse.wheel * 3, 0, vt->scrollbackSize());
}
