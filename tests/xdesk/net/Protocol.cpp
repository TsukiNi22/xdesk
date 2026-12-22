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
#include <gtest/gtest.h>

TEST(Protocol, WriterAndReaderRoundTrip)
{
    xdesk::net::ByteWriter w(xdesk::net::Binary::Key);
    QByteArray data;

    w.u8(1).u16(0xBEEF).u32(0xDEADBEEF).i16(-1234).bytes("KeyA");
    data = w.data();
    ASSERT_EQ(static_cast<std::uint8_t>(data[0]), 0x23);
    xdesk::net::ByteReader r(data);
    EXPECT_EQ(r.u8(), 1);
    EXPECT_EQ(r.u16(), 0xBEEF);
    EXPECT_EQ(r.u32(), 0xDEADBEEFu);
    EXPECT_EQ(r.i16(), -1234);
    EXPECT_EQ(r.rest(), "KeyA");
    EXPECT_TRUE(r.ok());
}

TEST(Protocol, ReaderFlagsOverflows)
{
    const QByteArray data = QByteArray::fromHex("2001");
    xdesk::net::ByteReader r(data);

    (void)r.u16(); // only one byte left
    EXPECT_FALSE(r.ok());
    xdesk::net::ByteReader r2(data);
    EXPECT_TRUE(r2.bytes(5).isEmpty());
    EXPECT_FALSE(r2.ok());
    xdesk::net::ByteReader r3(data);
    EXPECT_TRUE(r3.bytes(-1).isEmpty());
    EXPECT_FALSE(r3.ok());
}

TEST(Protocol, ClientKindNames)
{
    EXPECT_EQ(xdesk::net::client_kind_name(xdesk::net::ClientKind::Apk), "apk");
    EXPECT_EQ(xdesk::net::client_kind_from("tty"), xdesk::net::ClientKind::Tty);
    EXPECT_EQ(xdesk::net::client_kind_from("anything"), xdesk::net::ClientKind::Web); // the most restricted
}

TEST(Protocol, ALongTextIsSplitWithoutLoss)
{
    const QString text = QString::fromUtf8("Été, espace ; 😀 fin. ").repeated(500);
    const QStringList pieces = xdesk::net::split_text(text);

    EXPECT_GT(pieces.size(), 1);
    EXPECT_EQ(pieces.join(""), text);
    for (const QString& piece: pieces) {
        EXPECT_LE(piece.size(), xdesk::net::TEXT_CHUNK);
        EXPECT_EQ(QString::fromUtf8(piece.toUtf8()), piece); // no half emoji
    }
    EXPECT_TRUE(xdesk::net::split_text("").isEmpty());
}

TEST(Protocol, ACutNeverSplitsAWindowsLineEnd)
{
    const QString text = QString("a line\r\n").repeated(400); // 8 units a line: the cut of 1024 falls elsewhere with 7
    const QStringList pieces = xdesk::net::split_text(text, 7);

    EXPECT_EQ(pieces.join(""), text);
    for (const QString& piece: pieces)
        EXPECT_FALSE(piece.endsWith('\r'));
    EXPECT_EQ(xdesk::net::cut_text("ab\r\ncd", 3), "ab");
}

TEST(Protocol, ACutNeverLeavesHalfAnEmoji)
{
    const QString text = QString::fromUtf8("ab😀");

    EXPECT_EQ(xdesk::net::cut_text(text, 3), "ab");
    EXPECT_EQ(xdesk::net::cut_text(text, 4), text);
}
