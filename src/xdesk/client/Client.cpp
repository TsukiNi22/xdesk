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
##  @file Client.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/video/frame/FrameEncoder.hpp"
#include "xdesk/security/Certificate.hpp"
#include "xdesk/host/stream/Compress.hpp"
#include "xdesk/security/Crypto.hpp"
#include "xdesk/client/Client.hpp"
#include "xdesk/core/Config.hpp"
#include <QSslConfiguration>
#include <QJsonDocument>
#include <QImageReader>
#include <QJsonArray>
#include <QHostInfo>
#include <QDateTime>
#include <QSaveFile>
#include <algorithm>
#include <QPainter>
#include <QSysInfo>
#include <QBuffer>
#include <cstring>
#include <QFile>

// known_hosts.json helpers
static QJsonObject read_known_hosts(void)
{
    QFile file(xdesk::client::Client::knownHostsPath());

    if (!file.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

static void write_known_hosts(const QJsonObject& hosts)
{
    QSaveFile file(xdesk::client::Client::knownHostsPath());

    if (!file.open(QIODevice::WriteOnly)) return;
    file.write(QJsonDocument(hosts).toJson(QJsonDocument::Indented));
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    file.commit();
}

xdesk::client::Client::Client(QObject* parent)
: QObject(parent)
{
    QObject::connect(&this->_ping, &QTimer::timeout, this, [this]() {
        if (!this->_ws) return;
        // The host pings too, every second: a long silence is a dead link (sleep, network changed), not an idle screen
        if (this->_state == State::Active && QDateTime::currentMSecsSinceEpoch() - this->_seen > SILENCE_MS && this->_ws->socket()->bytesAvailable() == 0) {this->lost_("The host does not answer"); return;}
        this->_ws->sendText(QString(R"({"t":"ping","ts":%1})").arg(QDateTime::currentMSecsSinceEpoch()));
    });
    this->_retry.setSingleShot(true);
    QObject::connect(&this->_retry, &QTimer::timeout, this, &Client::dial_);
    QObject::connect(&this->_udp, &UdpLink::frame, this, [this](const QByteArray& message) {
        if (this->_state != State::Active || message.isEmpty()) return;
        if (static_cast<std::uint8_t>(message[0]) == static_cast<std::uint8_t>(net::Binary::Video)) this->decodeVideo_(message, true);
        else this->decodeFrame_(message, true);
    });
    QObject::connect(&this->_udp, &UdpLink::gaveUp, this, [this]() {
        if (this->_ws && this->_state == State::Active) this->_ws->sendText(R"({"t":"refresh"})"); // a frame lost for good: a complete one
    });
    QObject::connect(&this->_udp, &UdpLink::activeChanged, this, [this](const bool active) {
        if (!active && this->_ws && this->_state == State::Active) this->_ws->sendText(R"({"t":"udp_off"})"); // blocked / silent: the host sends on tcp
        emit this->message(active ? "Video over encrypted UDP" : "Video over TCP");
    });
}

xdesk::client::Client::~Client()
{
    if (this->_ws) this->_ws->disconnect(this);
}

void xdesk::client::Client::setState_(const State state)
{
    if (state == this->_state) return;
    this->_state = state;
    emit this->stateChanged(state);
}

void xdesk::client::Client::connectToHost(const Options& options)
{
    this->disconnectFromHost();
    this->_options = options;
    if (this->_options.name.isEmpty()) this->_options.name = QHostInfo::localHostName() + " - " + QSysInfo::prettyProductName();
    this->dial_();
}

void xdesk::client::Client::dial_(void)
{
    QSslConfiguration tls = QSslConfiguration::defaultConfiguration();

    this->_openTerminals.clear(); // a new session: terminal 1 first
    security::configure_tls(tls, true); // native to native: post-quantum key exchange only
    tls.setSslOption(QSsl::SslOptionDisableServerNameIndication, true); // no SNI: the pinned certificate, even on the tailnet name (the browsers asking it get the tailscale one)
    this->setState_(State::Connecting);
    this->_ws = net::WebSocket::connectTo(this->_options.host, this->_options.port, "/ws", tls, this);
    QObject::connect(this->_ws, &net::WebSocket::opened, this, &Client::onOpened_);
    QObject::connect(this->_ws, &net::WebSocket::textReceived, this, &Client::onText_);
    QObject::connect(this->_ws, &net::WebSocket::binaryReceived, this, &Client::onBinary_);
    this->_seen = QDateTime::currentMSecsSinceEpoch();
    QObject::connect(this->_ws->socket(), &QSslSocket::readyRead, this, [this]() {this->_seen = QDateTime::currentMSecsSinceEpoch();});
    QObject::connect(this->_ws, &net::WebSocket::failed, this, [this](const QString& error) {this->lost_("Connection failed: " + error);});
    QObject::connect(this->_ws, &net::WebSocket::closed, this, [this]() {this->lost_("Connection closed");});
}

void xdesk::client::Client::lost_(const QString& reason)
{
    const QString key = this->_options.host + ":" + QString::number(this->_options.port);

    if (this->_state == State::Closed) return;
    this->_ping.stop();
    this->_udp.stop();
    // Only a session that was working, and only with the secret of this device: nothing of a code is tried again
    if ((this->_state != State::Active && !this->_retrying) || this->_attempt >= RETRY_MAX || !read_known_hosts().value(key).toObject().contains("secret")) {
        this->_retrying = false;
        this->setState_(State::Closed);
        emit this->closed(reason, false);
        return;
    }
    const int seconds = std::min(1 << std::min(this->_attempt, 4), RETRY_WAIT_MAX);

    ++this->_attempt;
    this->_retrying = true;
    this->_options.code.clear();
    if (this->_ws) {
        this->_ws->disconnect(this);
        this->_ws->socket()->disconnect(this);
        this->_ws->abort();
        this->_ws->deleteLater();
        this->_ws = nullptr;
    }
    this->_openTerminals.clear();
    this->setState_(State::Connecting);
    this->_retry.start(seconds * 1000);
    emit this->reconnecting(seconds);
    emit this->message(reason + ": trying again in " + QString::number(seconds) + " s");
}

void xdesk::client::Client::disconnectFromHost(void)
{
    this->_ping.stop();
    this->_udp.stop();
    this->_retry.stop();
    this->_retrying = false;
    this->_attempt = 0;
    if (!this->_ws) {
        if (this->_state != State::Idle) this->setState_(State::Closed); // waiting for the next try
        return;
    }
    this->_ws->disconnect(this);
    this->_ws->close(1000, "bye");
    this->_ws->deleteLater();
    this->_ws = nullptr;
    this->setState_(State::Closed);
}

void xdesk::client::Client::onOpened_(void)
{
    const QString key = this->_options.host + ":" + QString::number(this->_options.port);
    const QJsonObject known = read_known_hosts().value(key).toObject();

    this->_fingerprint = security::Certificate::fingerprintOf(this->_ws->socket()->peerCertificate());
    if (this->_fingerprint.isEmpty()) {this->disconnectFromHost(); emit this->closed("The host sent no certificate", false); return;}
    if (known.value("fingerprint").toString() == QString::fromLatin1(this->_fingerprint.toHex())) {this->sendHello_(); return;}

    // Trust on first use, or a changed identity (possible man in the middle)
    this->setState_(State::Verifying);
    emit this->fingerprintCheck(security::fingerprint_text(this->_fingerprint), known.contains("fingerprint"));
}

void xdesk::client::Client::acceptFingerprint(const bool accepted, const bool remember)
{
    const QString key = this->_options.host + ":" + QString::number(this->_options.port);
    QJsonObject hosts = read_known_hosts();
    QJsonObject entry = hosts.value(key).toObject();

    if (this->_state != State::Verifying) return;
    if (!accepted) {this->disconnectFromHost(); emit this->closed("Host identity refused", false); return;}
    if (remember) {
        // A new identity: the old device secret belongs to the old host
        if (entry.value("fingerprint").toString() != QString::fromLatin1(this->_fingerprint.toHex())) entry = QJsonObject();
        entry["fingerprint"] = QString::fromLatin1(this->_fingerprint.toHex());
        hosts[key] = entry;
        write_known_hosts(hosts);
    }
    this->sendHello_();
}

void xdesk::client::Client::sendHello_(void)
{
    const QString key = this->_options.host + ":" + QString::number(this->_options.port);
    const QJsonObject known = read_known_hosts().value(key).toObject();

    this->_clientNonce = security::random_bytes(32);
    this->setState_(State::Authenticating);
    this->_ws->sendText(QString::fromUtf8(QJsonDocument(QJsonObject{
        {"t", "hello"}, {"v", XDESK_PROTOCOL_VERSION}, {"kind", net::client_kind_name(this->_options.kind)},
        {"name", this->_options.name}, {"os", QSysInfo::prettyProductName()}, {"device", known.value("device").toString()},
        {"nonce", QString::fromLatin1(this->_clientNonce.toBase64())}, {"enc", encodings_()},
    }).toJson(QJsonDocument::Compact)));
}

void xdesk::client::Client::sendAuth_(void)
{
    const QString key = this->_options.host + ":" + QString::number(this->_options.port);
    const QJsonObject known = read_known_hosts().value(key).toObject();
    const QByteArray serverNonce = QByteArray::fromBase64(this->_challenge.value("nonce").toString().toLatin1());
    const QByteArray transcript = security::auth_transcript(serverNonce, this->_clientNonce, this->_fingerprint, "client");
    const QByteArray serverTranscript = security::auth_transcript(serverNonce, this->_clientNonce, this->_fingerprint, "server");
    const QByteArray secret = QByteArray::fromHex(known.value("secret").toString().toLatin1());
    QJsonObject auth{{"t", "auth"}, {"remember", this->_options.remember}};
    QByteArray authKey;

    if (!this->_options.code.isEmpty()) {
        // Argon2id of the code: a man in the middle cannot brute force it offline (and the proof is bound to the certificate)
        authKey = security::argon2id(security::normalize_code(this->_options.code).toUtf8(), QByteArray::fromBase64(this->_challenge.value("salt").toString().toLatin1()));
        auth["method"] = "proof";
    } else if (this->_challenge.value("known").toBool() && secret.size() == 32) {
        authKey = secret;
        auth["method"] = "device";
    } else {
        this->disconnectFromHost();
        emit this->closed("This device is not trusted by the host: a code is needed", false);
        return;
    }
    auth["proof"] = QString::fromLatin1(security::hmac_sha256(authKey, transcript).toHex());
    this->setProperty("xdesk_expected_proof", security::hmac_sha256(authKey, serverTranscript));
    this->_ws->sendText(QString::fromUtf8(QJsonDocument(auth).toJson(QJsonDocument::Compact)));
}

void xdesk::client::Client::onText_(const QString& text)
{
    const QJsonObject m = QJsonDocument::fromJson(text.toUtf8()).object();
    const QString type = m.value("t").toString();

    if (type == "challenge" && this->_state == State::Authenticating) {
        this->_challenge = m;
        this->_hostName = m.value("host").toString();
        this->sendAuth_();
    } else if (type == "pending") {
        this->setState_(State::Pending);
        emit this->message("Waiting for the host to accept the connection...");
    } else if (type == "welcome") {
        this->_ws->setMaxText(XDESK_MAX_TEXT);
        const QByteArray expected = this->property("xdesk_expected_proof").toByteArray();
        const QString key = this->_options.host + ":" + QString::number(this->_options.port);
        QJsonObject hosts = read_known_hosts();
        QJsonObject entry = hosts.value(key).toObject();

        // Mutual authentication: the host proves it knows the code / the device secret
        if (!security::constant_equal(QByteArray::fromHex(m.value("proof").toString().toLatin1()), expected)) {
            this->disconnectFromHost();
            emit this->closed("The host could not prove it knows the code: connection refused (possible man in the middle)", false);
            return;
        }
        if (m.contains("device")) {
            const QJsonObject device = m.value("device").toObject();
            entry["fingerprint"] = QString::fromLatin1(this->_fingerprint.toHex());
            entry["device"] = device.value("id").toString();
            if (device.contains("secret")) entry["secret"] = device.value("secret").toString();
        }
        entry["name"] = m.value("host").toString();
        entry["last"] = QDateTime::currentMSecsSinceEpoch();
        hosts[key] = entry;
        write_known_hosts(hosts);
        this->_sessionId = m.value("session").toString();
        this->_perms = m.value("perms").toObject();
        this->_hostScreen = QSize(m.value("screen").toObject().value("w").toInt(), m.value("screen").toObject().value("h").toInt());
        emit this->cursorMode(!m.contains("cursor") || m.value("cursor").toObject().value("embedded").toBool(true)); // old hosts: in the frames
        this->_retrying = false;
        this->_attempt = 0;
        this->_seen = QDateTime::currentMSecsSinceEpoch();
        this->setState_(State::Active);
        this->_ping.start(1000);
        if (m.contains("udp")) (void)this->_udp.start(this->_ws->peerAddress(), m.value("udp").toObject()); // tcp until the host answers there
        this->requestMode(!this->_options.viewOnly && this->_perms.value("control").toBool() ? "control" : "view");
        emit this->permissionsChanged(this->_perms);
    } else if (type == "denied") {
        this->setState_(State::Closed);
        emit this->closed(m.value("reason").toString("Refused"), false);
    } else if (type == "bye") {
        if (m.value("again").toBool()) {this->lost_(m.value("reason").toString("Disconnected")); return;}
        this->setState_(State::Closed);
        emit this->closed(m.value("reason").toString("Disconnected"), m.value("banned").toBool());
    } else if (type == "perms") {
        this->_perms = m.value("perms").toObject();
        emit this->permissionsChanged(this->_perms);
    } else if (type == "ping") {
        this->_ws->sendText(QString(R"({"t":"pong","ts":%1})").arg(m.value("ts").toInteger()));
    } else if (type == "pong") {
        this->_latency = static_cast<int>(QDateTime::currentMSecsSinceEpoch() - m.value("ts").toInteger());
        this->_udp.setRtt(this->_latency);
        emit this->latencyChanged(this->_latency);
    } else if (type == "term_exit") {
        emit this->terminalClosed(static_cast<std::uint8_t>(m.value("id").toInt()), m.value("code").toInt());
    } else if (type == "clip") emit this->clipboard(m.value("text").toString(), m.value("asked").toBool());
    else if (type == "cursor") emit this->cursorMode(m.value("embedded").toBool(true));
    else if (type == "info") emit this->message(m.value("text").toString());
    else if (type == "screen") {
        this->_hostScreen = QSize(m.value("w").toInt(), m.value("h").toInt());
        emit this->hostScreenChanged(this->_hostScreen);
    }
}

void xdesk::client::Client::onBinary_(const QByteArray& data)
{
    const net::Binary type = static_cast<net::Binary>(static_cast<std::uint8_t>(data[0]));
    net::ByteReader r(data);

    if (this->_state != State::Active) return;
    switch (type) {
        case net::Binary::Frame: this->decodeFrame_(data); break;
        case net::Binary::Video: this->decodeVideo_(data); break;
        case net::Binary::Cursor: {
            const int x = r.i16();
            const int y = r.i16();
            const bool visible = r.u8() != 0;
            if (r.ok()) emit this->cursorMoved(QPoint(x, y), visible);
            break;
        }
        case net::Binary::CursorShape: {
            const int x = r.u16();
            const int y = r.u16();
            QByteArray png = r.rest();
            QBuffer buffer(&png);
            QImageReader reader(&buffer, "PNG");
            // The size from the header first: a huge picture is never decoded
            if (!r.ok() || !buffer.open(QIODevice::ReadOnly) || !reader.canRead() || reader.size().width() > 512 || reader.size().height() > 512) break;
            const QImage shape = reader.read();
            if (!shape.isNull()) emit this->cursorShape(shape, QPoint(x, y));
            break;
        }
        case net::Binary::TermData: {
            const std::uint8_t id = r.u8();
            if (r.ok()) emit this->terminalOutput(id, r.rest());
            break;
        }
        case net::Binary::TermPacked: {
            const std::uint8_t id = r.u8();
            const std::uint32_t size = r.u32();
            const QByteArray out = r.ok() && size <= (16U << 20) ? host::decompress_with("zlib", r.rest(), static_cast<int>(size)) : QByteArray();
            if (!out.isEmpty()) emit this->terminalOutput(id, out);
            break;
        }
        default: break;
    }
}

void xdesk::client::Client::fitCanvas_(const int width, const int height)
{
    const QImage old = this->_canvas;

    // The picture of the old size scaled into the new one (no black while the tiles of the new size come)
    this->_canvas = QImage(width, height, QImage::Format_RGB32);
    this->_canvas.fill(Qt::black);
    if (!old.isNull() && old.width() > 16 && old.height() > 9) {
        QPainter painter(&this->_canvas);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawImage(this->_canvas.rect(), old);
    }
    this->_tileColumns = (width + XDESK_TILE_SIZE - 1) / XDESK_TILE_SIZE;
    this->_tiles = QVector<std::uint32_t>(this->_tileColumns * ((height + XDESK_TILE_SIZE - 1) / XDESK_TILE_SIZE), 0);
}

// What this viewer decodes: palette and copy tiles, the video codecs of openh264 / libavcodec
QJsonArray xdesk::client::Client::encodings_(void)
{
    QJsonArray enc = {"palette", "copy", "zlib"};

    if (platform::h264_available() || platform::av_decodes(platform::VideoCodec::H264)) enc.append("h264");
    if (platform::av_decodes(platform::VideoCodec::Hevc)) enc.append("hevc");
    if (platform::av_decodes(platform::VideoCodec::Av1)) enc.append("av1");
    return enc;
}

void xdesk::client::Client::decodeVideo_(const QByteArray& data, const bool udp)
{
    net::ByteReader r(data);
    const std::uint32_t id = r.u32();
    const int width = r.u16();
    const int height = r.u16();
    const std::uint8_t flags = r.u8();
    const bool key = (flags & 1) != 0;
    const platform::VideoCodec codec = static_cast<platform::VideoCodec>((flags >> 1) & 3);
    const QByteArray unit = r.rest();

    if (!r.ok() || width == 0 || height == 0) return;
    if (!udp) {
        net::ByteWriter ack(net::Binary::FrameAck, 5);
        this->_ws->sendBinary(ack.u32(id).data());
    }

    // After a broken frame only a key frame can be decoded
    if (key) this->_videoBroken = false;
    if (this->_videoBroken) return;
    const bool openh264 = codec == platform::VideoCodec::H264 && platform::h264_available();
    const QImage image = openh264 ? this->_video.decode(unit, width, height) : this->_avVideo.decode(unit, codec, width, height);
    if (image.isNull() || image.size() != QSize(width, height)) {
        this->_videoBroken = true;
        this->_video.reset();
        this->_avVideo.reset();
        if (this->_ws) this->_ws->sendText(R"({"t":"refresh"})"); // a complete frame and a key frame
        return;
    }
    if (this->_canvas.size() != image.size()) this->fitCanvas_(width, height);
    this->_canvas = image;
    std::fill(this->_tiles.begin(), this->_tiles.end(), id); // the whole screen comes from this frame (ordered path)
    emit this->frameUpdated(this->_canvas.rect());
}

QList<QRect> xdesk::client::Client::newerAreas_(const std::uint32_t id, const QRect& area)
{
    const QRect r = area.intersected(this->_canvas.rect());
    QList<QRect> kept;

    for (int y = r.top() / XDESK_TILE_SIZE * XDESK_TILE_SIZE; y <= r.bottom(); y += XDESK_TILE_SIZE)
        for (int x = r.left() / XDESK_TILE_SIZE * XDESK_TILE_SIZE; x <= r.right(); x += XDESK_TILE_SIZE) {
            std::uint32_t& from = this->_tiles[(y / XDESK_TILE_SIZE) * this->_tileColumns + x / XDESK_TILE_SIZE];
            if (from != 0 && static_cast<std::int32_t>(id - from) < 0) continue;
            from = id;
            kept.append(QRect(x, y, XDESK_TILE_SIZE, XDESK_TILE_SIZE).intersected(r));
        }
    return kept;
}

void xdesk::client::Client::pasteCopies_(const std::uint32_t id, QList<QPair<QRect, QImage>>& copies)
{
    for (const QPair<QRect, QImage>& copy: copies)
        for (const QRect& area: this->newerAreas_(id, copy.first))
            for (int y = area.top(); y <= area.bottom(); ++y)
                std::memcpy(this->_canvas.scanLine(y) + static_cast<qsizetype>(area.left()) * 4, copy.second.constScanLine(y - copy.first.top()) + static_cast<qsizetype>(area.left() - copy.first.left()) * 4, static_cast<std::size_t>(area.width()) * 4);
    copies.clear();
}

bool xdesk::client::Client::readCopyTile_(net::ByteReader& r, const QRect& tile, QList<QPair<QRect, QImage>>& copies) const
{
    const int sx = r.u16();
    const int sy = r.u16();
    const QRect source(sx, sy, tile.width(), tile.height());
    const QRect bounds = this->_canvas.rect();

    if (!r.ok() || !bounds.contains(source) || !bounds.contains(tile)) return false;
    copies.append({tile, this->_canvas.copy(source)});
    return true;
}

// Lossless palette tile: colors, then one index per pixel (zlib)
bool xdesk::client::Client::drawPaletteTile_(net::ByteReader& r, const std::uint32_t id, const QRect& tile)
{
    const int colors = r.u8();
    QRgb palette[256] = {};

    for (int c = 0; c < colors; ++c) {
        const int red = r.u8();
        const int green = r.u8();
        const int blue = r.u8();
        palette[c] = qRgb(red, green, blue);
    }
    const QByteArray packed = r.bytes(static_cast<qsizetype>(r.u32()));
    const qsizetype pixels = static_cast<qsizetype>(tile.width()) * tile.height();
    QByteArray sized(4, Qt::Uninitialized);
    sized[0] = static_cast<char>((pixels >> 24) & 0xFF);
    sized[1] = static_cast<char>((pixels >> 16) & 0xFF);
    sized[2] = static_cast<char>((pixels >> 8) & 0xFF);
    sized[3] = static_cast<char>(pixels & 0xFF);
    const QByteArray indices = qUncompress(sized + packed);
    if (indices.size() != pixels || !r.ok()) return false;
    for (const QRect& area: this->newerAreas_(id, tile))
        for (int y = area.top(); y <= area.bottom(); ++y) {
            QRgb* line = reinterpret_cast<QRgb*>(this->_canvas.scanLine(y));
            const uchar* source = reinterpret_cast<const uchar*>(indices.constData()) + static_cast<qsizetype>(y - tile.top()) * tile.width() + (area.left() - tile.left());
            for (int x = 0; x < area.width(); ++x)
                line[area.left() + x] = palette[source[x]];
        }
    return true;
}

void xdesk::client::Client::drawSolidTile_(net::ByteReader& r, const std::uint32_t id, const QRect& tile)
{
    const int red = r.u8();
    const int green = r.u8();
    const int blue = r.u8();
    const QRgb color = qRgb(red, green, blue);

    for (const QRect& area: this->newerAreas_(id, tile))
        for (int y = area.top(); y <= area.bottom(); ++y)
            std::fill_n(reinterpret_cast<QRgb*>(this->_canvas.scanLine(y)) + area.left(), area.width(), color);
}

// Solid tiles at once, the jpeg ones queued to be decoded in parallel (the tiles of a frame never overlap)
void xdesk::client::Client::drawTiles_(net::ByteReader& r, const std::uint32_t id, const int count, QList<QPair<QRect, QByteArray>>& jpegs, QList<QList<QRect>>& keep, QRect& dirty)
{
    // Copy tiles (scroll, first of the frame): their pixels taken before any tile of this frame is drawn
    QList<QPair<QRect, QImage>> copies; // destination, its pixels

    for (int i = 0; i < count && r.ok(); ++i) {
        const QRect tile(r.u16(), r.u16(), r.u16(), r.u16());
        const std::uint8_t encoding = r.u8();
        if (encoding == static_cast<std::uint8_t>(net::TileEncoding::Copy)) {
            if (!this->readCopyTile_(r, tile, copies)) break; // a broken tile: the frame stops here
            dirty = dirty.united(tile);
            continue;
        }
        this->pasteCopies_(id, copies);
        if (encoding == static_cast<std::uint8_t>(net::TileEncoding::Jpeg)) {
            jpegs.append({tile, r.bytes(static_cast<qsizetype>(r.u32()))});
            keep.append(this->newerAreas_(id, tile));
        } else if (encoding == static_cast<std::uint8_t>(net::TileEncoding::Palette)) {
            if (!this->drawPaletteTile_(r, id, tile)) break; // a broken tile: the frame stops here
        } else if (encoding == static_cast<std::uint8_t>(net::TileEncoding::Solid)) this->drawSolidTile_(r, id, tile);
        else break;
        dirty = dirty.united(tile);
    }
    this->pasteCopies_(id, copies);
}

void xdesk::client::Client::drawJpegs_(const QList<QPair<QRect, QByteArray>>& jpegs, const QList<QList<QRect>>& keep)
{
    uchar* bits = this->_canvas.bits(); // detached here, before the threads write their own rectangles
    const qsizetype stride = this->_canvas.bytesPerLine();

    platform::parallel_for(static_cast<int>(jpegs.size()), [&jpegs, &keep, bits, stride](const int i) {
        const QImage image = keep[i].isEmpty() ? QImage() : platform::FrameEncoder::decodeJpeg(jpegs[i].second);
        const QPoint origin = jpegs[i].first.topLeft();
        if (image.isNull()) return;
        for (const QRect& tile: keep[i]) {
            const QRect area = tile.intersected(QRect(origin, image.size()));
            for (int y = 0; y < area.height(); ++y)
                std::memcpy(bits + (area.top() + y) * stride + area.left() * 4, image.constScanLine(area.top() - origin.y() + y) + (area.left() - origin.x()) * 4, static_cast<std::size_t>(area.width()) * 4);
        }
    });
}

void xdesk::client::Client::decodeFrame_(const QByteArray& data, const bool udp)
{
    net::ByteReader r(data);
    const std::uint32_t id = r.u32();
    const int width = r.u16();
    const int height = r.u16();
    const int count = r.u16();
    QList<QPair<QRect, QByteArray>> jpegs;
    QList<QList<QRect>> keep; // per jpeg: its tiles to draw (not covered by a newer frame)
    QRect dirty;

    if (!r.ok() || width == 0 || height == 0) return;

    // Ack at once: the host encodes the next frame while this one is decoded (latency over throughput)
    if (!udp) {
        net::ByteWriter ack(net::Binary::FrameAck, 5);
        this->_ws->sendBinary(ack.u32(id).data());
    }
    if (this->_canvas.size() != QSize(width, height)) {
        this->fitCanvas_(width, height);
        dirty = this->_canvas.rect();
    }
    this->drawTiles_(r, id, count, jpegs, keep, dirty);
    this->drawJpegs_(jpegs, keep);
    if (!dirty.isEmpty()) emit this->frameUpdated(dirty);
}

void xdesk::client::Client::mouseMove(const int x, const int y)
{
    net::ByteWriter w(net::Binary::MouseMove, 5);

    if (this->_state != State::Active || this->_options.viewOnly) return;
    this->_ws->sendBinary(w.u16(static_cast<std::uint16_t>(std::max(0, x))).u16(static_cast<std::uint16_t>(std::max(0, y))).data());
}

void xdesk::client::Client::mouseButton(const net::MouseButton button, const bool down)
{
    net::ByteWriter w(net::Binary::MouseButton, 3);

    if (this->_state != State::Active || this->_options.viewOnly) return;
    this->_ws->sendBinary(w.u8(static_cast<std::uint8_t>(button)).u8(down ? 1 : 0).data());
}

void xdesk::client::Client::mouseWheel(const int dx, const int dy)
{
    net::ByteWriter w(net::Binary::MouseWheel, 5);

    if (this->_state != State::Active || this->_options.viewOnly) return;
    this->_ws->sendBinary(w.i16(static_cast<std::int16_t>(dx)).i16(static_cast<std::int16_t>(dy)).data());
}

void xdesk::client::Client::key(const QString& code, const bool down)
{
    const QByteArray name = code.toLatin1().left(32);
    net::ByteWriter w(net::Binary::Key, 3 + static_cast<std::size_t>(name.size()));

    if (this->_state != State::Active || this->_options.viewOnly || name.isEmpty()) return;
    this->_ws->sendBinary(w.u8(down ? 1 : 0).u8(static_cast<std::uint8_t>(name.size())).bytes(name).data());
}

void xdesk::client::Client::text(const QString& text)
{
    if (this->_state != State::Active || this->_options.viewOnly || text.isEmpty()) return;
    for (const QString& piece: net::split_text(net::cut_text(text, net::TEXT_TOTAL))) {
        net::ByteWriter w(net::Binary::Text, 64);
        this->_ws->sendBinary(w.bytes(piece.toUtf8()).data());
    }
    if (text.size() > net::TEXT_TOTAL) emit this->message("Text too long: only its first " + QString::number(net::TEXT_TOTAL) + " characters are typed");
}

void xdesk::client::Client::pointerLeave(void)
{
    if (this->_state != State::Active || this->_options.viewOnly) return;
    this->_ws->sendText(R"({"t":"pointer_leave"})");
}

void xdesk::client::Client::setQuality(const int quality, const double scale, const int fps)
{
    if (this->_ws && this->_state == State::Active)
        this->_ws->sendText(QString::fromUtf8(QJsonDocument(QJsonObject{{"t", "quality"}, {"quality", quality}, {"scale", scale}, {"fps", fps}}).toJson(QJsonDocument::Compact)));
}

void xdesk::client::Client::setView(const QRectF& view)
{
    if (!this->_ws || this->_state != State::Active) return;
    this->_ws->sendText(QString::fromUtf8(QJsonDocument(QJsonObject{{"t", "view"}, {"x", view.x()}, {"y", view.y()}, {"w", view.width()}, {"h", view.height()}}).toJson(QJsonDocument::Compact)));
}

void xdesk::client::Client::requestMode(const QString& mode)
{
    if (this->_ws && this->_state == State::Active)
        this->_ws->sendText(QString::fromUtf8(QJsonDocument(QJsonObject{{"t", "mode"}, {"mode", mode}}).toJson(QJsonDocument::Compact)));
}

void xdesk::client::Client::sendClipboard(const QString& text)
{
    if (!this->_ws || this->_state != State::Active || text.isEmpty()) return;
    if (text.size() > XDESK_CLIP_MAX) {emit this->message("Clipboard too big (more than 1048576 characters): not sent"); return;}
    this->_ws->sendText(QString::fromUtf8(QJsonDocument(QJsonObject{{"t", "clip"}, {"text", text}}).toJson(QJsonDocument::Compact)));
}

void xdesk::client::Client::setClipboardSync(const bool on)
{
    if (this->_ws && this->_state == State::Active)
        this->_ws->sendText(QString::fromUtf8(QJsonDocument(QJsonObject{{"t", "clip_sync"}, {"on", on}}).toJson(QJsonDocument::Compact)));
}

void xdesk::client::Client::requestClipboard(void)
{
    if (!this->_ws || this->_state != State::Active) return;
    this->_ws->sendText(R"({"t":"clip_get"})");
}

void xdesk::client::Client::setPaused(const bool paused)
{
    if (this->_ws && this->_state == State::Active)
        this->_ws->sendText(QString::fromUtf8(QJsonDocument(QJsonObject{{"t", "pause"}, {"paused", paused}}).toJson(QJsonDocument::Compact)));
}

std::uint8_t xdesk::client::Client::openTerminal(const int cols, const int rows)
{
    std::uint8_t id = 1;

    while (id < 255 && this->_openTerminals.contains(id))
        ++id;
    this->_openTerminals.insert(id);
    if (this->_ws && this->_state == State::Active)
        this->_ws->sendText(QString::fromUtf8(QJsonDocument(QJsonObject{{"t", "term_open"}, {"id", id}, {"cols", cols}, {"rows", rows}}).toJson(QJsonDocument::Compact)));
    return id;
}

void xdesk::client::Client::terminalInput(const std::uint8_t id, const QByteArray& data)
{
    net::ByteWriter w(net::Binary::TermData, static_cast<std::size_t>(data.size()) + 2);

    if (this->_ws && this->_state == State::Active) this->_ws->sendBinary(w.u8(id).bytes(data).data());
}

void xdesk::client::Client::resizeTerminal(const std::uint8_t id, const int cols, const int rows)
{
    if (this->_ws && this->_state == State::Active)
        this->_ws->sendText(QString::fromUtf8(QJsonDocument(QJsonObject{{"t", "term_resize"}, {"id", id}, {"cols", cols}, {"rows", rows}}).toJson(QJsonDocument::Compact)));
}

void xdesk::client::Client::closeTerminal(const std::uint8_t id)
{
    this->_openTerminals.remove(id);
    if (this->_ws && this->_state == State::Active)
        this->_ws->sendText(QString::fromUtf8(QJsonDocument(QJsonObject{{"t", "term_close"}, {"id", id}}).toJson(QJsonDocument::Compact)));
}
