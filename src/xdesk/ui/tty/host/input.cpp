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
##  Keys and mouse of the host terminal panel
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/tty/host/SettingFields.hpp"
#include "xdesk/ui/tty/host/HostTui.hpp"
#include "xdesk/security/Crypto.hpp"
#include "xdesk/core/Config.hpp"
#include <QJsonDocument>
#include <algorithm>

void xdesk::ui::tty::HostTui::move_(const int delta)
{
    const int sessions = static_cast<int>(this->_host.sessions().size());
    const int devices = static_cast<int>(this->_host.registry().devices().size() + this->_host.registry().addresses().size());
    const int logs = static_cast<int>(this->filteredLogs_().size());

    switch (this->_page) {
        case Page::Overview: this->_endpoint = std::clamp(this->_endpoint + delta, 0, std::max(0, static_cast<int>(this->_host.exposure().endpoints().size()) - 1)); break;
        case Page::Sessions: this->_session = std::clamp(this->_session + delta, 0, std::max(0, sessions - 1)); break;
        case Page::Devices:  this->_device = std::clamp(this->_device + delta, 0, std::max(0, devices - 1)); break;
        case Page::Settings: this->_field = std::clamp(this->_field + delta, 0, static_cast<int>(settings_fields().size()) - 1); break;
        case Page::Logs:
            if (logs == 0) break;
            this->_logRow = std::clamp((this->_logRow < 0 ? logs - 1 : this->_logRow) + delta, 0, logs - 1);
            if (this->_logRow == logs - 1 && delta > 0) this->_logRow = -1; // back to the newest: follow
            break;
    }
}

//----------------------------------------------------------------//
// Input
void xdesk::ui::tty::HostTui::onInput_(const QByteArray& data)
{
    // Focus of the terminal of the panel: the remote input waits while it is used here (not for a panel used over ssh)
    static const bool local = qEnvironmentVariableIsEmpty("SSH_CONNECTION") && qEnvironmentVariableIsEmpty("SSH_TTY");

    for (const QByteArray& key: split_keys(data)) {
        Mouse mouse;
        const QString name = key_name(key);
        if (name == "focus-in" || name == "focus-out") {
            if (local) this->_host.setPanelFocused(name == "focus-in");
            continue;
        }
        if (parse_mouse(key, mouse)) {
            if (mouse.press) this->_host.localPanelInput(); // someone in front of the PC: a control given back by a request waits again
            this->onMouse_(mouse);
        } else {
            this->_host.localPanelInput();
            this->onKey_(name, key);
        }
    }
    this->draw_();
}

void xdesk::ui::tty::HostTui::onMouse_(const Mouse& mouse)
{
    if (mouse.motion) return;
    if (mouse.wheel != 0) {
        if (this->_modal == Modal::Mirror) this->_mirrorScroll = std::max(0, this->_mirrorScroll + mouse.wheel * 3);
        else if (this->_modal == Modal::Text) this->_modalScroll = std::max(0, this->_modalScroll - mouse.wheel * 3);
        else if (this->_modal == Modal::None && this->_approval.isEmpty()) this->move_(-mouse.wheel);
        return;
    }
    if (!mouse.press || mouse.button != 0) return;
    for (qsizetype i = this->_hits.size() - 1; i >= 0; --i) {
        if (!this->_hits[i].area.contains(mouse.col, mouse.row)) continue;
        const std::function<void(void)> action = this->_hits[i].action; // the hits are rebuilt by the action
        action();
        return;
    }
}

void xdesk::ui::tty::HostTui::onKey_(const QString& key, const QByteArray& raw)
{
    // Someone at the door: answered first
    if (!this->_approval.isEmpty()) {
        host::Session* s = this->_host.session(this->_approval);
        if (!s || s->state() != host::State::Pending) this->_approval.clear();
        else if (key == "a") {this->_host.approve(this->_approval, true, false); this->_approval.clear();}
        else if (key == "t" || key == "A") {this->_host.approve(this->_approval, true, true); this->_approval.clear();}
        else if (key == "r" || key == "esc") {this->_host.approve(this->_approval, false); this->_approval.clear();}
        else return;
        // Next one waiting
        for (host::Session* other: this->ordered_())
            if (other->state() == host::State::Pending && this->_approval.isEmpty()) this->_approval = other->id();
        return;
    }

    // Modals
    switch (this->_modal) {
        case Modal::Help:
            this->_modal = Modal::None;
            return;
        case Modal::Text:
            if (key == "esc" || key == "q" || key == "enter") this->_modal = Modal::None;
            else if (key == "up") this->_modalScroll = std::max(0, this->_modalScroll - 1);
            else if (key == "down") this->_modalScroll++;
            else if (key == "pgup") this->_modalScroll = std::max(0, this->_modalScroll - 10);
            else if (key == "pgdn") this->_modalScroll += 10;
            else if (this->_modalTitle.startsWith("QR code") && (key == "tab" || key == "a" || key == "b")) {this->_qrApp = !this->_qrApp; this->showQr_();}
            else if (this->_modalTitle.startsWith("QR code") && key == "c") this->copy_(this->_modalLines.value(this->_modalLines.size() - 1), "Link");
            else if (key == "c") this->copy_(this->_modalLines.join('\n'), "Text");
            return;
        case Modal::Input:
            if (key == "esc") {this->_modal = Modal::None; return;}
            if (key == "enter") {
                const std::function<void(const QString&)> done = this->_inputDone;
                this->_modal = Modal::None;
                if (done) done(this->_input);
                return;
            }
            if (key == "backspace") this->_input.chop(1);
            else if (key == "ctrl+u") this->_input.clear();
            else if (key == "paste") this->_input += QString::fromUtf8(paste_text(raw)).remove('\r').remove('\n');
            else if (key == "space") this->_input += ' ';
            else if (!raw.isEmpty() && static_cast<unsigned char>(raw[0]) >= 0x20 && raw[0] != 0x7f) this->_input += QString::fromUtf8(raw);
            return;
        case Modal::Confirm:
            if (key == "esc" || (this->_confirmWord.isEmpty() && key == "n")) {this->_modal = Modal::None; this->flash_("Cancelled"); return;}
            if (this->_confirmWord.isEmpty() && (key == "y" || key == "enter")) {
                const std::function<void(void)> action = this->_confirmAction;
                this->_modal = Modal::None;
                if (action) action();
                return;
            }
            if (this->_confirmWord.isEmpty()) return;
            if (key == "enter") {
                const std::function<void(void)> action = this->_confirmAction;
                this->_modal = Modal::None;
                if (this->_input.trimmed().compare(this->_confirmWord, Qt::CaseInsensitive) != 0) {this->flash_("Not confirmed: nothing changed", true); return;}
                if (action) action();
                return;
            }
            if (key == "backspace") this->_input.chop(1);
            else if (!raw.isEmpty() && static_cast<unsigned char>(raw[0]) >= 0x20 && raw[0] != 0x7f) this->_input += QString::fromUtf8(raw);
            return;
        case Modal::Mirror: {
            const QStringList keys = this->mirrorsOf_(this->_mirror.section('/', 0, 0));
            const int index = static_cast<int>(keys.indexOf(this->_mirror));
            if (key == "esc" || key == "q") this->_modal = Modal::None;
            else if ((key == "right" || key == "tab") && !keys.isEmpty()) {this->_mirror = keys[(index + 1) % keys.size()]; this->_mirrorScroll = 0;}
            else if ((key == "left" || key == "shift+tab") && !keys.isEmpty()) {this->_mirror = keys[(index - 1 + keys.size()) % keys.size()]; this->_mirrorScroll = 0;}
            else if (key == "up") this->_mirrorScroll++;
            else if (key == "down") this->_mirrorScroll = std::max(0, this->_mirrorScroll - 1);
            else if (key == "pgup") this->_mirrorScroll += 10;
            else if (key == "pgdn") this->_mirrorScroll = std::max(0, this->_mirrorScroll - 10);
            else if (key == "end") this->_mirrorScroll = 0;
            return;
        }
        case Modal::None: break;
    }

    // Everywhere
    if (key == "?" || key == "f1" || key == "h") {this->_modal = Modal::Help; return;}
    if (key == "q" || key == "ctrl+c") {
        this->confirm_(this->_host.sessions().isEmpty() ? "Quit xdesk? (sharing stops)" : "Quit xdesk? Every session is disconnected", "", [this]() {emit this->quit();});
        return;
    }
    if (key.size() == 1 && key[0] >= '1' && key[0] <= '5') {this->_page = static_cast<Page>(key[0].unicode() - '1'); return;}
    if (key == "tab") {this->_page = static_cast<Page>((static_cast<int>(this->_page) + 1) % 5); return;}
    if (key == "shift+tab") {this->_page = static_cast<Page>((static_cast<int>(this->_page) + 4) % 5); return;}
    if (key == "up") {this->move_(-1); return;}
    if (key == "down") {this->move_(1); return;}
    if (key == "pgup") {this->move_(-10); return;}
    if (key == "pgdn") {this->move_(10); return;}
    if (key == "home") {this->move_(-100000); return;}
    if (key == "end") {this->move_(100000); return;}
    if (key == "s") {this->toggleSharing_(); return;}
    if (key == "x" && !this->_tamper.isEmpty()) {this->_tamper.clear(); return;}
    this->pageKey_(key);
}

void xdesk::ui::tty::HostTui::pageKey_(const QString& key)
{
    switch (this->_page) {
        case Page::Overview:
            if (key == "n") {this->_host.rotateCode(); this->flash_("New code");}
            else if (key == "y") {if (this->_host.isSharing()) this->copy_(this->_host.code().display(), "Code");}
            else if (key == "enter") this->showQr_();
            else if (key == "c") {
                const QList<net::Endpoint> endpoints = this->_host.exposure().endpoints();
                if (!endpoints.isEmpty()) this->copy_(endpoints.value(std::clamp(this->_endpoint, 0, std::max(0, static_cast<int>(endpoints.size()) - 1))).url, "Link");
            } else if (key == "e" || key == "right") this->setExposure_(1);
            else if (key == "E" || key == "left") this->setExposure_(-1);
            break;
        case Page::Sessions: {
            host::Session* s = this->currentSession_();
            if (!s) break;
            host::Permissions p = s->permissions();
            const QString id = s->id();
            const QString name = s->name();
            if (key == "v") {p.view = !p.view; this->_host.setPermissions(id, p);}
            else if (key == "c") {p.control = !p.control; this->_host.setPermissions(id, p);}
            else if (key == "t") {p.terminal = !p.terminal; this->_host.setPermissions(id, p);}
            else if (key == "p") {p.clipboard = !p.clipboard; this->_host.setPermissions(id, p);}
            else if (key == "k") this->confirm_("Disconnect " + name + "?", "", [this, id, name]() {this->_host.kick(id); this->flash_("Disconnected " + name);});
            else if (key == "b") this->confirm_("Ban " + name + "? Its device and address are refused until a local unban", "", [this, id, name]() {this->_host.ban(id, "Banned by the host (terminal panel)"); this->flash_("Banned " + name);});
            else if (key == "K") this->confirm_("Disconnect every session?", "", [this]() {this->_host.kickAll("Disconnected by the host"); this->flash_("Everybody disconnected");});
            else if (key == "a" && s->state() == host::State::Pending) this->_approval = id;
            else if (key == "m" || key == "enter") {
                const QStringList keys = this->mirrorsOf_(id);
                if (keys.isEmpty()) {this->flash_("No terminal opened by this session yet", true); break;}
                this->_mirror = keys.first();
                this->_mirrorScroll = 0;
                this->_modal = Modal::Mirror;
            }
            break;
        }
        case Page::Devices: {
            const QList<security::Device>& devices = this->_host.registry().devices();
            const QList<security::AddressBan>& addresses = this->_host.registry().addresses();
            const int index = this->_device;
            if (index < devices.size()) {
                const security::Device d = devices[index];
                if (key == "T" && !this->locked_()) this->confirm_("Trust " + d.name + "? It connects without a code from now on", "", [this, d]() {if (this->_host.setTrusted(d.id, true)) this->flash_("Trusted " + d.name); else this->flash_("Locked", true);});
                else if (key == "U" && !this->locked_()) {(void)this->_host.setTrusted(d.id, false); this->flash_("Untrusted " + d.name);}
                else if (key == "u" && d.banned && !this->locked_()) this->confirm_("Unban " + d.name + "?", XDESK_UNBAN_WORD, [this, d]() {if (this->_host.unban(d.id)) this->flash_("Unbanned " + d.name); else this->flash_("Locked", true);});
                else if (key == "f" && !this->locked_()) this->confirm_(d.banned ? "Forget the banned " + d.name + "? Its ban is lifted too" : "Forget " + d.name + "? It needs a code again", d.banned ? XDESK_UNBAN_WORD : "", [this, d]() {if (this->_host.forget(d.id)) this->flash_("Forgot " + d.name); else this->flash_("Locked", true);});
            } else if (index - devices.size() < addresses.size()) {
                const security::AddressBan a = addresses[index - devices.size()];
                if ((key == "u" || key == "enter") && !this->locked_()) this->confirm_("Unban the address " + a.address + "?", XDESK_UNBAN_WORD, [this, a]() {if (this->_host.unbanAddress(a.address)) this->flash_("Unbanned " + a.address); else this->flash_("Locked", true);});
            }
            break;
        }
        case Page::Logs: {
            const QList<QJsonObject> logs = this->filteredLogs_();
            if (key == "l") {this->_logLevel = (this->_logLevel + 1) % static_cast<int>(LOG_LEVELS.size()); this->_logRow = -1;}
            else if (key == "c") {this->_logCategory = (this->_logCategory + 1) % static_cast<int>(LOG_CATEGORIES.size()); this->_logRow = -1;}
            else if (key == "/") this->ask_("Search the logs (session, address, text)", this->_logSearch, [this](const QString& text) {this->_logSearch = text.trimmed(); this->_logRow = -1;});
            else if (key == "esc") {this->_logLevel = 0; this->_logCategory = 0; this->_logSearch.clear(); this->_logRow = -1;}
            else if (key == "f") this->_logRow = -1;
            else if (key == "enter" && !logs.isEmpty()) {
                const QJsonObject e = logs.value(this->_logRow < 0 ? logs.size() - 1 : this->_logRow);
                this->showText_("Log entry", QString::fromUtf8(QJsonDocument(e).toJson(QJsonDocument::Indented)).split('\n'));
            } else if (key == "o") this->flash_("Log folder: " + core::Config::logDir());
            break;
        }
        case Page::Settings:
            if (key == "left") this->changeField_(-1, false);
            else if (key == "right") this->changeField_(1, false);
            else if (key == "space") this->changeField_(0, false);
            else if (key == "enter") this->changeField_(0, true);
            else if (key == "ctrl+s" || key == "w") this->saveSettings_();
            else if (key == "r") {this->_draft = this->_host.config().settings(); this->flash_("Changes reverted");}
            break;
    }
}
