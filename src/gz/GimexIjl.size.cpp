// Gimex's JPEG codec through Intel's IJL (row 3 of the codec table, lane MN): the DLL load (ijl15.dll, else ijl11.dll,
// else ijl10.dll), about, is, open, info, read, write and close. Read and write use the entry points the load leaves
// in the owned state cells declared in GimexFormats.h.
#include "gz/GimexFormats.h"

#include "game/import_slots.h"
#include "ifaces/cIGZFile.h"

#include <windows.h>

#include <cstddef>
#include <cstring>

namespace gimex {

namespace ijl {

namespace {

constexpr IatSlot kIatFreeLibrary = &ts2_rva_d9a120;
constexpr IatSlot kIatGetProcAddress = &ts2_rva_d9a124;
constexpr IatSlot kIatLoadLibraryA = &ts2_rva_d9a128;
using FreeLibraryFn = BOOL(WINAPI *)(HMODULE);
using GetProcAddressFn = FARPROC(WINAPI *)(HMODULE, const char *);
using LoadLibraryFn = HMODULE(WINAPI *)(const char *);

struct JpegCoreProperties;
using InitFn = int32_t(__stdcall *)(JpegCoreProperties *properties);
using ReadFn = int32_t(__stdcall *)(JpegCoreProperties *properties, int32_t mode);
using WritePropertiesFn = int32_t(__stdcall *)(JpegCoreProperties *properties, int32_t mode);
using FreeFn = int32_t(__stdcall *)(JpegCoreProperties *properties);

// Intel IJL's JPEG_CORE_PROPERTIES layout (0x4e68 bytes), with only the fields Gimex touches named.
struct JpegCoreProperties {
    uint8_t useJpeg[0x04];
    void *dibBytes;          // 0x04
    int32_t dibWidth;        // 0x08
    int32_t dibHeight;       // 0x0c
    uint32_t dibPadBytes;    // 0x10
    uint32_t dibChannels;    // 0x14
    uint32_t dibColor;       // 0x18
    uint8_t dibReserved[0x08];
    void *jpgBytes;          // 0x24
    int32_t jpgSizeBytes;    // 0x28
    int32_t jpgWidth;        // 0x2c
    int32_t jpgHeight;       // 0x30
    uint32_t jpgChannels;    // 0x34
    uint32_t jpgColor;       // 0x38
    uint32_t jpgSubsampling; // 0x3c
    uint8_t jpgReserved[0x08];
    uint32_t colorConversion; // 0x48
    uint8_t colorReserved[0x04];
    int32_t quality; // 0x50
    uint8_t libraryState[0x4e50 - 0x54];
    uint32_t exifPresent; // 0x4e50
    uint8_t exifHeaderReserved[0x02];
    uint8_t exifFlag; // 0x4e56
    uint8_t exifAlignReserved;
    uint16_t exifValue; // 0x4e58
    uint8_t commentAlignReserved[0x02];
    const char *comment;  // 0x4e5c
    uint16_t commentFlag; // 0x4e60
    uint8_t tailReserved[0x06];
};
static_assert(sizeof(JpegCoreProperties) == 0x4e68);
static_assert(offsetof(JpegCoreProperties, dibBytes) == 0x04);
static_assert(offsetof(JpegCoreProperties, dibWidth) == 0x08);
static_assert(offsetof(JpegCoreProperties, dibHeight) == 0x0c);
static_assert(offsetof(JpegCoreProperties, dibPadBytes) == 0x10);
static_assert(offsetof(JpegCoreProperties, dibChannels) == 0x14);
static_assert(offsetof(JpegCoreProperties, dibColor) == 0x18);
static_assert(offsetof(JpegCoreProperties, jpgBytes) == 0x24);
static_assert(offsetof(JpegCoreProperties, jpgSizeBytes) == 0x28);
static_assert(offsetof(JpegCoreProperties, jpgWidth) == 0x2c);
static_assert(offsetof(JpegCoreProperties, jpgHeight) == 0x30);
static_assert(offsetof(JpegCoreProperties, jpgChannels) == 0x34);
static_assert(offsetof(JpegCoreProperties, jpgColor) == 0x38);
static_assert(offsetof(JpegCoreProperties, jpgSubsampling) == 0x3c);
static_assert(offsetof(JpegCoreProperties, colorConversion) == 0x48);
static_assert(offsetof(JpegCoreProperties, quality) == 0x50);
static_assert(offsetof(JpegCoreProperties, exifPresent) == 0x4e50);
static_assert(offsetof(JpegCoreProperties, exifFlag) == 0x4e56);
static_assert(offsetof(JpegCoreProperties, exifValue) == 0x4e58);
static_assert(offsetof(JpegCoreProperties, comment) == 0x4e5c);
static_assert(offsetof(JpegCoreProperties, commentFlag) == 0x4e60);

inline void *&ModuleCell() { return ts2_rva_10e6948; }
inline void *&InitCell() { return ts2_rva_10e694c; }
inline void *&ReadCell() { return ts2_rva_10e6950; }
inline void *&WriteCell() { return ts2_rva_10e6954; }
inline void *&FreeCell() { return ts2_rva_10e6958; }
inline int32_t &LoadStateCell() { return ts2_rva_10e695c; }

inline InitFn InitProc() { return reinterpret_cast<InitFn>(InitCell()); }
inline ReadFn ReadProc() { return reinterpret_cast<ReadFn>(ReadCell()); }
inline WritePropertiesFn WriteProc() { return reinterpret_cast<WritePropertiesFn>(WriteCell()); }
inline FreeFn FreeProc() { return reinterpret_cast<FreeFn>(FreeCell()); }

constexpr uint32_t kFourcc = 0x494a5047; // "GPJI" in memory
constexpr uint32_t kInfoVersion = 0x159;
constexpr uint32_t kInstanceBytes = 0x18;
constexpr uint32_t kScoreMatch = 100;

// About: the descriptive words.
constexpr uint32_t kAboutFlags = 0xb317;     // the bits About sets; the load failing clears 0x317 and keeps the rest
constexpr uint32_t kAboutFlagsNoDll = 0xb000;
constexpr uint32_t kAboutDefaultQuality = 0x50;
constexpr uint32_t kAboutTag = 0x2e6a7067; // big-endian ".jpg" ("gpj." in little-endian memory; the original's immediate)

// The big-endian values a JPEG stream starts with (the SOI marker and an APP0 / APP1 / APP13 marker).
constexpr uint32_t kMarkerJfif = 0xffd8ffe0;
constexpr uint32_t kMarkerExif = 0xffd8ffe1;
constexpr uint32_t kMarkerPhotoshop = 0xffd8ffed;

constexpr uint32_t kReadParameters = 1;  // ijlRead: IJL_JBUFF_READPARAMS
constexpr uint32_t kReadWholeImage = 3;  // ijlRead: IJL_JBUFF_READWHOLEIMAGE
constexpr uint32_t kWriteWholeImage = 9; // ijlWrite: IJL_JBUFF_WRITEWHOLEIMAGE

// IJL's color codes.
constexpr uint32_t kColorRgb = 2;
constexpr uint32_t kColorYcbcr = 3;
constexpr uint32_t kColorGray = 4;
constexpr uint32_t kColorRgbaFpx = 5;
constexpr uint32_t kColorYcbcrAFpx = 6;
constexpr uint32_t kColorOther = 0xff;
constexpr uint32_t kSubsampling411 = 1;
constexpr uint32_t kSubsampling422 = 2;
constexpr int32_t kQualityForSharperChroma = 0x4b; // from this quality up the stream is 4:2:2, below it 4:1:1
constexpr int32_t kDefaultWriteQuality = 100;
constexpr int32_t kWriteOk = 100;
constexpr uint32_t kAlphaOpaque = 0xff000000;
constexpr uint32_t kRoundBias = 0x80;

// The write's output buffer: the pixels' size times 1.1 plus 1024, and a 12-byte label ("jpeg buffer") at its start.
constexpr float kOutputRatio = 1.1f;
constexpr float kOutputSlack = 1024.0f;
constexpr char kBufferLabel[12] = {'j', 'p', 'e', 'g', ' ', 'b', 'u', 'f', 'f', 'e', 'r', '\0'};

constexpr const char *kLibraryNames[] = {"ijl15.dll", "ijl11.dll", "ijl10.dll"};
constexpr const char kEmptyString[] = "";

} // namespace

// 0x87f790: unloads the DLL.
int32_t __cdecl Unload()
{
    int32_t result = 0;
    if (ModuleCell() != nullptr) {
        result = ImportSlot<FreeLibraryFn, kIatFreeLibrary>()(static_cast<HMODULE>(ModuleCell()));
        ModuleCell() = nullptr;
    }
    return result;
}

// 0x87f7a8: loads the DLL and the entry points unless it is loaded; 1 when it is (or already was), else 0.
int32_t __cdecl Load()
{
    if (ModuleCell() != nullptr) return 1;
    HMODULE module = nullptr;
    for (const char *name : kLibraryNames) {
        module = ImportSlot<LoadLibraryFn, kIatLoadLibraryA>()(name);
        ModuleCell() = module;
        if (module != nullptr) break;
    }
    if (module == nullptr) return 0;
    const GetProcAddressFn lookup = ImportSlot<GetProcAddressFn, kIatGetProcAddress>();
    InitCell() = reinterpret_cast<void *>(lookup(module, "ijlInit"));
    ReadCell() = reinterpret_cast<void *>(lookup(module, "ijlRead"));
    WriteCell() = reinterpret_cast<void *>(lookup(module, "ijlWrite"));
    FreeCell() = reinterpret_cast<void *>(lookup(module, "ijlFree"));
    // The write entry is optional.
    if (InitCell() != nullptr && ReadCell() != nullptr && FreeCell() != nullptr) return 1;
    Unload();
    return 0;
}

About *__stdcall NewAbout()
{
    About *about = static_cast<About *>(Allocate(sizeof(About)));
    if (about == nullptr) return nullptr;
    std::memset(about, 0, sizeof(About));
    about->fourcc = kFourcc;
    about->size = sizeof(About);
    about->version = kInfoVersion;
    about->flags = kAboutFlags;
    about->defaultQuality = kAboutDefaultQuality;
    about->tag = kAboutTag;
    std::strcpy(about->extensions[0], ".jpg");
    std::strcpy(about->extensions[1], ".ijpg");
    std::strcpy(about->extensions[2], ".ijl");
    std::strcpy(about->author, "FrANK G. Barchard");
    std::strcpy(about->revision, "1.19");
    std::strcpy(about->shortName, "ijl");
    std::strcpy(about->typeName, "iJPeg");
    std::strcpy(about->description, "Intel JPeg");
    int32_t &state = LoadStateCell();
    if (state == 0) {
        state = 1;
        if (Load() == 0) state = -1;
    }
    if (state < 0) about->flags = kAboutFlagsNoDll;
    return about;
}

int32_t __stdcall Probe(ifaces::cIGZFile *stream)
{
    uint32_t score = 0;
    StreamSeek(stream, 0, 0);
    uint8_t marker[4];
    if (StreamRead(stream, marker, 4) != 0) {
        const uint32_t value = ReadBigEndian(marker, 4);
        if (value == kMarkerJfif || value == kMarkerExif || value == kMarkerPhotoshop) {
            if (Load() != 0) score = kScoreMatch;
        }
    }
    return static_cast<int32_t>(score);
}

int32_t __stdcall Open(Instance **out, ifaces::cIGZFile *stream, const char *, int32_t)
{
    Instance *instance = static_cast<Instance *>(Allocate(kInstanceBytes));
    if (instance == nullptr) return 0;
    const uint32_t length = static_cast<uint32_t>(StreamLength(stream));
    StreamSeek(stream, 0, 0);
    instance->frameIndex = 0;
    instance->codecData = nullptr;
    instance->frameCount = 1;
    instance->fourcc = kFourcc;
    instance->size = kInstanceBytes;
    instance->stream = stream;
    // ORIGINAL-BUG: a failed allocation or read leaves the instance allocated (nothing frees it); ours does the same.
    void *const bytes = Allocate(length);
    instance->codecData = bytes;
    if (bytes == nullptr) return 0;
    if (StreamRead(stream, bytes, static_cast<int32_t>(length)) == 0) {
        FreeMemory(bytes);
        return 0;
    }
    *out = instance;
    if (Load() != 0) return 1;
    Unload();
    return 0;
}

Info *__stdcall GetInfo(Instance *instance, int32_t)
{
    alignas(8) JpegCoreProperties properties;
    std::memset(&properties, 0, sizeof(properties));
    int32_t width = 0;
    int32_t height = 0;
    int32_t channels = 0;
    int32_t quality = 0;
    int32_t exifValue = 0;
    const char *comment = kEmptyString;
    bool read = false;
    Info *info = nullptr;
    if (InitProc()(&properties) != 0) return nullptr;
    properties.jpgBytes = instance->codecData;
    properties.jpgSizeBytes = static_cast<int32_t>(StreamLength(instance->stream));
    if (ReadProc()(&properties, kReadParameters) == 0) {
        width = properties.jpgWidth;
        height = properties.jpgHeight;
        quality = properties.quality;
        channels = static_cast<int32_t>(properties.jpgChannels);
        if (properties.exifPresent != 0 && properties.exifFlag != 0) exifValue = properties.exifValue;
        if (properties.commentFlag != 0) comment = properties.comment;
        read = true;
    }
    if (FreeProc()(&properties) != 0) return nullptr;
    if (!read) return nullptr;
    info = static_cast<Info *>(Allocate(kWriteInfoSize));
    if (info == nullptr) return nullptr;
    std::memset(info, 0, kWriteInfoSize);
    info->signature = kFourcc;
    info->size = kWriteInfoSize;
    info->version = kInfoVersion;
    info->width = width;
    info->height = height;
    info->bitsPerPixel = 0x20;
    info->sourceBits = 0x18;
    info->variant = static_cast<uint32_t>(channels);
    info->jpegFlag = 1;
    info->quality = static_cast<uint32_t>(quality);
    info->redBits = 8;
    info->greenBits = 8;
    info->blueBits = 8;
    info->dotsPerInch = static_cast<float>(exifValue);
    std::strcpy(info->comment, comment);
    return info;
}

int32_t __stdcall ReadFrame(Instance *instance, Info *info, void *pixels, int32_t pitch)
{
    alignas(8) JpegCoreProperties properties;
    std::memset(&properties, 0, sizeof(properties));
    if (InitProc()(&properties) != 0) return 0;
    properties.jpgBytes = instance->codecData;
    properties.jpgSizeBytes = static_cast<int32_t>(StreamLength(instance->stream));
    int32_t result = 0;
    if (ReadProc()(&properties, kReadParameters) == 0) {
        // The pixels are read into the caller's buffer as 3 channels (the stream's gray, YCbCr), 4 or the stream's own.
        uint32_t channels = properties.jpgChannels;
        uint32_t jpgColor = kColorOther;
        uint32_t dibColor = kColorOther;
        if (channels == 1) {
            jpgColor = kColorGray;
            dibColor = kColorRgb;
            channels = 3;
        } else if (channels == 3) {
            jpgColor = kColorYcbcr;
            dibColor = kColorRgb;
        } else if (channels == 4) {
            jpgColor = kColorYcbcrAFpx;
            dibColor = kColorRgbaFpx;
        }
        properties.dibBytes = pixels;
        properties.dibWidth = info->width;
        properties.dibHeight = info->height;
        properties.dibChannels = channels;
        properties.dibColor = dibColor;
        properties.jpgColor = jpgColor;
        properties.dibPadBytes = static_cast<uint32_t>(pitch) - static_cast<uint32_t>(info->width) * channels;
        ReadProc()(&properties, kReadWholeImage);
        uint8_t *row = static_cast<uint8_t *>(pixels);
        if (properties.dibChannels == 4) {
            // RGBA from the library: premultiplied, the red and blue bytes swapped, opaque alpha.
            for (int32_t y = 0; y < info->height; ++y) {
                uint8_t *pixel = row;
                for (int32_t x = 0; x < info->width; ++x) {
                    const uint32_t alpha = pixel[3];
                    const uint8_t red = pixel[2];
                    pixel[3] = 0xff;
                    pixel[2] = static_cast<uint8_t>((pixel[0] * alpha + kRoundBias) >> 8);
                    pixel[1] = static_cast<uint8_t>((pixel[1] * alpha + kRoundBias) >> 8);
                    pixel[0] = static_cast<uint8_t>((red * alpha + kRoundBias) >> 8);
                    pixel += 4;
                }
                row += pitch;
            }
        } else {
            // 3 bytes per pixel to 4, from the row's end so the expansion is in place.
            for (int32_t y = 0; y < info->height; ++y) {
                const uint8_t *source = row + info->width * 3 - 3;
                uint8_t *target = row + (info->width - 1) * 4;
                for (int32_t x = 0; x < info->width; ++x) {
                    uint32_t value;
                    std::memcpy(&value, source, sizeof(value));
                    value |= kAlphaOpaque;
                    std::memcpy(target, &value, sizeof(value));
                    source -= 3;
                    target -= 4;
                }
                row += pitch;
            }
        }
        result = kScoreMatch;
    }
    if (FreeProc()(&properties) != 0) result = 0;
    return result;
}

int32_t __stdcall WriteFrame(Instance *instance, const Info *info, const void *pixels, int32_t pitch)
{
    const int32_t quality = info->jpegFlag != 0 ? static_cast<int32_t>(info->quality) : kDefaultWriteQuality;
    if (info->bitsPerPixel <= 8) return 0;
    if (Load() == 0) return jpeg::WriteFrame(instance, info, pixels, pitch);
    int32_t result = 0;
    // The pixels as 3 bytes each (the fourth dropped), for the library.
    const int32_t pixelBytes = static_cast<int32_t>(static_cast<uint32_t>(info->width) * static_cast<uint32_t>(info->height) * 3);
    uint8_t *const rgb = static_cast<uint8_t *>(Allocate(static_cast<uint32_t>(pixelBytes)));
    if (rgb != nullptr) {
        uint8_t *cursor = rgb;
        const uint8_t *row = static_cast<const uint8_t *>(pixels);
        for (int32_t y = 0; y < info->height; ++y) {
            const uint8_t *source = row;
            for (int32_t x = 0; x < info->width; ++x) {
                cursor[0] = source[0];
                cursor[1] = source[1];
                cursor[2] = source[2];
                source += 4;
                cursor += 3;
            }
            row += pitch;
        }
        const int32_t outputBytes = static_cast<int32_t>(static_cast<float>(pixelBytes) * kOutputRatio + kOutputSlack);
        uint8_t *const output = static_cast<uint8_t *>(Allocate(static_cast<uint32_t>(outputBytes)));
        if (output != nullptr) {
            std::memcpy(output, kBufferLabel, sizeof(kBufferLabel));
            alignas(8) JpegCoreProperties properties;
            std::memset(&properties, 0, sizeof(properties));
            if (InitProc()(&properties) == 0) {
                properties.dibBytes = rgb;
                properties.dibWidth = info->width;
                properties.dibHeight = info->height;
                properties.dibPadBytes = 0;
                properties.dibChannels = 3;
                properties.dibColor = kColorRgb;
                properties.jpgBytes = output;
                properties.jpgSizeBytes = outputBytes;
                properties.jpgWidth = info->width;
                properties.jpgHeight = info->height;
                properties.jpgChannels = 3;
                properties.jpgColor = kColorYcbcr;
                properties.jpgSubsampling =
                    static_cast<int32_t>(info->quality) >= kQualityForSharperChroma ? kSubsampling422 : kSubsampling411;
                properties.colorConversion = 1;
                properties.quality = quality;
                // ORIGINAL-BUG: WriteProc() is called without a null check even though Load() treats write as optional, matching original.
                if (WriteProc()(&properties, kWriteWholeImage) == 0) {
                    const int32_t size = properties.jpgSizeBytes;
                    if (StreamWrite(instance->stream, output, size) != 0) result = kWriteOk;
                }
                if (FreeProc()(&properties) != 0) result = 0;
            }
        }
        FreeMemory(output);
    }
    FreeMemory(rgb);
    return result;
}

int32_t __stdcall Close(Instance *instance)
{
    uint32_t result = 0;
    if (instance != nullptr) {
        if (void *const codecData = instance->codecData) FreeMemory(codecData);
        result = static_cast<uint8_t>(FreeMemory(instance));
    }
    Unload();
    return static_cast<int32_t>(result);
}

} // namespace ijl

} // namespace gimex
