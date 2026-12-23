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
##  @file devices.cpp

File Description:
##  Devices page: paired devices and bans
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
#include <QInputDialog>
#include <QMessageBox>
#include <QVBoxLayout>
#include <functional>
#include <QDateTime>

//----------------------------------------------------------------//
// Devices
QWidget* xdesk::ui::gui::HostWindow::buildDevices_(void)
{
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    QPushButton* trust = make_button("Trust", "", "shield");
    QPushButton* untrust = make_button("Untrust", "ghost");
    QPushButton* unban = make_button("Unban", "primary", "lock");
    QPushButton* forget = make_button("Forget", "danger");
    QPushButton* unbanAddress = make_button("Unban address", "primary", "lock");
    QWidget* devicesBody = nullptr;
    QWidget* addressesBody = nullptr;
    QFrame* devicesCard = make_panel("Known devices", devicesBody, {trust, untrust, forget, unban});
    QFrame* addressesCard = make_panel("Banned addresses", addressesBody, {unbanAddress});
    QVBoxLayout* devicesLayout = new QVBoxLayout(devicesBody);
    QVBoxLayout* addressesLayout = new QVBoxLayout(addressesBody);
    std::function<QString(QTableWidget*)> selected = [](QTableWidget* table) {
        const QList<QTableWidgetItem*> items = table->selectedItems();
        return items.isEmpty() ? QString() : items.front()->data(Qt::UserRole).toString();
    };

    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(16);
    layout->addWidget(make_page_head("Devices", "Trusted devices reconnect without a code. Banned devices and addresses are refused until you unban them here, on this PC."));
    this->_lockInfo = make_label("", "");
    this->_lockInfo->setWordWrap(true);
    layout->addWidget(this->_lockInfo);
    devicesLayout->setContentsMargins(0, 0, 0, 0);
    this->_devices = make_table({"Device", "Client", "OS", "Last address", "State", "Sessions", "Last seen", "Reason"});
    devicesLayout->addWidget(this->_devices);
    layout->addWidget(devicesCard, 2);
    addressesLayout->setContentsMargins(0, 0, 0, 0);
    this->_addresses = make_table({"Address", "Reason", "Since", "Until"});
    addressesLayout->addWidget(this->_addresses);
    layout->addWidget(addressesCard, 1);
    this->_localButtons = {trust, untrust, unban, forget, unbanAddress};
    QObject::connect(trust, &QPushButton::clicked, this, [this, selected]() {
        const QString id = selected(this->_devices);
        if (!id.isEmpty() && this->confirmLocal_("Trust this device? It will connect without a code (one code first when its key was erased by a ban: no approval asked).", false)) (void)this->_host.setTrusted(id, true);
    });
    QObject::connect(untrust, &QPushButton::clicked, this, [this, selected]() {
        const QString id = selected(this->_devices);
        if (!id.isEmpty()) (void)this->_host.setTrusted(id, false);
    });
    QObject::connect(unban, &QPushButton::clicked, this, [this, selected]() {
        const QString id = selected(this->_devices);
        if (!id.isEmpty() && this->confirmLocal_("Unban this device?", true)) (void)this->_host.unban(id);
    });
    QObject::connect(forget, &QPushButton::clicked, this, [this, selected]() {
        const QString id = selected(this->_devices);
        const bool banned = this->_host.registry().isBanned(id);
        if (!id.isEmpty() && this->confirmLocal_(banned ? "Forget this banned device? Its ban is lifted too." : "Forget this device? It will need a code again.", banned)) (void)this->_host.forget(id);
    });
    QObject::connect(unbanAddress, &QPushButton::clicked, this, [this, selected]() {
        const QString address = selected(this->_addresses);
        if (!address.isEmpty() && this->confirmLocal_("Unban the address " + address + "?", true)) (void)this->_host.unbanAddress(address);
    });
    return page;
}

void xdesk::ui::gui::HostWindow::refreshDevices_(void)
{
    const QList<security::Device>& devices = this->_host.registry().devices();
    const QList<security::AddressBan>& addresses = this->_host.registry().addresses();

    this->_devices->setRowCount(static_cast<int>(devices.size()));
    for (int i = 0; i < devices.size(); ++i) {
        const security::Device& d = devices[i];
        const QStringList cells = {d.name, d.kind, d.os, d.address, d.banned ? "banned" : (d.trusted ? (d.secret.isEmpty() ? "trusted · code once" : "trusted") : "known"), QString::number(d.sessions), QDateTime::fromMSecsSinceEpoch(d.seen).toString("yyyy-MM-dd HH:mm"), d.banReason};
        for (int col = 0; col < cells.size(); ++col) {
            QTableWidgetItem* item = new QTableWidgetItem(cells[col]);
            item->setData(Qt::UserRole, d.id);
            if (col == 4) item->setForeground(d.banned ? Theme::palette().danger : (d.trusted ? Theme::palette().success : Theme::palette().muted));
            this->_devices->setItem(i, col, item);
        }
    }
    this->_addresses->setRowCount(static_cast<int>(addresses.size()));
    for (int i = 0; i < addresses.size(); ++i) {
        const security::AddressBan& a = addresses[i];
        const QStringList cells = {a.address, a.reason, QDateTime::fromMSecsSinceEpoch(a.since).toString("yyyy-MM-dd HH:mm"), a.until == 0 ? "local unban" : QDateTime::fromMSecsSinceEpoch(a.until).toString("yyyy-MM-dd HH:mm")};
        for (int col = 0; col < cells.size(); ++col) {
            QTableWidgetItem* item = new QTableWidgetItem(cells[col]);
            item->setData(Qt::UserRole, a.address);
            this->_addresses->setItem(i, col, item);
        }
    }
    this->refreshLock_();
}

void xdesk::ui::gui::HostWindow::refreshLock_(void)
{
    const bool locked = this->_host.localActionsLocked();

    for (QPushButton* button: this->_localButtons)
        button->setEnabled(!locked);
    if (this->_settingsSave) this->_settingsSave->setEnabled(!locked);
    this->_lockInfo->setText(locked ? "Locked: a remote session controls this PC or has a terminal. Trust, unban and settings need the person in front of the PC: stop the remote control first." : "");
    set_tone(this->_lockInfo, locked ? "warning" : "");
}

bool xdesk::ui::gui::HostWindow::confirmLocal_(const QString& question, const bool unban)
{
    bool ok = false;
    QString typed;

    if (this->_host.localActionsLocked()) {
        QMessageBox::warning(this, "Locked", "A remote session controls this PC or has a terminal: this action needs the person in front of the PC.");
        return false;
    }
    if (!unban) return QMessageBox::question(this, "xdesk", question) == QMessageBox::Yes && !this->_host.localActionsLocked();

    // Lifting a ban: the word typed (a click alone could be a mistake)
    typed = QInputDialog::getText(this, "Unban", question + "\n\nType " + XDESK_UNBAN_WORD + " to confirm:", QLineEdit::Normal, "", &ok);
    if (!ok) return false;
    if (typed.trimmed().compare(XDESK_UNBAN_WORD, Qt::CaseInsensitive) != 0) {
        QMessageBox::warning(this, "Unban", "Not confirmed: nothing was changed.");
        return false;
    }
    return !this->_host.localActionsLocked();
}
