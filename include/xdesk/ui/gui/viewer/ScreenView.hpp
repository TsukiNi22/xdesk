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
##  @file ScreenView.hpp

File Description:
##  Remote screen widget of the graphical viewer
\**************************************************************/

#ifndef SCREENVIEW_H
    #define SCREENVIEW_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    #define _Attribute
    #include <utils/utils.hpp>            // _cold, _nodiscard
    #define _Attribute
    #include "../../../client/Client.hpp" // xdesk::client::Client
    #include <QKeyEvent>                  // QKeyEvent
    #include <QWidget>                    // QWidget
    #include <QString>                    // QString
    #include <QImage>                     // QImage
    #include <QPoint>                     // QPoint
    #include <QRect>                      // QRect
    #include <QSet>                       // QSet

namespace xdesk::ui::gui { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Remote screen: paints the canvas of the client, sends the inputs in frame coordinates
class ScreenView: public QWidget {
    Q_OBJECT

    private:
        client::Client& _client;
        bool _fit = true; // scale to fit | 1:1
        bool _control = false; // inputs sent
        QPoint _cursor = {-1, -1}; // remote cursor (frame coordinates)
        QImage _shape; // shape of the host cursor (null = an arrow)
        QPoint _hotspot;
        bool _embedded = true; // the host draws its cursor in the frames
        bool _hover = false; // the local mouse is over the view
        bool _cursorVisible = false;
        QSet<QString> _pressed; // keys down (released on focus loss)

        // ---------- Pre-Function -------- //
        _nodiscard QRect target_(void) const; // where the canvas is drawn
        void place_(void); // size of the view in its scroll area (fit: fills it, 1:1: the host screen)
        _nodiscard QPoint toFrame_(const QPointF& pos) const;

    protected:
        // ---------- Pre-Function -------- //
        void paintEvent(QPaintEvent* event) override;
        void mouseMoveEvent(QMouseEvent* event) override;
        void mousePressEvent(QMouseEvent* event) override;
        void mouseReleaseEvent(QMouseEvent* event) override;
        void wheelEvent(QWheelEvent* event) override;
        void keyPressEvent(QKeyEvent* event) override;
        void keyReleaseEvent(QKeyEvent* event) override;
        void focusOutEvent(QFocusEvent* event) override;
        void focusInEvent(QFocusEvent* event) override; // says how to get the keyboard back while controlling
        void releaseKeyboard_(void); // Ctrl+Alt+Shift: remote keys up, the focus to the next widget
        void applyCursor_(void); // controlling: the own cursor with the host shape (no round trip), embedded: none
        void enterEvent(QEnterEvent* event) override;
        void leaveEvent(QEvent* event) override;
        bool focusNextPrevChild(const bool next) override; // tab goes to the remote
        bool event(QEvent* event) override;

    public:
        // ---------- Pre-Function -------- //
        void setFit(const bool fit);
        void setControl(const bool control);
        void setCursor(const QPoint& position, const bool visible);
        void setCursorShape(const QImage& shape, const QPoint& hotspot);
        void setCursorEmbedded(const bool embedded);
        _cold _nodiscard static QString keyCode(const QKeyEvent* event); // Qt key -> KeyboardEvent.code

        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline bool isFit(void) const {return this->_fit;};

        // ---------- Constructor --------- //
        explicit ScreenView(client::Client& client, QWidget* parent = nullptr);

        // ----------- Destructor --------- //
        ~ScreenView() override = default;
};

} // namespace end
#endif /* SCREENVIEW_H */
