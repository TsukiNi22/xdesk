/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Access.cpp

File Description:
##  Unit tests of the access of a client (code login, approval, login limits, forgotten device), over the loopback
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/security/Crypto.hpp"
#include "xdesk/client/Client.hpp"
#include "xdesk/net/WebSocket.hpp"
#include "xdesk/host/hub/Host.hpp"
#include "xdesk/host/Session.hpp"
#include "xdesk/net/Protocol.hpp"
#include "xdesk/core/Config.hpp"
#include <QSslConfiguration>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <gtest/gtest.h>
#include <QJsonObject>
#include <QSslSocket>
#include <functional>
#include <cstdint>
#include <memory>
#include <vector>

// Host that asks the approval, view only (no local action lock), never a capture (the clients pause at once)
static xdesk::core::Config& access_config(const std::uint16_t port, const xdesk::core::Approval approval)
{
    static int argc = 1;
    static char name[] = "unit_tests";
    static char* argv[] = {name, nullptr};
    static QCoreApplication* app = QCoreApplication::instance() ? nullptr : new QCoreApplication(argc, argv);
    static xdesk::core::Config config;

    (void)app;
    config.load();
    config.settings().bind = "127.0.0.1";
    config.settings().port = port;
    config.settings().discovery = false;
    config.settings().udp = false;
    config.settings().exposure = xdesk::core::Exposure::Lan;
    config.settings().approval = approval;
    config.settings().allowControl = false;
    config.settings().allowTerminal = false;
    config.settings().maxAuthFailures = 5;
    config.settings().banOnTamper = true;
    return config;
}

static bool wait_for(const std::function<bool()>& done)
{
    QElapsedTimer timer;

    timer.start();
    while (!done()) {
        if (timer.elapsed() > 10000) return false;
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    return true;
}

// Client of the protocol: claims the given device id and logs in with the code of the host
struct CodeClient {
    std::unique_ptr<xdesk::net::WebSocket> ws = nullptr;
    QString answer = ""; // "challenge" (no code) | "welcome" | "pending" | "denied" ("" = none yet)
    QJsonObject welcome;
    bool bye = false;
    bool pong = false;
    bool closed = false;

    CodeClient(const std::uint16_t port, const QString& device, const QString& code, const int tries = 1)
    {
        QSslConfiguration tls = QSslConfiguration::defaultConfiguration();

        xdesk::security::configure_tls(tls, true);
        tls.setSslOption(QSsl::SslOptionDisableServerNameIndication, true);
        this->ws.reset(xdesk::net::WebSocket::connectTo("127.0.0.1", port, "/ws", tls));
        QObject::connect(this->ws.get(), &xdesk::net::WebSocket::opened, this->ws.get(), [this, device]() {
            this->send_({{"t", "hello"}, {"v", XDESK_PROTOCOL_VERSION}, {"kind", "gui"}, {"name", "Test"}, {"os", "Test"}, {"device", device},
                {"nonce", QString::fromLatin1(xdesk::security::random_bytes(32).toBase64())}});
        });
        QObject::connect(this->ws.get(), &xdesk::net::WebSocket::closed, this->ws.get(), [this]() {this->closed = true;});
        QObject::connect(this->ws.get(), &xdesk::net::WebSocket::textReceived, this->ws.get(), [this, code, tries](const QString& text) {
            const QJsonObject message = QJsonDocument::fromJson(text.toUtf8()).object();
            const QString type = message.value("t").toString();

            if (type == "challenge" && code.isEmpty()) this->answer = type;
            else if (type == "challenge")
                for (int i = 0; i < tries; ++i)
                    this->login(code);
            else if (type == "welcome") {
                this->send_({{"t", "pause"}, {"paused", true}});
                this->welcome = message;
                this->answer = type;
            } else if (type == "pending" || type == "denied") this->answer = type;
            else if (type == "pong") this->pong = true;
            else if (type == "bye") this->bye = true;
        });
    }

    void login(const QString& code)        {this->send_({{"t", "auth"}, {"method", "code"}, {"code", code}, {"remember", true}});};
    void send_(const QJsonObject& message) {this->ws->sendText(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));};
};

static xdesk::security::Device trusted_device(const QString& id, const QByteArray& secret)
{
    xdesk::security::Device d;

    d.id = id;
    d.name = "Test " + id;
    d.secret = secret;
    d.trusted = true;
    return d;
}

/* Approval of a code login */
TEST(HostAccess, CodeLoginOfATrustedIdAsksTheApproval)
{
    xdesk::host::Host host(access_config(47981, xdesk::core::Approval::Untrusted));

    host.start(false);
    (void)host.registry().upsert(trusted_device("trusted-no-key", {}));
    host.setSharing(true);

    CodeClient client(47981, "trusted-no-key", host.code().display());

    ASSERT_TRUE(wait_for([&]() {return !client.answer.isEmpty();}));
    EXPECT_EQ(client.answer, "pending");
    host.stop();
}

TEST(HostAccess, TrustedAgainAfterABanNeedsNoApproval)
{
    xdesk::host::Host host(access_config(47982, xdesk::core::Approval::Untrusted));

    host.start(false);
    (void)host.registry().upsert(trusted_device("banned-once", QByteArray(32, 's')));
    host.registry().ban("banned-once", "test");
    host.registry().unban("banned-once");
    ASSERT_TRUE(host.setTrusted("banned-once", true));
    host.setSharing(true);

    CodeClient client(47982, "banned-once", host.code().display());

    ASSERT_TRUE(wait_for([&]() {return !client.answer.isEmpty();}));
    ASSERT_EQ(client.answer, "welcome");
    EXPECT_FALSE(client.welcome.value("device").toObject().value("secret").toString().isEmpty()); // its new key
    host.stop();
}

/* Forgotten / untrusted device */
TEST(HostAccess, ForgettingADeviceClosesItsSession)
{
    xdesk::host::Host host(access_config(47983, xdesk::core::Approval::Never));

    host.start(false);
    host.setSharing(true);

    CodeClient client(47983, "", host.code().display());

    ASSERT_TRUE(wait_for([&]() {return client.answer == "welcome";}));
    ASSERT_TRUE(host.forget(client.welcome.value("device").toObject().value("id").toString()));
    EXPECT_TRUE(wait_for([&]() {return client.bye && host.sessions().isEmpty();}));
    host.stop();
}

TEST(HostAccess, UntrustingADeviceClosesItsSession)
{
    xdesk::host::Host host(access_config(47984, xdesk::core::Approval::Never));

    host.start(false);
    host.setSharing(true);

    CodeClient client(47984, "", host.code().display());

    ASSERT_TRUE(wait_for([&]() {return client.answer == "welcome";}));
    ASSERT_TRUE(host.setTrusted(client.welcome.value("device").toObject().value("id").toString(), false));
    EXPECT_TRUE(wait_for([&]() {return client.bye && host.sessions().isEmpty();}));
    host.stop();
}

/* Limits before the login */
// A wrong try, until the host has closed it
static bool wrong_try(xdesk::host::Host& host, const std::uint16_t port, const int tries = 1)
{
    CodeClient client(port, "", "WRONGWRONG", tries);

    return wait_for([&]() {return client.answer == "denied" && host.sessions().isEmpty();});
}

TEST(HostAccess, TriesSentTogetherAreCheckedOnce)
{
    xdesk::host::Host host(access_config(47985, xdesk::core::Approval::Never));

    host.start(false);
    host.setSharing(true);
    const QString code = host.code().display();

    ASSERT_TRUE(wrong_try(host, 47985, 50));
    EXPECT_EQ(host.code().display(), code); // one failure: far from a new code
    host.stop();
}

TEST(HostAccess, ACodeTriedTooManyTimesIsReplaced)
{
    xdesk::core::Config& config = access_config(47986, xdesk::core::Approval::Never);
    config.settings().maxAuthFailures = 1000; // the limit of the code alone
    xdesk::host::Host host(config);

    host.start(false);
    host.setSharing(true);
    const QString code = host.code().display();

    for (int i = 1; i < XDESK_CODE_MAX_FAILURES; ++i)
        ASSERT_TRUE(wrong_try(host, 47986));
    EXPECT_EQ(host.code().display(), code);
    ASSERT_TRUE(wrong_try(host, 47986));
    EXPECT_NE(host.code().display(), code);
    host.stop();
}

TEST(HostAccess, ASharedLocalAddressIsPausedNotBanned)
{
    xdesk::host::Host host(access_config(47987, xdesk::core::Approval::Never));

    host.start(false);
    host.setSharing(true);
    const QString code = host.code().display();

    for (int i = 0; i < 5; ++i)
        ASSERT_TRUE(wrong_try(host, 47987));
    EXPECT_FALSE(host.registry().addressBan("127.0.0.1").has_value());
    EXPECT_NE(host.code().display(), code);

    CodeClient client(47987, "", host.code().display()); // the pause: even the right code waits

    ASSERT_TRUE(wait_for([&]() {return !client.answer.isEmpty();}));
    EXPECT_EQ(client.answer, "denied");
    host.stop();
}

TEST(HostAccess, ABanAlsoStopsAConnectionAlreadyThere)
{
    xdesk::host::Host host(access_config(47988, xdesk::core::Approval::Never));

    host.start(false);
    host.setSharing(true);

    CodeClient client(47988, "", "");

    ASSERT_TRUE(wait_for([&]() {return client.answer == "challenge";}));
    host.registry().banAddress("127.0.0.1", "test", 60);
    client.login(host.code().display());
    EXPECT_TRUE(wait_for([&]() {return client.bye || client.answer == "welcome";}));
    EXPECT_EQ(client.answer, "challenge");
    host.registry().unbanAddress("127.0.0.1");
    host.stop();
}

TEST(HostAccess, ARefusedRequestCannotBeAcceptedAfterwards)
{
    xdesk::host::Host host(access_config(47989, xdesk::core::Approval::Always));

    host.start(false);
    host.setSharing(true);

    CodeClient client(47989, "", host.code().display());

    ASSERT_TRUE(wait_for([&]() {return client.answer == "pending";}));
    xdesk::host::Session* session = host.sessions().first();
    host.kick(session->id(), "test");
    host.approve(session->id(), true, false);
    EXPECT_EQ(session->state(), xdesk::host::State::Closed);
    EXPECT_TRUE(wait_for([&]() {return host.sessions().isEmpty();}));
    host.stop();
}

TEST(HostAccess, TheForwardedAddressNeedsOurTunnel)
{
    xdesk::host::Host host(access_config(47990, xdesk::core::Approval::Never));
    QSslConfiguration tls = QSslConfiguration::defaultConfiguration();
    QSslSocket socket;

    host.start(false);
    host.setSharing(true);
    xdesk::security::configure_tls(tls, true); // the key exchange of the host
    socket.setSslConfiguration(tls);
    socket.setPeerVerifyMode(QSslSocket::VerifyNone);
    QObject::connect(&socket, &QSslSocket::encrypted, &socket, [&socket]() {
        socket.write("GET /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                     "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\ncf-connecting-ip: 10.9.9.9\r\n\r\n");
    });
    socket.connectToHostEncrypted("127.0.0.1", 47990);

    ASSERT_TRUE(wait_for([&]() {return !host.sessions().isEmpty();}));
    EXPECT_EQ(host.sessions().first()->address(), "127.0.0.1");
    socket.abort();
    host.stop();
}

TEST(HostAccess, FewConnectionsWaitForTheirLogin)
{
    xdesk::host::Host host(access_config(47991, xdesk::core::Approval::Never));
    std::vector<std::unique_ptr<CodeClient>> waiting;

    host.start(false);
    host.setSharing(true);
    for (int i = 0; i < XDESK_MAX_UNPROVED; ++i) {
        waiting.push_back(std::make_unique<CodeClient>(47991, "", ""));
        ASSERT_TRUE(wait_for([&]() {return waiting.back()->answer == "challenge";}));
    }

    CodeClient client(47991, "", "");

    ASSERT_TRUE(wait_for([&]() {return !client.answer.isEmpty();}));
    EXPECT_EQ(client.answer, "denied");
    host.stop();
}

TEST(HostAccess, ABigMessageBeforeTheLoginClosesTheConnection)
{
    xdesk::host::Host host(access_config(47992, xdesk::core::Approval::Never));

    host.start(false);
    host.setSharing(true);

    CodeClient client(47992, "", "");

    ASSERT_TRUE(wait_for([&]() {return client.answer == "challenge";}));
    client.ws->sendBinary(QByteArray(XDESK_MAX_CONTROL + 1, 'x'));
    EXPECT_TRUE(wait_for([&]() {return client.closed;}));
    host.stop();
}

// Once logged in, a whole clipboard is one message far bigger than the control ones: the session stays
TEST(HostAccess, BigClipboardTextKeepsTheSession)
{
    xdesk::host::Host host(access_config(47993, xdesk::core::Approval::Never));

    host.start(false);
    host.setSharing(true);

    CodeClient client(47993, "big-clipboard", host.code().display());

    ASSERT_TRUE(wait_for([&]() {return client.answer == "welcome" || client.closed;}));
    client.send_({{"t", "clip"}, {"text", QString(200000, QChar(0x20AC))}});
    client.send_({{"t", "ping"}, {"ts", 1}});
    EXPECT_TRUE(wait_for([&]() {return client.pong || client.closed;}));
    EXPECT_TRUE(client.pong);
    EXPECT_FALSE(client.closed);
    host.stop();
}

// The host restarts under a viewer: it comes back by itself, with the secret of the device and no code
TEST(HostAccess, AViewerComesBackAfterAHostRestart)
{
    xdesk::host::Host host(access_config(47994, xdesk::core::Approval::Never));
    xdesk::client::Client client;
    xdesk::client::Options options;
    int waits = 0;

    host.start(false);
    host.setSharing(true);
    options.host = "127.0.0.1";
    options.port = 47994;
    options.code = host.code().display();
    QObject::connect(&client, &xdesk::client::Client::fingerprintCheck, &client, [&client]() {client.acceptFingerprint(true, true);});
    QObject::connect(&client, &xdesk::client::Client::reconnecting, &client, [&waits]() {++waits;});
    client.connectToHost(options);
    ASSERT_TRUE(wait_for([&]() {return client.state() == xdesk::client::State::Active;}));

    host.stop();
    ASSERT_TRUE(wait_for([&]() {return waits > 0;}));
    host.start(false);
    host.setSharing(true);
    EXPECT_TRUE(wait_for([&]() {return client.state() == xdesk::client::State::Active;}));
    client.disconnectFromHost();
    EXPECT_EQ(client.state(), xdesk::client::State::Closed);
    host.stop();
}
