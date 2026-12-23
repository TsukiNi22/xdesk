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
##  @file settings.cpp

File Description:
##  Settings page
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/tty/host/SettingFields.hpp"
#include "xdesk/ui/tty/host/HostTui.hpp"
#include "xdesk/ui/tty/ansi/Paint.hpp"
#include "xdesk/core/Config.hpp"
#include <algorithm>
#include <QVariant>

void xdesk::ui::tty::HostTui::saveSettings_(void)
{
    if (this->locked_()) return;
    try {
        if (!this->_host.applySettings(this->_draft)) {this->flash_("Locked: settings unchanged", true); return;}
    } catch (const std::exception& e) {
        this->flash_(QString("Settings not applied: ") + e.what(), true);
        return;
    }
    this->_draft = this->_host.config().settings();
    this->flash_("Settings saved");
}

void xdesk::ui::tty::HostTui::changeField_(const int delta, const bool edit)
{
    const QList<SettingField>& fields = settings_fields();
    const SettingField& field = fields[std::clamp(this->_field, 0, static_cast<int>(fields.size()) - 1)];
    const QVariant value = field.get(this->_draft);

    switch (field.kind) {
        case FieldKind::Toggle: field.set(this->_draft, !value.toBool()); break;
        case FieldKind::Choice: {
            int index = -1;
            for (int i = 0; i < field.choices.size(); ++i)
                if (field.choices[i].second == value) index = i;
            index = (index + (delta == 0 ? 1 : delta) + static_cast<int>(field.choices.size())) % static_cast<int>(field.choices.size());
            field.set(this->_draft, field.choices[index].second);
            break;
        }
        case FieldKind::Number:
            if (edit) this->ask_(field.label + " (" + QString::number(field.min) + " - " + QString::number(field.max) + ")", QString::number(value.toInt()), [this, field](const QString& text) {
                bool ok = false;
                const int number = text.trimmed().toInt(&ok);
                if (!ok) {this->flash_("Not a number: unchanged", true); return;}
                field.set(this->_draft, std::clamp(number, field.min, field.max));
            });
            else field.set(this->_draft, std::clamp(value.toInt() + delta * field.step, field.min, field.max));
            break;
        case FieldKind::Text:
            this->ask_(field.label, value.toString(), [this, field](const QString& text) {field.set(this->_draft, text);});
            break;
    }
}

void xdesk::ui::tty::HostTui::drawSettings_(const QRect& area)
{
    const int w = area.width();
    const QList<SettingField>& fields = settings_fields();
    const core::Settings& saved = this->_host.config().settings();
    const int selected = std::clamp(this->_field, 0, static_cast<int>(fields.size()) - 1);
    QStringList sections;
    int dirty = 0;

    for (const SettingField& field: fields) {
        if (!sections.contains(field.section)) sections.append(field.section);
        if (field.get(this->_draft) != field.get(saved)) dirty++;
    }

    // One field row: label, value (arrows and toggles clickable)
    const std::function<void(const int, const int, const int, const int)> row = [&](const int index, const int x, const int y, const int width) {
        const SettingField& field = fields[index];
        const bool current = index == selected;
        const bool changed = field.get(this->_draft) != field.get(saved);
        const Style base = current ? st(QColor(), SELECTED) : st();
        const int labelW = std::min(38, width * 3 / 5);
        QString value = field_value(field, this->_draft);
        if (field.kind == FieldKind::Text && value.isEmpty()) value = field.label == "Public address" ? "my.domain.tld (manual exposure)" : (field.label == "Terminal shell" ? "default shell" : "-");
        if (current) this->select_(QRect(x - 2, y, width + 4, 1));
        this->_canvas.text(x, y, (changed ? "● " : "  ") + field.label, changed ? st(ACCENT, base.bg, true) : st(current ? QColor() : MUTED, base.bg, current), labelW);
        const bool on = field.kind == FieldKind::Toggle && field.get(this->_draft).toBool();
        const Style look = field.kind == FieldKind::Text && field.get(this->_draft).toString().isEmpty() ? st(BORDER_TEXT, base.bg) : st(field.kind == FieldKind::Toggle ? (on ? ACCENT : MUTED) : QColor(), base.bg, current || on);
        const int end = this->_canvas.text(x + labelW + 1, y, value, look, width - labelW - 1);
        this->_hits.append(Hit{QRect(x - 2, y, width + 4, 1), [this, index]() {
            if (this->_field == index) this->changeField_(0, true); // second click: change it
            this->_field = index;
        }});
        if (field.kind == FieldKind::Choice || field.kind == FieldKind::Number) {
            // The arrows step the value at once
            this->_hits.append(Hit{QRect(x + labelW + 1, y, 2, 1), [this, index]() {this->_field = index; this->changeField_(-1, false);}});
            this->_hits.append(Hit{QRect(std::max(x + labelW + 1, end - 2), y, 2, 1), [this, index]() {this->_field = index; this->changeField_(1, false);}});
        }
    };

    const int bottom = area.bottom() - 1;
    if (w >= 110 && area.height() >= 18) {
        // Two columns of cards: network and stream on the left, access on the right
        const int half = (w - 3) / 2;
        int columnY[2] = {area.top(), area.top()};
        for (const QString& section: sections) {
            QList<int> indexes;
            for (int i = 0; i < fields.size(); ++i)
                if (fields[i].section == section) indexes.append(i);
            const int column = section == sections.last() ? 1 : 0;
            const int x = column == 0 ? 1 : 2 + half;
            const int height = std::min(static_cast<int>(indexes.size()) + 2, bottom - columnY[column] + 1);
            if (height < 3) continue;
            const QRect inside = this->card_(QRect(x, columnY[column], half, height), section);
            for (int i = 0; i < indexes.size() && inside.top() + i <= inside.bottom(); ++i)
                (void)row(indexes[i], inside.left(), inside.top() + i, inside.width());
            columnY[column] += height + 1;
        }
    } else {
        // One column: section titles and the lines around the selected field
        QList<int> rows; // field index per line (-1 - section = its title, -1000 = a gap)
        for (int i = 0; i < fields.size(); ++i) {
            if (i == 0 || fields[i].section != fields[i - 1].section) {
                if (i > 0) rows.append(-1000);
                rows.append(-1 - i);
            }
            rows.append(i);
        }
        const int room = bottom - area.top();
        int at = 0;
        for (int i = 0; i < rows.size(); ++i)
            if (rows[i] == selected) at = i;
        const int first = std::clamp(at - room / 2, 0, std::max(0, static_cast<int>(rows.size()) - room));
        for (int i = first, y = area.top(); i < rows.size() && y < area.top() + room; ++i, ++y) {
            const int index = rows[i];
            if (index == -1000) continue;
            if (index < 0) {
                const int end = this->_canvas.text(2, y, "─ " + fields[-1 - index].section + " ", st(ACCENT, QColor(), true));
                this->_canvas.fill(QRect(end, y, w - end - 2, 1), st(BORDER), U'─');
                continue;
            }
            (void)row(index, 4, y, w - 8);
        }
    }

    // Save line
    const int y = area.bottom();
    if (this->_host.localActionsLocked()) this->_canvas.text(2, y, "▲ Locked: a remote session controls this PC or has a terminal: settings cannot be saved now", st(WARN, QColor(), true), w - 4);
    else if (dirty > 0) {
        const int end = this->_canvas.text(2, y, "● " + QString::number(dirty) + " unsaved change(s)   ", st(WARN, QColor(), true), w - 4);
        const int save = this->_canvas.text(end, y, " ✓ Save  ctrl+s ", st(DARK, ACCENT, true));
        const int revert = this->_canvas.text(save + 1, y, " ↺ Revert  r ", st(DARK, MUTED, true));
        this->_hits.append(Hit{QRect(end, y, save - end, 1), [this]() {this->saveSettings_();}});
        this->_hits.append(Hit{QRect(save + 1, y, revert - save - 1, 1), [this]() {this->pageKey_("r");}});
    } else this->_canvas.text(2, y, "✓ Saved in " + core::Config::configDir() + "/config.json", st(BORDER_TEXT), w - 4);
}
