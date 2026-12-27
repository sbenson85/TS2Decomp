// Gimex's JPEG codec through libjpeg 6a (row 2 of the codec table, lane MO): about, is, open, info, read, write and close,
// the row converters, the Photoshop-marker handler and the two error exits: the glue the game wrote around the library.
// The library is our build of the one the game links (the target ts2libjpeg, CMakeLists.txt; db/third-party.jsonl).
//
// This software is based in part on the work of the Independent JPEG Group.
#include "gz/GimexFormats.h"
#include "gz/GimexJpegStream.h"

#include "ifaces/cIGZFile.h"

#include <xmmintrin.h>

#include <csetjmp>
#include <cstddef>
#include <cstring>

namespace gimex {

namespace jpeg {

namespace {

constexpr uint32_t kFourcc = 0x4a504547; // "GEPJ" in memory
constexpr uint32_t kInfoVersion = 0x159;
constexpr uint32_t kInstanceBytes = 0x18;
constexpr uint32_t kScoreMatch = 99;

// About.
constexpr uint32_t kAboutFlags = 0xb3d7;
constexpr uint32_t kAboutDefaultQuality = 0x50;

// The big-endian values a JPEG stream starts with (the SOI marker and an APP0 / APP1 / APP13 marker).
constexpr uint32_t kMarkerJfif = 0xffd8ffe0;
constexpr uint32_t kMarkerExif = 0xffd8ffe1;
constexpr uint32_t kMarkerPhotoshop = 0xffd8ffed;

// The marker the game writes into (and looks for in) its files: APP13 holding "GIMEXARGB", which says the four channels
// are stored reversed (alpha first).
constexpr int32_t kAlphaMarker = 0xed;
constexpr char kAlphaTag[10] = "GIMEXARGB";
constexpr uint32_t kAlphaTagBytes = 9;

constexpr int32_t kDefaultWriteQuality = 100;
constexpr uint32_t kInfoQuality = 0x46; // what info reports
constexpr uint32_t kInfoBits = 0x20;
constexpr int32_t kWriteOk = 1;

// The offsets of the Info fields the glue reads through the structure's palette (4 bytes an index, from 0x28).
constexpr uint32_t kPaletteEntries = 256;

// The library's structures are the ones the game's code was compiled with.
static_assert(JPEG_LIB_VERSION == 61, "libjpeg 6a");
static_assert(sizeof(jpeg_error_mgr) == 0x84);
static_assert(sizeof(jpeg_decompress_struct) == 0x1d0);
static_assert(sizeof(jpeg_compress_struct) == 0x168);
static_assert(offsetof(jpeg_decompress_struct, src) == 0x14);
static_assert(offsetof(jpeg_decompress_struct, output_scanline) == 0x8c);
static_assert(offsetof(jpeg_decompress_struct, X_density) == 0x11e);
static_assert(offsetof(jpeg_compress_struct, X_density) == 0xce);

using ErrorExitFn = decltype(jpeg_error_mgr::error_exit);

// The library's error manager and the jump buffer its error exit lands in, in one block (the exits find the buffer
// immediately after the 0x84-byte manager).
struct ErrorFrame {
    jpeg_error_mgr manager;
    std::jmp_buf env;
};
static_assert(offsetof(ErrorFrame, env) == sizeof(jpeg_error_mgr));

[[noreturn]] void Jump(j_common_ptr cinfo)
{
    std::longjmp(reinterpret_cast<ErrorFrame *>(cinfo->err)->env, 1);
}

} // namespace

// 0x87f3b5 (__cdecl): a decompress error leaves the call quietly.
void __cdecl DecompressErrorExit(void *cinfo)
{
    Jump(static_cast<j_common_ptr>(cinfo));
}

// 0x87f3c9 (__cdecl): a compress error is reported through the manager's output_message first.
void __cdecl CompressErrorExit(void *cinfo)
{
    auto *const common = static_cast<j_common_ptr>(cinfo);
    common->err->output_message(common);
    Jump(common);
}

// 0x87f761 (__cdecl): 1 when every palette entry is gray (red = green = blue), or the count is not positive.
int32_t __cdecl IsGrayPalette(const uint8_t *palette, int32_t count)
{
    int32_t gray = 1;
    if (count > 0) {
        int32_t index = 0;
        do {
            const uint8_t *const entry = palette + index * 4;
            if (entry[2] != entry[1] || entry[2] != entry[0]) {
                gray = 0;
                break;
            }
            ++index;
        } while (index < count);
    }
    return gray;
}

// 0x87f333 (__cdecl): a YCbCr stream is read as RGB, a YCCK one as CMYK.
void __cdecl FixColorSpace(void *cinfo)
{
    auto *const decompress = static_cast<j_decompress_ptr>(cinfo);
    if (decompress->jpeg_color_space == JCS_YCbCr) {
        decompress->out_color_space = JCS_RGB;
    } else if (decompress->jpeg_color_space == JCS_YCCK) {
        decompress->out_color_space = JCS_CMYK;
    }
}

// 0x87f353 (__cdecl): a CMYK pixel (four bytes) to three: each of the first three channels plus the fourth, clamped,
// inverted.
void __cdecl CmykToRgb(const uint8_t *cmyk, uint8_t *out)
{
    const uint32_t key = cmyk[3];
    for (int i = 0; i < 3; ++i) {
        const uint32_t sum = cmyk[i] + key;
        const uint8_t clamped = sum >= 0xff ? 0xff : static_cast<uint8_t>(sum);
        out[i] = static_cast<uint8_t>(~clamped);
    }
}

// 0x87f255 (__cdecl): a decoded row to the caller's 32-bit pixels (or, for gray, bytes).
void __cdecl ConvertReadRow(const uint8_t *source, uint8_t *dest, int32_t count, int32_t components, uint32_t colorSpace,
                            int32_t alphaFirst)
{
    (void)components;
    if (alphaFirst != 0) {
        for (int32_t i = 0; i < count; ++i) {
            dest[4 * i] = source[4 * i + 3];
            dest[4 * i + 1] = source[4 * i + 2];
            dest[4 * i + 2] = source[4 * i + 1];
            dest[4 * i + 3] = source[4 * i];
        }
        return;
    }
    if (colorSpace == JCS_GRAYSCALE) {
        std::memcpy(dest, source, static_cast<size_t>(count));
    } else if (colorSpace == JCS_CMYK) {
        for (int32_t i = 0; i < count; ++i) {
            uint8_t rgb[3];
            CmykToRgb(source + 4 * i, rgb);
            dest[4 * i + 2] = rgb[0];
            dest[4 * i + 1] = rgb[1];
            dest[4 * i] = rgb[2];
            dest[4 * i + 3] = 0xff;
        }
    } else {
        for (int32_t i = 0; i < count; ++i) {
            dest[4 * i + 3] = 0xff;
            dest[4 * i + 2] = source[3 * i];
            dest[4 * i + 1] = source[3 * i + 1];
            dest[4 * i] = source[3 * i + 2];
        }
    }
}

// 0x87f62d (__cdecl): the caller's pixels (32-bit, or indices into the info's palette) to a row of 1, 3 or 4 channels.
void __cdecl ConvertWriteRow(const uint8_t *source, uint8_t *dest, int32_t count, uint32_t colorSpace, const Info *info)
{
    const bool direct = info->bitsPerPixel == static_cast<int32_t>(kInfoBits);
    const uint8_t *const palette = &info->palette[0][0];
    if (colorSpace == JCS_UNKNOWN) {
        for (int32_t i = 0; i < count; ++i) {
            if (direct) {
                dest[4 * i] = source[4 * i + 3];
                dest[4 * i + 1] = source[4 * i + 2];
                dest[4 * i + 2] = source[4 * i + 1];
                dest[4 * i + 3] = source[4 * i];
            } else {
                const uint8_t *const entry = palette + source[i] * 4;
                dest[4 * i] = entry[3];
                dest[4 * i + 1] = entry[2];
                dest[4 * i + 2] = entry[1];
                dest[4 * i + 3] = entry[0];
            }
        }
    } else if (colorSpace == JCS_GRAYSCALE) {
        for (int32_t i = 0; i < count; ++i) {
            dest[i] = direct ? source[4 * i + 1] : palette[source[i] * 4 + 1];
        }
    } else if (colorSpace == JCS_RGB) {
        for (int32_t i = 0; i < count; ++i) {
            if (direct) {
                dest[3 * i] = source[4 * i + 2];
                dest[3 * i + 1] = source[4 * i + 1];
                dest[3 * i + 2] = source[4 * i];
            } else {
                const uint8_t *const entry = palette + source[i] * 4;
                dest[3 * i] = entry[2];
                dest[3 * i + 1] = entry[1];
                dest[3 * i + 2] = entry[0];
            }
        }
    }
}

// 0x87f177 (__cdecl): the handler for the APP13 marker. Reads the segment through the source manager's buffer, notes
// whether it starts with "GIMEXARGB", skips the rest. 0 when the source has to wait for more bytes.
int32_t __cdecl AlphaMarkerHandler(void *cinfo)
{
    auto *const decompress = static_cast<j_decompress_ptr>(cinfo);
    jpeg_source_mgr *const source = decompress->src;
    const auto fill = source->fill_input_buffer;
    size_t left = source->bytes_in_buffer;
    if (left == 0) {
        if (fill(decompress) == 0) return 0;
        left = source->bytes_in_buffer;
    }
    const uint8_t *cursor = source->next_input_byte;
    int32_t length = static_cast<int32_t>(*cursor++) << 8;
    --left;
    if (left == 0) {
        if (fill(decompress) == 0) return 0;
        cursor = source->next_input_byte;
        left = source->bytes_in_buffer;
    }
    length = length - 2 + *cursor++;
    --left;
    // ORIGINAL-BUG: a segment shorter than the tag compares an uninitialised buffer with it; ours compares zeros.
    char tag[kAlphaTagBytes] = {};
    if (length >= static_cast<int32_t>(kAlphaTagBytes)) {
        uint32_t index = 0;
        do {
            if (left == 0) {
                if (fill(decompress) == 0) return 0;
                cursor = source->next_input_byte;
                left = source->bytes_in_buffer;
            }
            tag[index++] = static_cast<char>(*cursor++);
            --left;
        } while (index < kAlphaTagBytes);
        length -= static_cast<int32_t>(kAlphaTagBytes);
    }
    if (std::strncmp(tag, kAlphaTag, kAlphaTagBytes) == 0) AlphaMarkerSeen() = 1;
    source->next_input_byte = cursor;
    source->bytes_in_buffer = left;
    if (length > 0) source->skip_input_data(decompress, length);
    return 1;
}

// 0x87ec26: the format's about block.
About *__stdcall NewAbout()
{
    About *about = static_cast<About *>(Allocate(sizeof(About)));
    if (about == nullptr) return nullptr;
    std::memset(about, 0, sizeof(About));
    about->size = sizeof(About);
    about->version = kInfoVersion;
    about->flags = kAboutFlags;
    about->defaultQuality = kAboutDefaultQuality;
    about->tag = kFourcc;
    about->fourcc = kFourcc;
    std::strcpy(about->extensions[0], ".jpg");
    std::strcpy(about->extensions[1], ".jpeg");
    std::strcpy(about->extensions[2], ".jfif");
    std::strcpy(about->author, "FrANK G. Barchard");
    std::strcpy(about->revision, "1.12");
    std::strcpy(about->shortName, "JPG");
    std::strcpy(about->typeName, "JPeg");
    std::strcpy(about->description, "JPeg");
    return about;
}

// 0x87ef8c (is)
int32_t __stdcall Probe(ifaces::cIGZFile *stream)
{
    uint32_t score = 0;
    StreamSeek(stream, 0, 0);
    uint8_t marker[4];
    if (StreamRead(stream, marker, 4) != 0) {
        const uint32_t value = ReadBigEndian(marker, 4);
        if (value == kMarkerJfif || value == kMarkerExif || value == kMarkerPhotoshop) score = kScoreMatch;
    }
    return static_cast<int32_t>(score);
}

// 0x87efdb
int32_t __stdcall Open(Instance **out, ifaces::cIGZFile *stream, const char *, int32_t)
{
    Instance *instance = static_cast<Instance *>(Allocate(kInstanceBytes));
    if (instance == nullptr) return 0;
    instance->frameIndex = 0;
    instance->codecData = nullptr;
    instance->stream = stream;
    instance->frameCount = 1;
    instance->fourcc = kFourcc;
    instance->size = kInstanceBytes;
    *out = instance;
    return 1;
}

// 0x87ed09 (close and wclose of row 2, wclose of row 4): frees the instance block; 0 for none.
int32_t __stdcall Close(Instance *instance)
{
    if (instance == nullptr) return 0;
    return FreeMemory(instance);
}

// 0x87ed18: decodes the whole stream (the game reads every row) and describes it.
Info *__stdcall GetInfo(Instance *instance, int32_t)
{
    ErrorFrame frame;
    jpeg_decompress_struct cinfo;
    cinfo.err = jpeg_std_error(&frame.manager);
    frame.manager.error_exit = reinterpret_cast<ErrorExitFn>(&DecompressErrorExit);
    // What a failed call answers is read back from memory: a register the compiler holds it in would not survive the jump.
    Info *volatile answer = nullptr;
    if (setjmp(frame.env) != 0) {
        jpeg_destroy_decompress(&cinfo);
        return answer;
    }
    jpeg_create_decompress(&cinfo);
    jpeg_set_marker_processor(&cinfo, kAlphaMarker, reinterpret_cast<jpeg_marker_parser_method>(&AlphaMarkerHandler));
    StreamSeek(instance->stream, 0, 0);
    SetStreamSource(&cinfo, instance->stream);
    AlphaMarkerSeen() = 0;
    jpeg_read_header(&cinfo, TRUE);
    const uint32_t alphaFirst = AlphaMarkerSeen();
    jpeg_start_decompress(&cinfo);
    const uint32_t components = static_cast<uint32_t>(cinfo.output_components);
    const int32_t width = static_cast<int32_t>(cinfo.output_width);
    const int32_t height = static_cast<int32_t>(cinfo.output_height);
    uint32_t dotsPerInch = 0;
    if (cinfo.density_unit != 0) dotsPerInch = cinfo.X_density;
    const JSAMPARRAY rows = cinfo.mem->alloc_sarray(reinterpret_cast<j_common_ptr>(&cinfo), JPOOL_IMAGE,
                                                    components * static_cast<uint32_t>(width), 1);
    while (cinfo.output_scanline < cinfo.output_height) {
        jpeg_read_scanlines(&cinfo, rows, 1);
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    const int32_t bits = components == 1 ? 8 : 0x18;
    Info *const info = static_cast<Info *>(Allocate(kWriteInfoSize));
    if (info == nullptr) return nullptr;
    std::memset(info, 0, kWriteInfoSize);
    info->signature = kFourcc;
    info->size = kWriteInfoSize;
    info->version = kInfoVersion;
    info->width = width;
    info->height = height;
    info->variant = alphaFirst != 0 ? 1 : 0;
    info->jpegFlag = 1;
    info->quality = kInfoQuality;
    info->alphaBits = 0;
    info->redBits = 8;
    info->greenBits = 8;
    info->blueBits = 8;
    info->dotsPerInch = static_cast<float>(static_cast<int32_t>(dotsPerInch));
    if (bits >= 0xf) {
        info->bitsPerPixel = static_cast<int32_t>(kInfoBits);
        info->sourceBits = bits;
        info->paletteCount = 0;
    } else {
        info->bitsPerPixel = 8;
        info->sourceBits = 8;
        info->paletteCount = kPaletteEntries;
        for (uint32_t i = 0; i < kPaletteEntries; ++i) {
            info->palette[i][0] = static_cast<uint8_t>(i);
            info->palette[i][1] = static_cast<uint8_t>(i);
            info->palette[i][2] = static_cast<uint8_t>(i);
            info->palette[i][3] = 0xff;
        }
    }
    return info;
}

// 0x87f013: decodes the stream into the caller's pixels, one converted row at a time.
int32_t __stdcall ReadFrame(Instance *instance, Info *info, void *pixels, int32_t pitch)
{
    ErrorFrame frame;
    jpeg_decompress_struct cinfo;
    cinfo.err = jpeg_std_error(&frame.manager);
    frame.manager.error_exit = reinterpret_cast<ErrorExitFn>(&DecompressErrorExit);
    volatile int32_t failed = 0; // what a failed call answers, read back from memory (a register would not survive the jump)
    if (setjmp(frame.env) != 0) {
        jpeg_destroy_decompress(&cinfo);
        return failed;
    }
    jpeg_create_decompress(&cinfo);
    jpeg_set_marker_processor(&cinfo, kAlphaMarker, reinterpret_cast<jpeg_marker_parser_method>(&AlphaMarkerHandler));
    StreamSeek(instance->stream, 0, 0);
    SetStreamSource(&cinfo, instance->stream);
    AlphaMarkerSeen() = 0;
    jpeg_read_header(&cinfo, TRUE);
    const uint32_t alphaFirst = AlphaMarkerSeen();
    FixColorSpace(&cinfo);
    jpeg_start_decompress(&cinfo);
    const int32_t components = cinfo.output_components;
    const int32_t width = static_cast<int32_t>(cinfo.output_width);
    const JSAMPARRAY rows = cinfo.mem->alloc_sarray(reinterpret_cast<j_common_ptr>(&cinfo), JPOOL_IMAGE,
                                                    static_cast<uint32_t>(components * width), 1);
    uint8_t *destination = static_cast<uint8_t *>(pixels);
    const int32_t height = static_cast<int32_t>(cinfo.output_height);
    for (int32_t row = 0; row < height; ++row) {
        jpeg_read_scanlines(&cinfo, rows, 1);
        if (row < info->height) {
            ConvertReadRow(rows[0], destination, width, components, cinfo.out_color_space, static_cast<int32_t>(alphaFirst));
            destination += pitch;
        }
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    return kWriteOk;
}

// 0x87f413: encodes the caller's pixels and writes the stream through the library.
int32_t __stdcall WriteFrame(Instance *instance, const Info *info, const void *pixels, int32_t pitch)
{
    const int32_t quality = info->jpegFlag != 0 ? static_cast<int32_t>(info->quality) : kDefaultWriteQuality;
    const int32_t width = info->width;
    const int32_t height = info->height;
    int32_t components = 3;
    J_COLOR_SPACE colorSpace = JCS_RGB;
    if ((info->variant & 1) != 0) {
        components = 4;
        colorSpace = JCS_UNKNOWN;
    } else if (info->bitsPerPixel == 8 && IsGrayPalette(&info->palette[0][0], static_cast<int32_t>(info->paletteCount)) != 0) {
        components = 1;
        colorSpace = JCS_GRAYSCALE;
    }
    ErrorFrame frame;
    jpeg_compress_struct cinfo;
    uint8_t *volatile buffer = nullptr;
    volatile int32_t result = 0; // set once the whole stream is written; read back from memory after a jump
    cinfo.err = jpeg_std_error(&frame.manager);
    frame.manager.error_exit = reinterpret_cast<ErrorExitFn>(&CompressErrorExit);
    if (setjmp(frame.env) != 0) {
        if (buffer != nullptr) FreeMemory(buffer);
        jpeg_destroy_compress(&cinfo);
        return result;
    }
    jpeg_create_compress(&cinfo);
    SetStreamDestination(&cinfo, instance->stream);
    cinfo.image_width = static_cast<JDIMENSION>(width);
    cinfo.image_height = static_cast<JDIMENSION>(height);
    cinfo.in_color_space = colorSpace;
    cinfo.input_components = components;
    jpeg_set_defaults(&cinfo);
    jpeg_set_quality(&cinfo, quality, TRUE);
    const float dotsPerInch = info->dotsPerInch;
    uint16_t density;
    if (dotsPerInch == 0.0f) {
        cinfo.density_unit = 0;
        density = 1;
    } else {
        cinfo.density_unit = 1;
        density = static_cast<uint16_t>(_mm_cvttss_si32(_mm_set_ss(dotsPerInch)));
    }
    cinfo.X_density = density;
    cinfo.Y_density = density;
    jpeg_start_compress(&cinfo, TRUE);
    if ((info->variant & 1) != 0) {
        jpeg_write_marker(&cinfo, kAlphaMarker, reinterpret_cast<const JOCTET *>(kAlphaTag), kAlphaTagBytes);
    }
    buffer = static_cast<uint8_t *>(Allocate(static_cast<uint32_t>(components * width)));
    if (buffer == nullptr) {
        jpeg_destroy_compress(&cinfo);
        return 0;
    }
    const uint8_t *source = static_cast<const uint8_t *>(pixels);
    uint8_t *rowPointer = buffer;
    for (int32_t row = 0; row < static_cast<int32_t>(cinfo.image_height); ++row) {
        ConvertWriteRow(source, buffer, width, colorSpace, info);
        rowPointer = buffer;
        jpeg_write_scanlines(&cinfo, &rowPointer, 1);
        source += pitch;
    }
    jpeg_finish_compress(&cinfo);
    result = kWriteOk;
    FreeMemory(buffer);
    jpeg_destroy_compress(&cinfo);
    return result;
}

} // namespace jpeg

} // namespace gimex
