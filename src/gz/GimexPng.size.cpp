// Gimex's PNG codec through libpng 1.0.5 and zlib 1.1.3 (row 4 of the codec table, lane MO): about, is, open, info, read,
// write and close, the row converters and the callbacks the game gives the library: the glue the game wrote around it. The
// libraries are our builds of the ones the game links (the targets ts2libpng and ts2zlib, CMakeLists.txt; db/third-party.jsonl).
#include "gz/GimexFormats.h"

#include "ifaces/cIGZFile.h"

#include <png.h>

#include <xmmintrin.h>

#include <csetjmp>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace gimex {

namespace png {

namespace {

constexpr uint32_t kFourcc = 0x504e47; // "GNP" in memory
constexpr uint32_t kInfoVersion = 0x159;
constexpr uint32_t kInstanceBytes = 0x18;
constexpr uint32_t kLibraryBytes = 8; // the instance's png_ptr and info_ptr
constexpr uint32_t kScoreFull = 0x64;
constexpr uint32_t kScoreShort = 0x32;
constexpr uint32_t kSignatureBytes = 8;
constexpr uint32_t kSignatureShortBytes = 4;

// About.
constexpr uint32_t kAboutFlags = 0xa3d7;
constexpr uint32_t kAboutDefaultQuality = 0x64;

// The error texts (verified against .rdata 0xe4a5fc, 0xe4a644) and density constant.
constexpr char kReadErrorText[] = "Read Error";
constexpr char kWriteErrorText[] = "Write Error";
constexpr uint32_t kInchPerMeterBits = 0x3d214285; // 0.0393700786 as the game's float cell holds it

// Warnings are dropped, and a stream needs no flush.
void __cdecl NoOpWarning(png_structp, png_const_charp) {}
void __cdecl NoOpFlush(png_structp) {}

// The library's structures are the ones the game's code was compiled with.
static_assert(PNG_LIBPNG_VER == 10005, "libpng 1.0.5");
static_assert(sizeof(png_struct) == 0x228);
static_assert(sizeof(png_info) == 0xb8);
static_assert(offsetof(png_struct, jmpbuf) == 0);
static_assert(offsetof(png_info, palette) == 0x10);
static_assert(offsetof(png_info, color_type) == 0x19);

// Info::comment (0x65c) receives png_get_text's text pointer.
constexpr uint32_t kInfoQuality = 100;
constexpr uint32_t kBitsRgb = 0x18;
constexpr uint32_t kBitsRgba = 0x20;
constexpr uint32_t kInfoBitsDirect = 0x20;
constexpr uint32_t kInfoBitsIndexed = 8;
constexpr int32_t kLibraryByteBits = 8;
constexpr int32_t kWriteOk = 1;

// A library state with the codecs' allocator behind it.
png_structp CreateReadStruct()
{
    return png_create_read_struct_2(PNG_LIBPNG_VER_STRING, nullptr, nullptr, &NoOpWarning, nullptr,
                                    reinterpret_cast<png_malloc_ptr>(&AllocateCallback),
                                    reinterpret_cast<png_free_ptr>(&FreeCallback));
}
png_structp CreateWriteStruct()
{
    return png_create_write_struct_2(PNG_LIBPNG_VER_STRING, nullptr, nullptr, &NoOpWarning, nullptr,
                                     reinterpret_cast<png_malloc_ptr>(&AllocateCallback),
                                     reinterpret_cast<png_free_ptr>(&FreeCallback));
}

float InchPerMeter()
{
    float value;
    const uint32_t bits = kInchPerMeterBits;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

// The instance's library block: the png_ptr and the info_ptr, in that order.
struct Library {
    png_structp png;
    png_infop info;
};

} // namespace

// 0x8800aa (__cdecl): the library's free callback.
void __cdecl FreeCallback(void *, void *memory)
{
    FreeMemory(memory);
}

// 0x8800b4 (__cdecl): the library's allocation callback.
void *__cdecl AllocateCallback(void *, uint32_t size)
{
    return Allocate(size);
}

// 0x88062e (__cdecl): the library's read callback; a short read is an error.
void __cdecl ReadCallback(void *png, void *buffer, int32_t count)
{
    ifaces::cIGZFile *const stream = static_cast<ifaces::cIGZFile *>(png_get_io_ptr(static_cast<png_structp>(png)));
    if (StreamRead(stream, buffer, count) != count) png_error(static_cast<png_structp>(png), kReadErrorText);
}

// 0x880a3a (__cdecl): the library's write callback; a short write is an error.
void __cdecl WriteCallback(void *png, const void *buffer, int32_t count)
{
    ifaces::cIGZFile *const stream = static_cast<ifaces::cIGZFile *>(png_get_io_ptr(static_cast<png_structp>(png)));
    if (StreamWrite(stream, buffer, count) != count) png_error(static_cast<png_structp>(png), kWriteErrorText);
}

// 0x880c5d (__cdecl): 1 when every palette entry is gray (red = green = blue), or the count is not positive.
int32_t __cdecl IsGrayPalette(const uint8_t *palette, int32_t count)
{
    int32_t gray = 1;
    for (int32_t index = 0; index < count && gray != 0; ++index) {
        const uint8_t *const entry = palette + index * 4;
        if (entry[2] != entry[1] || entry[2] != entry[0]) gray = 0;
    }
    return gray;
}

// 0x8800be: the format's about block.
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
    std::strcpy(about->extensions[0], ".png");
    // A developer credit string from the original binary, kept verbatim; the C++ around it is clean-room
    // reverse engineering, not that author's source.
    std::strcpy(about->author, "Kaz Okuda");
    std::strcpy(about->revision, "1.10");
    std::strcpy(about->shortName, "PNG");
    std::strcpy(about->typeName, "PNG");
    std::strcpy(about->description, "Portable Network Graphics");
    return about;
}

// 0x8803e9 (is): the eight signature bytes score 100, the first four alone 50.
int32_t __stdcall Probe(ifaces::cIGZFile *stream)
{
    png_byte signature[kSignatureBytes] = {};
    StreamSeek(stream, 0, 0);
    StreamRead(stream, signature, kSignatureBytes);
    if (png_check_sig(signature, kSignatureBytes) != 0) return static_cast<int32_t>(kScoreFull);
    if (png_check_sig(signature, kSignatureShortBytes) != 0) return static_cast<int32_t>(kScoreShort);
    return 0;
}

// 0x880435 (open): reads the header into a library state the instance keeps.
int32_t __stdcall Open(Instance **out, ifaces::cIGZFile *stream, const char *, int32_t)
{
    Instance *const instance = static_cast<Instance *>(Allocate(kInstanceBytes));
    if (instance == nullptr) return 0;
    std::memset(instance, 0, kInstanceBytes);
    Library *const library = static_cast<Library *>(Allocate(kLibraryBytes));
    instance->codecData = library;
    if (library == nullptr) return 0;
    library->png = CreateReadStruct();
    if (library->png == nullptr) return 0;
    library->info = png_create_info_struct(library->png);
    if (library->info == nullptr) {
        png_destroy_read_struct(&library->png, nullptr, nullptr);
        return 0;
    }
    png_set_read_fn(library->png, stream, reinterpret_cast<png_rw_ptr>(&ReadCallback));
    if (setjmp(library->png->jmpbuf) != 0) {
        png_destroy_read_struct(&library->png, &library->info, nullptr);
        return 0;
    }
    StreamSeek(stream, 0, 0);
    png_read_info(library->png, library->info);
    instance->frameCount = 1;
    instance->frameIndex = 0;
    instance->fourcc = kFourcc;
    instance->size = kInstanceBytes;
    instance->stream = stream;
    *out = instance;
    return static_cast<int32_t>(instance->frameCount);
}

// 0x880168 (close and the PNG reader's wclose slot is the shared one): frees the library state and the instance.
int32_t __stdcall Close(Instance *instance)
{
    if (instance == nullptr) return 0;
    Library *const library = instance->CodecData<Library>();
    if (library != nullptr) {
        png_destroy_read_struct(&library->png, &library->info, nullptr);
        FreeMemory(library);
    }
    return FreeMemory(instance);
}

// 0x88019a: describes the picture from the header the open read.
Info *__stdcall GetInfo(Instance *instance, int32_t)
{
    Library *const library = instance->CodecData<Library>();
    const png_infop pngInfo = library->info;
    Info *const info = static_cast<Info *>(Allocate(kWriteInfoSize));
    if (info == nullptr) return nullptr;
    std::memset(info, 0, kWriteInfoSize);
    const uint8_t colorType = pngInfo->color_type;
    const uint8_t bitDepth = pngInfo->bit_depth;
    // The bits of a pixel as the library hands them over (a bit depth under 8 is kept; deeper gray and palettes are bytes),
    // and the bits of a channel (a palette's entries are bytes).
    uint32_t bits;
    switch (colorType) {
    case PNG_COLOR_TYPE_GRAY:
    case PNG_COLOR_TYPE_PALETTE:
        bits = bitDepth < kLibraryByteBits ? bitDepth : static_cast<uint32_t>(kLibraryByteBits);
        break;
    case PNG_COLOR_TYPE_RGB:
        bits = kBitsRgb;
        break;
    default:
        bits = kBitsRgba;
        break;
    }
    const uint32_t channelBits = colorType == PNG_COLOR_TYPE_PALETTE ? static_cast<uint32_t>(kLibraryByteBits) : bitDepth;
    info->signature = kFourcc;
    info->size = kWriteInfoSize;
    info->version = kInfoVersion;
    info->width = pngInfo->width;
    info->height = pngInfo->height;
    info->alphaBits = (colorType & PNG_COLOR_MASK_ALPHA) != 0 ? channelBits : 0;
    info->quality = kInfoQuality;
    info->bitsPerPixel = bits > static_cast<uint32_t>(kLibraryByteBits) ? kInfoBitsDirect : kInfoBitsIndexed;
    info->redBits = channelBits;
    info->greenBits = channelBits;
    info->blueBits = channelBits;
    info->sourceBits = static_cast<int32_t>(bits);
    info->paletteCount = 0;
    int32_t textCount;
    png_get_text(library->png, pngInfo, reinterpret_cast<png_textp *>(info->comment), &textCount);
    const uint32_t pixelsPerMeter = png_get_x_pixels_per_meter(library->png, pngInfo);
    info->dotsPerInch = static_cast<float>(static_cast<double>(pixelsPerMeter)) * InchPerMeter();
    if (bits > static_cast<uint32_t>(kLibraryByteBits)) return info;
    if (colorType == PNG_COLOR_TYPE_GRAY) {
        const int32_t count = 1 << bits;
        info->paletteCount = static_cast<uint32_t>(count);
        if (count <= 0) return info;
        int32_t accumulated = 0;
        for (int32_t index = 0; index < count; ++index) {
            const uint8_t value = static_cast<uint8_t>(accumulated / (count - 1));
            accumulated += 0xff;
            info->palette[index][0] = value;
            info->palette[index][1] = value;
            info->palette[index][2] = value;
            info->palette[index][3] = 0xff;
        }
        return info;
    }
    const uint16_t paletteCount = pngInfo->num_palette;
    info->paletteCount = paletteCount;
    if (paletteCount == 0) {
        FreeMemory(info);
        return nullptr;
    }
    png_bytep transparency = nullptr;
    int32_t transparencyCount = 0;
    png_color_16p transparencyValues = nullptr;
    if (png_get_tRNS(library->png, pngInfo, &transparency, &transparencyCount, &transparencyValues) != 0) {
        info->alphaBits = static_cast<uint32_t>(kLibraryByteBits);
    } else {
        transparency = nullptr;
    }
    const png_color *const palette = pngInfo->palette;
    for (int32_t index = 0; index < static_cast<int32_t>(info->paletteCount); ++index) {
        info->palette[index][2] = palette[index].red;
        info->palette[index][1] = palette[index].green;
        info->palette[index][0] = palette[index].blue;
        info->palette[index][3] = transparency != nullptr && index < transparencyCount ? transparency[index] : 0xff;
    }
    return info;
}

// 0x88065c (__cdecl): reads the rows into the caller's buffer (32-bit pixels converted from RGB or RGBA).
int32_t __cdecl ReadRows(const Info *info, void *pngInfoPtr, void *pngPtr, uint8_t *pixels, int32_t pitch)
{
    const auto pngInfo = static_cast<png_infop>(pngInfoPtr);
    const auto png = static_cast<png_structp>(pngPtr);
    if (setjmp(png->jmpbuf) != 0) return 0;
    const int32_t height = info->height;
    uint8_t **const rows = static_cast<uint8_t **>(Allocate(static_cast<uint32_t>(height) * 4));
    if (rows == nullptr) return kWriteOk;
    if (info->bitsPerPixel == static_cast<int32_t>(kInfoBitsDirect)) {
        const uint32_t rowBytes = pngInfo->rowbytes;
        uint8_t *const buffer = static_cast<uint8_t *>(Allocate(rowBytes * static_cast<uint32_t>(height)));
        if (buffer != nullptr) {
            for (int32_t row = 0; row < height; ++row) rows[row] = buffer + rowBytes * static_cast<uint32_t>(row);
            png_read_image(png, rows);
            uint8_t *destination = pixels;
            for (int32_t row = 0; row < info->height; ++row) {
                const uint8_t *source = rows[row];
                const uint8_t colorType = pngInfo->color_type;
                if (colorType == PNG_COLOR_TYPE_RGB) {
                    for (int32_t x = 0; x < info->width; ++x) {
                        destination[4 * x + 2] = source[3 * x];
                        destination[4 * x + 1] = source[3 * x + 1];
                        destination[4 * x] = source[3 * x + 2];
                        destination[4 * x + 3] = 0xff;
                    }
                } else if (colorType == PNG_COLOR_TYPE_RGB_ALPHA) {
                    for (int32_t x = 0; x < info->width; ++x) {
                        destination[4 * x + 2] = source[4 * x];
                        destination[4 * x + 1] = source[4 * x + 1];
                        destination[4 * x] = source[4 * x + 2];
                        destination[4 * x + 3] = source[4 * x + 3];
                    }
                }
                destination += pitch;
            }
            FreeMemory(buffer);
        }
    } else {
        uint8_t *destination = pixels;
        for (int32_t row = 0; row < height; ++row) {
            rows[row] = destination;
            destination += pitch;
        }
        png_read_image(png, rows);
    }
    FreeMemory(rows);
    return kWriteOk;
}

// 0x880536 (read): decodes the picture into the caller's pixels with a library state of its own.
int32_t __stdcall ReadFrame(Instance *instance, Info *info, void *pixels, int32_t pitch)
{
    const png_structp png = CreateReadStruct();
    volatile int32_t result = 0;
    if (png == nullptr) return 0;
    const png_infop pngInfo = png_create_info_struct(png);
    if (pngInfo == nullptr) return 0;
    png_set_read_fn(png, instance->stream, reinterpret_cast<png_rw_ptr>(&ReadCallback));
    if (setjmp(png->jmpbuf) == 0) {
        StreamSeek(instance->stream, 0, 0);
        png_read_info(png, pngInfo);
        if (pngInfo->bit_depth == 16) png_set_strip_16(png);
        if (pngInfo->bit_depth < kLibraryByteBits) png_set_packing(png);
        if (pngInfo->color_type == PNG_COLOR_TYPE_GRAY_ALPHA) png_set_gray_to_rgb(png);
        png_read_update_info(png, pngInfo);
        result = ReadRows(info, pngInfo, png, static_cast<uint8_t *>(pixels), pitch);
    }
    png_structp pngCell = png;
    png_infop infoCell = pngInfo;
    png_destroy_read_struct(&pngCell, &infoCell, nullptr);
    return result;
}

// 0x880a68 (__cdecl): converts the caller's rows (32-bit pixels, or indices) to the library's and writes them.
int32_t __cdecl WriteRows(const Info *info, void *pngInfoPtr, void *pngPtr, const uint8_t *pixels, int32_t pitch)
{
    const auto pngInfo = static_cast<png_infop>(pngInfoPtr);
    const auto png = static_cast<png_structp>(pngPtr);
    if (setjmp(png->jmpbuf) != 0) return 0;
    const int32_t height = info->height;
    const int32_t width = info->width;
    uint8_t **const rows = static_cast<uint8_t **>(Allocate(static_cast<uint32_t>(height) * 4));
    if (rows == nullptr) return kWriteOk;
    const bool direct = info->bitsPerPixel == static_cast<int32_t>(kInfoBitsDirect);
    const uint8_t colorType = pngInfo->color_type;
    const bool alpha = (colorType & PNG_COLOR_MASK_ALPHA) != 0;
    int32_t rowBytes;
    if (direct) {
        rowBytes = alpha ? width * 4 : width * 3;
    } else {
        rowBytes = width;
        if (alpha) rowBytes += rowBytes;
    }
    uint8_t *const buffer = static_cast<uint8_t *>(Allocate(static_cast<uint32_t>(rowBytes * height)));
    if (buffer == nullptr) {
        FreeMemory(rows);
        return kWriteOk;
    }
    for (int32_t row = 0; row < height; ++row) rows[row] = buffer + row * rowBytes;
    // The gray rows: a sample is the index scaled to the channel's range, rounded.
    int32_t bits = info->sourceBits;
    if (bits < 1) bits = 1;
    if (static_cast<uint32_t>(bits) > 8) bits = kLibraryByteBits;
    int32_t maxValue = 1;
    int32_t rounding = 0;
    if (bits != 1) {
        const int32_t levels = 1 << bits;
        maxValue = levels - 1;
        rounding = levels >> 1;
    }
    const uint8_t *source = pixels;
    for (int32_t row = 0; row < height; ++row, source += pitch) {
        uint8_t *destination = rows[row];
        if (direct) {
            if (alpha) {
                for (int32_t x = 0; x < width; ++x) {
                    destination[4 * x] = source[4 * x + 2];
                    destination[4 * x + 1] = source[4 * x + 1];
                    destination[4 * x + 2] = source[4 * x];
                    destination[4 * x + 3] = source[4 * x + 3];
                }
            } else {
                for (int32_t x = 0; x < width; ++x) {
                    destination[3 * x] = source[4 * x + 2];
                    destination[3 * x + 1] = source[4 * x + 1];
                    destination[3 * x + 2] = source[4 * x];
                }
            }
        } else if (colorType != PNG_COLOR_TYPE_GRAY && colorType != PNG_COLOR_TYPE_GRAY_ALPHA) {
            for (int32_t x = 0; x < width; ++x) destination[x] = source[x];
        } else {
            for (int32_t x = 0; x < width; ++x) {
                *destination++ = static_cast<uint8_t>((source[x] * 0xff + rounding) / maxValue);
                if (alpha) *destination++ = info->palette[source[x]][3];
            }
        }
    }
    png_write_image(png, rows);
    FreeMemory(buffer);
    FreeMemory(rows);
    return kWriteOk;
}

// 0x8807bb (write): encodes the caller's pixels, once per instance.
int32_t __stdcall WriteFrame(Instance *instance, const Info *info, const void *pixels, int32_t pitch)
{
    if (instance->frameIndex != 0) return 0;
    volatile int32_t result = 0; // read back from memory after a jump
    const png_structp png = CreateWriteStruct();
    if (png != nullptr) {
        const png_infop pngInfo = png_create_info_struct(png);
        if (pngInfo != nullptr) {
            png_set_write_fn(png, instance->stream, reinterpret_cast<png_rw_ptr>(&WriteCallback), &NoOpFlush);
            if (setjmp(png->jmpbuf) == 0) {
                uint8_t depth;
                uint8_t colorType;
                png_colorp palette24 = nullptr;
                uint8_t *transparency = nullptr;
                if (info->bitsPerPixel == static_cast<int32_t>(kInfoBitsDirect)) {
                    depth = kLibraryByteBits;
                    colorType = info->alphaBits == 0 ? PNG_COLOR_TYPE_RGB : PNG_COLOR_TYPE_RGB_ALPHA;
                } else {
                    if (info->sourceBits == 1) {
                        depth = 1;
                    } else if (info->sourceBits == 2) {
                        depth = 2;
                    } else {
                        depth = info->sourceBits <= 4 ? 4 : kLibraryByteBits;
                    }
                    if (IsGrayPalette(&info->palette[0][0], static_cast<int32_t>(info->paletteCount)) != 0) {
                        if (info->alphaBits != 0) {
                            depth = kLibraryByteBits;
                            colorType = PNG_COLOR_TYPE_GRAY_ALPHA;
                        } else {
                            colorType = PNG_COLOR_TYPE_GRAY;
                        }
                    } else {
                        colorType = PNG_COLOR_TYPE_PALETTE;
                        palette24 = static_cast<png_colorp>(Allocate(info->paletteCount * sizeof(png_color)));
                        for (int32_t index = 0; index < static_cast<int32_t>(info->paletteCount); ++index) {
                            palette24[index].red = info->palette[index][2];
                            palette24[index].green = info->palette[index][1];
                            palette24[index].blue = info->palette[index][0];
                        }
                    }
                }
                pngInfo->width = static_cast<png_uint_32>(info->width);
                pngInfo->height = static_cast<png_uint_32>(info->height);
                pngInfo->bit_depth = depth;
                pngInfo->color_type = colorType;
                if (colorType == PNG_COLOR_TYPE_PALETTE) {
                    pngInfo->valid |= PNG_INFO_PLTE;
                    pngInfo->palette = palette24;
                    pngInfo->num_palette = static_cast<uint16_t>(info->paletteCount);
                    if (static_cast<int32_t>(info->alphaBits) > 0) {
                        const uint32_t count = pngInfo->num_palette;
                        transparency = static_cast<uint8_t *>(Allocate(count * 4));
                        if (transparency != nullptr) {
                            for (uint32_t index = 0; index < count; ++index) transparency[index] = info->palette[index][3];
                            png_set_tRNS(png, pngInfo, transparency, static_cast<int>(count), nullptr);
                        }
                    }
                }
                if (info->dotsPerInch != 0.0f) {
                    const auto perMeter =
                        static_cast<png_uint_32>(_mm_cvttss_si32(_mm_set_ss(info->dotsPerInch / InchPerMeter())));
                    png_set_pHYs(png, pngInfo, perMeter, perMeter, PNG_RESOLUTION_METER);
                }
                png_write_info(png, pngInfo);
                if (pngInfo->bit_depth < kLibraryByteBits) png_set_packing(png);
                result = WriteRows(info, pngInfo, png, static_cast<const uint8_t *>(pixels), pitch);
                png_write_end(png, pngInfo);
                if (palette24 != nullptr) FreeMemory(palette24);
                if (transparency != nullptr) FreeMemory(transparency);
            }
            png_structp pngCell = png;
            png_infop infoCell = pngInfo;
            png_destroy_write_struct(&pngCell, &infoCell);
        }
    }
    ++instance->frameIndex;
    return result;
}

} // namespace png

} // namespace gimex
