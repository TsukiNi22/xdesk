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
##  @file ViewerWindow.hpp

File Description:
##  Native viewer: connect page, fingerprint check, remote screen canvas, inputs, terminals
\**************************************************************/

#ifndef VIEWERWINDOW_H
    #define VIEWERWINDOW_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                // _cold, _nodiscard
    #include "../../../desktop/Clipboard.hpp" // xdesk::platform::Clipboard
    #include "../../../client/Client.hpp"     // xdesk::client::Client, Options
    #include "../TerminalWidget.hpp"          // xdesk::ui::gui::TerminalWidget
    #include "ScreenView.hpp"                 // xdesk::ui::gui::ScreenView
    #include <QStackedWidget>                 // QStackedWidget
    #include <QListWidget>                    // QListWidget
    #include <QMainWindow>                    // QMainWindow
    #include <QPushButton>                    // QPushButton
    #include <QScrollArea>                    // QScrollArea
    #include <QTabWidget>                     // QTabWidget
    #include <QLineEdit>                      // QLineEdit
    #include <QComboBox>                      // QComboBox
    #include <QCheckBox>                      // QCheckBox
    #include <QSpinBox>                       // QSpinBox
    #include <QToolBar>                       // QToolBar
    #include <QSlider>                        // QSlider
    #include <QLabel>                         // QLabel
    #include <QTimer>                         // QTimer
    #include <QHash>                          // QHash
    #include <QSet>                           // QSet

namespace xdesk::ui::gui { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class ViewerWindow: public QMainWindow {
    Q_OBJECT

    private:
        client::Client _client;
        QStackedWidget* _pages = nullptr; // connect | waiting | viewer | closed
        QLineEdit* _host = nullptr;
        QSpinBox* _port = nullptr;
        QLineEdit* _code = nullptr;
        QCheckBox* _remember = nullptr;
        QCheckBox* _viewOnly = nullptr;
        QListWidget* _found = nullptr; // LAN scan + recent hosts
        QPushButton* _connect = nullptr;
        QLabel* _connectError = nullptr;
        QLabel* _waiting = nullptr;
        QLabel* _closedTitle = nullptr;
        QLabel* _closedText = nullptr;
        QTabWidget* _tabs = nullptr; // screen + terminals
        ScreenView* _screen = nullptr;
        QScrollArea* _screenArea = nullptr; // the screen tab: scrolls the 1:1 view
        QToolBar* _toolbar = nullptr;
        QAction* _controlAction = nullptr;
        QAction* _clipAuto = nullptr; // shared clipboard on (default): a copy on one side lands on the other
        platform::Clipboard* _clipboard = nullptr; // clipboard of this computer
        QLabel* _latency = nullptr;
        QSlider* _quality = nullptr;
        QComboBox* _resolution = nullptr; // native, 1080p ... 144p (height asked to the host)
        QLabel* _received = nullptr; // resolution of the frames received
        QTimer _viewTimer; // the view sent once the scroll / resize settles
        QRectF _viewSent = QRectF(0.0, 0.0, 1.0, 1.0); // part of the host screen the host was told
        QString _qualitySent = ""; // last quality message (not sent again unchanged)
        QHash<std::uint8_t, TerminalWidget*> _terminals;

        // ---------- Pre-Function -------- //
        void addClipboard_(void); // clipboard button of the toolbar (automatic sync + one way actions)
        void updateView_(void); // tells the host the part of its screen shown (1:1 larger than the window), the resolution worth sending
        bool eventFilter(QObject* watched, QEvent* event) override; // resizes of the screen area
        _nodiscard QWidget* buildConnect_(void);
        _nodiscard QWidget* buildViewer_(void);
        void buildToolbar_(QAction*& fit, QAction*& fullscreen); // the two actions connected once the view exists
        void buildScreenTab_(void);
        void connectViewer_(QAction* fit, QAction* fullscreen);
        void scan_(void);
        void loadRecent_(void);
        void startConnection_(void);
        void openTerminal_(void);
        void sendQuality_(void); // quality + scale of the asked resolution
        void onState_(const client::State state);
        Q_INVOKABLE void retheme_(void); // icons drawn again in the new colours (called by Theme::apply)

    public:
        // ---------- Pre-Function -------- //
        void connectNow(const client::Options& options); // skip the connect page

        // ---------- Constructor --------- //
        explicit ViewerWindow(QWidget* parent = nullptr);

        // ----------- Destructor --------- //
        ~ViewerWindow() override = default;
};

} // namespace end
#endif /* VIEWERWINDOW_H */
