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
##  @file connect.cpp

File Description:
##  Connect page: hosts found, recent ones and connection states
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/gui/viewer/ViewerWindow.hpp"
#include "xdesk/ui/gui/theme/Theme.hpp"
#include "xdesk/net/Exposure.hpp"
#include "xdesk/core/Config.hpp"
#include <QJsonDocument>
#include <QJsonObject>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QStatusBar>
#include <QPointer>
#include <QThread>
#include <QFile>
#include <QDir>

// The viewer keeps its theme next to the known hosts (config.json belongs to the host)
static void save_viewer_theme(const QString& theme)
{
    QFile file(xdesk::core::Config::configDir() + "/viewer.json");

    (void)QDir().mkpath(xdesk::core::Config::configDir());
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) (void)file.write(QJsonDocument(QJsonObject{{"theme", theme}}).toJson());
}

QWidget* xdesk::ui::gui::ViewerWindow::buildConnect_(void)
{
    QWidget* page = new QWidget();
    QHBoxLayout* outer = new QHBoxLayout(page);
    QFrame* card = new QFrame();
    QVBoxLayout* layout = new QVBoxLayout(card);
    QFormLayout* form = new QFormLayout();
    QLabel* logo = new QLabel();
    QLabel* title = new QLabel("Connect to a PC");
    QLabel* hint = new QLabel("Ask the person in front of the PC for its address and its code (xdesk panel, Overview).");
    QHBoxLayout* foundHead = new QHBoxLayout();
    QPushButton* scan = new QPushButton(Theme::icon("scan"), "Scan the LAN");
    QWidget* themes = Theme::switcher(save_viewer_theme);

    card->setObjectName("card");
    card->setProperty("accent", true);
    card->setMaximumWidth(520);
    scan->setProperty("icon", "scan");
    layout->setContentsMargins(30, 26, 30, 26);
    layout->setSpacing(12);
    logo->setPixmap(Theme::logo(44));
    title->setObjectName("title");
    hint->setObjectName("muted");
    hint->setWordWrap(true);
    layout->addWidget(logo);
    layout->addWidget(title);
    layout->addWidget(hint);
    this->_host = new QLineEdit();
    this->_host->setPlaceholderText("192.168.1.20 or my-pc.ts.net");
    this->_port = new QSpinBox();
    this->_port->setRange(1, 65535);
    this->_port->setValue(XDESK_DEFAULT_PORT);
    this->_code = new QLineEdit();
    this->_code->setPlaceholderText("empty if trusted");
    this->_code->setObjectName("codeInput");
    this->_remember = new QCheckBox("Remember this device (the host decides to trust it)");
    this->_remember->setChecked(true);
    this->_viewOnly = new QCheckBox("View only (never send keyboard / mouse)");
    form->addRow("Address", this->_host);
    form->addRow("Port", this->_port);
    form->addRow("Code", this->_code);
    layout->addLayout(form);
    layout->addWidget(this->_remember);
    layout->addWidget(this->_viewOnly);
    this->_connectError = new QLabel();
    this->_connectError->setProperty("tone", "danger");
    this->_connectError->setWordWrap(true);
    layout->addWidget(this->_connectError);
    this->_connect = new QPushButton(Theme::icon("screen", Theme::palette().accentText), "Connect");
    this->_connect->setProperty("kind", "primary");
    this->_connect->setProperty("icon", "screen");
    layout->addWidget(this->_connect);
    QLabel* hosts = new QLabel("HOSTS");
    hosts->setObjectName("subtitle");
    foundHead->addWidget(hosts);
    foundHead->addStretch();
    foundHead->addWidget(scan);
    layout->addLayout(foundHead);
    this->_found = new QListWidget();
    this->_found->setMaximumHeight(150);
    this->_found->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); // a long name is cut with "...", whole in its tooltip
    layout->addWidget(this->_found);
    layout->addSpacing(6);
    layout->addWidget(themes);
    QVBoxLayout* column = new QVBoxLayout();
    column->addStretch();
    column->addWidget(card);
    column->addStretch(2);
    outer->addStretch();
    outer->addLayout(column);
    outer->addStretch();
    QObject::connect(this->_connect, &QPushButton::clicked, this, &ViewerWindow::startConnection_);
    QObject::connect(this->_code, &QLineEdit::returnPressed, this, &ViewerWindow::startConnection_);
    QObject::connect(scan, &QPushButton::clicked, this, &ViewerWindow::scan_);
    QObject::connect(this->_found, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        this->_host->setText(item->data(Qt::UserRole).toString());
        this->_port->setValue(item->data(Qt::UserRole + 1).toInt());
        this->_code->setFocus();
    });
    return page;
}

void xdesk::ui::gui::ViewerWindow::loadRecent_(void)
{
    QFile file(client::Client::knownHostsPath());
    const QJsonObject hosts = file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();

    this->_found->clear();
    for (QJsonObject::const_iterator it = hosts.constBegin(); it != hosts.constEnd(); ++it) {
        const QJsonObject entry = it.value().toObject();
        QListWidgetItem* item = new QListWidgetItem(Theme::icon(entry.contains("secret") ? "shield" : "screen"), entry.value("name").toString(it.key()) + "   " + it.key() + (entry.contains("secret") ? "   (trusted device)" : ""));
        item->setToolTip(item->text());
        item->setData(Qt::UserRole, it.key().section(':', 0, -2));
        item->setData(Qt::UserRole + 1, it.key().section(':', -1).toInt());
        this->_found->addItem(item);
    }
}

void xdesk::ui::gui::ViewerWindow::scan_(void)
{
    QPointer<ViewerWindow> self = this;
    QThread* thread = QThread::create([self]() {
        const QList<net::Discovered> found = net::Exposure::scan(2500);

        // Back to the ui thread
        if (!self) return;
        QMetaObject::invokeMethod(self, [self, found]() {
            if (!self) return;
            for (const net::Discovered& d: found) {
                QListWidgetItem* item = new QListWidgetItem(Theme::icon("scan"), d.name + "   " + d.host + ":" + QString::number(d.port) + "   id " + d.fingerprint);
                item->setToolTip(item->text());
                item->setData(Qt::UserRole, d.host);
                item->setData(Qt::UserRole + 1, d.port);
                self->_found->insertItem(0, item);
            }
            self->statusBar()->showMessage(QString::number(found.size()) + " host(s) found on the LAN", 4000);
        }, Qt::QueuedConnection);
    });

    this->statusBar()->showMessage("Scanning the LAN...", 3000);
    QObject::connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

void xdesk::ui::gui::ViewerWindow::startConnection_(void)
{
    client::Options options;

    options.host = this->_host->text().trimmed();
    options.port = static_cast<quint16>(this->_port->value());
    options.code = this->_code->text().trimmed();
    options.remember = this->_remember->isChecked();
    options.viewOnly = this->_viewOnly->isChecked();
    options.kind = net::ClientKind::Gui;
    if (options.host.isEmpty()) {this->_connectError->setText("Type the address of the host."); return;}
    this->_connectError->clear();
    this->connectNow(options);
}

void xdesk::ui::gui::ViewerWindow::connectNow(const client::Options& options)
{
    this->_host->setText(options.host);
    this->_port->setValue(options.port);
    this->_viewOnly->setChecked(options.viewOnly);
    this->_waiting->setText("Connecting to " + options.host + "...");
    this->_pages->setCurrentIndex(1);
    this->_client.connectToHost(options);
}

void xdesk::ui::gui::ViewerWindow::onState_(const client::State state)
{
    switch (state) {
        case client::State::Connecting:     this->_waiting->setText("Connecting (TLS 1.3, post-quantum key exchange)..."); this->_pages->setCurrentIndex(1); break;
        case client::State::Verifying:      this->_waiting->setText("Checking the identity of the host..."); break;
        case client::State::Authenticating: this->_waiting->setText("Authenticating (Argon2id proof of the code)..."); break;
        case client::State::Pending:        this->_waiting->setText("Waiting for the person in front of the PC to accept..."); break;
        case client::State::Active:
            this->setWindowTitle("xdesk - " + this->_client.hostName());
            this->_pages->setCurrentIndex(2);
            this->_screen->setFocus();
            this->_qualitySent.clear(); // a new session: the host knows nothing of the last one
            this->_viewSent = QRectF(0.0, 0.0, 1.0, 1.0);
            this->_viewTimer.start();
            break;
        default: break;
    }
}
