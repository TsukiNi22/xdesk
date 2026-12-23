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
##  @file sessions.cpp

File Description:
##  Sessions page: live sessions, approvals and terminal mirrors
\**************************************************************/

#ifdef _WIN32
    #include <windows.h>
#endif
#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/gui/host/HostWindow.hpp"
#include "xdesk/ui/gui/host/Widgets.hpp"
#include "xdesk/security/Crypto.hpp"
#include "xdesk/video/AvCodec.hpp"
#include "xdesk/video/H264.hpp"
#include "xdesk/ui/gui/theme/Theme.hpp"
#include <qrcodegen/qrcodegen.hpp>
#include <QInputDialog>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QDateTime>
#include <QSplitter>
#include <QDialog>
#include <QFont>

//----------------------------------------------------------------//
// Sessions
QWidget* xdesk::ui::gui::HostWindow::buildSessions_(void)
{
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    QSplitter* splitter = new QSplitter(Qt::Vertical, page);
    QWidget* listBody = nullptr;
    QWidget* detailBody = nullptr;
    QHBoxLayout* perms = new QHBoxLayout();
    QPushButton* kick = make_button("Disconnect", "", "power");
    QPushButton* ban = make_button("Ban", "danger", "lock");
    QFrame* listCard = make_panel("Connected devices", listBody);
    QFrame* detailCard = make_panel("Select a session", detailBody, {kick, ban}, &this->_detailTitle);
    QVBoxLayout* listLayout = new QVBoxLayout(listBody);
    QVBoxLayout* detailLayout = new QVBoxLayout(detailBody);
    QTabWidget* tabs = new QTabWidget();

    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(16);
    layout->addWidget(make_page_head("Sessions", "Everything each connected device does, live. Select a session to see its inputs and terminals."));
    listLayout->setContentsMargins(0, 0, 0, 0);
    this->_sessions = make_table({"Device", "Client", "Address", "State", "Mode", "Rights", "FPS", "Latency", "Kbit/s", "Since", "Last activity"});
    listLayout->addWidget(this->_sessions);
    splitter->setObjectName("gap");
    splitter->setHandleWidth(14);
    splitter->setChildrenCollapsible(false);
    splitter->addWidget(listCard);
    QObject::connect(this->_sessions, &QTableWidget::itemSelectionChanged, this, [this]() {
        const QList<QTableWidgetItem*> items = this->_sessions->selectedItems();
        this->selectSession_(items.isEmpty() ? QString() : items.front()->data(Qt::UserRole).toString());
    });

    // Detail
    detailLayout->setContentsMargins(0, 0, 0, 0);
    detailLayout->setSpacing(0);
    this->_detailInfo = make_label("", "muted");
    this->_detailInfo->setWordWrap(true);
    this->_detailInfo->setContentsMargins(16, 12, 16, 4);
    detailLayout->addWidget(this->_detailInfo);
    this->_permView = new QCheckBox("See the screen");
    this->_permControl = new QCheckBox("Control keyboard && mouse");
    this->_permTerminal = new QCheckBox("Open terminals");
    this->_permClipboard = new QCheckBox("Clipboard");
    perms->setContentsMargins(16, 8, 16, 12);
    perms->setSpacing(22);
    for (QCheckBox* box: {this->_permView, this->_permControl, this->_permTerminal, this->_permClipboard}) {
        perms->addWidget(box);
        QObject::connect(box, &QCheckBox::clicked, this, [this]() {
            host::Permissions p;
            p.view = this->_permView->isChecked();
            p.control = this->_permControl->isChecked();
            p.terminal = this->_permTerminal->isChecked();
            p.clipboard = this->_permClipboard->isChecked();
            this->_host.setPermissions(this->_selected, p);
        });
    }
    perms->addStretch();
    detailLayout->addLayout(perms);
    this->_activity = new QPlainTextEdit();
    this->_activity->setReadOnly(true);
    this->_activity->setMaximumBlockCount(2000);
    this->_activity->setFont(QFont(Theme::monospaceFamily(), 10));
    tabs->setDocumentMode(true);
    tabs->addTab(this->_activity, Theme::icon("control"), "Live activity");
    this->_mirrorTabs = new QTabWidget();
    this->_mirrorTabs->setDocumentMode(true);
    tabs->addTab(this->_mirrorTabs, Theme::icon("terminal"), "Terminals");
    detailLayout->addWidget(tabs, 1);
    this->_detail = detailCard;
    this->_detail->setEnabled(false);
    splitter->addWidget(detailCard);
    splitter->setStretchFactor(0, 2);
    splitter->setStretchFactor(1, 3);
    layout->addWidget(splitter, 1);
    QObject::connect(kick, &QPushButton::clicked, this, [this]() {if (!this->_selected.isEmpty()) this->_host.kick(this->_selected);});
    QObject::connect(ban, &QPushButton::clicked, this, [this]() {
        bool ok = false;
        const QString reason = QInputDialog::getText(this, "Ban this device", "Reason (kept in the logs):", QLineEdit::Normal, "Banned by the host", &ok);
        if (ok && !this->_selected.isEmpty()) this->_host.ban(this->_selected, reason);
    });
    return page;
}

int xdesk::ui::gui::HostWindow::sessionRow_(const QString& id) const
{
    for (int row = 0; row < this->_sessions->rowCount(); ++row)
        if (this->_sessions->item(row, 0) && this->_sessions->item(row, 0)->data(Qt::UserRole).toString() == id) return row;
    return -1;
}

void xdesk::ui::gui::HostWindow::refreshSession_(host::Session* session)
{
    static const char* STATES[] = {"authenticating", "waiting approval", "active", "closed"};
    const host::Permissions& p = session->permissions();
    const host::Stats& st = session->stats();
    QStringList rights;
    int row = this->sessionRow_(session->id());
    QStringList cells;

    if (p.view) rights << "view";
    if (p.control) rights << "control";
    if (p.terminal) rights << "terminal";
    if (p.clipboard) rights << "clipboard";
    cells << session->name() << net::client_kind_name(session->kind()) << session->address() << STATES[static_cast<int>(session->state())]
        << session->mode() + " · " + this->_host.transport(session->id()) << rights.join(", ") << QString::number(st.fps) << (st.latency >= 0 ? QString::number(st.latency) + " ms" : "-")
        << QString::number(st.kbps) << since_text(session->since()) << session->lastActivity();
    if (row < 0) {
        row = this->_sessions->rowCount();
        this->_sessions->insertRow(row);
    }
    for (int col = 0; col < cells.size(); ++col) {
        QTableWidgetItem* item = this->_sessions->item(row, col);
        if (!item) {item = new QTableWidgetItem(); this->_sessions->setItem(row, col, item);}
        item->setText(cells[col]);
        item->setData(Qt::UserRole, session->id());
    }
    if (session->id() == this->_selected) this->refreshDetail_();
}

void xdesk::ui::gui::HostWindow::selectSession_(const QString& id)
{
    this->_selected = id;
    this->_activity->clear();
    while (this->_mirrorTabs->count() > 0)
        this->_mirrorTabs->removeTab(0);
    if (!id.isEmpty()) {
        this->_activity->setPlainText(this->_activityLog.value(id).join('\n'));
        for (QHash<QString, TerminalWidget*>::const_iterator it = this->_mirrors.cbegin(); it != this->_mirrors.cend(); ++it)
            if (it.key().startsWith(id + "/")) this->_mirrorTabs->addTab(it.value(), "Terminal " + it.key().section('/', 1));
    }
    this->refreshDetail_();
}

void xdesk::ui::gui::HostWindow::refreshDetail_(void)
{
    host::Session* s = this->_host.session(this->_selected);
    const bool locked = s && s->state() != host::State::Active;

    this->_detail->setEnabled(s != nullptr);
    if (!s) {this->_detailTitle->setText("Select a session"); this->_detailInfo->clear(); return;}
    this->_detailTitle->setText(s->name() + "  ·  " + net::client_kind_name(s->kind()) + "  ·  " + s->address());
    this->_detailInfo->setText("OS " + s->os() + "  ·  device " + (s->deviceId().isEmpty() ? "-" : s->deviceId()) + "  ·  " + QString::number(s->stats().inputs) + " inputs  ·  " + QString::number(s->stats().bytesOut / 1024) + " KiB sent" + (s->userAgent().isEmpty() ? "" : "\n" + s->userAgent()));
    for (QCheckBox* box: {this->_permView, this->_permControl, this->_permTerminal, this->_permClipboard})
        box->setEnabled(!locked);
    this->_permView->setChecked(s->permissions().view);
    this->_permControl->setChecked(s->permissions().control);
    this->_permTerminal->setChecked(s->permissions().terminal);
    this->_permClipboard->setChecked(s->permissions().clipboard);
}

void xdesk::ui::gui::HostWindow::pushActivity_(const QString& session, const QString& line)
{
    QStringList& lines = this->_activityLog[session];
    const QString stamped = QDateTime::currentDateTime().toString("HH:mm:ss.zzz") + "  " + line;

    // Mouse moves replace the previous move line (the feed stays readable)
    if (line.startsWith("mouse ") && !lines.isEmpty() && lines.back().mid(14).startsWith("mouse ")) lines.back() = stamped;
    else lines.append(stamped);
    if (lines.size() > 2000) lines.removeFirst();
    if (session != this->_selected) return;
    if (line.startsWith("mouse ")) this->_activity->setPlainText(lines.join('\n'));
    else this->_activity->appendPlainText(stamped);
    this->_activity->moveCursor(QTextCursor::End);
}

xdesk::ui::gui::TerminalWidget* xdesk::ui::gui::HostWindow::mirror_(const QString& session, const std::uint8_t id)
{
    const QString key = session + "/" + QString::number(id);
    TerminalWidget* widget = this->_mirrors.value(key);

    if (widget) return widget;
    widget = new TerminalWidget();
    widget->setReadOnly(true);
    this->_mirrors.insert(key, widget);
    if (session == this->_selected) this->_mirrorTabs->addTab(widget, "Terminal " + QString::number(id));
    return widget;
}

void xdesk::ui::gui::HostWindow::showApproval_(host::Session* session)
{
    QDialog* dialog = new QDialog(this);
    QVBoxLayout* layout = new QVBoxLayout(dialog);
    QHBoxLayout* buttons = new QHBoxLayout();
    QPushButton* refuse = make_button("Refuse", "danger");
    QPushButton* accept = make_button("Accept", "");
    QPushButton* trust = make_button("Accept && trust", "primary", "shield");
    QLabel* countdown = make_label("", "muted");
    QTimer* timer = new QTimer(dialog);
    const QString id = session->id();
    int* left = new int(30);

    dialog->setWindowTitle("Incoming connection");
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setMinimumWidth(460);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(10);
    layout->addWidget(make_label("Someone wants to connect", "title"));
    layout->addWidget(make_label("<b>" + session->name().toHtmlEscaped() + "</b><br>" + net::client_kind_name(session->kind()) + " · " + session->os().toHtmlEscaped() + " · " + session->address()));
    layout->addWidget(make_label("They typed the right code. Accept only if you expect this connection.", "muted"));
    layout->addWidget(countdown);
    buttons->addWidget(refuse);
    buttons->addStretch();
    buttons->addWidget(accept);
    buttons->addWidget(trust);
    layout->addLayout(buttons);
    QObject::connect(refuse, &QPushButton::clicked, dialog, [this, dialog, id]() {this->_host.approve(id, false); dialog->close();});
    QObject::connect(accept, &QPushButton::clicked, dialog, [this, dialog, id]() {this->_host.approve(id, true, false); dialog->close();});
    QObject::connect(trust, &QPushButton::clicked, dialog, [this, dialog, id]() {this->_host.approve(id, true, true); dialog->close();});
    QObject::connect(session, &host::Session::closed, dialog, &QDialog::close);
    QObject::connect(dialog, &QObject::destroyed, [left]() {delete left;});
    QObject::connect(timer, &QTimer::timeout, dialog, [this, dialog, countdown, left, id]() {
        countdown->setText("Refused automatically in " + QString::number(*left) + " s");
        if ((*left)-- > 0) return;
        this->_host.approve(id, false);
        dialog->close();
    });
    timer->start(1000);
    countdown->setText("Refused automatically in 30 s");
    if (this->_tray) this->_tray->showMessage("Incoming connection", session->name() + " (" + session->address() + ") wants to connect", QSystemTrayIcon::Warning, 8000);
    this->showNormal();
    this->raise();
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}

void xdesk::ui::gui::HostWindow::showTamper_(const QString& session, const QString& reason)
{
    host::Session* s = this->_host.session(session);
    const QString who = s ? s->name() + " (" + s->address() + ")" : "A session";

    this->_bannerText->setText(who + " tried to change or stop xdesk and was " + (this->_host.config().settings().banOnTamper ? "banned" : "disconnected") + ".\n" + reason);
    this->_banner->show();
    if (this->_tray) this->_tray->showMessage("Tampering attempt blocked", who + ": " + reason, QSystemTrayIcon::Critical, 10000);
}
