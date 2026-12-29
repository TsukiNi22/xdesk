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
##  @file Ansi.cpp

File Description:
##  Terminal escapes: colors, capabilities, keys, mouse and QR code
\**************************************************************/

// xstyle: ignore-file LU-ANSI (the terminal escapes are the subject of this file)

#ifdef _WIN32
    #include <windows.h>
    #include <io.h>
#endif
#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/tty/ansi/Ansi.hpp"
#include <qrcodegen/qrcodegen.hpp>
#include <QRegularExpression>
#include <functional>
#include <algorithm>
#include <QHash>

QByteArray xdesk::ui::tty::reset(void)   {return "\x1b[0m";}
QByteArray xdesk::ui::tty::bold(void)    {return "\x1b[1m";}
QByteArray xdesk::ui::tty::dim(void)     {return "\x1b[2m";}
QByteArray xdesk::ui::tty::inverse(void) {return "\x1b[7m";}

//----------------------------------------------------------------//
/* DEFINE */

#define PASTE_MAX (8 * 1024 * 1024) // bytes of an unfinished paste held at most

//----------------------------------------------------------------//
// Capabilities

xdesk::ui::tty::Capabilities xdesk::ui::tty::parse_capabilities(const QString& term, const QString& colorterm, const QString& program, const QString& locale, const bool noColor, const QString& overrides)
{
    static const QStringList TRUECOLOR_TERMS = {"xterm-kitty", "alacritty", "foot", "wezterm", "xterm-ghostty", "contour", "iterm2"};
    static const QStringList TRUECOLOR_PROGRAMS = {"iTerm.app", "WezTerm", "vscode", "ghostty", "Hyper"};
    static const QStringList BASIC_TERMS = {"xterm", "screen", "tmux", "rxvt", "linux", "ansi", "cygwin", "putty", "konsole", "gnome", "st", "eterm", "cons25"};
    const QString t = term.toLower();
    Capabilities caps;

    // Cursor moves: every terminal but the dumb ones
    caps.ansi = !t.isEmpty() && t != "dumb" && t != "unknown";
    caps.mouse = caps.ansi && t != "linux" && !t.startsWith("vt") && t != "cons25"; // the linux console reports no xterm mouse

    // Colors
    if (colorterm.compare("truecolor", Qt::CaseInsensitive) == 0 || colorterm.compare("24bit", Qt::CaseInsensitive) == 0 || t.contains("direct") || TRUECOLOR_PROGRAMS.contains(program))
        caps.colors = ColorDepth::True;
    else if (std::any_of(TRUECOLOR_TERMS.begin(), TRUECOLOR_TERMS.end(), [&t](const QString& name) {return t.startsWith(name);}))
        caps.colors = ColorDepth::True;
    else if (t.contains("256")) caps.colors = ColorDepth::Palette;
    else if (t.contains("color") || std::any_of(BASIC_TERMS.begin(), BASIC_TERMS.end(), [&t](const QString& name) {return t.startsWith(name);}))
        caps.colors = ColorDepth::Basic;
    else caps.colors = ColorDepth::None; // vt100, vt220...: monochrome
    if (!caps.ansi || noColor) caps.colors = ColorDepth::None;

    // Characters: a utf-8 locale (none set: utf-8 is the usual default, but not on the old vt)
    caps.unicode = locale.isEmpty() ? !t.startsWith("vt") : (locale.contains("UTF-8", Qt::CaseInsensitive) || locale.contains("utf8", Qt::CaseInsensitive));

    // Asked by hand
    for (const QString& word: overrides.toLower().split(QRegularExpression("[,\\s]+"), Qt::SkipEmptyParts)) {
        if (word == "ascii") caps.unicode = false;
        else if (word == "unicode" || word == "utf8") caps.unicode = true;
        else if (word == "mono" || word == "no-color" || word == "nocolor") caps.colors = ColorDepth::None;
        else if (word == "16") caps.colors = ColorDepth::Basic;
        else if (word == "256") caps.colors = ColorDepth::Palette;
        else if (word == "truecolor" || word == "24bit") caps.colors = ColorDepth::True;
        else if (word == "no-mouse" || word == "nomouse") caps.mouse = false;
        else if (word == "mouse") caps.mouse = true;
        else if (word == "ansi") caps.ansi = true;
    }
    return caps;
}

xdesk::ui::tty::Capabilities xdesk::ui::tty::detect_capabilities(void)
{
    const QString overrides = qEnvironmentVariable("XDESK_TTY");
    const bool noColor = !qEnvironmentVariable("NO_COLOR").isEmpty();
    QString locale = qEnvironmentVariable("LC_ALL");

    #ifdef _WIN32
        // A console without virtual terminal processing (before Windows 10) draws the sequences as text
        HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD mode = 0;
        const bool vt = GetConsoleMode(out, &mode) && SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
        if (vt) SetConsoleMode(out, mode);
        (void)locale;
        return parse_capabilities(vt ? "xterm-direct" : "dumb", "", "", "UTF-8", noColor, overrides); // utf-8 output code page set with the raw mode
    #else
        if (locale.isEmpty()) locale = qEnvironmentVariable("LC_CTYPE");
        if (locale.isEmpty()) locale = qEnvironmentVariable("LANG");
        return parse_capabilities(qEnvironmentVariable("TERM"), qEnvironmentVariable("COLORTERM"), qEnvironmentVariable("TERM_PROGRAM"), locale, noColor, overrides);
    #endif
}

char xdesk::ui::tty::ascii_of(const char32_t ch)
{
    static const QHash<char32_t, char> LOOK = {
        {U'─', '-'}, {U'━', '-'}, {U'│', '|'}, {U'┃', '|'}, {U'╭', '+'}, {U'╮', '+'}, {U'╰', '+'}, {U'╯', '+'},
        {U'┌', '+'}, {U'┐', '+'}, {U'└', '+'}, {U'┘', '+'}, {U'├', '+'}, {U'┤', '+'}, {U'┬', '+'}, {U'┴', '+'}, {U'┼', '+'},
        {U'▸', '>'}, {U'▶', '>'}, {U'◂', '<'}, {U'◀', '<'}, {U'→', '>'}, {U'←', '<'}, {U'↑', '^'}, {U'↓', 'v'},
        {U'●', '*'}, {U'○', 'o'}, {U'◤', '*'}, {U'█', '#'}, {U'▓', '#'}, {U'▒', ':'}, {U'░', '.'}, {U'▀', '"'}, {U'▄', '_'},
        {U'…', '~'}, {U'·', '.'}, {U'×', 'x'}, {U'✓', 'v'}, {U'✕', 'x'}, {U'•', '*'}, {U'«', '<'}, {U'»', '>'},
        {U'‘', '\''}, {U'’', '\''}, {U'“', '"'}, {U'”', '"'}, {U'–', '-'}, {U'—', '-'}, {U'\u00A0', ' '},
    };
    QString decomposed;

    if (ch < 0x80) return static_cast<char>(ch);
    if (LOOK.contains(ch)) return LOOK.value(ch);
    // Accented letters: the letter alone
    decomposed = QString::fromUcs4(&ch, 1).normalized(QString::NormalizationForm_D);
    if (!decomposed.isEmpty() && decomposed[0].unicode() < 0x80) return static_cast<char>(decomposed[0].unicode());
    return '?';
}

// Nearest of the 256 colors (6 x 6 x 6 cube or the grays)
static int palette_index(const QColor& color)
{
    static const int LEVEL[6] = {0, 95, 135, 175, 215, 255};
    const int r = color.red();
    const int g = color.green();
    const int b = color.blue();
    const std::function<int(const int)> cube = [](const int v) {return v < 48 ? 0 : (v < 115 ? 1 : (v - 35) / 40);};
    const int cr = cube(r);
    const int cg = cube(g);
    const int cb = cube(b);
    const int average = (r + g + b) / 3;
    const int gray = std::clamp((average - 3) / 10, 0, 23);
    const int gv = 8 + gray * 10;
    const int cubeDistance = (r - LEVEL[cr]) * (r - LEVEL[cr]) + (g - LEVEL[cg]) * (g - LEVEL[cg]) + (b - LEVEL[cb]) * (b - LEVEL[cb]);
    const int grayDistance = (r - gv) * (r - gv) + (g - gv) * (g - gv) + (b - gv) * (b - gv);

    return grayDistance < cubeDistance ? 232 + gray : 16 + 36 * cr + 6 * cg + cb;
}

// Nearest of the 16 colors
static int basic_index(const QColor& color)
{
    int best = 0;
    int distance = 0;

    for (int i = 0; i < 16; ++i) {
        const QColor c(xdesk::ui::tty::BASE_COLORS[i]);
        const int d = (color.red() - c.red()) * (color.red() - c.red()) + (color.green() - c.green()) * (color.green() - c.green()) + (color.blue() - c.blue()) * (color.blue() - c.blue());
        if (i == 0 || d < distance) {best = i; distance = d;}
    }
    return best;
}

QByteArray xdesk::ui::tty::sgr_color(const QColor& color, const ColorDepth depth, const bool background)
{
    if (!color.isValid() || depth == ColorDepth::None) return "";
    switch (depth) {
        case ColorDepth::True:    return background ? bg(color) : fg(color);
        case ColorDepth::Palette: return (background ? "\x1b[48;5;" : "\x1b[38;5;") + QByteArray::number(palette_index(color)) + "m";
        case ColorDepth::Basic: {
            const int i = basic_index(color);
            return "\x1b[" + QByteArray::number((i < 8 ? 30 : 82) + (background ? 10 : 0) + i) + "m";
        }
        case ColorDepth::None: break;
    }
    return "";
}

QString xdesk::ui::tty::fit(const QString& text, const int width)
{
    if (width <= 0) return "";
    if (text.size() <= width) return text.leftJustified(width, ' ');
    return text.left(std::max(0, width - 1)) + QChar(0x2026);
}

//----------------------------------------------------------------//
// Input

QByteArray xdesk::ui::tty::take_input(QByteArray& pending)
{
    static const QByteArray BEGIN = "\x1b[200~";
    const qsizetype size = pending.size();
    const qsizetype paste = pending.lastIndexOf(BEGIN);
    qsizetype keep = size; // first byte kept for the next read

    if (paste >= 0 && pending.indexOf("\x1b[201~", paste) < 0) keep = paste; // paste not ended
    else {
        for (qsizetype n = std::min(BEGIN.size() - 1, size); n >= 1 && keep == size; --n) // its start marker cut in two (a lone Esc too: flushed by the reader)
            if (pending.endsWith(BEGIN.left(n))) keep = size - n;
        for (qsizetype i = size - 1; keep == size && i >= 0 && i >= size - 4; --i) { // a utf-8 character cut in two
            const unsigned char c = static_cast<unsigned char>(pending[i]);
            const qsizetype length = c >= 0xF0 ? 4 : (c >= 0xE0 ? 3 : (c >= 0xC0 ? 2 : 1));
            if ((c & 0xC0) == 0x80) continue;
            if (i + length > size) keep = (i > 0 && pending[i - 1] == '\x1b') ? i - 1 : i; // with the esc of alt + character
            break;
        }
    }
    if (size - keep > PASTE_MAX) keep = size; // an end that never comes: given as it is
    const QByteArray ready = pending.left(keep);
    pending.remove(0, keep);
    return ready;
}

QList<QByteArray> xdesk::ui::tty::split_keys(const QByteArray& data)
{
    QList<QByteArray> keys;
    qsizetype i = 0;

    while (i < data.size()) {
        const unsigned char c = static_cast<unsigned char>(data[i]);
        qsizetype end = i + 1;

        if (c == 0x1b && i + 1 < data.size() && data[i + 1] == '[') {
            // Bracketed paste: everything up to its end marker is one entry
            if (data.mid(i, 6) == "\x1b[200~") {
                const qsizetype stop = data.indexOf("\x1b[201~", i + 6);
                end = stop < 0 ? data.size() : stop + 6;
            } else {
                // CSI: parameters / intermediates, then the final byte
                end = i + 2;
                while (end < data.size() && static_cast<unsigned char>(data[end]) >= 0x20 && static_cast<unsigned char>(data[end]) <= 0x3F)
                    ++end;
                while (end < data.size() && static_cast<unsigned char>(data[end]) >= 0x20 && static_cast<unsigned char>(data[end]) <= 0x2F)
                    ++end;
                end = std::min(data.size(), end + 1);
            }
        } else if (c == 0x1b && i + 2 < data.size() && data[i + 1] == 'O') end = i + 3; // SS3 (F1-F4, keypad)
        else if (c == 0x1b && i + 1 < data.size() && data[i + 1] != 0x1b) {
            // alt + key (utf-8 continuation included)
            end = i + 2;
            while (end < data.size() && (static_cast<unsigned char>(data[end]) & 0xC0) == 0x80)
                ++end;
        } else if (c >= 0xC0) {
            // utf-8 character
            while (end < data.size() && (static_cast<unsigned char>(data[end]) & 0xC0) == 0x80)
                ++end;
        }
        keys.append(data.mid(i, end - i));
        i = end;
    }
    return keys;
}

QString xdesk::ui::tty::key_name(const QByteArray& key)
{
    static const QHash<QByteArray, QString> NAMES = {
        {"\x1b[A", "up"}, {"\x1b[B", "down"}, {"\x1b[C", "right"}, {"\x1b[D", "left"},
        {"\x1bOA", "up"}, {"\x1bOB", "down"}, {"\x1bOC", "right"}, {"\x1bOD", "left"},
        {"\x1b[H", "home"}, {"\x1b[F", "end"}, {"\x1bOH", "home"}, {"\x1bOF", "end"}, {"\x1b[1~", "home"}, {"\x1b[4~", "end"},
        {"\x1b[5~", "pgup"}, {"\x1b[6~", "pgdn"}, {"\x1b[3~", "del"}, {"\x1b[2~", "ins"}, {"\x1b[Z", "shift+tab"},
        {"\x1bOP", "f1"}, {"\x1bOQ", "f2"}, {"\x1bOR", "f3"}, {"\x1bOS", "f4"}, {"\x1b[15~", "f5"}, {"\x1b[17~", "f6"},
        {"\x1b[18~", "f7"}, {"\x1b[19~", "f8"}, {"\x1b[20~", "f9"}, {"\x1b[21~", "f10"}, {"\x1b[23~", "f11"}, {"\x1b[24~", "f12"},
        {"\x1b[I", "focus-in"}, {"\x1b[O", "focus-out"},
        {"\x1b[1;5A", "ctrl+up"}, {"\x1b[1;5B", "ctrl+down"}, {"\x1b[1;5C", "ctrl+right"}, {"\x1b[1;5D", "ctrl+left"},
        {"\r", "enter"}, {"\n", "enter"}, {"\t", "tab"}, {"\x1b", "esc"}, {"\x7f", "backspace"}, {"\x08", "backspace"}, {" ", "space"},
    };
    const unsigned char first = key.isEmpty() ? 0 : static_cast<unsigned char>(key[0]);

    if (key.isEmpty()) return "";
    if (NAMES.contains(key)) return NAMES.value(key);
    if (key.startsWith("\x1b[200~")) return "paste";
    if (key.startsWith("\x1b[<")) return "mouse";
    if (key.size() == 1 && first < 0x20) return "ctrl+" + QString(QChar('a' + first - 1));
    if (key.size() >= 2 && first == 0x1b && key[1] != '[' && key[1] != 'O') return "alt+" + QString::fromUtf8(key.mid(1));
    if (first == 0x1b) return "unknown";
    return QString::fromUtf8(key);
}

bool xdesk::ui::tty::parse_mouse(const QByteArray& key, Mouse& mouse)
{
    QList<QByteArray> parts;

    if (!key.startsWith("\x1b[<") || key.size() < 6 || (!key.endsWith('M') && !key.endsWith('m'))) return false;
    parts = key.mid(3, key.size() - 4).split(';');
    if (parts.size() != 3) return false;
    mouse.raw = parts[0].toInt();
    mouse.col = std::max(0, parts[1].toInt() - 1);
    mouse.row = std::max(0, parts[2].toInt() - 1);
    mouse.press = key.endsWith('M');
    mouse.motion = (mouse.raw & 32) != 0;
    mouse.wheel = (mouse.raw & 64) ? ((mouse.raw & 1) ? -1 : 1) : 0;
    mouse.button = mouse.raw & 3;
    return true;
}

QByteArray xdesk::ui::tty::paste_text(const QByteArray& key)
{
    QByteArray text = key;

    if (text.startsWith("\x1b[200~")) text.remove(0, 6);
    if (text.endsWith("\x1b[201~")) text.chop(6);
    return text;
}

//----------------------------------------------------------------//
// Drawing

QColor xdesk::ui::tty::vt_color(const std::int32_t color)
{
    if (color == VT_DEFAULT_COLOR || color < 0) return QColor();
    if (color >= VT_TRUECOLOR) return QColor(QRgb(color - VT_TRUECOLOR));
    if (color < 16) return QColor(xdesk::ui::tty::BASE_COLORS[color]);
    if (color < 232) {
        // 6 x 6 x 6 cube
        const int c = color - 16;
        const int level[6] = {0, 95, 135, 175, 215, 255};
        return QColor(level[c / 36], level[(c / 6) % 6], level[c % 6]);
    }
    return QColor(8 + (color - 232) * 10, 8 + (color - 232) * 10, 8 + (color - 232) * 10);
}

QStringList xdesk::ui::tty::qr_lines(const QString& text, const bool unicode)
{
    const qrcodegen::QrCode qr = qrcodegen::QrCode::encodeText(text.toUtf8().constData(), qrcodegen::QrCode::Ecc::LOW);
    const int quiet = 2;
    const int size = qr.getSize() + quiet * 2;
    QStringList lines;

    // Ascii: two cells per module (square), one line per module
    if (!unicode) {
        for (int y = 0; y < size; ++y) {
            QString line;
            for (int x = 0; x < size; ++x) {
                const bool dark = x >= quiet && x - quiet < qr.getSize() && y >= quiet && y - quiet < qr.getSize() && qr.getModule(x - quiet, y - quiet);
                line += dark ? "  " : "##";
            }
            lines.append(line);
        }
        return lines;
    }

    // Two modules per cell (upper / lower half), light = the block drawn: the scanners want dark on light
    for (int y = 0; y < size; y += 2) {
        QString line;
        for (int x = 0; x < size; ++x) {
            const int mx = x - quiet;
            const bool top = mx >= 0 && mx < qr.getSize() && y - quiet >= 0 && y - quiet < qr.getSize() && qr.getModule(mx, y - quiet);
            const bool bottom = mx >= 0 && mx < qr.getSize() && y + 1 - quiet >= 0 && y + 1 - quiet < qr.getSize() && y + 1 < size && qr.getModule(mx, y + 1 - quiet);
            if (!top && !bottom) line += QChar(0x2588); // full block (light)
            else if (!top) line += QChar(0x2580); // upper light
            else if (!bottom) line += QChar(0x2584); // lower light
            else line += ' ';
        }
        lines.append(line);
    }
    return lines;
}
