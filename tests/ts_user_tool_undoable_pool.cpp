// Differential tests for the undo records of the pools (src/ts/cTSUserToolUndoablePool.h, vtables 0xdec404 +0 and 0xdec474
// +4) and of the curved ones (src/ts/cTSUserToolUndoableCurvedPool.h, vtables 0xdec49c +0 and 0xdec50c +4).
//
// The records are built, called through their own tables and destroyed by their own side's code. The lot remembers its pools
// and refuses some; what is done to them is logged.
#include "user_tool_undoable_fx.h"

#include "ts/cTSUserToolUndoableCurvedPool.h"
#include "ts/cTSUserToolUndoablePool.h"
#include "world/cWorldCurvedPool.h"
#include "world/cWorldPool.h"

#include <cstdint>
#include <map>
#include <vector>

using namespace undofx;

namespace {

using PoolUndo = cTSUserToolUndoablePool;
using CurvedUndo = cTSUserToolUndoableCurvedPool;
using nTSWorld::CurvedPoolRecord;
using nTSWorld::PoolRecord;

constexpr uint32_t kTrials = 3000;

const vtpair::Entry kPairs[] = {
    {"cTSUserToolUndoablePool", PoolUndo::kVTable, &OwnVTable<PoolUndo, 0>},
    {"cTSUserToolUndoablePool+4", PoolUndo::kMessageVTable, &OwnVTable<PoolUndo, 4>},
    {"cTSUserToolUndoableCurvedPool", CurvedUndo::kVTable, &OwnVTable<CurvedUndo, 0>},
    {"cTSUserToolUndoableCurvedPool+4", CurvedUndo::kMessageVTable, &OwnVTable<CurvedUndo, 4>},
};
REGISTER_VT_PAIRS(kPairs);

// ---- the lot ----

struct PoolWorld {
    Plain pools, curvedPools;
    std::map<int32_t, PoolRecord> pool;
    std::map<int32_t, CurvedPoolRecord> curvedPool;
    int32_t nextId;
    uint32_t refuses;              // bit (how many changes there were): the lot does not make this one
    uint32_t changes;
    uint64_t made, removed, failed; // for RequireOccurred, over the whole test
};
PoolWorld gPools;

// Whether the lot makes the change it is asked for.
bool Agrees()
{
    const bool agrees = !Bit(gPools.refuses, gPools.changes++);
    if (!agrees) ++gPools.failed;
    return agrees;
}
template <class Pool> bool Remove(std::map<int32_t, Pool> &pools, int32_t id)
{
    Log("removes pool %d", id);
    if (!Agrees() || !pools.erase(id)) return false;
    ++gPools.removed;
    return true;
}
int32_t NewId(int32_t asked)
{
    if (!Agrees()) return -1;
    ++gPools.made;
    return asked != -1 ? asked : gPools.nextId++;
}

struct PoolTables {
    Table database = T().worldDb, pools, curvedPools;

    PoolTables()
    {
        database.On(37, [](Plain *, void *) -> void * { return &gPools.pools; })
            .On(38, [](Plain *, void *) -> void * { return &gPools.curvedPools; });
        pools
            .On(8, [](Plain *, void *, const float *low, const float *high, int32_t a, float b, float c, int32_t id) -> int32_t {
                Log("adds pool %s to %s, %d %08x %08x, as %d", Words(low, 3).c_str(), Words(high, 3).c_str(), a, Bits(b),
                    Bits(c), id);
                const int32_t made = NewId(id);
                if (made == -1) return -1;
                gPools.pool[made] = {made, low[0], low[1], int32_t(Bits(low[2])), int32_t(high[0] - low[0]),
                                     int32_t(high[1] - low[1]), a, b, c};
                return made;
            })
            .On(9, [](Plain *, void *, int32_t id) -> uint32_t { return fuzz::DirtyBool(Remove(gPools.pool, id)); })
            .On(10, [](Plain *, void *, int32_t id) -> const void * {
                const auto found = gPools.pool.find(id);
                return found == gPools.pool.end() ? nullptr : &found->second;
            });
        curvedPools
            .On(8, [](Plain *, void *, const int32_t *tile, uint32_t direction, int32_t id) -> int32_t {
                Log("adds curved pool %d %d %d to %u, as %d", tile[0], tile[1], tile[2], direction, id);
                const int32_t made = NewId(id);
                if (made == -1) return -1;
                gPools.curvedPool[made] = {made, {tile[0], tile[1], tile[2]}, direction};
                return made;
            })
            .On(9, [](Plain *, void *, int32_t id) -> uint32_t { return fuzz::DirtyBool(Remove(gPools.curvedPool, id)); })
            .On(10, [](Plain *, void *, int32_t id) -> const void * {
                const auto found = gPools.curvedPool.find(id);
                return found == gPools.curvedPool.end() ? nullptr : &found->second;
            });
    }
};

GroundCursorPos Corner(Rng &rng) { return {float(rng.Below(20)), float(rng.Below(20)), int32_t(rng.Below(3)) - 1}; }

void ResetPools(Rng &rng)
{
    static PoolTables tables;
    W().worldDb.vt = tables.database.Slots();
    Place(gPools.pools, tables.pools, "pools");
    Place(gPools.curvedPools, tables.curvedPools, "curved pools");
    gPools.pool.clear();
    gPools.curvedPool.clear();
    for (int32_t id = 1; id <= 4; ++id) {
        const GroundCursorPos at = Corner(rng);
        gPools.pool[id] = {id, at.x, at.y, at.level, int32_t(rng.Below(6)), int32_t(rng.Below(6)), int32_t(rng.Next()),
                           rng.Quarter(0, 9), rng.Quarter(0, 9)};
        gPools.curvedPool[id] = {id, {int32_t(rng.Below(20)), int32_t(rng.Below(20)), int32_t(rng.Below(3))}, rng.Below(4)};
    }
    gPools.nextId = 5;
    gPools.changes = 0;
    gPools.refuses = rng.Chance(60) ? 0 : rng.Next() & rng.Next();
}
struct Services {
    Services() { gPools.made = gPools.removed = gPools.failed = 0; }
    recordfx::Cell world{0x10cc298, &gWorld.worldDb};
    recordfx::Cell worldToo{0x10cc45c, &gWorld.worldDb};
};
void CountOutcomes(difftest::Context &ctx)
{
    fuzz::RequireOccurred(ctx, "a pool was made", gPools.made, 200);
    fuzz::RequireOccurred(ctx, "a pool was removed", gPools.removed, 200);
    fuzz::RequireOccurred(ctx, "the lot refused", gPools.failed, 100);
}

// ---- the two records, by the same steps ----

struct Rectangular {
    using Record = PoolUndo;
    static constexpr uint32_t kConstructor = 0x6bf265, kDestructor = 0x6bf292, kReverse = 0x6bf32c;
    static bool Add(MadeRecord<Record> &record, Rng &rng, int32_t *id)
    {
        const GroundCursorPos low = Corner(rng), high = Corner(rng);
        return record.Slot<bool>(25, &low, &high, int32_t(rng.Next()), rng.Quarter(0, 9), rng.Quarter(0, 9), id);
    }
    static void LogPool(const Record::Pool &pool) { Log("  %s", Words(&pool, 10).c_str()); }
    static Record::Pool SomePool() { return Record::Pool(1, {}, {}, 0, 0.0f, 0.0f); }
};
struct Curved {
    using Record = CurvedUndo;
    static constexpr uint32_t kConstructor = 0x6bf5ce, kDestructor = 0x6bf5fb, kReverse = 0x6bf695;
    static bool Add(MadeRecord<Record> &record, Rng &rng, int32_t *id)
    {
        const nTSWorld::WorldCell tile{int32_t(rng.Below(20)), int32_t(rng.Below(20)), int32_t(rng.Below(3)) - 1};
        return record.Slot<bool>(25, &tile, rng.Below(4), id);
    }
    static void LogPool(const CurvedPoolRecord &pool) { Log("  %s", Words(&pool, 5).c_str()); }
    static CurvedPoolRecord SomePool() { return {}; }
};

template <class Kind> void LogRecord(typename Kind::Record *record)
{
    LogBase(record);
    Log("state %u, %zu pools", record->mState, record->mPools.size());
    for (const auto &pool : record->mPools) Kind::LogPool(pool);
}
template <class Kind> void Change(MadeRecord<typename Kind::Record> &record, Rng &rng, bool add)
{
    if (add) {
        int32_t id = 77;
        const bool done = Kind::Add(record, rng, &id);
        Log("add answers %d, pool %d", done, id);
    } else {
        // Ids 1 to 4 are there from the start, later ones were added.
        Log("remove answers %d", record.template Slot<bool>(26, int32_t(rng.Below(7))));
    }
    LogRecord<Kind>(record.Get());
}
// Up to four changes of one kind (a record is made for one), then `turns(record)`.
template <class Kind, class Turns> void CompareChanges(difftest::Context &ctx, uint32_t addedPercent, Turns turns)
{
    const Services services;
    CompareSeeded(ctx, 500, kTrials, [&](Rng &rng) {
        ResetPools(rng);
        MadeRecord<typename Kind::Record> record(ctx, Kind::kConstructor, Kind::kDestructor);
        const bool add = rng.Chance(addedPercent);
        for (uint32_t n = rng.Below(5); n; --n) Change<Kind>(record, rng, add);
        turns(record);
    });
    CountOutcomes(ctx);
}
template <class Kind>
void CompareSlots(difftest::Context &ctx, const std::vector<int> &slots, uint32_t addedPercent = 50)
{
    CompareChanges<Kind>(ctx, addedPercent, [&](MadeRecord<typename Kind::Record> &record) {
        for (const int slot : slots) {
            Log("slot %d answers %u", slot, record.template Slot<uint32_t>(slot));
            LogRecord<Kind>(record.Get());
        }
    });
}
template <class Kind> void CompareReverse(difftest::Context &ctx)
{
    const auto original = ctx.Original<void(__thiscall *)(typename Kind::Record *)>(Kind::kReverse);
    CompareChanges<Kind>(ctx, 50, [&](MadeRecord<typename Kind::Record> &record) {
        for (int turn = 0; turn < 3; ++turn) {
            if (gSide) record->ReverseAll();
            else original(record.Get());
            LogRecord<Kind>(record.Get());
        }
    });
}
template <class Kind> void CompareConstruction(difftest::Context &ctx)
{
    CompareSides(ctx, 1, 4, [&](Rng &) {
        MadeRecord<typename Kind::Record> record(ctx, Kind::kConstructor, Kind::kDestructor);
        LogRecord<Kind>(record.Get());
    });
}
template <class Kind> void CompareDestruction(difftest::Context &ctx)
{
    CompareSides(ctx, 4, 100, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        {
            MadeRecord<typename Kind::Record> record(ctx, Kind::kConstructor, Kind::kDestructor);
            for (uint32_t n = rng.Below(4); n; --n) record->mPools.push_back(Kind::SomePool());
            Log("%zu pools", record->mPools.size());
        }
        LogLeft(allocations);
    });
}
template <class Kind> void CompareFactory(difftest::Context &ctx, uint32_t create)
{
    using Record = typename Kind::Record;
    CompareCreateAndDelete<Record>(ctx, create, 18, cTSUserToolUndoable::kVTable, [](Record *record, Rng &rng) {
        LogRecord<Kind>(record);
        for (uint32_t n = rng.Below(4); n; --n) record->mPools.push_back(Kind::SomePool());
    });
}

} // namespace

// ==== the rectangular pools ====

DIFF_TEST(PoolRecord_Pool, 0x6bf211)
{
    using Pool = PoolUndo::Pool;
    const auto original = ctx.Original<Pool *(__thiscall *)(void *, int32_t, const GroundCursorPos *, const GroundCursorPos *,
                                                            int32_t, float, float)>(0x6bf211);
    CompareSides(ctx, 50, 100, [&](Rng &rng) {
        alignas(Pool) uint8_t bytes[sizeof(Pool)];
        const GroundCursorPos low = Corner(rng), high = Corner(rng);
        const int32_t id = int32_t(rng.Next()), a = int32_t(rng.Next());
        const float b = rng.Quarter(0, 9), c = rng.Quarter(0, 9);
        if (gSide) new (bytes) Pool(id, low, high, a, b, c);
        else original(bytes, id, &low, &high, a, b, c);
        Rectangular::LogPool(*reinterpret_cast<Pool *>(bytes));
    });
}
DIFF_TEST(PoolRecord_Constructor, 0x6bf265) { CompareConstruction<Rectangular>(ctx); }
DIFF_TEST(PoolRecord_Destructor, 0x6bf292) { CompareDestruction<Rectangular>(ctx); }
DIFF_TEST(PoolRecord_Create, 0x6bf2d1) { CompareFactory<Rectangular>(ctx, 0x6bf2d1); }
DIFF_TEST(PoolRecord_DeletingDestructor, 0x6bf2b2) { CompareFactory<Rectangular>(ctx, 0x6bf2d1); }
DIFF_TEST(PoolRecord_AddPool, 0x6bf3db) { CompareSlots<Rectangular>(ctx, {21, 22}, 90); }
DIFF_TEST(PoolRecord_RemovePool, 0x6bf46a) { CompareSlots<Rectangular>(ctx, {21, 22}, 10); }
// Slots 21 and 22 are one function in the game, two here.
DIFF_TEST(PoolRecord_UndoAndRedo, 0x6bf309) { CompareSlots<Rectangular>(ctx, {21, 22, 21}); }
DIFF_TEST(PoolRecord_CommitSelf, 0x6bf311) { CompareSlots<Rectangular>(ctx, {23, 21, 23}); }
DIFF_TEST(PoolRecord_ReverseAll, 0x6bf32c) { CompareReverse<Rectangular>(ctx); }

// ==== the curved pools ====

DIFF_TEST(CurvedPoolRecord_Constructor, 0x6bf5ce) { CompareConstruction<Curved>(ctx); }
DIFF_TEST(CurvedPoolRecord_Destructor, 0x6bf5fb) { CompareDestruction<Curved>(ctx); }
DIFF_TEST(CurvedPoolRecord_Create, 0x6bf63a) { CompareFactory<Curved>(ctx, 0x6bf63a); }
DIFF_TEST(CurvedPoolRecord_DeletingDestructor, 0x6bf61b) { CompareFactory<Curved>(ctx, 0x6bf63a); }
DIFF_TEST(CurvedPoolRecord_AddPool, 0x6bf71d) { CompareSlots<Curved>(ctx, {21, 22}, 90); }
DIFF_TEST(CurvedPoolRecord_RemovePool, 0x6bf786) { CompareSlots<Curved>(ctx, {21, 22}, 10); }
DIFF_TEST(CurvedPoolRecord_UndoAndRedo, 0x6bf672) { CompareSlots<Curved>(ctx, {21, 22, 21}); }
DIFF_TEST(CurvedPoolRecord_CommitSelf, 0x6bf67a) { CompareSlots<Curved>(ctx, {23, 21, 23}); }
DIFF_TEST(CurvedPoolRecord_ReverseAll, 0x6bf695) { CompareReverse<Curved>(ctx); }
