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
##  @file Canvas.cpp

File Description:
##  Cell canvas of the terminal views
\**************************************************************/

// xstyle: ignore-file LU-ANSI (the terminal escapes are the subject of this file)

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/tty/ansi/Ansi.hpp"
#include <algorithm>

//----------------------------------------------------------------//
/* DEFINE */

#define SHOWN_BACKGROUND 45 // lightness from which a background is shown in inverse video without colors (selection, buttons)
#define DARK_BACKGROUND 25 // lightness under which a background is the one of the terminal with 16 colors
#define GRAY_BACKGROUND 60 // lightness under which a grayish background is the bright black with 16 colors

//----------------------------------------------------------------//
// Canvas

void xdesk::ui::tty::Canvas::resize(const int w, const int h)
{
    this->_w = std::max(0, w);
    this->_h = std::max(0, h);
    this->_cells = QVector<TextCell>(static_cast<qsizetype>(this->_w) * this->_h);
}

void xdesk::ui::tty::Canvas::clear(const Style& style)
{
    for (TextCell& cell: this->_cells)
        cell = TextCell{U' ', style};
}

int xdesk::ui::tty::Canvas::text(const int x, const int y, const QString& text, const Style& style, const int max)
{
    const QList<uint> codes = text.toUcs4();
    const int limit = max < 0 ? this->_w : std::min(this->_w, x + max);
    int col = x;

    if (y < 0 || y >= this->_h) return x;
    for (qsizetype i = 0; i < codes.size() && col < limit; ++i) {
        const char32_t ch = static_cast<char32_t>(codes[i]);
        if (ch < 0x20 || ch == 0x7F) continue;
        if (col >= 0) {
            // Cut text: the last visible cell shows an ellipsis
            const bool cut = col == limit - 1 && i + 1 < codes.size();
            this->at(col, y) = TextCell{cut ? U'…' : ch, style};
        }
        ++col;
    }
    return col;
}

void xdesk::ui::tty::Canvas::fill(const QRect& area, const Style& style, const char32_t ch)
{
    const QRect r = area.intersected(QRect(0, 0, this->_w, this->_h));

    for (int y = r.top(); y <= r.bottom(); ++y)
        for (int x = r.left(); x <= r.right(); ++x)
            this->at(x, y) = TextCell{ch, style};
}

void xdesk::ui::tty::Canvas::box(const QRect& area, const QString& title, const Style& border, const Style& inside)
{
    const QRect r = area.intersected(QRect(0, 0, this->_w, this->_h));

    if (r.width() < 2 || r.height() < 2) return;
    this->fill(r, inside);
    for (int x = r.left() + 1; x < r.right(); ++x) {
        this->at(x, r.top()) = TextCell{U'─', border};
        this->at(x, r.bottom()) = TextCell{U'─', border};
    }
    for (int y = r.top() + 1; y < r.bottom(); ++y) {
        this->at(r.left(), y) = TextCell{U'│', border};
        this->at(r.right(), y) = TextCell{U'│', border};
    }
    this->at(r.left(), r.top()) = TextCell{U'╭', border};
    this->at(r.right(), r.top()) = TextCell{U'╮', border};
    this->at(r.left(), r.bottom()) = TextCell{U'╰', border};
    this->at(r.right(), r.bottom()) = TextCell{U'╯', border};
    if (!title.isEmpty()) {
        Style strong = border;
        strong.bold = true;
        (void)this->text(r.left() + 2, r.top(), " " + title + " ", strong, r.width() - 4);
    }
}

QRect xdesk::ui::tty::Canvas::card(const QRect& area, const QString& title, const Style& border, const Style& heading, const QString& note, const Style& noteStyle)
{
    if (area.width() < 6 || area.height() < 2) return QRect();
    this->box(area, "", border, Style());
    if (!note.isEmpty() && note.size() + title.size() + 10 < area.width())
        (void)this->text(area.right() - static_cast<int>(note.size()) - 3, area.top(), " " + note + " ", noteStyle);
    if (!title.isEmpty()) (void)this->text(area.left() + 2, area.top(), " " + title + " ", heading, area.width() - 4);
    return area.adjusted(2, 1, -2, -1);
}

void xdesk::ui::tty::Canvas::selectRow(const QRect& row, const Style& fill, const Style& bar)
{
    const QRect r = row.intersected(QRect(0, 0, this->_w, this->_h));

    if (!r.isValid()) return;
    const TextCell right = this->at(r.right(), r.top());
    this->fill(r, fill);
    this->at(r.left(), r.top()) = TextCell{U'▌', bar};
    if (right.ch == U'│') this->at(r.right(), r.top()) = right;
}

void xdesk::ui::tty::Canvas::vtLine(const int x, const int y, const gui::Line& line, const int max)
{
    if (y < 0 || y >= this->_h) return;
    for (int i = 0; i < line.size() && i < max && x + i < this->_w; ++i) {
        const gui::Cell& cell = line[i];
        Style style;
        style.fg = vt_color(cell.fg);
        style.bg = vt_color(cell.bg);
        style.bold = cell.attr & gui::Bold;
        style.dim = cell.attr & gui::Dim;
        style.underline = cell.attr & gui::Underline;
        style.inverse = cell.attr & gui::Inverse;
        this->at(x + i, y) = TextCell{(cell.attr & gui::WideTail) ? char32_t(0) : cell.ch, style};
    }
}

// Style lowered to what the terminal shows
static xdesk::ui::tty::Style lowered(const xdesk::ui::tty::Style& style, const xdesk::ui::tty::ColorDepth depth)
{
    xdesk::ui::tty::Style s = style;

    if (depth == xdesk::ui::tty::ColorDepth::None) {
        // No color: a light background (selection, buttons, banners) becomes an inverse video
        if (s.bg.isValid() && s.bg.lightness() >= SHOWN_BACKGROUND) s.inverse = !s.inverse;
        s.fg = QColor();
        s.bg = QColor();
    } else if (depth == xdesk::ui::tty::ColorDepth::Basic && s.bg.isValid()) {
        // 16 colors: the dark backgrounds are the one of the terminal, the gray ones its bright black
        if (s.bg.lightness() < DARK_BACKGROUND) s.bg = QColor();
        else if (s.bg.lightness() < GRAY_BACKGROUND && s.bg.hslSaturation() < 160) s.bg = QColor(xdesk::ui::tty::BASE_COLORS[8]);
    }
    return s;
}

QByteArray xdesk::ui::tty::Canvas::row(const int y, const Capabilities& caps) const
{
    QByteArray out = "\x1b[0m";
    Style current;
    bool first = true;

    out.reserve(this->_w * 4 + 16);
    for (int x = 0; x < this->_w; ++x) {
        const TextCell& cell = this->_cells[static_cast<qsizetype>(y) * this->_w + x];
        if (cell.ch == 0) continue;
        const Style s = caps.colors == ColorDepth::True ? cell.style : lowered(cell.style, caps.colors);
        if (first || !(s == current)) {
            // Attributes changed: full reset, else only the colors
            if (first || s.bold != current.bold || s.dim != current.dim || s.underline != current.underline || s.inverse != current.inverse) {
                out += "\x1b[0";
                if (s.bold) out += ";1";
                if (s.dim) out += ";2";
                if (s.underline) out += ";4";
                if (s.inverse) out += ";7";
                out += "m";
                out += sgr_color(s.fg, caps.colors, false);
                out += sgr_color(s.bg, caps.colors, true);
            } else {
                if (s.fg != current.fg) out += s.fg.isValid() ? sgr_color(s.fg, caps.colors, false) : QByteArray("\x1b[39m");
                if (s.bg != current.bg) out += s.bg.isValid() ? sgr_color(s.bg, caps.colors, true) : QByteArray("\x1b[49m");
            }
            current = s;
            first = false;
        }
        if (cell.ch < 0x80) out += static_cast<char>(cell.ch);
        else if (!caps.unicode) out += ascii_of(cell.ch);
        else out += QString::fromUcs4(&cell.ch, 1).toUtf8();
    }
    out += "\x1b[0m";
    return out;
}
