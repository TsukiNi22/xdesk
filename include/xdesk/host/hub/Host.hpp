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
##  @file Host.hpp

File Description:
##  Host side of xdesk: server, sessions, auth, rights, capture, input, terminals, bans, tamper reaction
\**************************************************************/

#ifndef HOST_H
    #define HOST_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                                  // _hot, _cold, _nodiscard
    #include "../../desktop/input/IInputInjector.hpp"           // xdesk::platform::IInputInjector
    #include "../../desktop/terminal/ITerminal.hpp"             // xdesk::platform::ITerminal
    #include "../../security/IntegrityGuard.hpp"                // xdesk::security::IntegrityGuard
    #include "../../security/DeviceRegistry.hpp"                // xdesk::security::DeviceRegistry
    #include "../../security/PairingCode.hpp"                   // xdesk::security::PairingCode
    #include "../../security/Certificate.hpp"                   // xdesk::security::Certificate
    #include "../../desktop/Clipboard.hpp"                      // xdesk::platform::Clipboard
    #include "../stream/PointerTrack.hpp"                       // xdesk::host::PointerTrack
    #include "../../core/AuditLog.hpp"                          // xdesk::core::AuditLog
    #include "../../net/Exposure.hpp"                           // xdesk::net::Exposure
    #include "../../core/Config.hpp"                            // xdesk::core::Config
    #include "../../net/Server.hpp"                             // xdesk::net::Server
    #include "../stream/Stream.hpp"                             // xdesk::host::Stream
    #include "../stream/Lanes.hpp"                              // xdesk::host::Lanes
    #include "../UdpServer.hpp"                                 // xdesk::host::UdpServer
    #include "../Session.hpp"                                   // xdesk::host::Session, Permissions
    #include <QSslConfiguration>                                // QSslConfiguration
    #include <QHostAddress>                                     // QHostAddress
    #include <QStringList>                                      // QStringList
    #include <QJsonObject>                                      // QJsonObject
    #include <QThread>                                          // QThread
    #include <QObject>                                          // QObject
    #include <QString>                                          // QString
    #include <QTimer>                                           // QTimer
    #include <memory>                                           // std::unique_ptr
    #include <QHash>                                            // QHash
    #include <QList>                                            // QList
    #include <QSize>                                            // QSize
    #include <QSet>                                             // QSet

namespace xdesk::host { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

struct Terminal {
    platform::ITerminal* pty = nullptr; // owned by the host
    QString session; // owner
    std::uint8_t id = 0; // id inside the session
    QByteArray line; // input typed since the last Enter (tamper check)
    QString transcript; // path of the transcript file (output + input)
};

//----------------------------------------------------------------//
/* CLASS */

/*
 * Every method is called from the UI thread (the host lives in it)
 * Local only actions (unban, trust, settings) are refused while a remote session controls the screen or has a
 * terminal: the person in front of the PC must stop them first (localActionsLocked)
*/
class Host: public QObject {
    Q_OBJECT

    private:
        core::Config& _config;
        core::AuditLog _log;
        security::Certificate _cert;
        security::DeviceRegistry _registry;
        security::PairingCode _code;
        security::IntegrityGuard _guard;
        net::Server _server;
        UdpServer _udp; // video of the native viewers over encrypted udp (same port)
        Lanes _lanes; // extra websockets of the video of the web viewers
        net::Exposure _exposure;
        Stream* _stream = nullptr; // lives in _streamThread
        QThread _streamThread;
        std::unique_ptr<platform::IInputInjector> _injector; // created when the screen size is known
        platform::Clipboard* _clipboard = nullptr; // text clipboard of this computer (child of the host)
        QSet<QString> _clipSync; // sessions that take every copy of this computer ("clip_sync" on)
        QByteArray _cursorShape; // last Binary::CursorShape (sent to each new session)
        bool _cursorEmbedded = true; // the cursor is drawn in the frames (the viewers hide theirs)
        QSize _screen; // captured size
        QString _captureBackend = ""; // name, or the error ("" = idle: starts with the first viewer)
        QString _inputError = ""; // why no input backend could start
        QSet<QString> _refused; // addresses refused by the exposure (logged once)
        QHash<QString, Session*> _sessions; // id -> session (owned)
        QList<Terminal> _terminals;
        QHash<QString, int> _authFailures; // address -> failed codes
        int _codeFailures = 0; // wrong tries of the current code
        qint64 _relayPause = 0; // ms since epoch: no code login from a shared local address before
        QHash<QString, double> _scales; // session id -> scale of its frames (input / cursor mapping)
        QHash<QString, QString> _pendingProof; // session id -> server proof (hex) sent in the welcome
        QHash<QString, bool> _remember; // session id -> the client asked to be remembered
        QSet<QString> _udpViewers; // web sessions that can take the udp video (android app)
        PointerTrack _pointer; // whose mouse is over the screen
        QPoint _cursorAt = {-1, -1}; // cursor of the capture (-1 = unknown)
        qint64 _lastMoveLog = 0; // throttle of the mouse moves in the activity feed
        bool _panelFocused = false; // the local panel has the focus: remote input paused
        QString _focusRequest = ""; // session asking its control back while the panel keeps the focus ("" = none)
        qint64 _focusDeadline = 0; // ms since epoch: the request is granted then unless refused / local input
        QTimer _focusTimer; // single shot of the request
        QString _focusOverride = ""; // session controlling although the panel has the focus (granted request, until a local input)
        bool _running = false; // identity, registry and guard loaded
        bool _sharing = false; // server, exposure and capture on

        // ---------- Pre-Function -------- //
        void onSocket_(net::WebSocket* ws, const QString& userAgent);
        void onHello_(Session* session, const QJsonObject& message);
        void onAuth_(Session* session, const QJsonObject& message);
        void onControl_(Session* session, const QJsonObject& message);
        void onInput_(Session* session, const QByteArray& message);
        void onClosed_(Session* session);
        void onTamper_(const QString& session, const QString& reason);
        void admit_(Session* session, const bool remember); // after auth (+ approval)
        _nodiscard int foldDevice_(const Session* session, const QString& keep, qint64& since); // other records of this machine removed (keep stays): their sessions, since lowered to the oldest
        void authFailed_(Session* session, const QString& reason, const bool onCode);
        void endDeviceSessions_(const QString& deviceId, const QString& reason); // every session of a device, with its terminals and video
        void openTerminal_(Session* session, const std::uint8_t id, const int cols, const int rows);
        void closeTerminal_(const QString& session, const std::uint8_t id);
        void closeTerminals_(const QString& session);
        _cold void dropInput_(void); // keys up, the senders told of a text not finished
        void terminalInput_(Terminal& terminal, const QByteArray& data);
        void updateMarker_(void);
        void openInjector_(void); // input backend for the captured screen (logs once why it fails)
        _cold void parkPointer_(const QString& session); // the viewer left the screen: nothing stays hovered (tooltips)
        void requestFocus_(Session* session); // "focus_request" of a viewer: granted after the delay of the settings (focusRequestDelay)
        void grantFocus_(void); // the delay of the request is over
        void endFocus_(const QString& why); // pending request and override dropped (logged with why, "" = silent)
        void sendClipboard_(const QString& text, const QString& except = ""); // to the sessions with the clipboard right and the sync on (except the one that gave it)
        void sendInputState_(Session* session = nullptr) const; // {"t": "input", "state": ready|loading|paused|none, "error"} to one session (nullptr = every active one)
        void startStream_(void); // capture thread (a new stream for each sharing)
        void stopStream_(void);
        void listenUdp_(void); // the udp port of the video (when the setting allows it)
        void orderChanged_(const QString& id); // tells the stream whether the frames of a session keep their order (copy tiles)
        _cold _nodiscard QSslConfiguration tls_(void) const; // certificate + post-quantum groups
        _cold _nodiscard Permissions defaultPermissions_(const Session* session) const;

        // ------------ Function ---------- //
        // Never a loopback one (this computer, or a relay that hides the clients): one ban would refuse everybody
        _cold inline void banAddress_(const QString& address, const QString& reason, const qint64 seconds = 0) {if (!QHostAddress(address).isLoopback()) this->_registry.banAddress(address, reason, seconds);};

    public:
        // ---------- Pre-Function -------- //
        void start(const bool share = true); // certificate, registry, guard, then the sharing when asked (throws Network / Certificate)
        void stop(void); // sharing off, clean marker
        void stopSignal(const int sig); // stopped by a signal: the remote sessions acting right now are blamed, else a clean local stop
        void setSharing(const bool share); // server + exposure + capture on / off, the app keeps running (throws Network)

        /* sessions */
        void approve(const QString& id, const bool accepted, const bool trust = false); // pending session
        void kick(const QString& id, const QString& reason = "Disconnected by the host");
        void ban(const QString& id, const QString& reason = "Banned by the host"); // device + address
        void setPermissions(const QString& id, const Permissions& perms);
        void kickAll(const QString& reason = "Host stopped sharing");

        /* devices (local only) */
        _cold _nodiscard bool localActionsLocked(void) const; // a remote session controls / has a terminal
        _cold _nodiscard bool unban(const QString& deviceId); // false = locked
        _cold _nodiscard bool unbanAddress(const QString& address);
        _cold _nodiscard bool setTrusted(const QString& deviceId, const bool trusted);
        _cold _nodiscard bool forget(const QString& deviceId);
        _cold _nodiscard bool applySettings(const core::Settings& settings); // save + restart what changed
        _cold void setTheme(const QString& theme); // look of the local panel only: no confirmation needed

        /* panel */
        void setPanelFocused(const bool focused); // remote input paused while the panel is used
        void localPanelInput(void); // a key / click in the panel: the control given back by a request is paused again, a pending request dropped
        void refuseFocusRequest(void); // the local user refuses the pending request
        void rotateCode(void);
        _cold _nodiscard QString transport(const QString& session) const; // path of the video of a session: "tcp", "tcp x3", "udp", "udp + parity"

        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline core::Config& config(void)                           {return this->_config;};
        _cold _nodiscard inline core::AuditLog& log(void)                            {return this->_log;};
        _cold _nodiscard inline security::DeviceRegistry& registry(void)             {return this->_registry;};
        _cold _nodiscard inline security::PairingCode& code(void)                    {return this->_code;};
        _cold _nodiscard inline net::Exposure& exposure(void)                        {return this->_exposure;};
        _cold _nodiscard inline const security::Certificate& certificate(void) const {return this->_cert;};
        _cold _nodiscard inline QSize screen(void) const                             {return this->_screen;};
        _cold _nodiscard inline const QString& captureBackend(void) const            {return this->_captureBackend;};
        _cold _nodiscard inline QString inputBackend(void) const                     {return this->_injector ? this->_injector->name() : QString("none");};
        _cold _nodiscard inline const QString& inputError(void) const                {return this->_inputError;};
        _cold _nodiscard inline bool isRunning(void) const                           {return this->_running;};
        _cold _nodiscard inline bool isSharing(void) const                           {return this->_sharing;};
        _cold _nodiscard inline const QString& focusRequest(void) const              {return this->_focusRequest;};
        _cold _nodiscard inline qint64 focusDeadline(void) const                     {return this->_focusDeadline;};
        _cold _nodiscard inline const QString& focusOverride(void) const             {return this->_focusOverride;};
        _cold _nodiscard inline QList<Session*> sessions(void) const                 {return this->_sessions.values();};
        _cold _nodiscard inline Session* session(const QString& id) const            {return this->_sessions.value(id);};

        // ------------ Operator ---------- //
        Host& operator=(const Host& other) = delete;
        Host& operator=(Host&& other) = delete;

        // ---------- Constructor --------- //
        explicit Host(core::Config& config, QObject* parent = nullptr);
        Host(const Host& other) = delete;
        Host(Host&& other) = delete;

        // ----------- Destructor --------- //
        ~Host() override;

    signals:
        void sessionAdded(xdesk::host::Session* session);
        void sessionChanged(xdesk::host::Session* session);
        void sessionRemoved(const QString& id);
        void approvalRequested(xdesk::host::Session* session); // the UI asks the local user (approve)
        void activity(const QString& session, const QString& description); // live input feed
        void terminalOutput(const QString& session, const std::uint8_t id, const QByteArray& data); // mirror for the panel
        void terminalInput(const QString& session, const std::uint8_t id, const QByteArray& data);
        void tamperDetected(const QString& session, const QString& reason);
        void stateChanged(void); // code, endpoints, capture, devices, settings
        void focusRequestChanged(void); // a viewer asks its control back / the request ended / was granted
};

} // namespace end
#endif /* HOST_H */
