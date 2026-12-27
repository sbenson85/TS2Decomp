// Differential tests for selling an object with everything it holds (src/ts/ObjectSale.h) and for the walls an elevator
// brings (src/ts/CornerObjectWalls.h).
//
// The rules about what may go, the objects' undo records and the footprint geometry run for real on each side
// (tests/user_tool_sale_fx.h). Compared: the answer, what happens to the objects and the walls in its order, the reasons
// filed, and the parent's record with its children.
//
// Narrowings (docs/verification.md):
// 0x6b06e7 narrowed: the link data of an object and of its neighbours can be read: 0x6b06fe and 0x6b0749 do not look at the
//   answer, and leave the ids unset without it. Only objects that link (0x67c17a, which reads the same data) are asked.
// 0x6b0a4d narrowed: how often an object's placement type is read (0x6b0a5b, 0x6b0a73) is not compared: a getter.
#include "user_tool_sale_fx.h"

#include "ts/CornerObjectWalls.h"
#include "ts/ObjectSale.h"
#include "ts/cTSUserToolUndoablePool.h"

#include <cstdint>

using namespace salefx;

namespace {

constexpr uint32_t kTrials = 4000;

// A record for the children to hang on, of a class that asks nothing of the world.
struct Parent : MadeRecord<cTSUserToolUndoablePool> {
    explicit Parent(difftest::Context &ctx) : MadeRecord(ctx, 0x6bf265, 0x6bf292) {}
    void LogState()
    {
        Log("parent:");
        LogRecordAndChildren(Get());
    }
};
cITSUserToolUndoManager *Manager() { return reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager); }

using SellFn = bool(__cdecl *)(ifaces::cTSObject *, cTSUserToolUndoable *, cITSUserToolUndoManager *, SnapState *);
using SellContentsFn = bool(__cdecl *)(ifaces::cTSObject *, cTSUserToolUndoable *, cTSUserToolUndoable *, bool,
                                       cITSUserToolUndoManager *, SnapState *);

SnapState *StateOrNull(Rng &rng) { return rng.Chance(75) ? State() : nullptr; }

void CountOutcomes(difftest::Context &ctx, bool wallsToo)
{
    fuzz::RequireOccurred(ctx, "a sale", gSale.sold, 100);
    fuzz::RequireOccurred(ctx, "a refusal", gSale.refused, 100);
    if (wallsToo) fuzz::RequireOccurred(ctx, "a wall taken down", gSale.wallsGone, 100);
}
void NoteAnswer(bool sold)
{
    Log("answers %d", sold);
    ++(sold ? gSale.sold : gSale.refused);
}

template <class Pick>
void CompareSale(difftest::Context &ctx, uint32_t rva, SellFn ours, bool wallsToo, Pick pick)
{
    SaleServices services;
    const auto original = ctx.Original<SellFn>(rva);
    CompareSeeded(ctx, 500, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            Parent parent(ctx);
            FakeObject *const object = pick(rng);
            NoteAnswer((gSide ? ours : original)(object, parent.Get(), Manager(), StateOrNull(rng)));
            parent.LogState();
        }
        LogLeft(allocations); // the reasons and the messages, as many on both sides
    });
    CountOutcomes(ctx, wallsToo);
}
void CompareContents(difftest::Context &ctx, uint32_t rva, SellContentsFn ours)
{
    SaleServices services;
    const auto original = ctx.Original<SellContentsFn>(rva);
    CompareSeeded(ctx, 300, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        Parent parent(ctx);
        cRZAutoRefCount<cTSUserToolUndoable> record;
        *record.AsPPVoid() = NewSaleRecord(WallRecord::kClassId);
        record->AddRef();
        record->mWorldDB = WorldOfTests();
        FakeObject *const object = AnyObject(rng);
        const bool keepsObject = rng.Chance(50);
        NoteAnswer((gSide ? ours : original)(object, parent.Get(), record.Get(), keepsObject, Manager(), StateOrNull(rng)));
        parent.LogState();
        LogRecordAndChildren(record.Get());
    });
    CountOutcomes(ctx, false);
}

FakeObject *LinkingObject(Rng &rng)
{
    const int first = int(rng.Below(kObjects));
    // It and those it reaches link; what they hold may not.
    const auto link = [](int id) { gSale.linkKind[id] = 1 + gSale.linkKind[id] % 7; };
    for (int id = first; id >= 0 && id < kObjects; id = gSale.linkSecond[id]) link(id);
    for (int id = first; id >= 0 && id < kObjects; id = gSale.linkFirst[id]) link(id);
    return &W().object[first];
}

} // namespace

// ==== for the sledgehammer ====

DIFF_TEST(ObjectSale_SellObject, 0x6b07b0) { CompareSale(ctx, 0x6b07b0, &objectsale::SellObject, true, &AnyObject); }
DIFF_TEST(ObjectSale_SellContents, 0x6afce0) { CompareContents(ctx, 0x6afce0, &objectsale::SellContents); }
DIFF_TEST(ObjectSale_SellElevator, 0x6b062a) { CompareSale(ctx, 0x6b062a, &objectsale::SellElevator, true, &AnyObject); }
DIFF_TEST(ObjectSale_SellLinkedObjects, 0x6b06e7)
{
    CompareSale(ctx, 0x6b06e7, &objectsale::SellLinkedObjects, true, &LinkingObject);
}

// ==== for the roof record ====

DIFF_TEST(ObjectSale_SellRoofObject, 0x6be03c)
{
    CompareSale(ctx, 0x6be03c, &objectsale::SellRoofObject, false, &AnyObject);
}
DIFF_TEST(ObjectSale_SellRoofObjectContents, 0x6bdf07) { CompareContents(ctx, 0x6bdf07, &objectsale::SellRoofObjectContents); }

// ==== about an object ====

namespace {

void CompareQuestion(difftest::Context &ctx, uint32_t rva, bool(__cdecl *ours)(ifaces::cTSObject *))
{
    SaleServices services;
    uint64_t answers[2] = {};
    const auto original = ctx.Original<bool(__cdecl *)(ifaces::cTSObject *)>(rva);
    CompareSeeded(ctx, 2, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        FakeObject *const object = rng.Chance(5) ? nullptr : AnyObject(rng);
        const bool answer = (gSide ? ours : original)(object);
        ++answers[answer];
        Log("answers %d", answer);
    });
    fuzz::RequireOccurred(ctx, "yes", answers[1], 100);
    fuzz::RequireOccurred(ctx, "no", answers[0], 100);
}

} // namespace

DIFF_TEST(ObjectSale_IsUnusedType70Or71, 0x6b0a4d) { CompareQuestion(ctx, 0x6b0a4d, &objectsale::IsUnusedType70Or71); }
DIFF_TEST(ObjectSale_IsPlacementType7B, 0x6b0a92) { CompareQuestion(ctx, 0x6b0a92, &objectsale::IsPlacementType7B); }

// ==== the walls of an elevator ====

DIFF_TEST(CornerObjectWalls_RemoveWallsOf, 0x6b04ff)
{
    SaleServices services;
    using Fn = void(__cdecl *)(ifaces::cTSObject *, WallRecord *);
    const auto original = ctx.Original<Fn>(0x6b04ff);
    CompareSeeded(ctx, 300, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        auto *const record = static_cast<WallRecord *>(NewSaleRecord(WallRecord::kClassId));
        record->AddRef();
        record->mWorldDB = WorldOfTests();
        FakeObject *const object = AnyObject(rng);
        object->multiTile = rng.Chance(90);
        W().tileObjects = int32_t(rng.Below(6));
        (gSide ? static_cast<Fn>(&cornerwalls::RemoveWallsOf) : original)(object, rng.Chance(10) ? nullptr : record);
        LogRecordAndChildren(record);
        record->Release();
    });
    fuzz::RequireOccurred(ctx, "a wall taken down", gSale.wallsGone, 300);
}
DIFF_TEST(CornerObjectWalls_ListWallsOf, 0x6a010d)
{
    SaleServices services;
    using Fn = bool(__cdecl *)(ifaces::cTSObject *, const int32_t *, const float *, cornerwalls::TileEdgeSegmentSet *);
    const auto original = ctx.Original<Fn>(0x6a010d);
    CompareSeeded(ctx, 300, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        FakeObject *const object = AnyObject(rng);
        const int32_t facing = int32_t(rng.Below(8));
        const float at[3] = {float(rng.Below(9)) + 0.5f, float(rng.Below(9)) + 0.5f, FromBits(int32_t(rng.Below(4)) - 1)};
        cornerwalls::TileEdgeSegmentSet walls;
        if (rng.Chance(30)) walls.insert(WallSegment{{1.0f, 2.0f, 0}, {2.0f, 2.0f, 0}});
        Log("answers %d", (gSide ? static_cast<Fn>(&cornerwalls::ListWallsOf) : original)(object, &facing, at,
                                                                                        rng.Chance(10) ? nullptr : &walls));
        for (const WallSegment &wall : walls) Log("  %s", Words(&wall, 6).c_str());
    });
}
DIFF_TEST(CornerObjectWalls_HasObjectWithWalls, 0x7ddae0)
{
    SaleServices services;
    using Fn = bool(__cdecl *)(const nTSWorld::WorldTile *, nTSWorld::cIWorldDB *);
    const auto original = ctx.Original<Fn>(0x7ddae0);
    uint64_t answers[2] = {};
    CompareSeeded(ctx, 2, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        const nTSWorld::WorldTile tile{int32_t(rng.Below(9)), int32_t(rng.Below(9)), int32_t(rng.Below(3)), 0xf};
        const bool answer = (gSide ? static_cast<Fn>(&cornerwalls::HasObjectWithWalls) : original)(&tile, WorldOfTests());
        ++answers[answer];
        Log("answers %d", answer);
    });
    fuzz::RequireOccurred(ctx, "yes", answers[1], 100);
    fuzz::RequireOccurred(ctx, "no", answers[0], 100);
}
DIFF_TEST(CornerObjectWalls_RemoveBareWall, 0x6bb7ae)
{
    SaleServices services;
    const auto original = ctx.Original<bool(__thiscall *)(WallRecord *, const WallSegment *)>(0x6bb7ae);
    uint64_t answers[2] = {};
    CompareSeeded(ctx, 100, 1000, [&](Rng &rng) {
        services.Reset(rng);
        auto *const record = static_cast<WallRecord *>(NewSaleRecord(WallRecord::kClassId));
        record->AddRef();
        for (uint32_t n = 1 + rng.Below(3); n; --n) {
            const float x = float(rng.Below(9)), y = float(rng.Below(9));
            const WallSegment wall{{x, y, 1}, {x + 1.0f, y, 1}};
            const bool answer =
                gSide ? cornerwalls::Adapters::RemoveBareWall(record, nullptr, &wall) : original(record, &wall);
            ++answers[answer];
            Log("answers %d", answer);
        }
        LogRecordAndChildren(record);
        record->Release();
    });
    fuzz::RequireOccurred(ctx, "there was one", answers[1], 100);
    fuzz::RequireOccurred(ctx, "there was none", answers[0], 50);
}
