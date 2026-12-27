// The software buffer (cGZBuffer): pixels, rectangles, lines, copies and the colour key; and what is drawn into it:
// stretched images, polygons, ellipses, circles and regions.
#include "tests/gfx/support.h"

#include "gz/GZBufferShapes.h"
#include "gz/GZScanConvert.h"
#include "gz/StretchBlit.h"
#include "gz/cGZRect.h"
#include "gz/cGZRegion.h"

namespace golden {
namespace {

using namespace gfx;

std::string Show(const cGZRect &r)
{
    return std::to_string(r.left) + " " + std::to_string(r.top) + " " + std::to_string(r.right) + " " + std::to_string(r.bottom);
}

void BufferLayout(Test &test)
{
    const Canvas buffer(5, 3);
    test.True("ready", buffer->IsReady());
    test.Equal("width", buffer->GetWidth(), 5u);
    test.Equal("height", buffer->GetHeight(), 3u);
    test.Equal("bounds", Show(buffer->GetBounds()), "0 0 5 3");
    test.Equal("bits", buffer->GetBitsPerPixel(), 16u);
    test.Equal("bytes", buffer->GetBytesPerPixel(), 2u);
    test.Equal("rows start at multiples of four bytes", buffer->GetColorSurfaceStride(), 12u);
    test.Equal("not set up twice", buffer->Init(2, 2, 5, 16), false);
    test.Equal("still its first width", buffer->GetWidth(), 5u);

    auto *const empty = new cGZBuffer;
    empty->AddRef();
    test.True("no empty buffer", !empty->Init(0, 4, 5, 16));
    test.True("not ready", !empty->IsReady());
    empty->Release();
    test.Equal("565 pixel bytes", cGZBuffer::BytesPerPixelOf(5), 2u);
    test.Equal("8888 pixel bytes", cGZBuffer::BytesPerPixelOf(9), 4u);
}

void BufferLocks(Test &test)
{
    const Canvas buffer(2, 2);
    const uint32_t before = buffer->GetChangeCounter();
    test.True("not locked", !buffer->IsLocked());
    test.True("lock", buffer->Lock(cGZBuffer::kLockCountsChange));
    test.True("locked", buffer->IsLocked());
    test.True("a second lock", buffer->Lock(cGZBuffer::kLockRead));
    buffer->Unlock(cGZBuffer::kLockRead);
    test.True("still locked", buffer->IsLocked());
    buffer->Unlock(cGZBuffer::kLockCountsChange);
    test.True("free", !buffer->IsLocked());
    test.True("a lock for writing counts as a change", buffer->GetChangeCounter() != before);
    const uint32_t after = buffer->GetChangeCounter();
    buffer->Lock(cGZBuffer::kLockRead);
    buffer->Unlock(cGZBuffer::kLockRead);
    test.Equal("a lock for reading does not", buffer->GetChangeCounter(), after);
}

void BufferPixels(Test &test)
{
    for (const uint32_t format : {2u, 5u, 9u}) {
        const uint32_t bits = format == 2 ? 8 : format == 5 ? 16 : 32;
        const Canvas buffer(4, 2, format, bits);
        const std::string name = std::to_string(bits) + " bits: ";
        buffer->SetPixel(0, 0, 1);
        buffer->SetPixel(3, 1, 2);
        test.Equal(name + "two pixels", Picture(buffer.Get()), "1.../...2");
        buffer->SetPixel(1, 1, 0x12345678);
        test.Equal(name + "cut to the depth", buffer->GetPixel(1, 1),
                   bits == 8 ? 0x78u : bits == 16 ? 0x5678u : 0x12345678u);
        test.Equal(name + "the neighbour", buffer->GetPixel(2, 1), 0u);
    }
}

void BufferFills(Test &test)
{
    const Canvas buffer(5, 4);
    test.True("a rectangle", buffer->FillCoords(1, 1, 1, 3, 3, nullptr));
    test.Equal("the right and bottom edges are left out", Picture(buffer.Get()), "...../.11../.11../.....");
    const cGZRect wide = {-3, 2, 99, 99};
    test.True("over the edges", buffer->FillRect(2, &wide, nullptr));
    test.Equal("cut to the buffer", Picture(buffer.Get()), "...../.11../22222/22222");
    const cGZRect clip = {3, 0, 5, 3}, all = {0, 0, 5, 4};
    test.True("in a clip", buffer->FillRect(3, &all, &clip));
    test.Equal("cut to the clip", Picture(buffer.Get()), "...33/.1133/22233/22222");
    const cGZRect outside = {5, 0, 9, 4};
    test.True("nothing left to fill", !buffer->FillRect(4, &outside, nullptr));
    const cGZRect corner = {0, 0, 1, 1};
    test.True("nothing in the clip", !buffer->FillRect(4, &corner, &clip));
    test.Equal("nothing drawn", Picture(buffer.Get()), "...33/.1133/22233/22222");
    buffer->Fill(5, nullptr);
    test.Equal("everything", Picture(buffer.Get()), "55555/55555/55555/55555");
}

void BufferLines(Test &test)
{
    const auto line = [](int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t thickness = 1) {
        const Canvas buffer(6, 4);
        buffer->DrawLine(x0, y0, x1, y1, 1, thickness);
        return Picture(buffer.Get());
    };
    test.Equal("across", line(1, 2, 4, 2), "....../....../.1111./......");
    test.Equal("across, backwards", line(4, 2, 1, 2), "....../....../.1111./......");
    test.Equal("down", line(2, 0, 2, 3), "..1.../..1.../..1.../..1...");
    test.Equal("diagonal", line(0, 0, 3, 3), "1...../.1..../..1.../...1..");
    test.Equal("gentle slope", line(0, 0, 5, 1), "111.../...111/....../......");
    test.Equal("steep slope", line(0, 0, 1, 3), "1...../1...../.1..../.1....");
    test.Equal("clipped at both ends", line(-2, 1, 20, 1), "....../111111/....../......");
    test.Equal("outside", line(-5, -5, -1, -1), "....../....../....../......");
    test.Equal("thick", line(1, 1, 3, 1, 2), "....../.111../.111../......");
}

void LineClipping(Test &test)
{
    const auto clip = [](int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
        if (!cGZBuffer::ClipLine(&x0, &y0, &x1, &y1, 0, 0, 10, 10)) return std::string("outside");
        return Show({x0, y0, x1, y1});
    };
    test.Equal("inside", clip(1, 2, 9, 8), "1 2 9 8");
    test.Equal("cut on the left", clip(-10, 0, 10, 10), "0 5 10 10");
    test.Equal("cut at both ends", clip(-5, 5, 15, 5), "0 5 10 5");
    test.Equal("cut at a corner", clip(5, -5, 15, 5), "10 0 10 0");
    test.Equal("on one side", clip(-3, 0, -1, 10), "outside");
    test.Equal("past a corner", clip(8, -5, 18, 5), "outside");
}

void BufferCopies(Test &test)
{
    const Canvas source(3, 2), target(5, 4);
    for (uint32_t i = 0; i < 6; ++i) source->SetPixel(i % 3, i / 3, i + 1);
    const cGZRect all = {0, 0, 3, 2}, at = {1, 1, 4, 3};
    test.True("a copy", target->Blt(source.Get(), &all, &at, nullptr));
    test.Equal("in its place", Picture(target.Get()), "...../.123./.456./.....");
    target->Fill(0, nullptr);
    const cGZRect overLeft = {-1, -1, 2, 1};
    target->Blt(source.Get(), &all, &overLeft, nullptr);
    test.Equal("over the top left", Picture(target.Get()), "56.../...../...../.....");
    target->Fill(0, nullptr);
    const cGZRect overRight = {4, 3, 7, 5};
    target->Blt(source.Get(), &all, &overRight, nullptr);
    test.Equal("over the bottom right", Picture(target.Get()), "...../...../...../....1");
    target->Fill(0, nullptr);
    const cGZRect clip = {2, 0, 3, 4};
    target->Blt(source.Get(), &all, &at, &clip);
    test.Equal("in a clip", Picture(target.Get()), "...../..2../..5../.....");
    target->Fill(0, nullptr);
    const cGZRect part = {1, 0, 3, 1}, origin = {0, 0, 2, 1};
    target->Blt(source.Get(), &part, &origin, nullptr);
    test.Equal("a part", Picture(target.Get()), "23.../...../...../.....");
}

void BufferColourKey(Test &test)
{
    const Canvas source(3, 1), target(3, 1);
    source->SetPixel(0, 0, 1);
    source->SetPixel(1, 0, 7);
    source->SetPixel(2, 0, 2);
    test.True("no key at first", !source->GetTransparency());
    source->SetTransparency(7);
    uint32_t key = 0;
    test.True("a key", source->GetTransparency() && source->GetTransparentColor(&key));
    test.Equal("its colour", key, 7u);
    test.True("a pixel of the key", source->IsPixelTransparent(1, 0));
    test.True("another pixel", !source->IsPixelTransparent(0, 0));
    target->Fill(9, nullptr);
    const cGZRect all = {0, 0, 3, 1};
    target->Blt(source.Get(), &all, &all, nullptr);
    test.Equal("the key is not drawn", Picture(target.Get()), "192");
    source->RemoveTransparency();
    target->Blt(source.Get(), &all, &all, nullptr);
    test.Equal("without the key it is", Picture(target.Get()), "172");

    // The alpha bit does not count in the comparison.
    const Canvas alpha(1, 1, 6, 16);
    alpha->SetPixel(0, 0, 0x8123);
    alpha->SetTransparency(0x0123);
    test.True("1555 alpha ignored", alpha->IsPixelTransparent(0, 0));
    test.Equal("1555 mask", cGZBuffer::FormatMask(6), 0x7fffu);
    test.Equal("4444 mask", cGZBuffer::FormatMask(7), 0x0fffu);
    test.Equal("8888 mask", cGZBuffer::FormatMask(9), 0xffffffu);
}

void BufferColours(Test &test)
{
    const Canvas rgb565(1, 1, 5, 16), rgb555(1, 1, 4, 16), argb4444(1, 1, 7, 16), argb8888(1, 1, 9, 32);
    test.Equal("to 565", Hex8(rgb565->ConvertRGBValueToNative(0xff, 0x80, 0x08)), "0000fc01");
    test.Equal("to 555, the unused bit set", Hex8(rgb555->ConvertRGBValueToNative(0xff, 0x80, 0x08)), "0000fe01");
    test.Equal("to 4444 with alpha", Hex8(argb4444->ConvertRGBAValueToNative(0x12, 0x34, 0x56, 0x78)), "00007135");
    test.Equal("to 8888 with alpha", Hex8(argb8888->ConvertRGBAValueToNative(0x12, 0x34, 0x56, 0x78)), "78123456");
    uint8_t r = 0, g = 0, b = 0, a = 0;
    test.True("from 8888", argb8888->ConvertNativeValueToRGBA(0x78123456, &r, &g, &b, &a));
    test.Equal("red", r, 0x12);
    test.Equal("green", g, 0x34);
    test.Equal("blue", b, 0x56);
    test.Equal("alpha", a, 0x78);
    rgb565->ConvertNativeValueToRGBA(0xffff, &r, &g, &b, &a);
    test.Equal("565 is solid", a, 0xff);
}

void StretchedCopies(Test &test)
{
    const Canvas source(2, 2);
    source->SetPixel(0, 0, 1);
    source->SetPixel(1, 0, 2);
    source->SetPixel(0, 1, 4);
    source->SetPixel(1, 1, 8);
    const cGZRect all = {0, 0, 2, 2};
    const auto stretch = [&](const cGZRect &from, const cGZRect &to, const cGZRect *clip = nullptr) {
        const Canvas target(4, 4);
        if (!StretchBlit(target.Get(), source.Get(), &from, &to, clip)) return std::string("refused");
        return Picture(target.Get());
    };
    test.Equal("twice as large", stretch(all, {0, 0, 4, 4}), "1122/1122/4488/4488");
    test.Equal("wider only", stretch(all, {0, 1, 4, 3}), "..../1122/4488/....");
    test.Equal("smaller: the middle", stretch(all, {1, 1, 2, 2}), "..../.8../..../....");
    const cGZRect clip = {1, 1, 3, 3};
    test.Equal("in a clip", stretch(all, {0, 0, 4, 4}, &clip), "..../.12./.48./....");
    test.Equal("over the edge", stretch(all, {2, 2, 6, 6}), "..../..../..11/..11");
    test.Equal("a part", stretch({1, 0, 2, 1}, {0, 0, 2, 2}), "22../22../..../....");
    test.Equal("outside: nothing to draw", stretch(all, {8, 8, 12, 12}), "..../..../..../....");
    test.Equal("an empty rectangle", stretch({1, 1, 1, 2}, {0, 0, 4, 4}), "refused");
    test.Equal("past the source", stretch({0, 0, 3, 2}, {0, 0, 4, 4}), "refused");
}

void RectangleIntersections(Test &test)
{
    const cGZRect a = {0, 0, 10, 10}, b = {5, -5, 15, 5}, touching = {10, 0, 20, 10}, inner = {2, 3, 4, 5};
    cGZRect out = {1, 1, 1, 1};
    test.True("overlap", GZRectIntersect(&out, &a, &b));
    test.Equal("the common part", Show(out), "5 0 10 5");
    test.True("inside", GZRectIntersect(&out, &inner, &a));
    test.Equal("the inner one", Show(out), "2 3 4 5");
    test.True("touching edges do not overlap", !GZRectIntersect(&out, &a, &touching));
    test.Equal("emptied", Show(out), "0 0 0 0");
    out = a;
    test.True("in place", GZRectIntersect(&out, &out, &b) && out == cGZRect{5, 0, 10, 5});
}

// The spans painted on a picture.
std::string Painted(const std::vector<PolygonSpan> &spans, uint32_t width, uint32_t height)
{
    const Canvas buffer(width, height);
    FillSpans(spans, buffer.Get(), 1);
    return Picture(buffer.Get());
}

void PolygonsAndSpans(Test &test)
{
    std::vector<PolygonSpan> spans;
    // From the top left, down the left side first.
    const float square[8] = {1, 1, 1, 3, 4, 3, 4, 1};
    GZScanConvertPolygon(&spans, square, 4);
    test.Equal("a rectangle", Painted(spans, 5, 4), "...../.111./.111./.....");
    const float triangle[6] = {0, 0, 0, 4, 4, 4};
    GZScanConvertPolygon(&spans, triangle, 3);
    test.Equal("rows of a triangle", spans.size(), 4u);
    test.Equal("a triangle", Painted(spans, 5, 4), "...../1..../11.../111..");
    GZScanConvertPolygon(&spans, triangle, 2);
    test.Equal("two points enclose nothing", spans.size(), 0u);
}

void EllipsesAndCircles(Test &test)
{
    const auto ellipse = [](int32_t left, int32_t top, int32_t right, int32_t bottom) {
        const Canvas buffer(7, 5);
        FillEllipse(buffer.Get(), left, top, right, bottom, 1);
        return Picture(buffer.Get());
    };
    // The right column and the bottom row belong to the ellipse.
    test.Equal("an ellipse", ellipse(0, 0, 6, 4), ".11111./1111111/1111111/1111111/.11111.");
    test.Equal("half outside", ellipse(-3, 0, 3, 4), "111..../1111.../1111.../1111.../111....");
    const auto circle = [](uint32_t thickness) {
        const Canvas buffer(7, 7);
        const bool drawn = DrawCircle(buffer.Get(), 0, 0, 6, 6, 1, thickness);
        return drawn ? Picture(buffer.Get()) : std::string("refused");
    };
    test.Equal("a thin circle", circle(1), "..111../.1...1./1.....1/1.....1/1.....1/.1...1./..111..");
    // A thick circle is narrower at its four ends than a thin one.
    test.Equal("a thick circle", circle(2), "...1.../.11111./.11111./111.111/.11111./.11111./...1...");
    test.Equal("so thick that it is filled", circle(3), "..111../.11111./1111111/1111111/1111111/.11111./..111..");
    test.Equal("no thickness", circle(0), "refused");
}

void Regions(Test &test)
{
    cGZRegion region;
    test.True("empty at first", region.IsEmpty() && !region.Contains(0, 0));
    region.SetRect({1, 1, 3, 3});
    test.Equal("a span per row", region.mSpans.size(), 2u);
    test.True("inside", region.Contains(1, 1) && region.Contains(2, 1));
    test.True("the right edge is outside", !region.Contains(3, 1));
    test.True("above", !region.Contains(1, 0));
    // ORIGINAL-BUG: a point in the last span reads as outside.
    test.True("the last row", !region.Contains(1, 2));
    region.SetRect({2, 2, 2, 5});
    test.True("a rectangle without width", region.IsEmpty());

    cGZRegion left, right, both;
    left.SetRect({0, 0, 2, 2});
    right.SetRect({1, 1, 4, 3});
    both.SetUnion(left, right);
    test.Equal("a union", Painted(both.mSpans, 4, 3), "11../1111/.111");
    test.Equal("overlapping spans become one", both.mSpans.size(), 3u);
    right.SetRect({3, 0, 4, 1});
    both.SetUnion(left, right);
    test.Equal("spans apart stay apart", both.mSpans.size(), 3u);

    const Canvas image(5, 2);
    for (const uint32_t x : {0u, 1u, 3u}) image->SetPixel(x, 0, 5);
    image->SetPixel(4, 1, 5);
    region.SetSolidPixels(image.Get());
    test.Equal("without a key, the whole image", Painted(region.mSpans, 5, 2), "11111/11111");
    image->SetTransparency(0);
    region.SetSolidPixels(image.Get());
    test.Equal("with a key, the solid pixels", Painted(region.mSpans, 5, 2), "11.1./....1");
    test.Equal("in runs", region.mSpans.size(), 3u);
}

} // namespace

Area CanvasTests()
{
    return {"software buffers and shapes",
            {{"buffer layout", BufferLayout},
             {"buffer locks", BufferLocks},
             {"buffer pixels", BufferPixels},
             {"filled rectangles", BufferFills},
             {"lines", BufferLines},
             {"line clipping", LineClipping},
             {"copies", BufferCopies},
             {"the colour key", BufferColourKey},
             {"native colours", BufferColours},
             {"stretched copies", StretchedCopies},
             {"rectangle intersections", RectangleIntersections},
             {"polygons and spans", PolygonsAndSpans},
             {"ellipses and circles", EllipsesAndCircles},
             {"regions", Regions}}};
}

} // namespace golden
