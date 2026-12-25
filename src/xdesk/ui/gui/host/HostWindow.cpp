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
##  @file HostWindow.cpp

File Description:
##  Host window: construction, events, sharing and tray
\**************************************************************/

#ifdef _WIN32
    #include <windows.h>
#endif
#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/gui/host/HostWindow.hpp"
#include "xdesk/ui/gui/host/Widgets.hpp"
#include "xdesk/ui/gui/theme/Theme.hpp"
#include "xdesk/security/Crypto.hpp"
#include "xdesk/video/AvCodec.hpp"
#include "xdesk/video/H264.hpp"
#include <qrcodegen/qrcodegen.hpp>
#include <QGuiApplication>
#include <QApplication>
#include <QMessageBox>
#include <QCloseEvent>
#include <QScrollArea>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QScrollBar>
#include <QClipboard>
#include <algorithm>
#include <QDateTime>
#include <QScreen>
#include <QAction>
#include <QMenu>

//----------------------------------------------------------------//
// Window

// A page inside a frameless scroll area: its minimum size never forces the window (it scrolls instead)
static QWidget* scrolled_page(QWidget* page)
{
    QScrollArea* scroll = new QScrollArea();

    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(page);
    return scroll;
}

void xdesk::ui::gui::HostWindow::buildSidebar_(QWidget* sidebar)
{
    QVBoxLayout* sideLayout = new QVBoxLayout(sidebar);
    QHBoxLayout* brand = new QHBoxLayout();
    QLabel* logo = new QLabel();
    QFrame* rule = new QFrame(sidebar);

    // Sidebar: brand, pages, theme, then the sharing switch at the bottom (always in reach)
    sidebar->setObjectName("sidebar");
    sidebar->setAttribute(Qt::WA_StyledBackground, true);
    sidebar->setFixedWidth(220);
    sideLayout->setContentsMargins(14, 18, 14, 16);
    sideLayout->setSpacing(6);
    logo->setPixmap(Theme::logo(30));
    brand->addWidget(logo);
    brand->addWidget(make_label("xdesk", "brand"));
    brand->addStretch();
    brand->addWidget(make_label(QString("v") + XDESK_VERSION, "version"));
    sideLayout->addLayout(brand);
    sideLayout->addSpacing(16);
    this->_nav = new QListWidget(sidebar);
    this->_nav->setObjectName("nav");
    this->_nav->setFrameShape(QFrame::NoFrame);
    this->_nav->setIconSize(QSize(18, 18));
    for (const std::pair<QString, QString>& entry: {std::pair<QString, QString>{"Overview", "overview"}, {"Sessions", "sessions"}, {"Devices", "devices"}, {"Logs", "logs"}, {"Settings", "settings"}})
        this->_nav->addItem(new QListWidgetItem(Theme::icon(entry.second), entry.first));
    sideLayout->addWidget(this->_nav, 1);
    sideLayout->addWidget(make_label("Theme", "subtitle"));
    sideLayout->addWidget(Theme::switcher([this](const QString& theme) {this->_host.setTheme(theme);}, sidebar));
    sideLayout->addSpacing(12);
    rule->setObjectName("rule");
    sideLayout->addWidget(rule);
    sideLayout->addSpacing(8);
    this->_statusSessions = make_label("", "muted");
    this->_statusSessions->setWordWrap(true);
    sideLayout->addWidget(this->_statusSessions);
    this->_share = make_button("", "", "power");
    this->_share->setObjectName("share");
    sideLayout->addWidget(this->_share);
    QObject::connect(this->_share, &QPushButton::clicked, this, &HostWindow::toggleSharing_);
}

void xdesk::ui::gui::HostWindow::buildTamperBanner_(QWidget* main)
{
    QHBoxLayout* bannerLayout = nullptr;
    QLabel* bannerIcon = new QLabel();
    QPushButton* bannerClose = nullptr;

    this->_banner = new QWidget(main);
    this->_banner->setObjectName("banner");
    this->_banner->setAttribute(Qt::WA_StyledBackground, true);
    bannerLayout = new QHBoxLayout(this->_banner);
    bannerLayout->setContentsMargins(14, 10, 10, 10);
    this->_bannerText = new QLabel(this->_banner);
    this->_bannerText->setWordWrap(true);
    bannerClose = make_button("Dismiss", "ghost");
    bannerClose->setStyleSheet("color: white;");
    bannerIcon->setPixmap(Theme::icon("shield", Qt::white).pixmap(20, 20));
    bannerLayout->addWidget(bannerIcon);
    bannerLayout->addWidget(this->_bannerText, 1);
    bannerLayout->addWidget(bannerClose);
    this->_banner->hide();
    QObject::connect(bannerClose, &QPushButton::clicked, this->_banner, &QWidget::hide);
}

void xdesk::ui::gui::HostWindow::buildFocusBanner_(QWidget* main)
{
    // Request of a viewer whose control is paused by the focus of this panel
    this->_focusBanner = new QWidget(main);
    this->_focusBanner->setObjectName("focusBanner");
    this->_focusBanner->setAttribute(Qt::WA_StyledBackground, true);
    QHBoxLayout* focusLayout = new QHBoxLayout(this->_focusBanner);
    focusLayout->setContentsMargins(14, 10, 10, 10);
    this->_focusText = new QLabel(this->_focusBanner);
    this->_focusText->setWordWrap(true);
    QPushButton* focusRefuse = make_button("Refuse", "danger");
    focusLayout->addWidget(this->_focusText, 1);
    focusLayout->addWidget(focusRefuse);
    this->_focusBanner->hide();
    QObject::connect(focusRefuse, &QPushButton::clicked, this, [this]() {this->_host.refuseFocusRequest();});
}

void xdesk::ui::gui::HostWindow::connectHost_(void)
{
    // Host events
    QObject::connect(&this->_host, &host::Host::stateChanged, this, [this]() {this->refreshOverview_(); this->refreshDevices_();});
    QObject::connect(&this->_host, &host::Host::sessionAdded, this, &HostWindow::refreshSession_);
    QObject::connect(&this->_host, &host::Host::sessionChanged, this, &HostWindow::refreshSession_);
    QObject::connect(&this->_host, &host::Host::sessionRemoved, this, [this](const QString& id) {
        const int row = this->sessionRow_(id);
        if (row >= 0) this->_sessions->removeRow(row);
        if (this->_selected == id) this->selectSession_("");
        this->refreshLock_();
    });
    QObject::connect(&this->_host, &host::Host::activity, this, &HostWindow::pushActivity_);
    QObject::connect(&this->_host, &host::Host::approvalRequested, this, &HostWindow::showApproval_);
    QObject::connect(&this->_host, &host::Host::tamperDetected, this, &HostWindow::showTamper_);
    QObject::connect(&this->_host, &host::Host::focusRequestChanged, this, &HostWindow::refreshFocusRequest_);
    qApp->installEventFilter(this); // the keys / clicks of the panel pause a control given back by a request
    QObject::connect(&this->_host, &host::Host::terminalOutput, this, [this](const QString& session, const std::uint8_t id, const QByteArray& data) {
        this->mirror_(session, id)->feed(data);
    });
    QObject::connect(&this->_host, &host::Host::terminalInput, this, [this](const QString& session, const std::uint8_t id, const QByteArray& data) {
        const QString key = session + "/" + QString::number(id);
        for (const char c: data) {
            if (c == '\r' || c == '\n') {
                if (!this->_typed[key].trimmed().isEmpty()) this->pushActivity_(session, "terminal " + QString::number(id) + " $ " + QString::fromUtf8(this->_typed[key]));
                this->_typed[key].clear();
            } else if (c == 0x7F || c == 0x08) this->_typed[key].chop(1);
            else if (static_cast<unsigned char>(c) >= 0x20) this->_typed[key].append(c);
        }
    });
}

xdesk::ui::gui::HostWindow::HostWindow(host::Host& host, QWidget* parent)
: QMainWindow(parent), _host{host}
{
    QWidget* root = new QWidget(this);
    QHBoxLayout* rootLayout = new QHBoxLayout(root);
    QWidget* sidebar = new QWidget(root);
    QWidget* main = new QWidget(root);
    QVBoxLayout* mainLayout = new QVBoxLayout(main);

    this->setWindowTitle("xdesk - remote access");
    this->setWindowIcon(QIcon(Theme::logo(64)));
    this->resize(1180, 780);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);
    this->buildSidebar_(sidebar);

    // Pages + tamper banner
    mainLayout->setContentsMargins(26, 22, 26, 22);
    mainLayout->setSpacing(14);
    this->buildTamperBanner_(main);
    mainLayout->addWidget(this->_banner);
    this->buildFocusBanner_(main);
    mainLayout->addWidget(this->_focusBanner);
    // Every page scrolls inside the window: a page change never resizes it (the size is the one of the user)
    this->_pages = new QStackedWidget(main);
    this->_pages->addWidget(scrolled_page(this->buildOverview_()));
    this->_pages->addWidget(scrolled_page(this->buildSessions_()));
    this->_pages->addWidget(scrolled_page(this->buildDevices_()));
    this->_pages->addWidget(scrolled_page(this->buildLogs_()));
    this->_pages->addWidget(this->buildSettings_());
    mainLayout->addWidget(this->_pages, 1);
    QObject::connect(this->_nav, &QListWidget::currentRowChanged, this, [this](const int row) {
        this->_pages->setCurrentIndex(row);
        QTimer::singleShot(0, this, &HostWindow::flowSettings_); // once the page is laid out
    });
    this->_nav->setCurrentRow(0);
    rootLayout->addWidget(sidebar);
    rootLayout->addWidget(main, 1);
    this->setCentralWidget(root);
    this->buildTray_();

    this->connectHost_();
    QObject::connect(&this->_host.log(), &core::AuditLog::entry, this, &HostWindow::addLog_);
    for (const QJsonObject& entry: this->_host.log().recent(500))
        this->addLog_(entry);
    QObject::connect(&this->_tick, &QTimer::timeout, this, [this]() {
        this->refreshOverview_();
        this->refreshFocusRequest_();
        for (host::Session* s: this->_host.sessions())
            this->refreshSession_(s);
        this->refreshLock_();
    });
    this->_tick.start(1000);
    for (host::Session* s: this->_host.sessions())
        this->refreshSession_(s);
    this->refreshOverview_();
    this->refreshDevices_();
    this->loadSettings_();
}

void xdesk::ui::gui::HostWindow::showEvent(QShowEvent* event)
{
    QMainWindow::showEvent(event);
    if (!this->_fitted) QTimer::singleShot(0, this, &HostWindow::fitPage_); // the first show only: later the size is the one of the user
    #ifdef _WIN32
        // The remote sessions never see the panel (Windows 10 2004+)
        SetWindowDisplayAffinity(reinterpret_cast<HWND>(this->winId()), 0x00000011); // WDA_EXCLUDEFROMCAPTURE
    #endif
}

bool xdesk::ui::gui::HostWindow::eventFilter(QObject* watched, QEvent* event)
{
    const QEvent::Type type = event->type();
    const QWidget* widget = qobject_cast<QWidget*>(watched);

    if (this->_settingsScroll && watched == this->_settingsScroll->viewport() && type == QEvent::Resize) this->flowSettings_();
    // Someone in front of the PC uses the panel (the button Refuse included): the remote control waits again
    if ((type == QEvent::KeyPress || type == QEvent::MouseButtonPress) && widget && widget->window() == this) this->_host.localPanelInput();
    return QMainWindow::eventFilter(watched, event);
}

// First show: the window big enough for the largest page (never past the screen: the pages scroll then), placed on the screen
void xdesk::ui::gui::HostWindow::fitPage_(void)
{
    QWidget* current = this->_pages->currentWidget();
    const QRect screen = this->screen() ? this->screen()->availableGeometry() : QRect();
    const QSize frame = this->frameGeometry().size() - this->geometry().size(); // title bar + borders (0 on Wayland)
    QSize want;
    QRect placed;

    if (!current || !this->isVisible() || screen.isEmpty() || this->isMaximized() || this->isFullScreen()) return;
    this->_fitted = true;

    // Size each page asks for (its content, the settings with their columns side by side)
    if (this->_settingsColumns) {
        this->_settingsColumns->setDirection(QBoxLayout::LeftToRight);
        this->_settingsScroll->widget()->layout()->invalidate(); // the page hint is cached: computed again with the new direction
    }
    for (int i = 0; i < this->_pages->count(); ++i) {
        const QScrollArea* scroll = qobject_cast<QScrollArea*>(this->_pages->widget(i));
        const QSize hint = scroll && scroll->widget() ? scroll->widget()->sizeHint() + QSize(scroll->verticalScrollBar()->sizeHint().width() + 2, 2) : this->_pages->widget(i)->sizeHint();
        want = want.expandedTo(hint);
    }
    want += this->size() - current->size(); // sidebar, margins, banner

    // Only grows, never past 90 % of the screen (it opens as a window, not as a maximized one), then kept on the screen
    want = want.boundedTo((screen.size() - frame) * 9 / 10).expandedTo(this->size());
    if (want != this->size()) {
        this->resize(want);
        placed = QRect(this->frameGeometry().topLeft(), want + frame);
        placed.moveLeft(std::max(screen.left(), std::min(placed.left(), screen.right() + 1 - placed.width())));
        placed.moveTop(std::max(screen.top(), std::min(placed.top(), screen.bottom() + 1 - placed.height())));
        if (placed.topLeft() != this->frameGeometry().topLeft()) this->move(placed.topLeft());
    }
    this->flowSettings_();
}

void xdesk::ui::gui::HostWindow::flowSettings_(void)
{
    int wide = 0;

    if (!this->_settingsScroll || !this->_settingsColumns) return;

    // Width of the columns side by side at their preferred size: less room = one under the other, no horizontal scroll
    for (int i = 0; i < this->_settingsColumns->count(); ++i)
        wide += this->_settingsColumns->itemAt(i)->sizeHint().width();
    wide += this->_settingsColumns->spacing() * std::max(0, this->_settingsColumns->count() - 1) + 4; // + right margin of the page
    this->_settingsColumns->setDirection(this->_settingsScroll->viewport()->width() >= wide ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
}

void xdesk::ui::gui::HostWindow::changeEvent(QEvent* event)
{
    // Remote input is paused while the local user works in the panel
    if (event->type() == QEvent::ActivationChange) this->_host.setPanelFocused(this->isActiveWindow());
    QMainWindow::changeEvent(event);
}

void xdesk::ui::gui::HostWindow::refreshFocusRequest_(void)
{
    const host::Session* asking = this->_host.session(this->_host.focusRequest());
    const host::Session* given = this->_host.session(this->_host.focusOverride());
    const qint64 left = std::max<qint64>(0, this->_host.focusDeadline() - QDateTime::currentMSecsSinceEpoch());

    if (asking) {
        this->_focusText->setText(asking->name() + " asks its remote control back (paused while this panel has the focus): given in " + QString::number((left + 999) / 1000) + " s unless you refuse or use the panel.");
        this->_focusBanner->findChild<QPushButton*>()->show();
    } else if (given) {
        this->_focusText->setText(given->name() + " controls this PC although the panel has the focus (its request was granted). A key or a click in the panel pauses it again.");
        this->_focusBanner->findChild<QPushButton*>()->hide();
    }
    this->_focusBanner->setVisible(asking || given);
}

void xdesk::ui::gui::HostWindow::retheme_(void)
{
    static const QStringList nav = {"overview", "sessions", "devices", "logs", "settings"};

    // The icons are drawn in the colours of the theme: draw them again
    for (int i = 0; i < this->_nav->count() && i < nav.size(); ++i)
        this->_nav->item(i)->setIcon(Theme::icon(nav[i]));
    for (QPushButton* button: this->findChildren<QPushButton*>()) {
        const QString icon = button->property("icon").toString();
        if (!icon.isEmpty()) button->setIcon(Theme::icon(icon, button->property("kind").toString() == "primary" ? Theme::palette().accentText : QColor()));
    }
    this->_endpointKey.clear(); // rows drawn again with the new icons
    this->refreshShare_();
    this->refreshOverview_();
    this->refreshDevices_();
}

void xdesk::ui::gui::HostWindow::closeEvent(QCloseEvent* event)
{
    // Sharing + a tray: the panel hides, xdesk keeps sharing; otherwise closing the panel quits
    if (this->_quitting || !this->_host.isSharing() || !this->_tray || !QSystemTrayIcon::isSystemTrayAvailable()) {
        if (!this->_quitting && !this->_host.sessions().isEmpty() && QMessageBox::question(this, "Quit xdesk", "Sessions are connected. Stop sharing and quit xdesk?") != QMessageBox::Yes) {
            event->ignore();
            return;
        }
        this->_host.setPanelFocused(false);
        event->accept();
        QApplication::quit();
        return;
    }
    event->ignore();
    this->hide();
    this->_host.setPanelFocused(false);
    if (!this->_trayHintShown) {
        this->_tray->showMessage("xdesk is still sharing", "The panel is in the tray. Stop sharing or quit from the tray menu.", QSystemTrayIcon::Information, 4000);
        this->_trayHintShown = true;
    }
}

void xdesk::ui::gui::HostWindow::quit_(void)
{
    if (!this->_host.sessions().isEmpty() && QMessageBox::question(this, "Quit xdesk", "Every session will be disconnected. Stop sharing and quit xdesk?") != QMessageBox::Yes) return;
    this->_quitting = true;
    this->_host.kickAll("The host stopped sharing");
    QApplication::quit();
}

void xdesk::ui::gui::HostWindow::toggleSharing_(void)
{
    const bool on = this->_host.isSharing();

    if (on && !this->_host.sessions().isEmpty() && QMessageBox::question(this, "Stop sharing", "Every session will be disconnected. Stop sharing? (xdesk stays open)") != QMessageBox::Yes) return;
    try {
        this->_host.setSharing(!on);
    } catch (const std::exception& e) {
        QMessageBox::critical(this, "Start sharing", QString("Sharing could not start:\n") + e.what());
    }
    this->refreshOverview_();
}

void xdesk::ui::gui::HostWindow::refreshShare_(void)
{
    const bool on = this->_host.isSharing();

    // Off: green "Start sharing" | on: red "Stop sharing"
    this->_share->setText(on ? "Stop sharing" : "Start sharing");
    this->_share->setToolTip(on ? "Close every connection and stop listening (xdesk stays open)" : "Listen for connections: the code and the addresses of the overview work again");
    this->_share->setIcon(Theme::icon("power", on ? QColor(Qt::white) : Theme::palette().accentText));
    set_prop(this->_share, "on", on);
    this->_shareState->setText(on ? "● SHARING" : "● OFF");
    this->_shareState->setToolTip(on ? "Connections are accepted on the addresses below" : "Nobody can connect: start sharing at the bottom left");
    set_prop(this->_shareState, "on", on);
    set_prop(this->_code, "off", !on);
    this->_codeActions->setVisible(on);
    if (this->_trayShare) this->_trayShare->setText(on ? "Stop sharing" : "Start sharing");
}

void xdesk::ui::gui::HostWindow::buildTray_(void)
{
    QMenu* menu = new QMenu(this);

    if (!QSystemTrayIcon::isSystemTrayAvailable()) return;
    this->_tray = new QSystemTrayIcon(QIcon(Theme::logo(64)), this);
    this->_tray->setToolTip("xdesk");
    menu->addAction("Open the panel", this, [this]() {this->showNormal(); this->raise(); this->activateWindow();});
    this->_trayShare = menu->addAction("Start sharing", this, &HostWindow::toggleSharing_);
    menu->addAction("Copy the code", this, [this]() {QGuiApplication::clipboard()->setText(this->_host.code().display());});
    menu->addAction("New code", this, [this]() {this->_host.rotateCode();});
    menu->addSeparator();
    menu->addAction("Disconnect everybody", this, [this]() {this->_host.kickAll("Disconnected by the host");});
    menu->addAction("Quit xdesk", this, &HostWindow::quit_);
    this->_tray->setContextMenu(menu);
    QObject::connect(this->_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger) {this->showNormal(); this->raise(); this->activateWindow();}
    });
    this->_tray->show();
}
