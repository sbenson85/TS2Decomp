// Differential tests for the shapes of the file browser's CD drive icon (src/gz/GZBufferShapes.cpp): the circle outline, the
// filled ellipse and the two halves of the latter. The buffer is a drawfx fake over real 16-bit pixels with a margin.
//
// What the comparison leaves out (the game draws one circle: 0x96485b, thickness 1, at (4, 1) to (16, 13) of an 18 x 17
// buffer):
// - 0x92cdb0 (DrawCircle) with a thickness of 2 or more is compared only where the ring lies inside the buffer. Past an edge
//   the original ends a row's run at the buffer's width (0x92d338) and draws that pixel too (0x92d34b), one behind the row's
//   end, and leaves a run out whose ends are both outside (0x92d374, 0x92d388) although its middle may be inside. Ours draws
//   what is inside. GZBufferShapes_ClippedRing checks that. A thickness of 1 is compared everywhere.
#include "gz/GZBufferShapes.h"
#include "gz_win_file_browser_fx.h"

#include <algorithm>

namespace {

using namespace filebrowserfx;

using DrawCircleFn = bool(__cdecl *)(cIGZBuffer *, int32_t, int32_t, int32_t, int32_t, uint32_t, uint32_t);
using FillEllipseFn = void(__cdecl *)(cIGZBuffer *, int32_t, int32_t, int32_t, int32_t, uint32_t);
using ScanConvertFn = void(__thiscall *)(std::vector<PolygonSpan> *, float, float, float, float);
using FillSpansFn = void(__thiscall *)(const std::vector<PolygonSpan> *, cIGZBuffer *, uint32_t);

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
struct GameHeap {
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch deletes{0x824624, shape::CodeOf(&GameDelete)};
};

BufferFake gBuffer;

struct Circle {
    int32_t width, height, padding;
    int32_t left, top, right, bottom;
    uint32_t color, thickness;
};

// Draws the circle on both sides; compares the result, the calls and every pixel.
bool SameCircle(difftest::Context &ctx, const Circle &c, uint32_t seed)
{
    drawfx::Log logs[2];
    std::vector<uint16_t> pixels[2];
    std::vector<std::string> errors;
    for (int side = 0; side < 2; ++side) {
        auto out = drawfx::Side([&] { gBuffer.Reset(1, c.width, c.height, c.padding); },
                                [&] {
                                    const DrawCircleFn draw = side == 0 ? ctx.Original<DrawCircleFn>(0x92cdb0) : &DrawCircle;
                                    Note("result", draw(gBuffer.Face(), c.left, c.top, c.right, c.bottom, c.color, c.thickness));
                                });
        logs[side] = std::move(out.first);
        for (std::string &e : out.second) errors.push_back(std::move(e));
        pixels[side] = gBuffer.pixels.memory;
    }
    if (!drawfx::Same(ctx, logs[0], logs[1], "DrawCircle", seed, errors)) return false;
    for (size_t i = 0; i < pixels[0].size(); ++i) {
        if (pixels[0][i] == pixels[1][i]) continue;
        const int32_t at = int32_t(i) - Pixels::kMargin, stride = gBuffer.pixels.stride;
        ctx.Fail("DrawCircle %u (%d, %d, %d) thickness %u in %d x %d: pixel (%d, %d): orig %04x ours %04x", seed, c.left, c.top,
                 c.right, c.thickness, c.width, c.height, at % stride, at / stride - Pixels::kMargin, pixels[0][i], pixels[1][i]);
        return false;
    }
    return true;
}

} // namespace

// Every radius up to 40 with every thickness, even and odd widths, inside the buffer.
DIFF_TEST(GZBufferShapes_Rings, 0x92cdb0)
{
    GameHeap heap;
    uint32_t seed = 0;
    for (int32_t size = 0; size <= 81; ++size)
        for (uint32_t thickness = 0; thickness <= uint32_t(size) / 2 + 1; ++thickness, ++seed) {
            const int32_t left = int32_t(seed % 5), top = int32_t(seed % 3);
            const Circle circle = {left + size + 2, top + size + 2, int32_t(seed % 4), left, top, left + size,
                                   int32_t(seed * 37 % 100), 0xabcd0000u | seed, thickness};
            if (!SameCircle(ctx, circle, seed)) return;
        }
}

// Thin circles over the edges of the buffer and all outside, and the circles that are refused.
DIFF_TEST(GZBufferShapes_CircleEdges, 0x92cdb0)
{
    GameHeap heap;
    std::mt19937 rng(92);
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        const int32_t left = Small(rng, -40, 50), top = Small(rng, -40, 50), size = Small(rng, 4, 70);
        const Circle circle = {Small(rng, 1, 50), Small(rng, 1, 50), Small(rng, 0, 3), left, top, left + size, 0, rng(), 1};
        if (!SameCircle(ctx, circle, seed)) return;
    }
    const Circle odd[] = {
        {20, 20, 0, -0x1000, 0, -0xff0, 0, 5, 1}, {20, 20, 0, -0x1001, 0, -0xff0, 0, 5, 1},
        {20, 20, 0, 0, -0x1000, 10, 0, 5, 1},     {20, 20, 0, 0, -0x1001, 10, 0, 5, 1},
        {20, 20, 0, 0xff0, 0, 0x1000, 0, 5, 1},   {20, 20, 0, 0xff0, 0, 0x1001, 0, 5, 1},
        {20, 20, 0, 0, 0xff0, 0x10, 0, 5, 1},     {20, 20, 0, 0, 0xff0, 0x11, 0, 5, 1},
        {20, 20, 0, 0, 0, 0x1000, 0, 5, 1},       {20, 20, 0, 0, 0, 0x1001, 0, 5, 1},
        {20, 20, 0, 10, 2, 4, 0, 5, 1},           {20, 20, 0, 10, 2, 4, 0, 5, 0},
        {20, 20, 0, 0, 0, 10, 0x4000, 5, 1},      {20, 20, 0, 0, 0, 10, 0, 5, 0},
        {20, 20, 0, 4, 4, 4, 4, 5, 0},            {20, 20, 0, -7, -5, 6, 0, 5, 1},
    };
    for (uint32_t i = 0; i < std::size(odd); ++i)
        if (!SameCircle(ctx, odd[i], 10000 + i)) return;
}

// Ours alone: a thick ring over the edges is the inside part of the same ring in a larger buffer.
DIFF_TEST(GZBufferShapes_ClippedRing, 0x92cdb0)
{
    constexpr int32_t kShift = 100;
    BufferFake whole;
    std::mt19937 rng(93);
    drawfx::Side(
        [&] {
            gBuffer.Reset(1, 30, 24, 3);
            whole.Reset(2, 230, 224);
        },
        [&] {
            for (uint32_t seed = 0; seed < 400; ++seed) {
                gBuffer.pixels.Make(30, 24, 3);
                whole.pixels.Make(230, 224, 0);
                const int32_t left = Small(rng, -30, 28), top = Small(rng, -30, 22), size = 2 * Small(rng, 4, 30); // even: a centre
                // on a half pixel is rounded towards zero, on the screen's side of it
                const uint32_t thickness = uint32_t(Small(rng, 2, size / 2 - 1));
                DrawCircle(gBuffer.Face(), left, top, left + size, 0, 9, thickness);
                DrawCircle(whole.Face(), left + kShift, top + kShift, left + size + kShift, 0, 9, thickness);
                ++ctx.cases;
                Pixels expected;
                expected.Make(30, 24, 3);
                for (int32_t y = 0; y < 24; ++y)
                    for (int32_t x = 0; x < 30; ++x)
                        expected.First()[y * expected.stride + x] = whole.pixels.First()[(y + kShift) * 230 + x + kShift];
                if (expected.memory != gBuffer.pixels.memory) return ctx.Fail("ring %u is not clipped to the buffer", seed);
            }
        });
}

DIFF_TEST(GZBufferShapes_ScanConvertEllipse, 0x9ce840)
{
    GameHeap heap;
    const auto original = ctx.Original<ScanConvertFn>(0x9ce840);
    std::vector<PolygonSpan> spans[2]; // kept from case to case, so that the clearing shows
    std::mt19937 rng(94);
    for (uint32_t seed = 0; seed < 20000; ++seed) {
        const uint32_t shape = seed % 5;
        float at[4]; // left, top, right, bottom
        const float range = shape == 4 ? 4000.0f : 60.0f;
        for (float &value : at) value = float(rng() % 100000) / 100000.0f * range - range / 3;
        if (shape < 2) // whole and half pixels
            for (float &value : at) value = float(int32_t(value * 2.0f)) / (shape ? 2.0f : 1.0f);
        if (shape == 2) at[3] = at[1] + float(rng() % 100) / 50.0f; // hardly any rows
        if (rng() % 8) {
            if (at[0] > at[2]) std::swap(at[0], at[2]);
            if (at[1] > at[3]) std::swap(at[1], at[3]);
        }
        if (seed % 8 == 0) // no room yet: how much is made shows
            for (std::vector<PolygonSpan> &side : spans) std::vector<PolygonSpan>().swap(side);
        original(&spans[0], at[0], at[1], at[2], at[3]);
        ScanConvertEllipse(&spans[1], at[0], at[1], at[2], at[3]);
        ++ctx.cases;
        const bool same = spans[0].size() == spans[1].size() &&
                          (spans[0].empty() || std::memcmp(spans[0].data(), spans[1].data(), spans[0].size() * sizeof(PolygonSpan)) == 0);
        if (!same || spans[0].capacity() != spans[1].capacity())
            return ctx.Fail("ellipse %u (%g, %g, %g, %g): orig %zu of %zu ours %zu of %zu spans, or other ones", seed, at[0], at[1],
                            at[2], at[3], spans[0].size(), spans[0].capacity(), spans[1].size(), spans[1].capacity());
    }
}

DIFF_TEST(GZBufferShapes_FillSpans, 0x9ce080)
{
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::vector<PolygonSpan> spans;
        std::mt19937 rng(seed + 95);
        for (int32_t y = Small(rng, -12, 4), end = y + Small(rng, 0, 30); y < end; ++y)
            if (rng() % 8) spans.push_back({y, int16_t(Small(rng, -20, 40)), int16_t(Small(rng, -20, 60))});
        if (seed % 4 == 3) std::shuffle(spans.begin(), spans.end(), rng);
        const cGZRect bounds = {Small(rng, -4, 6), Small(rng, -4, 8), Small(rng, 10, 40), Small(rng, 6, 20)};
        const uint32_t color = rng();
        const auto side = [&](auto &&fill) {
            return drawfx::Side(
                [&] {
                    gBuffer.Reset(1, 8, 8);
                    gBuffer.pixels.bounds = bounds;
                    gBuffer.failingLocks = seed % 9 == 0;
                },
                [&] { fill(); });
        };
        const auto orig = side([&] { ctx.Original<FillSpansFn>(0x9ce080)(&spans, gBuffer.Face(), color); });
        auto ours = side([&] { GZBufferShapesAdapters::FillSpans(&spans, nullptr, gBuffer.Face(), color); });
        ours.second.insert(ours.second.end(), orig.second.begin(), orig.second.end());
        if (!drawfx::Same(ctx, orig.first, ours.first, "FillSpans", seed, ours.second)) return;
    }
}

DIFF_TEST(GZBufferShapes_FillEllipse, 0x9ce250)
{
    GameHeap heap;
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed + 96);
        const int32_t left = Small(rng, -20, 40), top = Small(rng, -20, 30);
        const int32_t right = left + Small(rng, -3, 40), bottom = top + Small(rng, -3, 40);
        const uint32_t color = rng();
        const auto side = [&](FillEllipseFn fill) {
            return drawfx::Side(
                [&] {
                    gBuffer.Reset(1, 40, 30);
                    gBuffer.failingLocks = seed % 5 ? 0 : 1 + seed / 5 % 2;
                },
                [&] {
                    difftest::AllocationCounter heapCount;
                    fill(gBuffer.Face(), left, top, right, bottom, color);
                    heapCount.Stop();
                    Note("blocks left", uint32_t(heapCount.Blocks()));
                });
        };
        const auto orig = side(ctx.Original<FillEllipseFn>(0x9ce250));
        auto ours = side(&FillEllipse);
        ours.second.insert(ours.second.end(), orig.second.begin(), orig.second.end());
        if (!drawfx::Same(ctx, orig.first, ours.first, "FillEllipse", seed, ours.second)) return;
    }
}

DIFF_TEST(GZBufferShapes_ScanConvertAdapter, 0x9ce840)
{
    std::vector<PolygonSpan> direct, adapted;
    ScanConvertEllipse(&direct, 1.0f, 2.5f, 20.0f, 14.0f);
    GZBufferShapesAdapters::ScanConvertEllipse(&adapted, nullptr, 1.0f, 2.5f, 20.0f, 14.0f);
    ++ctx.cases;
    if (direct.empty() || direct.size() != adapted.size() ||
        std::memcmp(direct.data(), adapted.data(), direct.size() * sizeof(PolygonSpan)) != 0)
        ctx.Fail("the hook's entry point gives other spans");
}
