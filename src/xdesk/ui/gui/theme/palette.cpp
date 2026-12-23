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
##  @file palette.cpp

File Description:
##  Colors of the dark and light themes
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/gui/theme/Sheets.hpp"
#include "xdesk/ui/gui/theme/Theme.hpp"

/*
 * xdesk look: "graphite + signal green"
 *  - flat surfaces separated by hairlines, square corners (3 px at most)
 *  - one signal colour for what is live (the code, the selection, the primary action)
 *  - small capitals for the section labels, monospace for everything a person copies (code, addresses, ids)
*/
xdesk::ui::gui::Palette xdesk::ui::gui::dark_palette(void)
{
    xdesk::ui::gui::Palette p;
    p.dark = true;
    p.window = QColor("#101315");
    p.sidebar = QColor("#0b0d0f");
    p.surface = QColor("#161a1d");
    p.surfaceAlt = QColor("#1d2226");
    p.border = QColor("#2a3035");
    p.text = QColor("#e4e7e9");
    p.muted = QColor("#8d969d");
    p.accent = QColor("#3ddc97");
    p.accentText = QColor("#07130d");
    p.success = QColor("#3ddc97");
    p.warning = QColor("#f0a742");
    p.danger = QColor("#f2625f");
    p.terminalBg = QColor("#0b0d0f");
    p.terminalFg = QColor("#d5dadd");
    return p;
}

xdesk::ui::gui::Palette xdesk::ui::gui::light_palette(void)
{
    xdesk::ui::gui::Palette p;
    p.dark = false;
    p.window = QColor("#f2f0eb");
    p.sidebar = QColor("#e8e5de");
    p.surface = QColor("#fbfaf7");
    p.surfaceAlt = QColor("#ebe8e1");
    p.border = QColor("#d3cec4");
    p.text = QColor("#1b1e20");
    p.muted = QColor("#62676b");
    p.accent = QColor("#0a7c55");
    p.accentText = QColor("#ffffff");
    p.success = QColor("#0f7a4f");
    p.warning = QColor("#9a5d00");
    p.danger = QColor("#c2342f");
    p.terminalBg = QColor("#fbfaf7");
    p.terminalFg = QColor("#1b1e20");
    return p;
}
