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
##  @file style.cpp

File Description:
##  Style sheet of the graphical interface and look of its tables
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/gui/theme/Theme.hpp"
#include "xdesk/ui/gui/theme/Sheets.hpp"
#include <QStyledItemDelegate>
#include <QTemporaryDir>
#include <QToolButton>
#include <functional>
#include <QToolBar>
#include <QPainter>
#include <QFile>

// Rows of the tables / trees: no focus frame on the clicked cell, one accent bar at the start of the selected row
class RowDelegate final: public QStyledItemDelegate {
    public:
        // ------------ Function ---------- //
        void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
        {
            QStyleOptionViewItem item = option;

            item.state &= ~QStyle::State_HasFocus;
            QStyledItemDelegate::paint(painter, item, index);
            if ((option.state & QStyle::State_Selected) && index.column() == 0)
                painter->fillRect(QRect(option.rect.left(), option.rect.top(), 3, option.rect.height()), xdesk::ui::gui::Theme::palette().accent);
        };

        QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override {return QStyledItemDelegate::sizeHint(option, index) + QSize(24, 0);}; // + the 10 px padding of each side (style sheet)

        // ---------- Constructor --------- //
        explicit RowDelegate(QObject* parent): QStyledItemDelegate(parent) { /* Nothing */ };
};

// Glyphs of the style sheet (check mark, chevrons): drawn once per colour in a private temporary folder (the style sheets only take files)
static QString glyph_image(const QString& glyph, const QColor& color)
{
    static QTemporaryDir dir;
    const QString path = dir.path() + "/" + glyph + "-" + color.name().mid(1) + ".png";

    if (QFile::exists(path)) return path;
    for (const int scale: {1, 2}) {
        QPixmap pix(16 * scale, 16 * scale);
        pix.fill(Qt::transparent);
        QPainter p(&pix);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(scale, scale);
        if (glyph == "check") {
            p.setPen(QPen(color, 2.2, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
            p.drawPolyline(QPolygonF({QPointF(3.5, 8.5), QPointF(6.5, 11.5), QPointF(12.5, 4.5)}));
        } else {
            const double tip = glyph == "down" ? 10.5 : 5.5;
            const double base = glyph == "down" ? 6.0 : 10.0;
            p.setPen(QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPolyline(QPolygonF({QPointF(4.0, base), QPointF(8.0, tip), QPointF(12.0, base)}));
        }
        p.end();
        (void)pix.save(scale == 1 ? path : QString(path).replace(".png", "@2x.png"), "PNG");
    }
    return path;
}

QString xdesk::ui::gui::style_sheet(const Palette& p)
{
    QString qss = R"(
* { color: @text; outline: 0; }
QMainWindow, QDialog, QStackedWidget > QWidget, QScrollArea, QScrollArea > QWidget > QWidget { background: @window; }
QToolTip { background: @surface; color: @text; border: 1px solid @border; padding: 5px 8px; }

#sidebar { background: @sidebar; border-right: 1px solid @border; }
#sidebar QListWidget { background: transparent; border: none; }
#sidebar QListWidget::item { padding: 9px 12px; margin: 0; border: none; border-left: 3px solid transparent; color: @muted; }
#sidebar QListWidget::item:hover { background: @surfaceAlt; color: @text; }
#sidebar QListWidget::item:selected { background: @accentSoft; color: @text; border-left: 3px solid @accent; }
#brand { font-size: 16px; font-weight: 800; letter-spacing: 1px; }
#version { color: @muted; font-family: "@mono"; font-size: 11px; }
#rule { background: @border; max-height: 1px; min-height: 1px; }

#card { background: @surface; border: 1px solid @border; border-radius: 4px; }
#card[accent="true"] { border-top: 2px solid @accent; }
#cardHead { background: @surfaceHead; border: none; border-bottom: 1px solid @border; border-top-left-radius: 3px; border-top-right-radius: 3px; min-height: 40px; }
#cardHead #subtitle { color: @text; }
#card QTableWidget, #card QTreeWidget, #card QPlainTextEdit { border: none; border-radius: 0; }
#card QTabWidget::pane { border: none; border-top: 1px solid @border; }
#pageHead #title { padding: 0; }
#title { font-size: 22px; font-weight: 700; }
#subtitle { font-size: 11px; font-weight: 700; letter-spacing: 1px; color: @muted; }
#muted, QLabel[muted="true"] { color: @muted; }
#mono { font-family: "@mono"; }
#code { font-family: "@mono"; font-size: 44px; font-weight: 700; letter-spacing: 8px; color: @accent; background: @surfaceAlt; border-left: 3px solid @accent; padding: 4px 14px; }
#banner { background: @danger; border-radius: 3px; }
#banner QLabel { color: white; font-weight: 600; }
#focusBanner { background: @surface; border: 1px solid @warning; border-radius: 3px; }
#focusBanner QLabel { font-weight: 600; }
#badge { border-radius: 2px; padding: 1px 6px; background: @surfaceAlt; color: @muted; font-family: "@mono"; font-size: 11px; }
#pill { font-family: "@mono"; font-size: 11px; font-weight: 700; letter-spacing: 1px; padding: 4px 10px; border-radius: 2px; }
#pill[on="true"] { color: @success; background: @successSoft; border: 1px solid @success; }
#pill[on="false"] { color: @danger; background: @dangerSoft; border: 1px solid @danger; }
#code[off="true"] { color: @muted; border-left-color: @border; }
#endpoint { background: transparent; border: none; border-bottom: 1px solid @border; }
#endpoint[last="true"] { border-bottom: none; }
#endpoint:hover { background: @accentSoft; }
#tag { font-family: "@mono"; font-size: 10px; font-weight: 700; letter-spacing: 1px; padding: 3px 0; border: 1px solid @border; border-radius: 2px; color: @muted; background: @surfaceAlt; }
#tag[kind="tailscale"] { color: @accent; border-color: @accent; background: @accentSoft; }
#tag[kind="internet"] { color: @warning; border-color: @warning; }
#tag[kind="lan"] { color: @text; }
#address { font-family: "@mono"; font-size: 13px; font-weight: 600; }
#qr { background: white; border: 1px solid @border; border-radius: 4px; padding: 10px; }
QLabel[tone="success"] { color: @success; }
QLabel[tone="warning"] { color: @warning; }
QLabel[tone="danger"] { color: @danger; }
QLabel[tone="accent"] { color: @accent; }
QLabel[tone="muted"] { color: @muted; }

QPushButton, QToolButton { background: @surfaceAlt; border: 1px solid @border; border-radius: 3px; padding: 6px 14px; font-weight: 600; }
QPushButton:hover, QToolButton:hover { border-color: @accent; }
QPushButton:pressed, QToolButton:pressed { background: @border; }
QPushButton:disabled, QToolButton:disabled { color: @muted; background: @surface; }
QToolButton:checked { background: @accentSoft; border-color: @accent; color: @text; }
QPushButton[kind="primary"] { background: @accent; color: @accentText; border: 1px solid @accent; }
QPushButton[kind="primary"]:hover { background: @accentHover; }
QPushButton[kind="primary"]:disabled { background: @border; border-color: @border; color: @muted; }
QPushButton[kind="danger"] { background: transparent; color: @danger; border: 1px solid @danger; }
QPushButton[kind="danger"]:hover { background: @danger; color: white; }
QPushButton[kind="ghost"] { background: transparent; border: 1px solid transparent; color: @muted; padding: 6px 8px; }
QPushButton[kind="ghost"]:hover { color: @text; border-color: @border; }
QPushButton#share { padding: 11px 14px; font-weight: 700; font-size: 13px; text-align: left; border-radius: 3px; }
QPushButton#share[on="false"] { background: @success; color: @accentText; border: 1px solid @success; }
QPushButton#share[on="false"]:hover { background: @accentHover; }
QPushButton#share[on="true"] { background: @danger; color: white; border: 1px solid @danger; }
QPushButton#share[on="true"]:hover { background: @dangerHover; }

#segmented { background: @surfaceAlt; border: 1px solid @border; border-radius: 3px; }
#segmented QToolButton { background: transparent; border: none; border-radius: 0; padding: 5px 0; color: @muted; font-weight: 600; font-size: 11px; }
#segmented QToolButton:hover { color: @text; }
#segmented QToolButton:checked { background: @accent; color: @accentText; }

QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QPlainTextEdit, QTextEdit {
    background: @surfaceAlt; border: 1px solid @border; border-radius: 3px; padding: 5px 8px;
    selection-background-color: @accent; selection-color: @accentText;
}
QLineEdit#codeInput { font-family: "@mono"; font-size: 16px; letter-spacing: 2px; padding: 7px 10px; }
QLineEdit:hover, QSpinBox:hover, QDoubleSpinBox:hover, QComboBox:hover { border-color: @borderHover; }
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus, QPlainTextEdit:focus { border-color: @accent; }
QPushButton:focus, QToolBar QToolButton:focus { border: 1px solid @accent; }
QCheckBox:focus, QRadioButton:focus { color: @accent; }
QLineEdit:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled, QComboBox:disabled { color: @muted; background: @surface; }

QComboBox { padding-right: 30px; }
QComboBox::drop-down { subcontrol-origin: border; subcontrol-position: center right; width: 26px; border: none; border-left: 1px solid @border; }
QComboBox::down-arrow { image: url(@chevronDown); width: 14px; height: 14px; }
QComboBox::down-arrow:on { image: url(@chevronUp); }
QComboBox::down-arrow:disabled { image: url(@chevronOff); }
QComboBox QAbstractItemView { background: @surface; border: 1px solid @border; padding: 4px; outline: 0; selection-background-color: @accentSoft; selection-color: @text; }
QComboBox QAbstractItemView::item { min-height: 28px; padding: 0 8px; }

QSpinBox, QDoubleSpinBox { padding-right: 26px; }
QSpinBox::up-button, QDoubleSpinBox::up-button { subcontrol-origin: border; subcontrol-position: top right; width: 22px; border: none; border-left: 1px solid @border; border-bottom: 1px solid @border; border-top-right-radius: 3px; }
QSpinBox::down-button, QDoubleSpinBox::down-button { subcontrol-origin: border; subcontrol-position: bottom right; width: 22px; border: none; border-left: 1px solid @border; border-bottom-right-radius: 3px; }
QSpinBox::up-button:hover, QDoubleSpinBox::up-button:hover, QSpinBox::down-button:hover, QDoubleSpinBox::down-button:hover { background: @accentSoft; }
QSpinBox::up-arrow, QDoubleSpinBox::up-arrow { image: url(@chevronUp); width: 11px; height: 11px; }
QSpinBox::down-arrow, QDoubleSpinBox::down-arrow { image: url(@chevronDown); width: 11px; height: 11px; }
QSpinBox::up-arrow:disabled, QSpinBox::up-arrow:off, QDoubleSpinBox::up-arrow:disabled, QDoubleSpinBox::up-arrow:off { image: url(@chevronUpOff); }
QSpinBox::down-arrow:disabled, QSpinBox::down-arrow:off, QDoubleSpinBox::down-arrow:disabled, QDoubleSpinBox::down-arrow:off { image: url(@chevronOff); }

QCheckBox { spacing: 8px; }
QCheckBox::indicator { width: 16px; height: 16px; border-radius: 2px; border: 1px solid @muted; background: @surfaceAlt; }
QCheckBox::indicator:hover { border-color: @accent; }
QCheckBox::indicator:checked { background: @accent; border-color: @accent; image: url(@checkOn); }
QCheckBox::indicator:checked:disabled { background: @border; border-color: @border; image: url(@checkOff); }
QCheckBox::indicator:disabled { background: @surface; border-color: @border; }
QCheckBox:disabled { color: @muted; }

QSlider::groove:horizontal { height: 3px; background: @border; }
QSlider::sub-page:horizontal { background: @accent; }
QSlider::handle:horizontal { background: @accent; width: 10px; height: 14px; margin: -6px 0; border-radius: 1px; }
QProgressBar { background: @surfaceAlt; border: none; max-height: 3px; }
QProgressBar::chunk { background: @accent; }

QTableWidget, QTreeWidget, QListWidget {
    background: @surface; border: 1px solid @border; border-radius: 0; gridline-color: transparent;
    alternate-background-color: @surfaceAlt; selection-background-color: @accentSoft; selection-color: @text;
}
QTableWidget::item, QTreeWidget::item { padding: 6px 10px; border: none; }
QTableWidget::item:hover, QTreeWidget::item:hover { background: @rowHover; }
QTableWidget::item:selected, QTreeWidget::item:selected { background: @accentSoft; color: @text; }
QHeaderView::section { background: @surfaceHead; color: @muted; border: none; border-bottom: 1px solid @border; padding: 8px 10px; font-weight: 700; font-size: 11px; }
QTableCornerButton::section { background: @surface; border: none; }

QTabWidget::pane { border: 1px solid @border; top: -1px; background: @surface; }
QTabBar { qproperty-drawBase: 0; } /* the base line of Qt is cut by the selected tab: the pane draws the line */
QTabBar:focus { outline: none; }
QTabBar::tab { background: transparent; color: @muted; padding: 7px 16px; border: none; border-bottom: 2px solid transparent; font-weight: 600; }
QTabBar::tab:selected { color: @text; border-bottom: 2px solid @accent; }
QTabBar::tab:hover { color: @text; }

QToolBar { background: @surface; border: none; border-bottom: 1px solid @border; padding: 3px; spacing: 4px; }
QToolBar QToolButton { background: transparent; border: 1px solid transparent; padding: 5px 9px; }
QToolBar QToolButton:hover { border-color: @border; background: @surfaceAlt; }
QStatusBar { background: @surface; color: @muted; border-top: 1px solid @border; }
QMenu { background: @surface; border: 1px solid @border; padding: 4px; }
QMenu::item { padding: 6px 18px; border-left: 2px solid transparent; }
QMenu::item:selected { background: @accentSoft; border-left: 2px solid @accent; }
QMenu::separator { height: 1px; background: @border; margin: 4px 6px; }

QScrollBar:vertical { background: transparent; width: 8px; margin: 0; }
QScrollBar::handle:vertical { background: @border; min-height: 30px; }
QScrollBar::handle:vertical:hover { background: @muted; }
QScrollBar:horizontal { background: transparent; height: 8px; margin: 0; }
QScrollBar::handle:horizontal { background: @border; min-width: 30px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
QSplitter::handle { background: @border; }
QSplitter#gap::handle { background: transparent; }
QSplitter::handle:horizontal { width: 1px; }
QSplitter::handle:vertical { height: 1px; }
)";
    const std::function<QString(const QColor&, const double)> rgba = [](const QColor& c, const double alpha) {
        return QString("rgba(%1, %2, %3, %4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(alpha, 0, 'f', 2);
    };

    qss.replace("@accentSoft", rgba(p.accent, p.dark ? 0.14 : 0.12));
    qss.replace("@successSoft", rgba(p.success, p.dark ? 0.12 : 0.10));
    qss.replace("@dangerSoft", rgba(p.danger, p.dark ? 0.12 : 0.10));
    qss.replace("@dangerHover", (p.dark ? p.danger.lighter(110) : p.danger.darker(112)).name());
    qss.replace("@surfaceHead", (p.dark ? p.surface.lighter(112) : p.surface.darker(102)).name());
    qss.replace("@checkOn", glyph_image("check", p.accentText));
    qss.replace("@checkOff", glyph_image("check", p.muted));
    qss.replace("@chevronDown", glyph_image("down", p.text));
    qss.replace("@chevronUpOff", glyph_image("up", p.border));
    qss.replace("@chevronUp", glyph_image("up", p.text));
    qss.replace("@chevronOff", glyph_image("down", p.border));
    qss.replace("@borderHover", (p.dark ? p.border.lighter(140) : p.border.darker(118)).name());
    qss.replace("@rowHover", rgba(p.text, p.dark ? 0.04 : 0.035));
    qss.replace("@accentHover", (p.dark ? p.accent.lighter(112) : p.accent.darker(115)).name());
    qss.replace("@accentText", p.accentText.name());
    qss.replace("@accent", p.accent.name());
    qss.replace("@surfaceAlt", p.surfaceAlt.name());
    qss.replace("@surface", p.surface.name());
    qss.replace("@sidebar", p.sidebar.name());
    qss.replace("@window", p.window.name());
    qss.replace("@border", p.border.name());
    qss.replace("@text", p.text.name());
    qss.replace("@muted", p.muted.name());
    qss.replace("@success", p.success.name());
    qss.replace("@warning", p.warning.name());
    qss.replace("@danger", p.danger.name());
    qss.replace("@mono", xdesk::ui::gui::Theme::monospaceFamily());
    return qss;
}

void xdesk::ui::gui::Theme::decorate(QAbstractItemView* view)
{
    view->setItemDelegate(new RowDelegate(view));
    view->setFocusPolicy(Qt::StrongFocus);
    view->setMouseTracking(true); // hover of the rows
}
