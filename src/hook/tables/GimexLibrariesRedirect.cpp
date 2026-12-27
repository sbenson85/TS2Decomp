// The image libraries behind Gimex's codecs: libjpeg 6a and libpng 1.0.5 (which alone uses zlib 1.1.3), linked into the image as
// library code, replaced by our builds of them (the targets ts2libjpeg, ts2libpng and ts2zlib; db/third-party.jsonl). The codecs
// (src/gz/GimexJpeg.size.cpp, src/gz/GimexPng.size.cpp), their only users in the game, call ours directly; these hooks catch any
// other caller, so that an object of ours never meets the image's copy. They are every function of the libraries that code outside
// them calls. All or none: an object must stay with the library that made it.
#include "gz/GimexJpegStream.h"
#include "hook/hooks.h"

#include <png.h>

namespace {

const HookSpec kHooks[] = {
    // EA's copy of libjpeg reads and writes its own streams where the library has C files (jdatasrc.c, jdatadst.c).
    {"Jpeg6a_jpeg_std_error", 0x88d77d, 32, 0x3b5fa590, reinterpret_cast<void *>(&jpeg_std_error)},
    {"Jpeg6a_jpeg_CreateDecompress", 0x88d961, 32, 0x1f25e818, reinterpret_cast<void *>(&jpeg_CreateDecompress)},
    {"Jpeg6a_jpeg_destroy_decompress", 0x88dac1, 5, 0xc7068ce1, reinterpret_cast<void *>(&jpeg_destroy_decompress)},
    {"Jpeg6a_jpeg_finish_decompress", 0x88dac6, 32, 0xe663648a, reinterpret_cast<void *>(&jpeg_finish_decompress)},
    {"Jpeg6a_jpeg_read_header", 0x88db6b, 32, 0x86692153, reinterpret_cast<void *>(&jpeg_read_header)},
    {"Jpeg6a_jpeg_set_marker_processor", 0x88dbd2, 32, 0x576011c9, reinterpret_cast<void *>(&jpeg_set_marker_processor)},
    {"Jpeg6a_SetStreamSource", 0x88dca3, 32, 0x21f3aa54, reinterpret_cast<void *>(&gimex::jpeg::SetStreamSource)},
    {"Jpeg6a_jpeg_read_scanlines", 0x88dd36, 32, 0xa7b38d15, reinterpret_cast<void *>(&jpeg_read_scanlines)},
    {"Jpeg6a_jpeg_start_decompress", 0x88ddc0, 32, 0x2638bccb, reinterpret_cast<void *>(&jpeg_start_decompress)},
    {"Jpeg6a_jpeg_CreateCompress", 0x88df34, 32, 0x1f25e818, reinterpret_cast<void *>(&jpeg_CreateCompress)},
    {"Jpeg6a_jpeg_finish_compress", 0x88dfde, 32, 0x3bc407e6, reinterpret_cast<void *>(&jpeg_finish_compress)},
    {"Jpeg6a_jpeg_write_marker", 0x88e117, 32, 0x14270b47, reinterpret_cast<void *>(&jpeg_write_marker)},
    {"Jpeg6a_SetStreamDestination", 0x88e1c9, 32, 0x8255f724, reinterpret_cast<void *>(&gimex::jpeg::SetStreamDestination)},
    {"Jpeg6a_jpeg_set_defaults", 0x88e614, 32, 0x3730cfed, reinterpret_cast<void *>(&jpeg_set_defaults)},
    {"Jpeg6a_jpeg_set_quality", 0x88e71d, 28, 0x1a7c2264, reinterpret_cast<void *>(&jpeg_set_quality)},
    {"Jpeg6a_jpeg_start_compress", 0x88e793, 32, 0x173f85b3, reinterpret_cast<void *>(&jpeg_start_compress)},
    {"Jpeg6a_jpeg_write_scanlines", 0x88e7ff, 32, 0xac16557f, reinterpret_cast<void *>(&jpeg_write_scanlines)},

    {"Png105_png_check_sig", 0x88e8eb, 24, 0x36092432, reinterpret_cast<void *>(&png_check_sig)},
    {"Png105_png_create_info_struct", 0x88e903, 32, 0x5bff6509, reinterpret_cast<void *>(&png_create_info_struct)},
    {"Png105_png_get_io_ptr", 0x88e92d, 8, 0x24f241cf, reinterpret_cast<void *>(&png_get_io_ptr)},
    {"Png105_png_create_read_struct_2", 0x88eaa6, 32, 0x8d29fdcb, reinterpret_cast<void *>(&png_create_read_struct_2)},
    {"Png105_png_destroy_read_struct", 0x88ebd4, 32, 0xdba4c79a, reinterpret_cast<void *>(&png_destroy_read_struct)},
    {"Png105_png_read_image", 0x88ee8b, 32, 0xd82a800f, reinterpret_cast<void *>(&png_read_image)},
    {"Png105_png_read_info", 0x88eee2, 32, 0x0e611b86, reinterpret_cast<void *>(&png_read_info)},
    {"Png105_png_read_update_info", 0x88f4b0, 32, 0xac9cd5e2, reinterpret_cast<void *>(&png_read_update_info)},
    {"Png105_png_set_gray_to_rgb", 0x89359c, 12, 0x6d65ede6, reinterpret_cast<void *>(&png_set_gray_to_rgb)},
    {"Png105_png_set_strip_16", 0x8935a8, 12, 0x7913228c, reinterpret_cast<void *>(&png_set_strip_16)},
    {"Png105_png_set_packing", 0x8938c9, 25, 0xb7479cab, reinterpret_cast<void *>(&png_set_packing)},
    {"Png105_png_set_read_fn", 0x893939, 32, 0x3a839795, reinterpret_cast<void *>(&png_set_read_fn)},
    {"Png105_png_error", 0x893a31, 32, 0xe1cd942d, reinterpret_cast<void *>(&png_error)},
    {"Png105_png_get_tRNS", 0x893b11, 32, 0x26132bce, reinterpret_cast<void *>(&png_get_tRNS)},
    {"Png105_png_get_text", 0x893b7a, 32, 0x3674b95c, reinterpret_cast<void *>(&png_get_text)},
    {"Png105_png_get_x_pixels_per_meter", 0x893bb0, 32, 0xfa9cab4d, reinterpret_cast<void *>(&png_get_x_pixels_per_meter)},
    {"Png105_png_create_write_struct_2", 0x893bd2, 32, 0x2edb7484, reinterpret_cast<void *>(&png_create_write_struct_2)},
    {"Png105_png_destroy_write_struct", 0x893c9a, 32, 0xa76c7bf4, reinterpret_cast<void *>(&png_destroy_write_struct)},
    {"Png105_png_write_end", 0x89419a, 32, 0x9d71a45a, reinterpret_cast<void *>(&png_write_end)},
    {"Png105_png_write_image", 0x894312, 32, 0xb4830ade, reinterpret_cast<void *>(&png_write_image)},
    {"Png105_png_write_info", 0x89435a, 32, 0xe767b734, reinterpret_cast<void *>(&png_write_info)},
    {"Png105_png_set_write_fn", 0x894828, 32, 0x7526b430, reinterpret_cast<void *>(&png_set_write_fn)},
    {"Png105_png_set_pHYs", 0x894bce, 32, 0xcb154a56, reinterpret_cast<void *>(&png_set_pHYs)},
    {"Png105_png_set_tRNS", 0x894cda, 32, 0x0ebc2adc, reinterpret_cast<void *>(&png_set_tRNS)},
};

} // namespace

REGISTER_HOOKS(kHooks);
