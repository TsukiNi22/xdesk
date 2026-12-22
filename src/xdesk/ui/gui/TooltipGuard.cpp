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
##  @file TooltipGuard.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/gui/TooltipGuard.hpp"
#include <QApplication>
#include <QHelpEvent>
#include <QToolTip>
#include <QCursor>

//----------------------------------------------------------------//
/* DEFINE */

#define WATCH_INTERVAL_MS 250 // check of the pointer while a tooltip is shown
#define TOOLTIP_MAX_MS 8000 // a tooltip never stays longer

//----------------------------------------------------------------//
/* CLASS */

xdesk::ui::gui::TooltipGuard::TooltipGuard(QObject* parent)
: QObject(parent)
{
    this->_watch.setInterval(WATCH_INTERVAL_MS);
    QObject::connect(&this->_watch, &QTimer::timeout, this, [this]() {this->check_();});
}

void xdesk::ui::gui::TooltipGuard::close_(void)
{
    this->_watch.stop();
    this->_owner = nullptr;
    QToolTip::hideText();
}

void xdesk::ui::gui::TooltipGuard::check_(void)
{
    const bool hovered = this->_owner && this->_owner->isVisible() && this->_owner->rect().contains(this->_owner->mapFromGlobal(QCursor::pos()));

    if (!hovered || !QToolTip::isVisible() || this->_shown.hasExpired(TOOLTIP_MAX_MS)) this->close_();
}

bool xdesk::ui::gui::TooltipGuard::eventFilter(QObject* watched, QEvent* event)
{
    const QWidget* widget = qobject_cast<const QWidget*>(watched);

    if (event->type() == QEvent::ToolTip && widget) {
        this->_owner = QApplication::widgetAt(static_cast<const QHelpEvent*>(event)->globalPos());
        this->_shown.start();
        this->_watch.start();
        return false;
    }
    if (!this->_watch.isActive() || (widget && widget->windowType() == Qt::ToolTip)) return false; // nothing shown, or the events of the tooltip itself
    switch (event->type()) {
        case QEvent::ApplicationStateChange:
        case QEvent::WindowDeactivate:
        case QEvent::WindowStateChange:
        case QEvent::Close:
            this->close_();
            break;
        case QEvent::Leave:
        case QEvent::Hide:
            if (widget && (widget == this->_owner || widget->isWindow())) this->close_();
            break;
        case QEvent::Move:
        case QEvent::Resize:
            if (widget && widget->isWindow()) this->close_();
            break;
        default: break;
    }
    return false;
}
