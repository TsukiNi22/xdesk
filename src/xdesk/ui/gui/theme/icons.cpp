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
##  @file icons.cpp

File Description:
##  Icons and logo drawn from paths
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/gui/theme/Theme.hpp"
#include <QPainterPath>
#include <QPainter>
#include <cmath>

QPixmap xdesk::ui::gui::Theme::logo(const int size)
{
    QPixmap pix(size, size);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    const double s = size / 64.0;

    // Graphite tile, signal green screen and X (same drawing as docs/logo.svg)
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#14181b"));
    p.drawRoundedRect(QRectF(2 * s, 2 * s, 60 * s, 60 * s), 6 * s, 6 * s);
    p.setBrush(QColor("#3ddc97"));
    p.drawRect(QRectF(2 * s, 54 * s, 60 * s, 4 * s));
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#3ddc97"), 4 * s, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    p.drawRect(QRectF(12 * s, 13 * s, 40 * s, 28 * s));
    p.drawLine(QPointF(24 * s, 47 * s), QPointF(40 * s, 47 * s));
    p.setPen(QPen(QColor("#e4e7e9"), 4 * s, Qt::SolidLine, Qt::SquareCap));
    p.drawLine(QPointF(26 * s, 21 * s), QPointF(38 * s, 33 * s));
    p.drawLine(QPointF(38 * s, 21 * s), QPointF(26 * s, 33 * s));
    return pix;
}

QIcon xdesk::ui::gui::Theme::icon(const QString& name, const QColor& color)
{
    const int size = 64;
    const QColor c = (color.isValid() ? color : palette().muted);
    QPixmap pix(size, size);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(c, 5, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    p.setBrush(Qt::NoBrush);

    if (name == "overview") {
        p.drawRect(QRectF(10, 10, 18, 18));
        p.drawRect(QRectF(36, 10, 18, 18));
        p.drawRect(QRectF(10, 36, 18, 18));
        p.drawRect(QRectF(36, 36, 18, 18));
    } else if (name == "sessions" || name == "screen") {
        p.drawRect(QRectF(8, 12, 48, 32));
        p.drawLine(QPointF(24, 54), QPointF(40, 54));
        p.drawLine(QPointF(32, 44), QPointF(32, 54));
    } else if (name == "devices") {
        p.drawRect(QRectF(20, 6, 24, 52));
        p.drawLine(QPointF(29, 50), QPointF(35, 50));
    } else if (name == "logs") {
        for (int y: {16, 28, 40, 52})
            p.drawLine(QPointF(22, y - 2), QPointF(54, y - 2));
        for (int y: {16, 28, 40, 52})
            p.drawPoint(QPointF(11, y - 2));
    } else if (name == "settings") {
        p.drawEllipse(QPointF(32, 32), 8, 8);
        for (int i = 0; i < 8; ++i) {
            const double a = i * M_PI / 4.0;
            p.drawLine(QPointF(32 + 15 * std::cos(a), 32 + 15 * std::sin(a)), QPointF(32 + 23 * std::cos(a), 32 + 23 * std::sin(a)));
        }
        p.drawEllipse(QPointF(32, 32), 16, 16);
    } else if (name == "copy") {
        p.drawRect(QRectF(22, 22, 32, 32));
        p.drawPolyline(QPolygonF({QPointF(14, 42), QPointF(10, 42), QPointF(10, 10), QPointF(42, 10), QPointF(42, 14)}));
    } else if (name == "refresh") {
        p.drawArc(QRectF(12, 12, 40, 40), 30 * 16, 290 * 16);
        p.drawPolyline(QPolygonF({QPointF(46, 8), QPointF(50, 20), QPointF(38, 22)}));
    } else if (name == "shield") {
        QPainterPath path;
        path.moveTo(32, 6);
        path.lineTo(54, 14);
        path.cubicTo(54, 38, 44, 52, 32, 58);
        path.cubicTo(20, 52, 10, 38, 10, 14);
        path.closeSubpath();
        p.drawPath(path);
        p.drawPolyline(QPolygonF({QPointF(22, 32), QPointF(29, 39), QPointF(43, 25)}));
    } else if (name == "terminal") {
        p.drawRect(QRectF(6, 10, 52, 44));
        p.drawPolyline(QPolygonF({QPointF(16, 24), QPointF(24, 32), QPointF(16, 40)}));
        p.drawLine(QPointF(30, 42), QPointF(44, 42));
    } else if (name == "power") {
        p.drawArc(QRectF(12, 14, 40, 40), 120 * 16, 300 * 16);
        p.drawLine(QPointF(32, 8), QPointF(32, 32));
    } else if (name == "control") {
        QPainterPath arrow;
        arrow.moveTo(16, 8);
        arrow.lineTo(48, 36);
        arrow.lineTo(33, 37);
        arrow.lineTo(42, 54);
        arrow.lineTo(35, 57);
        arrow.lineTo(27, 40);
        arrow.lineTo(16, 50);
        arrow.closeSubpath();
        p.drawPath(arrow);
    } else if (name == "fullscreen") {
        p.drawPolyline(QPolygonF({QPointF(8, 22), QPointF(8, 8), QPointF(22, 8)}));
        p.drawPolyline(QPolygonF({QPointF(42, 8), QPointF(56, 8), QPointF(56, 22)}));
        p.drawPolyline(QPolygonF({QPointF(56, 42), QPointF(56, 56), QPointF(42, 56)}));
        p.drawPolyline(QPolygonF({QPointF(22, 56), QPointF(8, 56), QPointF(8, 42)}));
    } else if (name == "fit") {
        p.drawRect(QRectF(8, 14, 48, 36));
        p.drawPolyline(QPolygonF({QPointF(18, 28), QPointF(18, 22), QPointF(24, 22)}));
        p.drawPolyline(QPolygonF({QPointF(46, 36), QPointF(46, 42), QPointF(40, 42)}));
    } else if (name == "keyboard") {
        p.drawRect(QRectF(6, 16, 52, 32));
        for (int x = 14; x <= 50; x += 9)
            p.drawPoint(QPointF(x, 26));
        p.drawLine(QPointF(20, 38), QPointF(44, 38));
    } else if (name == "clipboard") {
        p.drawRect(QRectF(12, 12, 40, 46));
        p.drawRect(QRectF(22, 6, 20, 10));
        p.drawLine(QPointF(20, 30), QPointF(44, 30));
        p.drawLine(QPointF(20, 40), QPointF(44, 40));
    } else if (name == "lock") {
        p.drawRect(QRectF(14, 28, 36, 28));
        p.drawArc(QRectF(20, 8, 24, 30), 0, 180 * 16);
        p.drawLine(QPointF(20, 23), QPointF(20, 28));
        p.drawLine(QPointF(44, 23), QPointF(44, 28));
    } else if (name == "qr") {
        // Three finder squares and a few modules
        for (const QPointF& corner: {QPointF(8, 8), QPointF(38, 8), QPointF(8, 38)})
            p.drawRect(QRectF(corner, QSizeF(18, 18)));
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        for (const QRectF& module: {QRectF(13, 13, 8, 8), QRectF(43, 13, 8, 8), QRectF(13, 43, 8, 8), QRectF(38, 38, 7, 7), QRectF(49, 49, 7, 7), QRectF(49, 38, 7, 7)})
            p.drawRect(module);
    } else if (name == "scan") {
        p.drawArc(QRectF(8, 8, 48, 48), 45 * 16, 90 * 16);
        p.drawArc(QRectF(18, 18, 28, 28), 45 * 16, 90 * 16);
        p.setBrush(c);
        p.drawEllipse(QPointF(32, 40), 3, 3);
    } else {
        p.setBrush(c);
        p.drawEllipse(QPointF(32, 32), 8, 8);
    }
    return QIcon(pix);
}
