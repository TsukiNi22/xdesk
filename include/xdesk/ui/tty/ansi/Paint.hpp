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
##  @file Paint.hpp

File Description:
##  Palette and cell styles of the terminal views
\**************************************************************/

#ifndef PAINT_H
    #define PAINT_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    #include "Ansi.hpp" // xdesk::ui::tty::Style
    #include <QColor>   // QColor

namespace xdesk::ui::tty { // namespace start

// Palette of the terminal views (the green of the graphical one)
inline const QColor ACCENT(61, 220, 151);
inline const QColor MUTED(128, 136, 150);
inline const QColor GOOD(115, 201, 145);
inline const QColor WARN(230, 190, 100);
inline const QColor BAD(240, 110, 110);
inline const QColor BAR(26, 30, 36);
inline const QColor SELECTED(34, 66, 54);
inline const QColor DARK(12, 14, 16);
inline const QColor BORDER(58, 66, 74);
inline const QColor BORDER_TEXT(100, 108, 118);

inline Style st(const QColor& fg = QColor(), const QColor& bg = QColor(), const bool bold = false)
{
    Style style;

    style.fg = fg;
    style.bg = bg;
    style.bold = bold;
    return style;
}

} // namespace end
#endif /* PAINT_H */
