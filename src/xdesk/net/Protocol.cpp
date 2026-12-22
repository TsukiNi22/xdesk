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
##  @file Protocol.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/net/Protocol.hpp"
#include <algorithm>
#include <QString>

QString xdesk::net::client_kind_name(const ClientKind kind)
{
    switch (kind) {
        case ClientKind::Gui: return "gui";
        case ClientKind::Tty: return "tty";
        case ClientKind::Web: return "web";
        case ClientKind::Apk: return "apk";
    }
    return "web";
}

xdesk::net::ClientKind xdesk::net::client_kind_from(const QString& name)
{
    if (name == "gui") return ClientKind::Gui;
    if (name == "tty") return ClientKind::Tty;
    if (name == "apk") return ClientKind::Apk;
    return ClientKind::Web;
}

QStringList xdesk::net::split_text(const QString& text, const qsizetype max)
{
    QStringList pieces;

    for (qsizetype at = 0; at < text.size();) {
        const QString piece = cut_text(text.mid(at), std::max<qsizetype>(max, 2));
        pieces.append(piece);
        at += piece.size();
    }
    return pieces;
}

QString xdesk::net::cut_text(const QString& text, const qsizetype max)
{
    qsizetype size = std::min(text.size(), max);

    if (size > 0 && size < text.size() && text[size - 1].isHighSurrogate()) --size; // its low half is after the cut
    if (size > 1 && size < text.size() && text[size - 1] == '\r' && text[size] == '\n') --size; // "\r\n" cut in two = two Enters
    return text.left(size);
}
