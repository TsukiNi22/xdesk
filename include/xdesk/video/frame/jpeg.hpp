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
##  @file jpeg.hpp

File Description:
##  JPEG encode and decode of a rectangle of a RGB32 image (libjpeg, no exit on error)
\**************************************************************/

#ifndef JPEG_H
    #define JPEG_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    #define _Attribute
    #include <utils/utils.hpp> // _hot, _nodiscard
    #include <QImage>          // QImage

    //----------------------------------------------------------------//
    /* DEFINE */

    #define REFINE_444 85 // jpeg quality from which the chroma is kept whole (4:4:4: sharp colored text, like a lossless color mode)

namespace xdesk::platform { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

// Decode request: only POD between setjmp and longjmp (no destructor skipped)
struct JpegDecodeJob {
    const unsigned char* data = nullptr;
    unsigned long size = 0;
    unsigned char* (*allocate)(void* context, const int width, const int height, int* stride) = nullptr; // returns the pixels
    void* context = nullptr;
};

//----------------------------------------------------------------//
/* PROTOTYPE */

_nodiscard _hot inline double jpeg_cost(const double at70, const int quality) {return at70 * std::exp2((quality - 70) / 30.0);}; // Bytes of a jpeg tile at this quality from its bytes at 70 (about x2 every 30 points of quality)
_nodiscard _hot bool jpeg_encode_rect(const unsigned char* bits, const int stride, const int x, const int y, const int w, const int h, const int quality, unsigned char** out, unsigned long* outSize); // Encode a rectangle of a RGB32 image (BGRX in memory), the output is malloc'ed by libjpeg (free() it)
_nodiscard _hot bool jpeg_decode(const JpegDecodeJob* job);
_nodiscard unsigned char* allocate_image(void* context, const int width, const int height, int* stride);

} // namespace end
#endif /* JPEG_H */
