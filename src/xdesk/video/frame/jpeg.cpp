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
##  @file jpeg.cpp

File Description:
##  JPEG encode and decode of a rectangle of a RGB32 image (libjpeg, no exit on error)
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/video/frame/jpeg.hpp"
#include <algorithm>
#include <csetjmp>
#include <cstdlib>
#include <QImage>
#include <cstdio>
#include <jpeglib.h> // after cstdio: it needs FILE

// libjpeg error manager: longjmp instead of exit()
struct JpegError {
    jpeg_error_mgr manager;
    std::jmp_buf jump;
};

static void jpeg_error_exit(j_common_ptr info)
{
    JpegError* error = reinterpret_cast<JpegError*>(info->err);
    std::longjmp(error->jump, 1);
}

static void jpeg_silent(j_common_ptr)
{
    /* Nothing */
}

// Bytes of a jpeg tile at this quality from its bytes at 70 (about x2 every 30 points of quality)
double xdesk::platform::jpeg_cost(const double at70, const int quality)
{
    return at70 * std::exp2((quality - 70) / 30.0);
}

// Encode a rectangle of a RGB32 image (BGRX in memory), the output is malloc'ed by libjpeg (free() it)
bool xdesk::platform::jpeg_encode_rect(const unsigned char* bits, const int stride, const int x, const int y, const int w, const int h, const int quality, unsigned char** out, unsigned long* outSize)
{
    jpeg_compress_struct cinfo;
    JpegError error;

    cinfo.err = jpeg_std_error(&error.manager);
    error.manager.error_exit = jpeg_error_exit;
    error.manager.output_message = jpeg_silent;
    if (setjmp(error.jump)) {
        jpeg_destroy_compress(&cinfo);
        if (*out) std::free(*out);
        *out = nullptr;
        return false;
    }
    jpeg_create_compress(&cinfo);
    jpeg_mem_dest(&cinfo, out, outSize);
    cinfo.image_width = static_cast<JDIMENSION>(w);
    cinfo.image_height = static_cast<JDIMENSION>(h);
    cinfo.input_components = 4;
    cinfo.in_color_space = JCS_EXT_BGRX; // QImage::Format_RGB32 on little endian: no conversion
    jpeg_set_defaults(&cinfo);
    jpeg_set_quality(&cinfo, std::clamp(quality, 1, 100), TRUE);
    cinfo.dct_method = quality >= REFINE_444 ? JDCT_ISLOW : JDCT_IFAST; // latency over the last bit of quality, except for the sharp passes
    if (quality >= REFINE_444) {
        // Whole chroma (4:4:4): no color bleeding around the text of a still screen
        cinfo.comp_info[0].h_samp_factor = 1;
        cinfo.comp_info[0].v_samp_factor = 1;
    }
    jpeg_start_compress(&cinfo, TRUE);
    while (cinfo.next_scanline < cinfo.image_height) {
        JSAMPROW row = const_cast<JSAMPROW>(bits + static_cast<std::size_t>(y + static_cast<int>(cinfo.next_scanline)) * static_cast<std::size_t>(stride) + static_cast<std::size_t>(x) * 4);
        (void)jpeg_write_scanlines(&cinfo, &row, 1);
    }
    jpeg_finish_compress(&cinfo);
    jpeg_destroy_compress(&cinfo);
    return true;
}

bool xdesk::platform::jpeg_decode(const JpegDecodeJob* job)
{
    jpeg_decompress_struct cinfo;
    JpegError error;
    unsigned char* pixels = nullptr;
    int stride = 0;

    cinfo.err = jpeg_std_error(&error.manager);
    error.manager.error_exit = jpeg_error_exit;
    error.manager.output_message = jpeg_silent;
    if (setjmp(error.jump)) {
        jpeg_destroy_decompress(&cinfo);
        return false;
    }
    jpeg_create_decompress(&cinfo);
    jpeg_mem_src(&cinfo, job->data, job->size);
    if (jpeg_read_header(&cinfo, TRUE) != JPEG_HEADER_OK) {
        jpeg_destroy_decompress(&cinfo);
        return false;
    }
    cinfo.out_color_space = JCS_EXT_BGRX;
    cinfo.dct_method = JDCT_IFAST;
    jpeg_start_decompress(&cinfo);
    pixels = job->allocate(job->context, static_cast<int>(cinfo.output_width), static_cast<int>(cinfo.output_height), &stride);
    if (!pixels) {
        jpeg_abort_decompress(&cinfo);
        jpeg_destroy_decompress(&cinfo);
        return false;
    }
    while (cinfo.output_scanline < cinfo.output_height) {
        JSAMPROW row = pixels + static_cast<std::size_t>(cinfo.output_scanline) * static_cast<std::size_t>(stride);
        (void)jpeg_read_scanlines(&cinfo, &row, 1);
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    return true;
}

unsigned char* xdesk::platform::allocate_image(void* context, const int width, const int height, int* stride)
{
    QImage* image = static_cast<QImage*>(context);

    *image = QImage(width, height, QImage::Format_RGB32);
    if (image->isNull()) return nullptr;
    *stride = static_cast<int>(image->bytesPerLine());
    return image->bits();
}
