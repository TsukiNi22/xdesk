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
##  @file session.cpp

File Description:
##  Viewer page: toolbar, screen and terminal tabs
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/gui/viewer/ViewerWindow.hpp"
#include "xdesk/ui/gui/theme/Theme.hpp"
#include <QVBoxLayout>
#include <QScrollArea>
#include <QScrollBar>
#include <QAction>

void xdesk::ui::gui::ViewerWindow::buildToolbar_(QAction*& fit, QAction*& fullscreen)
{
    QLabel* qualityLabel = new QLabel("  Quality ");

    this->_toolbar = new QToolBar();
    this->_toolbar->setIconSize(QSize(18, 18));
    this->_toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    this->_controlAction = this->_toolbar->addAction(Theme::icon("control"), "Control");
    this->_controlAction->setProperty("icon", "control");
    this->_controlAction->setCheckable(true);
    fit = this->_toolbar->addAction(Theme::icon("fit"), "Fit");
    fit->setProperty("icon", "fit");
    fit->setCheckable(true);
    fit->setChecked(true);
    fullscreen = this->_toolbar->addAction(Theme::icon("fullscreen"), "Full screen");
    fullscreen->setProperty("icon", "fullscreen");
    this->_toolbar->addAction(Theme::icon("keyboard"), "Ctrl+Alt+Del", this, [this]() {
        for (const QString& code: {"ControlLeft", "AltLeft", "Delete"})
            this->_client.key(code, true);
        for (const QString& code: {"Delete", "AltLeft", "ControlLeft"})
            this->_client.key(code, false);
    });
    this->_toolbar->addAction(Theme::icon("terminal"), "Terminal", this, &ViewerWindow::openTerminal_);
    this->addClipboard_();
    this->_toolbar->addWidget(qualityLabel);
    this->_quality = new QSlider(Qt::Horizontal);
    this->_quality->setRange(20, 95);
    this->_quality->setValue(70);
    this->_quality->setMaximumWidth(140);
    this->_toolbar->addWidget(this->_quality);
    this->_resolution = new QComboBox();
    this->_resolution->setToolTip("Resolution asked to the host (never above its own)");
    this->_resolution->addItem("Native", 0);
    for (const int height: {2160, 1440, 1080, 720, 480, 360, 240, 144})
        this->_resolution->addItem(QString::number(height) + "p", height);
    this->_toolbar->addWidget(this->_resolution);
    this->_received = new QLabel(" - ");
    this->_received->setToolTip("Resolution of the frames received");
    this->_toolbar->addWidget(this->_received);
    QWidget* spacer = new QWidget();
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    this->_toolbar->addWidget(spacer);
    this->_latency = new QLabel("- ms");
    this->_latency->setObjectName("badge");
    this->_toolbar->addWidget(this->_latency);
    this->_toolbar->addAction(Theme::icon("power"), "Disconnect", this, [this]() {
        this->_client.disconnectFromHost();
        this->_closedTitle->setText("Disconnected");
        this->_closedText->setText("You left the session.");
        this->_pages->setCurrentIndex(3);
    });
}

void xdesk::ui::gui::ViewerWindow::buildScreenTab_(void)
{
    this->_tabs = new QTabWidget();
    this->_tabs->setDocumentMode(true);
    this->_tabs->setTabsClosable(true);
    this->_screen = new ScreenView(this->_client);
    this->_screenArea = new QScrollArea();
    this->_screenArea->setObjectName("screenArea");
    this->_screenArea->setFrameShape(QFrame::NoFrame);
    this->_screenArea->setAlignment(Qt::AlignCenter);
    this->_screenArea->setFocusPolicy(Qt::NoFocus); // the keys go to the view
    this->_screenArea->setStyleSheet("QScrollArea#screenArea, QScrollArea#screenArea > QWidget {background: rgb(12, 13, 16);}"); // around a 1:1 view smaller than the window
    this->_screenArea->setWidget(this->_screen);
    this->_screenArea->setWidgetResizable(true);
    this->_tabs->addTab(this->_screenArea, Theme::icon("screen"), "Screen");
    this->_viewTimer.setSingleShot(true);
    this->_viewTimer.setInterval(200);
    QObject::connect(&this->_viewTimer, &QTimer::timeout, this, &ViewerWindow::updateView_);
    QObject::connect(this->_screenArea->horizontalScrollBar(), &QScrollBar::valueChanged, this, [this]() {this->_viewTimer.start();});
    QObject::connect(this->_screenArea->verticalScrollBar(), &QScrollBar::valueChanged, this, [this]() {this->_viewTimer.start();});
    this->_screenArea->viewport()->installEventFilter(this);
    this->_tabs->tabBar()->setTabButton(0, QTabBar::RightSide, nullptr);
}

void xdesk::ui::gui::ViewerWindow::connectViewer_(QAction* fit, QAction* fullscreen)
{
    QObject::connect(this->_controlAction, &QAction::toggled, this, [this](const bool on) {
        this->_screen->setControl(on);
        this->_client.requestMode(on ? "control" : "view");
        this->_screen->setFocus();
    });
    QObject::connect(fit, &QAction::toggled, this->_screen, &ScreenView::setFit);
    QObject::connect(fit, &QAction::toggled, this, [this]() {this->_viewTimer.start();});
    QObject::connect(fullscreen, &QAction::triggered, this, [this]() {
        if (this->isFullScreen()) this->showNormal();
        else this->showFullScreen();
        this->_screen->setFocus();
    });
    QObject::connect(this->_quality, &QSlider::sliderReleased, this, &ViewerWindow::sendQuality_);
    QObject::connect(this->_resolution, &QComboBox::currentIndexChanged, this, &ViewerWindow::sendQuality_);
    QObject::connect(&this->_client, &client::Client::hostScreenChanged, this, &ViewerWindow::sendQuality_);
    QObject::connect(&this->_client, &client::Client::frameUpdated, this, [this]() {
        const QSize size = this->_client.canvas().size();
        const QString text = " " + QString::number(size.width()) + "×" + QString::number(size.height()) + " (" + QString::number(size.height()) + "p) ";
        if (this->_received->text() != text) this->_received->setText(text);
    });
    QObject::connect(this->_tabs, &QTabWidget::currentChanged, this, [this](const int index) {this->_client.setPaused(this->_tabs->widget(index) != this->_screenArea);});
    QObject::connect(this->_tabs, &QTabWidget::tabCloseRequested, this, [this](const int index) {
        for (QHash<std::uint8_t, TerminalWidget*>::iterator it = this->_terminals.begin(); it != this->_terminals.end(); ++it) {
            if (this->_tabs->widget(index) != it.value()) continue;
            this->_client.closeTerminal(it.key());
            this->_tabs->removeTab(index);
            it.value()->deleteLater();
            this->_terminals.erase(it);
            return;
        }
    });
}

QWidget* xdesk::ui::gui::ViewerWindow::buildViewer_(void)
{
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    QAction* fit = nullptr;
    QAction* fullscreen = nullptr;

    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    this->buildToolbar_(fit, fullscreen);
    layout->addWidget(this->_toolbar);
    this->buildScreenTab_();
    layout->addWidget(this->_tabs, 1);
    this->connectViewer_(fit, fullscreen);
    return page;
}
