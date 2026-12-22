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
##  @file TooltipGuard.hpp

File Description:
##  Closes the tooltips of the windows as soon as nothing hovers them (Qt leaves some open, mostly on Wayland)
\**************************************************************/

#ifndef TOOLTIPGUARD_H
    #define TOOLTIPGUARD_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>      // _hot, _cold
    #include <QElapsedTimer>        // QElapsedTimer
    #include <QPointer>             // QPointer
    #include <QObject>              // QObject
    #include <QWidget>              // QWidget
    #include <QTimer>               // QTimer
    #include <QEvent>               // QEvent

namespace xdesk::ui::gui { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Event filter of the application: pointer gone, focus lost, window moved / hidden, or shown for too long
class TooltipGuard final: public QObject {
    private:
        QPointer<QWidget> _owner; // widget hovered when the tooltip was asked
        QElapsedTimer _shown; // since the tooltip was asked
        QTimer _watch; // runs only while a tooltip may be shown

        // ---------- Pre-Function -------- //
        _cold void check_(void); // the leave events a compositor does not send, the timeout
        _cold void close_(void);

    public:
        // ---------- Pre-Function -------- //
        _hot bool eventFilter(QObject* watched, QEvent* event) override;

        // ---------- Constructor --------- //
        explicit TooltipGuard(QObject* parent = nullptr);
};

} // namespace end
#endif /* TOOLTIPGUARD_H */
