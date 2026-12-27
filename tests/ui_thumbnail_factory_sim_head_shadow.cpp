// Differential tests for cTSUIThumbnailFactorySimHeadShadow (lane 261225y): its life, the picture's key, the seven steps of
// its blur on their own, and whole pictures blurred. The fixture and the three routes:
// ui_thumbnail_factory_sim_head_fixture.h.
//
// Narrowings (what the caller guarantees):
// - 0x72e499, 0x72e043, 0x72dff8, 0x72e081, 0x72e4b4, 0x72e4d2, 0x72e0bf (the blur's steps): counts are at least 1. The
//   original's loops test at their end (0x72e4b0 and the like), so a count of 0 would go round 2^32 times.
// - 0x72e105 Render: pictures at least 32 pixels wide, so that the radius (0x72e1ae: the width / 32) is at least 1: with less
//   the original calls SumAlpha for 0 pixels (above). The service's pictures of a sim's head are 256 wide or the size asked
//   for by the interface. The buffer's getters are not compared by their count.
#include "ui_thumbnail_factory_sim_head_fixture.h"

#include "gz/cIGZBuffer.h"
#include "ui/cTSUIThumbnailFactorySimHead.h"

#include <new>
#include <vector>

using Shadow = cTSUIThumbnailFactorySimHeadShadow;

namespace simheadtest {
template <> struct Rvas<Shadow> {
    static constexpr uint32_t kConstruct = 0x72dfa0, kDestruct = 0x72dfbf, kCreate = 0x72e446;
    static constexpr unsigned kFaceCount = 2;
    static constexpr FaceTable kFaces[kFaceCount] = {{0, Shadow::kVTable, 12}, {0x10, Shadow::kFactoryVTable, 10}};
};
} // namespace simheadtest

namespace {

using namespace simheadtest;

const vtpair::Entry kPairs[] = {
    {"cTSUIThumbnailFactorySimHeadShadow", Shadow::kVTable, &Shadow::OwnVTable},
    {"cTSUIThumbnailFactorySimHeadShadow_factory", Shadow::kFactoryVTable, &Shadow::OwnFactoryVTable},
};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kFactoryFace = 0x10;

struct Peek : Shadow {
    using Shadow::mContext;
};
Peek &Fields(void *memory) { return *static_cast<Peek *>(memory); }

FAKE_IFACE(kPicture, 36, {6, "Lock", "u"}, {7, "Unlock", "u"}, {9, "GetWidth", ""}, {10, "GetHeight", ""},
           {34, "GetColorSurfaceBits", ""}, {35, "GetColorSurfaceStride", ""});

struct Shown {
    Fake picture, context;
    std::vector<uint32_t> pixels;
    void *out;
    alignas(8) uint8_t object[sizeof(Shadow)];
    Tables<Shadow> tables;
};
Shown gS;

void Build(uint32_t seed, bool sure)
{
    BuildWorld(seed, sure);
    drawfx::AddRange(gS.object, sizeof(gS.object), 0x71000000);
    drawfx::AddRange(&gS.out, sizeof(gS.out), 0x74000000);
    gS.out = nullptr;
    gS.context.Reset<kPlain>(213);
}

// `call` makes the call and notes what it answered.
template <class Call> void Compare(difftest::Context &ctx, const char *name, uint32_t seeds, Call call)
{
    HeapStands stands;
    CompareSides(ctx, name, seeds, {kOurs, kHooked}, [&](Route route, uint32_t seed) {
        drawfx::Cells cells;
        auto result = drawfx::Side(
            [&] {
                Build(seed, false);
                SetCells(cells);
                BuildObject<Shadow>(ctx, gS.object, route);
                gS.tables.Use(gS.object, route);
                Fields(gS.object).mRefCount = 5;
                drawfx::gLog.clear();
            },
            [&] {
                call(cells);
                Note("count", Fields(gS.object).mRefCount);
                CallSlot(gS.object, 0, 7, 0u); // the destructor
                NoteRefs();
            });
        std::erase_if(static_cast<std::vector<drawfx::Call> &>(result.first),
                      [](const drawfx::Call &c) { return c.iface == &kPicture && c.slot >= 9; });
        return result;
    });
}

// Pixels whose alphas are flat, noisy or cut out like a head.
std::vector<uint32_t> Pixels(std::mt19937 &rng, size_t count)
{
    std::vector<uint32_t> pixels(count);
    const uint32_t kind = rng() % 4;
    for (size_t i = 0; i < count; ++i) {
        const uint32_t alpha = kind == 0 ? 0xff : kind == 1 ? rng() & 0xff : (i / 7) % 3 == 0 ? 0 : 0xff - (kind == 3 ? rng() % 3 : 0);
        pixels[i] = alpha << 24 | (rng() & 0xffffff);
    }
    return pixels;
}

// A step of the blur over rows of pixels: `call` runs it and appends what it answered to the rows.
template <class Call> void CompareStep(difftest::Context &ctx, const char *name, Call call)
{
    for (const uint32_t seed : fuzz::Seeds(500)) {
        std::vector<uint32_t> results[2];
        for (const Route route : {kOriginal, kHooked}) {
            std::mt19937 rng(seed);
            const auto count = int32_t(1 + rng() % 40);
            std::vector<uint32_t> &result = results[route == kHooked];
            result = Pixels(rng, 4 * 48);
            const uint32_t answer = call(route, rng, result.data(), count);
            result.push_back(answer);
        }
        ++ctx.cases;
        for (size_t i = 0; i < results[0].size(); ++i)
            if (results[0][i] != results[1][i]) {
                ctx.Fail("%s seed %u: word %u: original %#x, ours %#x", name, seed, unsigned(i), results[0][i], results[1][i]);
                return;
            }
    }
}

} // namespace

// ---- construction ----

// The constructor, the destructor (0x72dfbf) and the deleting destructor (0x72dfd1), also by Release of each face.
DIFF_TEST(ThumbnailFactorySimHeadShadow_Life, 0x72dfa0)
{
    HeapStands stands;
    CompareSides(ctx, "Life", 100, {kOurs, kHooked}, [&](Route route, uint32_t seed) {
        return drawfx::Side([&] { Build(seed, false); }, [&] {
            void *const block = ::operator new(sizeof(Shadow));
            drawfx::AddRange(block, sizeof(Shadow), 0x73000000);
            BuildObject<Shadow>(ctx, block, route);
            NoteTables<Shadow>(block, route == kOurs);
            const auto *const words = static_cast<const uint32_t *>(block);
            for (unsigned i = 1; i < sizeof(Shadow) / 4; ++i)
                if (i != 4 && i != 0xc / 4) Note("built", {i, words[i]}); // not the tables nor the lock's block
            gS.tables.Use(block, route);
            if (gW.Chance(60)) Fields(block).mContext = To<cITSUIThumbnailFactoryContext>(&gS.context);
            Fields(block).mRefCount = 1;
            EndLife<Shadow>(ctx, block, route);
        });
    });
}

// The director's factory: a new object by its factory face, with no reference counted.
DIFF_TEST(ThumbnailFactorySimHeadShadow_Create, 0x72e446)
{
    HeapStands stands;
    CompareSides(ctx, "Create", 3, {kOurs, kHooked}, [&](Route route, uint32_t seed) {
        return drawfx::Side([&] { Build(seed, false); }, [&] {
            auto *const made = static_cast<uint8_t *>(Member<void *(__cdecl *)()>(ctx, route, Rvas<Shadow>::kCreate)());
            NoteTables<Shadow>(made - kFactoryFace, route != kOriginal);
            Note("count", Fields(made - kFactoryFace).mRefCount);
            Note("counted", CallSlot(made, 0, 1));
            Note("counted", CallSlot(made, 0, 2)); // the last: the object is gone
        });
    });
}

// ---- the picture's key ----

DIFF_TEST(ThumbnailFactorySimHeadShadow_ResolveKey, 0x72e4f5)
{
    uint32_t stored = 0, aged = 0, left = 0;
    Compare(ctx, "ResolveKey", 4000, [&](drawfx::Cells &cells) {
        if (gW.Chance(3)) cells.Set(gW.Chance(50) ? kGlobalsCell : kPersistCell, 0u);
        gW.persist.On(5, [](Fake &, const U *a) { return GiveIf(50, a[2], gW.outfit); });
        uint32_t key[4] = {gW.args(), gW.args(), gW.key, gW.args()};
        CallSlot<void>(gS.object, kFactoryFace, 7, static_cast<uint32_t *>(key));
        NoteKey("key", key);
        ++(key[0] != 0x856ddbac ? left : key[2] == gW.outfit.ret[22] << 8 ? stored : aged);
    });
    fuzz::RequireOccurred(ctx, "a key left alone", left, 100);
    fuzz::RequireOccurred(ctx, "the outfit's age", stored, 100);
    fuzz::RequireOccurred(ctx, "the neighbour's age", aged, 100);
}

// ---- the blur's steps ----

DIFF_TEST(ThumbnailFactorySimHeadShadow_SumAlpha, 0x72e499)
{
    CompareStep(ctx, "SumAlpha", [&](Route route, std::mt19937 &, uint32_t *rows, int32_t count) {
        return Member<decltype(&simhead::SumAlpha)>(ctx, route, 0x72e499)(rows, count);
    });
}

DIFF_TEST(ThumbnailFactorySimHeadShadow_BlurRowStart, 0x72e043)
{
    CompareStep(ctx, "BlurRowStart", [&](Route route, std::mt19937 &rng, uint32_t *rows, int32_t count) {
        const uint32_t edge = rng() & 0xff, sum = edge * uint32_t(count) + rng() % 5000, scale = 1 + rng() % 0x10000;
        return Member<decltype(&simhead::BlurRowStart)>(ctx, route, 0x72e043)(rows + 48, edge, rows, count, sum, scale);
    });
}

DIFF_TEST(ThumbnailFactorySimHeadShadow_BlurRowMiddle, 0x72dff8)
{
    CompareStep(ctx, "BlurRowMiddle", [&](Route route, std::mt19937 &rng, uint32_t *rows, int32_t count) {
        const uint32_t sum = rng() % 20000, scale = 1 + rng() % 0x10000;
        return Member<decltype(&simhead::BlurRowMiddle)>(ctx, route, 0x72dff8)(rows + 96, rows, rows + rng() % 9, count, sum, scale);
    });
}

DIFF_TEST(ThumbnailFactorySimHeadShadow_BlurRowEnd, 0x72e081)
{
    CompareStep(ctx, "BlurRowEnd", [&](Route route, std::mt19937 &rng, uint32_t *rows, int32_t count) {
        const uint32_t edge = rng() & 0xff, sum = rng() % 20000, scale = 1 + rng() % 0x10000;
        return Member<decltype(&simhead::BlurRowEnd)>(ctx, route, 0x72e081)(rows + 48, rows, edge, count, sum, scale);
    });
}

DIFF_TEST(ThumbnailFactorySimHeadShadow_AddRow, 0x72e4b4)
{
    CompareStep(ctx, "AddRow", [&](Route route, std::mt19937 &, uint32_t *rows, int32_t count) {
        Member<decltype(&simhead::AddRow)>(ctx, route, 0x72e4b4)(rows + 48, rows, count);
        return 0u;
    });
}

DIFF_TEST(ThumbnailFactorySimHeadShadow_AddRowTimes, 0x72e4d2)
{
    CompareStep(ctx, "AddRowTimes", [&](Route route, std::mt19937 &rng, uint32_t *rows, int32_t count) {
        Member<decltype(&simhead::AddRowTimes)>(ctx, route, 0x72e4d2)(rows + 48, rows, count, rng() % 12);
        return 0u;
    });
}

DIFF_TEST(ThumbnailFactorySimHeadShadow_BlurColumns, 0x72e0bf)
{
    CompareStep(ctx, "BlurColumns", [&](Route route, std::mt19937 &rng, uint32_t *rows, int32_t count) {
        for (int32_t i = 0; i < 48; ++i) rows[48 + i] &= 0xfffff;                                // the columns' sums
        for (int32_t i = 96; i < 4 * 48; ++i) rows[i] >>= 24;                                    // rows of means
        Member<decltype(&simhead::BlurColumns)>(ctx, route, 0x72e0bf)(rows, rows + 48, rows + 96, rows + 144, count, 1 + rng() % 0xf000);
        return 0u;
    });
}

// ---- pictures ----

DIFF_TEST(ThumbnailFactorySimHeadShadow_Render, 0x72e105)
{
    uint32_t blurred = 0;
    Compare(ctx, "Render", 400, [&](drawfx::Cells &) {
        const uint32_t width = 32 + gW.Below(gW.Chance(80) ? 60 : 260), height = gW.Below(gW.Chance(80) ? 90 : 260);
        const uint32_t row = width + (gW.Chance(50) ? 0 : gW.Below(9)); // rows may be longer than they show
        gS.pixels = Pixels(gW.args, size_t(row) * height + 1);
        gS.picture.Reset<kPicture>(220);
        gS.picture.Returns(6, World::Byte(gW.Chance(90), gW.args()));
        gS.picture.Returns(9, width);
        gS.picture.Returns(10, height);
        gS.picture.Returns(34, gS.pixels.data());
        gS.picture.Returns(35, row * 4);
        const uint32_t iid = gW.args();
        if (gW.Chance(85)) gS.picture.AddFace(iid, gS.picture);
        gW.thumbnails.On(15, [](Fake &, const U *a) { return GiveIf(90, a[2], gS.picture); });
        const uint32_t before = gS.pixels.back();
        const std::vector<uint32_t> shown = gS.pixels;
        NoteResult(CallSlot(gS.object, kFactoryFace, 9, gW.args(), gW.args(), iid, &gS.out));
        Note("out", Ptr(gS.out));
        Note("past the end", gS.pixels.back() == before);
        uint32_t hash = 2166136261u;
        for (const uint32_t pixel : gS.pixels) hash = (hash ^ pixel) * 16777619u;
        Note("pixels", hash);
        blurred += height != 0 && gS.pixels != shown;
    });
    fuzz::RequireOccurred(ctx, "a picture blurred", blurred, 300);
}
