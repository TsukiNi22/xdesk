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
##  @file auth.cpp

File Description:
##  Host: new connections, authentication and approval
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xdesk/security/Crypto.hpp"
#include "xdesk/video/AvCodec.hpp"
#include "xdesk/host/hub/Host.hpp"
#include "xdesk/video/H264.hpp"
#include <QHostAddress>
#include <QJsonObject>
#include <QHostInfo>
#include <QDateTime>
#include <algorithm>

xdesk::host::Permissions xdesk::host::Host::defaultPermissions_(const Session* session) const
{
    const core::Settings& s = this->_config.settings();
    Permissions p;

    (void)session;
    p.view = true;
    p.control = s.allowControl && !s.viewOnlyDefault;
    p.terminal = s.allowTerminal;
    p.clipboard = s.allowClipboard && p.control; // a session that only watches never gets what is copied here (passwords)
    return p;
}

void xdesk::host::Host::onSocket_(net::WebSocket* ws, const QString& userAgent)
{
    Session* session = nullptr;
    int alive = 0;
    int unproved = 0;

    for (Session* s: this->_sessions)
        alive += s->state() != State::Closed;
    session = new Session(ws, userAgent, this);
    if (alive >= this->_config.settings().maxSessions) {
        session->deny("Too many sessions on this host");
        session->deleteLater();
        return;
    }
    // Connections of one address that proved nothing yet: a few at once are enough for a person
    for (const Session* s: this->_sessions)
        unproved += s->state() == State::Handshake && s->address() == session->address();
    if (unproved >= XDESK_MAX_UNPROVED) {
        session->deny("Too many connections waiting for their login");
        session->deleteLater();
        return;
    }
    this->_sessions.insert(session->id(), session);
    QObject::connect(session, &Session::hello, this, &Host::onHello_);
    QObject::connect(session, &Session::auth, this, &Host::onAuth_);
    QObject::connect(session, &Session::control, this, &Host::onControl_);
    QObject::connect(session, &Session::input, this, &Host::onInput_);
    QObject::connect(session, &Session::closed, this, &Host::onClosed_);
    QObject::connect(session, &Session::changed, this, &Host::sessionChanged);
    QObject::connect(session, &Session::activity, this, [this](Session* s, const QString& description) {emit this->activity(s->id(), description);});
    this->_log.info("session", session->id(), "Connection from " + session->address(), {{"address", session->address()}, {"userAgent", userAgent}});
    emit this->sessionAdded(session);
}

void xdesk::host::Host::onHello_(Session* session, const QJsonObject& message)
{
    const QString device = message.value("device").toString();
    const std::optional<security::Device> known = this->_registry.find(device);
    const bool web = session->kind() == net::ClientKind::Web || session->kind() == net::ClientKind::Apk;

    QString ip = session->address();
    if (ip.startsWith("::ffff:")) ip = ip.mid(7);
    const std::optional<security::AddressBan> addressBan = this->_registry.addressBan(ip);

    if (addressBan.has_value()) {
        // Told why (and until when), then closed: nothing of the session is processed
        const QString until = addressBan->until > 0 ? " until " + QDateTime::fromMSecsSinceEpoch(addressBan->until).toString("HH:mm") : QString(" until a local unban on the computer");
        this->_log.warn("auth", session->id(), "Banned address tried to connect: " + ip, {{"device", device}});
        session->kick("This address is banned from this host" + until + (addressBan->reason.isEmpty() ? QString() : " (" + addressBan->reason + ")"), true);
        return;
    }
    if (known.has_value() && known->banned) {
        this->_log.warn("auth", session->id(), "Banned device tried to connect: " + known->name, {{"device", device}});
        session->kick("This device is banned from this host" + (known->banReason.isEmpty() ? QString() : " (" + known->banReason + ")"), true);
        return;
    }
    if (web && !this->_config.settings().allowWeb) {session->deny("Web clients are disabled on this host"); return;}
    if (known.has_value()) session->setDeviceId(device);
    if (session->kind() == net::ClientKind::Apk && message.value("udp").toBool()) this->_udpViewers.insert(session->id()); // the app has its own udp socket
    session->sendChallenge(QHostInfo::localHostName(), this->_code.salt(), known.has_value() && known->trusted && !known->secret.isEmpty());
    emit this->sessionChanged(session);
}

void xdesk::host::Host::authFailed_(Session* session, const QString& reason, const bool onCode)
{
    const QString address = session->address();
    const bool shared = QHostAddress(address).isLoopback();
    const bool ban = !shared && this->_config.settings().banOnTamper;
    const int failures = ++this->_authFailures[address];
    const int max = this->_config.settings().maxAuthFailures;

    this->_log.warn("auth", session->id(), "Authentication failed (" + reason + ") from " + address, {{"failures", failures}});
    if (failures >= max) {
        // Nobody banned (shared address, automatic bans off): the code under attack is still dropped
        if (ban) this->banAddress_(address, "Too many failed authentications", 3600);
        if (shared) this->_relayPause = QDateTime::currentMSecsSinceEpoch() + XDESK_RELAY_PAUSE;
        this->_authFailures.remove(address);
        this->_code.rotate();
        this->_log.alert("auth", session->id(), address + (ban ? " banned for 1 h after " : " made ") + QString::number(failures) + " failures"
            + (ban ? QString() : QString(shared ? ": new code (shared address, paused)" : ": new code (automatic bans off)")));
    } else if (onCode && ++this->_codeFailures >= XDESK_CODE_MAX_FAILURES) {
        this->_log.alert("auth", session->id(), "Code tried " + QString::number(this->_codeFailures) + " times: new code");
        this->_code.rotate();
    }
    session->deny(reason);
}

void xdesk::host::Host::onAuth_(Session* session, const QJsonObject& message)
{
    const QString method = message.value("method").toString();
    const core::Approval approval = this->_config.settings().approval;
    const QByteArray transcript = security::auth_transcript(session->serverNonce(), session->clientNonce(), this->_cert.fingerprint(), "client");
    const QByteArray serverTranscript = security::auth_transcript(session->serverNonce(), session->clientNonce(), this->_cert.fingerprint(), "server");
    const QByteArray proof = QByteArray::fromHex(message.value("proof").toString().toLatin1());
    bool trustedDevice = false;

    // A ban may have fallen since the hello (other connections of the address)
    if (this->_registry.addressBan(session->address()).has_value()) {session->kick("This address is banned from this host", true); return;}
    if (method != "device" && QHostAddress(session->address()).isLoopback() && QDateTime::currentMSecsSinceEpoch() < this->_relayPause) {
        session->deny("Too many tries: wait a few seconds");
        return;
    }
    if (method == "code") {
        if (!this->_code.checkPlain(message.value("code").toString())) {this->authFailed_(session, "Wrong or expired code", true); return;}
        this->_code.rotate(); // one time code
    } else if (method == "proof") {
        if (!this->_code.checkProof(transcript, proof)) {this->authFailed_(session, "Wrong or expired code", true); return;}
        this->_pendingProof[session->id()] = QString::fromLatin1(this->_code.serverProof(serverTranscript).toHex());
        this->_code.rotate();
    } else if (method == "device") {
        const std::optional<security::Device> d = this->_registry.find(session->deviceId());
        if (!d.has_value() || !d->trusted || d->secret.isEmpty() || !security::constant_equal(security::hmac_sha256(d->secret, transcript), proof)) {
            this->authFailed_(session, "Unknown or untrusted device: use a code", false);
            return;
        }
        this->_pendingProof[session->id()] = QString::fromLatin1(security::hmac_sha256(d->secret, serverTranscript).toHex());
        trustedDevice = true;
    } else {this->authFailed_(session, "Unknown authentication method", false); return;}
    this->_authFailures.remove(session->address());
    this->_remember[session->id()] = message.value("remember").toBool(false);

    // Trusted again by the local user after a ban erased its key: the code proves it once, its new key is given.
    // Any other code login says nothing about the id it claims: the trust needs the secret of the device
    if (method != "device" && !session->deviceId().isEmpty()) {
        const std::optional<security::Device> d = this->_registry.find(session->deviceId());
        if (d.has_value() && d->trusted && !d->banned && d->rekey && d->secret.isEmpty()) {
            trustedDevice = true;
            this->_remember[session->id()] = true;
        }
    }
    this->_log.info("auth", session->id(), "Authenticated (" + method + ") " + session->name() + " from " + session->address());

    // Local confirmation
    if (approval == core::Approval::Always || (approval == core::Approval::Untrusted && !trustedDevice)) {
        session->setState(State::Pending);
        this->_log.info("auth", session->id(), "Waiting for the local approval");
        emit this->approvalRequested(session);
        QTimer::singleShot(60000, session, [this, session]() {
            if (session->state() == State::Pending) {
                this->_log.info("auth", session->id(), "Approval timeout: refused");
                session->deny("Nobody accepted the connection on the computer within 60 s (try again when someone is in front of it)");
            }
        });
        return;
    }
    this->admit_(session, this->_remember.value(session->id()));
}

void xdesk::host::Host::approve(const QString& id, const bool accepted, const bool trust)
{
    Session* session = this->_sessions.value(id);

    if (!session || session->state() != State::Pending) return;
    if (!accepted) {
        this->_log.info("auth", id, "Refused by the local user");
        session->deny("The person at the computer refused this connection (you may try again: a new code is needed)");
        return;
    }
    this->_log.info("auth", id, trust ? "Accepted and trusted by the local user" : "Accepted by the local user");
    this->admit_(session, trust || this->_remember.value(id));
    if (trust && !session->deviceId().isEmpty()) this->_registry.setTrusted(session->deviceId(), true);
}

void xdesk::host::Host::admit_(Session* session, const bool remember)
{
    const core::Settings& s = this->_config.settings();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    std::optional<security::Device> known = this->_registry.find(session->deviceId());
    security::Device device = known.value_or(security::Device{});
    QJsonObject extra;

    // Device record (every admitted client gets one: bans follow the device)
    if (!known.has_value()) {
        device.id = security::random_id(12);
        device.since = now;
    }
    device.sessions += this->foldDevice_(session, device.id, device.since);
    device.name = session->name();
    device.kind = net::client_kind_name(session->kind());
    device.os = session->os();
    device.address = session->address();
    device.seen = now;
    device.sessions++;
    if (remember && device.secret.isEmpty()) {
        device.secret = security::random_bytes(32);
        device.rekey = false;
        device.trusted = device.trusted || s.approval == core::Approval::Never;
        extra["device"] = QJsonObject{{"id", device.id}, {"secret", QString::fromLatin1(device.secret.toHex())}};
    } else if (!known.has_value()) extra["device"] = QJsonObject{{"id", device.id}};
    (void)this->_registry.upsert(device);
    session->setDeviceId(device.id);

    // Welcome
    extra["host"] = QHostInfo::localHostName();
    extra["screen"] = QJsonObject{{"w", std::max(0, this->_screen.width())}, {"h", std::max(0, this->_screen.height())}}; // 0 x 0 while the capture waits for its first viewer
    extra["capture"] = this->_captureBackend;
    if (this->_pendingProof.contains(session->id())) extra["proof"] = this->_pendingProof.take(session->id());
    if (s.udp && this->_udp.isListening() && (session->kind() == net::ClientKind::Gui || session->kind() == net::ClientKind::Tty || this->_udpViewers.contains(session->id())))
        extra["udp"] = this->_udp.offer(session->id()); // keys inside the authenticated TLS session only
    int codecs = 0;
    if (session->encodings().contains("h264") && (platform::h264_available() || platform::av_available())) codecs |= VIDEO_H264;
    if (session->encodings().contains("hevc") && platform::av_available()) codecs |= VIDEO_HEVC;
    if (session->encodings().contains("av1") && platform::av_available()) codecs |= VIDEO_AV1;
    if (!s.h264) codecs = 0;
    const bool video = codecs != 0;
    if (s.lanes && !video && (session->kind() == net::ClientKind::Web || session->kind() == net::ClientKind::Apk)) // H.264 needs its frames in order: one socket
        extra["lanes"] = this->_lanes.offer(session->id()); // token of its extra sockets, same channel
    extra["cursor"] = QJsonObject{{"embedded", this->_cursorEmbedded}}; // drawn in the frames, or by the viewer
    session->accept(this->defaultPermissions_(session), extra);
    if (!this->_cursorShape.isEmpty() && this->defaultPermissions_(session).view) session->sendBinary(this->_cursorShape);
    this->sendInputState_(session);
    this->_scales[session->id()] = s.scale;
    if (this->_stream)
        QMetaObject::invokeMethod(this->_stream, "addClient", Qt::QueuedConnection, Q_ARG(QString, session->id()), Q_ARG(int, s.quality), Q_ARG(double, s.scale), Q_ARG(int, s.fps), Q_ARG(bool, session->encodings().contains("palette")), Q_ARG(bool, session->encodings().contains("copy")), Q_ARG(int, codecs));
    this->_log.info("session", session->id(), "Session started: " + session->name() + " (" + net::client_kind_name(session->kind()) + ", " + session->address() + ")", session->describe());
    this->updateMarker_();
    emit this->sessionChanged(session);
}
