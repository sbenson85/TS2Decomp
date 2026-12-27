// Differential tests for the undo record of the wallpaper tool (src/ts/cTSUserToolUndoableWallpaper.h, vtables 0xdebfec and
// 0xdec054).
//
// Records are built, called through their own tables and destroyed by their own side's code, in the world of
// tests/wall_placement_fx.h with a scene that shows wall patterns. Compared: results, what changes in the world and in the
// scene in its order, and the record afterwards. A private step is seen through the functions that take it.
//
// Narrowings (docs/verification.md):
// 0x6bbf4f narrowed: every wall is in the catalogue, as a wall or as a half wall; 0x6bbf95 calls through the answer unchecked.
// 0x6bbfa3 narrowed: the scene has its wall manager and its pool manager; 0x6bbffb and 0x6bc01b call through them unchecked.
#include "user_tool_undoable_fx.h"
#include "wall_placement_fx.h"

#include "ts/cTSUserToolUndoableWallpaper.h"

#include <cstddef>
#include <cstdint>
#include <string>

using namespace wallfx;

namespace {

using Paper = cTSUserToolUndoableWallpaper;

const vtpair::Entry kPairs[] = {
    {"cTSUserToolUndoableWallpaper", Paper::kVTable, &undofx::OwnVTable<Paper, 0>},
    {"cTSUserToolUndoableWallpaper +4", Paper::kMessageVTable, &undofx::OwnVTable<Paper, 4>},
};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kTrials = 2000;

struct WallFace {
    void **vt;
    const char *pattern; // that the wall is built with
};
// Its wall face is the fifth of its virtual bases (ts/cITSProductPartition.h).
struct HalfWall {
    void **vt;
    const int32_t *bases;
    WallFace wall;
};
struct PaperFakes {
    Plain wallManager, curvedPools;
    WallFace wall[kParts], fence;
    HalfWall halfWall[kParts];
    const Paper *record; // the one that takes a step
};
PaperFakes gPaper;

struct PaperTables {
    Table scene = WallT().scene, walling = WallT().walling, catalog = WallT().catalog;
    Table messageServer = T().messageServer;
    Table wallManager, curvedPools, wall;

    PaperTables()
    {
        // The message is sent, not posted: whoever listens finds the record as it is by then.
        messageServer.On(3, [](Plain *, void *, cIGZMessage2Standard *message) -> bool {
            LogMessage("send", message);
            Log("a listener finds it in the world %d", gPaper.record->mIsInWorld);
            return true;
        });
        scene.On(34, [](Plain *, void *) -> void * { return &gPaper.wallManager; })
            .On(62, [](Plain *, void *) -> void * { return &gPaper.curvedPools; });
        walling.On(37, [](Plain *, void *, const WorldName *name, const WallSegment *segment) -> bool {
            Log("fence pattern %s at %s", Text(*name), Words(segment, 6).c_str());
            return true;
        });
        catalog
            .On(23, [](Plain *, void *, uint32_t key) -> void * {
                if (!PartOf(key)) return nullptr;
                return key < uint32_t(kParts) ? &gPaper.wall[key] : &gPaper.fence;
            })
            .On(31, [](Plain *, void *, uint32_t key) -> void * { return &gPaper.halfWall[key % kParts]; })
            .On(42, [](Plain *, void *, uint32_t type, const char *name, bool orDefault) -> void * {
                if (type != 0 || !orDefault) Die("find pattern", std::to_string(type).c_str());
                if (name && !*name) return nullptr;
                F().found = name ? name : "default";
                return &F().product;
            });
        wall.On(2, [](WallFace *self, void *) -> const char * { return self->pattern; });
        wallManager.On(7, [](Plain *, void *, const char *const *name, const WallSegment *side, bool isFence) -> void {
            Log("shows %s at %s, fence %d", *name ? *name : "(null)", Words(side, 6).c_str(), isFence);
        });
        curvedPools.On(9, [](Plain *, void *, const char *const *name, const WallSegment *side) -> void {
            Log("pool shows %s at %s", *name ? *name : "(null)", Words(side, 6).c_str());
        });
    }
};

struct PaperWorld {
    WallWorld walls;

    void Reset(Rng &rng)
    {
        static PaperTables tables;
        walls.Reset(rng);
        W().sceneSystem.vt = tables.scene.Slots();
        W().messageServer.vt = tables.messageServer.Slots();
        F().walling.vt = tables.walling.Slots();
        F().catalog.vt = tables.catalog.Slots();
        Place(gPaper.wallManager, tables.wallManager, "wallmanager");
        Place(gPaper.curvedPools, tables.curvedPools, "curvedpools");
        static const int32_t bases[] = {-4, 0x7000, 0x7000, 0x7000, 0x7000, int32_t(offsetof(HalfWall, wall)) - 4};
        const auto anyWall = [&] { return WallFace{tables.wall.Slots(), rng.Pick(kPatterns)}; };
        gPaper.fence = anyWall();
        for (WallFace &wall : gPaper.wall) wall = anyWall();
        for (HalfWall &halfWall : gPaper.halfWall) halfWall = {nullptr, bases, anyWall()};
    }
};

struct MadePaper : undofx::MadeRecord<Paper> {
    explicit MadePaper(difftest::Context &ctx) : MadeRecord(ctx, 0x6bbebc, 0x6bbf0f) {}
};

void LogPaper(const Paper &record)
{
    for (const auto &[side, change] : record.mChanges) {
        Log("covered %s: %s, was %s, fence %d", Words(&side, 6).c_str(), Text(change.mAfter), Text(change.mBefore),
            change.mIsFence);
    }
    Log("in the world %d", record.mIsInWorld);
    LogRecord(record);
}

enum Slot { kDeletingDestructor = 18, kDoSelf = 20, kUndoSelf = 21, kRedoSelf = 22, kCommitSelf = 23 };
constexpr int kSetPattern = 0, kReread = 1; // not slots

struct Seen {
    uint64_t covered, again, several, defaults;
};

// Of a few sides, so that one is covered several times.
void SetPattern(difftest::Context &ctx, Rng &rng, Paper *record, Seen &seen)
{
    const float x = float(4 + rng.Below(2));
    const LayerVertex ends[] = {{x, 5.0f, int32_t(rng.Below(2))}, {x + 1.0f, float(5 + rng.Below(2)), 0}};
    const bool turned = rng.Chance(50);
    WallSegment side{ends[turned], ends[!turned]};
    side.from.level = side.to.level = ends[0].level;
    const WorldName pattern{rng.Pick(kPatterns)};
    const bool isFence = rng.Chance(30);
    const size_t known = record->mChanges.size();
    const float cost = record->mValueToFloor;
    Log("covers %s with %s, fence %d", Words(&side, 6).c_str(), Text(pattern), isFence);
    if (gSide) {
        cTSUserToolUndoableWallpaperAdapters::SetPattern(record, nullptr, &side, &pattern, isFence);
    } else {
        using Fn = void(__thiscall *)(Paper *, const WallSegment *, const WorldName *, bool);
        ctx.Original<Fn>(0x6bc024)(record, &side, &pattern, isFence);
    }
    ++(record->mChanges.size() > known ? seen.covered : seen.again);
    seen.defaults += record->mValueToFloor < cost;
}

// The world's patterns are others by then.
void RereadPatternsBefore(difftest::Context &ctx, Paper *record)
{
    Log("reads what the world has");
    if (gSide) record->RereadPatternsBefore();
    else ctx.Original<void(__thiscall *)(Paper *)>(0x6bc236)(record);
}

// The step after others and before others; kSetPattern or kReread for those that are not slots.
void CompareStep(difftest::Context &ctx, int step)
{
    PaperWorld world;
    Seen seen{};
    madefx::CompareSeeded(ctx, 500, kTrials, [&](Rng &rng) {
        world.Reset(rng);
        MadePaper record(ctx);
        gPaper.record = record.Get();
        record->mValueToFloor = float(rng.Below(200)) * 0.25f;
        const auto run = [&](int which) {
            if (which == kSetPattern) SetPattern(ctx, rng, record.Get(), seen);
            else if (which == kReread) RereadPatternsBefore(ctx, record.Get());
            else Log("slot %d answers %u", which, record.Slot<uint32_t>(which));
            LogPaper(*record.Get());
        };
        const auto any = [&] {
            static constexpr int kSteps[] = {kSetPattern, kSetPattern, kSetPattern, kSetPattern, kSetPattern, kSetPattern,
                                             kDoSelf,     kUndoSelf,   kRedoSelf,   kCommitSelf};
            return rng.Pick(kSteps);
        };
        for (uint32_t n = 1 + rng.Below(6); n; --n) run(any());
        seen.several += record->mChanges.size() > 1;
        run(step);
        for (uint32_t n = rng.Below(4); n; --n) run(any());
    });
    fuzz::RequireOccurred(ctx, "a side covered", seen.covered, 1000);
    fuzz::RequireOccurred(ctx, "a side covered again", seen.again, 200);
    fuzz::RequireOccurred(ctx, "several sides covered", seen.several, 300);
    fuzz::RequireOccurred(ctx, "a pattern paid back", seen.defaults, 50);
}

// A new record, and what is left once it is destroyed.
void CompareLife(difftest::Context &ctx)
{
    PaperWorld world;
    Seen seen{};
    madefx::CompareSeeded(ctx, 50, 500, [&](Rng &rng) {
        world.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadePaper record(ctx);
            undofx::LogBase(record.Get());
            record->mValueToFloor = 0.0f;
            LogPaper(*record.Get());
            for (uint32_t n = rng.Below(4); n; --n) SetPattern(ctx, rng, record.Get(), seen);
        }
        undofx::LogLeft(allocations);
    });
}

} // namespace

DIFF_TEST(WallpaperRecord_Constructor, 0x6bbebc) { CompareLife(ctx); }
DIFF_TEST(WallpaperRecord_Destructor, 0x6bbf0f) { CompareLife(ctx); }
// The factory, and the deleting destructor (0x6bbf30) with each flag.
DIFF_TEST(WallpaperRecord_Create, 0x6bc1fe)
{
    PaperWorld world;
    Seen seen{};
    undofx::CompareCreateAndDelete<Paper>(ctx, 0x6bc1fe, kDeletingDestructor, cTSUserToolUndoable::kVTable,
                                          [&](Paper *record, Rng &rng) {
                                              world.Reset(rng);
                                              undofx::LogBase(record);
                                              LogPaper(*record);
                                              record->mWorldDB = undofx::WorldOfTests();
                                              for (uint32_t n = rng.Below(4); n; --n) SetPattern(ctx, rng, record, seen);
                                          });
}
DIFF_TEST(WallpaperRecord_SetPattern, 0x6bc024) { CompareStep(ctx, kSetPattern); }
DIFF_TEST(WallpaperRecord_RereadPatternsBefore, 0x6bc236) { CompareStep(ctx, kReread); }
DIFF_TEST(WallpaperRecord_DoSelf, 0x6bc190) { CompareStep(ctx, kDoSelf); }
DIFF_TEST(WallpaperRecord_UndoSelf, 0x6bc38f) { CompareStep(ctx, kUndoSelf); }
DIFF_TEST(WallpaperRecord_RedoSelf, 0x6bc2f7) { CompareStep(ctx, kRedoSelf); }
DIFF_TEST(WallpaperRecord_CommitSelf, 0x6bc30c) { CompareStep(ctx, kCommitSelf); }
// The private steps.
DIFF_TEST(WallpaperRecord_ApplyPattern, 0x6bbfa3) { CompareStep(ctx, kSetPattern); }
DIFF_TEST(WallpaperRecord_ExchangeAllBackwards, 0x6bc34f) { CompareStep(ctx, kUndoSelf); }
DIFF_TEST(WallpaperRecord_ExchangeAll, 0x6bc2c6) { CompareStep(ctx, kRedoSelf); }
DIFF_TEST(WallpaperRecord_ExchangePatterns, 0x6bc320) { CompareStep(ctx, kUndoSelf); }
DIFF_TEST(WallpaperRecord_PatternPrice, 0x6bc3a4) { CompareStep(ctx, kSetPattern); }
DIFF_TEST(WallpaperRecord_DefaultPattern, 0x6bbf4f) { CompareStep(ctx, kSetPattern); }
