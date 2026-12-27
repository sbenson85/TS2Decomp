#include "areas.h"

#include "cas_sg/image_suite.h"

namespace golden {
namespace {

using namespace images;
using namespace rcol;

// What the reader makes of a file: "unknown" (no codec takes it), "no frame", or the first frame's size and depth with
// "read", "unread" (the codec gave up) or "not tried" (too big to hold). The pixels go into a fenced buffer.
struct Seen {
    std::string what = "unknown";
    Bytes pixels;
};

Seen Look(const Bytes &bytes, uint32_t format)
{
    Seen seen;
    fuzz::FaultFile file(bytes);
    const auto reader = Make<cGZGimexReader>();
    int32_t frames = 0;
    if (!reader->SetStream(file.AsStream()) || !reader->Open(format, &frames)) return seen;
    seen.what = "no frame";
    if (gimex::Info *const info = frames > 0 ? reader->GetInfo(0) : nullptr) {
        const int32_t w = info->width, h = info->height, bits = info->bitsPerPixel;
        seen.what = std::to_string(w) + "x" + std::to_string(h) + "x" + std::to_string(bits);
        if (w > 0 && h > 0 && w <= 512 && h <= 512 && (bits == 32 || bits == 8)) {
            const size_t size = static_cast<size_t>(w) * h * bits / 8;
            const Fenced out(size);
            const bool read = reader->Read(info, out.Data(), w * bits / 8);
            seen.what += read ? " read" : " unread";
            if (read) seen.pixels.assign(out.Data(), out.Data() + size);
        } else {
            seen.what += " not tried";
        }
        reader->FreeInfo(info);
    }
    reader->Close();
    return seen;
}

Bytes Written(uint32_t format, const FrameInfo &info, const void *pixels)
{
    MemoryFile file;
    WriteFile(file, format, {{info, pixels}});
    return file.mBytes;
}

// An 8 by 4 image of each kind the game writes. Inputs on which a reader faults or never returns are not run here; the
// lane's feedback note (261227v) lists them.
struct Samples {
    Bytes fsh, tga, rle, bmp, png;
    Samples()
    {
        const Pixels gradient = Gradient(8, 4);
        FrameInfo coded = Describe888(8, 4);
        coded.jpegFlag = 1;
        fsh = Written(kFsh, Describe8888(8, 4), gradient.data());
        tga = Written(kTga, Describe888(8, 4), gradient.data());
        rle = Written(kTga, coded, gradient.data());
        bmp = Written(kBmp, Describe888(8, 4), gradient.data());
        png = Written(kPng, Describe888(8, 4), gradient.data());
    }
};

Bytes Poked(Bytes bytes, size_t at, uint32_t value, int count)
{
    for (int i = 0; i < count; ++i) bytes.at(at + i) = static_cast<uint8_t>(value >> (8 * i));
    return bytes;
}

// Every length from `first` to `last` of a file is answered with `expected`.
void CutsAnswer(Test &t, const Bytes &bytes, uint32_t format, size_t first, size_t last, const char *expected)
{
    std::string odd;
    for (size_t n = first; n <= last; ++n) {
        const std::string what = Look(Cut(bytes, n), format).what;
        if (what != expected) odd += std::to_string(n) + ":" + what + " ";
    }
    t.Equal("cuts " + std::to_string(first) + ".." + std::to_string(last) + " not answered " + expected, odd, "");
}

void Sound(Test &t)
{
    const Samples s;
    t.Equal("FSH size", s.fsh.size(), 192u);
    t.Equal("TGA size", s.tga.size(), 114u);
    t.Equal("TGA run-length size", s.rle.size(), 118u);
    t.Equal("BMP size", s.bmp.size(), 150u);
    t.Equal("PNG size", s.png.size(), 88u);
    const Seen fsh = Look(s.fsh, kFsh);
    t.Equal("FSH", fsh.what, "8x4x32 read");
    const Pixels gradient = Gradient(8, 4);
    t.True("FSH pixels as written",
           fsh.pixels.size() == 128 && std::memcmp(fsh.pixels.data(), gradient.data(), 128) == 0);
    t.Equal("TGA", Look(s.tga, kTga).what, "8x4x32 read");
    t.Equal("TGA run-length", Look(s.rle, kTga).what, "8x4x32 read");
    t.Equal("BMP", Look(s.bmp, kBmp).what, "8x4x32 read");
    t.Equal("PNG", Look(s.png, kPng).what, "8x4x32 read");
}

// Cut shape files are not read here: the reader keeps the file in a block of the file's size and decodes past its end,
// so whether it faults depends on what the heap holds there.
void FshHeader(Test &t)
{
    const Samples s;
    for (const size_t at : {0u, 4u, 12u}) // magic, file size, directory id: not looked at
        t.Equal("field at " + std::to_string(at) + " all ones", Look(Poked(s.fsh, at, ~0u, 4), kFsh).what, "8x4x32 read");
    t.Equal("no entries", Look(Poked(s.fsh, 8, 0, 4), kFsh).what, "no frame");
}

void TgaCuts(Test &t)
{
    const Samples s;
    CutsAnswer(t, s.tga, kTga, 0, 0, "no frame");
    CutsAnswer(t, s.tga, kTga, 1, 12, "0x0x8 not tried");
    CutsAnswer(t, s.tga, kTga, 13, 14, "8x0x8 not tried");
    CutsAnswer(t, s.tga, kTga, 15, 16, "8x4x8 unread");
    CutsAnswer(t, s.tga, kTga, 17, 90, "8x4x32 unread");
    CutsAnswer(t, s.tga, kTga, 91, s.tga.size() - 1, "8x4x32 read"); // short pixel data passes
}

// Cut anywhere past the depth byte, the run-length reader may fault (it decodes what is not there), so only the header's
// front is cut here.
void TgaRunLengthCuts(Test &t)
{
    const Samples s;
    CutsAnswer(t, s.rle, kTga, 0, 0, "no frame");
    CutsAnswer(t, s.rle, kTga, 1, 12, "0x0x8 not tried");
    CutsAnswer(t, s.rle, kTga, 13, 14, "8x0x8 not tried");
    t.Equal("whole file", Look(s.rle, kTga).what, "8x4x32 read");
}

void TgaDimensions(Test &t)
{
    const Samples s;
    for (const size_t at : {12u, 14u}) {
        const std::string name = at == 12 ? "width " : "height ";
        for (const uint32_t v : {0u, 0x201u, 0x7fffu, 0x8000u, 0xffffu}) {
            const std::string size = at == 12 ? std::to_string(v) + "x4" : "8x" + std::to_string(v);
            t.Equal(name + std::to_string(v), Look(Poked(s.tga, at, v, 2), kTga).what, size + "x32 not tried");
        }
    }
    t.Equal("one column", Look(Poked(s.tga, 12, 1, 2), kTga).what, "1x4x32 read");
    t.Equal("one row", Look(Poked(s.tga, 14, 1, 2), kTga).what, "8x1x32 read");
    t.Equal("512 rows of 4", Look(Poked(s.tga, 14, 512, 2), kTga).what, "8x512x32 unread");
}

void TgaDepths(Test &t)
{
    const Samples s;
    for (const uint32_t v : {0u, 1u, 7u, 8u})
        t.Equal("depth " + std::to_string(v), Look(Poked(s.tga, 16, v, 1), kTga).what, "8x4x8 read");
    for (const uint32_t v : {15u, 16u, 24u})
        t.Equal("depth " + std::to_string(v), Look(Poked(s.tga, 16, v, 1), kTga).what, "8x4x32 read");
    for (const uint32_t v : {33u, 255u})
        t.Equal("depth " + std::to_string(v), Look(Poked(s.tga, 16, v, 1), kTga).what, "8x4x32 unread");
}

void BmpCuts(Test &t)
{
    const Samples s;
    CutsAnswer(t, s.bmp, kBmp, 0, 28, "no frame");
    CutsAnswer(t, s.bmp, kBmp, 29, 126, "8x4x32 unread");
    CutsAnswer(t, s.bmp, kBmp, 127, s.bmp.size() - 1, "8x4x32 read"); // short pixel data passes
}

void BmpDimensions(Test &t)
{
    const Samples s;
    for (const uint32_t v : {0u, 0x7fffu, 0x10000u, 0x40000000u, 0x7fffffffu, 0x80000000u, 0xffffffffu}) {
        const std::string n = std::to_string(static_cast<int32_t>(v));
        t.Equal("width " + n, Look(Poked(s.bmp, 18, v, 4), kBmp).what, n + "x4x32 not tried");
        if (v != 0xffffffffu) // a negative height is a top-down image
            t.Equal("height " + n, Look(Poked(s.bmp, 22, v, 4), kBmp).what, "8x" + n + "x32 not tried");
    }
    t.Equal("one column", Look(Poked(s.bmp, 18, 1, 4), kBmp).what, "1x4x32 read");
    t.Equal("top-down, one row", Look(Poked(s.bmp, 22, ~0u, 4), kBmp).what, "8x1x32 read");
    t.Equal("top-down, four rows", Look(Poked(s.bmp, 22, 0xfffffffcu, 4), kBmp).what, "8x4x32 read");
}

void BmpHeader(Test &t)
{
    const Samples s;
    for (const uint32_t v : {0u, 1u})
        t.Equal("pixel offset " + std::to_string(v), Look(Poked(s.bmp, 10, v, 4), kBmp).what, "8x4x32 read");
    for (const uint32_t v : {0x7fffu, 0x10000u, 0x7fffffffu, 0x80000000u, 0xffffffffu})
        t.Equal("pixel offset " + std::to_string(v), Look(Poked(s.bmp, 10, v, 4), kBmp).what, "8x4x32 unread");
    for (const uint32_t v : {0u, 1u, 0xffffffffu})
        t.Equal("header size " + std::to_string(v), Look(Poked(s.bmp, 14, v, 4), kBmp).what, "no frame");
    for (const uint32_t v : {0x7fffu, 0x7fffffffu}) // compression 1 (run-length) on raw rows faults
        t.Equal("compression " + std::to_string(v), Look(Poked(s.bmp, 30, v, 4), kBmp).what, "8x4x32 read");
    for (const uint32_t v : {0u, 1u})
        t.Equal("depth " + std::to_string(v), Look(Poked(s.bmp, 28, v, 2), kBmp).what, "8x4x8 read");
    for (const uint32_t v : {0x7fffu, 0xffffu})
        t.Equal("depth " + std::to_string(v), Look(Poked(s.bmp, 28, v, 2), kBmp).what, "8x4x32 unread");
}

void PngCuts(Test &t)
{
    const Samples s;
    CutsAnswer(t, s.png, kPng, 0, 40, "no frame");
    CutsAnswer(t, s.png, kPng, 41, 71, "8x4x32 unread");
    CutsAnswer(t, s.png, kPng, 72, s.png.size() - 1, "8x4x32 read"); // the trailer is not needed
}

void PngDamagedData(Test &t)
{
    const Samples s;
    t.Equal("data chunk's name where it is written", std::string(s.png.begin() + 37, s.png.begin() + 41), "IDAT");
    std::string odd;
    for (size_t i = 0; i < s.png.size(); ++i) {
        Bytes bad = s.png;
        bad[i] ^= 0x55;
        const std::string what = Look(bad, kPng).what;
        const char *const expected = i < 33 || (i >= 37 && i < 41) ? "no frame" : i < 72 ? "8x4x32 unread" : "8x4x32 read";
        if (what != expected) odd += std::to_string(i) + ":" + what + " ";
    }
    t.Equal("bytes whose damage is answered otherwise", odd, "");
}

} // namespace

Area ImageFuzz()
{
    return {"image codecs",
            {{"five sound images", Sound},
             {"FSH: header fields", FshHeader},
             {"TGA: cut at every byte", TgaCuts},
             {"TGA run-length: cut inside the header", TgaRunLengthCuts},
             {"TGA: dimensions out of range", TgaDimensions},
             {"TGA: depths", TgaDepths},
             {"BMP: cut at every byte", BmpCuts},
             {"BMP: dimensions out of range", BmpDimensions},
             {"BMP: header fields out of range", BmpHeader},
             {"PNG: cut at every byte", PngCuts},
             {"PNG: every byte damaged in turn", PngDamagedData}}};
}

} // namespace golden
