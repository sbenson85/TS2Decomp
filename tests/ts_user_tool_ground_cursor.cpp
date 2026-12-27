// Differential tests for the ground tools' cursor effect (src/ts/cTSUserToolGroundCursor.h, vtable 0xdfe584).
//
// Every tool is built by its own side's constructor and taken down by its own side's destructor. The base's slots that a
// helper calls run for real on each side, or are replaced in the tool's table to see which one is called and with what.
// The effect is a fake that logs what changes it; the world is tests/user_tool_object_fx.h's.
//
// Narrowings (docs/verification.md):
// 0x79ba13 narrowed: the byte at +1 of the placement handed to the effect is not compared; nothing sets it
// (0x79ba41 raises the version behind it alone).
#include "user_tool_made_fx.h"

#include "ts/cTSEffectsManager.h"
#include "ts/cTSUserToolGroundCursor.h"

#include <cstdint>
#include <cstring>

using namespace madefx;

namespace {

using GroundCursor = cTSUserToolGroundCursor;
using Adapters = cTSUserToolGroundCursorAdapters;

constexpr uint32_t kTrials = 2000;
constexpr int kToolSlots = 63;

const void *OwnVTable()
{
    static const GroundCursor probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolGroundCursor", GroundCursor::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

// ---- the effect ----

struct Effects {
    Plain cursor, next;
    bool running, hidden;
    fx::EffectsTransform placement;
};
Effects gEffects;

cITSVisualEffect *AsEffect(Plain &effect) { return reinterpret_cast<cITSVisualEffect *>(&effect); }

void LogPlacement(const char *what, const fx::EffectsTransform *placement)
{
    uint16_t version;
    std::memcpy(&version, reinterpret_cast<const uint8_t *>(placement) + 2, sizeof(version));
    Log("%s flags %u version %u: %s", what, placement->flags, version, Words(&placement->m, 13).c_str());
}

struct EffectTable : Table {
    EffectTable()
    {
        Refs(*this)
            .On(4, [](Plain *self, void *, uint32_t how) -> void { Log("%s stops %u", Name(self).c_str(), how); })
            .On(5, [](Plain *, void *) -> uint32_t { return fuzz::DirtyBool(gEffects.running); })
            .On(7, [](Plain *self, void *, uint32_t on) -> void { Log("%s suspended %u", Name(self).c_str(), on); })
            .On(8, [](Plain *self, void *, uint32_t on) -> void { Log("%s hidden %u", Name(self).c_str(), on); })
            .On(10, [](Plain *self, void *, const fx::EffectsTransform *placement) -> void {
                LogPlacement(Name(self).c_str(), placement);
            })
            .On(19, [](Plain *, void *, fx::EffectsTransform *out) -> void * {
                LogPlacement("asked with", out);
                std::memcpy(out, &gEffects.placement, sizeof(*out));
                return out;
            })
            .On(21, [](Plain *, void *) -> uint32_t { return fuzz::DirtyBool(gEffects.hidden); });
    }
};

void ResetEffects(Rng &rng)
{
    static EffectTable table;
    Place(gEffects.cursor, table, "cursor");
    Place(gEffects.next, table, "next");
    gEffects.running = rng.Chance(60);
    gEffects.hidden = rng.Chance(50);
    uint32_t words[sizeof(fx::EffectsTransform) / 4];
    words[0] = rng.Next() & 0xffff0007u;
    for (size_t i = 1; i < std::size(words); ++i) words[i] = Bits(rng.Quarter(-20, 160));
    std::memcpy(static_cast<void *>(&gEffects.placement), words, sizeof(words));
}

// A tool of the current side's, with an effect or without.
struct MadeCursor : Made<GroundCursor> {
    MadeCursor(difftest::Context &ctx, Rng &rng, uint32_t effectPercent = 80) : Made(ctx, 0x79b883, 0x79b8b2)
    {
        ResetEffects(rng);
        if (!rng.Chance(effectPercent)) return;
        gEffects.cursor.count.Add();
        Get()->mCursorEffect = AsEffect(gEffects.cursor);
    }
};

GroundCursorPos AnyPosition(Rng &rng)
{
    return {rng.Quarter(-2, 80), rng.Quarter(-2, 80), int32_t(rng.Below(5)) - 2};
}

// A member of the tool: `body(rng, call, tool)`; `call` takes the tool first.
template <class Ours, class Body>
void CompareCursor(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    const auto original = Original(ctx, rva, ours);
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        MadeCursor tool(ctx, rng);
        if (gSide) body(rng, [&](auto... args) { return std::invoke(ours, args...); }, tool);
        else body(rng, [&](auto... args) { return original(args...); }, tool);
        Log("holds %s", Name(tool->mCursorEffect).c_str());
    });
}

} // namespace

DIFF_TEST(GroundCursor_Constructor, 0x79b883)
{
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x79b883);
        const auto destroy = ctx.Original<void(__thiscall *)(void *)>(0x79b8b2);
        alignas(8) static uint8_t block[sizeof(GroundCursor) + 4];
        std::memset(block, 0xcd, sizeof(block));
        auto *const tool = reinterpret_cast<GroundCursor *>(block);
        const void *const made = gSide ? Adapters::Construct(tool, nullptr) : construct(block);
        Log("returns the block %d, table %d", made == block, HasTable(block, 0, GroundCursor::kVTable));
        Log("effect %s, past the end %s", Words(&tool->mCursorEffect, 1).c_str(), Words(tool + 1, 1).c_str());
        Log("base %u %d %d %u %s", tool->mRefCount, tool->mLastMouseX, tool->mLastMouseY, tool->mAptDoorObjectId,
            Words(&tool->mCursorPos, 3).c_str());
        if (gSide) Adapters::Destruct(tool, nullptr);
        else destroy(block);
    });
}
DIFF_TEST(GroundCursor_Destructor, 0x79b8b2)
{
    const auto destroy = ctx.Original<void(__thiscall *)(void *)>(0x79b8b2);
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x79b883);
    uint64_t released = 0;
    CompareSeeded(ctx, 2, 200, [&](Rng &rng) {
        ResetEffects(rng);
        alignas(8) static uint8_t block[sizeof(GroundCursor)];
        auto *const tool = reinterpret_cast<GroundCursor *>(block);
        if (gSide) Adapters::Construct(tool, nullptr);
        else construct(block);
        const bool withEffect = rng.Chance(70);
        // Without another reference of the test's: Finish logs what the count went down to.
        tool->mCursorEffect = withEffect ? AsEffect(gEffects.cursor) : nullptr;
        released += withEffect;
        if (gSide) Adapters::Destruct(tool, nullptr);
        else destroy(block);
        Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
    });
    fuzz::RequireOccurred(ctx, "a tool with an effect was destroyed", released, 20);
}
DIFF_TEST(GroundCursor_DeletingDestructor, 0x79b8ee)
{
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x79b883);
    CompareSides(ctx, 4, 200, [&](Rng &rng) {
        ResetEffects(rng);
        const difftest::AllocationCounter allocations;
        void *const block = ::operator new(sizeof(GroundCursor));
        auto *const tool = static_cast<GroundCursor *>(block);
        if (gSide) Adapters::Construct(tool, nullptr);
        else construct(block);
        if (rng.Chance(70)) tool->mCursorEffect = AsEffect(gEffects.cursor);
        // Slot 16; bit 0 alone says whether the block goes.
        const uint32_t flags = rng.Below(4);
        void **const table = *static_cast<void ***>(block);
        void *const result = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) ::operator delete(block, sizeof(GroundCursor));
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(GroundCursor_Shutdown, 0x79ba72)
{
    uint64_t stopped = 0, windows = 0;
    CompareCursor(ctx, 0x79ba72, &Adapters::Shutdown, 4, [&](Rng &rng, auto call, MadeCursor &tool) {
        if (rng.Chance(50)) {
            W().window.count.Add();
            tool->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&W().window);
            ++windows;
        }
        stopped += tool->mCursorEffect && gEffects.running;
        bool result;
        if (rng.Chance(50)) {
            result = tool.Slot<bool>(5); // as the game calls it
        } else {
            // The hook's entry must not go back through the table.
            tool.Replace(5, kToolSlots, [](void *, void *) -> bool { Die("tool", "5"); });
            if constexpr (std::is_invocable_v<decltype(call), GroundCursor *, void *>) result = call(tool.Get(), nullptr);
        }
        Log("answers %d, window %s", result, Name(tool->mSceneGraphWin).c_str());
    });
    fuzz::RequireOccurred(ctx, "a running effect was stopped", stopped, 100);
    fuzz::RequireOccurred(ctx, "a window was let go of", windows, 100);
}
DIFF_TEST(GroundCursor_ReplaceCursorEffect, 0x79ba03)
{
    CompareCursor(ctx, 0x79ba03, &GroundCursor::ReplaceCursorEffect, 6, [](Rng &rng, auto call, MadeCursor &tool) {
        // The base's slot 28 runs, or is seen being called; the effect itself comes from slot 25.
        tool.Replace(25, kToolSlots, [](void *, void *, const char *name, cITSVisualEffect **out) -> void {
            Log("creates %s in place of %s", name, Name(*out).c_str());
            gEffects.next.count.Add();
            *out = AsEffect(gEffects.next);
        });
        if (rng.Chance(50)) {
            tool.Replace(28, kToolSlots, [](void *self, void *, const char *name, cITSVisualEffect **slot) -> void {
                Log("replaces %s by %s in its own place %d", Name(*slot).c_str(), name,
                    slot == &static_cast<GroundCursor *>(self)->mCursorEffect);
            });
        }
        static constexpr const char *kNames[] = {"effect_a", "effect_b"};
        call(tool.Get(), rng.Pick(kNames));
    });
}
DIFF_TEST(GroundCursor_ShowCursorEffect, 0x79ba55)
{
    CompareCursor(ctx, 0x79ba55, &GroundCursor::ShowCursorEffect, 2,
                  [](Rng &, auto call, MadeCursor &tool) { call(tool.Get()); });
}
DIFF_TEST(GroundCursor_HideCursorEffect, 0x79b90d)
{
    CompareCursor(ctx, 0x79b90d, &GroundCursor::HideCursorEffect, 2,
                  [](Rng &, auto call, MadeCursor &tool) { call(tool.Get()); });
}
DIFF_TEST(GroundCursor_IsCursorEffectHidden, 0x79b92a)
{
    uint64_t shown = 0, none = 0;
    CompareCursor(ctx, 0x79b92a, &GroundCursor::IsCursorEffectHidden, 3, [&](Rng &, auto call, MadeCursor &tool) {
        const bool hidden = call(tool.Get());
        shown += !hidden;
        none += !tool->mCursorEffect;
        Log("hidden %d", hidden);
    });
    fuzz::RequireOccurred(ctx, "an effect was shown", shown, 100);
    fuzz::RequireOccurred(ctx, "there was no effect", none, 100);
}
DIFF_TEST(GroundCursor_SetCursorEffectPosition, 0x79b948)
{
    CompareCursor(ctx, 0x79b948, &GroundCursor::SetCursorEffectPosition, 500, [](Rng &rng, auto call, MadeCursor &tool) {
        if (rng.Chance(30)) {
            tool.Replace(26, kToolSlots, [](void *, void *, const fx::Vector3 *at, cITSVisualEffect *effect) -> void {
                Log("slot 26: %s at %s", Name(effect).c_str(), Words(at, 3).c_str());
            });
        }
        const fx::Vector3 position{rng.Quarter(-9, 99), rng.Quarter(-9, 99), rng.Quarter(-9, 99)};
        call(tool.Get(), &position);
    });
}
DIFF_TEST(GroundCursor_SetCursorEffectRotation, 0x79b939)
{
    CompareCursor(ctx, 0x79b939, &GroundCursor::SetCursorEffectRotation, 500, [](Rng &rng, auto call, MadeCursor &tool) {
        if (rng.Chance(30)) {
            tool.Replace(27, kToolSlots, [](void *, void *, const float *turn, cITSVisualEffect *effect) -> void {
                Log("slot 27: %s turned %s", Name(effect).c_str(), Words(turn, 4).c_str());
            });
        }
        const float turn[4] = {rng.Quarter(-1, 9), rng.Quarter(-1, 9), rng.Quarter(-1, 9), rng.Quarter(-1, 9)};
        call(tool.Get(), static_cast<const float *>(turn));
    });
}
DIFF_TEST(GroundCursor_SetCursorEffectScale, 0x79ba13)
{
    CompareCursor(ctx, 0x79ba13, &GroundCursor::SetCursorEffectScale, 500,
                  [](Rng &rng, auto call, MadeCursor &tool) { call(tool.Get(), rng.Quarter(-1, 40)); });
}
DIFF_TEST(GroundCursor_PlaceCursorEffect, 0x79b957)
{
    static bool noPools;
    static float wallHeight;
    Table database = T().worldDb;
    database.On(37, [](Plain *, void *) -> void * { return noPools ? nullptr : &W().pools; })
        // The kind 4 is what raises the corners about it (0x7e2630 asks for it by number).
        .On(58, [](Plain *, void *, const nTSWorld::WorldTile *tile) -> uint32_t {
            const uint32_t hash = TileHash(tile) + uint32_t(tile->segments);
            return Bit(W().deckTiles, hash) ? hash % 3 + 2 : 0u;
        })
        .On(71, [](Plain *, void *, const nTSWorld::WorldTile *tile) -> uint32_t { return fuzz::DirtyBool(tile->x < 15); })
        .On(95, [](Plain *, void *) -> float { return wallHeight; });
    uint64_t atPool = 0, atWall = 0, withoutPools = 0, raised = 0;
    CompareCursor(ctx, 0x79b957, &GroundCursor::PlaceCursorEffect, 1500, [&](Rng &rng, auto call, MadeCursor &tool) {
        W().worldDb.vt = database.Slots();
        noPools = rng.Chance(20);
        // Heights that need rounding, too.
        wallHeight = rng.Chance(50) ? 3.0f : 2.7f + float(rng.Below(1000)) * 0.0013f;
        W().deckTiles = rng.Chance(20) ? 0 : rng.Next() & (rng.Next() << 8 | rng.Next());
        tool.Replace(26, kToolSlots, [](void *, void *, const fx::Vector3 *at, cITSVisualEffect *effect) -> void {
            Log("%s at %s", Name(effect).c_str(), Words(at, 3).c_str());
        });
        const GroundCursorPos position = AnyPosition(rng);
        int32_t corner[3];
        raised += worldheights::VertexTouchesDeckFoundation(worldmath::RoundPositionToTileB(corner, &position.x));
        if (position.level < 0) {
            worldmath::TileQuadrant quarter{};
            worldmath::PositionToTileQuadrant(&quarter, &position.x);
            const bool deck = worldheights::IsDeckFoundationTile(&quarter);
            ++(noPools ? withoutPools : deck ? atPool : atWall);
        }
        call(tool.Get(), &position);
        Log("position %s", Words(&position, 3).c_str());
    });
    fuzz::RequireOccurred(ctx, "the cursor stood over a pool", atPool, 50);
    fuzz::RequireOccurred(ctx, "the cursor stood in a basement", atWall, 50);
    fuzz::RequireOccurred(ctx, "the world had no pools", withoutPools, 50);
    fuzz::RequireOccurred(ctx, "the cursor was raised over a foundation", raised, 50);
    fuzz::RequireOccurred(ctx, "the cursor was not raised", 2ull * ctx.cases - raised, 50);
}
