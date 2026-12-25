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
##  @file devices.cpp

File Description:
##  Host: bans, trusted devices and tamper reaction
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xdesk/host/hub/Host.hpp"
#include <QHostAddress>
#include <QJsonArray>
#include <QDateTime>

//----------------------------------------------------------------//
/* DEFINE */
#define TAMPER_INPUT_WINDOW 5000 // ms: keyboard / mouse input this recent = a possible author of an unexplained file change

void xdesk::host::Host::stopSignal(const int sig)
{
    const QStringList busy = this->_guard.busyTerminals();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    bool acting = false;

    for (Session* s: this->_sessions)
        if (s->state() == State::Active && (busy.contains(s->id()) || (s->permissions().control && s->mode() == "control" && now - s->lastInput() < TAMPER_INPUT_WINDOW))) acting = true;
    if (acting) this->onTamper_("", "xdesk stopped by the signal " + QString::number(sig) + " while a remote session was acting");
    else this->_log.info("server", "", "Stopped by the signal " + QString::number(sig) + " (logout, shutdown, local stop): no remote session acting, nobody banned");
}

void xdesk::host::Host::onTamper_(const QString& session, const QString& reason)
{
    QStringList suspects;

    if (!session.isEmpty()) suspects.append(session);
    else {
        // Unknown author: the sessions that could have done it right now (a command running in one of their terminals, keyboard / mouse input in the last seconds)
        const QStringList busy = this->_guard.busyTerminals();
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        for (Session* s: this->_sessions)
            if (s->state() == State::Active && (busy.contains(s->id()) || (s->permissions().control && s->mode() == "control" && now - s->lastInput() < TAMPER_INPUT_WINDOW)))
                suspects.append(s->id());
    }
    if (suspects.isEmpty()) {
        this->_log.warn("tamper", "", "Protected file changed while no remote session was acting (local change: a rebuild, an update): " + reason);
        return;
    }
    this->_log.alert("tamper", session, reason, {{"suspects", QJsonArray::fromStringList(suspects)}});
    for (const QString& id: suspects) {
        emit this->tamperDetected(id, reason);
        if (this->_config.settings().banOnTamper) this->ban(id, "Tampering attempt: " + reason);
        else this->kick(id, "Tampering attempt: " + reason);
    }
    this->_code.rotate();
}

void xdesk::host::Host::ban(const QString& id, const QString& reason)
{
    Session* session = this->_sessions.value(id);
    QStringList same;

    if (!session) return;
    this->_guard.beginTrustedWrite();
    if (!session->deviceId().isEmpty() && this->_registry.find(session->deviceId()).has_value()) this->_registry.ban(session->deviceId(), reason);

    // The other records of this machine (same address and name) lose their trust and are banned too
    if (!QHostAddress(session->address()).isLoopback())
        for (const security::Device& d: this->_registry.devices())
            if (d.id != session->deviceId() && !d.banned && d.address == session->address() && d.name == session->name()) same.append(d.id);
    for (const QString& device: same)
        this->_registry.ban(device, reason + " (same machine)");
    this->banAddress_(session->address(), reason);
    this->_guard.endTrustedWrite();
    this->_log.alert("device", id, "Banned " + session->name() + " (" + session->address() + "): " + reason);
    this->closeTerminals_(id);
    session->kick(reason, true);
}

bool xdesk::host::Host::localActionsLocked(void) const
{
    for (const Session* s: this->_sessions)
        if (s->state() == State::Active && s->permissions().control && s->mode() == "control") return true;
    return !this->_terminals.isEmpty();
}

bool xdesk::host::Host::unban(const QString& deviceId)
{
    const std::optional<security::Device> device = this->_registry.find(deviceId);
    QStringList same;

    if (this->localActionsLocked()) return false;
    this->_registry.unban(deviceId);
    this->_log.info("device", "", "Device unbanned locally: " + deviceId);
    if (!device.has_value() || device->address.isEmpty()) return true;

    // The ban of a device also banned its address and the other records of the machine: lifted with it
    for (const security::Device& d: this->_registry.devices())
        if (d.banned && d.address == device->address && d.name == device->name) same.append(d.id);
    for (const QString& id: same) {
        this->_registry.unban(id);
        this->_log.info("device", "", "Device unbanned locally: " + id + " (same machine)");
    }
    if (this->_registry.addressBan(device->address).has_value()) {
        this->_registry.unbanAddress(device->address);
        this->_refused.remove(device->address);
        this->_log.info("device", "", "Address unbanned locally: " + device->address + " (with its device)");
    }
    return true;
}

bool xdesk::host::Host::unbanAddress(const QString& address)
{
    QStringList banned;

    if (this->localActionsLocked()) return false;
    this->_registry.unbanAddress(address);
    this->_refused.remove(address);
    this->_log.info("device", "", "Address unbanned locally: " + address);
    // The devices banned with this address: lifted with it, else they stay refused after the TLS
    for (const security::Device& d: this->_registry.devices())
        if (d.banned && d.address == address) banned.append(d.id);
    for (const QString& id: banned) {
        this->_registry.unban(id);
        this->_log.info("device", "", "Device unbanned locally: " + id + " (with its address)");
    }
    return true;
}

bool xdesk::host::Host::setTrusted(const QString& deviceId, const bool trusted)
{
    if (this->localActionsLocked()) return false;
    this->_registry.setTrusted(deviceId, trusted);
    this->_log.info("device", "", QString(trusted ? "Device trusted: " : "Device untrusted: ") + deviceId);
    if (!trusted) this->endDeviceSessions_(deviceId, "The host removed the trust of this device");
    return true;
}

bool xdesk::host::Host::forget(const QString& deviceId)
{
    if (this->localActionsLocked()) return false;
    this->_registry.remove(deviceId);
    this->_log.info("device", "", "Device forgotten: " + deviceId);
    this->endDeviceSessions_(deviceId, "The host forgot this device");
    return true;
}
