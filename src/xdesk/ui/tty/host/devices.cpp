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

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/security/Crypto.hpp"
#include "xdesk/ui/tty/host/HostTui.hpp"
#include "xdesk/ui/tty/ansi/Paint.hpp"
#include <QDateTime>
#include <algorithm>

void xdesk::ui::tty::HostTui::drawDevices_(const QRect& area)
{
    const int w = area.width();
    const QList<security::Device>& devices = this->_host.registry().devices();
    const QList<security::AddressBan>& addresses = this->_host.registry().addresses();
    const int total = static_cast<int>(devices.size() + addresses.size());
    const int selected = std::clamp(this->_device, 0, std::max(0, total - 1));
    const bool locked = this->_host.localActionsLocked();
    const int bansRows = std::max(1, static_cast<int>(addresses.size()));
    const int room = area.height() - (locked ? 1 : 0) - std::min(bansRows, 6) - 3;
    const int devicesH = std::clamp(static_cast<int>(devices.size()) + 3, 4, std::max(4, room));
    QRect inside = this->card_(QRect(1, area.top(), w - 2, devicesH), "Devices", QString::number(devices.size()) + " known");
    int y = inside.top();

    this->_canvas.text(inside.left(), y++, fit("DEVICE", 24) + " " + fit("CLIENT", 6) + " " + fit("OS", 10) + " " + fit("LAST ADDRESS", 16) + " " + fit("STATE", 10) + " " + fit("SESSIONS", 8) + " " + fit("LAST SEEN", 12) + " REASON", st(BORDER_TEXT, QColor(), true), inside.width());
    if (devices.isEmpty()) this->_canvas.text(inside.left(), y, "No device yet: every client that connects gets one (bans and trust follow it)", st(MUTED), inside.width());
    for (int i = 0; i < devices.size() && y <= inside.bottom(); ++i, ++y) {
        const security::Device& d = devices[i];
        const bool current = i == selected;
        const Style base = current ? st(QColor(), SELECTED) : st();
        const QColor color = d.banned ? BAD : (d.trusted ? GOOD : MUTED);
        if (current) this->select_(QRect(1, y, w - 2, 1));
        int x = this->_canvas.text(inside.left(), y, fit(d.name, 24) + " " + fit(d.kind, 6) + " " + fit(d.os, 10) + " " + fit(d.address, 16) + " ", st(QColor(), base.bg, current), inside.width());
        x = this->_canvas.text(x, y, fit(d.banned ? "⊘ banned" : (d.trusted ? (d.secret.isEmpty() ? "✓ code once" : "✓ trusted") : "· known"), 10) + " ", st(color, base.bg, true));
        this->_canvas.text(x, y, fit(QString::number(d.sessions), 8) + " " + fit(d.seen > 0 ? QDateTime::fromMSecsSinceEpoch(d.seen).toString("MM-dd HH:mm") : "-", 12) + " " + d.banReason, st(MUTED, base.bg), inside.right() - x + 1);
        this->_hits.append(Hit{QRect(1, y, w - 2, 1), [this, i]() {this->_device = i;}});
    }
    y = area.top() + devicesH;
    if (area.bottom() - y + 1 - (locked ? 1 : 0) < 3) {
        if (locked) this->_canvas.text(2, area.bottom(), "▲ Locked: a remote session controls this PC or has a terminal (trust / unban / forget need the person in front of it)", st(WARN, QColor(), true), w - 4);
        return;
    }
    inside = this->card_(QRect(1, y, w - 2, std::min(bansRows + 2, area.bottom() - y + 1 - (locked ? 1 : 0))), "Banned addresses");
    if (addresses.isEmpty()) this->_canvas.text(inside.left(), inside.top(), "none", st(MUTED));
    for (int i = 0; i < addresses.size() && inside.top() + i <= inside.bottom(); ++i) {
        const int row = inside.top() + i;
        const security::AddressBan& a = addresses[i];
        const int index = static_cast<int>(devices.size()) + i;
        const bool current = index == selected;
        const Style base = current ? st(QColor(), SELECTED) : st();
        if (current) this->select_(QRect(1, row, w - 2, 1));
        this->_canvas.text(inside.left(), row, fit(a.address, 24), st(BAD, base.bg, true));
        this->_canvas.text(inside.left() + 25, row, a.reason + " · since " + QDateTime::fromMSecsSinceEpoch(a.since).toString("MM-dd HH:mm") + (a.until ? " · until " + QDateTime::fromMSecsSinceEpoch(a.until).toString("HH:mm") : QString(" · until a local unban")), st(MUTED, base.bg), inside.width() - 25);
        this->_hits.append(Hit{QRect(1, row, w - 2, 1), [this, index]() {this->_device = index;}});
    }
    if (locked) this->_canvas.text(2, area.bottom(), "▲ Locked: a remote session controls this PC or has a terminal (trust / unban / forget need the person in front of it)", st(WARN, QColor(), true), w - 4);
}
