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
##  @file HostTui.cpp

File Description:
##  Terminal panel of the host: construction, sharing and dialogs
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/tty/host/SettingFields.hpp"
#include "xdesk/ui/tty/host/HostTui.hpp"
#include "xdesk/security/Crypto.hpp"
#include "xdesk/core/Config.hpp"
#include <QDateTime>
#include <algorithm>
#include <QUrl>

//----------------------------------------------------------------//
/* CLASS */
xdesk::ui::tty::HostTui::HostTui(host::Host& host, QObject* parent)
: QObject(parent), _host{host}
{
    this->_draft = host.config().settings();
    this->_term.enableRaw();
    this->_term.enterAlternate();
    this->_term.setMouse(true);
    QObject::connect(&this->_term, &Terminal::input, this, &HostTui::onInput_);
    QObject::connect(&this->_term, &Terminal::resized, this, &HostTui::draw_);
    QObject::connect(&this->_redraw, &QTimer::timeout, this, &HostTui::draw_);
    QObject::connect(&host, &host::Host::stateChanged, this, &HostTui::draw_);
    QObject::connect(&host, &host::Host::focusRequestChanged, this, &HostTui::draw_);
    QObject::connect(&host, &host::Host::sessionChanged, this, &HostTui::draw_);
    QObject::connect(&host, &host::Host::sessionRemoved, this, [this](const QString& id) {
        for (const QString& key: this->mirrorsOf_(id))
            delete this->_mirrors.take(key);
        if (this->_mirror.startsWith(id + "/")) {this->_mirror.clear(); if (this->_modal == Modal::Mirror) this->_modal = Modal::None;}
        if (this->_approval == id) this->_approval.clear();
        this->draw_();
    });
    QObject::connect(&host, &host::Host::approvalRequested, this, [this](host::Session* s) {
        if (this->_approval.isEmpty()) this->_approval = s->id();
        this->_term.write("\x07"); // bell: someone waits at the door
        this->draw_();
    });
    QObject::connect(&host, &host::Host::activity, this, [this](const QString& session, const QString& line) {
        QStringList& lines = this->_activity[session];
        lines.append(QDateTime::currentDateTime().toString("HH:mm:ss ") + line);
        if (lines.size() > 200) lines.removeFirst();
    });
    QObject::connect(&host, &host::Host::terminalOutput, this, [this](const QString& session, const std::uint8_t id, const QByteArray& data) {
        this->mirror_(session, id)->feed(data);
    });
    QObject::connect(&host, &host::Host::terminalInput, this, [this](const QString& session, const std::uint8_t id, const QByteArray& data) {
        const QString key = session + "/" + QString::number(id);
        for (const char c: data) {
            if (c == '\r' || c == '\n') {
                if (!this->_typed[key].trimmed().isEmpty()) {
                    QStringList& lines = this->_activity[session];
                    lines.append(QDateTime::currentDateTime().toString("HH:mm:ss ") + "terminal " + QString::number(id) + " $ " + QString::fromUtf8(this->_typed[key]));
                    if (lines.size() > 200) lines.removeFirst();
                }
                this->_typed[key].clear();
            } else if (c == 0x7F || c == 0x08) this->_typed[key].chop(1);
            else if (static_cast<unsigned char>(c) >= 0x20) this->_typed[key].append(c);
        }
    });
    QObject::connect(&host, &host::Host::tamperDetected, this, [this](const QString&, const QString& reason) {
        this->_tamper = reason;
        this->_term.write("\x07");
        this->draw_();
    });
    QObject::connect(&host.log(), &core::AuditLog::entry, this, &HostTui::addLog_);
    this->_logs = host.log().recent(500);
    this->_redraw.start(250);
    this->draw_();
}

//----------------------------------------------------------------//
// Model helpers
QList<xdesk::host::Session*> xdesk::ui::tty::HostTui::ordered_(void) const
{
    QList<host::Session*> sessions = this->_host.sessions();

    std::sort(sessions.begin(), sessions.end(), [](const host::Session* a, const host::Session* b) {return a->since() < b->since();});
    return sessions;
}

xdesk::host::Session* xdesk::ui::tty::HostTui::currentSession_(void) const
{
    const QList<host::Session*> sessions = this->ordered_();

    return sessions.isEmpty() ? nullptr : sessions.value(std::clamp(this->_session, 0, static_cast<int>(sessions.size()) - 1));
}

xdesk::ui::gui::VtScreen* xdesk::ui::tty::HostTui::mirror_(const QString& session, const std::uint8_t id)
{
    const QString key = session + "/" + QString::number(id);
    gui::VtScreen* vt = this->_mirrors.value(key);
    const QSize size = this->_term.size();

    if (vt) return vt;
    vt = new gui::VtScreen(std::max(20, size.width() - 4), std::max(5, size.height() - 6), this);
    this->_mirrors.insert(key, vt);
    return vt;
}

QStringList xdesk::ui::tty::HostTui::mirrorsOf_(const QString& session) const
{
    QStringList keys;

    for (QHash<QString, gui::VtScreen*>::const_iterator it = this->_mirrors.cbegin(); it != this->_mirrors.cend(); ++it)
        if (it.key().startsWith(session + "/")) keys.append(it.key());
    std::sort(keys.begin(), keys.end(), [](const QString& a, const QString& b) {return a.section('/', 1).toInt() < b.section('/', 1).toInt();});
    return keys;
}

bool xdesk::ui::tty::HostTui::locked_(void)
{
    if (!this->_host.localActionsLocked()) return false;
    this->flash_("Locked: a remote session controls this PC or has a terminal (stop it first)", true);
    return true;
}

void xdesk::ui::tty::HostTui::flash_(const QString& text, const bool bad)
{
    this->_flash = text;
    this->_flashBad = bad;
    this->_flashAt = QDateTime::currentMSecsSinceEpoch();
}

void xdesk::ui::tty::HostTui::copy_(const QString& text, const QString& what)
{
    this->_term.write(osc52(text));
    this->flash_(what + " copied (clipboard of this terminal, shift + mouse selection works too)");
}

//----------------------------------------------------------------//
// Modals
void xdesk::ui::tty::HostTui::ask_(const QString& title, const QString& initial, const std::function<void(const QString&)>& done)
{
    this->_modal = Modal::Input;
    this->_modalTitle = title;
    this->_input = initial;
    this->_inputDone = done;
}

void xdesk::ui::tty::HostTui::confirm_(const QString& question, const QString& word, const std::function<void(void)>& action)
{
    this->_modal = Modal::Confirm;
    this->_modalTitle = question;
    this->_confirmWord = word;
    this->_input.clear();
    this->_confirmAction = action;
}

void xdesk::ui::tty::HostTui::showText_(const QString& title, const QStringList& lines)
{
    this->_modal = Modal::Text;
    this->_modalTitle = title;
    this->_modalLines = lines;
    this->_modalScroll = 0;
}

void xdesk::ui::tty::HostTui::showQr_(void)
{
    const QList<net::Endpoint> endpoints = this->_host.exposure().endpoints();
    const net::Endpoint e = endpoints.value(std::clamp(this->_endpoint, 0, std::max(0, static_cast<int>(endpoints.size()) - 1)));
    const QUrl url(e.url);
    const QString code = security::normalize_code(this->_host.code().display());
    QString host;
    QString hostPort;
    QString text;
    QStringList lines;

    if (!this->_host.isSharing()) {this->flash_("Start sharing first (s): the QR code holds an address and the code", true); return;}
    if (endpoints.isEmpty()) {this->flash_("No address to share yet (no network for the chosen exposure)", true); return;}
    // The app always gets the numeric address (pinned certificate), the browser the name (trusted certificate)
    host = this->_qrApp && !e.ip.isEmpty() ? e.ip : url.host();
    hostPort = (host.contains(':') ? "[" + host + "]" : host) + ":" + QString::number(url.port(e.port));
    text = this->_qrApp ? "xdesk://" + hostPort + "?fp=" + QString::fromLatin1(this->_host.certificate().fingerprint().toHex()) + "&code=" + code : "https://" + hostPort + "/?code=" + code;
    lines = qr_lines(text, this->_term.caps().unicode);
    lines.append("");
    lines.append(text.section('?', 0, 0) + "  ·  code " + this->_host.code().display());
    lines.append(this->_qrApp ? "xdesk app (Android): the camera opens the app, the identity is pinned" : "Browser: the web client opens with the code filled in");
    lines.append("tab: app / browser link   c: copy the link   esc: close");
    this->showText_(QString("QR code - ") + e.label + (this->_qrApp ? " (app)" : " (browser)"), lines);
    this->_modalLines.append(text); // last line: the link itself (copied with c, not drawn)
}

//----------------------------------------------------------------//
// Actions
void xdesk::ui::tty::HostTui::toggleSharing_(void)
{
    try {
        this->_host.setSharing(!this->_host.isSharing());
        this->flash_(this->_host.isSharing() ? "Sharing on: give the code and an address" : "Sharing off: nobody can connect");
    } catch (const std::exception& e) {
        this->flash_(QString("Sharing could not start: ") + e.what(), true);
    }
}

void xdesk::ui::tty::HostTui::setExposure_(const int delta)
{
    const SettingField& field = settings_fields()[2];
    core::Settings s = this->_host.config().settings();
    int index = 0;

    if (this->locked_()) return;
    for (int i = 0; i < field.choices.size(); ++i)
        if (field.choices[i].second == field.get(s)) index = i;
    index = (index + delta + static_cast<int>(field.choices.size())) % static_cast<int>(field.choices.size());
    field.set(s, field.choices[index].second);
    try {
        if (!this->_host.applySettings(s)) {this->flash_("Locked: settings unchanged", true); return;}
    } catch (const std::exception& e) {
        this->flash_(QString("Exposure not changed: ") + e.what(), true);
        return;
    }
    field.set(this->_draft, field.choices[index].second);
    this->flash_("Open to: " + field.choices[index].first);
}
