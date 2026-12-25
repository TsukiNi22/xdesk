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
##  @file HostWindow.hpp

File Description:
##  Host panel: pairing code, endpoints, live sessions, approvals, devices, logs, settings, tray
\**************************************************************/

#ifndef HOSTWINDOW_H
    #define HOSTWINDOW_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                     // _cold, _nodiscard
    #include "../../../host/hub/Host.hpp"          // xdesk::host::Host, Session
    #include "../TerminalWidget.hpp"               // xdesk::ui::gui::TerminalWidget
    #include <QSystemTrayIcon>                     // QSystemTrayIcon
    #include <QPlainTextEdit>                      // QPlainTextEdit
    #include <QStackedWidget>                      // QStackedWidget
    #include <QTableWidget>                        // QTableWidget
    #include <QProgressBar>                        // QProgressBar
    #include <QScrollArea>                         // QScrollArea
    #include <QFormLayout>                         // QFormLayout
    #include <QJsonObject>                         // QJsonObject
    #include <QListWidget>                         // QListWidget
    #include <QMainWindow>                         // QMainWindow
    #include <QTreeWidget>                         // QTreeWidget
    #include <QPushButton>                         // QPushButton
    #include <QBoxLayout>                          // QBoxLayout
    #include <QTabWidget>                          // QTabWidget
    #include <QComboBox>                           // QComboBox
    #include <QLineEdit>                           // QLineEdit
    #include <QCheckBox>                           // QCheckBox
    #include <QSpinBox>                            // QSpinBox
    #include <QAction>                             // QAction
    #include <QLabel>                              // QLabel
    #include <QTimer>                              // QTimer
    #include <QHash>                               // QHash

namespace xdesk::ui::gui { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class HostWindow: public QMainWindow {
    Q_OBJECT

    private:
        host::Host& _host;
        QListWidget* _nav = nullptr;
        QStackedWidget* _pages = nullptr;
        QWidget* _banner = nullptr; // tamper alert
        QLabel* _bannerText = nullptr;
        QWidget* _focusBanner = nullptr; // a viewer asks its control back while the panel has the focus
        QLabel* _focusText = nullptr;
        QSystemTrayIcon* _tray = nullptr;
        QAction* _trayShare = nullptr; // start / stop sharing in the tray menu
        QPushButton* _share = nullptr; // start (green) / stop (red) sharing, the app keeps running
        QTimer _tick; // 1 Hz: countdown, lock state
        bool _quitting = false;
        bool _trayHintShown = false;

        /* overview */
        QLabel* _code = nullptr;
        QProgressBar* _codeBar = nullptr;
        QLabel* _codeTimer = nullptr;
        QLabel* _fingerprint = nullptr;
        QWidget* _codeActions = nullptr; // copy / new code (off while not sharing)
        QLabel* _shareState = nullptr; // SHARING / OFF pill
        QWidget* _endpointList = nullptr; // one row per address
        QString _endpointKey = ""; // what the rows show (rebuilt only when it changes)
        QComboBox* _exposure = nullptr;
        QLabel* _exposureStatus = nullptr;
        QLabel* _identity = nullptr; // name of this PC (and its tailnet name)
        QLabel* _statusCapture = nullptr;
        QLabel* _statusInput = nullptr;
        QLabel* _statusTls = nullptr;
        QLabel* _statusSessions = nullptr;

        /* sessions */
        QTableWidget* _sessions = nullptr;
        QWidget* _detail = nullptr;
        QLabel* _detailTitle = nullptr;
        QLabel* _detailInfo = nullptr;
        QCheckBox* _permView = nullptr;
        QCheckBox* _permControl = nullptr;
        QCheckBox* _permTerminal = nullptr;
        QCheckBox* _permClipboard = nullptr;
        QPlainTextEdit* _activity = nullptr;
        QTabWidget* _mirrorTabs = nullptr;
        QString _selected = ""; // session shown in the detail pane
        QHash<QString, QStringList> _activityLog; // session -> last lines
        QHash<QString, TerminalWidget*> _mirrors; // "session/id" -> mirror
        QHash<QString, QByteArray> _typed; // "session/id" -> line being typed

        /* devices */
        QTableWidget* _devices = nullptr;
        QTableWidget* _addresses = nullptr;
        QLabel* _lockInfo = nullptr;
        QList<QPushButton*> _localButtons; // disabled while locked

        /* logs */
        QTreeWidget* _logs = nullptr;
        QComboBox* _logLevel = nullptr;
        QComboBox* _logCategory = nullptr;
        QLineEdit* _logSearch = nullptr;

        /* settings */
        QSpinBox* _setPort = nullptr;
        QLineEdit* _setBind = nullptr;
        QComboBox* _setExposure = nullptr;
        QLineEdit* _setPublicHost = nullptr;
        QCheckBox* _setDiscovery = nullptr;
        QCheckBox* _setUdp = nullptr;
        QCheckBox* _setLanes = nullptr;
        QSpinBox* _setCodeLength = nullptr;
        QSpinBox* _setCodeLifetime = nullptr;
        QComboBox* _setApproval = nullptr;
        QSpinBox* _setMaxSessions = nullptr;
        QSpinBox* _setMaxFailures = nullptr;
        QSpinBox* _setIdle = nullptr;
        QCheckBox* _setAllowControl = nullptr;
        QCheckBox* _setAllowTerminal = nullptr;
        QCheckBox* _setAllowClipboard = nullptr;
        QCheckBox* _setAllowWeb = nullptr;
        QCheckBox* _setViewOnly = nullptr;
        QCheckBox* _setBanOnTamper = nullptr;
        QCheckBox* _setFocusRequest = nullptr; // viewers paused by the focus of the panel may ask the control back
        QSpinBox* _setFocusDelay = nullptr; // seconds before that request is granted
        QLineEdit* _setShell = nullptr;
        QSpinBox* _setFps = nullptr;
        QComboBox* _setResolution = nullptr; // max height presets (0 = native)
        QCheckBox* _setAutoResolution = nullptr; // lower resolution while a link cannot follow
        QCheckBox* _setH264 = nullptr; // video of the large moves for the far viewers
        QCheckBox* _setHardwareVideo = nullptr; // gpu encoders
        QComboBox* _setVideoCodec = nullptr; // auto, h264, hevc, av1
        QComboBox* _setQuality = nullptr; // jpeg quality presets
        QComboBox* _setLanguage = nullptr;
        QCheckBox* _setMinimized = nullptr;
        QPushButton* _settingsSave = nullptr;
        QScrollArea* _settingsScroll = nullptr;
        bool _fitted = false; // sized once at the first show (a page change never resizes the window)
        QBoxLayout* _settingsColumns = nullptr; // side by side while they fit, else one under the other

        // ---------- Pre-Function -------- //
        _nodiscard QWidget* buildOverview_(void);
        _nodiscard QWidget* buildSessions_(void);
        _nodiscard QWidget* buildDevices_(void);
        _nodiscard QWidget* buildLogs_(void);
        _nodiscard QWidget* buildSettings_(void);
        void buildTray_(void);
        void buildSidebar_(QWidget* sidebar); // brand, pages, theme, sharing switch
        void buildTamperBanner_(QWidget* main); // hidden until a tamper
        void buildFocusBanner_(QWidget* main); // hidden until a focus request
        void connectHost_(void); // host signals -> panel
        void fillCodeCard_(QWidget* codeBody);
        void fillStatusCard_(QWidget* statusBody);
        _nodiscard QFrame* buildEndpointsCard_(void);
        void fillNetworkForm_(QFormLayout* form);
        void fillStreamForm_(QFormLayout* form);
        void fillAccessForm_(QFormLayout* form);
        void drawQr_(const net::Endpoint& e, const bool app, const bool numeric, QLabel* image, QLabel* link, QLabel* hint); // link of an address + the code, numeric = its ip
        void refreshOverview_(void);
        void refreshEndpoints_(void);
        void refreshShare_(void); // button, pill, tray
        void toggleSharing_(void);
        Q_INVOKABLE void showQr_(const int endpoint); // QR code of an address + the code (-1 = the first one a phone can reach)
        Q_INVOKABLE void retheme_(void); // icons drawn again in the new colours (called by Theme::apply)
        void refreshSession_(host::Session* session);
        void refreshDetail_(void);
        void refreshDevices_(void);
        void refreshLock_(void);
        void loadSettings_(void);
        void saveSettings_(void);
        void selectSession_(const QString& id);
        void addLog_(const QJsonObject& entry);
        void filterLogs_(void);
        void pushActivity_(const QString& session, const QString& line);
        void showApproval_(host::Session* session);
        void showTamper_(const QString& session, const QString& reason);
        void refreshFocusRequest_(void); // banner of the request (countdown) or of the control given back
        void quit_(void);
        void fitPage_(void); // first show: the window grown to show the largest page (never past the screen: the pages scroll then)
        void flowSettings_(void); // settings columns side by side or stacked for the width
        _nodiscard int sessionRow_(const QString& id) const;
        _nodiscard TerminalWidget* mirror_(const QString& session, const std::uint8_t id);
        _nodiscard bool confirmLocal_(const QString& question, const bool unban); // refused while locked, then yes / no, or the word unban typed (a ban lifted)

        // ------------ Function ---------- //
        Q_INVOKABLE inline void showPage_(const int page) {this->_nav->setCurrentRow(page);}; // snapshots (XDESK_SNAPSHOT_PAGE)

    protected:
        // ---------- Pre-Function -------- //
        void closeEvent(QCloseEvent* event) override;
        void changeEvent(QEvent* event) override;
        void showEvent(QShowEvent* event) override;
        bool eventFilter(QObject* watched, QEvent* event) override; // settings viewport resized, local key / click in the panel

    public:
        // ---------- Constructor --------- //
        explicit HostWindow(host::Host& host, QWidget* parent = nullptr);

        // ----------- Destructor --------- //
        ~HostWindow() override = default;
};

} // namespace end
#endif /* HOSTWINDOW_H */
