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
##  Sessions page: live sessions and terminal mirrors
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/tty/host/HostTui.hpp"
#include "xdesk/ui/tty/ansi/Paint.hpp"
#include "xdesk/net/Protocol.hpp"
#include <QDateTime>
#include <algorithm>

static QString ago(const qint64 ms)
{
    const qint64 s = std::max<qint64>(0, (QDateTime::currentMSecsSinceEpoch() - ms) / 1000);

    if (s < 60) return QString::number(s) + "s";
    if (s < 3600) return QString::number(s / 60) + "m" + QString::number(s % 60).rightJustified(2, '0');
    return QString::number(s / 3600) + "h" + QString::number((s / 60) % 60).rightJustified(2, '0');
}

static QString bytes_text(const qint64 bytes)
{
    if (bytes < 1024) return QString::number(bytes) + " B";
    if (bytes < 1024 * 1024) return QString::number(bytes / 1024) + " KB";
    return QString::number(static_cast<double>(bytes) / (1024.0 * 1024.0), 'f', 1) + " MB";
}

void xdesk::ui::tty::HostTui::drawSessions_(const QRect& area)
{
    const int w = area.width();
    const QList<host::Session*> sessions = this->ordered_();
    const int selected = std::clamp(this->_session, 0, std::max(0, static_cast<int>(sessions.size()) - 1));
    const int listRows = std::clamp(static_cast<int>(sessions.size()), 1, std::max(1, area.height() / 3));
    const int first = std::clamp(selected - listRows + 1, 0, std::max(0, static_cast<int>(sessions.size()) - listRows));
    QRect inside = this->card_(QRect(1, area.top(), w - 2, listRows + 3), "Sessions", QString::number(sessions.size()) + " connected");
    int y = inside.top();

    this->_canvas.text(inside.left(), y++, fit("DEVICE", 24) + " " + fit("CLIENT", 6) + " " + fit("ADDRESS", 16) + " " + fit("STATE", 9) + " " + fit("RIGHTS", 7) + " " + fit("FPS", 4) + " " + fit("LAT.", 6) + " " + fit("KBIT/S", 7) + " SINCE", st(BORDER_TEXT, QColor(), true), inside.width());
    if (sessions.isEmpty()) {
        this->_canvas.text(inside.left(), y, "No session yet: give the code and an address of the Overview page (or its QR code)", st(MUTED), inside.width());
        return;
    }
    for (int i = first; i < first + listRows && i < sessions.size(); ++i, ++y) {
        const host::Session* s = sessions[i];
        const host::Permissions& p = s->permissions();
        const bool current = i == selected;
        const Style base = current ? st(QColor(), SELECTED) : st();
        const bool waiting = s->state() == host::State::Pending;
        const QString state = waiting ? "WAITING" : (s->state() == host::State::Handshake ? "auth" : s->mode());
        const QString rights = QString(p.view ? "V" : "·") + (p.control ? "C" : "·") + (p.terminal ? "T" : "·") + (p.clipboard ? "P" : "·");
        if (current) this->select_(QRect(1, y, w - 2, 1));
        int x = this->_canvas.text(inside.left(), y, fit(s->name(), 24) + " " + fit(net::client_kind_name(s->kind()), 6) + " " + fit(s->address(), 16) + " ", st(QColor(), base.bg, current), inside.width());
        x = this->_canvas.text(x, y, fit((waiting ? "◌ " : (s->mode() == "control" ? "● " : "○ ")) + state, 9) + " ", st(waiting ? WARN : (s->mode() == "control" ? ACCENT : QColor()), base.bg, true));
        this->_canvas.text(x, y, fit(rights, 7) + " " + fit(QString::number(s->stats().fps), 4) + " " + fit(s->stats().latency >= 0 ? QString::number(s->stats().latency) + "ms" : "-", 6) + " " + fit(QString::number(s->stats().kbps), 7) + " " + ago(s->since()), st(MUTED, base.bg), inside.right() - x + 1);
        this->_hits.append(Hit{QRect(1, y, w - 2, 1), [this, i]() {this->_session = i;}});
    }
    y = area.top() + listRows + 3;

    // The selected one
    const host::Session* s = sessions[selected];
    const host::Permissions& p = s->permissions();
    const QStringList terminals = this->mirrorsOf_(s->id());
    if (area.bottom() - y + 1 < 5) return;
    inside = this->card_(QRect(1, y, w - 2, 5), s->name(), net::client_kind_name(s->kind()) + " · " + s->os() + " · " + s->address());
    y = inside.top();
    {
        int x = this->_canvas.text(inside.left(), y, "Rights  ", st(MUTED));
        const QList<std::tuple<QString, QString, bool>> toggles = {{"v", "view", p.view}, {"c", "control", p.control}, {"t", "terminal", p.terminal}, {"p", "clipboard", p.clipboard}};
        for (const std::tuple<QString, QString, bool>& t: toggles) {
            const int start = x;
            const QString key = std::get<0>(t);
            x = this->_canvas.text(x, y, (std::get<2>(t) ? " ● " : " ○ ") + std::get<1>(t) + " ", std::get<2>(t) ? st(DARK, ACCENT, true) : st(MUTED, BAR));
            x = this->_canvas.text(x, y, " " + key + "  ", st(BORDER_TEXT));
            this->_hits.append(Hit{QRect(start, y, x - start, 1), [this, key]() {this->pageKey_(key);}});
        }
    }
    this->_canvas.text(inside.left(), y + 1, "Mode " + s->mode() + " · video " + this->_host.transport(s->id()) + " · last input " + (s->lastInput() > 0 ? ago(s->lastInput()) + " ago" : QString("never")) + " · sent " + bytes_text(s->stats().bytesOut) + " · received " + bytes_text(s->stats().bytesIn) + " · " + QString::number(s->stats().inputs) + " inputs · device " + (s->deviceId().isEmpty() ? "-" : s->deviceId()), st(MUTED), inside.width());
    if (terminals.isEmpty()) this->_canvas.text(inside.left(), y + 2, "Terminals: none", st(MUTED));
    else {
        QStringList ids;
        for (const QString& key: terminals)
            ids.append(key.section('/', 1));
        const int end = this->_canvas.text(inside.left(), y + 2, "Terminals " + ids.join(", ") + "  ▸ m / enter / click: watch them live", st(WARN, QColor(), true), inside.width());
        this->_hits.append(Hit{QRect(inside.left(), y + 2, end - inside.left(), 1), [this]() {this->pageKey_("m");}});
    }
    y += 5;

    // Live activity
    if (area.bottom() - y + 1 < 3) return;
    inside = this->card_(QRect(1, y, w - 2, area.bottom() - y + 1), "Live activity");
    const QStringList& activity = this->_activity.value(s->id());
    const int room = inside.height();
    if (activity.isEmpty()) this->_canvas.text(inside.left(), inside.top(), "nothing yet", st(MUTED));
    for (qsizetype i = std::max<qsizetype>(0, activity.size() - room), row = inside.top(); i < activity.size() && row <= inside.bottom(); ++i, ++row) {
        const QString& line = activity[i];
        const int x = this->_canvas.text(inside.left(), row, line.left(8), st(BORDER_TEXT));
        this->_canvas.text(x + 1, row, line.mid(9), st(line.contains(" $ ") ? WARN : QColor()), inside.right() - x);
    }
}
