/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 15/12/2026 by @author Tsukini

File Name:
##  @file KeyPlan.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/platform/linux/KeyPlan.hpp"
#include "xdesk/desktop/input/Keymap.hpp"
#include <linux/input.h>
#include <QHash>

//----------------------------------------------------------------//
/* TOOLS */

// One key pressed then released
_hot static xdesk::platform::KeyTap press(const int evdev)
{
    return {{evdev, true}, {evdev, false}};
}

// A key of the layout with its shift / altgr held around it
_hot static xdesk::platform::KeyTap press(const xdesk::platform::LayoutKey& key)
{
    xdesk::platform::KeyTap tap;

    if (key.shift) tap.append({KEY_LEFTSHIFT, true});
    if (key.altgr) tap.append({KEY_RIGHTALT, true});
    tap.append({key.evdev, true});
    tap.append({key.evdev, false});
    if (key.altgr) tap.append({KEY_RIGHTALT, false});
    if (key.shift) tap.append({KEY_LEFTSHIFT, false});
    return tap;
}

//----------------------------------------------------------------//
/* FUNCTION */

QList<xdesk::platform::KeyTap> xdesk::platform::plan_text(const XkbLayout& layout, const QString& text, qsizetype* lost)
{
    // Dead keys of xkb for the combining marks (a decomposed character: the dead key, then its base letter)
    static const QHash<uint, uint> DEAD = {{0x300, 0xfe50}, {0x301, 0xfe51}, {0x302, 0xfe52}, {0x303, 0xfe53}, {0x308, 0xfe57}, {0x30A, 0xfe58}, {0x327, 0xfe5b}};
    const QList<uint> chars = text.toUcs4();
    QList<KeyTap> taps;

    taps.reserve(chars.size());
    for (qsizetype i = 0; i < chars.size(); ++i) {
        const uint ucs = chars[i];
        if (ucs == '\r' && i + 1 < chars.size() && chars[i + 1] == '\n') continue; // the "\n" types the Enter
        if (ucs == '\n' || ucs == '\r') {taps.append(press(KEY_ENTER)); continue;}
        if (ucs == '\t') {taps.append(press(KEY_TAB)); continue;}
        if (ucs == ' ') {taps.append(press(KEY_SPACE)); continue;} // never a look-alike key of the layout (keypad, level 3)
        const std::optional<LayoutKey> key = layout.find(ucs);
        if (key) {taps.append(press(*key)); continue;}
        const QList<uint> split = QString::fromUcs4(reinterpret_cast<const char32_t*>(&ucs), 1).normalized(QString::NormalizationForm_D).toUcs4();
        if (split.size() == 2 && DEAD.contains(split[1]) && layout.dead(DEAD.value(split[1])) && layout.find(split[0])) {
            taps.append(press(*layout.dead(DEAD.value(split[1]))));
            taps.append(press(*layout.find(split[0])));
            continue;
        }
        // No key at all: the unicode input of gtk / ibus (ctrl + shift + u, the hex code, space), each part its own tap
        const QString hex = QString::number(ucs, 16);
        bool typeable = true;
        for (const QChar digit: hex)
            typeable = typeable && layout.find(digit.unicode()).has_value();
        if (!typeable) {if (lost) ++*lost; continue;}
        taps.append({{KEY_LEFTCTRL, true}, {KEY_LEFTSHIFT, true}, {KEY_U, true}, {KEY_U, false}, {KEY_LEFTSHIFT, false}, {KEY_LEFTCTRL, false}});
        for (const QChar digit: hex)
            taps.append(press(*layout.find(digit.unicode())));
        taps.append(press(KEY_SPACE));
    }
    return taps;
}

QList<xdesk::platform::KeyTap> xdesk::platform::plan_text_us(const QString& text, qsizetype* lost)
{
    QList<KeyTap> taps;

    taps.reserve(text.size());
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text[i];
        if (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n') continue;
        if (c == '\r') {taps.append(press(KEY_ENTER)); continue;}
        const std::optional<TextKey> textKey = text_key(c);
        if (!textKey) {if (lost && !c.isLowSurrogate()) ++*lost; continue;}
        const std::optional<KeyInfo> info = key_info(textKey->code);
        if (!info || info->evdev <= 0) {if (lost) ++*lost; continue;}
        taps.append(press(LayoutKey{info->evdev, textKey->shift, false}));
    }
    return taps;
}
