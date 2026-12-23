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
##  Frame of the session: remote screen, bar and help
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/tty/client/ClientTui.hpp"
#include "xdesk/ui/tty/ansi/Paint.hpp"
#include <QDateTime>
#include <algorithm>
#include <QImage>

//----------------------------------------------------------------//
/* TOOLS */
static const QByteArray BRIGHTNESS(" .:-=+*#%@"); // remote screen without blocks or colors: one character per cell, darkest first

// Keys of the screen tab -> KeyboardEvent.code
static const QHash<QString, QString> REMOTE_KEYS = {
    {"up", "ArrowUp"}, {"down", "ArrowDown"}, {"right", "ArrowRight"}, {"left", "ArrowLeft"}, {"home", "Home"}, {"end", "End"},
    {"pgup", "PageUp"}, {"pgdn", "PageDown"}, {"del", "Delete"}, {"ins", "Insert"}, {"enter", "Enter"}, {"tab", "Tab"},
    {"backspace", "Backspace"}, {"esc", "Escape"}, {"f1", "F1"}, {"f2", "F2"}, {"f3", "F3"}, {"f4", "F4"}, {"f5", "F5"},
    {"f6", "F6"}, {"f7", "F7"}, {"f8", "F8"}, {"f9", "F9"}, {"f10", "F10"}, {"f11", "F11"}, {"f12", "F12"},
};

//----------------------------------------------------------------//
// Drawing
void xdesk::ui::tty::ClientTui::draw_(void)
{
    const QSize size = this->_term.size();
    QPoint cursor(-1, -1);

    this->_dirty = false;
    this->_canvas.resize(size.width(), size.height());
    this->_hits.clear();
    switch (this->_view) {
        case ClientView::Connect: this->drawConnect_(); break;
        case ClientView::Status:  this->drawStatus_(); break;
        case ClientView::Session: this->drawSession_(); break;
    }

    // Terminal tab: the real cursor where the remote one is
    const gui::VtScreen* vt = this->currentVt_();
    if (this->_view == ClientView::Session && vt && !this->_help && this->_scroll == 0 && vt->cursorVisible()) cursor = vt->cursor();
    else if (this->_view == ClientView::Connect && this->_focus >= 1 && this->_focus <= 3) cursor = QPoint(-1, -1);

    // Mouse reports: motion only when something needs it (control of the screen, a remote program asking)
    const bool motion = this->_view == ClientView::Session && ((this->_tab == 0 && this->_control) || (vt && vt->mouseMode() >= 1002));
    if (motion != this->_mouseMotion) {
        this->_mouseMotion = motion;
        this->_term.setMouse(true, motion);
    }
    this->_term.present(this->_canvas, cursor);
}

void xdesk::ui::tty::ClientTui::drawSession_(void)
{
    const int w = this->_canvas.width();
    const int h = this->_canvas.height();
    const gui::VtScreen* vt = this->currentVt_();

    if (vt) {
        // Remote terminal (scrolled back or live)
        for (int row = 0; row < vt->rows() && row < h - 1; ++row)
            this->_canvas.vtLine(0, row, vt->line(row, this->_scroll), w);
        this->_picture = QRect();
    } else {
        // Remote screen: each cell = 2 pixels (upper half block: foreground, lower: background)
        const QImage& canvas = this->_client.canvas();
        const int rows = h - 1;
        if (canvas.isNull() || w < 2 || rows < 2) {
            this->_canvas.text(2, rows / 2, this->_client.permissions().value("view").toBool() ? "Waiting for the first frame of the screen..." : "No right to see the screen (ctrl+] t: a terminal, when allowed)", st(MUTED));
            this->_picture = QRect();
        } else {
            const QImage view = canvas.scaled(w, rows * 2, Qt::KeepAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGB32);
            const Capabilities& caps = this->_term.caps();
            const bool blocks = caps.unicode && caps.colors != ColorDepth::None; // else characters by brightness
            const int cols = view.width();
            const int lines = (view.height() + 1) / 2;
            const int left = (w - cols) / 2;
            const int top = (rows - lines) / 2;
            Style style;
            this->_picture = QRect(left, top, cols, lines);
            for (int y = 0; y < lines; ++y) {
                const QRgb* upper = reinterpret_cast<const QRgb*>(view.constScanLine(y * 2));
                const QRgb* lower = y * 2 + 1 < view.height() ? reinterpret_cast<const QRgb*>(view.constScanLine(y * 2 + 1)) : upper;
                for (int x = 0; x < cols; ++x) {
                    if (blocks) {
                        style.fg = QColor(upper[x]);
                        style.bg = QColor(lower[x]);
                        this->_canvas.at(left + x, top + y) = TextCell{U'▀', style};
                        continue;
                    }
                    const QColor mean((qRed(upper[x]) + qRed(lower[x])) / 2, (qGreen(upper[x]) + qGreen(lower[x])) / 2, (qBlue(upper[x]) + qBlue(lower[x])) / 2);
                    style.fg = caps.colors == ColorDepth::None ? QColor() : mean;
                    style.bg = QColor();
                    this->_canvas.at(left + x, top + y) = TextCell{static_cast<char32_t>(BRIGHTNESS[qGray(mean.rgb()) * (BRIGHTNESS.size() - 1) / 255]), style};
                }
            }
            // Remote cursor
            if (this->_cursorVisible && this->_cursor.x() >= 0 && canvas.width() > 0) {
                const int cx = left + this->_cursor.x() * cols / canvas.width();
                const int cy = top + this->_cursor.y() * lines / std::max(1, canvas.height());
                if (cx >= 0 && cx < w && cy >= 0 && cy < rows) this->_canvas.at(cx, cy) = TextCell{U'◤', st(QColor(Qt::white), QColor(Qt::black), true)};
            }
        }
    }
    this->drawBar_();
    if (this->_help) this->drawHelp_();
}

void xdesk::ui::tty::ClientTui::drawBar_(void)
{
    const int w = this->_canvas.width();
    const int y = this->_canvas.height() - 1;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    int x = 0;

    this->_canvas.fill(QRect(0, y, w, 1), st(QColor(), BAR));
    x = this->_canvas.text(x, y, this->_prefix ? " ctrl+] … " : " xdesk ", st(DARK, this->_prefix ? WARN : ACCENT, true));

    // Tabs
    for (int i = 0; i <= this->_terminals.size(); ++i) {
        QString label = i == 0 ? " Screen " : " " + QString::number(i) + " ";
        if (i > 0) {
            const std::uint8_t id = this->_terminals[i - 1];
            const QString title = this->_vts.value(id)->title();
            label += (title.isEmpty() ? QString("terminal") : title.left(18)) + (this->_exited.contains(id) ? " (ended)" : "") + " ";
        }
        const int start = x + 1;
        x = this->_canvas.text(start, y, label, i == this->_tab ? st(ACCENT, SELECTED, true) : st(MUTED, BAR));
        this->_hits.append(Hit{QRect(start, y, x - start, 1), [this, i]() {this->selectTab_(i);}});
    }
    {
        const int start = x + 1;
        x = this->_canvas.text(start, y, " + ", st(MUTED, BAR, true));
        this->_hits.append(Hit{QRect(start, y, x - start, 1), [this]() {this->openTerminal_();}});
    }

    // State on the right (or the last note)
    QString right;
    if (!this->_note.isEmpty() && now - this->_noteAt < NOTE_TIME) right = this->_note;
    else {
        right = this->_client.hostName() + "  ·  " + (this->_tab == 0 ? (this->_control ? "CONTROL" : "view only") : QString("terminal")) + "  ·  " + (this->_client.latency() >= 0 ? QString::number(this->_client.latency()) + " ms" : QString("- ms"));
        if (this->_tab == 0) right += "  ·  q" + QString::number(this->_quality) + " " + QString::number(this->_fps) + " fps";
        if (this->_scroll > 0) right += "  ·  " + QString::number(this->_scroll) + " lines up";
    }
    right += "   ctrl+] ? keys ";
    const int start = std::max(x + 2, w - static_cast<int>(right.size()));
    if (this->_tab == 0) {
        // Control toggle (click)
        const int mode = start + static_cast<int>(right.indexOf(this->_control ? "CONTROL" : "view only"));
        this->_hits.append(Hit{QRect(mode, y, this->_control ? 7 : 9, 1), [this]() {this->prefixKey_("c");}});
    }
    this->_canvas.text(start, y, right, st(this->_control && this->_tab == 0 ? WARN : MUTED, BAR, this->_control && this->_tab == 0), w - start);
    this->_hits.append(Hit{QRect(w - 16, y, 16, 1), [this]() {this->_help = true;}});
}

void xdesk::ui::tty::ClientTui::drawHelp_(void)
{
    const int w = this->_canvas.width();
    const int h = this->_canvas.height();
    const QStringList lines = {
        "Everything goes to the remote PC, except ctrl+] followed by:",
        "",
        "  s / 0        screen tab            t      new terminal",
        "  1-9          terminal N            n / p  next / previous tab",
        "  w            close this terminal   q      disconnect",
        "  c            control on / off (keyboard and mouse to the screen)",
        "  d            ctrl+alt+del          r      refresh the screen",
        "  + / -        image quality         f      frame rate (5 / 15 / 30)",
        "  pgup / pgdn  scroll back the terminal (the wheel too)",
        "  ctrl+]       a real ctrl+]         ?      this help",
        "",
        "Mouse: the tabs and the bottom bar; on the screen tab it moves / clicks the remote one",
        "(control on); shift + drag selects text in most terminals.",
    };
    const int width = std::min(w - 2, 92);
    const QRect box((w - width) / 2, std::max(0, (h - static_cast<int>(lines.size()) - 4) / 2), width, std::min(h - 1, static_cast<int>(lines.size()) + 4));

    this->_canvas.box(box, "Keys", st(ACCENT, DARK), st(QColor(), DARK));
    for (int i = 0; i < lines.size() && i < box.height() - 4; ++i)
        this->_canvas.text(box.left() + 2, box.top() + 2 + i, lines[i], st(QColor(), DARK, i == 0), box.width() - 4);
}
