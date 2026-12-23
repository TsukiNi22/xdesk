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
##  @file PointerTrack.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/host/stream/PointerTrack.hpp"
#include <gtest/gtest.h>

TEST(PointerTrack, TheViewerLeavingParksOnce)
{
    xdesk::host::PointerTrack pointer;

    EXPECT_FALSE(pointer.leave("a")); // never moved it
    pointer.moved("a", {10, 20});
    EXPECT_TRUE(pointer.leave("a"));
    EXPECT_FALSE(pointer.leave("a"));
}

TEST(PointerTrack, AnotherViewerKeepsThePointer)
{
    xdesk::host::PointerTrack pointer;

    pointer.moved("a", {10, 20});
    pointer.moved("b", {30, 40});
    EXPECT_FALSE(pointer.leave("a"));
    EXPECT_TRUE(pointer.leave("b"));
}

TEST(PointerTrack, ADragIsNeverCut)
{
    xdesk::host::PointerTrack pointer;

    pointer.moved("a", {10, 20});
    pointer.button(0, true);
    EXPECT_FALSE(pointer.leave("a"));
    pointer.button(0, false);
    EXPECT_TRUE(pointer.leave("a"));
}

TEST(PointerTrack, TheMouseOfTheHostIsSeen)
{
    xdesk::host::PointerTrack pointer;

    pointer.moved("a", {10, 20});
    EXPECT_TRUE(pointer.isAt({11, 20}));
    EXPECT_FALSE(pointer.isAt({300, 20}));
    EXPECT_EQ(xdesk::host::PointerTrack::parking({1920, 1080}), QPoint(1919, 540));
}
