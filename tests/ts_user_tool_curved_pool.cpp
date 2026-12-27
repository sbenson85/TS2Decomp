// Differential tests for the tool that builds and removes the round corners of pools (src/ts/cTSUserToolCurvedPool.h, vtable
// 0xdeaa74): its life, its slots, what it does to the lot, and its rules. The lot is
// tests/ts_user_tool_deck_foundation_fx.h's, with more pools on it.
//
// A tool is built, called through its own table and destroyed by its own side's code. The records are fakes; what is done to
// them is logged, and what builds and removes a deck. The rules change nothing but the report they are given, so they may ask
// in any order and as often as they like; what counts is the answer and the reports. The original stops at the first fault
// when it has no report to fill (0x6a8e5f in 0x6a8d63, for one); ours goes on to the same answer.
//
// Narrowings (docs/verification.md):
// 0x6aadfb narrowed: there is a report: both callers have one (0x6a8b8f, 0x6a916e), and 0x6aafac adds to it unchecked.
#include "ts_user_tool_deck_foundation_fx.h"

#include "rz/cRZMessage2Standard.h"
#include "sg/SGUtilities.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSUserToolCurvedPool.h"
#include "world/cWorldCurvedPool.h"

#include <cstdint>
#include <cstring>

using namespace deckfx;

namespace {

using PoolTool = cTSUserToolCurvedPool;
using nTSWorld::cIWorldCurvedPool;

constexpr uint32_t kTrials = 1500;
constexpr int kToolSlots = 63;

const void *OwnVTable()
{
    static const PoolTool probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolCurvedPool", PoolTool::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

// ---- the lot's pools ----

struct PoolWorld {
    Plain variant;
    uint32_t productId;
    nTSSG::CurvedPoolRecord pool[4]; // the ids are the numbers; turned to 0, 2, 4 and 6
    uint32_t found;                  // how many of 100 places have a pool
    bool isGone;                     // the pool that was found cannot be had
};
PoolWorld gPools;

struct PoolTables {
    Table pools, record, variant;

    PoolTables() : pools(SiteT().pools), record(T().record)
    {
        pools
            .On(14, [](Plain *, void *, float x, float y, int32_t *id) -> uint32_t {
                const uint32_t hash = Mix({13, Bits(x), Bits(y)});
                const bool found = hash % 100 < gPools.found;
                if (found) *id = int32_t(hash / 100 % 4);
                return fuzz::DirtyBool(found);
            })
            .On(10, [](Plain *, void *, int32_t id) -> const void * { return gPools.isGone ? nullptr : &gPools.pool[id]; });
        record
            .On(12, [](FakeUndoable *self, void *) -> int32_t {
                return int32_t(Mix({60, uint32_t(self - W().record)}) % 1000) - 200;
            })
            .On(25, [](FakeUndoable *self, void *, const int32_t *tile, uint32_t direction, int32_t *id) -> uint32_t {
                Log("%s adds a pool at %s to %u", Name(self).c_str(), Words(tile, 3).c_str(), direction);
                *id = 7;
                return fuzz::DirtyBool(Mix({61, TileWord(tile)}) % 4 != 0);
            })
            .On(26, [](FakeUndoable *self, void *, int32_t id) -> uint32_t {
                Log("%s removes pool %d", Name(self).c_str(), id);
                return fuzz::DirtyBool(Mix({62, uint32_t(id)}) % 4 != 0);
            });
        variant.On(78, [](Plain *, void *) -> uint32_t * { return &gPools.productId; });
    }
};

void ResetPools(Rng &rng)
{
    static PoolTables tables;
    ResetSite(rng);
    gSite.pools.vt = tables.pools.Slots();
    for (FakeUndoable &record : W().record) SetTable(record.bytes, tables.record);
    Place(gPools.variant, tables.variant, "variant");
    gPools.productId = rng.Next();
    gPools.found = rng.Chance(30) ? 0 : 25 + rng.Below(60);
    gPools.isGone = false;
    for (int32_t i = 0; i < 4; ++i) {
        gPools.pool[i] = {i, {2 + int32_t(rng.Below(8)), 2 + int32_t(rng.Below(8)), 0}, uint32_t(i) * 2};
    }
    *GameAddress<const void *>(0x10f51b4) = rng.Chance(90) ? &W().sound : nullptr;
}

// ---- what the tool calls that is not under test ----

using Cursor = cTSUserToolGroundCursor;
// For the table of the tool's base, which is not one that is made by itself.
struct BaseProbe final : Cursor {
    uint32_t UnidentifiedSlot15() override { return 0; }
};
template <class Member> void *BaseCode(Member member)
{
    static const BaseProbe probe;
    void **table;
    std::memcpy(&table, static_cast<const void *>(&probe), sizeof(table));
    return shape::VirtualMemberCode(member, table);
}

struct ToolStands {
    static bool __fastcall Shutdown(void *, void *)
    {
        Log("base shut down");
        return Mix({50}) % 2 != 0;
    }
    static void __fastcall Deactivate(void *, void *) { Log("base deactivated"); }
    static uint32_t __fastcall Message(void *, void *, uint32_t message, uint32_t isHandled)
    {
        Log("base message %#x %u", reinterpret_cast<cRZMessage2Standard *>(message)->GetType(), isHandled & 0xff);
        return fuzz::DirtyBool(Mix({51}) % 2 != 0);
    }
    static void __fastcall ReplaceEffect(void *, void *, const char *name)
    {
        Log("cursor effect %s", name);
        Saw(name);
    }
    static void __fastcall PlaceEffect(void *, void *, const GroundCursorPos *at) { Log("cursor at %s", Words(at, 3).c_str()); }
    static void __fastcall MoveEffect(void *, void *, const fx::Vector3 *at) { Log("effect at %s", Words(at, 3).c_str()); }
    static void __fastcall TurnEffect(void *, void *, const float *rotation) { Log("effect turned %s", Words(rotation, 4).c_str()); }
    static void __cdecl ShowErrors(cTSUserToolBuyBuild *, const SnapState *state, uint32_t flag)
    {
        LogReports("shown", *state);
        Log("  %u", flag);
        Saw("errors were shown");
    }
    static void __fastcall ShowErrorsOriginal(cTSUserToolBuyBuild *self, void *, const SnapState *state, uint32_t flag)
    {
        ShowErrors(self, state, flag);
    }
    static void __cdecl PreChild(cTSUserToolUndoable *self, cITSUserToolUndoable *child)
    {
        Log("%s before %s", Name(child).c_str(), Name(self).c_str());
    }
    static void __fastcall PreChildOriginal(cTSUserToolUndoable *self, void *, cITSUserToolUndoable *child)
    {
        PreChild(self, child);
    }
    static void __cdecl PostChild(cTSUserToolUndoable *self, cITSUserToolUndoable *child)
    {
        Log("%s after %s", Name(child).c_str(), Name(self).c_str());
    }
    static void __fastcall PostChildOriginal(cTSUserToolUndoable *self, void *, cITSUserToolUndoable *child)
    {
        PostChild(self, child);
    }
    static bool __cdecl Build(uint32_t product, const TileCoord *from, const TileCoord *to, float elevation,
                              cTSUserToolUndoableDeckFoundation *record)
    {
        Log("build %u %s to %s at %08x with %s", product, Words(from, 3).c_str(), Words(to, 3).c_str(), Bits(elevation),
            Name(record).c_str());
        Saw("built");
        return Mix({52}) % 4 != 0;
    }
    static bool __cdecl Remove(uint32_t product, const TileCoord *from, const TileCoord *to, float elevation,
                               cTSUserToolUndoableDeckFoundation *record, SnapState *report)
    {
        Log("remove %u %s to %s at %08x with %s", product, Words(from, 3).c_str(), Words(to, 3).c_str(), Bits(elevation),
            Name(record).c_str());
        LogReports("  fresh", *report);
        Saw("removed");
        return Mix({53}) % 4 != 0;
    }
    static bool __cdecl IsSegmentInRoadZone(const float *segment, uint32_t flags)
    {
        return Refused({33, SegmentWord(segment), flags});
    }
};

// The other tests' stand-ins for the lot, and one more.
struct RuleServices : SiteServices {
    shape::StandIn isSegmentInRoadZone{0x7e1560, &worldheights::IsSegmentInLotRoadZone, &ToolStands::IsSegmentInRoadZone};
};
// A patch of the original's code only, where ours is a function with a different calling convention.
struct ToolServices : RuleServices {
    recordfx::Cell poolUp{0x10de60c, reinterpret_cast<void *>(uintptr_t(0x55))}; // the sound's key
    shape::StandIn init{0x78e15f, BaseCode(&cTSUserToolBuyBuild::Init), &StandInit};
    shape::StandIn message{0x78e56c, BaseCode(&cTSUserToolBuyBuild::UnidentifiedSlot10), &ToolStands::Message};
    shape::StandIn shutdown{0x79ba72, BaseCode(&Cursor::Shutdown), &ToolStands::Shutdown};
    shape::StandIn deactivate{0x78eb4b, BaseCode(&cTSUserToolGroundBased::OnDeactivateTool), &ToolStands::Deactivate};
    shape::StandIn replaceEffect{0x79ba03, &Cursor::ReplaceCursorEffect, &ToolStands::ReplaceEffect};
    shape::StandIn placeEffect{0x79b957, &Cursor::PlaceCursorEffect, &ToolStands::PlaceEffect};
    shape::StandIn moveEffect{0x79b948, &Cursor::SetCursorEffectPosition, &ToolStands::MoveEffect};
    shape::StandIn turnEffect{0x79b939, &Cursor::SetCursorEffectRotation, &ToolStands::TurnEffect};
    shape::CodePatch showErrors{GameAddress<void>(0x78e94f), &ToolStands::ShowErrorsOriginal};
    shape::CodePatch showErrorsOurs{&UserToolBuyBuildHelpers::ShowSnapErrors, &ToolStands::ShowErrors};
    shape::CodePatch preChild{GameAddress<void>(0x78ee25), &ToolStands::PreChildOriginal};
    shape::CodePatch preChildOurs{&UserToolBuyBuildHelpers::AddPreChild, &ToolStands::PreChild};
    shape::CodePatch postChild{GameAddress<void>(0x78edc0), &ToolStands::PostChildOriginal};
    shape::CodePatch postChildOurs{&UserToolBuyBuildHelpers::AddPostChild, &ToolStands::PostChild};
    shape::StandIn build{0x79f4b8, &deckfoundation::BuildDeck, &ToolStands::Build};
    shape::StandIn remove{0x79f674, &deckfoundation::RemoveDeck, &ToolStands::Remove};
};

// ---- the tool ----

enum Step { kInit = 4, kShutdown = 5, kMessage = 10, kCommand = 11, kDeactivate = 49, kGiveUp = 50, kMove = 55, kDown, kUp, kDrag };

struct MadePool : Made<PoolTool> {
    MadePool(difftest::Context &ctx, Rng &rng) : Made(ctx, 0x6a895d, 0x6a89b5)
    {
        ResetPools(rng);
        gNames[Get()] = "the tool";
        W().worldDb.count.Add();
        W().window.count.Add();
        Get()->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
        Get()->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&W().window);
        Get()->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
        Get()->mSuppressUndoCost = rng.Chance(15);
        Replace(22, kToolSlots, [](void *, void *) -> void { Log("tooltips gone"); });
        Replace(23, kToolSlots, [](void *, void *, uint32_t cursor) -> void { Log("cursor %#x", cursor); });
        Replace(53, kToolSlots, [](void *, void *, const void *record) -> void {
            Log("pushes %s", Name(record).c_str());
            Saw("a record was pushed");
        });
        Replace(54, kToolSlots, [](void *, void *, uint32_t atCenter) -> void {
            Log("error tooltip %u", atCenter & 0xff);
            Saw("too dear");
        });
    }
    // A pool at a corner of the lot's grid, turned some way.
    void PlacePool(Rng &rng)
    {
        Get()->mCentre = {float(2 + rng.Below(9)), float(2 + rng.Below(9)), rng.Chance(92) ? 0 : int32_t(rng.Below(3)) - 1};
        if (rng.Chance(10)) Get()->mCentre.x += 0.25f * float(rng.Below(4));
        Get()->mDirection = rng.Below(4) * 2;
    }
    void LogState()
    {
        const PoolTool &tool = *Get();
        Log("tool: at %s to %u product %u mode %u may build %d record %s", Words(&tool.mCentre, 3).c_str(), tool.mDirection,
            tool.mProduct, static_cast<uint32_t>(tool.mMode), tool.mMayBuild, Name(tool.mDeckRecord.Get()).c_str());
    }
    void Send(uint32_t type, uint32_t word, uint32_t isHandled)
    {
        cRZMessage2Standard message;
        message.AddRef();
        message.SetType(type);
        message.SetData1(word);
        auto *const sent = static_cast<cIGZMessage2Standard *>(&message);
        Log("message %#x with %d: %d", type, int32_t(word),
            Slot<bool>(kMessage, reinterpret_cast<uint32_t>(sent), isHandled));
    }
    void Run(Rng &rng, Step step)
    {
        Log("step %d", step);
        GroundCursorPos at{rng.Quarter(8, 36), rng.Quarter(8, 36), rng.Chance(85) ? 0 : int32_t(rng.Below(4)) - 1};
        if (rng.Chance(50)) at.x = float(int32_t(at.x)), at.y = float(int32_t(at.y));
        // Nearly the corner the centre starts at.
        if (step == kMove && rng.Chance(10)) at = {rng.Chance(80) ? -1.0f : 0.0f, rng.Chance(80) ? -1.0f : 0.0f, at.level};
        const uint32_t word = rng.Next();
        switch (step) {
        case kInit: Log("answers %d", Slot<bool>(kInit, static_cast<void *>(&gPools.variant))); break;
        case kShutdown: Log("answers %d", Slot<bool>(kShutdown)); break;
        case kMessage: {
            // The second argument is a bool: only its low byte means anything.
            const uint32_t isHandled = (word << 8) | (rng.Chance(10) ? 1 : 0);
            const uint32_t type = rng.Chance(70) ? 0xacb3a629 : rng.Chance(50) ? 0xecb3fb43 : 0xacb3a62a;
            if (rng.Chance(5)) Log("no message: %d", Slot<bool>(kMessage, 0u, isHandled));
            else Send(type, rng.Chance(20) ? 0 : word, isHandled);
            break;
        }
        // Only the low half of the number means anything.
        case kCommand: Slot<void>(kCommand, (word << 16) | (word >> 16) % 4); break;
        case kDeactivate:
        case kGiveUp: Slot<void>(step); break;
        default: Slot<void>(step, &at); break;
        }
        LogState();
    }
};

// Some of a tool's life, with the step in it.
void CompareStep(difftest::Context &ctx, Step step)
{
    static constexpr Step kSteps[] = {kMessage, kMessage, kCommand, kMove, kMove, kDown, kDrag, kDrag, kUp, kGiveUp};
    const ToolServices services;
    CompareSeeded(ctx, 500, kTrials, [&](Rng &rng) {
        MadePool tool(ctx, rng);
        const auto runAny = [&](uint32_t most) {
            for (uint32_t n = rng.Below(most + 1); n; --n) tool.Run(rng, rng.Pick(kSteps));
        };
        tool.Run(rng, kInit);
        if (step != kCommand || rng.Chance(60)) tool.Run(rng, kMove);
        runAny(2);
        if (step == kUp && rng.Chance(40)) tool.Slot<void>(kCommand, 2u); // removes
        tool.Run(rng, step);
        if (step != kShutdown) runAny(2);
        if (rng.Chance(20)) tool.Run(rng, kInit); // the record it has stays
        if (rng.Chance(70)) tool.Run(rng, kDeactivate);
        if (rng.Chance(70)) tool.Run(rng, kShutdown);
        if (rng.Chance(20)) tool.Run(rng, kDeactivate);
    });
}

// A member or function of the tool's, called on a tool that has a pool to place: `body(rng, call, tool)`.
template <class Member, class Body>
void CompareMember(difftest::Context &ctx, uint32_t rva, Member ours, size_t outcomes, uint32_t trials, Body body)
{
    const ToolServices services;
    const auto original = Original(ctx, rva, ours);
    CompareSeeded(ctx, outcomes, trials, [&](Rng &rng) {
        MadePool tool(ctx, rng);
        tool.Run(rng, kInit);
        tool.PlacePool(rng);
        body(rng, [&](auto... arguments) {
            return gSide ? (tool.Get()->*ours)(arguments...) : original(tool.Get(), arguments...);
        }, tool);
        tool.LogState();
    });
}
SnapState *AnyReport(Rng &rng) { return rng.Chance(85) ? State() : nullptr; }

// An answer, and whether it came with a report.
void LogAnswer(bool answer)
{
    Log("answers %d", answer);
    Saw(answer ? "yes" : "no");
    if (!State()->Reports().empty()) Saw("a report");
}

struct Area {
    TileCoord from, to;
};
Area AnyArea(Rng &rng, int32_t level)
{
    const int32_t x = 1 + int32_t(rng.Below(8)), y = 1 + int32_t(rng.Below(8));
    return {{x, y, level}, {x + 2, y + 2, level}};
}
// Pools beside the area, and walls on its edges.
void AddNeighbours(Rng &rng, const Area &area)
{
    for (uint32_t n = rng.Below(5); n; --n) {
        const int32_t x = area.from.x - 1 + int32_t(rng.Below(4)), y = area.from.y - 1 + int32_t(rng.Below(4));
        for (uint32_t &quarter : gSite.deck[x][y][-1 - kLowest]) quarter = uint32_t(DeckKind::Pool);
    }
    for (uint32_t n = rng.Below(3); n; --n) {
        const float x = float(area.from.x + int32_t(rng.Below(3))), y = float(area.from.y + int32_t(rng.Below(3)));
        const bool along = rng.Chance(50);
        WallSegment wall{{x, y, 0}, {along ? x + 1 : x, along ? y : y + 1, 0}};
        if (rng.Chance(20)) wall.from.level = wall.to.level = -1;
        gSite.walls.push_back(wall);
    }
}

// One of curvedpool's functions: `body(rng, call)` gives its answer.
template <class Function, class Body>
void CompareRule(difftest::Context &ctx, uint32_t rva, Function ours, size_t outcomes, Body body)
{
    const RuleServices services;
    const auto original = ctx.Original<Function>(rva);
    CompareSeeded(ctx, outcomes, 3000, [&](Rng &rng) {
        ResetPools(rng);
        LogAnswer(body(rng, [&](auto... arguments) { return gSide ? ours(arguments...) : original(arguments...); }));
    });
    RequireSeen(ctx, {"yes", "no"});
}
void CompareFits(difftest::Context &ctx, uint32_t rva,
                 bool(__cdecl *ours)(const TileCoord *, const TileCoord *, cIWorldCurvedPool *))
{
    CompareRule(ctx, rva, ours, 2, [](Rng &rng, auto call) {
        const Area area = AnyArea(rng, -1);
        AddNeighbours(rng, area);
        // One of the sides alone, so that each is the reason now and then.
        if (rng.Chance(60)) {
            for (int32_t x = area.from.x - 1; x <= area.to.x; ++x) {
                for (int32_t y = area.from.y - 1; y <= area.to.y; ++y) {
                    for (uint32_t &quarter : gSite.deck[x][y][-1 - kLowest]) quarter = kNoDeck;
                }
            }
            const int32_t along = int32_t(rng.Below(2)), side = int32_t(rng.Below(4));
            for (const int32_t i : {0, 1}) {
                if (i != along && rng.Chance(40)) continue;
                const int32_t x = side == 0 ? area.from.x - 1 : side == 1 ? area.to.x : area.from.x + i;
                const int32_t y = side == 2 ? area.from.y - 1 : side == 3 ? area.to.y : area.from.y + i;
                for (uint32_t &quarter : gSite.deck[x][y][-1 - kLowest]) quarter = uint32_t(DeckKind::Pool);
            }
        }
        return call(&area.from, &area.to, reinterpret_cast<cIWorldCurvedPool *>(&gSite.pools));
    });
}

void *DeleteThroughTable(void *tool, uint32_t flags)
{
    void **const table = *static_cast<void ***>(tool);
    return reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(tool, flags);
}

} // namespace

// ==== its life ====

DIFF_TEST(CurvedPoolTool_Constructor, 0x6a895d)
{
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        MadePool tool(ctx, rng);
        tool.LogState();
    });
}
DIFF_TEST(CurvedPoolTool_Create, 0x6a964d)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6a964d);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? PoolTool::Create() : create();
        const auto *const tool = static_cast<PoolTool *>(made);
        Log("table %d count %u %s", HasTable(made, 0, PoolTool::kVTable), tool->mRefCount, Words(&tool->mCentre, 6).c_str());
        Log("may build %d record %s", tool->mMayBuild, Name(tool->mDeckRecord.Get()).c_str());
        DeleteThroughTable(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(CurvedPoolTool_Destructor, 0x6a89b5)
{
    const ToolServices services;
    CompareSeeded(ctx, 2, 100, [&](Rng &rng) {
        MadePool tool(ctx, rng);
        if (rng.Chance(80)) tool.Run(rng, kInit);
    });
}
DIFF_TEST(CurvedPoolTool_DeletingDestructor, 0x6a89f4)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6a964d);
    CompareSides(ctx, 4, 300, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? PoolTool::Create() : create();
        if (rng.Chance(50)) HoldRecord(static_cast<PoolTool *>(block)->mDeckRecord, int(rng.Below(4)));
        const uint32_t flags = rng.Below(4);
        void *const result = DeleteThroughTable(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
            ::operator delete(block, sizeof(PoolTool));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

// ==== the slots ====

DIFF_TEST(CurvedPoolTool_Init, 0x6a9688) { CompareStep(ctx, kInit); }
DIFF_TEST(CurvedPoolTool_Shutdown, 0x6a9ebe) { CompareStep(ctx, kShutdown); }
DIFF_TEST(CurvedPoolTool_Message, 0x6a96e4)
{
    CompareStep(ctx, kMessage);
    RequireSeen(ctx, {"curvedPoolShapeCursor", "curvedPoolShapeCursorInvalid"});
}
DIFF_TEST(CurvedPoolTool_Command, 0x6a9ee5)
{
    CompareStep(ctx, kCommand);
    RequireSeen(ctx, {"curvedPoolShapeCursor", "curvedPoolShapeCursorInvalid", "wallDrawDemolishActive"});
}
// The centre the constructor gives, and others near it.
DIFF_TEST(CurvedPoolTool_CommandAtStart, 0x6a9ee5)
{
    const ToolServices services;
    CompareSeeded(ctx, 20, 1000, [&](Rng &rng) {
        MadePool tool(ctx, rng);
        const auto coordinate = [&rng] {
            const uint32_t minusOne = 0xbf800000u;
            return rng.Chance(20) ? 0.0f : FromBits(minusOne + (rng.Chance(40) ? 0 : rng.Below(80) - 40));
        };
        tool->mCentre = {coordinate(), coordinate(), rng.Chance(80) ? 0 : 1};
        tool->mMayBuild = rng.Chance(50);
        tool->mMode = PoolTool::Mode(rng.Below(2));
        tool.Slot<void>(kCommand, 1 + rng.Below(3));
        tool.LogState();
    });
    RequireSeen(ctx, {"curvedPoolShapeCursor", "curvedPoolShapeCursorInvalid"});
}
DIFF_TEST(CurvedPoolTool_ClassId, 0x6a9682)
{
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        MadePool tool(ctx, rng);
        Log("class %#x", tool.Slot<uint32_t>(15));
    });
}
DIFF_TEST(CurvedPoolTool_OnDeactivateTool, 0x6a93d8) { CompareStep(ctx, kDeactivate); }
DIFF_TEST(CurvedPoolTool_GiveUp, 0x6a8a16) { CompareStep(ctx, kGiveUp); }
DIFF_TEST(CurvedPoolTool_CursorMoves, 0x6a9c8a) { CompareStep(ctx, kMove); }
DIFF_TEST(CurvedPoolTool_ButtonDown, 0x6a9b96) { CompareStep(ctx, kDown); }
DIFF_TEST(CurvedPoolTool_ButtonUp, 0x6a9cf3)
{
    CompareStep(ctx, kUp);
    RequireSeen(ctx, {"built", "removed", "a record was pushed", "errors were shown", "too dear"});
}
DIFF_TEST(CurvedPoolTool_Drag, 0x6a9ba0) { CompareStep(ctx, kDrag); }

// ==== what they do ====

DIFF_TEST(CurvedPoolTool_Build, 0x6a8a29)
{
    CompareMember(ctx, 0x6a8a29, &PoolTool::Build, 500, kTrials, [](Rng &, auto call, MadePool &) { call(); });
    RequireSeen(ctx, {"built", "a record was pushed", "errors were shown"});
}
DIFF_TEST(CurvedPoolTool_Remove, 0x6a93f1)
{
    CompareMember(ctx, 0x6a93f1, &PoolTool::Remove, 300, kTrials, [](Rng &rng, auto call, MadePool &) {
        gPools.isGone = rng.Chance(8);
        const GroundCursorPos at{rng.Quarter(2, 40), rng.Quarter(2, 40), int32_t(rng.Below(3)) - 1};
        call(&at);
    });
    RequireSeen(ctx, {"removed", "a record was pushed"});
}
DIFF_TEST(CurvedPoolTool_MoveCursorEffect, 0x6aacfe)
{
    CompareMember(ctx, 0x6aacfe, &PoolTool::MoveCursorEffect, 20, 300, [](Rng &, auto call, MadePool &) { call(); });
}

// ==== the rules ====

// The rule for the ground refuses the same decks, so the answer alone doesn't show which tile the tool asks about. The
// original asks after it has looked at the corners and ours before; when the answer is yes, both have asked.
TileQuadrant gAskedFirst;
bool gHasAsked;
bool __cdecl RememberedFoundation(const TileQuadrant *tile)
{
    if (!gHasAsked) gAskedFirst = *tile;
    gHasAsked = true;
    return SiteStands::AnyKind2(tile);
}
DIFF_TEST(CurvedPoolTool_CanBuild, 0x6a9008)
{
    CompareMember(ctx, 0x6a9008, &PoolTool::CanBuild, 200, 3000, [](Rng &rng, auto call, MadePool &tool) {
        const shape::StandIn anyFoundation{0x7df740, &worldlot::AnyQuadrantIsDeckFoundationKind2, &RememberedFoundation};
        gHasAsked = false;
        if (rng.Chance(40)) {
            const int32_t x = int32_t(tool->mCentre.x) - 1, y = int32_t(tool->mCentre.y) - 1;
            AddNeighbours(rng, {{x, y, 0}, {x + 2, y + 2, 0}});
        }
        if (rng.Chance(60)) W().funds = 299 + int32_t(rng.Below(3));
        const bool answer = call();
        if (answer) {
            Log("asked about %d %d %d in %x", gAskedFirst.x, gAskedFirst.y, gAskedFirst.level, gAskedFirst.quadrant);
        }
        LogAnswer(answer);
    });
    RequireSeen(ctx, {"yes", "no"});
}
DIFF_TEST(CurvedPoolTool_IsClearOfWalls, 0x6a8d63)
{
    CompareMember(ctx, 0x6a8d63, &PoolTool::IsClearOfWalls, 200, 3000, [](Rng &rng, auto call, MadePool &) {
        const Area area = AnyArea(rng, 0);
        AddNeighbours(rng, area);
        LogAnswer(call(area.from, area.to, AnyReport(rng)));
    });
    RequireSeen(ctx, {"yes", "no", "a report"});
}
DIFF_TEST(CurvedPoolTool_IsWallOutsideOrOnEdge, 0x6a9dbb)
{
    CompareMember(ctx, 0x6a9dbb, &PoolTool::IsWallOutsideOrOnEdge, 4, 4000, [](Rng &rng, auto call, MadePool &) {
        const Area area = AnyArea(rng, 0);
        const float x = float(area.from.x + int32_t(rng.Below(5)) - 1), y = float(area.from.y + int32_t(rng.Below(5)) - 1);
        const int32_t level = rng.Chance(80) ? 0 : 1;
        const WallSegment wall{{x, y, level}, {x + float(rng.Below(3)) - 1.0f, y + float(rng.Below(3)) - 1.0f, level}};
        bool onEdge = rng.Chance(50);
        const bool answer = call(&wall, rng.Chance(50), area.from, area.to, rng.Chance(80) ? &onEdge : nullptr);
        Log("on edge %d", onEdge);
        if (answer) Saw(onEdge ? "on the edge" : "outside");
        LogAnswer(answer);
    });
    RequireSeen(ctx, {"yes", "no", "on the edge", "outside"});
}
DIFF_TEST(CurvedPoolTool_IsOnSide, 0x6a9888)
{
    CompareMember(ctx, 0x6a9888, &PoolTool::IsOnSide, 2, 3000, [](Rng &rng, auto call, MadePool &) {
        const Area area = AnyArea(rng, 0);
        const LayerVertex vertex{float(area.from.x + int32_t(rng.Below(4))) - (rng.Chance(20) ? 0.5f : 0.0f),
                                 float(area.from.y + int32_t(rng.Below(4))) - (rng.Chance(20) ? 0.5f : 0.0f), 0};
        LogAnswer(call(&vertex, int32_t(rng.Below(5)), area.from, area.to)); // 4 is no side
    });
    RequireSeen(ctx, {"yes", "no"});
}
DIFF_TEST(CurvedPool_CanDigPool, 0x6aadfb)
{
    CompareRule(ctx, 0x6aadfb, &curvedpool::CanDigPool, 200, [](Rng &rng, auto call) {
        const Area area = AnyArea(rng, rng.Chance(90) ? 0 : 1);
        if (rng.Chance(50)) AddNeighbours(rng, area);
        return call(&area.from, &area.to, rng.Chance(95) ? rng.Below(4) * 2 : rng.Below(9), State());
    });
    RequireSeen(ctx, {"a report"});
}
DIFF_TEST(CurvedPool_CanDigTile, 0x6a928a)
{
    CompareRule(ctx, 0x6a928a, &curvedpool::CanDigTile, 100, [](Rng &rng, auto call) {
        const WorldTile tile{int32_t(rng.Below(12)), int32_t(rng.Below(12)), 0, int8_t(1u << rng.Below(4))};
        return call(&tile, AnyReport(rng));
    });
    RequireSeen(ctx, {"a report"});
}
DIFF_TEST(CurvedPool_CanPlaceOutline, 0x6a98e0)
{
    CompareRule(ctx, 0x6a98e0, &curvedpool::CanPlaceOutline, 200, [](Rng &rng, auto call) {
        const Area area = AnyArea(rng, 0);
        wallplacement::WallList outline;
        if (!rng.Chance(5)) wallplacement::OutlineArea(DeckKind::Pool, false, &area.from, &area.to, &outline);
        // An earlier fault is forgotten once a wall may not stand.
        SnapState *const report = AnyReport(rng);
        if (report && rng.Chance(30)) report->Add(ObjectPlacement::SnapErrorReport(0x51, {1.0f, 2.0f, 0.0f}));
        return call(&outline, report);
    });
    RequireSeen(ctx, {"a report"});
}
DIFF_TEST(CurvedPool_CanPlacePoolWall, 0x6a9adc)
{
    CompareRule(ctx, 0x6a9adc, &curvedpool::CanPlacePoolWall, 100, [](Rng &rng, auto call) {
        const LayerVertex from{float(1 + rng.Below(10)), float(1 + rng.Below(10)), -1};
        const WallSegment wall{from, {from.x + 1, from.y, from.level}};
        return call(&wall, AnyReport(rng));
    });
    RequireSeen(ctx, {"a report"});
}

DIFF_TEST(CurvedPool_FitsBeside0, 0x6aa293) { CompareFits(ctx, 0x6aa293, &curvedpool::FitsBeside0); }
DIFF_TEST(CurvedPool_FitsBeside2, 0x6aa8c8) { CompareFits(ctx, 0x6aa8c8, &curvedpool::FitsBeside2); }
DIFF_TEST(CurvedPool_FitsBeside4, 0x6aa590) { CompareFits(ctx, 0x6aa590, &curvedpool::FitsBeside4); }
DIFF_TEST(CurvedPool_FitsBeside6, 0x6a9f96) { CompareFits(ctx, 0x6a9f96, &curvedpool::FitsBeside6); }
DIFF_TEST(CurvedPool_TilesBeside, 0x6aac0a)
{
    const auto original = ctx.Original<decltype(&curvedpool::TilesBeside)>(0x6aac0a);
    CompareSeeded(ctx, 100, 300, [&](Rng &rng) {
        const Area area = AnyArea(rng, int32_t(rng.Below(3)) - 1);
        TileCoord tiles[4][2];
        (gSide ? &curvedpool::TilesBeside : original)(&tiles[0], &tiles[1], &tiles[2], &tiles[3], &area.from, &area.to);
        for (const auto &pair : tiles) Log("%s", Words(pair, 6).c_str());
    });
}
