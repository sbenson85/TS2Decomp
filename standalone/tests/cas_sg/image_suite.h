#pragma once
// golden_cas_sg: the image codecs and the pixel conversions, on images made here.
//
// A codec test writes an image with the engine's Gimex writer into memory and reads it back with the engine's reader,
// as the game does with its files. Pixels of 32 bits are written 0xAARRGGBB (the bytes B, G, R, A in memory).
#include "cas_sg/engine.h"

#include "gz/DxtBlocks.h"
#include "gz/GZConvertPixels.h"
#include "gz/Gimex.h"
#include "gz/MipKernels.h"
#include "gz/PixelFormatConverter.h"
#include "gz/cGZGimexReader.h"
#include "gz/cIGZFile.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace golden::images {

constexpr uint32_t kFsh = 1, kPng = 4, kBmp = 5, kTga = 6; // rows of the codec table

// A file in memory that is open for reading and writing.
class MemoryFile final : public ::cIGZFile {
public:
    std::vector<uint8_t> mBytes;
    uint32_t mPosition = 0;
    uint32_t mRefCount = 1;

    ifaces::cIGZFile *AsStream() { return reinterpret_cast<ifaces::cIGZFile *>(static_cast<::cIGZFile *>(this)); }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override { return --mRefCount; }

    bool Open(uint32_t, uint32_t, uint32_t) override { return true; }
    bool IsOpen() const override { return true; }
    bool Close() override { return true; }
    int32_t Position() const override { return static_cast<int32_t>(mPosition); }
    uint32_t Length() override { return static_cast<uint32_t>(mBytes.size()); }
    bool SetLength(uint32_t length) override { return mBytes.resize(length), true; }
    int32_t SeekToBegin() override { return SeekToPosition(0); }
    int32_t SeekToEnd() override { return SeekToPosition(static_cast<int32_t>(mBytes.size())); }
    int32_t SeekToRelativePosition(int32_t offset) override { return SeekToPosition(Position() + offset); }
    int32_t SeekToPosition(int32_t position) override
    {
        mPosition = static_cast<uint32_t>(position < 0 ? 0 : position);
        return Position();
    }
    int32_t Seek(int32_t offset, uint32_t origin) override
    {
        const int32_t from = origin == 0 ? 0 : origin == 1 ? Position() : static_cast<int32_t>(mBytes.size());
        return SeekToPosition(from + offset);
    }
    bool Read(void *dst, uint32_t length) override
    {
        const uint32_t wanted = length;
        return ReadWithCount(dst, length) && length == wanted;
    }
    bool ReadWithCount(void *dst, uint32_t &length) override
    {
        const uint32_t size = static_cast<uint32_t>(mBytes.size());
        length = mPosition >= size ? 0 : length < size - mPosition ? length : size - mPosition;
        if (length != 0) std::memcpy(dst, mBytes.data() + mPosition, length);
        mPosition += length;
        return true;
    }
    bool Write(const void *src, uint32_t length) override { return WriteWithCount(src, length); }
    bool WriteWithCount(const void *src, uint32_t &length) override
    {
        if (mBytes.size() < mPosition + length) mBytes.resize(mPosition + length);
        if (length != 0) std::memcpy(mBytes.data() + mPosition, src, length);
        mPosition += length;
        return true;
    }
    bool Flush() override { return true; }
    bool SysFlush() override { return true; }
    bool Remove() override { return false; }
    bool Rename(const cIGZString &) override { return false; }
    bool Exists() override { return true; }
    bool Copy(const cIGZString &, uint8_t) override { return false; }
    bool Copy(const ::cIGZFile *, uint8_t) override { return false; }
    void GetPath(cIGZString &) const override {}
    const cIGZString *GetPath() const override { return nullptr; }
    const char *GetPathCStr() const override { return ""; }
    void SetPath(const cIGZString &) override {}
    void SetPath(const char *) override {}
    bool GetOpenModes(uint32_t *access, uint32_t *creation, uint32_t *sharing) const override
    {
        if (access) *access = 3; // read and write
        if (creation) *creation = 0;
        if (sharing) *sharing = 0;
        return true;
    }
    uintptr_t GetBuffering(int32_t *, int32_t *) const override { return 0; }
    bool SetBuffering(int32_t, int32_t) override { return true; }
};

struct ReleaseObject {
    template <class T> void operator()(T *object) const { object->Release(); }
};
template <class T> std::unique_ptr<T, ReleaseObject> Make()
{
    T *object = new T;
    object->AddRef();
    return std::unique_ptr<T, ReleaseObject>(object);
}

// A frame's description with room for the fields the shape codec keeps behind gimex::Info.
struct FrameInfo : gimex::Info {
    uint32_t behind[4];
};

FrameInfo Describe(int32_t width, int32_t height, int32_t bitsPerPixel, int32_t sourceBits)
{
    FrameInfo info{};
    info.size = gimex::kWriteInfoSize;
    info.version = gimex::kWriteInfoVersion;
    info.width = width;
    info.height = height;
    info.bitsPerPixel = bitsPerPixel;
    info.sourceBits = sourceBits;
    info.quality = 100;
    info.imageBytes = static_cast<uint32_t>(width * height * bitsPerPixel / 8);
    return info;
}

FrameInfo DescribeColour(int32_t width, int32_t height, int32_t sourceBits, std::array<uint32_t, 4> channelBits)
{
    FrameInfo info = Describe(width, height, 32, sourceBits);
    info.alphaBits = channelBits[0];
    info.redBits = channelBits[1];
    info.greenBits = channelBits[2];
    info.blueBits = channelBits[3];
    return info;
}
FrameInfo Describe8888(int32_t width, int32_t height) { return DescribeColour(width, height, 32, {8, 8, 8, 8}); }
FrameInfo Describe888(int32_t width, int32_t height) { return DescribeColour(width, height, 24, {0, 8, 8, 8}); }

FrameInfo DescribePalette(int32_t width, int32_t height, int32_t sourceBits, const std::vector<uint32_t> &palette)
{
    FrameInfo info = Describe(width, height, 8, sourceBits);
    info.redBits = info.greenBits = info.blueBits = 8;
    info.paletteCount = static_cast<uint32_t>(palette.size());
    std::memcpy(info.palette, palette.data(), palette.size() * 4);
    return info;
}

uint32_t PaletteEntry(const gimex::Info &info, uint32_t index)
{
    uint32_t colour;
    std::memcpy(&colour, info.palette[index], 4);
    return colour;
}

// The images. Every pixel differs from its neighbours, so a shifted, flipped or swapped row or channel shows.
using Pixels = std::vector<uint32_t>;
using Indices = std::vector<uint8_t>;

Pixels Checkerboard(int32_t width, int32_t height, uint32_t even, uint32_t odd)
{
    Pixels pixels;
    for (int32_t y = 0; y < height; ++y)
        for (int32_t x = 0; x < width; ++x) pixels.push_back((x + y) % 2 == 0 ? even : odd);
    return pixels;
}
// Red grows to the right, green downwards, blue is a mix.
Pixels Gradient(int32_t width, int32_t height)
{
    Pixels pixels;
    for (int32_t y = 0; y < height; ++y) {
        for (int32_t x = 0; x < width; ++x) {
            const uint32_t red = x * 255 / (width - 1), green = y * 255 / (height - 1), blue = (x * 7 + y * 13) & 0xff;
            pixels.push_back(0xff000000 | red << 16 | green << 8 | blue);
        }
    }
    return pixels;
}
// The gradient with an alpha that falls from opaque through soft values to nothing.
Pixels AlphaEdge(int32_t width, int32_t height)
{
    static constexpr uint32_t kAlpha[] = {0xff, 0xff, 0xc0, 0x80, 0x40, 0x01, 0x00};
    Pixels pixels = Gradient(width, height);
    for (int32_t y = 0; y < height; ++y)
        for (int32_t x = 0; x < width; ++x) {
            uint32_t &pixel = pixels[y * width + x];
            pixel = (pixel & 0xffffff) | kAlpha[(x + y) % 7] << 24;
        }
    return pixels;
}
Indices IndexRamp(int32_t width, int32_t height, uint32_t colours)
{
    Indices indices;
    for (int32_t y = 0; y < height; ++y)
        for (int32_t x = 0; x < width; ++x) indices.push_back(static_cast<uint8_t>((x + y * 3) % colours));
    return indices;
}
// Runs of different lengths, for the run-length coders.
Indices IndexRuns(int32_t width, int32_t height, uint32_t colours)
{
    Indices indices;
    for (int32_t y = 0; y < height; ++y)
        for (int32_t x = 0; x < width; ++x) indices.push_back(static_cast<uint8_t>((x < 9 ? 0 : x) + y) % colours);
    return indices;
}
std::vector<uint32_t> ColourPalette(uint32_t count)
{
    std::vector<uint32_t> palette;
    for (uint32_t i = 0; i < count; ++i)
        palette.push_back(0xff000000 | (i * 37 & 0xff) << 16 | (255 - i) << 8 | (i * 5 & 0xff));
    return palette;
}

// What the reader found in a file.
struct Frame {
    bool read = false;
    gimex::Info info{};
    Pixels pixels;   // a 32-bit frame
    Indices indices; // an 8-bit one
};
struct File {
    int32_t format = 0; // the row that recognised the file
    int32_t frameCount = 0;
    std::vector<Frame> frames;
};

struct SourceFrame {
    FrameInfo info;
    const void *pixels;
};

bool WriteFile(MemoryFile &file, uint32_t format, std::vector<SourceFrame> frames)
{
    const auto writer = Make<cGZGimexWriter>();
    if (!writer->SetStream(file.AsStream())) return false;
    if (writer->Open(format, static_cast<int32_t>(frames.size())) == 0) return false;
    bool good = true;
    for (SourceFrame &frame : frames) {
        // The writer finds the codec's own signature in the description.
        frame.info.signature = gimex::kWriteInfoVersion;
        const int32_t pitch = frame.info.width * frame.info.bitsPerPixel / 8;
        good = writer->Write(&frame.info, frame.pixels, pitch) && good;
    }
    return writer->Close() && good;
}

File ReadFile(MemoryFile &file, uint32_t format = gimex::kProbe)
{
    File found;
    file.SeekToBegin();
    const auto reader = Make<cGZGimexReader>();
    if (!reader->SetStream(file.AsStream())) return found;
    if (!reader->Open(format, &found.frameCount)) return found;
    found.format = reader->mFormat;
    for (int32_t i = 0; i < found.frameCount; ++i) {
        Frame &frame = found.frames.emplace_back();
        gimex::Info *info = reader->GetInfo(i);
        if (!info) continue;
        frame.info = *info;
        const size_t count = static_cast<size_t>(info->width) * info->height;
        if (info->bitsPerPixel == 32) {
            frame.pixels.resize(count);
            frame.read = reader->Read(info, frame.pixels.data(), info->width * 4);
        } else {
            frame.indices.resize(count);
            frame.read = reader->Read(info, frame.indices.data(), info->width);
        }
        reader->FreeInfo(info);
    }
    reader->Close();
    return found;
}


// Every pixel; the first that differs is named.
template <class T> void SamePixels(Test &t, const std::string &what, const std::vector<T> &actual,
                                   const std::vector<T> &expected, int32_t width)
{
    if (!t.Equal(what + ": pixel count", actual.size(), expected.size())) return;
    const auto [a, e] = std::mismatch(actual.begin(), actual.end(), expected.begin());
    if (a == actual.end()) {
        t.True(what + ": every pixel", true);
        return;
    }
    const size_t at = a - actual.begin();
    t.Equal(what + ": pixel " + std::to_string(at % width) + "," + std::to_string(at / width), Word(*a), Word(*e));
}

// Writes one frame, reads the file back by looking at its content and compares the size. The frame comes back.
Frame RoundTrip(Test &t, const std::string &what, uint32_t format, const FrameInfo &info, const void *pixels,
                MemoryFile *keep = nullptr)
{
    MemoryFile own;
    MemoryFile &file = keep ? *keep : own;
    if (!t.True(what + ": written", WriteFile(file, format, {{info, pixels}}))) return {};
    const File found = ReadFile(file);
    t.Equal(what + ": the format that recognises it", found.format, format);
    if (!t.Equal(what + ": frames", found.frames.size(), 1u)) return {};
    const Frame &frame = found.frames[0];
    t.True(what + ": read", frame.read);
    t.Equal(what + ": width", frame.info.width, info.width);
    t.Equal(what + ": height", frame.info.height, info.height);
    t.Equal(what + ": bits per pixel", frame.info.bitsPerPixel, info.bitsPerPixel);
    t.Equal(what + ": the file is let go", file.mRefCount, 1u);
    return frame;
}

void SamePalette(Test &t, const std::string &what, const gimex::Info &info, const std::vector<uint32_t> &palette)
{
    t.Equal(what + ": palette size", info.paletteCount, palette.size());
    for (uint32_t i = 0; i < palette.size(); ++i)
        if (!t.Equal(what + ": colour " + std::to_string(i), Word(PaletteEntry(info, i)), Word(palette[i]))) return;
}

// ---- the codecs ----

void Png(Test &t)
{
    const Pixels edge = AlphaEdge(13, 7);
    MemoryFile file;
    const Frame withAlpha = RoundTrip(t, "alpha", kPng, Describe8888(13, 7), edge.data(), &file);
    SamePixels(t, "alpha", withAlpha.pixels, edge, 13);
    t.Equal("alpha: alpha bits", withAlpha.info.alphaBits, 8u);
    const uint8_t header[] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, 'I',
                              'H',  'D', 'R', 0,   0,    0,    13,   0,    0, 0, 7, 8,  6};
    t.True("alpha: signature and header (13 x 7, 8 bits, colour type 6)",
           file.mBytes.size() > sizeof header && std::memcmp(file.mBytes.data(), header, sizeof header) == 0);

    const Pixels board = Checkerboard(9, 5, 0xffffffff, 0xff102030);
    const Frame opaque = RoundTrip(t, "opaque", kPng, Describe888(9, 5), board.data());
    SamePixels(t, "opaque", opaque.pixels, board, 9);
    t.Equal("opaque: alpha bits", opaque.info.alphaBits, 0u);
}

void PngPalette(Test &t)
{
    for (const int32_t bits : {1, 2, 4, 8}) {
        const std::string what = std::to_string(bits) + " bits";
        const uint32_t colours = 1u << bits;
        const std::vector<uint32_t> palette = ColourPalette(colours);
        const Indices indices = IndexRamp(11, 6, colours);
        const Frame frame = RoundTrip(t, what, kPng, DescribePalette(11, 6, bits, palette), indices.data());
        SamePixels(t, what, frame.indices, indices, 11);
        SamePalette(t, what, frame.info, palette);
    }

    std::vector<uint32_t> palette = ColourPalette(4);
    palette[1] = 0x00102030;
    palette[2] = 0x80405060;
    FrameInfo info = DescribePalette(8, 4, 8, palette);
    info.alphaBits = 8;
    const Indices indices = IndexRamp(8, 4, 4);
    const Frame frame = RoundTrip(t, "transparent colours", kPng, info, indices.data());
    SamePixels(t, "transparent colours", frame.indices, indices, 8);
    SamePalette(t, "transparent colours", frame.info, palette);
}

void Bmp(Test &t)
{
    // 7 pixels of 3 bytes: each row needs 3 bytes of padding.
    const Pixels gradient = Gradient(7, 5);
    MemoryFile file;
    const Frame colour = RoundTrip(t, "24 bits", kBmp, Describe888(7, 5), gradient.data(), &file);
    SamePixels(t, "24 bits", colour.pixels, gradient, 7);
    t.Equal("24 bits: file size", file.mBytes.size(), 14u + 40u + 5u * 24u);
    t.True("24 bits: starts with BM", file.mBytes.size() > 2 && file.mBytes[0] == 'B' && file.mBytes[1] == 'M');

    const Pixels edge = AlphaEdge(7, 5);
    FrameInfo version4 = Describe8888(7, 5);
    version4.variant = 2;
    const Frame alpha = RoundTrip(t, "version 4 header", kBmp, version4, edge.data());
    SamePixels(t, "version 4 header", alpha.pixels, edge, 7);
    t.Equal("version 4 header: read as such", alpha.info.variant, 2u);
}

void BmpPalette(Test &t)
{
    const std::vector<uint32_t> palette = ColourPalette(256);
    const Indices indices = IndexRamp(15, 9, 256);
    const Frame plain = RoundTrip(t, "plain", kBmp, DescribePalette(15, 9, 8, palette), indices.data());
    SamePixels(t, "plain", plain.indices, indices, 15);
    SamePalette(t, "plain", plain.info, palette);

    const Indices runs = IndexRuns(40, 6, 256);
    MemoryFile rawFile, codedFile;
    FrameInfo info = DescribePalette(40, 6, 8, palette);
    RoundTrip(t, "raw runs", kBmp, info, runs.data(), &rawFile);
    info.jpegFlag = 1;
    const Frame coded = RoundTrip(t, "run lengths", kBmp, info, runs.data(), &codedFile);
    SamePixels(t, "run lengths", coded.indices, runs, 40);
    t.Equal("run lengths: read as such", coded.info.jpegFlag != 0, true);
    t.True("run lengths: another file", rawFile.mBytes != codedFile.mBytes);
}

void Tga(Test &t)
{
    const Pixels edge = AlphaEdge(10, 6), gradient = Gradient(10, 6);
    MemoryFile file;
    const Frame alpha = RoundTrip(t, "32 bits", kTga, Describe8888(10, 6), edge.data(), &file);
    SamePixels(t, "32 bits", alpha.pixels, edge, 10);
    t.Equal("32 bits: image type (true colour)", file.mBytes.size() > 17 ? file.mBytes[2] : 0, 2);
    t.Equal("32 bits: bits in the header", file.mBytes.size() > 17 ? file.mBytes[16] : 0, 32);
    const Frame colour = RoundTrip(t, "24 bits", kTga, Describe888(10, 6), gradient.data());
    SamePixels(t, "24 bits", colour.pixels, gradient, 10);

    const Pixels flat = Checkerboard(32, 8, 0xff336699, 0xff336699);
    FrameInfo info = Describe888(32, 8);
    info.jpegFlag = 1;
    MemoryFile coded;
    const Frame runs = RoundTrip(t, "run lengths", kTga, info, flat.data(), &coded);
    SamePixels(t, "run lengths", runs.pixels, flat, 32);
    t.Equal("run lengths: image type", coded.mBytes.size() > 17 ? coded.mBytes[2] : 0, 10);
    t.True("run lengths: smaller than the pixels", coded.mBytes.size() < 32 * 8 * 3);
}

void TgaPaletteAndHighColour(Test &t)
{
    const std::vector<uint32_t> palette = ColourPalette(256);
    const Indices indices = IndexRamp(14, 5, 256);
    const Frame mapped = RoundTrip(t, "colour map", kTga, DescribePalette(14, 5, 8, palette), indices.data());
    SamePixels(t, "colour map", mapped.indices, indices, 14);
    SamePalette(t, "colour map", mapped.info, palette);

    // 5 bits a channel: the low three bits are lost, and v comes back as 255 v / 31, rounded down.
    const Pixels source = {0xffff0000, 0xff00ff00, 0xff0000ff, 0xff848484, 0xff102030, 0xffffffff};
    const Pixels expected = {0xffff0000, 0xff00ff00, 0xff0000ff, 0xff838383, 0xff102031, 0xffffffff};
    const Frame high = RoundTrip(t, "15 bits", kTga, DescribeColour(3, 2, 16, {0, 5, 5, 5}), source.data());
    SamePixels(t, "15 bits", high.pixels, expected, 3);
}

void Fsh(Test &t)
{
    const Pixels edge = AlphaEdge(16, 8), gradient = Gradient(16, 8);
    const Frame alpha = RoundTrip(t, "32 bits", kFsh, Describe8888(16, 8), edge.data());
    SamePixels(t, "32 bits", alpha.pixels, edge, 16);
    const Frame colour = RoundTrip(t, "24 bits", kFsh, Describe888(16, 8), gradient.data());
    SamePixels(t, "24 bits", colour.pixels, gradient, 16);

    const std::vector<uint32_t> palette = ColourPalette(256);
    const Indices indices = IndexRamp(16, 8, 256);
    const Frame mapped = RoundTrip(t, "palette", kFsh, DescribePalette(16, 8, 8, palette), indices.data());
    SamePixels(t, "palette", mapped.indices, indices, 16);
    SamePalette(t, "palette", mapped.info, palette);

    // RefPack, kept because it is smaller.
    const Pixels board = Checkerboard(64, 32, 0xff112233, 0x80445566);
    FrameInfo info = Describe8888(64, 32);
    info.jpegFlag = 2;
    MemoryFile packedFile;
    const Frame packed = RoundTrip(t, "packed", kFsh, info, board.data(), &packedFile);
    SamePixels(t, "packed", packed.pixels, board, 64);
    t.True("packed: a quarter of the pixels at most", packedFile.mBytes.size() < 64 * 32);
}

void FshFrames(Test &t)
{
    const Pixels first = Gradient(8, 4), second = Checkerboard(4, 4, 0xffff0000, 0xff0000ff), third = AlphaEdge(4, 8);
    FrameInfo infos[] = {Describe8888(8, 4), Describe8888(4, 4), Describe8888(4, 8)};
    const char *const names[] = {"aaaa", "bbbb", "cccc"};
    for (int i = 0; i < 3; ++i) std::memcpy(infos[i].name, names[i], 5);
    MemoryFile file;
    t.True("written",
           WriteFile(file, kFsh, {{infos[0], first.data()}, {infos[1], second.data()}, {infos[2], third.data()}}));
    const File found = ReadFile(file);
    if (!t.Equal("frames", found.frames.size(), 3u)) return;
    const Pixels *const expected[] = {&first, &second, &third};
    for (int i = 0; i < 3; ++i) {
        const std::string what = "frame " + std::to_string(i);
        t.Equal(what + ": name", std::string(found.frames[i].info.name), names[i]);
        t.Equal(what + ": width", found.frames[i].info.width, infos[i].width);
        SamePixels(t, what, found.frames[i].pixels, *expected[i], infos[i].width);
    }
}

void FshHighColour(Test &t)
{
    const Pixels source = {0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffffff,
                           0xff000000, 0xff848484, 0xff102030, 0xff777777};
    // 5, 6, 5: green keeps six bits.
    const Pixels as565 = {0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffffff,
                          0xff000000, 0xff848684, 0xff102031, 0xff737573};
    const Frame high = RoundTrip(t, "565", kFsh, DescribeColour(4, 2, 16, {0, 5, 6, 5}), source.data());
    SamePixels(t, "565", high.pixels, as565, 4);

    const Pixels soft = {0xffff0000, 0x8800ff00, 0x000000ff, 0x77ffffff,
                         0x11000000, 0xff888888, 0xff112233, 0x44777777};
    const Frame fours = RoundTrip(t, "4444", kFsh, DescribeColour(4, 2, 16, {4, 4, 4, 4}), soft.data());
    SamePixels(t, "4444", fours.pixels, soft, 4);
}

void FshBlocks(Test &t)
{
    // One colour a block: the block codes hold it exactly.
    static constexpr uint32_t kColours[] = {0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffffff};
    Pixels blocks;
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) blocks.push_back(kColours[x / 4 + y / 4 * 2]);
    FrameInfo info = Describe888(8, 8);
    info.jpegFlag = 3;
    MemoryFile file;
    const Frame colour = RoundTrip(t, "DXT1", kFsh, info, blocks.data(), &file);
    SamePixels(t, "DXT1", colour.pixels, blocks, 8);
    t.True("DXT1: smaller than the pixels", file.mBytes.size() < 8 * 8 * 3);

    // Four bits of alpha a pixel.
    Pixels soft = blocks;
    for (size_t i = 0; i < soft.size(); ++i)
        soft[i] = (soft[i] & 0xffffff) | static_cast<uint32_t>(i % 16 * 0x11) << 24;
    FrameInfo softInfo = DescribeColour(8, 8, 32, {4, 8, 8, 8});
    softInfo.jpegFlag = 3;
    const Frame alpha = RoundTrip(t, "DXT3", kFsh, softInfo, soft.data());
    SamePixels(t, "DXT3", alpha.pixels, soft, 8);
}

// The format's row is found from the content alone, and asked for another format a file does not open as that one.
void Recognition(Test &t)
{
    const Pixels gradient = Gradient(8, 8);
    for (const uint32_t format : {kFsh, kPng, kBmp}) {
        MemoryFile file;
        t.True("written", WriteFile(file, format, {{Describe888(8, 8), gradient.data()}}));
        for (const uint32_t row : {kFsh, kPng, kBmp}) {
            file.SeekToBegin();
            const bool recognised = gimex::Codecs()[row].is(file.AsStream()) > 0;
            t.Equal("row " + std::to_string(row) + " on a file of row " + std::to_string(format), recognised,
                    row == format);
        }
    }
    MemoryFile noImage;
    noImage.mBytes.assign(256, 0xff);
    const File found = ReadFile(noImage);
    t.Equal("bytes that are no image: frames", found.frames.size(), 0u);

    int32_t slot = -1;
    t.Equal("extension .png", gimex::FindFormatByExtension(".png", &slot), kPng);
    t.Equal("extension BMP", gimex::FindFormatByExtension("BMP", &slot), kBmp);
    t.Equal("extension .tga", gimex::FindFormatByExtension(".tga", &slot), kTga);
    t.Equal("extension .fsh", gimex::FindFormatByExtension(".fsh", &slot), kFsh);
    t.Equal("extension .txt", gimex::FindFormatByExtension(".txt", &slot), 0);
}

// ---- pixel conversions ----

constexpr uint32_t k1555Opaque = 4, k565 = 5, k1555 = 6, k4444 = 7, k888 = 8, k8888 = 9;

template <class To, class From> std::vector<To> Converted(Test &t, uint32_t to, uint32_t from,
                                                          const std::vector<From> &source,
                                                          const uint32_t *key = nullptr, To before = {})
{
    std::vector<To> target(source.size(), before);
    const int32_t width = static_cast<int32_t>(source.size());
    t.True("format " + std::to_string(from) + " to " + std::to_string(to),
           GZConvertPixels(reinterpret_cast<uint8_t *>(target.data()), width * sizeof(To), to,
                           reinterpret_cast<const uint8_t *>(source.data()), width * sizeof(From), from, width, 1,
                           key));
    return target;
}

void ConvertPixels(Test &t)
{
    using Short = std::vector<uint16_t>;
    SamePixels(t, "565 to 8888", Converted<uint32_t>(t, k8888, k565, Short{0xf800, 0x07e0, 0x001f, 0x8410}),
               Pixels{0xffff0000, 0xff00ff00, 0xff0000ff, 0xff848284}, 4);
    SamePixels(t, "1555 to 8888", Converted<uint32_t>(t, k8888, k1555, Short{0x7c00, 0xfc00, 0x83e0, 0x4210}),
               Pixels{0x00ff0000, 0xffff0000, 0xff00ff00, 0x00848484}, 4);
    SamePixels(t, "1555 without its alpha to 8888", Converted<uint32_t>(t, k8888, k1555Opaque, Short{0x7c00, 0xfc00}),
               Pixels{0xffff0000, 0xffff0000}, 2);
    SamePixels(t, "4444 to 8888", Converted<uint32_t>(t, k8888, k4444, Short{0x1234, 0xfedc}),
               Pixels{0x11223344, 0xffeeddcc}, 2);
    SamePixels(t, "888 to 8888", Converted<uint32_t>(t, k8888, k888, Pixels{0x00123456}), Pixels{0xff123456}, 1);

    const Pixels colours = {0xffff8040, 0x7f123456, 0x80ffffff, 0x00000000};
    SamePixels(t, "8888 to 565", Converted<uint16_t>(t, k565, k8888, colours), Short{0xfc08, 0x11aa, 0xffff, 0x0000},
               4);
    SamePixels(t, "8888 to 1555", Converted<uint16_t>(t, k1555, k8888, colours), Short{0xfe08, 0x08ca, 0xffff, 0x0000},
               4);
    SamePixels(t, "8888 to 1555, always opaque", Converted<uint16_t>(t, k1555Opaque, k8888, colours),
               Short{0xfe08, 0x88ca, 0xffff, 0x8000}, 4);
    SamePixels(t, "8888 to 4444", Converted<uint16_t>(t, k4444, k8888, colours), Short{0xff84, 0x7135, 0x8fff, 0x0000},
               4);

    // The transparent colour leaves the target as it was.
    const uint32_t key = 0x07e0;
    SamePixels(t, "with a transparent colour",
               Converted<uint32_t>(t, k8888, k565, Short{0xf800, 0x07e0, 0x001f}, &key, 0x12345678u),
               Pixels{0xffff0000, 0x12345678, 0xff0000ff}, 3);

    uint32_t untouched = 5, source = 7;
    for (const uint32_t format : {3u, 10u})
        t.Equal("format " + std::to_string(format) + " is refused",
                GZConvertPixels(reinterpret_cast<uint8_t *>(&untouched), 4, k8888, reinterpret_cast<uint8_t *>(&source),
                                4, format, 1, 1, nullptr),
                false);
    t.Equal("a refused conversion writes nothing", untouched, 5u);
}

// Every 16-bit pixel survives the way to 32 bits and back.
void ConvertEveryPixel(Test &t)
{
    std::vector<uint16_t> every(0x10000);
    for (size_t i = 0; i < every.size(); ++i) every[i] = static_cast<uint16_t>(i);
    for (const uint32_t format : {k565, k1555, k4444}) {
        const Pixels wide = Converted<uint32_t>(t, k8888, format, every);
        SamePixels(t, "format " + std::to_string(format) + " and back", Converted<uint16_t>(t, format, k8888, wide),
                   every, 256);
    }
}

// Rows with padding: only the rectangle is written.
void ConvertRectangle(Test &t)
{
    const std::vector<uint16_t> source = {0xf800, 0x07e0, 0xdead, 0x001f, 0xffff, 0xdead};
    Pixels target(8, 0x11111111);
    t.True("converted", GZConvertPixels(reinterpret_cast<uint8_t *>(target.data()), 16, k888,
                                        reinterpret_cast<const uint8_t *>(source.data()), 6, k565, 2, 2, nullptr));
    SamePixels(t, "2 x 2 of a wider buffer", target,
               Pixels{0xffff0000, 0xff00ff00, 0x11111111, 0x11111111, 0xff0000ff, 0xffffffff, 0x11111111, 0x11111111},
               4);
}

void FormatConverter(Test &t)
{
    using namespace gzpixel;
    static constexpr PixelFormatDesc kArgb{32, {0xff000000, 0xff0000, 0xff00, 0xff}},
        kAbgr{32, {0xff000000, 0xff, 0xff00, 0xff0000}}, kRgb24{24, {0, 0xff0000, 0xff00, 0xff}},
        kRgb565{16, {0, 0xf800, 0x7e0, 0x1f}};
    const auto converter = std::make_unique<PixelFormatConverter>();
    const Pixels colours = {0x80123456, 0xfffedcba};

    converter->Build(&kAbgr, &kArgb);
    Pixels swapped(2);
    converter->Convert(reinterpret_cast<uint8_t *>(swapped.data()), 8,
                       reinterpret_cast<const uint8_t *>(colours.data()), 8, 2, 1);
    SamePixels(t, "red and blue change places", swapped, Pixels{0x80563412, 0xffbadcfe}, 2);

    // Three bytes a pixel; the missing alpha becomes opaque.
    converter->Build(&kArgb, &kRgb24);
    t.Equal("24 bits: source bytes", converter->mSrcBytesPerPixel, 3u);
    t.Equal("24 bits: target bytes", converter->mDstBytesPerPixel, 4u);
    const std::vector<uint8_t> bytes = {0x56, 0x34, 0x12, 0xba, 0xdc, 0xfe};
    Pixels wide(2);
    converter->Convert(reinterpret_cast<uint8_t *>(wide.data()), 4, bytes.data(), 3, 1, 2);
    SamePixels(t, "24 bits to 32, two rows", wide, Pixels{0xff123456, 0xfffedcba}, 1);

    converter->Build(&kRgb565, &kArgb);
    const Pixels primaries = {0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffffff, 0xff000000};
    std::vector<uint16_t> narrow(5);
    converter->Convert(reinterpret_cast<uint8_t *>(narrow.data()), 10,
                       reinterpret_cast<const uint8_t *>(primaries.data()), 20, 5, 1);
    SamePixels(t, "32 bits to 565", narrow, std::vector<uint16_t>{0xf800, 0x07e0, 0x001f, 0xffff, 0x0000}, 5);
}

// ---- compressed blocks and mip levels ----

void DxtBlocks(Test &t)
{
    using namespace nGZGraphic4::dxt;
    // Red and blue; every row holds the indices 0, 1, 2, 3.
    const uint8_t fourColours[] = {0x00, 0xf8, 0x1f, 0x00, 0xe4, 0xe4, 0xe4, 0xe4};
    const auto rows = [](std::array<uint32_t, 4> row) {
        Pixels pixels;
        for (int y = 0; y < 4; ++y) pixels.insert(pixels.end(), row.begin(), row.end());
        return pixels;
    };
    Pixels pixels(16);
    DecodeDxt1(reinterpret_cast<uint8_t *>(pixels.data()), 16, fourColours, 8, 1, 1);
    SamePixels(t, "DXT1, four colours", pixels, rows({0xffff0000, 0xff0000ff, 0xffaa0055, 0xff5500aa}), 4);

    // The smaller colour first: a half-way colour and a transparent black.
    const uint8_t threeColours[] = {0x1f, 0x00, 0x00, 0xf8, 0xe4, 0xe4, 0xe4, 0xe4};
    DecodeDxt1(reinterpret_cast<uint8_t *>(pixels.data()), 16, threeColours, 8, 1, 1);
    SamePixels(t, "DXT1, three colours", pixels, rows({0xff0000ff, 0xffff0000, 0xff800080, 0x00000000}), 4);

    uint8_t dxt3[16] = {0x10, 0x32, 0x54, 0x76, 0x98, 0xba, 0xdc, 0xfe};
    std::memcpy(dxt3 + 8, fourColours, 8);
    DecodeDxt3(reinterpret_cast<uint8_t *>(pixels.data()), 16, dxt3, 16, 1, 1);
    Pixels expected = rows({0xff0000, 0x0000ff, 0xaa0055, 0x5500aa});
    for (uint32_t i = 0; i < 16; ++i) expected[i] |= i * 0x11 << 24;
    SamePixels(t, "DXT3", pixels, expected, 4);

    // Alpha 255 and 0; every pixel takes index 0, then every pixel index 1.
    uint8_t dxt5[16] = {0xff, 0x00, 0, 0, 0, 0, 0, 0};
    std::memcpy(dxt5 + 8, fourColours, 8);
    DecodeDxt5(reinterpret_cast<uint8_t *>(pixels.data()), 16, dxt5, 16, 1, 1);
    SamePixels(t, "DXT5, the first alpha", pixels, rows({0xffff0000, 0xff0000ff, 0xffaa0055, 0xff5500aa}), 4);
    const uint8_t ones[] = {0x49, 0x92, 0x24, 0x49, 0x92, 0x24};
    std::memcpy(dxt5 + 2, ones, sizeof ones);
    DecodeDxt5(reinterpret_cast<uint8_t *>(pixels.data()), 16, dxt5, 16, 1, 1);
    SamePixels(t, "DXT5, the second alpha", pixels, rows({0x00ff0000, 0x000000ff, 0x00aa0055, 0x005500aa}), 4);
}

void MipKernels(Test &t)
{
    using namespace nGZGraphic4::mip;
    // Averages of each channel, halves rounded up.
    const Pixels row = {0xff000000, 0xff0000ff, 0x00102030, 0xff304050};
    Pixels half(2);
    HalveRow8888(half.data(), row.data(), 2);
    SamePixels(t, "a row halved", half, Pixels{0xff000080, 0x80203040}, 2);
    const Pixels below = {0xff000000, 0x80203041};
    const uint32_t *const two[] = {half.data(), below.data()};
    Pixels combined(2);
    CombineTwoRows8888(combined.data(), two, 2);
    SamePixels(t, "two rows combined", combined, Pixels{0xff000040, 0x80203041}, 2);

    // 2, 10, 10, 10 bits: no carry from one field into the next.
    const Pixels packed = {0xc0000000 | 0x3ffu << 20 | 0x001 << 10 | 0x3ff,
                           0x00000000 | 0x001u << 20 | 0x002 << 10 | 0x000};
    Pixels packedHalf(1);
    HalveRow2101010(packedHalf.data(), packed.data(), 1);
    SamePixels(t, "a row of 2-10-10-10 halved", packedHalf, Pixels{0x80000000 | 0x200u << 20 | 0x002 << 10 | 0x200}, 1);

    const std::vector<uint8_t> grey = {0, 1, 100, 200, 8, 8, 255, 255};
    std::vector<uint8_t> greyHalf(4), filtered(4);
    HalveRow8(greyHalf.data(), grey.data(), 4);
    SamePixels(t, "bytes halved", greyHalf, std::vector<uint8_t>{1, 150, 8, 255}, 4);
    // Weights 1, 3, 3, 1; at the ends the outer pixel falls back inside: (0*3 + 1*4 + 100 + 4) / 8 = 13, ...
    FilterRow8(filtered.data(), grey.data(), 4);
    SamePixels(t, "bytes filtered", filtered, std::vector<uint8_t>{13, 114, 63, 224}, 4);

    // An image of one colour stays that colour all the way down.
    Pixels level(8, 0x80c0a010);
    for (int width = 4; width != 0; width /= 2) FilterRow8888(level.data(), Pixels(level).data(), width);
    t.Equal("one colour stays itself", Word(level[0]), "0x80c0a010");
}

} // namespace golden::images

namespace golden {

Area ImageTests()
{
    return {"Image codecs and pixel conversion",
            {
                {"PNG keeps 32- and 24-bit pixels", images::Png},
                {"PNG keeps palettes of 1 to 8 bits and transparent colours", images::PngPalette},
                {"BMP keeps 24-bit pixels, and alpha with a version 4 header", images::Bmp},
                {"BMP keeps palettes, plain and run-length coded", images::BmpPalette},
                {"TGA keeps 32- and 24-bit pixels, plain and run-length coded", images::Tga},
                {"TGA keeps colour maps and rounds 15-bit colour", images::TgaPaletteAndHighColour},
                {"FSH keeps 32-, 24- and 8-bit frames, plain and packed", images::Fsh},
                {"FSH holds several named frames", images::FshFrames},
                {"FSH rounds 565 and 4444 colour", images::FshHighColour},
                {"FSH block compression keeps flat blocks", images::FshBlocks},
                {"files are recognised by content and extension", images::Recognition},
                {"pixels convert between the six formats", images::ConvertPixels},
                {"every 16-bit pixel survives 32 bits and back", images::ConvertEveryPixel},
                {"a conversion stays inside its rectangle", images::ConvertRectangle},
                {"the table converter maps channel masks", images::FormatConverter},
                {"DXT1, DXT3 and DXT5 blocks decode", images::DxtBlocks},
                {"mip rows average and filter", images::MipKernels},
            }};
}

} // namespace golden
