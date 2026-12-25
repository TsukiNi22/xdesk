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
##  @file overview.cpp

File Description:
##  Overview page: pairing code, endpoints and QR code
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
#include <QButtonGroup>
#include <QFormLayout>
#include <QMessageBox>
#include <QToolButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <functional>
#include <QClipboard>
#include <algorithm>
#include <QHostInfo>
#include <QDialog>
#include <QUrl>

// One entry per address (data = endpoint * 2 + 1 for its numeric address when the link has a name), returns the one selected first
static int add_qr_addresses(QComboBox* address, const QList<xdesk::net::Endpoint>& endpoints, const int endpoint)
{
    int first = -1;

    for (int i = 0; i < endpoints.size(); ++i) {
        const QString host = QUrl(endpoints[i].url).host();
        if (i == endpoint || (endpoint < 0 && first < 0 && xdesk::ui::gui::endpoint_kind(endpoints[i]) != "local")) first = address->count();
        address->addItem(endpoints[i].label + "  ·  " + host, i * 2);
        if (!endpoints[i].ip.isEmpty() && endpoints[i].ip != host) address->addItem(endpoints[i].label + "  ·  " + endpoints[i].ip, i * 2 + 1);
    }
    return first;
}

// App link (xdesk://, pinned fingerprint) | browser link (https://, web client), app = the app button (checked)
static QWidget* make_qr_target(QDialog* dialog, QButtonGroup* group, QToolButton*& app)
{
    QWidget* target = new QWidget(dialog);
    QHBoxLayout* targetLayout = new QHBoxLayout(target);
    QToolButton* browser = new QToolButton(target);

    app = new QToolButton(target);
    target->setObjectName("segmented");
    target->setAttribute(Qt::WA_StyledBackground, true);
    targetLayout->setContentsMargins(1, 1, 1, 1);
    targetLayout->setSpacing(0);
    app->setText("xdesk app (Android)");
    browser->setText("Browser");
    for (QToolButton* button: {app, browser}) {
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        group->addButton(button);
        targetLayout->addWidget(button);
    }
    app->setChecked(true);
    return target;
}

//----------------------------------------------------------------//
// Overview
void xdesk::ui::gui::HostWindow::fillCodeCard_(QWidget* codeBody)
{
    QVBoxLayout* codeLayout = new QVBoxLayout(codeBody);
    QPushButton* copy = make_button("Copy", "", "copy");
    QPushButton* rotate = make_button("New code", "ghost", "refresh");
    QPushButton* qr = make_button("QR code", "", "qr");
    QHBoxLayout* codeButtons = nullptr;

    codeLayout->setContentsMargins(20, 16, 20, 18);
    codeLayout->setSpacing(8);
    codeLayout->addWidget(make_label("Give it to the person who connects: it works once, then changes", "muted"));
    this->_code = make_label("---", "code");
    codeLayout->addWidget(this->_code);
    this->_codeBar = new QProgressBar(codeBody);
    this->_codeBar->setTextVisible(false);
    this->_codeBar->setFixedHeight(3);
    codeLayout->addWidget(this->_codeBar);
    this->_codeTimer = make_label("", "muted");
    this->_codeTimer->setWordWrap(true);
    codeLayout->addWidget(this->_codeTimer);
    this->_fingerprint = make_label("", "muted");
    this->_fingerprint->setToolTip(security::fingerprint_text(this->_host.certificate().fingerprint()));
    codeLayout->addWidget(this->_fingerprint);
    codeLayout->addStretch();
    this->_codeActions = new QWidget(codeBody);
    codeButtons = new QHBoxLayout(this->_codeActions);
    codeButtons->setContentsMargins(0, 6, 0, 0);
    codeButtons->addWidget(copy);
    codeButtons->addWidget(qr);
    codeButtons->addWidget(rotate);
    codeButtons->addStretch();
    codeLayout->addWidget(this->_codeActions);
    copy->setToolTip("Copy the code");
    qr->setToolTip("Show a QR code to scan with a phone: it opens the xdesk app or the browser with the code filled in");
    QObject::connect(copy, &QPushButton::clicked, this, [this]() {QGuiApplication::clipboard()->setText(this->_host.code().display());});
    QObject::connect(qr, &QPushButton::clicked, this, [this]() {this->showQr_(-1);});
    QObject::connect(rotate, &QPushButton::clicked, this, [this]() {this->_host.rotateCode();});
}

void xdesk::ui::gui::HostWindow::fillStatusCard_(QWidget* statusBody)
{
    QFormLayout* statusLayout = new QFormLayout(statusBody);

    statusLayout->setContentsMargins(20, 16, 20, 18);
    statusLayout->setVerticalSpacing(12);
    statusLayout->setHorizontalSpacing(18);
    statusLayout->setLabelAlignment(Qt::AlignLeft | Qt::AlignTop);
    this->_statusCapture = make_label("-");
    this->_statusCapture->setWordWrap(true);
    this->_statusInput = make_label("-");
    this->_statusTls = make_label(security::tls_summary());
    this->_statusTls->setWordWrap(true);
    statusLayout->addRow(make_label("Screen", "muted"), this->_statusCapture);
    statusLayout->addRow(make_label("Input", "muted"), this->_statusInput);
    statusLayout->addRow(make_label("Encryption", "muted"), this->_statusTls);
}

// Addresses: one row per path, the exposure chooser in the header
QFrame* xdesk::ui::gui::HostWindow::buildEndpointsCard_(void)
{
    QWidget* endpointsBody = nullptr;
    QFrame* endpointsCard = nullptr;
    QVBoxLayout* endpointsLayout = nullptr;

    this->_exposure = make_exposure_box();
    endpointsCard = make_panel("Who can reach this PC", endpointsBody, {make_label("Open to", "muted"), this->_exposure});
    endpointsLayout = new QVBoxLayout(endpointsBody);
    endpointsLayout->setContentsMargins(0, 0, 0, 0);
    endpointsLayout->setSpacing(0);
    this->_exposureStatus = make_label("", "muted");
    this->_exposureStatus->setWordWrap(true);
    this->_exposureStatus->setContentsMargins(16, 12, 16, 10);
    endpointsLayout->addWidget(this->_exposureStatus);
    this->_endpointList = new QWidget(endpointsBody);
    new QVBoxLayout(this->_endpointList);
    this->_endpointList->layout()->setContentsMargins(0, 0, 0, 0);
    this->_endpointList->layout()->setSpacing(0);
    endpointsLayout->addWidget(this->_endpointList);
    endpointsLayout->addStretch();
    QObject::connect(this->_exposure, &QComboBox::activated, this, [this](const int) {
        core::Settings s = this->_host.config().settings();
        s.exposure = core::exposure_from(this->_exposure->currentData().toString());
        if (!this->_host.applySettings(s)) QMessageBox::warning(this, "Locked", "Settings cannot change while a remote session controls this PC or has a terminal.");
        this->loadSettings_();
    });
    return endpointsCard;
}

QWidget* xdesk::ui::gui::HostWindow::buildOverview_(void)
{
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    QHBoxLayout* top = new QHBoxLayout();
    QWidget* codeBody = nullptr;
    QWidget* statusBody = nullptr;
    QFrame* codeCard = make_panel("Connection code", codeBody);
    QFrame* statusCard = make_panel("Status", statusBody);

    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(16);
    this->_shareState = make_label("", "pill");
    layout->addWidget(make_page_head("Overview", "", this->_shareState, &this->_identity));

    // Code
    codeCard->setProperty("accent", true);
    this->fillCodeCard_(codeBody);
    this->fillStatusCard_(statusBody);
    top->setSpacing(16);
    top->addWidget(codeCard, 3);
    top->addWidget(statusCard, 2);
    layout->addLayout(top);

    layout->addWidget(this->buildEndpointsCard_());
    layout->addStretch(1);
    return page;
}

void xdesk::ui::gui::HostWindow::refreshOverview_(void)
{
    const security::PairingCode& code = this->_host.code();
    const bool on = this->_host.isSharing();
    const int left = code.secondsLeft();
    const int lifetime = std::max(1, this->_host.config().settings().codeLifetime);
    const net::Tailnet& tailnet = this->_host.exposure().tailnet();
    QString identity = "This PC is <b>" + QHostInfo::localHostName().toHtmlEscaped() + "</b>";
    int active = 0;

    this->refreshShare_();
    this->_code->setText(on ? code.display() : "OFF");
    this->_codeBar->setVisible(on && left >= 0);
    this->_codeBar->setRange(0, lifetime);
    this->_codeBar->setValue(std::max(0, left));
    if (!on) this->_codeTimer->setText("Nobody can connect while sharing is off. Start sharing (bottom left) to get a code.");
    else this->_codeTimer->setText(left >= 0 ? "Changes in " + QString::number(left / 60) + ":" + QString::number(left % 60).rightJustified(2, '0') + ", and after each use" : "Changes after each use");
    this->_fingerprint->setText("Host identity " + security::fingerprint_short(this->_host.certificate().fingerprint()) + "  (the native clients show the same one)");
    if (!on) this->_statusCapture->setText("off");
    else this->_statusCapture->setText(this->_host.captureBackend().isEmpty() ? QString("idle, starts with the first viewer") : this->_host.captureBackend());
    set_tone(this->_statusCapture, !on || this->_host.captureBackend().isEmpty() ? "muted" : (this->_host.captureBackend().startsWith("none") ? "danger" : "success"));
    this->_statusInput->setText(!on ? QString("off") : (!this->_host.inputError().isEmpty() ? "unavailable" : (this->_host.captureBackend().isEmpty() ? QString("idle") : this->_host.inputBackend())));
    this->_statusInput->setToolTip(this->_host.inputError());
    set_tone(this->_statusInput, !on ? "muted" : (!this->_host.inputError().isEmpty() ? "warning" : (this->_host.inputBackend() == "none" ? "muted" : "success")));
    if (on && this->_host.exposure().mode() == core::Exposure::Tailscale && tailnet.up && !tailnet.dns.isEmpty())
        identity += "  ·  on Tailscale it is <b>" + tailnet.dns.section('.', 0, 0).toHtmlEscaped() + "</b> (" + tailnet.dns.toHtmlEscaped() + ")";
    this->_identity->setText(identity);
    this->_exposure->setCurrentIndex(std::max(0, this->_exposure->findData(core::exposure_name(this->_host.config().settings().exposure))));
    this->_exposureStatus->setText(on ? this->_host.exposure().status() + "." : "Sharing is off: every path is closed. The choice above applies when sharing starts.");
    this->refreshEndpoints_();
    for (const host::Session* s: this->_host.sessions())
        active += s->state() == host::State::Active;
    if (!on) this->_statusSessions->setText("Not sharing: nobody can connect");
    else this->_statusSessions->setText(active == 0 ? "Sharing, no session yet" : QString::number(active) + (active == 1 ? " session connected" : " sessions connected"));
    if (this->_tray) this->_tray->setToolTip(on ? "xdesk - " + this->_statusSessions->text() + " - code " + code.display() : QString("xdesk - not sharing"));
}

void xdesk::ui::gui::HostWindow::refreshEndpoints_(void)
{
    const QList<net::Endpoint>& endpoints = this->_host.exposure().endpoints();
    const bool on = this->_host.isSharing();
    QLayout* layout = this->_endpointList->layout();
    QString key = on ? "on" : "off";

    // Rebuilt only when an address changes (the overview refreshes every second)
    for (const net::Endpoint& e: endpoints)
        key += "\n" + e.label + "|" + e.url + "|" + e.reach + "|" + e.host + "|" + e.ip + "|" + (e.endToEnd ? "1" : "0");
    if (key == this->_endpointKey) return;
    this->_endpointKey = key;
    while (QLayoutItem* item = layout->takeAt(0)) {
        if (item->widget()) item->widget()->deleteLater();
        delete item;
    }
    if (!on || endpoints.isEmpty()) {
        QLabel* empty = make_label(on ? "Looking for the addresses of this PC..." : "No address while sharing is off.", "muted");
        empty->setContentsMargins(16, 6, 16, 12);
        layout->addWidget(empty);
        if (!on) {
            QWidget* actions = new QWidget(this->_endpointList);
            QHBoxLayout* actionsLayout = new QHBoxLayout(actions);
            QPushButton* start = make_button("Start sharing", "primary", "power");
            actionsLayout->setContentsMargins(16, 0, 16, 16);
            actionsLayout->addWidget(start);
            actionsLayout->addStretch();
            QObject::connect(start, &QPushButton::clicked, this, &HostWindow::toggleSharing_);
            layout->addWidget(actions);
        }
        return;
    }
    for (int i = 0; i < endpoints.size(); ++i) {
        const net::Endpoint& e = endpoints[i];
        const QString urlHost = QUrl(e.url).host();
        QFrame* row = new QFrame(this->_endpointList);
        QHBoxLayout* rowLayout = new QHBoxLayout(row);
        QVBoxLayout* texts = new QVBoxLayout();
        QLabel* tag = make_label(e.label.toUpper(), "tag");
        QLabel* address = make_label(e.url, "address");
        QLabel* reach = make_label(e.reach);
        QPushButton* copy = make_button("", "ghost", "copy");
        QPushButton* qr = make_button("", "ghost", "qr");
        QStringList details = {e.reach};

        // <tag> <address / who can use it> <copy> <qr>
        if (e.host != urlHost) details << "xdesk connect " + e.host;
        if (!e.ip.isEmpty()) details << "IP " + e.ip;
        if (urlHost == this->_host.exposure().certificateName()) details << "certificate by Tailscale (no browser warning)";
        if (!e.endToEnd) details << "the relay decrypts the traffic";
        reach->setText(details.join("  ·  "));
        reach->setWordWrap(true);
        set_tone(reach, e.endToEnd ? "muted" : "warning");
        row->setObjectName("endpoint");
        row->setProperty("last", i == endpoints.size() - 1);
        row->setAttribute(Qt::WA_StyledBackground, true);
        row->setToolTip(endpoint_command(e) + "\n" + (e.endToEnd ? "Encrypted end to end (TLS 1.3 + ML-KEM)" : "The relay decrypts the traffic: prefer another path for sensitive work"));
        rowLayout->setContentsMargins(16, 10, 12, 10);
        rowLayout->setSpacing(14);
        tag->setProperty("kind", endpoint_kind(e));
        tag->setAlignment(Qt::AlignCenter);
        tag->setFixedWidth(92);
        texts->setSpacing(3);
        texts->addWidget(address);
        texts->addWidget(reach);
        copy->setToolTip("Copy " + e.url);
        qr->setToolTip("QR code of this address (with the code)");
        rowLayout->addWidget(tag, 0, Qt::AlignVCenter);
        rowLayout->addLayout(texts, 1);
        rowLayout->addWidget(copy);
        rowLayout->addWidget(qr);
        QObject::connect(copy, &QPushButton::clicked, this, [copy, url = e.url]() {
            QGuiApplication::clipboard()->setText(url);
            copy->setText("Copied");
            QTimer::singleShot(1500, copy, [copy]() {copy->setText("");});
        });
        QObject::connect(qr, &QPushButton::clicked, this, [this, i]() {this->showQr_(i);});
        layout->addWidget(row);
    }
}

void xdesk::ui::gui::HostWindow::drawQr_(const net::Endpoint& e, const bool app, const bool numeric, QLabel* image, QLabel* link, QLabel* hint)
{
    const QUrl url(e.url);
    const QString code = security::normalize_code(this->_host.code().display());
    // The app always gets the address: no SNI = the pinned certificate (a tailnet name gets the tailscale one)
    const QString host = (app || numeric) && !e.ip.isEmpty() ? e.ip : url.host();
    const QString hostPort = (host.contains(':') ? "[" + host + "]" : host) + ":" + QString::number(url.port(e.port));
    const bool trusted = host.endsWith(".ts.net", Qt::CaseInsensitive) && host == this->_host.exposure().certificateName();
    const QString text = app
        ? "xdesk://" + hostPort + "?fp=" + QString::fromLatin1(this->_host.certificate().fingerprint().toHex()) + "&code=" + code
        : "https://" + hostPort + "/?code=" + code;

    image->setPixmap(qr_pixmap(text, 300));
    link->setText(text.section('?', 0, 0) + "  ·  code " + this->_host.code().display()); // the fingerprint stays in the tooltip (too long to read)
    link->setToolTip(text);
    hint->setText(app
        ? "Android: the camera (or Google Lens) opens the xdesk app, which trusts this PC without asking. No app yet: use Browser, the web page offers it."
        : trusted ? "Any device of the tailnet: the camera opens the web client with the code (certificate issued by Tailscale, no warning)."
        : "Any phone: the camera opens the web client with the code. The browser warns once about the self-signed certificate: compare the host identity.");
}

void xdesk::ui::gui::HostWindow::showQr_(const int endpoint)
{
    QDialog* dialog = new QDialog(this);
    QVBoxLayout* layout = new QVBoxLayout(dialog);
    QComboBox* address = new QComboBox(dialog);
    QButtonGroup* group = new QButtonGroup(dialog);
    QToolButton* app = nullptr;
    QLabel* image = new QLabel(dialog);
    QLabel* link = make_label("", "mono");
    QLabel* hint = make_label("", "muted");
    QLabel* lead = make_label("The camera of the phone opens the link: the code is filled in, and the app also pins the identity of this PC.", "muted");
    QPushButton* copy = make_button("Copy the link", "ghost", "copy");
    QPushButton* close = make_button("Close", "ghost");
    QHBoxLayout* buttons = new QHBoxLayout();
    const QList<net::Endpoint> endpoints = this->_host.exposure().endpoints();
    std::function<void(void)> draw;

    if (!this->_host.isSharing() || endpoints.isEmpty()) {
        QMessageBox::information(this, "QR code", "Start sharing first: the QR code holds an address of this PC and the connection code.");
        dialog->deleteLater();
        return;
    }
    dialog->setWindowTitle("QR code - xdesk");
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setFixedWidth(440);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(10);
    layout->addWidget(make_label("Scan with a phone", "title"));
    lead->setWordWrap(true);
    layout->addWidget(lead);
    address->setCurrentIndex(std::max(0, add_qr_addresses(address, endpoints, endpoint)));
    layout->addWidget(address);

    QWidget* target = make_qr_target(dialog, group, app);
    layout->addWidget(target);
    image->setObjectName("qr");
    image->setAlignment(Qt::AlignCenter);
    layout->addWidget(image, 0, Qt::AlignHCenter);
    link->setWordWrap(true);
    link->setAlignment(Qt::AlignCenter);
    layout->addWidget(link);
    hint->setWordWrap(true);
    layout->addWidget(hint);
    buttons->addWidget(copy);
    buttons->addStretch();
    buttons->addWidget(close);
    layout->addLayout(buttons);
    draw = [this, address, app, image, link, hint, endpoints]() {
        const int data = address->currentData().toInt();
        this->drawQr_(endpoints.value(data / 2), app->isChecked(), data % 2 == 1, image, link, hint);
    };
    QObject::connect(address, &QComboBox::currentIndexChanged, dialog, [draw](const int) {draw();});
    QObject::connect(group, &QButtonGroup::buttonClicked, dialog, [draw](QAbstractButton*) {draw();});
    QObject::connect(&this->_host.code(), &security::PairingCode::changed, dialog, [draw](const QString&) {draw();}); // the code changes after each use
    QObject::connect(&this->_host, &host::Host::stateChanged, dialog, [this, dialog]() {if (!this->_host.isSharing()) dialog->close();});
    QObject::connect(close, &QPushButton::clicked, dialog, &QDialog::close);
    QObject::connect(copy, &QPushButton::clicked, dialog, [link]() {QGuiApplication::clipboard()->setText(link->toolTip());});
    draw();
    dialog->show();
}
