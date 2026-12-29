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
##  @file Terminal.cpp

File Description:
##  Terminal device: raw mode, alternate screen, mouse, input and output
\**************************************************************/

// xstyle: ignore-file LU-ANSI (the terminal escapes are the subject of this file)

#ifdef _WIN32
    #include <windows.h>
    #include <io.h>
#endif
#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/tty/ansi/Ansi.hpp"
#include <QSocketNotifier>
#include <QThread>
#include <cstdio>
#ifndef _WIN32
    #include <sys/ioctl.h>
    #include <termios.h>
    #include <unistd.h>
#endif

#ifndef _WIN32
    static struct termios g_saved; // terminal state before the raw mode
#else
    static DWORD g_savedIn = 0; // console modes before the raw mode
    static DWORD g_savedOut = 0;
#endif

xdesk::ui::tty::Terminal::Terminal(QObject* parent)
: QObject(parent)
{
    this->_flush.setSingleShot(true);
    QObject::connect(&this->_flush, &QTimer::timeout, this, [this]() {
        const QByteArray left = this->_pending;
        this->_pending.clear();
        emit this->input(left);
    });
    this->_size = this->size();
    this->_caps = detect_capabilities();
    QObject::connect(&this->_poll, &QTimer::timeout, this, [this]() {
        const QSize current = this->size();
        if (current == this->_size) return;
        this->_size = current;
        this->_shown.clear(); // the terminal reflowed or cleared its screen
        emit this->resized(current);
    });
    this->_poll.start(250);

    // Keyboard bytes
    #ifdef _WIN32
        QThread* reader = QThread::create([this]() {
            HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
            char buffer[4096];
            DWORD count = 0;
            while (ReadFile(in, buffer, sizeof(buffer), &count, nullptr) && count > 0) {
                const QByteArray data(buffer, static_cast<qsizetype>(count));
                QMetaObject::invokeMethod(this, [this, data]() {this->feed_(data);}, Qt::QueuedConnection);
            }
        });
        reader->setParent(this);
        reader->start();
        this->_reader = reader;
    #else
        QSocketNotifier* notifier = new QSocketNotifier(STDIN_FILENO, QSocketNotifier::Read, this);
        QObject::connect(notifier, &QSocketNotifier::activated, this, [this, notifier]() {
            char buffer[4096];
            const ssize_t count = ::read(STDIN_FILENO, buffer, sizeof(buffer));
            if (count <= 0) {notifier->setEnabled(false); return;}
            this->feed_(QByteArray(buffer, static_cast<qsizetype>(count)));
        });
        this->_reader = notifier;
    #endif
}

void xdesk::ui::tty::Terminal::feed_(const QByteArray& data)
{
    this->_flush.stop();
    this->_pending += data;
    const QByteArray ready = take_input(this->_pending);
    if (!ready.isEmpty()) emit this->input(ready);
    // Shorter than a paste: a cut character or sequence, or the Esc key itself
    if (!this->_pending.isEmpty() && this->_pending.size() < 6) this->_flush.start(50);
}

xdesk::ui::tty::Terminal::~Terminal()
{
    this->restore();
    #ifdef _WIN32
        // The reader is blocked in ReadFile: the process exit ends it
        if (this->_reader) static_cast<QThread*>(this->_reader)->setParent(nullptr);
    #endif
}

bool xdesk::ui::tty::Terminal::isTty(void)
{
    #ifdef _WIN32
        return _isatty(_fileno(stdin)) && _isatty(_fileno(stdout));
    #else
        return isatty(STDIN_FILENO) && isatty(STDOUT_FILENO);
    #endif
}

void xdesk::ui::tty::Terminal::enableRaw(void)
{
    if (this->_raw) return;
    #ifdef _WIN32
        HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
        HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
        GetConsoleMode(in, &g_savedIn);
        GetConsoleMode(out, &g_savedOut);
        SetConsoleMode(in, ENABLE_VIRTUAL_TERMINAL_INPUT | ENABLE_WINDOW_INPUT);
        SetConsoleMode(out, g_savedOut | ENABLE_VIRTUAL_TERMINAL_PROCESSING | DISABLE_NEWLINE_AUTO_RETURN);
        SetConsoleOutputCP(CP_UTF8);
    #else
        struct termios raw;
        if (tcgetattr(STDIN_FILENO, &g_saved) != 0) return;
        raw = g_saved;
        cfmakeraw(&raw);
        raw.c_oflag |= OPOST | ONLCR; // keep \n -> \r\n for the panel output
        (void)tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    #endif
    this->_raw = true;
}

void xdesk::ui::tty::Terminal::enterAlternate(void)
{
    this->_alternate = true;
    this->_shown.clear();
    this->write("\x1b[?1049h\x1b[?25l\x1b[?2004h\x1b[2J");
    if (this->_caps.mouse) this->write("\x1b[?1004h"); // focus reports (ESC [ I / ESC [ O): the host pauses the remote input while the panel is used
}

void xdesk::ui::tty::Terminal::setMouse(const bool enabled, const bool motion)
{
    if (!this->_caps.mouse) return;
    if (!enabled) this->write("\x1b[?1000l\x1b[?1002l\x1b[?1003l\x1b[?1006l");
    else this->write(motion ? QByteArray("\x1b[?1000h\x1b[?1003h\x1b[?1006h") : QByteArray("\x1b[?1003l\x1b[?1000h\x1b[?1006h"));
}

void xdesk::ui::tty::Terminal::present(const Canvas& canvas, const QPoint& cursor)
{
    QByteArray out = "\x1b[?2026h\x1b[?25l"; // synchronized output: the terminal shows the frame at once (ignored when unknown)

    if (this->_shown.size() != canvas.height()) {
        this->_shown = QVector<QByteArray>(canvas.height());
        out += "\x1b[0m\x1b[2J";
    }
    for (int y = 0; y < canvas.height(); ++y) {
        QByteArray row = canvas.row(y, this->_caps);
        if (row == this->_shown[y]) continue;
        out += move(y + 1, 1) + row;
        this->_shown[y] = std::move(row);
    }
    if (cursor.x() >= 0 && cursor.y() >= 0) out += move(cursor.y() + 1, cursor.x() + 1) + "\x1b[?25h";
    out += "\x1b[?2026l";
    this->write(out);
}

void xdesk::ui::tty::Terminal::restore(void)
{
    if (this->_alternate) this->write("\x1b[?1004l\x1b[?1000l\x1b[?1002l\x1b[?1003l\x1b[?1006l\x1b[?2004l\x1b[?1l\x1b[0m\x1b[?25h\x1b[?1049l");
    this->_alternate = false;
    if (!this->_raw) return;
    #ifdef _WIN32
        SetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), g_savedIn);
        SetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), g_savedOut);
    #else
        tcsetattr(STDIN_FILENO, TCSANOW, &g_saved);
    #endif
    this->_raw = false;
}

void xdesk::ui::tty::Terminal::write(const QByteArray& data)
{
    std::fwrite(data.constData(), 1, static_cast<std::size_t>(data.size()), stdout);
    std::fflush(stdout);
}

QSize xdesk::ui::tty::Terminal::size(void) const
{
    #ifdef _WIN32
        CONSOLE_SCREEN_BUFFER_INFO info;
        if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info))
            return QSize(info.srWindow.Right - info.srWindow.Left + 1, info.srWindow.Bottom - info.srWindow.Top + 1);
    #else
        struct winsize ws;
        if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) return QSize(ws.ws_col, ws.ws_row);
    #endif
    return QSize(80, 24);
}
