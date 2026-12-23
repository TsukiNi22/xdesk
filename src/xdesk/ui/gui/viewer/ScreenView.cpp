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
##  @file ScreenView.cpp

File Description:
##  Remote screen widget: painting, mouse, keyboard and cursor
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/gui/viewer/ScreenView.hpp"
#include "xdesk/desktop/input/Keymap.hpp"
#include <QWheelEvent>
#include <QMainWindow>
#include <QScrollArea>
#include <QStatusBar>
#include <algorithm>
#include <QKeyEvent>
#include <QPainter>
#include <QCursor>
#include <QPixmap>

//----------------------------------------------------------------//
// Screen view
xdesk::ui::gui::ScreenView::ScreenView(client::Client& client, QWidget* parent)
: QWidget(parent), _client{client}
{
    this->setFocusPolicy(Qt::StrongFocus);
    this->setMouseTracking(true);
    this->setAttribute(Qt::WA_OpaquePaintEvent);
    this->setAttribute(Qt::WA_InputMethodEnabled, false);
    QObject::connect(&client, &client::Client::frameUpdated, this, [this](const QRect&) {
        if (!this->_fit && this->size() != this->_client.canvas().size()) this->place_(); // 1:1: the view follows the size of the host screen
        this->update();
    });
    QObject::connect(&client, &client::Client::cursorMoved, this, &ScreenView::setCursor);
    QObject::connect(&client, &client::Client::cursorShape, this, &ScreenView::setCursorShape);
    QObject::connect(&client, &client::Client::cursorMode, this, &ScreenView::setCursorEmbedded);
}

void xdesk::ui::gui::ScreenView::setFit(const bool fit)
{
    this->_fit = fit;
    this->place_();
    this->update();
}

// Fit: the view fills its scroll area; 1:1: the size of the host screen, the scroll area scrolls (never the window that grows)
void xdesk::ui::gui::ScreenView::place_(void)
{
    QScrollArea* area = qobject_cast<QScrollArea*>(this->parentWidget() ? this->parentWidget()->parentWidget() : nullptr);
    const QSize canvas = this->_client.canvas().size();

    this->setMinimumSize(160, 90);
    if (!area) return;
    area->setWidgetResizable(this->_fit);
    if (!this->_fit) this->resize(canvas.isEmpty() ? QSize(160, 90) : canvas);
}

void xdesk::ui::gui::ScreenView::setControl(const bool control)
{
    this->_control = control;
    this->setCursor(this->_cursor, this->_cursorVisible);
    this->applyCursor_();
}

// Controlling: the cursor of this computer with the shape of the host one, at the local mouse (no round trip, like Chrome
// Remote Desktop); the host draws it in its frames (old hosts, portals without metadata): none here
void xdesk::ui::gui::ScreenView::applyCursor_(void)
{
    if (!this->_control) QWidget::setCursor(Qt::ArrowCursor);
    else if (this->_embedded) QWidget::setCursor(Qt::BlankCursor);
    else if (this->_shape.isNull()) QWidget::setCursor(Qt::ArrowCursor);
    else QWidget::setCursor(QCursor(QPixmap::fromImage(this->_shape), this->_hotspot.x(), this->_hotspot.y()));
    this->update();
}

void xdesk::ui::gui::ScreenView::setCursorShape(const QImage& shape, const QPoint& hotspot)
{
    this->_shape = shape;
    this->_hotspot = hotspot;
    this->_embedded = false;
    this->applyCursor_();
}

void xdesk::ui::gui::ScreenView::setCursorEmbedded(const bool embedded)
{
    this->_embedded = embedded;
    if (embedded) this->_shape = QImage();
    this->applyCursor_();
}

void xdesk::ui::gui::ScreenView::enterEvent(QEnterEvent* event)
{
    this->_hover = true;
    this->update();
    QWidget::enterEvent(event);
}

void xdesk::ui::gui::ScreenView::leaveEvent(QEvent* event)
{
    this->_hover = false;
    if (this->_control) this->_client.pointerLeave();
    this->update();
    QWidget::leaveEvent(event);
}

void xdesk::ui::gui::ScreenView::setCursor(const QPoint& position, const bool visible)
{
    this->_cursor = position;
    this->_cursorVisible = visible;
    this->update();
}

QRect xdesk::ui::gui::ScreenView::target_(void) const
{
    const QSize canvas = this->_client.canvas().size();
    QSize scaled = canvas;

    if (canvas.isEmpty()) return {};
    if (this->_fit) scaled = canvas.scaled(this->size(), Qt::KeepAspectRatio);
    return QRect(QPoint((this->width() - scaled.width()) / 2, (this->height() - scaled.height()) / 2), scaled);
}

QPoint xdesk::ui::gui::ScreenView::toFrame_(const QPointF& pos) const
{
    const QRect target = this->target_();
    const QSize canvas = this->_client.canvas().size();

    if (target.isEmpty()) return {0, 0};
    return QPoint(std::clamp(static_cast<int>((pos.x() - target.x()) * canvas.width() / target.width()), 0, canvas.width() - 1),
        std::clamp(static_cast<int>((pos.y() - target.y()) * canvas.height() / target.height()), 0, canvas.height() - 1));
}

void xdesk::ui::gui::ScreenView::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    const QRect target = this->target_();
    const QImage& canvas = this->_client.canvas();

    painter.fillRect(this->rect(), QColor(12, 13, 16));
    if (canvas.isNull()) {
        painter.setPen(QColor(150, 150, 160));
        painter.drawText(this->rect(), Qt::AlignCenter, "Waiting for the first frame...");
        return;
    }
    painter.setRenderHint(QPainter::SmoothPixmapTransform, target.size() != canvas.size());
    painter.drawImage(target, canvas);

    // Remote cursor (drawn here: the frames do not contain it), except under the own cursor while controlling
    if (this->_cursorVisible && this->_cursor.x() >= 0 && !(this->_control && !this->_embedded && this->_hover)) {
        const QPointF p(target.x() + this->_cursor.x() * static_cast<double>(target.width()) / canvas.width(),
            target.y() + this->_cursor.y() * static_cast<double>(target.height()) / canvas.height());
        if (!this->_shape.isNull()) {
            painter.drawImage(p - QPointF(this->_hotspot), this->_shape);
            return;
        }
        QPolygonF arrow({p, p + QPointF(0, 17), p + QPointF(4.5, 13), p + QPointF(8, 20), p + QPointF(10.5, 19), p + QPointF(7.5, 12), p + QPointF(13, 12)});
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(Qt::black, 1.2));
        painter.setBrush(this->_control ? Qt::white : QColor(255, 255, 255, 170));
        painter.drawPolygon(arrow);
    }
}

void xdesk::ui::gui::ScreenView::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint p = this->toFrame_(event->position());

    if (this->_control) this->_client.mouseMove(p.x(), p.y());
}

static xdesk::net::MouseButton to_button(const Qt::MouseButton button)
{
    switch (button) {
        case Qt::RightButton:   return xdesk::net::MouseButton::Right;
        case Qt::MiddleButton:  return xdesk::net::MouseButton::Middle;
        case Qt::BackButton:    return xdesk::net::MouseButton::Back;
        case Qt::ForwardButton: return xdesk::net::MouseButton::Forward;
        default:                return xdesk::net::MouseButton::Left;
    }
}

void xdesk::ui::gui::ScreenView::mousePressEvent(QMouseEvent* event)
{
    const QPoint p = this->toFrame_(event->position());

    this->setFocus();
    if (!this->_control) return;
    this->_client.mouseMove(p.x(), p.y());
    this->_client.mouseButton(to_button(event->button()), true);
}

void xdesk::ui::gui::ScreenView::mouseReleaseEvent(QMouseEvent* event) // xstyle: ignore CPP-SINGLE-STATEMENT (to_button is private to the file)
{
    if (this->_control) this->_client.mouseButton(to_button(event->button()), false);
}

void xdesk::ui::gui::ScreenView::wheelEvent(QWheelEvent* event)
{
    if (!this->_control) {event->ignore(); return;} // view only: the wheel scrolls the 1:1 view
    this->_client.mouseWheel(event->angleDelta().x(), event->angleDelta().y());
    event->accept();
}

QString xdesk::ui::gui::ScreenView::keyCode(const QKeyEvent* event)
{
    const quint32 scan = event->nativeScanCode();
    QString code;

    // Physical key first (the remote layout applies, like a real keyboard)
    #if defined(Q_OS_WIN)
        if (scan != 0) code = platform::code_from_scancode(static_cast<unsigned short>(scan & 0xFF), (scan & 0x100) != 0);
    #elif defined(Q_OS_LINUX)
        if (scan > 8) code = platform::code_from_evdev(static_cast<int>(scan) - 8);
    #endif
    if (!code.isEmpty()) return code;

    // Fallback on the Qt key (macOS, unknown scancodes)
    const int key = event->key();
    if (key >= Qt::Key_A && key <= Qt::Key_Z) return "Key" + QString(QChar('A' + (key - Qt::Key_A)));
    if (key >= Qt::Key_0 && key <= Qt::Key_9) return ((event->modifiers() & Qt::KeypadModifier) ? "Numpad" : "Digit") + QString::number(key - Qt::Key_0);
    if (key >= Qt::Key_F1 && key <= Qt::Key_F24) return "F" + QString::number(key - Qt::Key_F1 + 1);
    static const QHash<int, QString> KEYS = {
        {Qt::Key_Escape, "Escape"}, {Qt::Key_Tab, "Tab"}, {Qt::Key_Backtab, "Tab"}, {Qt::Key_Backspace, "Backspace"},
        {Qt::Key_Return, "Enter"}, {Qt::Key_Enter, "NumpadEnter"}, {Qt::Key_Insert, "Insert"}, {Qt::Key_Delete, "Delete"},
        {Qt::Key_Pause, "Pause"}, {Qt::Key_Print, "PrintScreen"}, {Qt::Key_Home, "Home"}, {Qt::Key_End, "End"},
        {Qt::Key_Left, "ArrowLeft"}, {Qt::Key_Up, "ArrowUp"}, {Qt::Key_Right, "ArrowRight"}, {Qt::Key_Down, "ArrowDown"},
        {Qt::Key_PageUp, "PageUp"}, {Qt::Key_PageDown, "PageDown"}, {Qt::Key_Shift, "ShiftLeft"}, {Qt::Key_Control, "ControlLeft"},
        {Qt::Key_Meta, "MetaLeft"}, {Qt::Key_Alt, "AltLeft"}, {Qt::Key_AltGr, "AltRight"}, {Qt::Key_CapsLock, "CapsLock"},
        {Qt::Key_NumLock, "NumLock"}, {Qt::Key_ScrollLock, "ScrollLock"}, {Qt::Key_Menu, "ContextMenu"}, {Qt::Key_Space, "Space"},
        {Qt::Key_Minus, "Minus"}, {Qt::Key_Equal, "Equal"}, {Qt::Key_BracketLeft, "BracketLeft"}, {Qt::Key_BracketRight, "BracketRight"},
        {Qt::Key_Backslash, "Backslash"}, {Qt::Key_Semicolon, "Semicolon"}, {Qt::Key_Apostrophe, "Quote"}, {Qt::Key_QuoteLeft, "Backquote"},
        {Qt::Key_Comma, "Comma"}, {Qt::Key_Period, "Period"}, {Qt::Key_Slash, "Slash"},
    };
    return KEYS.value(key);
}

void xdesk::ui::gui::ScreenView::keyPressEvent(QKeyEvent* event)
{
    const QString code = keyCode(event);

    const Qt::KeyboardModifiers all = Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier;

    if (!this->_control || code.isEmpty()) {QWidget::keyPressEvent(event); return;}
    if ((event->modifiers() & all) == all && (code.startsWith("Control") || code.startsWith("Shift") || code == "AltLeft")) {this->releaseKeyboard_(); event->accept(); return;}
    this->_pressed.insert(code);
    this->_client.key(code, true);
    event->accept();
}

void xdesk::ui::gui::ScreenView::keyReleaseEvent(QKeyEvent* event)
{
    const QString code = keyCode(event);

    if (!this->_control || code.isEmpty() || event->isAutoRepeat()) {event->accept(); return;}
    this->_pressed.remove(code);
    this->_client.key(code, false);
    event->accept();
}

void xdesk::ui::gui::ScreenView::focusOutEvent(QFocusEvent* event)
{
    // No stuck key on the remote when the window loses the focus (alt+tab)
    for (const QString& code: this->_pressed)
        this->_client.key(code, false);
    this->_pressed.clear();
    if (this->_control && !this->isActiveWindow()) this->_client.pointerLeave(); // another window used here: nothing hovered there
    QWidget::focusOutEvent(event);
}

bool xdesk::ui::gui::ScreenView::focusNextPrevChild(const bool next)
{
    if (this->_control) return false; // Tab goes to the remote
    return QWidget::focusNextPrevChild(next);
}

// Ctrl+Alt+Shift (left Alt, never AltGr) while controlling: the keys come back to the window (the toolbar)
void xdesk::ui::gui::ScreenView::releaseKeyboard_(void)
{
    QMainWindow* window = qobject_cast<QMainWindow*>(this->window());

    for (const QString& code: this->_pressed)
        this->_client.key(code, false);
    this->_pressed.clear();
    (void)QWidget::focusNextPrevChild(true);
    if (window) window->statusBar()->showMessage("Keyboard back to the window: Tab / arrows to move, Enter to activate, click the screen to control", 5000);
}

void xdesk::ui::gui::ScreenView::focusInEvent(QFocusEvent* event)
{
    QMainWindow* window = qobject_cast<QMainWindow*>(this->window());

    if (this->_control && window) window->statusBar()->showMessage("Keys go to the remote PC (Tab too): Ctrl+Alt+Shift gives them back", 5000);
    QWidget::focusInEvent(event);
}

bool xdesk::ui::gui::ScreenView::event(QEvent* event)
{
    // Tab / shortcuts go to the remote while controlling
    if (event->type() == QEvent::ShortcutOverride && this->_control) {event->accept(); return true;}
    return QWidget::event(event);
}
