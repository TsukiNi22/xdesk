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
##  @file PointerTrack.hpp

File Description:
##  Session whose mouse is over the screen of the host: says when the pointer it left there must be parked
\**************************************************************/

#ifndef POINTERTRACK_H
    #define POINTERTRACK_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>      // _hot, _cold, _nodiscard
    #include <algorithm>            // std::max
    #include <QString>              // QString
    #include <QPoint>               // QPoint
    #include <QSize>                // QSize
    #include <QSet>                 // QSet

namespace xdesk::host { // namespace start
//----------------------------------------------------------------//
/* CLASS */

/* A viewer that leaves does not move the pointer of the host: it stays on the last thing hovered, whose tooltip never
 * closes. The pointer is then parked on an edge, unless it is not the one of this viewer any more
*/
class PointerTrack {
    private:
        QString _owner = ""; // last session that moved the pointer ("" = parked, or never moved)
        QPoint _last; // where it put it (pixels of the host)
        QSet<int> _buttons; // buttons held (a drag is never cut)

    public:
        // ------------ Function ---------- //
        /* setter */
        _hot inline void moved(const QString& session, const QPoint& at) {this->_owner = session; this->_last = at;};
        _hot inline void button(const int button, const bool down)       {if (down) this->_buttons.insert(button); else this->_buttons.remove(button);};
        _cold inline void released(void)                                 {this->_buttons.clear();};

        // The session is gone from the screen, true = park the pointer now (once)
        _cold _nodiscard inline bool leave(const QString& session)
        {
            if (session.isEmpty() || session != this->_owner || !this->_buttons.isEmpty()) return false;
            this->_owner = "";
            return true;
        };

        /* getter */
        _cold _nodiscard inline bool isAt(const QPoint& cursor) const      {return (cursor - this->_last).manhattanLength() <= 4;}; // nobody moved it since
        _cold _nodiscard static inline QPoint parking(const QSize& screen) {return {std::max(0, screen.width() - 1), screen.height() / 2};}; // middle of the right edge: no hot corner, no dock
};

} // namespace end
#endif /* POINTERTRACK_H */
