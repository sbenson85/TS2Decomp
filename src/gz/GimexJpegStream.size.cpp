// The JPEG library's source and destination on a game stream. See the header.
#include "gz/GimexJpegStream.h"

#include "gz/Gimex.h"

#include <jerror.h>

namespace gimex {

namespace jpeg {

namespace {

constexpr int32_t kBufferBytes = 0x1000;

void InitSource(j_decompress_ptr cinfo)
{
    static_cast<StreamSource *>(cinfo->src)->startOfFile = TRUE;
}

void SkipInputData(j_decompress_ptr cinfo, long count)
{
    if (count <= 0) return;
    jpeg_source_mgr *const source = cinfo->src;
    while (count > static_cast<long>(source->bytes_in_buffer)) {
        count -= static_cast<long>(source->bytes_in_buffer);
        FillInputBuffer(cinfo);
    }
    source->next_input_byte += count;
    source->bytes_in_buffer -= static_cast<size_t>(count);
}

void TermSource(j_decompress_ptr) {}

void InitDestination(j_compress_ptr cinfo)
{
    auto *const destination = static_cast<StreamDestination *>(cinfo->dest);
    destination->buffer = static_cast<JOCTET *>(
        cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, kBufferBytes));
    destination->next_output_byte = destination->buffer;
    destination->free_in_buffer = kBufferBytes;
}

} // namespace

// 0x88dc2a: a stream that ends early gets an end-of-image marker, so the library shows what it has.
JpegBoolean __cdecl FillInputBuffer(j_decompress_ptr cinfo)
{
    auto *const source = static_cast<StreamSource *>(cinfo->src);
    int32_t count = StreamRead(source->stream, source->buffer, kBufferBytes);
    if (count == 0) {
        if (source->startOfFile) ERREXIT(cinfo, JERR_INPUT_EMPTY);
        WARNMS(cinfo, JWRN_JPEG_EOF);
        source->buffer[0] = 0xff;
        source->buffer[1] = JPEG_EOI;
        count = 2;
    }
    source->next_input_byte = source->buffer;
    source->bytes_in_buffer = static_cast<size_t>(count);
    source->startOfFile = FALSE;
    return TRUE;
}

// 0x88e167
JpegBoolean __cdecl EmptyOutputBuffer(j_compress_ptr cinfo)
{
    auto *const destination = static_cast<StreamDestination *>(cinfo->dest);
    if (StreamWrite(destination->stream, destination->buffer, kBufferBytes) != kBufferBytes) ERREXIT(cinfo, JERR_FILE_WRITE);
    destination->next_output_byte = destination->buffer;
    destination->free_in_buffer = kBufferBytes;
    return TRUE;
}

// 0x88e203
void __cdecl TermDestination(j_compress_ptr cinfo)
{
    auto *const destination = static_cast<StreamDestination *>(cinfo->dest);
    const int32_t count = kBufferBytes - static_cast<int32_t>(destination->free_in_buffer);
    if (count != 0 && StreamWrite(destination->stream, destination->buffer, count) != count) ERREXIT(cinfo, JERR_FILE_WRITE);
}

// 0x88dca3
void __cdecl SetStreamSource(j_decompress_ptr cinfo, ifaces::cIGZFile *stream)
{
    const auto common = reinterpret_cast<j_common_ptr>(cinfo);
    if (cinfo->src == nullptr) {
        auto *const made = static_cast<StreamSource *>(cinfo->mem->alloc_small(common, JPOOL_PERMANENT, sizeof(StreamSource)));
        cinfo->src = made;
        made->buffer = static_cast<JOCTET *>(cinfo->mem->alloc_small(common, JPOOL_PERMANENT, kBufferBytes));
    }
    auto *const source = static_cast<StreamSource *>(cinfo->src);
    source->next_input_byte = nullptr;
    source->bytes_in_buffer = 0; // the first read fills the buffer
    source->init_source = &InitSource;
    source->fill_input_buffer = &FillInputBuffer;
    source->skip_input_data = &SkipInputData;
    source->resync_to_restart = &jpeg_resync_to_restart;
    source->term_source = &TermSource;
    source->stream = stream;
}

// 0x88e1c9
void __cdecl SetStreamDestination(j_compress_ptr cinfo, ifaces::cIGZFile *stream)
{
    if (cinfo->dest == nullptr) {
        cinfo->dest = static_cast<StreamDestination *>(
            cinfo->mem->alloc_small(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_PERMANENT, sizeof(StreamDestination)));
    }
    auto *const destination = static_cast<StreamDestination *>(cinfo->dest);
    destination->init_destination = &InitDestination;
    destination->empty_output_buffer = &EmptyOutputBuffer;
    destination->term_destination = &TermDestination;
    destination->stream = stream;
}

} // namespace jpeg

} // namespace gimex
