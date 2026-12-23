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
##  @file logs.cpp

File Description:
##  Logs page: the audit log
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/tty/host/HostTui.hpp"
#include "xdesk/ui/tty/ansi/Paint.hpp"
#include <QJsonDocument>
#include <QDateTime>
#include <algorithm>

#define MAX_LOGS 3000 // entries kept in memory

QList<QJsonObject> xdesk::ui::tty::HostTui::filteredLogs_(void) const
{
    QList<QJsonObject> out;

    for (const QJsonObject& e: this->_logs) {
        if (this->_logLevel > 0 && e.value("level").toString() != LOG_LEVELS[this->_logLevel]) continue;
        if (this->_logCategory > 0 && e.value("cat").toString() != LOG_CATEGORIES[this->_logCategory]) continue;
        if (!this->_logSearch.isEmpty() && !QString::fromUtf8(QJsonDocument(e).toJson(QJsonDocument::Compact)).contains(this->_logSearch, Qt::CaseInsensitive)) continue;
        out.append(e);
    }
    return out;
}

void xdesk::ui::tty::HostTui::addLog_(const QJsonObject& entry)
{
    this->_logs.append(entry);
    while (this->_logs.size() > MAX_LOGS)
        this->_logs.removeFirst();
}

void xdesk::ui::tty::HostTui::drawLogs_(const QRect& area)
{
    const int w = area.width();
    const QList<QJsonObject> logs = this->filteredLogs_();
    const int selected = logs.isEmpty() ? -1 : (this->_logRow < 0 ? static_cast<int>(logs.size()) - 1 : std::clamp(this->_logRow, 0, static_cast<int>(logs.size()) - 1));
    int x = 2;
    int y = area.top();

    // Filters (clickable chips)
    for (const std::tuple<QString, QString, QString>& f: QList<std::tuple<QString, QString, QString>>{{"l", "Level", LOG_LEVELS[this->_logLevel]}, {"c", "Category", LOG_CATEGORIES[this->_logCategory]}, {"/", "Search", this->_logSearch.isEmpty() ? QString("-") : this->_logSearch}}) {
        const int start = x;
        const QString key = std::get<0>(f);
        x = this->_canvas.text(x, y, std::get<1>(f) + " ", st(MUTED));
        x = this->_canvas.text(x, y, " " + std::get<2>(f) + " ▾ ", st(QColor(Qt::white), SELECTED, true));
        x = this->_canvas.text(x, y, " " + key + "   ", st(BORDER_TEXT));
        this->_hits.append(Hit{QRect(start, y, x - start, 1), [this, key]() {this->pageKey_(key);}});
    }
    y += 2;
    const QRect inside = this->card_(QRect(1, y, w - 2, area.bottom() - y + 1), "Log", QString::number(logs.size()) + " entries" + (this->_logRow < 0 ? " · following" : ""));
    const int rows = inside.height();
    const int first = std::clamp(selected - rows + 1, 0, std::max(0, static_cast<int>(logs.size()) - rows));
    if (logs.isEmpty()) this->_canvas.text(inside.left(), inside.top(), "nothing matches these filters", st(MUTED));
    for (int i = first, row = inside.top(); i < logs.size() && row <= inside.bottom(); ++i, ++row) {
        const QJsonObject& e = logs[i];
        const QString level = e.value("level").toString();
        const bool current = i == selected && this->_logRow >= 0;
        const Style base = current ? st(QColor(), SELECTED) : st();
        const QColor color = level == "alert" ? BAD : (level == "warn" ? WARN : MUTED);
        if (current) this->select_(QRect(1, row, w - 2, 1));
        this->_canvas.text(inside.left(), row, QDateTime::fromMSecsSinceEpoch(e.value("ts").toInteger()).toString("MM-dd HH:mm:ss"), st(BORDER_TEXT, base.bg));
        this->_canvas.text(inside.left() + 15, row, (level == "info" ? "· " : "▲ ") + fit(level, 5), st(color, base.bg, level != "info"));
        this->_canvas.text(inside.left() + 23, row, fit(e.value("cat").toString(), 9) + " " + fit(e.value("session").toString(), 8), st(MUTED, base.bg));
        this->_canvas.text(inside.left() + 42, row, e.value("msg").toString(), st(level == "alert" ? BAD : QColor(), base.bg), inside.width() - 42);
        this->_hits.append(Hit{QRect(1, row, w - 2, 1), [this, i, current]() {
            this->_logRow = i;
            if (current) this->onKey_("enter", "\r"); // second click: the details
        }});
    }
}
