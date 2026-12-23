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
##  @file widgets.cpp

File Description:
##  Widgets shared by the pages of the host window
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/gui/host/Widgets.hpp"
#include "xdesk/net/Protocol.hpp"
#include "xdesk/ui/gui/theme/Theme.hpp"
#include <qrcodegen/qrcodegen.hpp>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <algorithm>
#include <QDateTime>
#include <QPainter>
#include <QStyle>
#include <QImage>

//----------------------------------------------------------------//
// Small builders

QFrame* xdesk::ui::gui::make_card(QWidget* parent)
{
    QFrame* card = new QFrame(parent);

    card->setObjectName("card");
    return card;
}

QLabel* xdesk::ui::gui::make_label(const QString& text, const QString& object, QWidget* parent)
{
    QLabel* label = new QLabel(object == "subtitle" ? text.toUpper() : text, parent); // section labels in small capitals

    if (!object.isEmpty()) label->setObjectName(object);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}

QPushButton* xdesk::ui::gui::make_button(const QString& text, const QString& kind, const QString& icon)
{
    QPushButton* button = new QPushButton(text);

    if (!kind.isEmpty()) button->setProperty("kind", kind);
    if (!icon.isEmpty()) button->setIcon(Theme::icon(icon, kind == "primary" ? Theme::palette().accentText : QColor()));
    button->setProperty("icon", icon); // drawn again when the theme changes
    button->setCursor(Qt::PointingHandCursor);
    return button;
}

// Style property: the style sheet is applied again only when the value changes (no flicker on the 1 Hz refresh)
void xdesk::ui::gui::set_prop(QWidget* widget, const char* name, const QVariant& value)
{
    if (widget->property(name) == value) return;
    widget->setProperty(name, value);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}

void xdesk::ui::gui::set_tone(QLabel* label, const QString& tone)
{
    set_prop(label, "tone", tone);
}

// Card with a header strip (title in small capitals, actions on the right): the caller lays out the body
QFrame* xdesk::ui::gui::make_panel(const QString& title, QWidget*& body, const QList<QWidget*>& actions, QLabel** titleLabel)
{
    QFrame* card = make_card();
    QVBoxLayout* layout = new QVBoxLayout(card);
    QWidget* head = new QWidget(card);
    QHBoxLayout* headLayout = new QHBoxLayout(head);
    QLabel* label = make_label(title, "subtitle");

    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);
    head->setObjectName("cardHead");
    head->setAttribute(Qt::WA_StyledBackground, true);
    headLayout->setContentsMargins(16, 6, 10, 6);
    headLayout->setSpacing(6);
    headLayout->addWidget(label);
    headLayout->addStretch();
    for (QWidget* action: actions)
        headLayout->addWidget(action);
    body = new QWidget(card);
    layout->addWidget(head);
    layout->addWidget(body, 1);
    if (titleLabel) *titleLabel = label;
    return card;
}

// Title of a page, one muted line under it, a widget on the right
QWidget* xdesk::ui::gui::make_page_head(const QString& title, const QString& text, QWidget* right, QLabel** textLabel)
{
    QWidget* head = new QWidget();
    QHBoxLayout* layout = new QHBoxLayout(head);
    QVBoxLayout* texts = new QVBoxLayout();
    QLabel* line = make_label(text, "muted");

    head->setObjectName("pageHead");
    layout->setContentsMargins(0, 0, 0, 6);
    texts->setSpacing(3);
    texts->addWidget(make_label(title, "title"));
    line->setWordWrap(true);
    texts->addWidget(line);
    layout->addLayout(texts, 1);
    if (right) layout->addWidget(right, 0, Qt::AlignTop);
    if (textLabel) *textLabel = line;
    return head;
}

QTableWidget* xdesk::ui::gui::make_table(const QStringList& headers)
{
    QTableWidget* table = new QTableWidget(0, static_cast<int>(headers.size()));

    QStringList upper;

    for (const QString& header: headers)
        upper.append(header.toUpper());
    table->setHorizontalHeaderLabels(upper);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(34);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setShowGrid(false);
    table->setAlternatingRowColors(true);
    table->setFrameShape(QFrame::NoFrame);
    table->horizontalHeader()->setStretchLastSection(true);
    table->horizontalHeader()->setHighlightSections(false);
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    Theme::decorate(table);
    return table;
}

QComboBox* xdesk::ui::gui::make_exposure_box(void)
{
    QComboBox* box = new QComboBox();

    // The LAN is always open while sharing: each mode only adds one path
    box->addItem("LAN only", "lan");
    box->addItem("LAN + Tailscale", "tailscale");
    box->addItem("LAN + internet (UPnP router port)", "upnp");
    box->addItem("LAN + internet (bore.pub tunnel)", "bore");
    box->addItem("LAN + internet (Cloudflare tunnel)", "cloudflared");
    box->addItem("LAN + internet (ngrok tunnel)", "ngrok");
    box->addItem("LAN + internet (port forwarded by hand)", "manual");
    box->setItemData(0, "Only the devices on the same network", Qt::ToolTipRole);
    box->setItemData(1, "Also your devices signed in to the same tailnet (WireGuard)", Qt::ToolTipRole);
    box->setItemData(2, "Also anyone on the internet: xdesk asks the router to open the port", Qt::ToolTipRole);
    box->setItemData(3, "Also anyone on the internet, through bore.pub (TLS stays end to end)", Qt::ToolTipRole);
    box->setItemData(4, "Also anyone on the internet, through Cloudflare (the relay decrypts the traffic)", Qt::ToolTipRole);
    box->setItemData(5, "Also anyone on the internet, through ngrok (TLS stays end to end, account needed)", Qt::ToolTipRole);
    box->setItemData(6, "Also anyone on the internet, through the port you forwarded on the router", Qt::ToolTipRole);
    box->setMinimumWidth(250);
    return box;
}

QString xdesk::ui::gui::since_text(const qint64 ms)
{
    const qint64 seconds = (QDateTime::currentMSecsSinceEpoch() - ms) / 1000;

    if (ms <= 0) return "-";
    if (seconds < 60) return QString::number(seconds) + " s";
    if (seconds < 3600) return QString::number(seconds / 60) + " min";
    return QString::number(seconds / 3600) + " h " + QString::number((seconds % 3600) / 60) + " min";
}

// QR code drawn black on white with its quiet zone (4 modules), as big as fits in size
QPixmap xdesk::ui::gui::qr_pixmap(const QString& text, const int size)
{
    const qrcodegen::QrCode qr = qrcodegen::QrCode::encodeText(text.toUtf8().constData(), qrcodegen::QrCode::Ecc::MEDIUM);
    const int modules = qr.getSize() + 8;
    const int scale = std::max(1, size / modules);
    QImage image(modules * scale, modules * scale, QImage::Format_RGB32);
    QPainter p(&image);

    image.fill(Qt::white);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::black);
    for (int y = 0; y < qr.getSize(); ++y)
        for (int x = 0; x < qr.getSize(); ++x)
            if (qr.getModule(x, y)) p.drawRect((x + 4) * scale, (y + 4) * scale, scale, scale);
    p.end();
    return QPixmap::fromImage(image);
}

QString xdesk::ui::gui::endpoint_kind(const xdesk::net::Endpoint& e)
{
    if (e.label == "Tailscale") return "tailscale";
    if (e.label == "LAN") return "lan";
    if (e.label == "This PC") return "local";
    return "internet";
}

QString xdesk::ui::gui::endpoint_command(const xdesk::net::Endpoint& e)
{
    return "xdesk connect " + e.host + (e.port != XDESK_DEFAULT_PORT ? " -p " + QString::number(e.port) : "");
}
