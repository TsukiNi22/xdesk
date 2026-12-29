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
##  @file XTestInjector.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/platform/linux/XTestInjector.hpp"
#include "xdesk/desktop/input/Keymap.hpp"
#include <X11/extensions/XTest.h>
#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <algorithm>
#include <cstdlib>

//----------------------------------------------------------------//
/* DEFINE */

#define DISPLAY (static_cast<::Display*>(this->_display))
#define KEYCODE_OFFSET 8 // X keycode = evdev code + 8 (evdev / xkb servers)

//----------------------------------------------------------------//
/* CLASS */

xdesk::platform::XTestInjector::~XTestInjector()
{
    if (!this->_display) return;
    this->releaseAll();
    for (const int code: std::as_const(this->_spare)) { // the layout as it was
        KeySym none[2] = {NoSymbol, NoSymbol};
        XChangeKeyboardMapping(DISPLAY, code, 2, none, 1);
    }
    XCloseDisplay(DISPLAY);
}

bool xdesk::platform::XTestInjector::start(const QSize& screen)
{
    int eventBase = 0;
    int errorBase = 0;
    int major = 0;
    int minor = 0;

    this->_screen = screen;
    this->_display = XOpenDisplay(nullptr);
    if (!this->_display) {
        this->_error = "cannot open the X display";
        return false;
    }
    if (!XTestQueryExtension(DISPLAY, &eventBase, &errorBase, &major, &minor)) {
        this->_error = "XTest extension missing";
        XCloseDisplay(DISPLAY);
        this->_display = nullptr;
        return false;
    }
    XTestGrabControl(DISPLAY, True); // keep working while another client grabs the server
    this->_root = QSize(DisplayWidth(DISPLAY, DefaultScreen(DISPLAY)), DisplayHeight(DISPLAY, DefaultScreen(DISPLAY)));
    return true;
}

void xdesk::platform::XTestInjector::mouseMove(const int x, const int y)
{
    int rx = x;
    int ry = y;

    if (!this->_display) return;
    if (this->_screen.isValid() && this->_screen != this->_root) {
        rx = static_cast<int>(static_cast<long long>(x) * this->_root.width() / std::max(1, this->_screen.width()));
        ry = static_cast<int>(static_cast<long long>(y) * this->_root.height() / std::max(1, this->_screen.height()));
    }
    XTestFakeMotionEvent(DISPLAY, -1, rx, ry, CurrentTime);
    XFlush(DISPLAY);
}

void xdesk::platform::XTestInjector::mouseButton(const net::MouseButton button, const bool down)
{
    int xbutton = 1;

    if (!this->_display) return;
    switch (button) {
        case net::MouseButton::Left: xbutton = 1;    break;
        case net::MouseButton::Middle: xbutton = 2;  break;
        case net::MouseButton::Right: xbutton = 3;   break;
        case net::MouseButton::Back: xbutton = 8;    break;
        case net::MouseButton::Forward: xbutton = 9; break;
        default: return;
    }
    if (down) this->_buttons.insert(xbutton);
    else this->_buttons.remove(xbutton);
    XTestFakeButtonEvent(DISPLAY, static_cast<unsigned int>(xbutton), down ? True : False, CurrentTime);
    XFlush(DISPLAY);
}

void xdesk::platform::XTestInjector::click_(const int button, const int count)
{
    for (int i = 0; i < count; ++i) {
        XTestFakeButtonEvent(DISPLAY, static_cast<unsigned int>(button), True, CurrentTime);
        XTestFakeButtonEvent(DISPLAY, static_cast<unsigned int>(button), False, CurrentTime);
    }
}

void xdesk::platform::XTestInjector::mouseWheel(const int dx, const int dy)
{
    // X11 wheel = buttons 4 (up) 5 (down) 6 (left) 7 (right), one click per notch
    if (!this->_display) return;
    this->_wheelY += dy;
    this->_wheelX += dx;
    if (this->_wheelY / 120 != 0) {
        this->click_(this->_wheelY > 0 ? 4 : 5, std::abs(this->_wheelY / 120));
        this->_wheelY %= 120;
    }
    if (this->_wheelX / 120 != 0) {
        this->click_(this->_wheelX > 0 ? 6 : 7, std::abs(this->_wheelX / 120));
        this->_wheelX %= 120;
    }
    XFlush(DISPLAY);
}

void xdesk::platform::XTestInjector::keycode_(const int keycode, const bool down)
{
    if (keycode <= 0) return;
    if (down) this->_keys.insert(keycode);
    else this->_keys.remove(keycode);
    XTestFakeKeyEvent(DISPLAY, static_cast<unsigned int>(keycode), down ? True : False, CurrentTime);
}

void xdesk::platform::XTestInjector::key(const QString& code, const bool down)
{
    const std::optional<KeyInfo> info = key_info(code);

    if (!this->_display || !info) return;
    this->keycode_(info->evdev + KEYCODE_OFFSET, down);
    XFlush(DISPLAY);
}

int xdesk::platform::XTestInjector::spare_(const unsigned long keysym)
{
    KeySym symbols[2] = {keysym, keysym}; // twice: a lone letter would get its other case on the shift level
    int code = this->_spare.value(keysym, 0);

    if (code != 0) return code;
    if (!this->_scanned) {
        int min = 0;
        int max = 0;
        int per = 0;
        XDisplayKeycodes(DISPLAY, &min, &max);
        KeySym* map = XGetKeyboardMapping(DISPLAY, static_cast<KeyCode>(min), max - min + 1, &per);
        for (int i = min; map && i <= max; ++i)
            if (std::all_of(map + (i - min) * per, map + (i - min + 1) * per, [](const KeySym s) {return s == NoSymbol;})) this->_free.append(i);
        if (map) XFree(map);
        this->_scanned = true;
    }
    if (!this->_free.isEmpty()) code = this->_free.takeLast();
    else if (!this->_spareOrder.isEmpty()) code = this->_spare.take(this->_spareOrder.takeFirst()); // the oldest given again
    else return 0;
    XChangeKeyboardMapping(DISPLAY, code, 2, symbols, 1);
    XSync(DISPLAY, False);
    this->_spare.insert(keysym, code);
    this->_spareOrder.append(keysym);
    return code;
}

qsizetype xdesk::platform::XTestInjector::text(const QString& text)
{
    const QList<uint> chars = text.toUcs4();
    const KeyCode altgr = this->_display ? XKeysymToKeycode(DISPLAY, 0xfe03) : 0; // ISO_Level3_Shift

    qsizetype lost = 0;

    if (!this->_display) return chars.size();
    for (qsizetype i = 0; i < chars.size(); ++i) {
        const uint ucs = chars[i];
        const KeySym keysym = (ucs < 0x100) ? static_cast<KeySym>(ucs) : static_cast<KeySym>(0x01000000 | ucs);
        KeyCode keycode = XKeysymToKeycode(DISPLAY, keysym);
        int level = -1;

        if (ucs == '\r' && i + 1 < chars.size() && chars[i + 1] == '\n') continue; // "\r\n": one Enter
        if (ucs == '\n' || ucs == '\r' || ucs == '\t') {
            const int evdev = ucs == '\t' ? 15 : 28; // KEY_TAB / KEY_ENTER
            this->keycode_(evdev + KEYCODE_OFFSET, true);
            this->keycode_(evdev + KEYCODE_OFFSET, false);
            continue;
        }
        // Level of the keysym on its key: 0 plain, 1 shift, 2 altgr, 3 altgr + shift (altgr needs its key on the layout)
        for (int l = 0; keycode != 0 && l < 4 && level < 0; ++l)
            if (XkbKeycodeToKeysym(DISPLAY, keycode, 0, static_cast<unsigned int>(l)) == keysym && (l < 2 || altgr != 0)) level = l;
        if (level < 0) { // not on the current layout: a free key is given to it
            keycode = static_cast<KeyCode>(this->spare_(keysym));
            if (keycode == 0) {lost++; continue;}
            level = 0;
        }
        if (level & 1) this->keycode_(42 + KEYCODE_OFFSET, true);
        if (level >= 2) this->keycode_(altgr, true);
        this->keycode_(keycode, true);
        this->keycode_(keycode, false);
        if (level >= 2) this->keycode_(altgr, false);
        if (level & 1) this->keycode_(42 + KEYCODE_OFFSET, false);
    }
    XFlush(DISPLAY);
    return lost;
}

void xdesk::platform::XTestInjector::releaseAll(const bool)
{
    if (!this->_display) return;
    for (const int keycode: this->_keys)
        XTestFakeKeyEvent(DISPLAY, static_cast<unsigned int>(keycode), False, CurrentTime);
    for (const int button: this->_buttons)
        XTestFakeButtonEvent(DISPLAY, static_cast<unsigned int>(button), False, CurrentTime);
    this->_keys.clear();
    this->_buttons.clear();
    XFlush(DISPLAY);
}
