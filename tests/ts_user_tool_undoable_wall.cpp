// Differential tests for the undo records of walls and awnings (src/ts/cTSUserToolUndoableWall.h, vtables 0xdebf5c and
// 0xdebfc4, and cTSUserToolUndoableAwning.h, 0xdec10c and 0xdec174). PlacePost is in tests/ts_user_tool_undoable_floors.cpp.
//
// For the members that the wall tools call, both sides build and destroy a record with the original's constructor and
// destructor and only the member under test differs; the members call each other and the wall rules for real on each side.
// The lifecycle and the slots have records of the side's own, called through their own tables. The world:
// tests/wall_placement_fx.h, and what the records tell of a change (ChangeWorld below).
//
// Compared: the answer, what is changed in the world in its order, the reports filed and the records afterwards.
#include "user_tool_undoable_fx.h"
#include "wall_placement_fx.h"

#include "sg/DetailObject.h"
#include "sg/cAwningManager.h"
#include "sg/cDisplayListCensorRenderStrategy.h"
#include "world/WorldMessageData.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <string>

using namespace wallfx;

namespace {

// Several calls on one record.
template <class Ours, class Body>
void CompareRecord(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    CompareWalls(ctx, rva, ours, outcomes, [&](Rng &rng, auto call) {
        WallRecords records(ctx, rng);
        for (uint32_t n = 1 + rng.Below(3); n; --n) body(rng, call, records);
        records.LogBoth();
    });
}
// Members that take a vertex and a part, or a vertex alone.
void ComparePost(difftest::Context &ctx, uint32_t rva, void (WallRecord::*ours)(const LayerVertex *, const uint32_t *))
{
    CompareRecord(ctx, rva, ours, 500, [](Rng &rng, auto call, WallRecords &records) {
        const LayerVertex vertex = AnyVertex(rng);
        const uint32_t id = AnyWallId(rng);
        call(records.walls.Get(), &vertex, &id);
    });
}
void CompareVertex(difftest::Context &ctx, uint32_t rva, void (WallRecord::*ours)(const LayerVertex *), size_t outcomes)
{
    CompareRecord(ctx, rva, ours, outcomes, [](Rng &rng, auto call, WallRecords &records) {
        const LayerVertex vertex = AnyVertex(rng);
        call(records.walls.Get(), &vertex);
    });
}
void CompareSegment(difftest::Context &ctx, uint32_t rva, bool (WallRecord::*ours)(const WallSegment *))
{
    CompareRecord(ctx, rva, ours, 500, [](Rng &rng, auto call, WallRecords &records) {
        const WallSegment segment = AnyWall(rng);
        Log("answer %d", call(records.walls.Get(), &segment));
    });
}

const vtpair::Entry kPairs[] = {
    {"cTSUserToolUndoableWall", WallRecord::kVTable, &undofx::OwnVTable<WallRecord, 0>},
    {"cTSUserToolUndoableWall +4", WallRecord::kMessageVTable, &undofx::OwnVTable<WallRecord, 4>},
    {"cTSUserToolUndoableAwning", AwningRecord::kVTable, &undofx::OwnVTable<AwningRecord, 0>},
    {"cTSUserToolUndoableAwning +4", AwningRecord::kMessageVTable, &undofx::OwnVTable<AwningRecord, 4>},
};
REGISTER_VT_PAIRS(kPairs);

enum Slot { kDo = 5, kTotalCost = 13, kDeletingDestructor = 18, kDoSelf = 20, kUndoSelf = 21, kRedoSelf = 22, kCommitSelf = 23 };

// ---- who is told of a change ----

constexpr uint32_t kAwningsUpdated = 0xf057c9ab;
constexpr uint32_t kPoolWall = 0x1d; // worldcatalog::IsUnidentifiedWallId

struct ChangeFakes {
    Plain poolManager, awningManager, displayList, strategy, gameStrategy;
    bool noDisplayList, noStrategy, otherStrategy;
};
ChangeFakes gChange;

struct ChangeTables {
    Table scene = WallT().scene, walling = WallT().walling, messageServer = T().messageServer;
    Table simulator = T().simulator;
    Table poolManager, awningManager, displayList, strategy, gameStrategy;

    ChangeTables()
    {
        scene.On(36, [](Plain *, void *) -> void * { return &gChange.poolManager; })
            .On(65, [](Plain *, void *) -> void * { return &gChange.awningManager; });
        walling.On(38, [](Plain *, void *) -> void { Log("rooms changed"); });
        simulator.On(44, [](Plain *, void *, uint32_t kind, int32_t delta) -> void {
            Log("funds of kind %u change by %d", kind, delta);
        });
        messageServer.On(3, [](Plain *, void *, cIGZMessage2Standard *message) -> bool {
            if (message->GetType() != kAwningsUpdated) {
                LogMessage("send", message);
                return true;
            }
            const auto *const data = static_cast<const nTSWorld::cAwningUpdateData *>(message->GetIGZUnknown());
            Log("awnings updated, on %zu tiles, data %d %d", data->mTiles.size(), message->HasData1(), message->HasData2());
            for (const nTSWorld::WorldCell &tile : data->mTiles) Log("  %d %d %d", tile.x, tile.y, tile.level);
            message->AddRef(); // Finish() looks at the count
            W().posted.push_back(message);
            return true;
        });
        poolManager.On(7, [](Plain *, void *) -> void { Log("pools are out of date"); });
        awningManager.On(9, [](Plain *, void *, uint32_t level, const nTSWorld::WorldCellList *tiles) -> void {
            Log("awnings of level %d drawn again on %zu tiles", int32_t(level), tiles->size());
            for (const nTSWorld::WorldCell &tile : *tiles) Log("  %d %d %d", tile.x, tile.y, tile.level);
        });
        displayList.On(42, [](Plain *, void *) -> void * { return gChange.noStrategy ? nullptr : &gChange.strategy; });
        strategy.On(0, [](Plain *, void *, uint32_t iid, void **out) -> bool {
            Log("strategy interface %#x", iid);
            if (gChange.otherStrategy) return false;
            gChange.gameStrategy.count.Add();
            *out = &gChange.gameStrategy;
            return true;
        });
        Refs(gameStrategy).On(6, [](Plain *, void *) -> void { Log("strategy is out of date"); });
    }
};
void *__cdecl StandDetailObject() { return gChange.noDisplayList ? nullptr : &gChange.displayList; }

struct ChangeWorld {
    WallServices walls;
    shape::StandIn detailObject{0xaead80, &nGZSceneGraph::GetDetailObject, &StandDetailObject};

    void Reset(Rng &rng)
    {
        static ChangeTables tables;
        walls.Reset(rng);
        W().sceneSystem.vt = tables.scene.Slots();
        W().messageServer.vt = tables.messageServer.Slots();
        W().simulator.vt = tables.simulator.Slots();
        F().walling.vt = tables.walling.Slots();
        Place(gChange.poolManager, tables.poolManager, "poolmanager");
        Place(gChange.awningManager, tables.awningManager, "awningmanager");
        Place(gChange.displayList, tables.displayList, "displaylist");
        Place(gChange.strategy, tables.strategy, "strategy");
        Place(gChange.gameStrategy, tables.gameStrategy, "gamestrategy");
        gChange.noDisplayList = rng.Chance(10);
        gChange.noStrategy = rng.Chance(10);
        gChange.otherStrategy = rng.Chance(10);
    }
};

struct MadeWalls : undofx::MadeRecord<WallRecord> {
    explicit MadeWalls(difftest::Context &ctx) : MadeRecord(ctx, 0x6baf1e, 0x6bafab) {}
};
struct MadeAwnings : undofx::MadeRecord<AwningRecord> {
    explicit MadeAwnings(difftest::Context &ctx) : MadeRecord(ctx, 0x6bccb9, 0x6bcce3) {}
};

// Walls and posts as the tools leave them in a record.
void FillWalls(Rng &rng, WallRecord &record)
{
    record.mMode = static_cast<WallRecord::Mode>(rng.Chance(15) ? 0 : 1 + rng.Below(2));
    record.mRefundsFullPrice = rng.Chance(30);
    // Many records are of fences alone.
    static constexpr uint32_t kFences[] = {2, 3, 4, 8, 9, 10};
    const bool onlyFences = rng.Chance(40);
    for (uint32_t n = rng.Below(4); n; --n) {
        const WallSegment segment = AnyWall(rng);
        const uint32_t id = onlyFences ? rng.Pick(kFences) : rng.Chance(15) ? kPoolWall : AnyWallId(rng);
        const WorldName pattern{rng.Pick(kPatterns)}, other{rng.Pick(kPatterns)};
        record.mWalls.push_back(WallRecord::Wall(&segment, &id, &pattern, &other));
    }
    for (uint32_t n = rng.Below(5); n; --n) {
        record.mPosts.push_back({AnyVertex(rng), AnyWallId(rng), static_cast<WallRecord::PostChange>(1 + rng.Below(4))});
    }
}
// A few tiles, so that one is changed twice now and then.
void FillAwnings(Rng &rng, AwningRecord &record)
{
    for (uint32_t n = rng.Below(4); n; --n) {
        const Tile tile{3 + int32_t(rng.Below(2)), 4, int32_t(rng.Below(2)), 0, {}};
        const uint32_t awning = rng.Below(kAwnings + 1);
        record.SetAwning(&tile, &awning);
    }
}

struct Seen {
    uint64_t built, removed, neither, pools, changed, twice;
};

// The slot after others and before others.
void CompareWallSlot(difftest::Context &ctx, Slot slot)
{
    ChangeWorld world;
    Seen seen{};
    madefx::CompareSeeded(ctx, 400, 2000, [&](Rng &rng) {
        world.Reset(rng);
        const Kinds kinds;
        MadeWalls record(ctx);
        FillWalls(rng, *record.Get());
        seen.built += record->mMode == WallRecord::kModeBuild && !record->mWalls.empty();
        seen.removed += record->mMode == WallRecord::kModeRemove && !record->mWalls.empty();
        seen.neither += record->mMode == WallRecord::kModeNone && !record->mPosts.empty();
        static constexpr Slot kSlots[] = {kDoSelf, kUndoSelf, kRedoSelf, kCommitSelf};
        const auto call = [&](Slot which) {
            Log("slot %d answers %u", which, record.Slot<uint32_t>(which));
            LogWallRecord(*record.Get());
        };
        for (uint32_t n = rng.Below(2); n; --n) call(rng.Pick(kSlots));
        call(slot);
        for (const std::string &line : gLog) seen.pools += line == "pools are out of date";
        for (uint32_t n = rng.Below(3); n; --n) call(rng.Pick(kSlots));
    });
    fuzz::RequireOccurred(ctx, "walls that were built", seen.built, 100);
    fuzz::RequireOccurred(ctx, "walls that were taken down", seen.removed, 100);
    fuzz::RequireOccurred(ctx, "posts of a record without a mode", seen.neither, 40);
    if (slot != kCommitSelf) fuzz::RequireOccurred(ctx, "a pool's wall", seen.pools, 20);
}
void CompareAwningSlot(difftest::Context &ctx, Slot slot)
{
    ChangeWorld world;
    Seen seen{};
    madefx::CompareSeeded(ctx, 300, 1500, [&](Rng &rng) {
        world.Reset(rng);
        MadeAwnings record(ctx);
        FillAwnings(rng, *record.Get());
        seen.changed += !record->mChanges.empty();
        for (size_t i = 1; i < record->mChanges.size(); ++i) {
            seen.twice += std::memcmp(&record->mChanges[0].mTile, &record->mChanges[i].mTile, sizeof(nTSWorld::WorldCell)) == 0;
        }
        static constexpr Slot kSlots[] = {kDo, kTotalCost, kUndoSelf, kRedoSelf, kCommitSelf};
        const auto call = [&](Slot which) {
            Log("slot %d answers %u", which, record.Slot<uint32_t>(which));
            LogAwningRecord(*record.Get());
            Log("state %u", record->mState);
        };
        for (uint32_t n = rng.Below(2); n; --n) call(rng.Pick(kSlots));
        call(slot);
        for (uint32_t n = rng.Below(3); n; --n) call(rng.Pick(kSlots));
    });
    fuzz::RequireOccurred(ctx, "awnings that were changed", seen.changed, 300);
    fuzz::RequireOccurred(ctx, "a tile changed twice", seen.twice, 50);
}

// A new record, and what is left once it is destroyed.
template <class MadeRecord, class Fill, class LogContents>
void CompareLife(difftest::Context &ctx, Fill fill, LogContents logContents)
{
    ChangeWorld world;
    madefx::CompareSeeded(ctx, 50, 500, [&](Rng &rng) {
        world.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeRecord record(ctx);
            undofx::LogBase(record.Get());
            logContents(*record.Get());
            fill(rng, *record.Get());
            logContents(*record.Get());
        }
        undofx::LogLeft(allocations);
    });
}

} // namespace

// ==== the records' lives ====

DIFF_TEST(WallUndo_Constructor, 0x6baf1e) { CompareLife<MadeWalls>(ctx, FillWalls, LogWallRecord); }
DIFF_TEST(WallUndo_Destructor, 0x6bafab) { CompareLife<MadeWalls>(ctx, FillWalls, LogWallRecord); }
// The factory, and the deleting destructor (0x6bafd3) with each flag.
DIFF_TEST(WallUndo_Create, 0x6bb219)
{
    ChangeWorld world;
    undofx::CompareCreateAndDelete<WallRecord>(ctx, 0x6bb219, kDeletingDestructor, cTSUserToolUndoable::kVTable,
                                               [&](WallRecord *record, Rng &rng) {
                                                   world.Reset(rng);
                                                   undofx::LogBase(record);
                                                   LogWallRecord(*record);
                                                   FillWalls(rng, *record);
                                               });
}
DIFF_TEST(AwningUndo_Constructor, 0x6bccb9) { CompareLife<MadeAwnings>(ctx, FillAwnings, LogAwningRecord); }
DIFF_TEST(AwningUndo_Destructor, 0x6bcce3) { CompareLife<MadeAwnings>(ctx, FillAwnings, LogAwningRecord); }
// The factory, and the deleting destructor (0x6bcd0a) with each flag.
DIFF_TEST(AwningUndo_Create, 0x6bcde8)
{
    ChangeWorld world;
    undofx::CompareCreateAndDelete<AwningRecord>(ctx, 0x6bcde8, kDeletingDestructor, cTSUserToolUndoable::kVTable,
                                                 [&](AwningRecord *record, Rng &rng) {
                                                     world.Reset(rng);
                                                     undofx::LogBase(record);
                                                     LogAwningRecord(*record);
                                                     record->mWorldDB = undofx::WorldOfTests();
                                                     FillAwnings(rng, *record);
                                                 });
}

// ==== their slots ====

DIFF_TEST(WallUndo_DoSelf, 0x6baff2) { CompareWallSlot(ctx, kDoSelf); }
DIFF_TEST(WallUndo_UndoSelf, 0x6bb2a4) { CompareWallSlot(ctx, kUndoSelf); }
DIFF_TEST(WallUndo_RedoSelf, 0x6bb2a4) { CompareWallSlot(ctx, kRedoSelf); }
DIFF_TEST(WallUndo_CommitSelf, 0x6bb2b7) { CompareWallSlot(ctx, kCommitSelf); }
DIFF_TEST(AwningUndo_Do, 0x6bcdcd) { CompareAwningSlot(ctx, kDo); }
DIFF_TEST(AwningUndo_GetTotalCost, 0x1ad030) { CompareAwningSlot(ctx, kTotalCost); }
DIFF_TEST(AwningUndo_UndoSelf, 0x6bce77) { CompareAwningSlot(ctx, kUndoSelf); }
DIFF_TEST(AwningUndo_RedoSelf, 0x6bce77) { CompareAwningSlot(ctx, kRedoSelf); }
DIFF_TEST(AwningUndo_CommitSelf, 0x6bce8f) { CompareAwningSlot(ctx, kCommitSelf); }
// The steps of these, which have no caller but the slots.
DIFF_TEST(WallUndo_ReverseChanges, 0x6bb2dd) { CompareWallSlot(ctx, kUndoSelf); }
DIFF_TEST(WallUndo_AnnounceChanges, 0x6bbb66) { CompareWallSlot(ctx, kDoSelf); }
DIFF_TEST(AwningUndo_ExchangeAwnings, 0x6bcf75) { CompareAwningSlot(ctx, kUndoSelf); }
DIFF_TEST(AwningUndo_ExchangeAwning, 0x6bcfa8) { CompareAwningSlot(ctx, kRedoSelf); }
DIFF_TEST(AwningUndo_AnnounceChanges, 0x6bcff2) { CompareAwningSlot(ctx, kDo); }

// ==== walls ====

DIFF_TEST(WallUndo_WallConstructor, 0x6baf7e)
{
    using Entry = WallRecord::Wall;
    using Fn = Entry *(__thiscall *)(void *, const WallSegment *, const uint32_t *, const WorldName *, const WorldName *);
    const auto original = ctx.Original<Fn>(0x6baf7e);
    WallServices services;
    CompareSides(ctx, 100, 1000, [&](Rng &rng) {
        services.Reset(rng);
        alignas(Entry) uint8_t block[sizeof(Entry)];
        std::memset(block, 0xcd, sizeof(block));
        const WallSegment segment = AnyWall(rng);
        const uint32_t id = rng.Next();
        const WorldName pattern{rng.Pick(kPatterns)}, other{rng.Pick(kPatterns)};
        const Entry *const wall =
            gSide ? ::new (block) Entry(&segment, &id, &pattern, &other) : original(block, &segment, &id, &pattern, &other);
        Log("returns the block %d", static_cast<const void *>(wall) == block);
        LogSegment("wall", wall->mWallId, &wall->mSegment);
        Log("%s and %s", Text(wall->mPattern), Text(wall->mOtherPattern));
    });
}
DIFF_TEST(WallUndo_BuildWall, 0x6bb57b)
{
    CompareRecord(ctx, 0x6bb57b, &WallRecord::BuildWall, 1000, [](Rng &rng, auto call, WallRecords &records) {
        const WallSegment segment = AnyWall(rng);
        const uint32_t id = AnyWallId(rng);
        Log("answer %d", call(records.walls.Get(), &segment, &id));
    });
}
DIFF_TEST(WallUndo_SetPost, 0x6bb519) { ComparePost(ctx, 0x6bb519, &WallRecord::SetPost); }
DIFF_TEST(WallUndo_PlacePostBetweenWalls, 0x6bb4b4) { ComparePost(ctx, 0x6bb4b4, &WallRecord::PlacePostBetweenWalls); }
DIFF_TEST(WallUndo_RemovePost, 0x6bb822) { ComparePost(ctx, 0x6bb822, &WallRecord::RemovePost); }
DIFF_TEST(WallUndo_UpdatePost, 0x6bbb09) { CompareVertex(ctx, 0x6bbb09, &WallRecord::UpdatePost, 500); }
DIFF_TEST(WallUndo_RemoveWall, 0x6bb975)
{
    CompareRecord(ctx, 0x6bb975, &WallRecord::RemoveWall, 1000, [](Rng &rng, auto call, WallRecords &records) {
        const WallSegment segment = AnyWall(rng);
        Log("answer %d", call(records.walls.Get(), &segment, StateOrNull(rng)));
    });
}
DIFF_TEST(WallUndo_RemoveFence, 0x6bb870) { CompareSegment(ctx, 0x6bb870, &WallRecord::RemoveFence); }
DIFF_TEST(WallUndo_RemoveFenceArch, 0x6bb6c7) { CompareSegment(ctx, 0x6bb6c7, &WallRecord::RemoveFenceArch); }
DIFF_TEST(WallUndo_RecordRemoval, 0x6bb251)
{
    CompareRecord(ctx, 0x6bb251, &WallRecord::RecordRemoval, 1000, [](Rng &rng, auto call, WallRecords &records) {
        const WallSegment segment = AnyWall(rng);
        const uint32_t id = AnyWallId(rng);
        const WorldName pattern{rng.Pick(kPatterns)}, other{rng.Pick(kPatterns)};
        call(records.walls.Get(), &segment, &id, &pattern, &other, int32_t(rng.Below(500)) - 100);
    });
}
DIFF_TEST(WallUndo_RemoveObjectsOnWall, 0x6bb108)
{
    CompareRecord(ctx, 0x6bb108, &WallRecord::RemoveObjectsOnWall, 500, [](Rng &rng, auto call, WallRecords &records) {
        const WallSegment segment = AnyWall(rng);
        call(records.walls.Get(), &segment);
    });
}
DIFF_TEST(WallUndo_RemoveObjectOnPost, 0x6baffa)
{
    CompareVertex(ctx, 0x6baffa, &WallRecord::RemoveObjectOnPost, 200);
}
DIFF_TEST(WallUndo_RemoveObject, 0x6bb03f)
{
    CompareRecord(ctx, 0x6bb03f, &WallRecord::RemoveObject, 200, [](Rng &rng, auto call, WallRecords &records) {
        call(records.walls.Get(), &W().object[rng.Below(kObjects)]);
    });
}

// ==== awnings ====

DIFF_TEST(AwningUndo_ListTiles, 0x6bce20)
{
    CompareWalls(ctx, 0x6bce20, &AwningRecord::ListTiles, 200, [&](Rng &rng, auto call) {
        WallRecords records(ctx, rng);
        for (uint32_t n = rng.Below(5); n; --n) {
            const Tile tile = AnyCorner(rng);
            records.awnings->mChanges.push_back({{tile.x, tile.y, tile.level}, {rng.Below(6), rng.Below(12)}});
        }
        nTSWorld::WorldCellList tiles;
        if (rng.Chance(50)) tiles.push_back({7, 8, 9});
        call(records.awnings.Get(), rng.Chance(90) ? &tiles : nullptr);
        for (const nTSWorld::WorldCell &tile : tiles) Log("%d %d %d", tile.x, tile.y, tile.level);
        records.LogBoth();
    });
}
DIFF_TEST(AwningUndo_SetAwning, 0x6bcea6)
{
    CompareRecord(ctx, 0x6bcea6, &AwningRecord::SetAwning, 1000, [](Rng &rng, auto call, WallRecords &records) {
        const Tile tile = AnyCorner(rng);
        const uint32_t awning = rng.Chance(15) ? kNone : rng.Below(kAwnings + 1);
        call(records.awnings.Get(), &tile, &awning);
    });
}
DIFF_TEST(AwningUndo_PriceOf, 0x6bcd29)
{
    CompareWalls(ctx, 0x6bcd29, &cTSUserToolUndoableAwningAdapters::PriceOf, 100, [&](Rng &rng, auto call) {
        WallRecords records(ctx, rng);
        static Table without = T().globals;
        without.On(16, [](Plain *, void *) -> void * { return nullptr; });
        if (rng.Chance(10)) W().globals.vt = without.Slots();
        const uint32_t awning = rng.Chance(15) ? kNone : rng.Below(kAwnings + 1);
        void *const noEdx = nullptr;
        Log("price %d", call(records.awnings.Get(), noEdx, &awning, rng.Chance(50)));
    });
}
