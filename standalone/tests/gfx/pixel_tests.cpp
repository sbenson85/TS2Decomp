// Pixel formats and conversions, colour blending, mip levels and compressed texture blocks.
#include "tests/gfx/support.h"

#include "gz/BufferPixelFormat.h"
#include "gz/DxtBlocks.h"
#include "gz/GZConvertPixels.h"
#include "gz/GZFill.h"
#include "gz/MipKernels.h"
#include "gz/PixelFormat.h"
#include "gz/PixelFormatConverter.h"
#include "sg/cCompositeBlocksKernels.h"

#include <algorithm>
#include <array>
#include <iterator>

namespace golden {
namespace {

using namespace gfx;
namespace gz4 = nGZGraphic4;

template <class T> uint8_t *Bytes(T *pixels) { return reinterpret_cast<uint8_t *>(pixels); }
template <class T> const uint8_t *Bytes(const T *pixels) { return reinterpret_cast<const uint8_t *>(pixels); }

// A counted engine object that is released at the end of the scope.
template <class T> class Counted {
public:
    explicit Counted(T *object) : mObject(object) { mObject->AddRef(); }
    ~Counted() { mObject->Release(); }
    Counted(const Counted &) = delete;
    Counted &operator=(const Counted &) = delete;
    T *operator->() const { return mObject; }
    T *Get() const { return mObject; }

private:
    T *mObject;
};

void FormatDescriptions(Test &test)
{
    const Counted argb(new gz4::cPixelFormatARGB(21, 32, 8, 8, 8, 8));
    const Counted rgb565(new gz4::cPixelFormatARGB(23, 16, 0, 5, 6, 5));
    const Counted rgb555(new gz4::cPixelFormatARGB(24, 16, 0, 5, 5, 5));
    const Counted dxt1(new gz4::cPixelFormatDXT(1, 1));
    const Counted dxt5(new gz4::cPixelFormatDXT(5, 5));
    const Counted depth(new gz4::cPixelFormatDepthStencil(77, 32, 24, 0, 0));
    test.Equal("32 bits", std::string(argb->GetName()), "BPP32A8R8G8B8");
    test.Equal("565", std::string(rgb565->GetName()), "BPP16R5G6B5");
    test.Equal("compressed", std::string(dxt5->GetName()), "DXT5");
    test.Equal("depth", std::string(depth->GetName()), "D24X8");
    test.Equal("565 row", rgb565->GetRowBytes(3), 6u);
    test.Equal("565 uses every bit", rgb565->GetUnusedBits(), 0u);
    test.Equal("555 leaves one", rgb555->GetUnusedBits(), 1u);
    test.Equal("DXT1 row of 5 pixels: two blocks", dxt1->GetRowBytes(5), 16u);
    test.Equal("DXT5 row of 4 pixels: one block", dxt5->GetRowBytes(4), 16u);
    test.Equal("DXT1 alpha bits", dxt1->GetAlphaBits(), 1u);
    test.Equal("DXT5 alpha bits", dxt5->GetAlphaBits(), 8u);
    test.True("16 bits come before 32", rgb565->Less(argb.Get(), true) && !argb->Less(rgb565.Get(), true));
    test.True("555 before 565", rgb555->Less(rgb565.Get(), true) && !rgb565->Less(rgb555.Get(), true));
    test.True("not before itself", !argb->Less(argb.Get(), true));
    test.True("DXT1 before DXT5", dxt1->Less(dxt5.Get(), true) && !dxt5->Less(dxt1.Get(), true));
}

void FormatColours(Test &test)
{
    const Counted argb(new gz4::cPixelFormatARGB(21, 32, 8, 8, 8, 8));
    const Counted rgb565(new gz4::cPixelFormatARGB(23, 16, 0, 5, 6, 5));
    const Counted argb4444(new gz4::cPixelFormatARGB(26, 16, 4, 4, 4, 4));
    const uint8_t colour[4] = {0x10, 0x20, 0x30, 0xff}; // blue, green, red, alpha
    test.Equal("8888", Hex8(argb->PackColor(colour)), "ff302010");
    const uint8_t bright[4] = {255, 128, 0, 255};
    test.Equal("565, rounded to the nearest", Hex8(rgb565->PackColor(bright)), "0000041f");
    const uint8_t halves[4] = {8, 9, 127, 128}; // 0.47, 0.53, 7.47 and 7.53 of 15
    test.Equal("4444, rounded to the nearest", Hex8(argb4444->PackColor(halves)), "00008710");
    uint8_t bgra[4];
    test.True("answers the colour", rgb565->UnpackColor(bgra, 0xf81f) == bgra);
    // Unpacking gives the channels' bits, not stretched to eight.
    test.Equal("red bits", bgra[2], 31);
    test.Equal("green bits", bgra[1], 0);
    test.Equal("blue bits", bgra[0], 31);
    argb4444->UnpackColor(bgra, 0x1234);
    test.Equal("4444 alpha bits", bgra[3], 1);
    test.Equal("4444 blue bits", bgra[0], 4);
}

void ConvertFormats(Test &test)
{
    constexpr uint32_t k555 = 4, k565 = 5, k1555 = 6, k4444 = 7, k888 = 8, k8888 = 9;
    const auto convert = [](uint32_t pixel, uint32_t from, uint32_t to) {
        uint32_t out = 0;
        const auto bytes = [](uint32_t format) { return format >= 8 ? 4 : 2; };
        if (!GZConvertPixels(Bytes(&out), bytes(to), to, Bytes(&pixel), bytes(from), from, 1, 1, nullptr))
            return std::string("refused");
        return Hex8(out);
    };
    test.Equal("8888 to 565", convert(0xff804020, k8888, k565), "00008204");
    test.Equal("8888 to 555, the unused bit set", convert(0x00804020, k8888, k555), "0000c104");
    test.Equal("8888 to 1555, opaque", convert(0xff804020, k8888, k1555), "0000c104");
    test.Equal("8888 to 1555, clear", convert(0x00804020, k8888, k1555), "00004104");
    test.Equal("8888 to 4444", convert(0x9a785634, k8888, k4444), "00009753");
    test.Equal("565 to 555", convert(0x8410, k565, k555), "0000c210");
    test.Equal("the same format", convert(0x12345678, k8888, k8888), "12345678");
    test.Equal("a format it does not know", convert(0, 3, k8888), "refused");
    test.Equal("to one it does not know", convert(0, k888, 10), "refused");
}

void ConvertRectangles(Test &test)
{
    // Two rows of two pixels in wider buffers: the pixels past the rows stay as they were.
    const uint16_t source[6] = {0x001f, 0xf800, 0x1111, 0x07e0, 0x0000, 0x2222};
    uint16_t target[8];
    std::fill(std::begin(target), std::end(target), uint16_t(0xeeee));
    test.True("565 to 1555", GZConvertPixels(Bytes(target), 8, 6, Bytes(source), 6, 5, 2, 2, nullptr));
    test.Equal("blue", target[0], 0x801f);
    test.Equal("red", target[1], 0xfc00);
    test.Equal("past the first row", target[2], 0xeeee);
    test.Equal("green", target[4], 0x83e0);
    test.Equal("black", target[5], 0x8000);
    test.Equal("past the second row", target[6], 0xeeee);

    // Pixels of the key colour are left out.
    std::fill(std::begin(target), std::end(target), uint16_t(0xeeee));
    const uint32_t key = 0xf800;
    GZConvertPixels(Bytes(target), 8, 6, Bytes(source), 6, 5, 2, 2, &key);
    test.Equal("drawn", target[0], 0x801f);
    test.Equal("the key colour", target[1], 0xeeee);
    test.Equal("drawn below", target[4], 0x83e0);

    // Inside one buffer: a target below its source in memory is written from the last row up, any other from the first
    // row down. So moving by a row, either way, spreads the row that is read first over the rest (as the original does).
    const auto moved = [](int from, int to) {
        uint32_t rows[4] = {1, 2, 3, 4};
        GZConvertPixels(Bytes(rows + to), 4, 9, Bytes(rows + from), 4, 9, 1, 3, nullptr);
        return std::to_string(rows[0] * 1000 + rows[1] * 100 + rows[2] * 10 + rows[3]);
    };
    test.Equal("moved down a row", moved(0, 1), "1111");
    test.Equal("moved up a row", moved(1, 0), "4444");
}

void ConverterTables(Test &test)
{
    using namespace gzpixel;
    const PixelFormatDesc k565{16, {0, 0xf800, 0x07e0, 0x001f}}, k4444{16, {0xf000, 0x0f00, 0x00f0, 0x000f}};
    const PixelFormatDesc kAbgr{32, {0xff000000, 0x000000ff, 0x0000ff00, 0x00ff0000}}, kRgb24{24, {0, 0xff0000, 0xff00, 0xff}};
    const auto convert = [](const PixelFormatDesc &to, const PixelFormatDesc &from, uint32_t pixel) {
        PixelFormatConverter converter;
        converter.Build(&to, &from);
        return Hex8(ConvertPixel(converter, pixel));
    };
    test.Equal("565 white: every channel full, opaque", convert(kArgb8888, k565, 0xffff), "ffffffff");
    test.Equal("565 stretched to eight bits", convert(kArgb8888, k565, 0x8410), "ff848284");
    test.Equal("4444", convert(kArgb8888, k4444, 0x8f01), "88ff0011");
    test.Equal("channels put in another order", convert(kAbgr, kArgb8888, 0x11223344), "11443322");
    test.Equal("down to 565", convert(k565, kArgb8888, 0x00ff8040), "0000fc08");
    test.Equal("trailing zeros", CountTrailingZeros(0xf800), 11u);
    test.Equal("trailing zeros of 0", CountTrailingZeros(0), 0u);

    PixelFormatConverter converter;
    converter.Build(&kArgb8888, &kRgb24);
    const uint8_t bytes[8] = {1, 2, 3, 0, 4, 5, 6, 0}; // two rows of one pixel (blue, green, red), four bytes apart
    uint32_t out[4] = {9, 9, 9, 9};
    converter.Convert(Bytes(out), 8, bytes, 4, 1, 2);
    test.Equal("three-byte pixel", Hex8(out[0]), "ff030201");
    test.Equal("the next row", Hex8(out[2]), "ff060504");
    test.Equal("between the rows", out[1], 9u);
}

void FillPattern(Test &test)
{
    std::array<uint32_t, 40> words;
    for (const uint32_t count : {0u, 1u, 3u, 4u, 17u, 38u}) {
        words.fill(0x55555555);
        GZFillDwords(words.data() + 1, 0xa1b2c3d4, count);
        bool right = words[0] == 0x55555555;
        for (uint32_t i = 0; i < 39; ++i) right = right && words[i + 1] == (i < count ? 0xa1b2c3d4 : 0x55555555);
        test.True(std::to_string(count) + " words and no other", right);
    }
}

void LayerBlending(Test &test)
{
    using nTSSG::blocks::AlphaWeight;
    using nTSSG::blocks::Lerp;
    test.Equal("full alpha weighs a whole", AlphaWeight(255), 256u);
    test.Equal("half", AlphaWeight(128), 129u);
    test.Equal("none", AlphaWeight(0), 0u);
    test.Equal("weight 0 keeps the pixel", Hex8(Lerp(0x12345678, 0xffffffff, 0)), "12345678");
    test.Equal("weight 256 takes the layer", Hex8(Lerp(0x12345678, 0x9abcdef0, 256)), "9abcdef0");
    test.Equal("half of each", Hex8(Lerp(0x00000000, 0x80402010, 128)), "40201008");
    test.Equal("down as well as up", Hex8(Lerp(0xff00ff00, 0x00ff00ff, 128)), "80808080");
}

void MipRows(Test &test)
{
    using namespace gz4::mip;
    const uint8_t bytes[8] = {0, 1, 10, 20, 100, 200, 255, 255};
    uint8_t out[4];
    HalveRow8(out, bytes, 4);
    test.Equal("pairs, rounded up", out[0], 1);
    test.Equal("second pair", out[1], 15);
    test.Equal("third pair", out[2], 150);
    test.Equal("last pair", out[3], 255);
    FilterRow8(out, bytes, 4);
    // Weights 1 3 3 1; at the edges the missing neighbour's weight goes to the edge pixels.
    test.Equal("filtered edge", out[0], 2);        // (3*0 + 4*1 + 10 + 4) / 8
    test.Equal("filtered middle", out[1], 24);     // (1 + 3*(10 + 20) + 100 + 4) / 8
    test.Equal("filtered middle 2", out[2], 147);  // (20 + 3*(100 + 200) + 255 + 4) / 8
    test.Equal("filtered last edge", out[3], 248); // (200 + 4*255 + 3*255 + 4) / 8

    const uint32_t pixels[4] = {0x00000000, 0x01020304, 0xff00ff00, 0xff00ff00};
    uint32_t halved[2];
    HalveRow8888(halved, pixels, 2);
    test.Equal("colours by channel, rounded up", Hex8(halved[0]), "01010202");
    test.Equal("equal colours", Hex8(halved[1]), "ff00ff00");
    FilterRow8888(halved, pixels, 1);
    test.Equal("a single filtered pixel", Hex8(halved[0]), "01010202");
    // 2 bits of alpha and three channels of ten: 0, 0, 1023 and 0, 1023, 1.
    const uint32_t deep[2] = {0xc00003ff, 0xc00ffc01};
    HalveRow2101010(halved, deep, 1);
    test.Equal("ten-bit channels", Hex8(halved[0]), "c0080200");
}

void MipColumns(Test &test)
{
    using namespace gz4::mip;
    const uint8_t a[2] = {0, 255}, b[2] = {1, 255}, c[2] = {7, 0}, d[2] = {8, 0};
    const uint8_t *const rows[4] = {a, b, c, d};
    uint8_t out[2];
    CombineTwoRows8(out, rows, 2);
    test.Equal("two rows, rounded up", out[0], 1);
    test.Equal("two full rows", out[1], 255);
    CombineFourRows8(out, rows, 2);
    test.Equal("four rows, weights 1 3 3 1", out[0], 4); // (0 + 3 + 21 + 8 + 4) / 8
    test.Equal("a step between the rows", out[1], 128);  // (255 + 765 + 4) / 8
    const uint32_t top[1] = {0x10204080}, bottom[1] = {0x30406081};
    const uint32_t *const colours[4] = {top, bottom, bottom, top};
    uint32_t mixed[1];
    CombineTwoRows8888(mixed, colours, 1);
    test.Equal("two rows of colours", Hex8(mixed[0]), "20305081");
}

using Block = std::array<uint32_t, 16>;

void Dxt1Blocks(Test &test)
{
    // Red and blue; the rows' indices are 0123, 0000, 1111 and 3210.
    const uint8_t block[8] = {0x00, 0xf8, 0x1f, 0x00, 0xe4, 0x00, 0x55, 0x1b};
    Block pixels{};
    gz4::dxt::DecodeDxt1(Bytes(pixels.data()), 16, block, 8, 1, 1);
    test.Equal("first colour", Hex8(pixels[0]), "ffff0000");
    test.Equal("second colour", Hex8(pixels[1]), "ff0000ff");
    test.Equal("a third of the way", Hex8(pixels[2]), "ffaa0055");
    test.Equal("two thirds", Hex8(pixels[3]), "ff5500aa");
    test.Equal("row 1", Hex8(pixels[7]), "ffff0000");
    test.Equal("row 2", Hex8(pixels[8]), "ff0000ff");
    test.Equal("row 3 runs the other way", Hex8(pixels[12]), "ff5500aa");
    test.Equal("and ends with the first colour", Hex8(pixels[15]), "ffff0000");
    // The colours the other way round: a half-way colour and a clear one.
    const uint8_t swapped[8] = {0x1f, 0x00, 0x00, 0xf8, 0xe4, 0xe4, 0xe4, 0xe4};
    gz4::dxt::DecodeDxt1(Bytes(pixels.data()), 16, swapped, 8, 1, 1);
    test.Equal("half way", Hex8(pixels[2]), "ff800080");
    test.Equal("clear", Hex8(pixels[3]), "00000000");

    // Two blocks side by side.
    const uint8_t pair[16] = {0xff, 0xff, 0, 0, 0, 0, 0, 0, 0xe0, 0x07, 0, 0, 0, 0, 0, 0};
    std::array<uint32_t, 32> wide{};
    gz4::dxt::DecodeDxt1(Bytes(wide.data()), 32, pair, 16, 2, 1);
    test.Equal("left block, last pixel", Hex8(wide[27]), "ffffffff");
    test.Equal("right block, first pixel", Hex8(wide[4]), "ff00ff00");
    test.Equal("right block, last pixel", Hex8(wide[31]), "ff00ff00");
}

void DxtAlphaBlocks(Test &test)
{
    // DXT3: four bits of alpha per pixel, 0 to 15 in order; the colour is white.
    const uint8_t dxt3[16] = {0x10, 0x32, 0x54, 0x76, 0x98, 0xba, 0xdc, 0xfe, 0xff, 0xff, 0, 0, 0, 0, 0, 0};
    Block pixels{};
    gz4::dxt::DecodeDxt3(Bytes(pixels.data()), 16, dxt3, 16, 1, 1);
    test.Equal("DXT3 clear", Hex8(pixels[0]), "00ffffff");
    test.Equal("DXT3 pixel 8", Hex8(pixels[8]), "88ffffff");
    test.Equal("DXT3 solid", Hex8(pixels[15]), "ffffffff");

    // DXT5: two alphas and 3-bit indices; the first eight pixels take 0 to 7 (0xfac688).
    uint8_t dxt5[16] = {210, 0, 0x88, 0xc6, 0xfa, 0, 0, 0, 0xff, 0xff, 0, 0, 0, 0, 0, 0};
    gz4::dxt::DecodeDxt5(Bytes(pixels.data()), 16, dxt5, 16, 1, 1);
    const auto alpha = [&](int i) { return pixels[i] >> 24; };
    test.Equal("DXT5 first alpha", alpha(0), 210u);
    test.Equal("DXT5 second alpha", alpha(1), 0u);
    test.Equal("DXT5 a seventh down", alpha(2), 180u);
    test.Equal("DXT5 six sevenths down", alpha(7), 30u);
    test.Equal("DXT5 colour", pixels[0] & 0xffffff, 0xffffffu);
    // The smaller alpha first: four steps between, then clear and solid.
    dxt5[0] = 0;
    dxt5[1] = 200;
    gz4::dxt::DecodeDxt5(Bytes(pixels.data()), 16, dxt5, 16, 1, 1);
    test.Equal("DXT5 a fifth up", alpha(2), 40u);
    test.Equal("DXT5 four fifths up", alpha(5), 160u);
    test.Equal("DXT5 clear", alpha(6), 0u);
    test.Equal("DXT5 solid", alpha(7), 255u);
}

} // namespace

Area PixelTests()
{
    return {"pixel formats and kernels",
            {{"format descriptions", FormatDescriptions},
             {"packing colours", FormatColours},
             {"converting pixels", ConvertFormats},
             {"converting rectangles", ConvertRectangles},
             {"converter tables", ConverterTables},
             {"filling words", FillPattern},
             {"blending layers", LayerBlending},
             {"mip rows", MipRows},
             {"mip columns", MipColumns},
             {"DXT1 blocks", Dxt1Blocks},
             {"DXT3 and DXT5 blocks", DxtAlphaBlocks}}};
}

} // namespace golden
