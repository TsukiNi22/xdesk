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
##  @file KeyPlan.hpp

File Description:
##  Text turned into key taps (layout of the session or US) and the queue sending them at a steady pace
\**************************************************************/

#ifndef KEYPLAN_H
    #define KEYPLAN_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>      // _hot, _cold, _nodiscard
    #include "XkbLayout.hpp"        // xdesk::platform::XkbLayout
    #include <QString>              // QString
    #include <QQueue>               // QQueue
    #include <QList>                // QList

namespace xdesk::platform { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

// One key event (KEY_*, pressed or released), followed by a SYN_REPORT; a mouse button (BTN_*) with where it is clicked
struct KeyStep {
    int evdev = 0;
    bool down = false;
    int x = -1; // mouse button only
    int y = -1;
    bool operator==(const KeyStep& other) const = default;
};

//----------------------------------------------------------------//
/* TYPEDEF */

using KeyTap = QList<KeyStep>; // one character (or one key): a few balanced events, sent in one pacing slot

//----------------------------------------------------------------//
/* PROTOTYPE */

_hot _nodiscard QList<KeyTap> plan_text(const XkbLayout& layout, const QString& text, qsizetype* lost = nullptr); // layout loaded: its keys, dead keys, ctrl+shift+u
_hot _nodiscard QList<KeyTap> plan_text_us(const QString& text, qsizetype* lost = nullptr); // layout unknown: ascii through the US layout

//----------------------------------------------------------------//
/* CLASS */

/* Taps waiting to be written: the evdev buffer of a reader holds a few dozen events only, a whole text written at
 * once overflows it (SYN_DROPPED) and the compositor drops the rest of the burst - one tap per slot keeps it safe
*/
class KeyPacer {
    private:
        QQueue<KeyTap> _taps; // in the order they were typed

    public:
        // ------------ Function ---------- //
        /* setter */
        _hot inline void push(const KeyTap& tap)         {if (!tap.isEmpty()) this->_taps.enqueue(tap);};
        _hot inline void push(const QList<KeyTap>& taps) {for (const KeyTap& tap: taps) this->push(tap);};
        _cold inline void clear(void)                    {this->_taps.clear();};
        _hot _nodiscard inline KeyTap next(void)         {return this->_taps.isEmpty() ? KeyTap{} : this->_taps.dequeue();}; // the tap of this slot

        /* getter */
        _hot _nodiscard inline bool isEmpty(void) const    {return this->_taps.isEmpty();};
        _cold _nodiscard inline qsizetype size(void) const {return this->_taps.size();};
};

} // namespace end
#endif /* KEYPLAN_H */
