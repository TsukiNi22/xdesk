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
##  @file Host.cpp

File Description:
##  Host: construction, start, stop, settings of the session and theme
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xdesk/security/Crypto.hpp"
#include "xdesk/host/hub/Host.hpp"
#include <QHostAddress>
#include <QJsonObject>
#include <QHostInfo>
#include <algorithm>
#include <QFile>

xdesk::host::Host::Host(core::Config& config, QObject* parent)
: QObject(parent), _config{config}, _log{core::Config::logDir()}, _cert{core::Config::dataDir()}, _registry{core::Config::dataDir()}
{
    QObject::connect(&this->_code, &security::PairingCode::changed, this, [this](const QString&) {
        this->_codeFailures = 0;
        emit this->stateChanged();
    });
    this->_server.setForwarder([this]() {return this->_exposure.isForwarding();});
    QObject::connect(&this->_registry, &security::DeviceRegistry::changed, this, [this]() {
        this->_guard.endTrustedWrite();
        emit this->stateChanged();
    });
    QObject::connect(&this->_guard, &security::IntegrityGuard::tamper, this, &Host::onTamper_);
    this->_focusTimer.setSingleShot(true);
    QObject::connect(&this->_focusTimer, &QTimer::timeout, this, &Host::grantFocus_);
    this->_clipboard = new platform::Clipboard(this);
    QObject::connect(this->_clipboard, &platform::Clipboard::changed, this, [this](const QString& text) {this->sendClipboard_(text);});
    QObject::connect(&this->_exposure, &net::Exposure::changed, this, &Host::stateChanged);
    QObject::connect(&this->_exposure, &net::Exposure::certificateChanged, this, [this]() {
        const QString name = this->_exposure.certificateName();
        QSslConfiguration named = this->tls_();

        // The browsers asking the tailnet name get the tailscale certificate, everybody else the pinned one
        named.setLocalCertificateChain(this->_exposure.certificateChain());
        named.setPrivateKey(this->_exposure.certificateKey());
        this->_server.setNamedCertificate(name, name.isEmpty() ? QSslConfiguration() : named);
        if (!name.isEmpty()) this->_log.info("server", "", "Tailscale certificate for " + name + " (valid until " + this->_exposure.certificateChain().first().expiryDate().toString("yyyy-MM-dd") + "): the browsers can use the name");
    });
    QObject::connect(&this->_server, &net::Server::newSocket, this, &Host::onSocket_);
    QObject::connect(&this->_server, &net::Server::newLane, &this->_lanes, &Lanes::join);
    QObject::connect(&this->_lanes, &Lanes::wanted, this, [this](const QString& id, const int lanes) {
        Session* s = this->_sessions.value(id);
        if (s && s->state() == State::Active) s->sendJson({{"t", "lanes"}, {"n", lanes}});
        if (s) this->_log.info("session", id, "Video on " + QString::number(lanes) + (lanes > 1 ? " sockets" : " socket"));
    });
    QObject::connect(&this->_lanes, &Lanes::frameAcked, this, [this](const QString& id, const std::uint32_t frame) {
        if (this->_stream) QMetaObject::invokeMethod(this->_stream, "ack", Qt::QueuedConnection, Q_ARG(QString, id), Q_ARG(std::uint32_t, frame));
    });
    QObject::connect(&this->_lanes, &Lanes::lost, this, [this](const QString& id) {
        if (this->_stream) QMetaObject::invokeMethod(this->_stream, "refresh", Qt::QueuedConnection, Q_ARG(QString, id)); // its tiles went with the socket
    });
    QObject::connect(&this->_lanes, &Lanes::changed, this, [this](const QString& id) {
        this->orderChanged_(id);
        if (Session* s = this->_sessions.value(id)) emit this->sessionChanged(s);
    });
    QObject::connect(&this->_udp, &UdpServer::acked, this, [this](const QString& id, const std::uint32_t frame) {
        if (this->_stream) QMetaObject::invokeMethod(this->_stream, "ack", Qt::QueuedConnection, Q_ARG(QString, id), Q_ARG(std::uint32_t, frame));
    });
    QObject::connect(&this->_udp, &UdpServer::activeChanged, this, [this](const QString& id, const bool active) {
        Session* s = this->_sessions.value(id);
        if (!s) return;
        this->_lanes.setMax(id, active ? 1 : LANE_MAX); // the udp path has no per connection window
        this->_log.info("session", id, active ? "Video over encrypted UDP" : "Video back on TCP (UDP silent or blocked)");
        emit this->activity(id, active ? "video over encrypted UDP" : "video back on TCP");
        if (!active && this->_stream) QMetaObject::invokeMethod(this->_stream, "refresh", Qt::QueuedConnection, Q_ARG(QString, id)); // the pieces lost with the udp path
        this->orderChanged_(id);
        emit this->sessionChanged(s);
    });
}

xdesk::host::Host::~Host()
{
    if (this->_running) this->stop();
}

void xdesk::host::Host::start(const bool share)
{
    const core::Settings& s = this->_config.settings();
    const QString data = core::Config::dataDir();

    // Identity, devices, code
    this->_cert.load();
    this->_registry.load();
    if (this->_registry.wasTampered())
        this->_log.alert("tamper", "", "devices.json was not written by xdesk: every trusted device was reset (bans kept)");
    this->_code.configure(s.codeLength, s.codeLifetime);

    // Tamper protection (the devices of an unclean stop with control / terminal are banned)
    this->_guard.start({core::Config::executablePath(), this->_config.path(), data + "/devices.json", data + "/registry.key", data + "/cert.pem", data + "/key.pem"},
        {core::Config::configDir(), data}, data + "/running.json");
    for (const QString& entry: this->_guard.previousCrashSessions()) {
        const QString device = entry.section('|', 0, 0);
        const QString address = entry.section('|', 1, 1);
        if (!s.banOnTamper) break;
        this->_guard.beginTrustedWrite();
        if (!device.isEmpty()) this->_registry.ban(device, "xdesk was stopped while this device had control / a terminal");
        if (!address.isEmpty()) this->banAddress_(address, "xdesk was stopped while this address had control / a terminal");
        this->_log.alert("tamper", "", "Unclean stop during a remote session: banned " + entry);
    }
    this->_guard.writeMarker({});
    this->_guard.harden();

    // Server (listens only while sharing)
    this->_server.setFilter([this](const QHostAddress& address) {
        const QString refusal = this->_exposure.refusal(address);
        QString ip = address.toString();
        if (ip.startsWith("::ffff:")) ip = ip.mid(7);

        // Outside the chosen exposure: dropped before TLS, logged once per address
        if (!refusal.isEmpty()) {
            if (!this->_refused.contains(ip)) this->_log.warn("server", "", "Connection from " + ip + " refused: it " + refusal);
            this->_refused.insert(ip);
            return false;
        }
        // Banned address: let in, its hello is answered "banned" with the reason (the viewer shows it instead of an empty response)
        if (this->_registry.addressBan(ip).has_value() && !this->_refused.contains(ip)) {
            this->_log.warn("server", "", "Connection from " + ip + ": the address is banned, the viewer is told so (Devices > banned addresses)");
            this->_refused.insert(ip);
        }
        return true;
    });
    this->_server.setInfo([this]() {
        QFile version(":/android/version.txt");
        return QJsonObject{
            {"name", QHostInfo::localHostName()}, {"version", XDESK_VERSION}, {"pq", true},
            {"apk", version.open(QIODevice::ReadOnly) ? QString::fromUtf8(version.readAll()).trimmed() : QString()},
            {"fingerprint", security::fingerprint_text(this->_cert.fingerprint())}, {"web", this->_config.settings().allowWeb},
        };
    });
    this->_running = true;
    if (share) this->setSharing(true);
}

void xdesk::host::Host::setSharing(const bool share)
{
    const core::Settings& s = this->_config.settings();

    if (!this->_running || share == this->_sharing) return;
    if (!share) {
        this->_sharing = false;
        this->kickAll("The host stopped sharing");
        this->_exposure.stop();
        this->_server.stop();
        this->_udp.stop();
        this->stopStream_();
        this->_refused.clear();
        this->_log.info("server", "", "Sharing stopped");
        emit this->stateChanged();
        return;
    }

    // Server first: a busy port throws before anything else starts
    this->_server.listen(s.bind, s.port, this->tls_());
    this->listenUdp_();
    this->_sharing = true;
    this->_exposure.start(s, this->_server.port(), QHostInfo::localHostName(), security::fingerprint_short(this->_cert.fingerprint()));
    this->startStream_();
    this->_code.rotate(); // a fresh code for each sharing
    this->_log.info("server", "", "Sharing started on " + s.bind + ":" + QString::number(this->_server.port()) + " (" + core::exposure_name(s.exposure) + ", " + security::tls_summary() + ")");
    emit this->stateChanged();
}

void xdesk::host::Host::orderChanged_(const QString& id)
{
    const bool ordered = this->_udp.describe(id).isEmpty() && this->_lanes.describe(id).isEmpty();

    if (this->_stream) QMetaObject::invokeMethod(this->_stream, "setOrdered", Qt::QueuedConnection, Q_ARG(QString, id), Q_ARG(bool, ordered));
}

void xdesk::host::Host::listenUdp_(void)
{
    const core::Settings& s = this->_config.settings();

    this->_udp.stop();
    if (!s.udp) return;
    if (!this->_udp.listen(QHostAddress(s.bind), this->_server.port()))
        this->_log.warn("server", "", "UDP port " + QString::number(this->_server.port()) + " unavailable: the video stays on TCP");
}

QSslConfiguration xdesk::host::Host::tls_(void) const
{
    QSslConfiguration tls = QSslConfiguration::defaultConfiguration();

    tls.setLocalCertificate(this->_cert.certificate());
    tls.setPrivateKey(this->_cert.key());
    security::configure_tls(tls);
    return tls;
}

void xdesk::host::Host::stop(void)
{
    if (!this->_running) return;
    // Closing or restarting, not a refusal: the viewers try again by themselves
    for (Session* session: this->sessions())
        session->kick("The host is closing", false, true);
    this->setSharing(false);
    this->_running = false;
    this->_guard.writeMarker({});
}

bool xdesk::host::Host::applySettings(const core::Settings& settings)
{
    const core::Settings old = this->_config.settings();

    if (this->localActionsLocked()) return false;
    this->_config.settings() = settings;
    this->_guard.beginTrustedWrite();
    this->_config.save();
    this->_guard.endTrustedWrite();
    if (old.codeLength != settings.codeLength || old.codeLifetime != settings.codeLifetime) this->_code.configure(settings.codeLength, settings.codeLifetime);
    if (this->_stream && old.maxHeight != settings.maxHeight)
        QMetaObject::invokeMethod(this->_stream, "setMaxHeight", Qt::QueuedConnection, Q_ARG(int, settings.maxHeight));
    if (this->_stream && old.autoResolution != settings.autoResolution)
        QMetaObject::invokeMethod(this->_stream, "setAutoResolution", Qt::QueuedConnection, Q_ARG(bool, settings.autoResolution));
    if (this->_stream && old.h264 != settings.h264)
        QMetaObject::invokeMethod(this->_stream, "setVideo", Qt::QueuedConnection, Q_ARG(bool, settings.h264));
    if (this->_stream && (old.videoCodec != settings.videoCodec || old.hardwareVideo != settings.hardwareVideo))
        QMetaObject::invokeMethod(this->_stream, "setVideoCodec", Qt::QueuedConnection, Q_ARG(QString, settings.videoCodec), Q_ARG(bool, settings.hardwareVideo));
    if (this->_sharing && (old.port != settings.port || old.bind != settings.bind)) {
        this->_server.stop();
        this->_server.listen(settings.bind, settings.port, this->tls_());
    }
    if (this->_sharing && (old.port != settings.port || old.bind != settings.bind || old.udp != settings.udp)) this->listenUdp_();
    if (this->_sharing && (old.exposure != settings.exposure || old.publicHost != settings.publicHost || old.port != settings.port || old.discovery != settings.discovery)) {
        QStringList outside;

        this->_exposure.start(settings, this->_server.port(), QHostInfo::localHostName(), security::fingerprint_short(this->_cert.fingerprint()));
        this->_refused.clear();

        // The sessions that came through a path the new exposure closes are dropped
        for (Session* s: this->_sessions)
            if (!this->_exposure.refusal(s->peer()).isEmpty()) outside.append(s->id());
        for (const QString& id: outside)
            this->kick(id, "The host closed the way you were connected through (" + core::exposure_name(settings.exposure) + " only now)");
    }
    this->_log.info("settings", "", "Settings changed locally");
    emit this->stateChanged();
    return true;
}

QString xdesk::host::Host::transport(const QString& session) const
{
    const QString udp = this->_udp.describe(session);
    const QString lanes = this->_lanes.describe(session);

    if (!udp.isEmpty()) return udp;
    return lanes.isEmpty() ? QString("tcp") : lanes;
}

void xdesk::host::Host::rotateCode(void)
{
    this->_code.rotate();
    this->_log.info("auth", "", "Code rotated locally");
}

void xdesk::host::Host::updateMarker_(void)
{
    QStringList alive;

    for (const Session* s: this->_sessions) {
        const bool terminal = std::any_of(this->_terminals.cbegin(), this->_terminals.cend(), [&](const Terminal& t) {return t.session == s->id();});
        if (s->state() == State::Active && ((s->permissions().control && s->mode() == "control") || terminal)) alive.append(s->deviceId() + "|" + s->address());
    }
    this->_guard.writeMarker(alive);
}

void xdesk::host::Host::setTheme(const QString& theme)
{
    if (this->_config.settings().theme == theme) return;
    this->_config.settings().theme = theme;
    this->_guard.beginTrustedWrite();
    this->_config.save();
    this->_guard.endTrustedWrite();
}
