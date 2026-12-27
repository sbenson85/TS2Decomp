// Differential tests for the terrain tools' brush (src/ts/cTSUserToolTerrainBrush.h, vtable 0xdfe7b0) and the loading of its
// image. The world: tests/user_tool_terrain_fx.h.
//
// Each side's brush is built by its own constructor. What a brush does to a vertex is a stand-in that logs the vertex and
// its sample and says whether it changed; the turned corners and the rows' spans are seen through the vertices it visits.
// Slot 7 is in tests/small_virtuals_slots.cpp.
//
// Narrowings (docs/verification.md):
// 0x79bd99 and 0x79c2ad narrowed: a stamp covers at most 200 rows, the length of the two lists on the stack (0x79bf5b). The
//   tools' brushes are at most 10 tiles of 4 vertices.
#include "user_tool_terrain_fx.h"

#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <new>

using namespace terrainfx;

#define BRUSH_TABLES(X) X(TerrainBrushVt, "??_7cTSUserToolTerrainBrush@@6B@", 0xdfe7b0)
VTFACES_TABLES(BRUSH_TABLES);

namespace {

using Brush = cTSUserToolTerrainBrush;
using Adapters = cTSUserToolTerrainBrushAdapters;

const vtpair::Entry kPairs[] = {BRUSH_TABLES(TERRAINFX_PAIR)};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kTrials = 1500;
constexpr int kBrushWords = int(sizeof(Brush) / 4);

using MadeBrush = madefx::Made<Brush>;

// The brush word by word: its action is a code address of the side's, its mask goes by name.
void LogBrush(const Brush *brush)
{
    Log("table %d mask %s", HasTable(brush, 0, Brush::kVTable), Name(brush->mBrush.mMask.Get()).c_str());
    const auto *const words = reinterpret_cast<const uint32_t *>(brush);
    for (int i = 1; i < kBrushWords; ++i) {
        if (i != 8 && i != 9) Log("+%#x %08x", i * 4, words[i]);
    }
}

// How the stand-in for an action answers.
struct Visits {
    uint32_t changes; // bit (hash of the vertex)
    uint64_t changed, unchanged;
};
Visits gVisits;

uint32_t __fastcall Visit(Brush *, void *, int32_t x, int32_t y, Brush::Brush *brush)
{
    const bool changes = Bit(gVisits.changes, uint32_t(x * 3 + y * 5));
    ++(changes ? gVisits.changed : gVisits.unchanged);
    Log("vertex %d %d sample %u", x, y, brush->mSample);
    return fuzz::DirtyBool(changes);
}
void SetAction(Brush *brush)
{
    auto *const code = &Visit;
    std::memcpy(static_cast<void *>(&brush->mBrush.mAction), &code, sizeof(code));
}

bool InitBrush(difftest::Context &ctx, Brush *brush, uint32_t scale, int32_t minX, int32_t minY, int32_t maxX, int32_t maxY)
{
    return CallSide(ctx, 0x79c45b, &Brush::InitBrush, brush, scale, minX, minY, maxX, maxY);
}

enum class Turn { None, Any };

// Stamps with a brush of any size on a lot of any size, some of them over its edges.
void CompareStamps(difftest::Context &ctx, size_t outcomes, Turn turn)
{
    gVisits = {};
    uint64_t square = 0, clipped = 0;
    TerrainServices services;
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        gVisits.changes = rng.Next() ^ (rng.Next() << 12);
        if (rng.Chance(20)) gVisits.changes = 0;
        MadeBrush brush(ctx, 0x79bc7c, 0x79bcb0);
        const uint32_t scale = 1u << rng.Below(3);
        const int32_t minX = int32_t(rng.Below(6)) - 2, minY = int32_t(rng.Below(6)) - 2;
        const int32_t maxX = minX + 1 + int32_t(rng.Below(20)), maxY = minY + 1 + int32_t(rng.Below(20));
        InitBrush(ctx, brush.Get(), scale, minX, minY, maxX, maxY);
        brush->mBrush.mMask = AsBuffer(G().mask);
        SetAction(brush.Get());
        for (uint32_t n = 1 + rng.Below(2); n; --n) {
            brush->mBrush.mSize = rng.Chance(50) ? float(rng.Below(3)) * 4.5f + 1.0f : 0.5f + float(rng.Below(80)) * 0.125f;
            brush->mBrush.mAngle = turn == Turn::None ? 0.0f : float(int32_t(rng.Below(200)) - 100) * 0.0625f;
            const Brush::Point at{float(minX) + rng.Quarter(-2, 4 * uint32_t(maxX - minX + 4)) + float(rng.Below(8)) * 0.03125f,
                                  float(minY) + rng.Quarter(-2, 4 * uint32_t(maxY - minY + 4)) + float(rng.Below(8)) * 0.03125f};
            square += G().mask.width == G().mask.height;
            clipped += at.x < float(minX) || at.y < float(minY) || at.x > float(maxX) || at.y > float(maxY);
            CallSide(ctx, 0x79bd09, &Brush::ApplyAt, brush.Get(), &at);
            LogBrush(brush.Get());
        }
        Log("locked %d", G().mask.locked);
    });
    fuzz::RequireOccurred(ctx, "a vertex was changed", gVisits.changed, 1000);
    fuzz::RequireOccurred(ctx, "a vertex was not", gVisits.unchanged, 1000);
    fuzz::RequireOccurred(ctx, "a mask was square", square, 100);
    fuzz::RequireOccurred(ctx, "the brush was over the edge", clipped, 100);
}

} // namespace

DIFF_TEST(TerrainBrush_Constructor, 0x79bc7c)
{
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x79bc7c);
        alignas(8) static uint8_t block[sizeof(Brush) + 4];
        std::memset(block, 0xcd, sizeof(block));
        auto *const brush = reinterpret_cast<Brush *>(block);
        const void *const made = gSide ? Adapters::Construct(brush, nullptr) : construct(block);
        Log("returns the block %d, action %s", made == block, Words(&brush->mBrush.mAction, 1).c_str());
        LogBrush(brush);
        Log("past the end %s", Words(brush + 1, 1).c_str());
    });
}
DIFF_TEST(TerrainBrush_Destructor, 0x79bcb0)
{
    const auto destroy = ctx.Original<void(__thiscall *)(void *)>(0x79bcb0);
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x79bc7c);
    uint64_t released = 0;
    CompareSides(ctx, 3, 100, [&](Rng &rng) {
        static Table table;
        Refs(table);
        ResetMask(rng, table);
        alignas(8) static uint8_t block[sizeof(Brush)];
        auto *const brush = reinterpret_cast<Brush *>(block);
        if (gSide) Adapters::Construct(brush, nullptr);
        else construct(block);
        brush->mBrushInitialized = rng.Chance(60);
        const bool withMask = rng.Chance(60);
        if (withMask) brush->mBrush.mMask = AsBuffer(G().mask);
        released += withMask;
        if (gSide) Adapters::Destruct(brush, nullptr);
        else destroy(block);
        Log("table %d initialised %d", HasTable(block, 0, Brush::kVTable), brush->mBrushInitialized);
    });
    fuzz::RequireOccurred(ctx, "a mask was let go of", released, 20);
}
// The hook's entry frees the block when bit 0 of the flags says so, with its size.
DIFF_TEST(TerrainBrush_DeletingDestructor, 0x79bcea)
{
    const auto destroy = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x79bcea);
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x79bc7c);
    shape::DeleteRecorder deletes;
    CompareSides(ctx, 8, 200, [&](Rng &rng) {
        static Table table;
        Refs(table);
        ResetMask(rng, table);
        void *const block = ::operator new(sizeof(Brush));
        auto *const brush = static_cast<Brush *>(block);
        if (gSide) Adapters::Construct(brush, nullptr);
        else construct(block);
        if (rng.Chance(50)) brush->mBrush.mMask = AsBuffer(G().mask);
        const uint32_t flags = rng.Below(4);
        deletes.Begin();
        const void *const result = gSide ? Adapters::DeletingDestructor(brush, nullptr, flags) : destroy(block, flags);
        deletes.End();
        Log("flags %u returns the block %d", flags, result == block);
        for (int i = 0; i < deletes.Count(); ++i) {
            Log("frees the block %d of %u bytes", deletes.At(i).block == block, deletes.At(i).size);
        }
        const bool freed = deletes.Count() != 0;
        deletes.Release();
        if (!freed) ::operator delete(block, sizeof(Brush));
    });
}
DIFF_TEST(TerrainBrush_InitBrush, 0x79c45b)
{
    uint64_t again = 0;
    TerrainServices services;
    CompareSeeded(ctx, 300, 500, [&](Rng &rng) {
        services.Reset(rng);
        MadeBrush brush(ctx, 0x79bc7c, 0x79bcb0);
        if (rng.Chance(40)) brush->mBrush.mMask = AsBuffer(G().mask);
        for (uint32_t n = 1 + rng.Below(2); n; --n) {
            const uint32_t scale = 1 + rng.Below(6);
            const auto corner = [&rng] { return int32_t(rng.Below(60)) - 20; };
            again += brush->mBrushInitialized;
            const int32_t minX = corner(), minY = corner(), maxX = corner(), maxY = corner();
            Log("answers %d", InitBrush(ctx, brush.Get(), scale, minX, minY, maxX, maxY));
            Log("action %s", Words(&brush->mBrush.mAction, 1).c_str());
            LogBrush(brush.Get());
        }
    });
    fuzz::RequireOccurred(ctx, "a brush was initialised twice", again, 100);
}
DIFF_TEST(TerrainBrush_ApplyAt, 0x79bd09) { CompareStamps(ctx, 1000, Turn::None); }
DIFF_TEST(TerrainBrush_Stamp, 0x79bd99) { CompareStamps(ctx, 1000, Turn::Any); }
// Seen through the vertices of a turned brush.
DIFF_TEST(TerrainBrush_TurnedCorners, 0x79c1a8) { CompareStamps(ctx, 1000, Turn::Any); }
DIFF_TEST(TerrainBrush_FindSpans, 0x79c2ad) { CompareStamps(ctx, 1000, Turn::Any); }

// ---- the image ----

namespace {
struct Images {
    Plain manager, resource;
    bool found, converts;
};
Images gImages;
} // namespace

DIFF_TEST(TerrainBrush_LoadBrushImage, 0x79c548)
{
    static Table managers = [] {
        Table table;
        table.On(3, [](Plain *, void *, const uint32_t *key, uint32_t iid, void **out, uint32_t flags,
                       uint32_t reserved) -> uint32_t {
            Log("resource %s as %#x, %s, %u %u", Words(key, 4).c_str(), iid, Name(*out).c_str(), flags, reserved);
            if (gImages.found) {
                gImages.resource.count.Add();
                *out = &gImages.resource;
            }
            return fuzz::DirtyBool(gImages.found);
        });
        return table;
    }();
    static Table resources = [] {
        Table table;
        Refs(table).On(4, [](Plain *, void *, uint32_t iid, void **out) -> uint32_t {
            Log("buffer as %#x into %s, old one counted %d", iid, Name(*out).c_str(), W().message.count.refs);
            if (gImages.converts) {
                G().mask.count.Add();
                *out = &G().mask;
            }
            return fuzz::DirtyBool(gImages.converts);
        });
        return table;
    }();
    static Table masks;
    Refs(masks);
    const auto original = ctx.Original<bool(__cdecl *)(uint32_t, cIGZBuffer **, uint32_t)>(0x79c548);
    const Cell manager(0x10cc2d8, &gImages.manager);
    uint64_t replaced = 0;
    CompareSeeded(ctx, 20, 300, [&](Rng &rng) {
        ResetMask(rng, masks);
        Place(gImages.manager, managers, "manager");
        Place(gImages.resource, resources, "resource");
        gImages.found = rng.Chance(75);
        gImages.converts = rng.Chance(75);
        // Any counted object does for the image that is let go of.
        cIGZBuffer *image = nullptr;
        if (rng.Chance(60)) {
            W().message.count.Add();
            image = reinterpret_cast<cIGZBuffer *>(&W().message);
        }
        replaced += image && gImages.found;
        const uint32_t instance = rng.Next(), flags = rng.Below(4);
        Log("answers %d", gSide ? LoadBrushImage(instance, &image, flags) : original(instance, &image, flags));
        Log("image %s", Name(image).c_str());
    });
    fuzz::RequireOccurred(ctx, "an image was replaced", replaced, 50);
}
