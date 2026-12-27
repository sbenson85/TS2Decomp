// Differential tests for the tiled drawing of buffers (src/gz/TiledBlit.h): TileBlit (0x92c990) and BlitNinePieces
// (0x92c370). The buffers are fakes that write down what is drawn into them.
//
// Narrowings:
//   - 0x92c990: a tile without a width or a height is not run; the original divides by it (0x92caf8, 0x92cb07). Getters are
//     not logged (0x92c9d4, 0x92ca1e); what they answer shows in what is drawn.
//   - 0x92c370: the same for the pieces, which it hands on (as at 0x92c42b).
#include "ui_live_panel_fx.h"

#include "gz/TiledBlit.h"
#include "gz/cGZDrawContextAsBuffer.h"

#include <cstdint>
#include <random>
#include <string>
#include <vector>

using namespace livefx;

namespace {

constexpr uint32_t kTileBlit = 0x92c990, kNinePieces = 0x92c370;

std::string RectText(uint32_t address)
{
    if (!address) return "null";
    const auto &r = *reinterpret_cast<const cGZRect *>(address);
    return "[" + N(r.left) + "," + N(r.top) + "," + N(r.right) + "," + N(r.bottom) + "]";
}

struct Canvas : Obj {
    cGZRect bounds;
    bool transparent = false;
    Canvas(const std::string &label, const cGZRect &itsBounds) : Obj(label), bounds(itsBounds)
    {
        On<12, 0>([this](const uint32_t *) { return U(&bounds); });
        On<20, 3>([this](const uint32_t *a) {
            Log(name + ".FillRect(" + X(a[0]) + "," + RectText(a[1]) + "," + RectText(a[2]) + ")");
            return 0xabcdef00u | (a[0] & 1); // only al is the answer
        });
        On<21, 2>([](const uint32_t *a) { return 0x30201u + a[0] * 16 + a[1]; });
        On<25, 2>([this](const uint32_t *) { return 0xabcdef00u | (transparent ? 1u : 0u); });
        On<29, 4>([this](const uint32_t *a) {
            Log(name + ".Blt(" + NameOf(a[0]) + "," + RectText(a[1]) + "," + RectText(a[2]) + "," + RectText(a[3]) + ")");
            return 0u;
        });
        On<30, 3>([](const uint32_t *a) { return (a[0] & 0xff) << 16 | (a[1] & 0xff) << 8 | (a[2] & 0xff); });
        On<31, 4>([](const uint32_t *a) {
            for (int i = 0; i < 3; ++i) *reinterpret_cast<uint8_t *>(a[1 + i]) = static_cast<uint8_t>(a[0] >> (8 * i));
            return 1u;
        });
    }
};

// A canvas over a draw context, which draws the tiles itself.
struct ContextCanvas : Canvas {
    Obj asBuffer{"asBuffer"}, context{"context"};
    explicit ContextCanvas(const cGZRect &itsBounds) : Canvas("target", itsBounds)
    {
        faces[cIGZDrawContextAsBuffer::kIid] = &asBuffer;
        asBuffer.On<4, 0>([this](const uint32_t *) { return U(&context); });
        asBuffer.On<9, 1>([](const uint32_t *a) { return Log("SetColorFromShader(" + NameOf(a[0]) + ")"), 0u; });
        context.On<3, 0>([](const uint32_t *) { return Log("PushTransform"), 0u; });
        context.On<5, 1>([](const uint32_t *a) { return Log("IntersectClip(" + RectText(a[0]) + ")"), 0u; });
        context.On<9, 0>([](const uint32_t *) { return Log("PopTransform"), 0u; });
        context.On<40, 5>([](const uint32_t *a) {
            Log("DrawTextureClipped(" + NameOf(a[0]) + "," + RectText(a[1]) + "," + RectText(a[2]) + "," +
                N(static_cast<int32_t>(a[3])) + "," + N(static_cast<int32_t>(a[4])) + ")");
            return 0u;
        });
        context.On<41, 0>([](const uint32_t *) { return Log("Flush"), 0u; });
    }
};

int32_t Within(std::mt19937 &rng, int32_t low, int32_t high)
{
    return low + static_cast<int32_t>(rng() % static_cast<uint32_t>(high - low + 1));
}

struct Case {
    cGZRect target, source, tile, to, clip;
    int32_t offsetX = 0, offsetY = 0;
    bool isClipped = false, isContext = false, transparent = false;
};

std::vector<std::string> Draw(difftest::Context &ctx, Route route, const Case &c)
{
    gLog.clear();
    Canvas source("source", c.source), plain("target", c.target);
    ContextCanvas overContext(c.target);
    source.transparent = c.transparent;
    Canvas &target = c.isContext ? overContext : plain;
    const uint32_t drawn = CallFree<uint32_t>(ctx, route, kTileBlit, &target, &source, &c.tile, &c.to, c.offsetX, c.offsetY,
                                              c.isClipped ? &c.clip : nullptr);
    Log("answer " + N(static_cast<int32_t>(drawn & 0xff)) + ", references " + N(overContext.asBuffer.refs));
    return gLog;
}

void CompareCase(difftest::Context &ctx, const std::string &what, const Case &c, const std::string &expected)
{
    const std::vector<std::string> original = Draw(ctx, Route::kOriginal, c), ours = Draw(ctx, Route::kHooked, c);
    SameLogs(ctx, what, original, ours);
    if (expected.empty()) return;
    ++ctx.cases;
    if (original.front() != expected) ctx.Fail("%s: the original does '%s'", what.c_str(), original.front().c_str());
}

} // namespace

DIFF_TEST(TiledBlit_Tiles, 0x92c990)
{
    const cGZRect screen = {0, 0, 40, 30}, picture = {0, 0, 16, 16};
    CompareCase(ctx, "one tile", {screen, picture, {2, 3, 10, 9}, {5, 6, 13, 12}, {}},
                "target.Blt(source,[2,3,10,9],[5,6,13,12],null)");
    CompareCase(ctx, "cut by the clip", {screen, picture, {2, 3, 10, 9}, {5, 6, 13, 12}, {7, 0, 12, 40}, 0, 0, true},
                "");
    CompareCase(ctx, "over a context", {screen, picture, {2, 3, 10, 9}, {5, 6, 13, 12}, {}, 3, 4, false, true},
                "SetColorFromShader(source)");
    CompareCase(ctx, "over a context, clipped", {screen, picture, {2, 3, 10, 9}, {5, 6, 13, 12}, {1, 2, 3, 4}, 3, 4, true, true},
                "SetColorFromShader(source)");
    for (const bool transparent : {false, true}) {
        for (int32_t x = -1; x <= 17; ++x) {
            for (int32_t y = -1; y <= 17; ++y) {
                Case c{screen, {0, 0, 16, 16}, {x, y, x + 1, y + 1}, {5, 6, 13, 12}, {7, 0, 12, 40}};
                c.isClipped = (x & 1) != 0;
                c.isContext = (y & 1) != 0;
                c.transparent = transparent;
                CompareCase(ctx, "a pixel at " + N(x) + "," + N(y), c, "");
            }
        }
    }
    CompareCase(ctx, "a pixel", {screen, picture, {2, 3, 3, 4}, {5, 6, 13, 12}, {}},
                "target.FillRect(0x240203,[5,6,13,12],null)");

    int drawn = 0;
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        std::mt19937 rng(seed * 7919u + 3);
        Case c;
        c.target = {0, 0, Within(rng, 1, 40), Within(rng, 1, 40)};
        c.source = picture;
        const int32_t width = Within(rng, 1, 9), height = Within(rng, 1, 9);
        const int32_t left = Within(rng, 0, 7), top = Within(rng, 0, 7);
        c.tile = {left, top, left + width, top + height};
        const int32_t toLeft = Within(rng, -20, 45), toTop = Within(rng, -20, 45);
        c.to = {toLeft, toTop, toLeft + Within(rng, -2, 40), toTop + Within(rng, -2, 40)};
        const int32_t clipLeft = Within(rng, -20, 40), clipTop = Within(rng, -20, 40);
        c.clip = {clipLeft, clipTop, clipLeft + Within(rng, -2, 40), clipTop + Within(rng, -2, 40)};
        c.isClipped = rng() % 2 != 0;
        c.isContext = rng() % 8 == 0;
        if (rng() % 2) c.offsetX = Within(rng, -25, 25);
        if (rng() % 2) c.offsetY = Within(rng, -25, 25);
        CompareCase(ctx, "tiles " + N(static_cast<int32_t>(seed)), c, "");
        drawn += gLog.size() > 2;
    }
    ++ctx.cases;
    if (drawn < 1000) ctx.Fail("only %d cases with more than one tile", drawn);
}

DIFF_TEST(TiledBlit_NinePieces, 0x92c370)
{
    int withMiddle = 0;
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed * 104729u + 11);
        const cGZRect bounds = {0, 0, 60, 60};
        const int32_t width = Within(rng, 1, 8), height = Within(rng, 1, 8);
        const int32_t left = seed % 3 ? 0 : Within(rng, 0, 5), top = seed % 3 ? 0 : Within(rng, 0, 5);
        const cGZRect piece = {left, top, left + width, top + height};
        const int32_t toLeft = Within(rng, 0, 20), toTop = Within(rng, 0, 20);
        const cGZRect to = {toLeft, toTop, toLeft + Within(rng, 0, 38), toTop + Within(rng, 0, 38)};
        const bool drawMiddle = rng() % 2 != 0;
        std::vector<std::string> logs[2];
        for (const Route route : {Route::kOriginal, Route::kHooked}) {
            gLog.clear();
            Canvas target("target", bounds), source("source", bounds);
            const uint32_t answer =
                CallFree<uint32_t>(ctx, route, kNinePieces, &target, &source, &piece, &to, static_cast<uint32_t>(drawMiddle));
            Log("answer " + N(static_cast<int32_t>(answer & 0xff)));
            logs[route == Route::kHooked] = gLog;
        }
        SameLogs(ctx, "frame " + N(static_cast<int32_t>(seed)), logs[0], logs[1]);
        withMiddle += drawMiddle && logs[0].size() > 20;
    }
    ++ctx.cases;
    if (withMiddle < 50) ctx.Fail("only %d frames with a middle", withMiddle);
}
