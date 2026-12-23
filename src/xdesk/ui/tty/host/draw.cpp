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
##  @file draw.cpp

File Description:
##  Frame of the host terminal panel: header, footer, cards and popups
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/tty/host/HostTui.hpp"
#include "xdesk/ui/tty/ansi/Paint.hpp"
#include "xdesk/net/Protocol.hpp"
#include <QHostInfo>
#include <QDateTime>
#include <algorithm>

//----------------------------------------------------------------//
/* DEFINE */
#define FLASH_TIME 6000 // ms a message of the status line stays

static const QStringList PAGE_NAMES = {"Overview", "Sessions", "Devices", "Logs", "Settings"};

//----------------------------------------------------------------//
// Drawing
void xdesk::ui::tty::HostTui::draw_(void)
{
    const QSize size = this->_term.size();
    const int w = size.width();
    const int h = size.height();

    this->_canvas.resize(w, h);
    this->_hits.clear();
    if (w < 60 || h < 16) {
        this->_canvas.text(1, 0, "xdesk: make the terminal bigger (60 x 16 at least)", st(WARN, QColor(), true));
        this->_canvas.text(1, 1, QString("sharing ") + (this->_host.isSharing() ? "on  code " + this->_host.code().display() : "off"), st());
        this->_term.present(this->_canvas);
        return;
    }
    this->drawHeader_();
    if (!this->_tamper.isEmpty()) {
        this->_canvas.fill(QRect(0, 1, w, 1), st(QColor(Qt::white), QColor(150, 40, 40), true));
        this->_canvas.text(1, 1, "TAMPERING BLOCKED: " + this->_tamper + "   (x or click to dismiss)", st(QColor(Qt::white), QColor(150, 40, 40), true), w - 2);
        this->_hits.append(Hit{QRect(0, 1, w, 1), [this]() {this->_tamper.clear();}});
    } else if (const host::Session* asking = this->_host.session(this->_host.focusRequest())) {
        // A viewer paused by the focus of this panel asks its control back
        const qint64 left = std::max<qint64>(0, this->_host.focusDeadline() - QDateTime::currentMSecsSinceEpoch());
        this->_canvas.fill(QRect(0, 1, w, 1), st(DARK, WARN, true));
        this->_canvas.text(1, 1, asking->name() + " asks its control back: given in " + QString::number((left + 999) / 1000) + " s   (a key or a click here refuses)", st(DARK, WARN, true), w - 2);
        this->_hits.append(Hit{QRect(0, 1, w, 1), [this]() {this->_host.refuseFocusRequest();}});
    } else if (const host::Session* given = this->_host.session(this->_host.focusOverride())) {
        this->_canvas.fill(QRect(0, 1, w, 1), st(DARK, WARN, true));
        this->_canvas.text(1, 1, given->name() + " controls this PC although the panel has the focus (request granted): a key here pauses it", st(DARK, WARN, true), w - 2);
    }
    const QRect area(0, 2, w, h - 4);
    switch (this->_page) {
        case Page::Overview: this->drawOverview_(area); break;
        case Page::Sessions: this->drawSessions_(area); break;
        case Page::Devices:  this->drawDevices_(area); break;
        case Page::Logs:     this->drawLogs_(area); break;
        case Page::Settings: this->drawSettings_(area); break;
    }
    this->drawFooter_();
    if (this->_modal != Modal::None) this->drawModal_();
    if (!this->_approval.isEmpty()) this->drawApproval_();
    this->_term.present(this->_canvas);
}

QRect xdesk::ui::tty::HostTui::card_(const QRect& area, const QString& title, const QString& note)
{
    return this->_canvas.card(area, title, st(BORDER), st(ACCENT, QColor(), true), note, st(BORDER_TEXT));
}

void xdesk::ui::tty::HostTui::select_(const QRect& row)
{
    this->_canvas.selectRow(row, st(QColor(), SELECTED), st(ACCENT, SELECTED));
}

void xdesk::ui::tty::HostTui::drawHeader_(void)
{
    const int w = this->_canvas.width();
    const bool on = this->_host.isSharing();
    const QString pill = on ? " ● SHARING " : " ○ OFF ";
    const QString host = QHostInfo::localHostName();
    int x = 0;

    this->_canvas.fill(QRect(0, 0, w, 1), st(QColor(), BAR));
    x = this->_canvas.text(x, 0, " ◆ xdesk ", st(DARK, ACCENT, true));
    x = this->_canvas.text(x, 0, " ", st(QColor(), BAR));
    for (int i = 0; i < PAGE_NAMES.size(); ++i) {
        QString label = " " + QString::number(i + 1) + " " + PAGE_NAMES[i];
        if (i == 1 && !this->_host.sessions().isEmpty()) label += " · " + QString::number(this->_host.sessions().size());
        label += " ";
        const bool current = static_cast<int>(this->_page) == i;
        const int start = x;
        x = this->_canvas.text(x, 0, label, current ? st(QColor(Qt::white), SELECTED, true) : st(MUTED, BAR));
        if (current) this->_canvas.fill(QRect(start, 1, x - start, 1), st(ACCENT, QColor()), U'▔'); // the current tab underlined
        this->_hits.append(Hit{QRect(start, 0, x - start, 1), [this, i]() {this->_page = static_cast<Page>(i);}});
    }
    const int start = w - static_cast<int>(pill.size()) - 1;
    if (start > x) {
        this->_canvas.text(start, 0, pill, st(DARK, on ? GOOD : BAD, true));
        this->_hits.append(Hit{QRect(start, 0, static_cast<int>(pill.size()), 1), [this]() {this->toggleSharing_();}});
        if (start - static_cast<int>(host.size()) - 3 > x) this->_canvas.text(start - static_cast<int>(host.size()) - 2, 0, host, st(MUTED, BAR));
    }
}

void xdesk::ui::tty::HostTui::drawFooter_(void)
{
    const int w = this->_canvas.width();
    const int h = this->_canvas.height();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    int x = 1;

    // Status line
    if (!this->_flash.isEmpty() && now - this->_flashAt < FLASH_TIME) this->_canvas.text(2, h - 2, (this->_flashBad ? "✗ " : "✓ ") + this->_flash, st(this->_flashBad ? BAD : ACCENT, QColor(), true), w - 4);

    // Buttons of the page (a click = the key)
    this->_canvas.fill(QRect(0, h - 1, w, 1), st(QColor(), BAR));
    QList<QPair<QString, QString>> buttons;
    switch (this->_page) {
        case Page::Overview: buttons = {{"s", this->_host.isSharing() ? "Stop sharing" : "Start sharing"}, {"n", "New code"}, {"y", "Copy code"}, {"enter", "QR code"}, {"c", "Copy link"}, {"e", "Exposure"}}; break;
        case Page::Sessions: buttons = {{"v/c/t/p", "Rights"}, {"m", "Watch terminals"}, {"k", "Disconnect"}, {"b", "Ban"}, {"K", "Disconnect all"}}; break;
        case Page::Devices:  buttons = {{"T", "Trust"}, {"U", "Untrust"}, {"u", "Unban"}, {"f", "Forget"}}; break;
        case Page::Logs:     buttons = {{"l", "Level"}, {"c", "Category"}, {"/", "Search"}, {"esc", "Clear"}, {"enter", "Details"}, {"f", "Follow"}}; break;
        case Page::Settings: buttons = {{"←→", "Change"}, {"enter", "Edit"}, {"ctrl+s", "Save"}, {"r", "Revert"}}; break;
    }
    buttons.append(QPair<QString, QString>("?", "Help"));
    buttons.append(QPair<QString, QString>("q", "Quit"));
    for (const QPair<QString, QString>& b: buttons) {
        if (x + b.first.size() + b.second.size() + 5 > w) break;
        const QString key = b.first == "v/c/t/p" ? "v" : (b.first == "←→" ? "right" : b.first);
        const int start = x;
        x = this->_canvas.text(this->_canvas.text(x, h - 1, " " + b.first + " ", st(DARK, b.first == "q" ? BAD : MUTED, true)), h - 1, " " + b.second + " ", st(QColor(220, 224, 228), BAR));
        x = this->_canvas.text(x, h - 1, " ", st(QColor(), BAR));
        this->_hits.append(Hit{QRect(start, h - 1, x - start, 1), [this, key]() {this->onKey_(key, key.size() == 1 ? key.toUtf8() : QByteArray());}});
    }
}

void xdesk::ui::tty::HostTui::drawModal_(void)
{
    const int w = this->_canvas.width();
    const int h = this->_canvas.height();
    const Style border = st(ACCENT, DARK);
    const Style inside = st(QColor(), DARK);
    QStringList lines;
    QRect box;

    this->_hits.clear(); // only the modal reacts
    this->_hits.append(Hit{QRect(0, 0, w, h), [this]() {if (this->_modal == Modal::Help || this->_modal == Modal::Text) this->_modal = Modal::None;}});
    switch (this->_modal) {
        case Modal::Help:
            lines = {
                "Everywhere",
                "  1-5 / tab / click        pages",
                "  ↑ ↓ pgup pgdn / wheel    select",
                "  s                        start / stop sharing",
                "  x                        dismiss the tampering banner",
                "  q / ctrl+c               quit (sessions disconnected)",
                "  a / t / r                accept / accept & trust / refuse a connection",
                "Overview",
                "  n new code   y copy the code   enter QR code of the address   c copy its link",
                "  e / ← →   who can reach this PC (LAN, Tailscale, tunnels...)",
                "Sessions",
                "  v c t p      view / control / terminal / clipboard rights",
                "  m / enter    watch the remote terminals live (read only)",
                "  k disconnect   b ban (device + address)   K disconnect everybody",
                "Devices",
                "  T trust   U untrust   f forget   u unban (type unban)",
                "Logs",
                "  l level   c category   / search   esc clear   enter details   f follow",
                "Settings",
                "  ← → change   space toggle   enter edit   ctrl+s / w save   r revert",
                "",
                "Mouse: tabs, buttons, rows (a second click opens / changes), ◂ ▸ of a value, ✕ closes",
                "Copy: y / c use the terminal clipboard (OSC 52); shift + drag selects text too",
            };
            box = QRect((w - 86) / 2, std::max(1, (h - static_cast<int>(lines.size()) - 4) / 2), std::min(86, w - 2), std::min(h - 2, static_cast<int>(lines.size()) + 4));
            this->_canvas.box(box, "Keys", border, inside);
            for (int i = 0; i < lines.size() && i < box.height() - 4; ++i)
                this->_canvas.text(box.left() + 2, box.top() + 2 + i, lines[i], lines[i].startsWith(' ') || lines[i].isEmpty() ? inside : st(ACCENT, DARK, true), box.width() - 4);
            break;
        case Modal::Text: {
            const bool qr = this->_modalTitle.startsWith("QR code");
            const QStringList shown = qr ? this->_modalLines.mid(0, this->_modalLines.size() - 1) : this->_modalLines;
            int width = static_cast<int>(this->_modalTitle.size()) + 6;
            for (const QString& line: shown)
                width = std::max(width, static_cast<int>(line.size()) + 4);
            box = QRect(std::max(0, (w - width) / 2), 1, std::min(width, w), std::min(h - 2, static_cast<int>(shown.size()) + 4));
            this->_canvas.box(box, this->_modalTitle, border, inside);
            this->_modalScroll = std::clamp(this->_modalScroll, 0, std::max(0, static_cast<int>(shown.size()) - (box.height() - 4)));
            for (int i = 0; i + this->_modalScroll < shown.size() && i < box.height() - 4; ++i) {
                const QString& line = shown[i + this->_modalScroll];
                const bool code = qr && i + this->_modalScroll < shown.size() - 4;
                this->_canvas.text(box.left() + 2, box.top() + 2 + i, line, code ? st(QColor(Qt::white), QColor(Qt::black)) : inside, box.width() - 4);
            }
            if (qr && box.height() - 4 >= shown.size()) {
                // Clickable hints of the last line
                const QString& hint = shown.last();
                const int row = box.top() + 1 + static_cast<int>(shown.size());
                for (const QPair<QString, QString>& part: QList<QPair<QString, QString>>{{"tab: app / browser link", "tab"}, {"c: copy the link", "c"}, {"esc: close", "esc"}}) {
                    const int at = static_cast<int>(hint.indexOf(part.first));
                    const QString key = part.second;
                    if (at >= 0) this->_hits.append(Hit{QRect(box.left() + 2 + at, row, static_cast<int>(part.first.size()), 1), [this, key]() {this->onKey_(key, key == "c" ? QByteArray("c") : QByteArray());}});
                }
            }
            if (qr && box.height() - 4 < shown.size()) this->_canvas.text(box.left() + 2, box.bottom(), " terminal too small for the whole code: make it taller ", st(WARN, DARK, true), box.width() - 4);
            break;
        }
        case Modal::Input:
        case Modal::Confirm: {
            const bool word = this->_modal == Modal::Confirm && !this->_confirmWord.isEmpty();
            const int width = std::min(w - 4, std::max(60, static_cast<int>(this->_modalTitle.size()) + 6));
            box = QRect((w - width) / 2, h / 2 - 3, width, 6);
            this->_canvas.box(box, this->_modal == Modal::Input ? "Edit" : "Confirm", border, inside);
            this->_canvas.text(box.left() + 2, box.top() + 2, this->_modalTitle, st(QColor(), DARK, true), box.width() - 4);
            if (this->_modal == Modal::Input || word) {
                const QString prompt = word ? "type " + this->_confirmWord + ": " : "> ";
                const int x = this->_canvas.text(box.left() + 2, box.top() + 3, prompt, st(MUTED, DARK));
                const int end = this->_canvas.text(x, box.top() + 3, this->_input.right(box.width() - 6 - static_cast<int>(prompt.size())), st(ACCENT, DARK, true));
                this->_canvas.text(end, box.top() + 3, "█", st(ACCENT, DARK));
                const int ok = this->_canvas.text(box.left() + 2, box.bottom(), " enter confirm ", st(DARK, ACCENT, true));
                const int cancel = this->_canvas.text(ok + 1, box.bottom(), " esc cancel ", st(DARK, MUTED, true));
                this->_hits.append(Hit{QRect(box.left() + 2, box.bottom(), ok - box.left() - 2, 1), [this]() {this->onKey_("enter", "\r");}});
                this->_hits.append(Hit{QRect(ok + 1, box.bottom(), cancel - ok - 1, 1), [this]() {this->onKey_("esc", "\x1b");}});
            } else {
                const int yes = this->_canvas.text(box.left() + 2, box.top() + 3, " y  Yes ", st(DARK, ACCENT, true));
                const int no = this->_canvas.text(yes + 2, box.top() + 3, " n  No ", st(DARK, MUTED, true));
                this->_hits.append(Hit{QRect(box.left() + 2, box.top() + 3, yes - box.left() - 2, 1), [this]() {this->onKey_("y", "y");}});
                this->_hits.append(Hit{QRect(yes + 2, box.top() + 3, no - yes - 2, 1), [this]() {this->onKey_("n", "n");}});
            }
            break;
        }
        case Modal::Mirror: {
            const gui::VtScreen* vt = this->_mirrors.value(this->_mirror);
            const QStringList keys = this->mirrorsOf_(this->_mirror.section('/', 0, 0));
            const host::Session* s = this->_host.session(this->_mirror.section('/', 0, 0));
            box = QRect(0, 1, w, h - 1);
            this->_canvas.box(box, "Terminal " + this->_mirror.section('/', 1) + " of " + (s ? s->name() : QString("?")) + " (read only)" + (keys.size() > 1 ? "  ← → other terminal" : ""), st(WARN, DARK), st());
            if (!vt) break;
            this->_mirrorScroll = std::clamp(this->_mirrorScroll, 0, vt->scrollbackSize());
            for (int row = 0; row < vt->rows() && row < box.height() - 2; ++row)
                this->_canvas.vtLine(1, box.top() + 1 + row, vt->line(row, this->_mirrorScroll), box.width() - 2);
            {
                int x = this->_canvas.text(2, box.bottom(), " esc close ", st(DARK, MUTED, true));
                this->_hits.append(Hit{QRect(2, box.bottom(), x - 2, 1), [this]() {this->onKey_("esc", "\x1b");}});
                if (keys.size() > 1) {
                    const int prev = x + 1;
                    x = this->_canvas.text(prev, box.bottom(), " ◂ ", st(DARK, MUTED, true));
                    this->_hits.append(Hit{QRect(prev, box.bottom(), x - prev, 1), [this]() {this->onKey_("left", QByteArray());}});
                    const int next = x + 1;
                    x = this->_canvas.text(next, box.bottom(), " ▸ ", st(DARK, MUTED, true));
                    this->_hits.append(Hit{QRect(next, box.bottom(), x - next, 1), [this]() {this->onKey_("right", QByteArray());}});
                }
                this->_canvas.text(x + 1, box.bottom(), " wheel / ↑ ↓ pgup pgdn scroll" + (this->_mirrorScroll ? " · " + QString::number(this->_mirrorScroll) + " lines up (end: bottom)" : QString()) + " ", st(MUTED, DARK), box.width() - x - 3);
            }
            break;
        }
        case Modal::None: break;
    }
    if (box.width() > 8 && this->_modal != Modal::None) {
        // Close button in the corner of the frame
        const int x = box.right() - 4;
        this->_canvas.text(x, box.top(), " ✕ ", st(DARK, this->_modal == Modal::Mirror ? WARN : ACCENT, true));
        this->_hits.append(Hit{QRect(x, box.top(), 3, 1), [this]() {this->onKey_("esc", "\x1b");}});
    }
}

void xdesk::ui::tty::HostTui::drawApproval_(void)
{
    const int w = this->_canvas.width();
    const int h = this->_canvas.height();
    const host::Session* s = this->_host.session(this->_approval);
    const QColor back(60, 48, 18);
    QRect box;
    int x = 0;

    if (!s) return;
    box = QRect((w - std::min(w - 4, 72)) / 2, h / 2 - 4, std::min(w - 4, 72), 8);
    this->_hits.clear();
    this->_canvas.box(box, "Someone wants to connect", st(WARN, back, true), st(QColor(), back));
    this->_canvas.text(box.left() + 2, box.top() + 2, s->name(), st(QColor(), back, true), box.width() - 4);
    this->_canvas.text(box.left() + 2, box.top() + 3, net::client_kind_name(s->kind()) + ", " + s->os() + ", from " + s->address() + "  ·  typed the right code", st(QColor(220, 220, 200), back), box.width() - 4);
    x = box.left() + 2;
    for (const QPair<QString, QString>& b: QList<QPair<QString, QString>>{{"a", "Accept"}, {"t", "Accept & trust"}, {"r", "Refuse"}}) {
        const int start = x;
        const QString key = b.first;
        x = this->_canvas.text(x, box.top() + 5, " " + b.first + "  " + b.second + " ", st(DARK, b.first == "r" ? BAD : (b.first == "t" ? ACCENT : GOOD), true));
        this->_hits.append(Hit{QRect(start, box.top() + 5, x - start, 1), [this, key]() {this->onKey_(key, key.toUtf8());}});
        x += 2;
    }
    this->_canvas.text(box.left() + 2, box.bottom(), " refused in 60 s without an answer ", st(QColor(200, 190, 150), back));
}
