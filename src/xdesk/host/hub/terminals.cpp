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
##  @file terminals.cpp

File Description:
##  Host: remote terminals
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xdesk/host/stream/Compress.hpp"
#include "xdesk/host/hub/Host.hpp"
#include <QDateTime>
#include <algorithm>
#include <QFile>

#define TERM_PACK_MIN 512 // bytes of terminal output from which zlib is tried

#define TERM_PACK_LAN_MS 3 // ping under which the link is faster than zlib (raw bytes)

// Output of a terminal: zlib when it pays (the bench: 3.6x on a build log, worth it under ~440 Mb/s, so not on the same LAN)
static QByteArray terminal_message(const xdesk::host::Session* session, const std::uint8_t id, const QByteArray& data)
{
    const int latency = session->stats().latency;

    if (data.size() >= TERM_PACK_MIN && session->encodings().contains("zlib") && (latency < 0 || latency >= TERM_PACK_LAN_MS)) {
        const QByteArray packed = xdesk::host::compress_with("zlib", data);
        if (!packed.isEmpty() && packed.size() * 10 < data.size() * 9) {
            xdesk::net::ByteWriter w(xdesk::net::Binary::TermPacked, static_cast<std::size_t>(packed.size()) + 6);
            return w.u8(id).u32(static_cast<std::uint32_t>(data.size())).bytes(packed).data();
        }
    }
    xdesk::net::ByteWriter w(xdesk::net::Binary::TermData, static_cast<std::size_t>(data.size()) + 2);
    return w.u8(id).bytes(data).data();
}

void xdesk::host::Host::openTerminal_(Session* session, const std::uint8_t id, const int cols, const int rows)
{
    const core::Settings& s = this->_config.settings();
    QMap<QString, QString> env;
    Terminal terminal;
    int count = 0;

    if (!session->permissions().terminal || !s.allowTerminal) {session->sendJson({{"t", "term_exit"}, {"id", id}, {"code", -1}, {"reason", "Terminal not allowed"}}); return;}
    for (const Terminal& t: this->_terminals) {
        if (t.session != session->id()) continue;
        count++;
        if (t.id == id) return;
    }
    if (count >= 4) {session->sendJson({{"t", "term_exit"}, {"id", id}, {"code", -1}, {"reason", "4 terminals at most"}}); return;}
    env["XDESK_SESSION"] = session->id();
    env["TERM"] = "xterm-256color";
    terminal.pty = platform::create_terminal(this);
    terminal.session = session->id();
    terminal.id = id;
    terminal.transcript = core::Config::logDir() + "/terminal-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + "-" + session->id() + "-" + QString::number(id) + ".log";
    if (!terminal.pty->start(s.shell.isEmpty() ? platform::default_shell() : s.shell, std::clamp(cols, 2, 1000), std::clamp(rows, 2, 1000), env)) {
        session->sendJson({{"t", "term_exit"}, {"id", id}, {"code", -1}, {"reason", terminal.pty->error()}});
        this->_log.warn("terminal", session->id(), "Terminal failed: " + terminal.pty->error());
        terminal.pty->deleteLater();
        return;
    }
    this->_guard.addTerminal(session->id(), terminal.pty->pid());
    QObject::connect(terminal.pty, &platform::ITerminal::output, this, [this, sid = session->id(), id, path = terminal.transcript](const QByteArray& data) {
        Session* s = this->_sessions.value(sid);
        QFile file(path);
        if (s) s->sendBinary(terminal_message(s, id, data));
        if (file.open(QIODevice::Append)) file.write(data);
        emit this->terminalOutput(sid, id, data);
    });
    QObject::connect(terminal.pty, &platform::ITerminal::finished, this, [this, sid = session->id(), id](const int code) {
        Session* s = this->_sessions.value(sid);
        if (s) s->sendJson({{"t", "term_exit"}, {"id", id}, {"code", code}});
        this->closeTerminal_(sid, id);
    });
    this->_terminals.append(terminal);
    session->setActivity("terminal " + QString::number(id) + " opened");
    this->_log.info("terminal", session->id(), "Terminal " + QString::number(id) + " opened (pid " + QString::number(terminal.pty->pid()) + ")", {{"transcript", terminal.transcript}});
    this->updateMarker_();
}

void xdesk::host::Host::terminalInput_(Terminal& terminal, const QByteArray& data)
{
    Session* session = this->_sessions.value(terminal.session);
    QByteArray forward;
    QFile file(terminal.transcript);

    if (!session || !session->permissions().terminal) return;

    // Line tracking: the command is checked BEFORE its Enter reaches the shell
    for (const char c: data) {
        if (c == '\r' || c == '\n') {
            const QString line = QString::fromUtf8(terminal.line);
            terminal.line.clear();
            if (!line.trimmed().isEmpty()) {
                this->_log.info("terminal", terminal.session, "$ " + line.left(500), {{"terminal", terminal.id}});
                session->setActivity("$ " + line.left(80));
            }
            if (this->_guard.checkCommand(terminal.session, line)) return; // banned, nothing forwarded
        } else if (c == 0x7F || c == 0x08) {
            if (!terminal.line.isEmpty()) terminal.line.chop(1);
        } else if (c == 0x03 || c == 0x15) terminal.line.clear(); // ctrl+c / ctrl+u
        else if (static_cast<unsigned char>(c) >= 0x20) terminal.line.append(c);
        forward.append(c);
    }
    if (file.open(QIODevice::Append)) file.write("\n[input] " + data.toHex(' ') + "\n");
    terminal.pty->write(forward);
    emit this->terminalInput(terminal.session, terminal.id, forward);
}

void xdesk::host::Host::closeTerminal_(const QString& session, const std::uint8_t id)
{
    for (qsizetype i = 0; i < this->_terminals.size(); ++i) {
        Terminal& t = this->_terminals[i];
        if (t.session != session || t.id != id) continue;
        this->_guard.removeTerminal(session, t.pty->pid());
        t.pty->disconnect(this);
        t.pty->terminate();
        t.pty->deleteLater();
        this->_log.info("terminal", session, "Terminal " + QString::number(id) + " closed");
        this->_terminals.removeAt(i);
        break;
    }
    this->updateMarker_();
}

void xdesk::host::Host::closeTerminals_(const QString& session)
{
    QList<std::uint8_t> ids;

    for (const Terminal& t: this->_terminals)
        if (t.session == session) ids.append(t.id);
    for (const std::uint8_t id: ids)
        this->closeTerminal_(session, id);
}
