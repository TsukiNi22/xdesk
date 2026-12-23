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
##  @file Widgets.hpp

File Description:
##  Widgets shared by the pages of the host window
\**************************************************************/

#ifndef WIDGETS_H
    #define WIDGETS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _cold, _nodiscard
    #include "../../../net/Exposure.hpp"     // xdesk::net::Endpoint
    #include "../../../net/Protocol.hpp"     // XDESK_DEFAULT_PORT
    #include <QTableWidget>                  // QTableWidget
    #include <QPushButton>                   // QPushButton
    #include <QStringList>                   // QStringList
    #include <QComboBox>                     // QComboBox
    #include <QVariant>                      // QVariant
    #include <QPixmap>                       // QPixmap
    #include <QString>                       // QString
    #include <QWidget>                       // QWidget
    #include <QFrame>                        // QFrame
    #include <QLabel>                        // QLabel
    #include <QList>                         // QList

namespace xdesk::ui::gui { // namespace start
//----------------------------------------------------------------//
/* PROTOTYPE */

_nodiscard QFrame* make_card(QWidget* parent = nullptr);
_nodiscard QLabel* make_label(const QString& text, const QString& object = "", QWidget* parent = nullptr);
_nodiscard QPushButton* make_button(const QString& text, const QString& kind = "", const QString& icon = "");
// Style property: the style sheet is applied again only when the value changes (no flicker on the 1 Hz refresh)
void set_prop(QWidget* widget, const char* name, const QVariant& value);
inline void set_tone(QLabel* label, const QString& tone) {set_prop(label, "tone", tone);};
// Card with a header strip (title in small capitals, actions on the right): the caller lays out the body
_nodiscard QFrame* make_panel(const QString& title, QWidget*& body, const QList<QWidget*>& actions = {}, QLabel** titleLabel = nullptr);
// Title of a page, one muted line under it, a widget on the right
_nodiscard QWidget* make_page_head(const QString& title, const QString& text, QWidget* right = nullptr, QLabel** textLabel = nullptr);
_nodiscard QTableWidget* make_table(const QStringList& headers);
_nodiscard QComboBox* make_exposure_box(void);
_nodiscard QString since_text(const qint64 ms);
// QR code drawn black on white with its quiet zone (4 modules), as big as fits in size
_nodiscard QPixmap qr_pixmap(const QString& text, const int size);
_nodiscard QString endpoint_kind(const xdesk::net::Endpoint& e);
_nodiscard inline QString endpoint_command(const xdesk::net::Endpoint& e) {return "xdesk connect " + e.host + (e.port != XDESK_DEFAULT_PORT ? " -p " + QString::number(e.port) : "");};
} // namespace end

#endif /* WIDGETS_H */
