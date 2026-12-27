#pragma once
// The JPEG library reading from and writing to a game stream: the game's own version of libjpeg's stdio source and destination
// (jpeg_stdio_src, jpeg_stdio_dest). Also the place that includes the library's header: it has no C++ guard of its own, and two of its
// types have the names of other ones in the Windows headers (a one-byte `boolean`).
#include <cstddef>
#include <cstdio>
#define boolean JpegBoolean
#define INT32 JpegInt32
extern "C" {
#include <jpeglib.h>
}
#undef boolean
#undef INT32
static_assert(sizeof(JpegBoolean) == 4);

namespace ifaces {
class cIGZFile;
}

namespace gimex {

namespace jpeg {

// The calls between the library and the stream go through one of these, held by the library's object (its permanent pool).
struct StreamSource : jpeg_source_mgr {
    ifaces::cIGZFile *stream; // 0x1c
    JOCTET *buffer;           // 0x20
    JpegBoolean startOfFile;  // 0x24 nothing was read yet: an empty stream is an error then, later a warning
};
static_assert(sizeof(StreamSource) == 0x28);
static_assert(offsetof(StreamSource, buffer) == 0x20);

struct StreamDestination : jpeg_destination_mgr {
    ifaces::cIGZFile *stream; // 0x14
    JOCTET *buffer;           // 0x18 from the image's pool
};
static_assert(sizeof(StreamDestination) == 0x1c);
static_assert(offsetof(StreamDestination, buffer) == 0x18);

void __cdecl SetStreamSource(j_decompress_ptr cinfo, ifaces::cIGZFile *stream);    // 0x88dca3
void __cdecl SetStreamDestination(j_compress_ptr cinfo, ifaces::cIGZFile *stream); // 0x88e1c9

// The callbacks that touch the stream.
JpegBoolean __cdecl FillInputBuffer(j_decompress_ptr cinfo); // 0x88dc2a
JpegBoolean __cdecl EmptyOutputBuffer(j_compress_ptr cinfo); // 0x88e167
void __cdecl TermDestination(j_compress_ptr cinfo);      // 0x88e203

} // namespace jpeg

} // namespace gimex
