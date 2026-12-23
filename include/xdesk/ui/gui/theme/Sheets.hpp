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
##  @file Sheets.hpp

File Description:
##  Palettes and style sheet of the theme (private to it)
\**************************************************************/

#ifndef SHEETS_H
    #define SHEETS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    #include "Theme.hpp" // xdesk::ui::gui::Palette
    #include <QString>   // QString

namespace xdesk::ui::gui { // namespace start
//----------------------------------------------------------------//
/* PROTOTYPE */

_cold _nodiscard Palette dark_palette(void);
_cold _nodiscard Palette light_palette(void);
_cold _nodiscard QString style_sheet(const Palette& p); // the whole sheet, its colors and glyphs filled in

} // namespace end
#endif /* SHEETS_H */
