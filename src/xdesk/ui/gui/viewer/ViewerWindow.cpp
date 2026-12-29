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
##  @file ViewerWindow.cpp

File Description:
##  Viewer window: construction, theme, tabs and shared clipboard
\**************************************************************/

// xstyle: ignore-file LU-ANSI (the terminal escapes are the subject of this file)

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/gui/viewer/ViewerWindow.hpp"
#include "xdesk/ui/gui/theme/Theme.hpp"
#include "xdesk/security/Crypto.hpp"
#include <QJsonObject>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QToolButton>
#include <QStatusBar>
#include <algorithm>
#include <QAction>
#include <cmath>
#include <QMenu>

//----------------------------------------------------------------//
// Window

void xdesk::ui::gui::ViewerWindow::retheme_(void)
{
    for (QPushButton* button: this->findChildren<QPushButton*>()) {
        const QString icon = button->property("icon").toString();
        if (!icon.isEmpty()) button->setIcon(Theme::icon(icon, button->property("kind").toString() == "primary" ? Theme::palette().accentText : QColor()));
    }
    for (QAction* action: this->findChildren<QAction*>()) {
        const QString icon = action->property("icon").toString();
        if (!icon.isEmpty()) action->setIcon(Theme::icon(icon));
    }
    for (QAction* action: this->_toolbar ? this->_toolbar->actions() : QList<QAction*>()) {
        const QString text = action->text();
        if (text == "Ctrl+Alt+Del") action->setIcon(Theme::icon("keyboard"));
        else if (text == "Terminal") action->setIcon(Theme::icon("terminal"));
        else if (text == "Disconnect") action->setIcon(Theme::icon("power"));
    }
    this->loadRecent_();
}

xdesk::ui::gui::ViewerWindow::ViewerWindow(QWidget* parent)
: QMainWindow(parent)
{
    QWidget* waiting = new QWidget();
    QVBoxLayout* waitingLayout = new QVBoxLayout(waiting);
    QWidget* closed = new QWidget();
    QVBoxLayout* closedLayout = new QVBoxLayout(closed);
    QPushButton* back = new QPushButton("Back");
    QPushButton* cancel = new QPushButton("Cancel");

    this->setWindowTitle("xdesk viewer");
    this->setWindowIcon(QIcon(Theme::logo(64)));
    this->resize(1280, 800);
    this->_pages = new QStackedWidget(this);
    this->_pages->addWidget(this->buildConnect_());

    // Waiting (connecting / approval)
    waitingLayout->addStretch();
    this->_waiting = new QLabel("Connecting...");
    this->_waiting->setObjectName("title");
    this->_waiting->setAlignment(Qt::AlignCenter);
    waitingLayout->addWidget(this->_waiting);
    waitingLayout->addWidget(cancel, 0, Qt::AlignCenter);
    waitingLayout->addStretch();
    this->_pages->addWidget(waiting);
    this->_pages->addWidget(this->buildViewer_());

    // Closed (kicked, banned, denied)
    closedLayout->addStretch();
    this->_closedTitle = new QLabel();
    this->_closedTitle->setObjectName("title");
    this->_closedTitle->setAlignment(Qt::AlignCenter);
    this->_closedText = new QLabel();
    this->_closedText->setObjectName("muted");
    this->_closedText->setAlignment(Qt::AlignCenter);
    this->_closedText->setWordWrap(true);
    closedLayout->addWidget(this->_closedTitle);
    closedLayout->addWidget(this->_closedText);
    back->setProperty("kind", "primary");
    closedLayout->addWidget(back, 0, Qt::AlignCenter);
    closedLayout->addStretch();
    this->_pages->addWidget(closed);
    this->setCentralWidget(this->_pages);
    QObject::connect(back, &QPushButton::clicked, this, [this]() {this->_pages->setCurrentIndex(0); this->loadRecent_();});
    QObject::connect(cancel, &QPushButton::clicked, this, [this]() {this->_client.disconnectFromHost(); this->_pages->setCurrentIndex(0);});

    // Client
    QObject::connect(&this->_client, &client::Client::stateChanged, this, &ViewerWindow::onState_);
    QObject::connect(&this->_client, &client::Client::fingerprintCheck, this, [this](const QString& fingerprint, const bool changed) {
        QMessageBox box(this);
        box.setWindowTitle(changed ? "Host identity CHANGED" : "New host");
        box.setIcon(changed ? QMessageBox::Critical : QMessageBox::Question);
        box.setText(changed ? "The identity of this host is not the one seen before. Someone may be intercepting the connection." : "First connection to this host. Check that the host panel shows the same identity:");
        box.setInformativeText("<pre>" + security::fingerprint_short(this->_client.fingerprint()) + "</pre><small>" + fingerprint + "</small>");
        box.addButton(changed ? "Connect anyway" : "It matches, connect", QMessageBox::AcceptRole);
        box.addButton(QMessageBox::Cancel);
        this->_client.acceptFingerprint(box.exec() == 0 && box.clickedButton() != box.button(QMessageBox::Cancel), true);
    });
    QObject::connect(&this->_client, &client::Client::message, this, [this](const QString& text) {this->_waiting->setText(text); this->statusBar()->showMessage(text, 5000);});
    QObject::connect(&this->_client, &client::Client::closed, this, [this](const QString& reason, const bool banned) {
        this->_closedTitle->setText(banned ? "Banned by the host" : "Disconnected");
        this->_closedText->setText(reason + (banned ? "\nOnly the person in front of the host can unban this device." : ""));
        this->_pages->setCurrentIndex(3);
        for (TerminalWidget* t: this->_terminals) {
            this->_tabs->removeTab(this->_tabs->indexOf(t));
            t->deleteLater();
        }
        this->_terminals.clear();
        if (this->isFullScreen()) this->showNormal();
    });
    QObject::connect(&this->_client, &client::Client::reconnecting, this, [this](const int) {
        // The session is gone and its terminals with it: the waiting page says when the next try is (message)
        this->_pages->setCurrentIndex(1);
        for (TerminalWidget* t: this->_terminals) {
            this->_tabs->removeTab(this->_tabs->indexOf(t));
            t->deleteLater();
        }
        this->_terminals.clear();
    });
    QObject::connect(&this->_client, &client::Client::latencyChanged, this, [this](const int ms) {this->_latency->setText(QString::number(ms) + " ms");});
    QObject::connect(&this->_client, &client::Client::permissionsChanged, this, [this](const QJsonObject& perms) {
        const bool control = perms.value("control").toBool() && !this->_client.options().viewOnly;
        this->_controlAction->setEnabled(control);
        if (!control) this->_controlAction->setChecked(false);
        else if (!this->_controlAction->isChecked() && this->_client.state() == client::State::Active) this->_controlAction->setChecked(true);
        this->_screen->setControl(this->_controlAction->isChecked());
        if (this->_clipAuto) this->_client.setClipboardSync(this->_clipAuto->isChecked() && perms.value("clipboard").toBool());
    });
    QObject::connect(&this->_client, &client::Client::terminalOutput, this, [this](const std::uint8_t id, const QByteArray& data) {
        if (this->_terminals.contains(id)) this->_terminals.value(id)->feed(data);
    });
    QObject::connect(&this->_client, &client::Client::terminalClosed, this, [this](const std::uint8_t id, const int code) {
        TerminalWidget* t = this->_terminals.value(id);
        if (t) t->feed(QString("\r\n\x1b[2m[terminal closed, code %1]\x1b[0m\r\n").arg(code).toUtf8());
    });
    this->loadRecent_();
}

// Shared clipboard: automatic (default, can be turned off) both ways, or forced one way from the menu
void xdesk::ui::gui::ViewerWindow::addClipboard_(void)
{
    QMenu* menu = new QMenu(this);
    QAction* clip = this->_toolbar->addAction(Theme::icon("clipboard"), "Clipboard");
    QToolButton* button = qobject_cast<QToolButton*>(this->_toolbar->widgetForAction(clip));

    this->_clipboard = new platform::Clipboard(this);
    this->_clipAuto = menu->addAction("Automatic (copy on one side, paste on the other)");
    this->_clipAuto->setCheckable(true);
    this->_clipAuto->setChecked(true);
    menu->addSeparator();
    menu->addAction("Copy the clipboard of the PC here", this, [this]() {this->_client.requestClipboard();});
    menu->addAction("Send my clipboard to the PC", this, [this]() {this->_client.sendClipboard(this->_clipboard->text());});
    clip->setMenu(menu);
    clip->setProperty("icon", "clipboard");
    if (button) button->setPopupMode(QToolButton::InstantPopup);
    QObject::connect(this->_clipAuto, &QAction::toggled, this, [this](const bool on) {
        this->_client.setClipboardSync(on && this->_client.permissions().value("clipboard").toBool());
    });
    QObject::connect(this->_clipboard, &platform::Clipboard::changed, this, [this](const QString& text) {
        if (this->_clipAuto->isChecked() && this->_client.permissions().value("clipboard").toBool()) this->_client.sendClipboard(text);
    });
    QObject::connect(&this->_client, &client::Client::clipboard, this, [this](const QString& text, const bool asked) {
        if (text.isEmpty()) {if (asked) this->statusBar()->showMessage("The clipboard of the PC is empty", 3000); return;}
        if (!asked && !this->_clipAuto->isChecked()) return;
        this->_clipboard->setText(text);
        if (asked) this->statusBar()->showMessage("Clipboard of the PC copied", 3000);
    });
}

void xdesk::ui::gui::ViewerWindow::sendQuality_(void)
{
    const int height = this->_resolution->currentData().toInt();
    const QSize native = this->_client.hostScreen();
    double scale = height > 0 && native.height() > 0 ? std::min(1.0, static_cast<double>(height) / native.height()) : 1.0;

    // Fit: no more than the pixels the window shows of it (steps of x1.25: a resize does not ask a new one at every pixel)
    if (this->_screen && this->_screen->isFit() && native.width() > 0 && native.height() > 0) {
        const double shown = std::min(static_cast<double>(this->_screen->width()), this->_screen->height() * static_cast<double>(native.width()) / native.height()) * this->devicePixelRatioF() / native.width();
        if (shown > 0.0) scale = std::min(scale, std::max(0.1, std::min(1.0, std::pow(1.25, std::ceil(std::log(shown) / std::log(1.25))))));
    }
    const QString sent = QString::number(this->_quality->value()) + "/" + QString::number(scale, 'f', 3);
    if (sent == this->_qualitySent) return;
    this->_qualitySent = sent;
    this->_client.setQuality(this->_quality->value(), std::round(scale * 1000.0) / 1000.0, 60);
}

void xdesk::ui::gui::ViewerWindow::updateView_(void)
{
    QRectF view(0.0, 0.0, 1.0, 1.0);

    if (this->_screenArea && this->_screen && !this->_screen->isFit() && this->_screen->width() > 0 && this->_screen->height() > 0) {
        const QRect shown = QRect(-this->_screen->pos(), this->_screenArea->viewport()->size()).intersected(this->_screen->rect());
        if (!shown.isEmpty())
            view = QRectF(static_cast<double>(shown.x()) / this->_screen->width(), static_cast<double>(shown.y()) / this->_screen->height(),
                static_cast<double>(shown.width()) / this->_screen->width(), static_cast<double>(shown.height()) / this->_screen->height());
    }
    if (std::abs(view.x() - this->_viewSent.x()) + std::abs(view.y() - this->_viewSent.y()) + std::abs(view.width() - this->_viewSent.width()) + std::abs(view.height() - this->_viewSent.height()) > 0.01) {
        this->_viewSent = view;
        this->_client.setView(view);
    }
    this->sendQuality_();
}

bool xdesk::ui::gui::ViewerWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (this->_screenArea && watched == this->_screenArea->viewport() && event->type() == QEvent::Resize) this->_viewTimer.start();
    return QMainWindow::eventFilter(watched, event);
}

void xdesk::ui::gui::ViewerWindow::openTerminal_(void)
{
    TerminalWidget* terminal = new TerminalWidget();
    std::uint8_t id = 0;

    if (!this->_client.permissions().value("terminal").toBool()) {
        QMessageBox::information(this, "Terminal", "The host did not allow terminals for this session.");
        delete terminal;
        return;
    }
    id = this->_client.openTerminal(80, 24);
    this->_terminals.insert(id, terminal);
    this->_tabs->addTab(terminal, Theme::icon("terminal"), "Terminal " + QString::number(id));
    this->_tabs->setCurrentWidget(terminal);
    QObject::connect(terminal, &TerminalWidget::input, this, [this, id](const QByteArray& data) {this->_client.terminalInput(id, data);});
    QObject::connect(terminal, &TerminalWidget::sizeChanged, this, [this, id](const int cols, const int rows) {this->_client.resizeTerminal(id, cols, rows);});
    QObject::connect(terminal, &TerminalWidget::titleChanged, this, [this, terminal](const QString& title) {this->_tabs->setTabText(this->_tabs->indexOf(terminal), title.left(30));});
    terminal->setFocus();
}
