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
##  @file tiles.cpp

File Description:
##  Analysis of the tiles of a frame: hash, single color, palette, scrolled lines
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/video/frame/tiles.hpp"
#include "xdesk/net/Protocol.hpp"
#include <unordered_map>
#include <QByteArray>
#include <cstring>
#include <vector>
#include <QImage>

//----------------------------------------------------------------//
/* DEFINE */

#define PALETTE_MAX 64 // colors of a palette tile at most (text, ui; a photo or a gradient has more: jpeg)
#define PALETTE_SHARE 3 // a palette tile is kept when its bytes are under 1 / 3 of its pixels (else jpeg is lighter)
#define COPY_MIN_VOTES 12 // lines of a column found at the same offset before it is trusted

// Fast 64 bit hash of a tile (alpha ignored), 0 is reserved for "unknown"
std::uint64_t xdesk::platform::hash_tile(const unsigned char* bits, const int stride, const int x, const int y, const int w, const int h)
{
    std::uint64_t hash = 0x9E3779B97F4A7C15ull ^ (static_cast<std::uint64_t>(w) << 32) ^ static_cast<std::uint64_t>(h);

    for (int row = 0; row < h; ++row) {
        const std::uint32_t* line = reinterpret_cast<const std::uint32_t*>(bits + static_cast<std::size_t>(y + row) * static_cast<std::size_t>(stride)) + x;
        int col = 0;
        for (; col + 1 < w; col += 2) {
            std::uint64_t v = (static_cast<std::uint64_t>(line[col] & 0x00FFFFFFu) << 32) | (line[col + 1] & 0x00FFFFFFu);
            v *= 0xFF51AFD7ED558CCDull;
            v ^= v >> 33;
            hash = (hash ^ v) * 0xC4CEB9FE1A85EC53ull;
        }
        if (col < w)
            hash = (hash ^ (line[col] & 0x00FFFFFFu)) * 0xC4CEB9FE1A85EC53ull;
        hash ^= hash >> 29;
    }
    return hash ? hash : 1;
}

// true + color when every pixel of the tile has the same rgb
bool xdesk::platform::solid_tile(const unsigned char* bits, const int stride, const int x, const int y, const int w, const int h, std::uint32_t* color)
{
    const std::uint32_t first = *(reinterpret_cast<const std::uint32_t*>(bits + static_cast<std::size_t>(y) * static_cast<std::size_t>(stride)) + x) & 0x00FFFFFFu;

    for (int row = 0; row < h; ++row) {
        const std::uint32_t* line = reinterpret_cast<const std::uint32_t*>(bits + static_cast<std::size_t>(y + row) * static_cast<std::size_t>(stride)) + x;
        for (int col = 0; col < w; ++col)
            if ((line[col] & 0x00FFFFFFu) != first) return false;
    }
    *color = first;
    return true;
}

// Lossless tile of a few colors: palette + one index per pixel (zlib), false = too many colors or not lighter
bool xdesk::platform::palette_tile(const unsigned char* bits, const int stride, const int x, const int y, const int w, const int h, QByteArray* out)
{
    std::uint32_t colors[PALETTE_MAX];
    std::uint32_t table[256]; // open addressing: color + 1 (0 = empty) -> its index in tableIndex
    std::uint8_t tableIndex[256];
    QByteArray indices(static_cast<qsizetype>(w) * h, Qt::Uninitialized);
    char* index = indices.data();
    std::uint32_t last = 0xFFFFFFFFu;
    char lastIndex = 0;
    int count = 0;

    std::memset(table, 0, sizeof(table));
    for (int row = 0; row < h; ++row) {
        const std::uint32_t* line = reinterpret_cast<const std::uint32_t*>(bits + static_cast<std::size_t>(y + row) * static_cast<std::size_t>(stride)) + x;
        for (int col = 0; col < w; ++col) {
            const std::uint32_t color = line[col] & 0x00FFFFFFu;
            if (color != last) {
                unsigned cell = (color * 0x9E3779B1u) >> 24;
                while (table[cell] != 0 && table[cell] != color + 1)
                    cell = (cell + 1) & 255u;
                if (table[cell] == 0) {
                    if (count == PALETTE_MAX) return false; // a photo, a gradient: jpeg
                    table[cell] = color + 1;
                    tableIndex[cell] = static_cast<std::uint8_t>(count);
                    colors[count++] = color;
                }
                last = color;
                lastIndex = static_cast<char>(tableIndex[cell]);
            }
            *index++ = lastIndex;
        }
    }
    const QByteArray packed = qCompress(indices, 1).mid(4); // fastest zlib level (the indices are very repetitive anyway), stream only
    if ((packed.size() + count * 3) * PALETTE_SHARE > static_cast<qsizetype>(w) * h) return false;
    xdesk::net::ByteWriter tile(xdesk::net::Binary::Frame, static_cast<std::size_t>(packed.size()) + count * 3 + 20);
    tile.u16(static_cast<std::uint16_t>(x)).u16(static_cast<std::uint16_t>(y)).u16(static_cast<std::uint16_t>(w)).u16(static_cast<std::uint16_t>(h));
    tile.u8(static_cast<std::uint8_t>(xdesk::net::TileEncoding::Palette)).u8(static_cast<std::uint8_t>(count));
    for (int i = 0; i < count; ++i)
        tile.u8(static_cast<std::uint8_t>(colors[i] >> 16)).u8(static_cast<std::uint8_t>(colors[i] >> 8)).u8(static_cast<std::uint8_t>(colors[i]));
    tile.u32(static_cast<std::uint32_t>(packed.size()));
    tile.bytes(packed);
    *out = tile.data().mid(1);
    return true;
}

// Hash of each line of a tile column, 0 = a line of one color (found anywhere: no clue of a move)
void xdesk::platform::line_hashes(const unsigned char* bits, const int stride, const int x, const int w, const int height, std::uint64_t* out)
{
    for (int y = 0; y < height; ++y) {
        const std::uint32_t* line = reinterpret_cast<const std::uint32_t*>(bits + static_cast<std::size_t>(y) * static_cast<std::size_t>(stride)) + x;
        const std::uint32_t first = line[0] & 0x00FFFFFFu;
        std::uint64_t hash = 0x9E3779B97F4A7C15ull;
        std::uint32_t differ = 0;

        for (int col = 0; col < w; ++col) {
            const std::uint32_t color = line[col] & 0x00FFFFFFu;
            differ |= color ^ first;
            hash = (hash ^ color) * 0xC4CEB9FE1A85EC53ull;
        }
        out[y] = differ == 0 ? 0 : (hash ^ (hash >> 29)) | 1;
    }
}

// Rows a tile column moved down between two frames (negative: up), 0 = none: vote of the lines met once before
int xdesk::platform::column_offset(const std::uint64_t* before, const std::uint64_t* after, const int height)
{
    std::unordered_map<std::uint64_t, int> lines; // hash -> its line in the previous frame (-1 = several lines)
    std::vector<int> votes(static_cast<std::size_t>(height) * 2 + 1, 0);
    int best = 0;

    lines.reserve(static_cast<std::size_t>(height));
    for (int y = 0; y < height; ++y) {
        if (before[y] == 0) continue;
        const auto &[it, inserted] = lines.try_emplace(before[y], y);
        if (!inserted) it->second = -1;
    }
    for (int y = 0; y < height; ++y) {
        if (after[y] == 0) continue;
        auto it = lines.find(after[y]);
        if (it == lines.end() || it->second < 0 || it->second == y) continue;
        ++votes[static_cast<std::size_t>(y - it->second + height)];
    }
    for (int i = 0; i < static_cast<int>(votes.size()); ++i)
        if (votes[static_cast<std::size_t>(i)] > votes[static_cast<std::size_t>(best)]) best = i;
    return votes[static_cast<std::size_t>(best)] >= COPY_MIN_VOTES ? best - height : 0;
}

// true when the rectangle of a frame is the one of another frame sy - y rows higher
bool xdesk::platform::same_rect(const QImage& now, const QImage& before, const int x, const int y, const int sy, const int w, const int h)
{
    for (int row = 0; row < h; ++row)
        if (std::memcmp(now.constScanLine(y + row) + static_cast<std::size_t>(x) * 4, before.constScanLine(sy + row) + static_cast<std::size_t>(x) * 4, static_cast<std::size_t>(w) * 4) != 0) return false;
    return true;
}
