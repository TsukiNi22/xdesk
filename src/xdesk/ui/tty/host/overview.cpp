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
##  Overview page: pairing code, addresses and state
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/tty/host/SettingFields.hpp"
#include "xdesk/ui/tty/host/HostTui.hpp"
#include "xdesk/ui/tty/ansi/Paint.hpp"
#include "xdesk/security/Crypto.hpp"
#include "xdesk/core/Config.hpp"
#include <algorithm>

// Words of a text in lines of at most width cells
static QStringList wrap(const QString& text, const int width)
{
    QStringList lines;
    QString line;

    for (const QString& word: text.split(' ', Qt::SkipEmptyParts)) {
        if (!line.isEmpty() && line.size() + 1 + word.size() > width) {lines.append(line); line.clear();}
        line += (line.isEmpty() ? "" : " ") + word;
    }
    if (!line.isEmpty()) lines.append(line);
    return lines;
}

void xdesk::ui::tty::HostTui::drawOverview_(const QRect& area)
{
    const int w = area.width();
    const QList<net::Endpoint> endpoints = this->_host.exposure().endpoints();
    const security::PairingCode& code = this->_host.code();
    const core::Settings& settings = this->_host.config().settings();
    const QList<host::Session*> sessions = this->_host.sessions();
    const bool wide = w >= 100;
    const int leftW = wide ? w * 11 / 20 : w - 2;
    const bool on = this->_host.isSharing();
    QRect inside;
    int y = area.top();
    int pending = 0;

    // Sharing: state, code and its lifetime, identity
    inside = this->card_(QRect(1, y, leftW, 7), "Sharing");
    if (on) this->_canvas.text(inside.left(), inside.top(), "● ON   anyone with the code can ask to connect", st(GOOD, QColor(), true), inside.width());
    else this->_canvas.text(inside.left(), inside.top(), "○ OFF  nobody can connect (s: start)", st(BAD, QColor(), true), inside.width());
    this->_canvas.text(inside.left(), inside.top() + 2, "Code", st(MUTED));
    if (on) {
        const int left = code.secondsLeft();
        const int lifetime = std::max(1, settings.codeLifetime);
        int x = this->_canvas.text(inside.left() + 10, inside.top() + 2, " " + QString(code.display()).replace("-", " · ") + " ", st(DARK, ACCENT, true));
        this->_hits.append(Hit{QRect(inside.left() + 10, inside.top() + 2, x - inside.left() - 10, 1), [this]() {this->onKey_("y", "y");}}); // a click copies it
        if (left >= 0) {
            const int bar = std::clamp(inside.right() - x - 6, 0, 24); // what the code leaves, the time kept
            const int filled = std::clamp(left * bar / lifetime, 0, bar);
            const QColor color = left < 30 ? BAD : (left * 3 < lifetime ? WARN : ACCENT);
            x = this->_canvas.text(x + 2, inside.top() + 2, QString(filled, QChar(0x2501)), st(color));
            x = this->_canvas.text(x, inside.top() + 2, QString(bar - filled, QChar(0x2500)), st(BORDER));
            this->_canvas.text(x + 1, inside.top() + 2, QString::number(left / 60) + ":" + QString::number(left % 60).rightJustified(2, '0'), st(color, QColor(), true));
        } else this->_canvas.text(x + 2, inside.top() + 2, "one time (changes once used)", st(MUTED), inside.right() - x - 2);
    } else this->_canvas.text(inside.left() + 10, inside.top() + 2, "shown once sharing is on", st(MUTED));
    this->_canvas.text(inside.left(), inside.top() + 4, "Identity", st(MUTED));
    this->_canvas.text(inside.left() + 10, inside.top() + 4, security::fingerprint_short(this->_host.certificate().fingerprint()), st(QColor(), QColor(), true), inside.width() - 10);

    // Reach: who can connect
    const QRect reach = wide ? QRect(leftW + 2, y, w - leftW - 3, 7) : QRect(1, y + 7, w - 2, 5);
    inside = this->card_(reach, "Reach");
    {
        const SettingField& field = settings_fields()[2];
        const int start = inside.left() + 9;
        this->_canvas.text(inside.left(), inside.top(), "Open to", st(MUTED));
        const int end = this->_canvas.text(start, inside.top(), field_value(field, settings), st(QColor(), QColor(), true), inside.width() - 9);
        this->_hits.append(Hit{QRect(start, inside.top(), 2, 1), [this]() {this->setExposure_(-1);}});
        this->_hits.append(Hit{QRect(start + 2, inside.top(), std::max(1, end - start - 2), 1), [this]() {this->setExposure_(1);}});
        const QStringList lines = wrap(this->_host.exposure().status(), inside.width());
        for (int i = 0; i < lines.size() && inside.top() + 1 + i < inside.bottom(); ++i)
            this->_canvas.text(inside.left(), inside.top() + 1 + i, lines[i], st(MUTED));
        this->_canvas.text(inside.left(), inside.bottom(), "e / ← → / click: change", st(BORDER_TEXT), inside.width());
    }
    y = reach.bottom() + 1;

    // Addresses (the room left, the system card under them when it fits)
    const int rows = std::max(1, static_cast<int>(endpoints.size()));
    const int addressesH = std::min(rows + 2, area.bottom() - y + 1);
    if (addressesH < 3) return;
    inside = this->card_(QRect(1, y, w - 2, addressesH), "Addresses", on && !endpoints.isEmpty() ? "enter: QR code · c: copy" : "");
    if (!on || endpoints.isEmpty()) this->_canvas.text(inside.left(), inside.top(), on ? "no address for this exposure yet" : "none while sharing is off", st(MUTED));
    else {
        for (int i = 0; i < endpoints.size() && inside.top() + i <= inside.bottom(); ++i) {
            const int row = inside.top() + i;
            const net::Endpoint& e = endpoints[i];
            const bool current = i == std::clamp(this->_endpoint, 0, std::max(0, static_cast<int>(endpoints.size()) - 1));
            const Style base = current ? st(QColor(), SELECTED) : st();
            if (current) this->select_(QRect(inside.left() - 2, row, inside.width() + 4, 1));
            this->_canvas.text(inside.left(), row, e.label, st(current ? ACCENT : MUTED, base.bg, current), 12);
            const int x = this->_canvas.text(inside.left() + 13, row, e.url, st(QColor(), base.bg, true), inside.width() - 13);
            this->_canvas.text(x + 2, row, e.reach + (e.ip.isEmpty() ? "" : " · " + e.ip) + (e.endToEnd ? "" : " · the relay sees the traffic"), st(MUTED, base.bg), inside.right() - x - 1);
            this->_hits.append(Hit{QRect(1, row, w - 2, 1), [this, i, current]() {
                this->_endpoint = i;
                if (current) this->showQr_(); // second click: its QR code
            }});
        }
    }
    y += addressesH;

    // System
    for (host::Session* s: sessions)
        if (s->state() == host::State::Pending) pending++;
    if (area.bottom() - y + 1 < 3) return;
    inside = this->card_(QRect(1, y, w - 2, std::min(6, area.bottom() - y + 1)), "System");
    {
        const QList<std::tuple<QString, QString, QColor>> rowsInfo = {
            {"Screen", this->_host.captureBackend().isEmpty() ? "idle (starts with the first viewer)" : this->_host.captureBackend(), QColor()},
            {"Input", this->_host.inputError().isEmpty() ? this->_host.inputBackend() : "unavailable: " + this->_host.inputError(), this->_host.inputError().isEmpty() ? QColor() : WARN},
            {"Security", security::tls_summary(), QColor()},
            {"Sessions", QString::number(sessions.size() - pending) + " connected" + (pending ? " · " + QString::number(pending) + " waiting for you" : ""), pending ? WARN : QColor()},
        };
        for (int i = 0; i < rowsInfo.size() && inside.top() + i <= inside.bottom(); ++i) {
            this->_canvas.text(inside.left(), inside.top() + i, std::get<0>(rowsInfo[i]), st(MUTED));
            this->_canvas.text(inside.left() + 10, inside.top() + i, std::get<1>(rowsInfo[i]), st(std::get<2>(rowsInfo[i])), inside.width() - 10);
        }
    }
}
