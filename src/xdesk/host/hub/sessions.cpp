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
##  @file sessions.cpp

File Description:
##  Host: live sessions and their permissions
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xdesk/host/hub/Host.hpp"
#include <QHostAddress>
#include <algorithm>

void xdesk::host::Host::onClosed_(Session* session)
{
    const QString id = session->id();

    if (this->_stream) QMetaObject::invokeMethod(this->_stream, "removeClient", Qt::QueuedConnection, Q_ARG(QString, id));
    if (session->mode() == "control" && this->_injector) {
        this->_injector->releaseAll(!session->kicked()); // a lost link: the text received is still typed whole
        this->_pointer.released();
        if (!this->_panelFocused && this->_pointer.isAt(this->_cursorAt)) this->parkPointer_(id); // never the mouse of the person at the computer
    }
    this->closeTerminals_(id);
    this->_udp.remove(id);
    this->_lanes.remove(id);
    this->_udpViewers.remove(id);
    this->_clipSync.remove(id);
    this->_sessions.remove(id);
    // Its request ends with it (never granted to nobody), the panel keeps the focus
    if (this->_focusRequest == id || this->_focusOverride == id) this->endFocus_(session->name() + " left: the remote control stays paused while the panel has the focus");
    this->_scales.remove(id);
    this->_remember.remove(id);
    this->_pendingProof.remove(id);
    this->_log.info("session", id, "Session closed: " + session->name() + " (" + session->address() + ")", session->describe());
    emit this->sessionRemoved(id);
    session->deleteLater();
    this->updateMarker_();
}

void xdesk::host::Host::kick(const QString& id, const QString& reason)
{
    Session* session = this->_sessions.value(id);

    if (!session) return;
    this->_log.info("session", id, "Kicked: " + reason);
    session->kick(reason);
}

void xdesk::host::Host::kickAll(const QString& reason)
{
    for (Session* session: this->_sessions)
        session->kick(reason);
}

void xdesk::host::Host::endDeviceSessions_(const QString& deviceId, const QString& reason)
{
    if (deviceId.isEmpty()) return;
    // A copy of the list: a socket with nothing left to send closes at once and its session leaves it
    for (Session* session: this->sessions()) {
        if (session->deviceId() != deviceId) continue;
        const QString id = session->id();
        // Nothing left running or sent while the socket closes
        this->closeTerminals_(id);
        if (this->_stream) QMetaObject::invokeMethod(this->_stream, "removeClient", Qt::QueuedConnection, Q_ARG(QString, id));
        this->_udp.remove(id);
        this->_lanes.remove(id);
        this->kick(id, reason);
    }
}

int xdesk::host::Host::foldDevice_(const Session* session, const QString& keep, qint64& since)
{
    const QString kind = net::client_kind_name(session->kind());
    QStringList old;
    int sessions = 0;

    // Behind a relay every client has the loopback address: never the same machine for sure
    if (QHostAddress(session->address()).isLoopback()) return 0;

    // Same machine under another id (a browser keeps one id per site address, a cleared storage): its records are replaced, their trust is not inherited
    for (const security::Device& d: this->_registry.devices()) {
        if (d.id == keep || d.banned || d.address != session->address() || d.name != session->name() || d.kind != kind || d.os != session->os()) continue;
        old.append(d.id);
        sessions += d.sessions;
        since = std::min(since, d.since > 0 ? d.since : since);
    }
    for (const QString& id: old)
        this->_registry.remove(id);
    for (Session* other: this->_sessions)
        if (old.contains(other->deviceId())) other->setDeviceId(keep); // forgotten / banned with the record kept
    if (!old.isEmpty()) this->_log.info("device", session->id(), "Device " + session->name() + " had other records: " + QString::number(old.size()) + " merged (their trust is not kept)");
    return sessions;
}

void xdesk::host::Host::setPermissions(const QString& id, const Permissions& perms)
{
    Session* session = this->_sessions.value(id);
    Permissions p = perms;
    const core::Settings& s = this->_config.settings();

    if (!session) return;
    p.control = p.control && s.allowControl;
    p.terminal = p.terminal && s.allowTerminal;
    p.clipboard = p.clipboard && s.allowClipboard;
    if (!p.control && session->permissions().control && this->_injector) this->_injector->releaseAll();
    if (!p.terminal) this->closeTerminals_(id);
    session->setPermissions(p);
    this->_log.info("session", id, "Rights: view " + QString::number(p.view) + ", control " + QString::number(p.control) + ", terminal " + QString::number(p.terminal) + ", clipboard " + QString::number(p.clipboard));
    this->updateMarker_();
}
