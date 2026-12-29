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
##  @file KeyPlan.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/platform/linux/KeyPlan.hpp"
#include "xdesk/net/Protocol.hpp"
#include <linux/input.h>
#include <gtest/gtest.h>
#include <QSet>

using xdesk::platform::KeyTap;

// The key of the layout is the one pressed, with the same modifiers
static bool same(const std::optional<xdesk::platform::LayoutKey>& key, const xdesk::platform::LayoutKey& pressed)
{
    return key && key->evdev == pressed.evdev && key->shift == pressed.shift && key->altgr == pressed.altgr;
}

// Text typed by the taps, read back key by key through the layout ("?" = a tap typing nothing known)
static QString replay(const xdesk::platform::XkbLayout& layout, const QList<KeyTap>& taps)
{
    QString out = "";
    QSet<int> down;
    uint dead = 0;

    for (const KeyTap& tap: taps) {
        EXPECT_LE(tap.size(), 6); // 12 events with their SYN: far from the 64 of an evdev buffer
        for (const xdesk::platform::KeyStep& step: tap) {
            if (!step.down) {EXPECT_TRUE(down.remove(step.evdev)); continue;}
            EXPECT_FALSE(down.contains(step.evdev));
            down.insert(step.evdev);
            if (step.evdev == KEY_LEFTSHIFT || step.evdev == KEY_RIGHTALT) continue;
            if (step.evdev == KEY_ENTER) {out += '\n'; continue;}
            if (step.evdev == KEY_TAB) {out += '\t'; continue;}
            const bool shift = down.contains(KEY_LEFTSHIFT);
            const bool altgr = down.contains(KEY_RIGHTALT);
            const xdesk::platform::LayoutKey pressed = {step.evdev, shift, altgr};
            if (same(layout.dead(0xfe52), pressed)) {dead = 0x302; continue;}
            if (same(layout.dead(0xfe57), pressed)) {dead = 0x308; continue;}
            uint found = '?';
            for (uint ucs = 0x20; ucs < 0x2100 && found == '?'; ++ucs)
                if (ucs != '?' && same(layout.find(ucs), pressed)) found = ucs;
            out += QChar(static_cast<char16_t>(found));
            if (dead != 0) {out += QChar(static_cast<char16_t>(dead)); out = out.normalized(QString::NormalizationForm_C); dead = 0;}
        }
        EXPECT_TRUE(down.isEmpty()); // no modifier held between two characters
    }
    return out;
}

TEST(KeyPlan, SentencesAreTypedWhole)
{
    for (const QString& name: {"fr", "us"}) {
        xdesk::platform::XkbLayout layout;
        if (!layout.load(name, "")) GTEST_SKIP() << "libxkbcommon / xkeyboard-config missing";
        for (const QString& text: {
            QString("The quick brown fox jumps over the lazy dog"),
            QString("  two  spaces,   then three ;  and a trailing one "),
            QString("Punctuation: a, b; c. d! (e) [f] {g} <h> \"i\" 'j' #k @l $m %n &o *p +q -r /s =t _u |v \\w"),
            QString("one\ttab\nand a line")})
            EXPECT_EQ(replay(layout, xdesk::platform::plan_text(layout, text)), text) << name.toStdString();
    }
}

TEST(KeyPlan, AccentsAreTypedOnAzerty)
{
    const QString text = QString::fromUtf8("Ça a été créé à l'été, où êtes-vous ? Noël, forêt, île.").remove(QString::fromUtf8("Ç"));
    xdesk::platform::XkbLayout layout;

    if (!layout.load("fr", "")) GTEST_SKIP() << "libxkbcommon / xkeyboard-config missing";
    EXPECT_EQ(replay(layout, xdesk::platform::plan_text(layout, text)), text);
}

TEST(KeyPlan, ASpaceIsAlwaysTheSpaceBar)
{
    const KeyTap space = {{KEY_SPACE, true}, {KEY_SPACE, false}};
    xdesk::platform::XkbLayout layout;

    EXPECT_EQ(xdesk::platform::plan_text_us(" "), QList<KeyTap>{space});
    if (!layout.load("fr", "")) GTEST_SKIP() << "libxkbcommon / xkeyboard-config missing";
    EXPECT_EQ(xdesk::platform::plan_text(layout, "   "), QList<KeyTap>({space, space, space}));
}

TEST(KeyPlan, WindowsLineEndsAreOneEnter)
{
    xdesk::platform::XkbLayout layout;

    EXPECT_EQ(xdesk::platform::plan_text_us("a\r\nb\rc\nd").size(), 7);
    if (!layout.load("us", "")) GTEST_SKIP() << "libxkbcommon / xkeyboard-config missing";
    EXPECT_EQ(replay(layout, xdesk::platform::plan_text(layout, "a\r\nb\rc\nd")), "a\nb\nc\nd");
}

TEST(KeyPlan, ALongTextGoesThroughThePacerInOrder)
{
    const QString text = QString("A long sentence, with spaces; and more. ").repeated(250);
    xdesk::platform::KeyPacer pacer;
    QList<KeyTap> out;

    pacer.push(xdesk::platform::plan_text_us(text));
    pacer.push(KeyTap{{KEY_ENTER, true}}); // a key sent while the text is typed: after it
    EXPECT_EQ(pacer.size(), text.size() + 1);
    while (!pacer.isEmpty()) out.append(pacer.next());
    EXPECT_EQ(out.last(), (KeyTap{{KEY_ENTER, true}}));
    out.removeLast();
    EXPECT_EQ(out, xdesk::platform::plan_text_us(text));
    EXPECT_TRUE(pacer.next().isEmpty());
}

// The queue of one reader of an evdev node as the kernel keeps it (drivers/input/evdev.c): 64 events for a keyboard,
// once full all the events not read yet are dropped, only SYN_DROPPED and the newest one stay
struct EvdevReader {
    static constexpr int SIZE = 64;
    static constexpr int REPORT = -1;  // EV_SYN / SYN_REPORT
    static constexpr int DROPPED = -2; // EV_SYN / SYN_DROPPED
    QList<xdesk::platform::KeyStep> queue;
    QList<xdesk::platform::KeyStep> received;
    bool resync = false;
    int drops = 0;

    void write(const xdesk::platform::KeyStep& event)
    {
        this->queue.append(event);
        if (this->queue.size() < SIZE) return;
        this->queue = {{DROPPED}, event};
        ++this->drops;
    }

    // Each key event of a tap with its SYN_REPORT, as UInputInjector writes them
    void write(const KeyTap& tap)
    {
        for (const xdesk::platform::KeyStep& step: tap) {
            this->write(step);
            this->write(xdesk::platform::KeyStep{REPORT});
        }
    }

    // As libevdev: after SYN_DROPPED the events are ignored up to the next SYN_REPORT
    void read(void)
    {
        for (const xdesk::platform::KeyStep& event: this->queue) {
            if (event.evdev == DROPPED) this->resync = true;
            else if (event.evdev == REPORT) this->resync = false;
            else if (!this->resync) this->received.append(event);
        }
        this->queue.clear();
    }
};

static QList<xdesk::platform::KeyStep> steps(const QList<KeyTap>& taps)
{
    QList<xdesk::platform::KeyStep> out;

    for (const KeyTap& tap: taps)
        out.append(tap);
    return out;
}

// The plan of the host: through its layout, or the US one when it is unknown
static QList<KeyTap> plan(const xdesk::platform::XkbLayout& layout, const bool us, const QString& text)
{
    return us ? xdesk::platform::plan_text_us(text) : xdesk::platform::plan_text(layout, text);
}

// Spaces, punctuation, accents, emoji and characters on no key, Windows line ends, more than 4096 characters
static QString long_text(void)
{
    return QString::fromUtf8("Été, où ça ?  Deux  espaces ; \"guillemets\" (parenthèses) {accolades} @ # | \\ 😀 漢 € fin.\r\n").repeated(80);
}

TEST(KeyPlan, ATextWrittenInOneBurstIsCutByTheReaderBuffer)
{
    xdesk::platform::XkbLayout layout;

    if (!layout.load("fr", "")) GTEST_SKIP() << "libxkbcommon / xkeyboard-config missing";
    const QList<KeyTap> taps = xdesk::platform::plan_text(layout, "The quick brown fox, jumps over the lazy dog.");
    EvdevReader reader;

    // 1.9.2: every tap written at once, the compositor gets the CPU only afterwards
    for (const KeyTap& tap: taps)
        reader.write(tap);
    reader.read();
    EXPECT_GT(reader.drops, 0);
    EXPECT_LT(reader.received.size(), steps(taps).size());

    // A compositor reading during the burst, too slowly: holes in the middle of the sentence
    EvdevReader slow;
    int written = 0;
    for (const KeyTap& tap: taps) {
        slow.write(tap);
        if (++written % 40 == 0) slow.read();
    }
    slow.read();
    EXPECT_GT(slow.drops, 0);
    EXPECT_LT(slow.received.size(), steps(taps).size());
}

TEST(KeyPlan, APacedTextIsReceivedWholeByASlowReader)
{
    const QString text = long_text();
    xdesk::platform::XkbLayout layout;

    ASSERT_GT(text.size(), 4096);
    if (!layout.load("fr", "")) GTEST_SKIP() << "libxkbcommon / xkeyboard-config missing";
    for (const bool us: {false, true}) {
        xdesk::platform::KeyPacer pacer;
        EvdevReader reader;
        int slot = 0;

        // The path of a text: split by the client, each message cut then planned by the host
        for (const QString& piece: xdesk::net::split_text(text))
            pacer.push(plan(layout, us, xdesk::net::cut_text(piece)));
        // One tap per slot of 5 ms, the reader stalled 25 ms at a time
        while (!pacer.isEmpty()) {
            reader.write(pacer.next());
            if (++slot % 5 == 0) reader.read();
        }
        reader.read();
        EXPECT_EQ(reader.drops, 0);
        EXPECT_EQ(reader.received, steps(plan(layout, us, text))) << "us: " << us;
    }
}

// What the keyboard cannot type is counted (the sender is told), never dropped silently
TEST(KeyPlan, CountsTheCharactersItCannotType)
{
    qsizetype lost = 0;

    const QList<KeyTap> taps = xdesk::platform::plan_text_us(QString::fromUtf8("a\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80z"), &lost);
    EXPECT_EQ(taps.size(), 2);
    EXPECT_EQ(lost, 3);
}
