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
##  @file tiles.hpp

File Description:
##  Analysis of the tiles of a frame: hash, single color, palette, scrolled lines
\**************************************************************/

#ifndef TILES_H
    #define TILES_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    #define _Attribute
    #include <utils/utils.hpp> // _hot, _nodiscard
    #include <QByteArray>      // QByteArray
    #include <cstdint>         // std::uint32_t, std::uint64_t
    #include <QImage>          // QImage

namespace xdesk::platform { // namespace start
//----------------------------------------------------------------//
/* PROTOTYPE */

_nodiscard _hot std::uint64_t hash_tile(const unsigned char* bits, const int stride, const int x, const int y, const int w, const int h); // Fast 64 bit hash of a tile (alpha ignored), 0 is reserved for "unknown"
_nodiscard _hot bool solid_tile(const unsigned char* bits, const int stride, const int x, const int y, const int w, const int h, std::uint32_t* color); // true + color when every pixel of the tile has the same rgb
_nodiscard _hot bool palette_tile(const unsigned char* bits, const int stride, const int x, const int y, const int w, const int h, QByteArray* out); // Lossless tile of a few colors: palette + one index per pixel (zlib), false = too many colors or not lighter
_hot void line_hashes(const unsigned char* bits, const int stride, const int x, const int w, const int height, std::uint64_t* out); // Hash of each line of a tile column, 0 = a line of one color (found anywhere: no clue of a move)
_nodiscard _hot int column_offset(const std::uint64_t* before, const std::uint64_t* after, const int height); // Rows a tile column moved down between two frames (negative: up), 0 = none: vote of the lines met once before
_nodiscard _hot bool same_rect(const QImage& now, const QImage& before, const int x, const int y, const int sy, const int w, const int h); // true when the rectangle of a frame is the one of another frame sy - y rows higher

} // namespace end
#endif /* TILES_H */
