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
##  Connect screen: hosts found, recent ones and connection states
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/tty/client/ClientTui.hpp"
#include "xdesk/ui/tty/ansi/Paint.hpp"
#include "xdesk/security/Crypto.hpp"
#include "xdesk/net/Exposure.hpp"
#include "xdesk/net/Protocol.hpp"
#include <QJsonDocument>
#include <QDateTime>
#include <algorithm>
#include <QPointer>
#include <QThread>
#include <QFile>

//----------------------------------------------------------------//
// Connect page
void xdesk::ui::tty::ClientTui::loadHosts_(void)
{
    QFile file(client::Client::knownHostsPath());
    const QJsonObject hosts = file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
    QList<QJsonObject> known;

    for (QJsonObject::const_iterator it = hosts.constBegin(); it != hosts.constEnd(); ++it) {
        const QJsonObject entry = it.value().toObject();
        known.append({{"label", entry.value("name").toString(it.key())}, {"host", it.key().section(':', 0, -2)}, {"port", it.key().section(':', -1).toInt()},
            {"trusted", entry.contains("secret")}, {"last", entry.value("last").toInteger()}});
    }
    std::sort(known.begin(), known.end(), [](const QJsonObject& a, const QJsonObject& b) {return a.value("last").toInteger() > b.value("last").toInteger();});
    this->_hosts = known;
}

void xdesk::ui::tty::ClientTui::scan_(void)
{
    QPointer<ClientTui> self = this;
    QThread* thread = nullptr;

    if (this->_scanning) return;
    this->_scanning = true;
    thread = QThread::create([self]() {
        const QList<net::Discovered> found = net::Exposure::scan(2500);
        if (!self) return;
        QMetaObject::invokeMethod(self, [self, found]() {
            if (!self) return;
            self->_scanning = false;
            for (const net::Discovered& d: found) {
                bool known = false;
                for (QJsonObject& h: self->_hosts)
                    if (h.value("host").toString() == d.host && h.value("port").toInt() == d.port) {h["found"] = true; known = true;}
                if (!known) self->_hosts.append({{"label", d.name}, {"host", d.host}, {"port", d.port}, {"trusted", false}, {"found", true}, {"id", d.fingerprint}});
            }
            self->note_(QString::number(found.size()) + " host(s) announced on this LAN");
        }, Qt::QueuedConnection);
    });
    QObject::connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
    this->_dirty = true;
}

void xdesk::ui::tty::ClientTui::connectNow_(void)
{
    client::Options options = this->_options;
    QString host = this->_formHost.trimmed();

    // host[:port] and https://host:port accepted (copied from the host panel)
    if (host.startsWith("https://")) host = host.mid(8);
    if (host.endsWith('/')) host.chop(1);
    if (host.count(':') == 1) {
        this->_formPort = host.section(':', 1);
        host = host.section(':', 0, 0);
    }
    if (host.isEmpty()) {this->_error = "Type the address shown by the host (or pick one above)"; this->_focus = 1; return;}
    options.host = host;
    options.port = static_cast<quint16>(std::clamp(this->_formPort.toInt(), 1, 65535));
    options.code = this->_formCode.trimmed();
    options.viewOnly = this->_formViewOnly;
    options.kind = net::ClientKind::Tty;
    this->_error.clear();
    this->_view = ClientView::Status;
    this->_status = "Connecting to " + host + ":" + QString::number(options.port) + "...";
    this->_client.connectToHost(options);
}

void xdesk::ui::tty::ClientTui::connectKey_(const QString& key, const QByteArray& raw)
{
    Mouse mouse;
    QString* field = this->_focus == 1 ? &this->_formHost : (this->_focus == 2 ? &this->_formPort : (this->_focus == 3 ? &this->_formCode : nullptr));

    if (parse_mouse(raw, mouse)) {
        if (mouse.wheel != 0 && this->_focus == 0) this->_hostRow = std::clamp(this->_hostRow - mouse.wheel, 0, std::max(0, static_cast<int>(this->_hosts.size()) - 1));
        if (!mouse.press || mouse.motion || mouse.button != 0 || mouse.wheel != 0) return;
        for (qsizetype i = this->_hits.size() - 1; i >= 0; --i)
            if (this->_hits[i].area.contains(mouse.col, mouse.row)) {const std::function<void(void)> action = this->_hits[i].action; action(); return;}
        return;
    }
    if (key == "ctrl+c" || (key == "esc" && this->_focus == 0)) {this->finish_("Cancelled", 1); return;}
    if (key == "esc") {this->_focus = 0; return;}
    if (key == "tab" || (key == "down" && this->_focus > 0)) {this->_focus = (this->_focus + 1) % 6; return;}
    if (key == "shift+tab" || (key == "up" && this->_focus > 1)) {this->_focus = (this->_focus + 5) % 6; return;}
    if (this->_focus == 0) {
        if (key == "up") this->_hostRow = std::max(0, this->_hostRow - 1);
        else if (key == "down") {
            if (this->_hostRow + 1 < this->_hosts.size()) this->_hostRow++;
            else this->_focus = 1;
        } else if (key == "s" || key == "r") this->scan_();
        else if (key == "enter" && !this->_hosts.isEmpty()) {
            const QJsonObject h = this->_hosts.value(std::clamp(this->_hostRow, 0, static_cast<int>(this->_hosts.size()) - 1));
            this->_formHost = h.value("host").toString();
            this->_formPort = QString::number(h.value("port").toInt());
            if (h.value("trusted").toBool()) {this->_formCode.clear(); this->connectNow_();} // trusted device: no code
            else this->_focus = 3;
        }
        return;
    }
    if (this->_focus == 4 && (key == "space" || key == "enter")) {this->_formViewOnly = !this->_formViewOnly; return;}
    if (this->_focus == 5 || key == "enter") {if (key == "enter" || key == "space") this->connectNow_(); return;}
    if (!field) return;
    if (key == "backspace") field->chop(1);
    else if (key == "ctrl+u") field->clear();
    else if (key == "paste") *field += QString::fromUtf8(paste_text(raw)).trimmed();
    else if (!raw.isEmpty() && static_cast<unsigned char>(raw[0]) >= 0x20 && raw[0] != 0x7f && !raw.startsWith('\x1b')) {
        if (this->_focus == 2 && !key.at(0).isDigit()) return;
        *field += key == "space" ? QString(" ") : QString::fromUtf8(raw);
        if (this->_focus == 3) *field = field->toUpper();
    }
}

void xdesk::ui::tty::ClientTui::drawConnect_(void)
{
    const int w = this->_canvas.width();
    const int h = this->_canvas.height();
    const int width = std::min(84, w - 2);
    const int left = (w - width) / 2;
    const int listRows = std::clamp(static_cast<int>(this->_hosts.size()), 1, std::max(1, h - 19));
    const int first = std::clamp(this->_hostRow - listRows + 1, 0, std::max(0, static_cast<int>(this->_hosts.size()) - listRows));
    QRect inside;
    int y = 2;

    // Bar
    this->_canvas.fill(QRect(0, 0, w, 1), st(QColor(), BAR));
    const int brand = this->_canvas.text(0, 0, " ◆ xdesk ", st(DARK, ACCENT, true));
    this->_canvas.text(brand + 1, 0, "Connect to a PC", st(QColor(Qt::white), BAR, true));
    if (w > 20) {
        this->_canvas.text(w - 4, 0, " ✕ ", st(DARK, MUTED, true));
        this->_hits.append(Hit{QRect(w - 4, 0, 3, 1), [this]() {this->finish_("Cancelled", 1);}});
    }

    // Known and found hosts
    inside = this->_canvas.card(QRect(left, y, width, listRows + 2), "Hosts", st(this->_focus == 0 ? ACCENT : BORDER), st(ACCENT, QColor(), true), this->_scanning ? "scanning the LAN…" : "s / click here: scan the LAN", st(BORDER_TEXT));
    if (!this->_scanning) this->_hits.append(Hit{QRect(left, y, width, 1), [this]() {this->scan_();}});
    if (this->_hosts.isEmpty()) this->_canvas.text(inside.left(), inside.top(), this->_scanning ? "looking for hosts announced on this network…" : "none known yet: type the address shown by the host below", st(MUTED), inside.width());
    for (int i = first, row = inside.top(); i < this->_hosts.size() && row <= inside.bottom(); ++i, ++row) {
        const QJsonObject& host = this->_hosts[i];
        const bool current = i == this->_hostRow && this->_focus == 0;
        const bool trusted = host.value("trusted").toBool();
        const Style base = current ? st(QColor(), SELECTED) : st();
        if (current) this->_canvas.selectRow(QRect(left, row, width, 1), st(QColor(), SELECTED), st(ACCENT, SELECTED));
        this->_canvas.text(inside.left(), row, host.value("label").toString(), st(QColor(), base.bg, true), 26);
        this->_canvas.text(inside.left() + 27, row, host.value("host").toString() + ":" + QString::number(host.value("port").toInt()), st(MUTED, base.bg), 28);
        this->_canvas.text(inside.left() + 56, row, trusted ? "✓ trusted: no code" : (host.value("found").toBool() ? "● on this LAN" : "· known"), st(trusted ? ACCENT : MUTED, base.bg, trusted), inside.width() - 56);
        this->_hits.append(Hit{QRect(left, row, width, 1), [this, i]() {
            if (this->_focus == 0 && this->_hostRow == i) this->connectKey_("enter", "\r"); // second click: connect
            this->_focus = 0;
            this->_hostRow = i;
        }});
    }
    y = inside.bottom() + 2;

    // Form
    inside = this->_canvas.card(QRect(left, y, width, 11), "New connection", st(this->_focus >= 1 ? ACCENT : BORDER), st(ACCENT, QColor(), true));
    if (inside.isEmpty()) return;
    const QList<std::tuple<int, QString, QString>> fields = {{1, "Address", this->_formHost.isEmpty() && this->_focus != 1 ? "192.168.1.20 or https://name:47800" : this->_formHost}, {2, "Port", this->_formPort}, {3, "Code", this->_formCode.isEmpty() && this->_focus != 3 ? "XXX-XXX-XXX (empty for a trusted device)" : this->_formCode}};
    int row = inside.top();
    for (const std::tuple<int, QString, QString>& f: fields) {
        const int index = std::get<0>(f);
        const bool focused = this->_focus == index;
        const bool hint = (index == 1 && this->_formHost.isEmpty() && !focused) || (index == 3 && this->_formCode.isEmpty() && !focused);
        const Style field = st(QColor(), focused ? SELECTED : BAR);
        this->_canvas.text(inside.left(), row, (focused ? "▸ " : "  ") + std::get<1>(f), st(focused ? ACCENT : MUTED, QColor(), focused));
        this->_canvas.fill(QRect(inside.left() + 11, row, inside.width() - 11, 1), field);
        const int end = this->_canvas.text(inside.left() + 12, row, std::get<2>(f), st(hint ? BORDER_TEXT : QColor(), field.bg, !hint), inside.width() - 14);
        if (focused) this->_canvas.text(end, row, "▏", st(ACCENT, field.bg, true));
        this->_hits.append(Hit{QRect(left, row, width, 1), [this, index]() {this->_focus = index;}});
        row += 2;
    }
    {
        const bool focused = this->_focus == 4;
        const int start = inside.left() + 11;
        int end = this->_canvas.text(start, row, this->_formViewOnly ? " ● View only " : " ○ View only ", this->_formViewOnly ? st(DARK, ACCENT, true) : st(focused ? QColor() : MUTED, focused ? SELECTED : BAR, focused));
        end = this->_canvas.text(end + 1, row, "never send keyboard / mouse", st(BORDER_TEXT));
        this->_hits.append(Hit{QRect(start, row, end - start, 1), [this]() {this->_focus = 4; this->_formViewOnly = !this->_formViewOnly;}});
        row += 2;
    }
    {
        const int start = inside.left() + 11;
        const int end = this->_canvas.text(start, row, "  ▸ Connect  ", st(DARK, ACCENT, true));
        if (this->_focus == 5) this->_canvas.text(start - 2, row, "▸", st(ACCENT, QColor(), true));
        this->_hits.append(Hit{QRect(start, row, end - start, 1), [this]() {this->connectNow_();}});
    }
    y = inside.bottom() + 2;
    if (!this->_error.isEmpty()) this->_canvas.text(left + 2, y, "✗ " + this->_error, st(BAD, QColor(), true), width - 2);

    // Keys (or the last note)
    this->_canvas.fill(QRect(0, h - 1, w, 1), st(QColor(), BAR));
    if (!this->_note.isEmpty() && QDateTime::currentMSecsSinceEpoch() - this->_noteAt < NOTE_TIME) this->_canvas.text(1, h - 1, this->_note, st(QColor(Qt::white), BAR), w - 2);
    else {
        int x = 1;
        for (const QPair<QString, QString>& k: QList<QPair<QString, QString>>{{"tab ↑ ↓", "move"}, {"enter", "connect"}, {"s", "scan"}, {"esc", "quit"}}) {
            x = this->_canvas.text(x, h - 1, " " + k.first + " ", st(DARK, MUTED, true));
            x = this->_canvas.text(x, h - 1, " " + k.second + "  ", st(QColor(220, 224, 228), BAR));
        }
    }
}

void xdesk::ui::tty::ClientTui::drawStatus_(void)
{
    const int w = this->_canvas.width();
    const int h = this->_canvas.height();
    const int width = std::min(w - 4, 78);
    const QRect box((w - width) / 2, std::max(1, h / 2 - 5), width, this->_fingerprint.isEmpty() ? 6 : 12);
    int y = box.top() + 2;

    this->_canvas.fill(QRect(0, 0, w, 1), st(QColor(), BAR));
    this->_canvas.text(0, 0, " xdesk ", st(DARK, ACCENT, true));
    if (this->_fingerprint.isEmpty()) {
        this->_canvas.box(box, "Connection", st(ACCENT, DARK), st(QColor(), DARK));
        this->_canvas.text(box.left() + 2, y, this->_status, st(QColor(), DARK, true), box.width() - 4);
        const int end = this->_canvas.text(box.left() + 2, box.bottom(), " esc cancel ", st(DARK, MUTED, true));
        this->_hits.append(Hit{QRect(box.left() + 2, box.bottom(), end - box.left() - 2, 1), [this]() {this->statusKey_("esc", "\x1b");}});
        return;
    }
    this->_canvas.box(box, this->_fingerprintChanged ? "IDENTITY CHANGED" : "First connection to this PC", st(this->_fingerprintChanged ? BAD : ACCENT, DARK, true), st(QColor(), DARK));
    if (this->_fingerprintChanged) {
        this->_canvas.text(box.left() + 2, y++, "The identity of this host changed since the last connection.", st(BAD, DARK, true), box.width() - 4);
        this->_canvas.text(box.left() + 2, y++, "Someone may be intercepting the connection: check the host panel.", st(QColor(), DARK), box.width() - 4);
    } else {
        this->_canvas.text(box.left() + 2, y++, "Check that the panel of the host shows the same identity:", st(QColor(), DARK), box.width() - 4);
        y++;
    }
    y++;
    this->_canvas.text(box.left() + 4, y++, security::fingerprint_short(this->_client.fingerprint()), st(ACCENT, DARK, true)); // as written on the host panel
    this->_canvas.text(box.left() + 4, y++, this->_fingerprint.left(48), st(MUTED, DARK), box.width() - 6);
    this->_canvas.text(box.left() + 4, y++, this->_fingerprint.mid(48), st(MUTED, DARK), box.width() - 6);
    y++;
    if (this->_fingerprintChanged) {
        const int x = this->_canvas.text(box.left() + 2, y, "Type yes to connect anyway: ", st(QColor(), DARK, true));
        this->_canvas.text(this->_canvas.text(x, y, this->_typed, st(WARN, DARK, true)), y, "█", st(WARN, DARK));
        const int no = this->_canvas.text(box.left() + 2, box.bottom(), " n  Cancel ", st(DARK, MUTED, true)); // connecting anyway stays typed
        this->_hits.append(Hit{QRect(box.left() + 2, box.bottom(), no - box.left() - 2, 1), [this]() {this->statusKey_("esc", "\x1b");}});
    } else {
        const int yes = this->_canvas.text(box.left() + 2, y, " y  Connect ", st(DARK, ACCENT, true));
        const int no = this->_canvas.text(yes + 2, y, " n  Cancel ", st(DARK, MUTED, true));
        this->_hits.append(Hit{QRect(box.left() + 2, y, yes - box.left() - 2, 1), [this]() {this->statusKey_("y", "y");}});
        this->_hits.append(Hit{QRect(yes + 2, y, no - yes - 2, 1), [this]() {this->statusKey_("n", "n");}});
    }
}
