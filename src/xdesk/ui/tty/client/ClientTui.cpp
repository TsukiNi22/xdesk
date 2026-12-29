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
##  @file ClientTui.cpp

File Description:
##  Terminal viewer: construction, tabs and remote terminals
\**************************************************************/

// xstyle: ignore-file LU-ANSI (the terminal escapes are the subject of this file)

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/tty/client/ClientTui.hpp"
#include <QDateTime>
#include <algorithm>
#include <iostream>
#include <QImage>

//----------------------------------------------------------------//
/* CLASS */
xdesk::ui::tty::ClientTui::ClientTui(QObject* parent)
: QObject(parent)
{
    QObject::connect(&this->_term, &Terminal::input, this, &ClientTui::onInput_);
    QObject::connect(&this->_term, &Terminal::resized, this, [this](const QSize& size) {
        for (const std::uint8_t id: this->_terminals) {
            if (this->_exited.contains(id)) continue;
            this->_vts.value(id)->resize(size.width(), std::max(2, size.height() - 1));
            this->_client.resizeTerminal(id, size.width(), std::max(2, size.height() - 1));
        }
        this->sendQuality_();
        this->_dirty = true;
    });
    QObject::connect(&this->_frameTimer, &QTimer::timeout, this, [this]() {
        if (this->_dirty || (!this->_note.isEmpty() && QDateTime::currentMSecsSinceEpoch() - this->_noteAt > NOTE_TIME)) this->draw_();
    });
    QObject::connect(&this->_client, &client::Client::frameUpdated, this, [this](const QRect&) {
        if (this->_tab == 0) this->_dirty = true;
        if (this->_picture.isEmpty()) this->sendQuality_(); // first frame: its size is known
    });
    QObject::connect(&this->_client, &client::Client::cursorMoved, this, [this](const QPoint& position, const bool visible) {
        this->_cursor = position;
        this->_cursorVisible = visible;
        if (this->_tab == 0) this->_dirty = true;
    });
    QObject::connect(&this->_client, &client::Client::message, this, [this](const QString& text) {this->note_(text);});
    QObject::connect(&this->_client, &client::Client::latencyChanged, this, [this](const int) {this->_dirty = true;});
    QObject::connect(&this->_client, &client::Client::fingerprintCheck, this, [this](const QString& fingerprint, const bool changed) {
        this->_fingerprint = fingerprint;
        this->_fingerprintChanged = changed;
        this->_typed.clear();
        this->_dirty = true;
    });
    QObject::connect(&this->_client, &client::Client::stateChanged, this, [this](const client::State state) {
        switch (state) {
            case client::State::Connecting:     this->_status = "Connecting (TLS 1.3, post-quantum key exchange)..."; break;
            case client::State::Authenticating: this->_status = this->_client.options().code.isEmpty() ? "Authenticating (trusted device secret)..." : "Authenticating (Argon2id proof of the code)..."; break;
            case client::State::Pending:        this->_status = "Waiting for the person in front of the PC to accept..."; break;
            case client::State::Active:
                this->_view = ClientView::Session;
                this->_fingerprint.clear();
                this->_tab = 0;
                if (!this->_startScreen && this->_client.permissions().value("terminal").toBool()) this->openTerminal_();
                else if (!this->_client.permissions().value("view").toBool()) this->note_("The host gave no right to see the screen: ctrl+] t opens a terminal when allowed");
                this->selectTab_(this->_tab);
                this->sendQuality_();
                break;
            default: break;
        }
        this->_dirty = true;
    });
    // Copied on the host: given to this terminal emulator (OSC 52, kitty / foot / wezterm / alacritty / tmux with set-clipboard)
    QObject::connect(&this->_client, &client::Client::clipboard, this, [this](const QString& text, const bool) {
        if (text.isEmpty() || text.size() > 100000) return;
        this->_term.write("\x1b]52;c;" + text.toUtf8().toBase64() + "\x07");
    });
    QObject::connect(&this->_client, &client::Client::permissionsChanged, this, [this](const QJsonObject& perms) {
        this->_client.setClipboardSync(perms.value("clipboard").toBool());
        if (!perms.value("control").toBool() && this->_control) {this->_control = false; this->note_("The host took the control back");}
        this->_dirty = true;
    });
    QObject::connect(&this->_client, &client::Client::terminalOutput, this, [this](const std::uint8_t id, const QByteArray& data) {
        gui::VtScreen* vt = this->_vts.value(id);
        if (!vt) return;
        vt->feed(data);
        if (this->currentVt_() == vt) this->_dirty = true;
    });
    QObject::connect(&this->_client, &client::Client::terminalClosed, this, [this](const std::uint8_t id, const int code) {
        gui::VtScreen* vt = this->_vts.value(id);
        if (!vt) return;
        this->_exited.insert(id, code);
        vt->feed("\r\n\x1b[2m[remote shell ended (code " + QByteArray::number(code) + "): ctrl+] w closes this tab]\x1b[0m\r\n");
        // The only thing open and nothing else to see: done
        if (this->_terminals.size() == 1 && !this->_client.permissions().value("view").toBool()) {
            this->_client.disconnectFromHost();
            this->finish_("Remote shell ended (code " + QString::number(code) + ")", 0);
            return;
        }
        this->_dirty = true;
    });
    QObject::connect(&this->_client, &client::Client::reconnecting, this, [this](const int seconds) {
        // The session is gone and its terminals with it
        for (gui::VtScreen* vt: this->_vts)
            vt->deleteLater();
        this->_vts.clear();
        this->_terminals.clear();
        this->_exited.clear();
        this->_control = false;
        this->_tab = 0;
        this->_view = ClientView::Status;
        this->_status = "Connection lost: trying again in " + QString::number(seconds) + " s (ctrl+c to give up)";
        this->_dirty = true;
    });
    QObject::connect(&this->_client, &client::Client::closed, this, [this](const QString& reason, const bool banned) {
        const QString text = reason + (banned ? " (banned: only the person in front of the host can unban this device)" : "");
        if (this->_fromConnectPage && !banned) {
            // Back to the connect page with the reason
            for (gui::VtScreen* vt: this->_vts)
                vt->deleteLater();
            this->_vts.clear();
            this->_terminals.clear();
            this->_exited.clear();
            this->_control = false;
            this->_fingerprint.clear();
            this->_error = text;
            this->_view = ClientView::Connect;
            this->_term.setMouse(true);
            this->_dirty = true;
            return;
        }
        this->finish_(text, banned ? 3 : 1);
    });
}

void xdesk::ui::tty::ClientTui::start(const client::Options& options, const bool screen)
{
    this->_options = options;
    this->_startScreen = screen;
    this->_term.enableRaw();
    this->_term.enterAlternate();
    this->_term.setMouse(true);
    this->_frameTimer.start(16);
    if (options.host.isEmpty()) {
        this->_fromConnectPage = true;
        this->_view = ClientView::Connect;
        this->_formPort = QString::number(options.port);
        this->_formCode = options.code;
        this->_formViewOnly = options.viewOnly;
        this->_focus = 1;
        this->loadHosts_();
        this->scan_();
    } else {
        this->_view = ClientView::Status;
        this->_status = "Connecting to " + options.host + ":" + QString::number(options.port) + "...";
        this->_client.connectToHost(options);
    }
    this->draw_();
}

void xdesk::ui::tty::ClientTui::finish_(const QString& reason, const int code)
{
    this->_frameTimer.stop();
    this->_term.restore();
    std::cerr << "xdesk: " << reason.toStdString() << std::endl;
    this->_exitCode = code;
    emit this->quit();
}

void xdesk::ui::tty::ClientTui::note_(const QString& text)
{
    this->_note = text;
    this->_noteAt = QDateTime::currentMSecsSinceEpoch();
    this->_dirty = true;
}

xdesk::ui::gui::VtScreen* xdesk::ui::tty::ClientTui::currentVt_(void) const
{
    if (this->_tab <= 0 || this->_tab > this->_terminals.size()) return nullptr;
    return this->_vts.value(this->_terminals[this->_tab - 1]);
}

//----------------------------------------------------------------//
// Session
void xdesk::ui::tty::ClientTui::openTerminal_(void)
{
    const QSize size = this->_term.size();
    std::uint8_t id = 0;
    gui::VtScreen* vt = nullptr;

    if (!this->_client.permissions().value("terminal").toBool()) {this->note_("The host did not allow terminals for this session"); return;}
    id = this->_client.openTerminal(size.width(), std::max(2, size.height() - 1));
    if (id == 0) return;
    vt = new gui::VtScreen(size.width(), std::max(2, size.height() - 1), this);
    QObject::connect(vt, &gui::VtScreen::reply, this, [this, id](const QByteArray& data) {this->_client.terminalInput(id, data);}); // cursor position / device answers
    QObject::connect(vt, &gui::VtScreen::titleChanged, this, [this]() {this->_dirty = true;});
    this->_vts.insert(id, vt);
    this->_terminals.append(id);
    this->selectTab_(static_cast<int>(this->_terminals.size()));
}

void xdesk::ui::tty::ClientTui::closeTab_(void)
{
    const int index = this->_tab - 1;
    std::uint8_t id = 0;

    if (index < 0 || index >= this->_terminals.size()) return;
    id = this->_terminals.takeAt(index);
    this->_client.closeTerminal(id); // its id is free again (the host ignores the close of an ended one)
    this->_exited.remove(id);
    if (this->_vts.contains(id)) this->_vts.take(id)->deleteLater();
    this->selectTab_(std::min(this->_tab, static_cast<int>(this->_terminals.size())));
}

void xdesk::ui::tty::ClientTui::selectTab_(const int tab)
{
    const bool screen = tab <= 0;

    this->_tab = std::clamp(tab, 0, static_cast<int>(this->_terminals.size()));
    this->_scroll = 0;
    if (this->_paused != (this->_tab != 0)) {
        this->_paused = this->_tab != 0;
        this->_client.setPaused(this->_paused); // no frame behind the terminal bytes
    }
    (void)screen;
    this->_term.invalidate();
    this->_dirty = true;
}

void xdesk::ui::tty::ClientTui::sendQuality_(void)
{
    const QSize term = this->_term.size();
    const QImage& canvas = this->_client.canvas();
    double scale = 1.0;

    if (this->_client.state() != client::State::Active) return;
    // Two pixels per cell are enough: the host sends small frames (its minimum is a quarter)
    if (!canvas.isNull() && canvas.width() > 0 && canvas.height() > 0) {
        const double fitted = std::min(static_cast<double>(term.width()) / canvas.width(), static_cast<double>(std::max(1, term.height() - 1) * 2) / canvas.height());
        scale = std::clamp(fitted * 1.5, 0.25, 1.0); // a bit more for the smooth scaling
    } else scale = 0.5;
    this->_client.setQuality(this->_quality, scale, this->_fps);
}
