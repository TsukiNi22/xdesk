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
##  @file Theme.cpp

File Description:
##  Theme in use: palette, setting, switcher, font and terminal colors
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/gui/theme/Sheets.hpp"
#include "xdesk/ui/gui/theme/Theme.hpp"
#include <QFontDatabase>
#include <QStyleFactory>
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QToolButton>
#include <QStyleHints>
#include <functional>
#include <QPalette>
#include <QFont>

static xdesk::ui::gui::Palette current;
static QString currentSetting = "system";

void xdesk::ui::gui::Theme::apply(QApplication& app, const QString& setting)
{
    static bool following = false;
    bool dark = true;

    currentSetting = (setting == "light" || setting == "dark") ? setting : QString("system");
    if (currentSetting == "light") dark = false;
    else if (currentSetting == "dark") dark = true;
    else dark = (QGuiApplication::styleHints()->colorScheme() != Qt::ColorScheme::Light);
    current = (dark ? dark_palette() : light_palette());

    // "system": follow the desktop when it switches between light and dark
    if (!following) {
        following = true;
        QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, &app, [&app](Qt::ColorScheme) {
            if (currentSetting == "system") Theme::apply(app, "system");
        });
    }

    // Fusion: same metrics on every OS, fully driven by the palette + the style sheet
    app.setStyle(QStyleFactory::create("Fusion"));
    QPalette pal;
    pal.setColor(QPalette::Window, current.window);
    pal.setColor(QPalette::WindowText, current.text);
    pal.setColor(QPalette::Base, current.surfaceAlt);
    pal.setColor(QPalette::AlternateBase, current.surface);
    pal.setColor(QPalette::Text, current.text);
    pal.setColor(QPalette::Button, current.surfaceAlt);
    pal.setColor(QPalette::ButtonText, current.text);
    pal.setColor(QPalette::Highlight, current.accent);
    pal.setColor(QPalette::HighlightedText, current.accentText);
    pal.setColor(QPalette::ToolTipBase, current.surface);
    pal.setColor(QPalette::ToolTipText, current.text);
    pal.setColor(QPalette::PlaceholderText, current.muted);
    pal.setColor(QPalette::Link, current.accent);
    pal.setColor(QPalette::Disabled, QPalette::Text, current.muted);
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, current.muted);
    pal.setColor(QPalette::Disabled, QPalette::WindowText, current.muted);
    app.setPalette(pal);

    QFont font = app.font();
    if (font.pointSizeF() < 10.0) font.setPointSizeF(10.0);
    app.setFont(font);
    app.setStyleSheet(style_sheet(current));
    app.setWindowIcon(QIcon(logo(256)));

    // The windows draw their icons again (they hold pixmaps in the old colours)
    for (QWidget* window: QApplication::topLevelWidgets())
        if (window->metaObject()->indexOfMethod("retheme_()") >= 0) QMetaObject::invokeMethod(window, "retheme_", Qt::QueuedConnection);
}

const xdesk::ui::gui::Palette& xdesk::ui::gui::Theme::palette(void)
{
    if (!current.window.isValid()) current = dark_palette();
    return current;
}

const QString& xdesk::ui::gui::Theme::setting(void) // xstyle: ignore CPP-SINGLE-STATEMENT (the setting is private to the file)
{
    return currentSetting;
}

QWidget* xdesk::ui::gui::Theme::switcher(const std::function<void(const QString&)>& saved, QWidget* parent)
{
    QWidget* box = new QWidget(parent);
    QHBoxLayout* layout = new QHBoxLayout(box);
    QButtonGroup* group = new QButtonGroup(box);

    box->setObjectName("segmented");
    box->setAttribute(Qt::WA_StyledBackground, true);
    box->setToolTip("Theme of xdesk: follow the system, or always light / dark");
    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);
    for (const QString& name: {QString("system"), QString("light"), QString("dark")}) {
        QToolButton* button = new QToolButton(box);
        button->setText(name == "system" ? "Auto" : (name == "light" ? "Light" : "Dark"));
        button->setCheckable(true);
        button->setChecked(name == currentSetting);
        button->setCursor(Qt::PointingHandCursor);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        group->addButton(button);
        layout->addWidget(button);
        QObject::connect(button, &QToolButton::clicked, box, [name, saved]() {
            QApplication* app = qobject_cast<QApplication*>(QCoreApplication::instance());
            if (!app || name == currentSetting) return;
            Theme::apply(*app, name);
            if (saved) saved(name);
        });
    }
    group->setExclusive(true);
    return box;
}

QString xdesk::ui::gui::Theme::monospaceFamily(void)
{
    const QStringList preferred = {"JetBrains Mono", "Cascadia Mono", "Fira Code", "Source Code Pro", "DejaVu Sans Mono", "Menlo", "Consolas"};
    const QStringList families = QFontDatabase::families();

    for (const QString& family: preferred)
        if (families.contains(family)) return family;
    return QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
}

QColor xdesk::ui::gui::Theme::terminalColor(const int index)
{
    static const char* base[16] = {
        "#1d2029", "#ff5d6c", "#3ecf8e", "#f5b14c", "#6d8bff", "#c678dd", "#4fc1e9", "#c8ccd8",
        "#5c6370", "#ff7a87", "#62e0a6", "#ffc97a", "#8fa7ff", "#d79bea", "#7fd6f2", "#ffffff"
    };
    static const char* lightBase[16] = {
        "#1f2430", "#c92a3f", "#12865a", "#a86a08", "#2f55e0", "#9a3fbf", "#0f86a8", "#9aa1b2",
        "#5b6273", "#e0405a", "#18a06c", "#c27c0e", "#4f6ff0", "#b259d6", "#1b9ec2", "#3a4050"
    };

    if (index < 16) return QColor(palette().dark ? base[index] : lightBase[index]);
    if (index < 232) {
        // 6x6x6 cube
        const int i = index - 16;
        const int levels[6] = {0, 95, 135, 175, 215, 255};
        return QColor(levels[(i / 36) % 6], levels[(i / 6) % 6], levels[i % 6]);
    }
    const int gray = 8 + (index - 232) * 10;
    return QColor(gray, gray, gray);
}
