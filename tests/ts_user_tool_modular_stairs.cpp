// Differential tests for the tool that puts up flights of modular stairs (src/ts/cTSUserToolModularStairs.h, vtable 0xdea414).
//
// Tools are built, called through their own tables and destroyed by their own side's code, in the world of
// tests/user_tool_awning_fx.h. Putting a flight up is stood in (tests/stairs_placement.cpp and ts_user_tool_stairs_flight.cpp
// test it): logged, with an end, objects and faults out of the run's own draws. So is the timer, whose class keeps a set of
// all of them that the harness does not initialise: a fake table answers for it on both sides.
// Compared: answers, what the records, the scene, the window, the timer, the message server and the undo manager are told in
// its order, the tool's fields, and the references to everything.
//
// Narrowings (docs/verification.md):
// 0x69a29e, 0x69b11a, 0x69a942, 0x69ab77, 0x69a9c2, 0x69af8e, 0x69b183 and 0x69ad57 narrowed: the tool is initialised; 0x69ad61
//   and its like call on the records unchecked. The window's events only reach a tool in use.
// 0x69adff narrowed: the icons' models exist; 0x69af12 turns the node unchecked.
// 0x69a4b2 narrowed: the catalogue knows the stairs it chose, whose product 0x69a56c reads unchecked.
// testselect: src/ts/cTSUserToolAwningParts.size.cpp
#include "rz_timer_standins.h"
#include "user_tool_awning_fx.h"
#include "user_tool_stairs_fx.h"

#include "ts/ObjectPlacementPermissions.h"
#include "ts/cTSUserToolModularStairs.h"
#include "ts/cTSUserToolModularStairsFlight.h"

#include <cstdint>
#include <cstring>

using namespace areafx;
using worldmath::TileQuadrant;

namespace {

using StairsTool = cTSUserToolModularStairs;
using Heights = cTSUserToolUndoableFloorElevation;
using Stairs = cTSUserToolUndoableModularStairs;

constexpr uint32_t kTrials = 2500;
constexpr uint32_t kRestedMessage = 0xed8b95b3, kDeleteKeyMessage = 0xecb3fb43, kBreakOffMessage = 0x8ca297e2;

struct Flights {
    Plain message;
    uint32_t messageType;
    bool isStandard;     // the message has the standard interface
    Rng draws;           // for what the stand-ins answer
    uint32_t unmodeled;  // bit: the number of the icon looked up; there is no such model
    uint32_t icons;      // looked up
    uint32_t decks;      // bit (hash of the quadrant)
    uint32_t emptySpots; // bit (hash of the window's point): no object is seen there
    uint32_t noGround;   // the same: nor ground
    uint64_t stood, failed;
};
Flights gFlights;

void *Callback()
{
    return gSide ? reinterpret_cast<void *>(&StairsTool::OnCursorRested) : static_cast<void *>(GameAddress<uint8_t>(0x69b529));
}

// ---- the timer ----

struct Timer {
    void **vt;
    uint8_t rest[0x14];
    bool active; // +0x18
};
Table &TimerTable()
{
    static Table table = [] {
        Table t;
        t.On(1, [](Timer *, void *, uint32_t value) -> bool {
             Log("timer +0x10 %u", value);
             return true;
         })
            .On(3, [](Timer *, void *, uint32_t period) -> bool {
                Log("timer period %u", period);
                return true;
            })
            .On(6, [](Timer *self, void *, uint32_t delay, void *holder) -> bool {
                Log("timer starts %u %s", delay, Name(holder).c_str());
                self->active = true;
                return true;
            })
            .On(7, [](Timer *self, void *) -> bool {
                Log("timer stops");
                self->active = false;
                return true;
            })
            .On(8, [](Timer *self, void *) -> bool { return self->active; })
            .On(9, [](Timer *, void *, const void *callback, void *data) -> bool {
                Log("timer calls back %d with %s", callback == Callback(), Name(data).c_str());
                return true;
            });
        return t;
    }();
    return table;
}
struct TimerStands {
    static void *__fastcall Construct(Timer *self, void *)
    {
        std::memset(static_cast<void *>(self), 0, sizeof(cRZCallbackTimer));
        self->vt = TimerTable().Slots();
        return self;
    }
    static void __fastcall Destruct(Timer *, void *) { Log("timer destroyed"); }
    // Our calls go to the bodies.
    static bool __fastcall SetUnidentified10(void *timer, void *, uint32_t value)
    {
        return reinterpret_cast<bool(__thiscall *)(void *, uint32_t)>(timer_standins::Table(timer)[1])(timer, value);
    }
    static bool __fastcall StartOnce(void *timer, void *, uint32_t delay, void *holder)
    {
        return reinterpret_cast<bool(__thiscall *)(void *, uint32_t, void *)>(timer_standins::Table(timer)[6])(timer, delay,
                                                                                                              holder);
    }
};
struct TimerServices {
    shape::StandIn construct{0x9ccf32, reinterpret_cast<void *>(&cRZCallbackTimer_Constructor), &TimerStands::Construct};
    shape::StandIn destruct{0x9ccfa9, reinterpret_cast<void *>(&cRZCallbackTimer_Destructor), &TimerStands::Destruct};
    TimerStandIns bodies;
    shape::CodePatch setUnidentified10{TimerBody(&cRZCallbackTimer::SetUnidentified10),
                                       shape::CodeOf(&TimerStands::SetUnidentified10)};
    shape::CodePatch startOnce{TimerBody(&cRZCallbackTimer::StartOnce), shape::CodeOf(&TimerStands::StartOnce)};
};

// Made without a timer, which would have to be entered in the image's set of them; it is never destroyed. Its report asks the
// allocator service for its lists.
const void *OwnVTable()
{
    const Cells services;
    const shape::CodePatch noTimer{reinterpret_cast<void *>(&cRZCallbackTimer_Constructor),
                                   shape::CodeOf(&TimerStands::Construct)};
    alignas(StairsTool) static uint8_t probe[sizeof(StairsTool)];
    ::new (probe) StairsTool;
    const void *table;
    std::memcpy(&table, probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolModularStairs", StairsTool::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

// ---- the rest of the world ----

uint32_t SpotHash(int32_t x, int32_t y) { return uint32_t(x * 3 + y * 7); }

struct StairsTables {
    Table database = AreaT().database, catalog = AreaT().catalog, record = AreaT().record, sceneSystem = FloorT().scene;
    Table messageServer = T().messageServer, message;

    StairsTables()
    {
        database.On(52, [](Plain *, void *, const Tile *tile, int32_t mask, bool visible) -> bool {
            return Bit(G().grounds, TileHash(tile) + uint32_t(int8_t(mask)) + (visible ? 0 : 9));
        });
        catalog.On(54, [](Plain *self, void *edx, uint32_t id) -> void * { return flightfx::FindStairs(self, edx, id); });
        record
            .On(27, [](FakeUndoable *self, void *, uint32_t index) -> void * {
                Log("%s object %u", Name(self).c_str(), index);
                return index < A().memory[IndexOf(self)].objects ? &W().object[index % kObjects] : nullptr;
            })
            .On(28, [](FakeUndoable *self, void *) -> uint32_t { return A().memory[IndexOf(self)].objects; });
        sceneSystem.On(23, [](Plain *, void *, const char *name, const uint32_t *group, const char *fallback, uint32_t iid,
                              void **out, const char *unused) -> void {
            const uint32_t number = gFlights.icons++;
            Log("find model %s %s %s %#x %s", name, Name(group).c_str(), Name(fallback).c_str(), iid, Name(unused).c_str());
            if (Bit(gFlights.unmodeled, number)) return;
            Plain &tree = W().modelTree;
            tree.shape = Bit(gFlights.unmodeled, number + 16) ? nullptr : &W().node[number % 10];
            tree.count.Add();
            *out = &tree;
        });
        messageServer
            .On(4, [](Plain *, void *, cIGZMessage2Standard *posted, bool urgent) -> bool {
                LogMessage(urgent ? "post urgently" : "post", posted);
                if (posted->HasData2()) Log("  and %#x", posted->GetData2());
                return true;
            })
            .On(5, [](Plain *, void *, void *target, uint32_t type) -> bool {
                Log("%s wants %#x", Name(target).c_str(), type);
                return true;
            })
            .On(6, [](Plain *, void *, void *target, uint32_t type) -> bool {
                Log("%s wants no %#x", Name(target).c_str(), type);
                return true;
            });
        Refs(message)
            .On(0, [](Plain *self, void *, uint32_t iid, void **out) -> bool {
                Log("message as %#x", iid);
                if (!gFlights.isStandard) return false;
                self->count.Add();
                *out = self;
                return true;
            })
            .On(4, [](Plain *, void *) -> uint32_t { return gFlights.messageType; });
    }
};

struct StairsStands {
    // What a flight leaves behind.
    static bool Leave(Stairs *stairs, SnapState *report)
    {
        Rng &draws = gFlights.draws;
        const bool stands = draws.Chance(70);
        ++(stands ? gFlights.stood : gFlights.failed);
        if (stairs) A().memory[IndexOf(stairs)].objects = stands || draws.Chance(30) ? 1 + draws.Below(9) : 0;
        Log("  stands %d, %zu reports before", stands, report->Reports().size());
        if (!stands || draws.Chance(5)) {
            report->Add(ObjectPlacement::SnapErrorReport(0x6d + int32_t(draws.Below(12)), ObjectPlacement::Vec3{1.0f, 2.0f, 0.0f}));
        }
        return stands;
    }
    static bool __cdecl PlaceFlightToGround(uint32_t stairsId, const TileQuadrant *top, bool charged, WorldPoint *end,
                                            Heights *heights, Stairs *stairs, SnapState *report)
    {
        Log("flight %u from %s/%u down to the ground: %d, %s %s, %s", stairsId, Words(top, 3).c_str(), top->quadrant, charged,
            Name(heights).c_str(), Name(stairs).c_str(), Words(end, 3).c_str());
        const bool stands = Leave(stairs, report);
        // At the top tile's edge, or some way on.
        if (stands) {
            const float length = 0.5f + 0.25f * float(gFlights.draws.Below(20));
            const flightfx::Direction ahead = flightfx::DirectionOf(top->quadrant);
            *end = {float(top->x) + 0.5f + ahead.x * length, float(top->y) + 0.5f + ahead.y * length,
                    top->level - int32_t(gFlights.draws.Below(2))};
        }
        return stands;
    }
    static bool __cdecl PlaceFlight(uint32_t stairsId, const TileQuadrant *top, bool wholeTiles, bool charged,
                                    const WorldPoint *end, Heights *heights, Stairs *stairs, SnapState *report)
    {
        Log("flight %u from %s/%u to %s: %d %d, %s %s", stairsId, Words(top, 3).c_str(), top->quadrant, Words(end, 3).c_str(),
            wholeTiles, charged, Name(heights).c_str(), Name(stairs).c_str());
        return Leave(stairs, report);
    }
    static bool __cdecl PickUpGroup(uint32_t group, Stairs *stairs, SnapState *report)
    {
        Log("group %u into %s, %zu reports", group, Name(stairs).c_str(), report->Reports().size());
        const bool goes = gFlights.draws.Chance(75);
        A().memory[IndexOf(stairs)].objects = goes ? 1 + gFlights.draws.Below(9) : 0;
        return goes;
    }
    static void __cdecl SetBoundFlag(nGZSceneGraph::cICompositionTreeNode *node, uint32_t value, uint32_t skip,
                                     uint32_t prune, uint32_t require, uint32_t keep)
    {
        Log("%s bound %u: %#x %#x %#x %#x", Name(node).c_str(), value & 0xff, skip, prune, require, keep);
    }
    static float *__cdecl TileCentreOnGround(float *out, const int32_t *tile)
    {
        const float centre[3] = {float(tile[0]) + 0.5f, float(tile[1]) + 0.5f, FromBits(tile[2])};
        return Stands::GroundHeight(out, centre);
    }
    static bool __cdecl Deck(const TileQuadrant *quadrant) { return Bit(gFlights.decks, QuadrantHash(quadrant)); }
};

struct StairsServices {
    AreaServices area;
    TimerServices timer;
    shape::StandIn toGround{0x7969ea, &stairsplacement::PlaceFlightToGround, &StairsStands::PlaceFlightToGround};
    shape::StandIn placeFlight{0x795875, &stairsplacement::PlaceFlight, &StairsStands::PlaceFlight};
    shape::StandIn pickUpGroup{0x797639, &placementrules::PickUpGroup, &StairsStands::PickUpGroup};
    shape::StandIn setBoundFlag{0xaeb210, &nGZSceneGraph::SetBoundFlagInTree, &StairsStands::SetBoundFlag};
    shape::StandIn tileCentre{0x7dd660, &worldmath::TileCentreOnGround, &StairsStands::TileCentreOnGround};
    shape::StandIn deck{0x7df850, &worldlot::AnyQuadrantIsDeckFoundationKind4, &StairsStands::Deck};

    void Reset(Rng &rng)
    {
        area.Reset(rng);
        static StairsTables tables;
        W().worldDb.vt = tables.database.Slots();
        F().catalog.vt = tables.catalog.Slots();
        W().sceneSystem.vt = tables.sceneSystem.Slots();
        W().messageServer.vt = tables.messageServer.Slots();
        for (FakeUndoable &record : W().record) SetTable(record.bytes, tables.record);
        flightfx::ResetProduct(rng);
        Flights &f = gFlights;
        Place(f.message, tables.message, "message");
        const auto mask = [&rng] { return rng.Next() ^ (rng.Next() << 12); };
        f.isStandard = rng.Chance(85);
        f.messageType = kRestedMessage;
        f.draws = Rng{rng.Next()};
        f.unmodeled = f.icons = 0;
        f.decks = mask() & mask();
        f.emptySpots = mask() & mask();
        f.noGround = mask() & mask();
        A().chosen = 1 + rng.Below(30);
        G().grounds = rng.Chance(50) ? mask() | mask() : mask();
        G().decks4 = rng.Chance(50) ? 0 : mask() & mask();
        F().inside = rng.Chance(80) ? 0xffffffff : mask();
        for (FakeObject &object : W().object) object.group = int32_t(rng.Below(4)) + 3;
    }
};

struct MadeStairs : MadeTool<StairsTool> {
    explicit MadeStairs(difftest::Context &ctx) : MadeTool(ctx, 0x699d19, 0x699e0d)
    {
        Register(Get(), nullptr, "tool");
        Replace(31, kToolSlots, [](void *, void *, int32_t x, int32_t y, float *out, bool underground) -> bool {
            Log("floor seen at %d %d, %d", x, y, underground);
            const float at[3] = {float(x) * 0.25f, float(y) * 0.5f, FromBits((x + y) % 3)};
            const bool seen = !Bit(gFlights.noGround, SpotHash(x, y));
            if (seen) std::memcpy(out, at, sizeof(at));
            return seen;
        });
        Replace(52, kToolSlots, [](void *, void *, int32_t x, int32_t y, float *out, float *distance) -> void * {
            Log("object seen at %d %d, %s", x, y, Name(distance).c_str());
            if (Bit(gFlights.emptySpots, SpotHash(x, y))) return nullptr;
            const float at[3] = {float(x) * 0.75f, float(y) * 1.25f, float(x + y)};
            std::memcpy(out, at, sizeof(at));
            return &W().model[SpotHash(x, y) % kObjects];
        });
    }

    void LogState()
    {
        StairsTool *const tool = Get();
        Log("stairs %u mode %d records %s %s %s", tool->mStairsId, tool->mMode, Name(tool->mPreviewHeights.Get()).c_str(),
            Name(tool->mHeights.Get()).c_str(), Name(tool->mStairs.Get()).c_str());
        std::string icons;
        for (uint32_t icon = 0; icon < StairsTool::kIconCount; ++icon)
            icons += Name(tool->mIcons[icon].Get()) + (tool->mIconShown[icon] ? " shown " : " ");
        Log("icons %s", icons.c_str());
        LogReports("why not", tool->mReport);
        Log("%s top %s/%u", Words(&tool->mUnidentifiedB8, 3).c_str(), Words(&tool->mTop, 3).c_str(), tool->mTop.quadrant);
        Log("end %s last %s group %#x", Words(&tool->mEnd, 3).c_str(), Words(&tool->mLastEnd, 3).c_str(), tool->mPickedGroup);
        Log("reveals %d price %d cost %d cursor %s", tool->mRevealing, tool->mStepPrice, tool->mCost,
            Name(tool->mCursorEffect).c_str());
        Log("base %d %d %d", tool->mUnidentified4C, tool->mCursorOnLot, tool->mHasValidPos);
    }
};

enum Step { kMessage = 3, kInit = 4, kShutdown = 5, kKey = 10, kCommand = 11, kReveal = 13, kClassId = 15, kEventDown = 43,
            kEventUp = 44, kEventMove = 45, kDeactivate = 49, kBreakOff = 50, kMove = 55, kPress = 56, kRelease = 57,
            kDrag = 58 };

GroundCursorPos OnTile(Rng &rng, const TileQuadrant &tile)
{
    return {float(tile.x) + 0.125f * float(rng.Below(8)), float(tile.y) + 0.125f * float(rng.Below(8)), tile.level};
}

void PrepareTool(MadeStairs &tool, Rng &rng)
{
    tool->mStairsId = 99; // Init has to set these two
    tool->mStepPrice = 7;
    tool->mNextStep = 0;
    tool->mUnidentified4C = tool->mCursorOnLot = 0;
    tool->mSuppressUndoCost = rng.Chance(30);
    tool->mRevealing = rng.Chance(20);
}

struct Driver {
    MadeStairs &tool;
    Rng &rng;
    int32_t level = int32_t(rng.Below(3));
    // The button goes up near where it went down.
    int32_t spot[2] = {int32_t(rng.Below(30)), int32_t(rng.Below(30))};

    static bool NeedsRecords(Step step)
    {
        switch (step) {
        case kInit:
        case kShutdown:
        case kKey:
        case kClassId:
        case kDeactivate:
        case kBreakOff:
        case kMove: return false;
        default: return true;
        }
    }
    // The tool has its records and icons. An Init without a choice makes none; a wrong one never does.
    bool IsReady()
    {
        for (uint32_t tries = 0; !tool->mStairs || !tool->mIcons[StairsTool::kArrow]; ++tries) {
            if (tries == 40) {
                Log("never ready");
                return false;
            }
            Run(kInit);
        }
        return true;
    }
    void Run(Step step)
    {
        if (NeedsRecords(step) && !IsReady()) return;
        Log("step %d", step);
        if (rng.Chance(30)) spot[rng.Below(2)] = int32_t(rng.Below(30));
        GroundCursorPos position{rng.Quarter(12, 40) + 0.0625f, rng.Quarter(12, 40) + 0.03125f, level};
        if (rng.Chance(50) && tool->mTop.x >= 0) position = OnTile(rng, tool->mTop);
        tool->mCursorPos = position;
        const uint32_t word = rng.Next();
        switch (step) {
        case kMessage:
            gFlights.messageType = rng.Chance(80) ? kRestedMessage : 77;
            tool->mCursorOnLot = uint8_t(rng.Chance(80));
            Log("answers %d", tool.Slot<bool>(kMessage, rng.Chance(92) ? &gFlights.message : nullptr));
            break;
        case kInit: Log("answers %d", tool.Slot<bool>(kInit, rng.Chance(97) ? &A().choice : nullptr)); break;
        case kShutdown: Log("answers %d", tool.Slot<bool>(kShutdown)); break;
        case kKey: {
            static constexpr uint32_t kTypes[] = {kDeleteKeyMessage, kDeleteKeyMessage, kBreakOffMessage, 77};
            gFlights.messageType = rng.Pick(kTypes);
            // The second word is a byte.
            const uint32_t handled = (word << 8) | uint32_t(rng.Chance(20));
            Plain *const message = rng.Chance(92) ? &gFlights.message : nullptr;
            Log("answers %u", tool.Slot<uint32_t>(kKey, message, handled) & 0xff);
            break;
        }
        case kCommand: tool.Slot<void>(kCommand, (word << 16) | rng.Below(6)); break;
        case kReveal:
            tool->mRevealing = rng.Chance(80);
            tool->mNextStep = int32_t(rng.Below(6));
            A().memory[IndexOf(tool->mStairs.Get())].objects = rng.Below(6);
            tool.Slot<void>(kReveal);
            Log("next %d", tool->mNextStep);
            break;
        case kClassId: Log("answers %#x", tool.Slot<uint32_t>(kClassId)); break;
        case kEventDown:
        case kEventUp:
        case kEventMove:
            tool->mHasValidPos = rng.Chance(60);
            tool->mUnidentified4C = uint8_t(rng.Chance(8));
            tool->mButtonDown = rng.Chance(50);
            tool.Slot<void>(step, spot);
            break;
        case kDeactivate:
            tool->mCursorOnLot = uint8_t(rng.Chance(50));
            tool.Slot<void>(kDeactivate);
            break;
        case kBreakOff: tool.Slot<void>(kBreakOff); break;
        case kMove: tool.Slot<void>(kMove, &position); break;
        case kPress: tool.Slot<void>(kPress, &position); break;
        case kRelease:
        case kDrag:
            tool->mUnidentified4C = uint8_t(rng.Chance(8));
            tool.Slot<void>(step, &position);
            break;
        }
        tool.LogState();
    }
};
Step AnyStep(Rng &rng)
{
    static constexpr Step kSteps[] = {kMessage, kMessage,   kInit,       kShutdown, kKey,  kCommand, kCommand, kEventDown, kEventUp,
                                      kEventMove, kDeactivate, kBreakOff, kMove,    kPress, kPress,  kDrag,    kDrag,      kRelease};
    return rng.Pick(kSteps);
}

// The step after a few others, and one or none after it: the undo manager keeps the records it gets, and there are not many.
void CompareStep(difftest::Context &ctx, Step step, size_t outcomes)
{
    StairsServices services;
    gFlights.stood = gFlights.failed = 0;
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeStairs tool(ctx);
        PrepareTool(tool, rng);
        Driver driver{tool, rng};
        if (rng.Chance(85)) driver.Run(kInit);
        uint32_t ups = 0;
        for (uint32_t n = rng.Below(5); n; --n) {
            const Step other = AnyStep(rng);
            const bool isUp = other == kRelease || other == kEventUp;
            if (!isUp || !ups) driver.Run(other);
            ups += isUp;
        }
        if (rng.Chance(60) && (step == kEventUp || step == kEventMove)) tool->mMode = StairsTool::kDemolish;
        if (rng.Chance(75) && step == kEventUp) driver.Run(kEventDown);
        if (rng.Chance(70) && step == kRelease) driver.Run(rng.Chance(50) ? kPress : kDrag);
        driver.Run(step);
        if (rng.Chance(30)) driver.Run(AnyStep(rng));
    });
    fuzz::RequireOccurred(ctx, "a flight stood", gFlights.stood, 100);
    fuzz::RequireOccurred(ctx, "a flight did not", gFlights.failed, 100);
}

// One of the tool's functions after a few steps: `body(rng, tool)`.
template <class Body> void CompareTool(difftest::Context &ctx, size_t outcomes, Body body)
{
    StairsServices services;
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeStairs tool(ctx);
        PrepareTool(tool, rng);
        Driver driver{tool, rng};
        driver.Run(kInit);
        driver.Run(rng.Chance(50) ? kPress : kMessage);
        if (rng.Chance(40)) driver.Run(kDrag);
        if (!driver.IsReady()) return;
        body(rng, tool);
        tool.LogState();
    });
}
TileQuadrant AnyTop(Rng &rng)
{
    return {int32_t(rng.Below(8)), int32_t(rng.Below(8)), int32_t(rng.Below(3)), flightfx::AnySide(rng)};
}

} // namespace

// ==== the class ====

DIFF_TEST(StairsTool_Constructor, 0x699d19)
{
    StairsServices services;
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        services.Reset(rng);
        madefx::Made<StairsTool> tool(ctx, 0x699d19, 0x699e0d);
        Log("table %d", HasTable(tool.Get(), 0, StairsTool::kVTable));
        // The id (+0x68) and the next step (+0xe4) are left as they were.
        std::string shown;
        for (const bool icon : tool->mIconShown) shown += icon ? '1' : '0';
        Log("records and icons %s shown %s mode %d", Words(&tool->mPreviewHeights, 8).c_str(), shown.c_str(), tool->mMode);
        LogReports("why not", tool->mReport);
        Log("%s top %s/%u end %s reveals %d", Words(&tool->mUnidentifiedB8, 3).c_str(), Words(&tool->mTop, 3).c_str(),
            tool->mTop.quadrant, Words(&tool->mEnd, 3).c_str(), tool->mRevealing);
        Log("group and last end %s price and cost %s", Words(&tool->mPickedGroup, 4).c_str(),
            Words(&tool->mStepPrice, 2).c_str());
        Log("base %u %s", tool->mRefCount, Name(tool->mCursorEffect).c_str());
    });
}
DIFF_TEST(StairsTool_Create, 0x69a37e)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x69a37e);
    const TimerServices timer;
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? StairsTool::Create() : create();
        auto *const tool = static_cast<StairsTool *>(made);
        Log("table %d count %u mode %d", HasTable(made, 0, StairsTool::kVTable), tool->mRefCount, tool->mMode);
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        void **const table = *static_cast<void ***>(made);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
// What the tool still holds is let go of: Finish() reports every count.
DIFF_TEST(StairsTool_Destructor, 0x699e0d)
{
    StairsServices services;
    CompareSeeded(ctx, 20, 400, [&](Rng &rng) {
        services.Reset(rng);
        MadeStairs tool(ctx);
        PrepareTool(tool, rng);
        Driver driver{tool, rng};
        for (uint32_t n = rng.Below(5); n; --n) driver.Run(AnyStep(rng));
    });
}
DIFF_TEST(StairsTool_DeletingDestructor, 0x699eed)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x69a37e);
    StairsServices services;
    CompareSides(ctx, 4, 300, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? StairsTool::Create() : create();
        auto *const tool = static_cast<StairsTool *>(block);
        if (rng.Chance(60)) Hold(tool->mPreviewHeights, &W().record[7], &W().record[7].count);
        if (rng.Chance(60)) Hold(tool->mHeights, &W().record[8], &W().record[8].count);
        if (rng.Chance(60)) Hold(tool->mStairs, &W().record[9], &W().record[9].count);
        for (uint32_t icon = 0; icon < StairsTool::kIconCount; ++icon) {
            if (rng.Chance(60)) Hold(tool->mIcons[icon], &W().node[icon], &W().node[icon].count);
        }
        const uint32_t flags = rng.Below(4);
        void **const table = *static_cast<void ***>(block);
        void *const result = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
            ::operator delete(block, sizeof(StairsTool));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

// ==== its slots ====

DIFF_TEST(StairsTool_Message, 0x69a29e) { CompareStep(ctx, kMessage, 1500); }
DIFF_TEST(StairsTool_Init, 0x69a4b2) { CompareStep(ctx, kInit, 1500); }
DIFF_TEST(StairsTool_Shutdown, 0x69b0b2) { CompareStep(ctx, kShutdown, 1500); }
DIFF_TEST(StairsTool_Key, 0x69a773) { CompareStep(ctx, kKey, 1500); }
DIFF_TEST(StairsTool_Command, 0x69b11a) { CompareStep(ctx, kCommand, 1500); }
DIFF_TEST(StairsTool_Reveal, 0x69af8e) { CompareStep(ctx, kReveal, 1500); }
DIFF_TEST(StairsTool_ClassId, 0x69a3b3) { CompareStep(ctx, kClassId, 1500); }
DIFF_TEST(StairsTool_OnEventDown, 0x69a84e) { CompareStep(ctx, kEventDown, 1500); }
DIFF_TEST(StairsTool_OnEventUp, 0x69a889) { CompareStep(ctx, kEventUp, 1500); }
DIFF_TEST(StairsTool_OnEventMove, 0x69aada) { CompareStep(ctx, kEventMove, 1500); }
DIFF_TEST(StairsTool_OnDeactivateTool, 0x69a269) { CompareStep(ctx, kDeactivate, 1500); }
DIFF_TEST(StairsTool_BreakOff, 0x699f0f) { CompareStep(ctx, kBreakOff, 1500); }
DIFF_TEST(StairsTool_Move, 0x69aab0) { CompareStep(ctx, kMove, 1500); }
DIFF_TEST(StairsTool_Press, 0x69a942) { CompareStep(ctx, kPress, 1500); }
DIFF_TEST(StairsTool_Release, 0x69ab77) { CompareStep(ctx, kRelease, 1500); }
DIFF_TEST(StairsTool_Drag, 0x69a9c2) { CompareStep(ctx, kDrag, 1500); }

// ==== the steps of those ====

DIFF_TEST(StairsTool_SetTop, 0x699fd1)
{
    uint64_t kept = 0, turned = 0;
    CompareTool(ctx, 1500, [&](Rng &rng, MadeStairs &tool) {
        G().grounds = rng.Next() ^ (rng.Next() << 12);
        if (rng.Chance(75)) G().grounds |= rng.Next() ^ (rng.Next() << 12);
        GroundCursorPos position{rng.Quarter(12, 40), rng.Quarter(12, 40), int32_t(rng.Below(3))};
        if (rng.Chance(80)) position.x += 0.0625f, position.y += 0.03125f;
        tool.Call(ctx, 0x699fd1, &StairsTool::SetTop, &position);
        TileQuadrant nearest;
        worldmath::PositionToTileQuadrant(&nearest, &position.x);
        ++(nearest.quadrant == tool->mTop.quadrant ? kept : turned);
    });
    fuzz::RequireOccurred(ctx, "the nearest side", kept, 500);
    fuzz::RequireOccurred(ctx, "another", turned, 500);
}
DIFF_TEST(StairsTool_PreviewToGround, 0x69b293)
{
    CompareTool(ctx, 1000, [&](Rng &rng, MadeStairs &tool) {
        tool->mTop = AnyTop(rng);
        tool.Call(ctx, 0x69b293, &StairsTool::PreviewToGround);
        if (rng.Chance(40)) tool.Call(ctx, 0x69b293, &StairsTool::PreviewToGround);
    });
}
DIFF_TEST(StairsTool_PreviewTo, 0x69b401)
{
    CompareTool(ctx, 1000, [&](Rng &rng, MadeStairs &tool) {
        tool->mTop = AnyTop(rng);
        const GroundCursorPos position = AnyPosition(rng, int32_t(rng.Below(3)));
        tool.Call(ctx, 0x69b401, &StairsTool::PreviewTo, &position, rng.Chance(50), rng.Chance(50) ? State() : nullptr);
    });
}
DIFF_TEST(StairsTool_PriceFlight, 0x699f3d)
{
    CompareTool(ctx, 1000, [&](Rng &rng, MadeStairs &tool) {
        tool->mTop = AnyTop(rng);
        tool->mStepPrice = int32_t(rng.Below(90));
        const WorldPoint end{rng.Quarter(0, 40) + 0.03125f * float(rng.Below(8)), rng.Quarter(0, 40), int32_t(rng.Below(3))};
        tool.Call(ctx, 0x699f3d, &StairsTool::PriceFlight, &end, rng.Chance(50));
    });
}
DIFF_TEST(StairsTool_KeepFlight, 0x69b183)
{
    CompareTool(ctx, 500, [&](Rng &rng, MadeStairs &tool) {
        A().memory[IndexOf(tool->mStairs.Get())].objects = rng.Below(3);
        tool.Call(ctx, 0x69b183, &StairsTool::KeepFlight);
    });
}
DIFF_TEST(StairsTool_RenewRecords, 0x69ad57)
{
    CompareTool(ctx, 500, [&](Rng &, MadeStairs &tool) { tool.Call(ctx, 0x69ad57, &StairsTool::RenewRecords); });
}
DIFF_TEST(StairsTool_GroupAt, 0x69b23c)
{
    uint64_t groups = 0, none = 0;
    CompareTool(ctx, 500, [&](Rng &rng, MadeStairs &tool) {
        for (FakeModel &model : W().model) {
            if (rng.Chance(20)) model.owner = nullptr;
        }
        const auto x = int32_t(rng.Below(30)), y = int32_t(rng.Below(30));
        const uint32_t group = tool.Call(ctx, 0x69b23c, &StairsTool::GroupAt, x, y);
        ++(group == StairsTool::kNoGroup ? none : groups);
        Log("group %#x", group);
    });
    fuzz::RequireOccurred(ctx, "a flight was hit", groups, 300);
    fuzz::RequireOccurred(ctx, "none was", none, 300);
}
// Icons shown before, and ends on the top tile and off it.
template <class Body> void CompareIcons(difftest::Context &ctx, size_t outcomes, Body body)
{
    CompareTool(ctx, outcomes, [&](Rng &rng, MadeStairs &tool) {
        tool->mTop = AnyTop(rng);
        if (rng.Chance(30)) tool->mTop.quadrant = uint8_t(rng.Below(16));
        tool->mEnd = {tool->mTop.x, tool->mTop.y, tool->mTop.level};
        if (rng.Chance(70)) tool->mEnd = {int32_t(rng.Below(8)), int32_t(rng.Below(8)), int32_t(rng.Below(3))};
        for (bool &shown : tool->mIconShown) shown = rng.Chance(50);
        body(rng, tool);
    });
}
DIFF_TEST(StairsTool_ShowGoodIcons, 0x69b028)
{
    CompareIcons(ctx, 1000, [&](Rng &, MadeStairs &tool) { tool.Call(ctx, 0x69b028, &StairsTool::ShowGoodIcons); });
}
DIFF_TEST(StairsTool_ShowBadIcon, 0x69af73)
{
    CompareIcons(ctx, 1000, [&](Rng &, MadeStairs &tool) { tool.Call(ctx, 0x69af73, &StairsTool::ShowBadIcon); });
}
DIFF_TEST(StairsTool_HideIcons, 0x69a3b9)
{
    CompareIcons(ctx, 1000, [&](Rng &rng, MadeStairs &tool) {
        F().inside = rng.Next() ^ (rng.Next() << 12);
        tool.Call(ctx, 0x69a3b9, &StairsTool::HideIcons);
    });
}
// The original's are members, though neither looks at the tool.
DIFF_TEST(StairsTool_PlaceIcon, 0x69adff)
{
    using Node = nGZSceneGraph::cIRenderableNode;
    const auto original = ctx.Original<void(__thiscall *)(void *, const TileQuadrant *, Node *)>(0x69adff);
    CompareIcons(ctx, 1000, [&](Rng &rng, MadeStairs &tool) {
        TileQuadrant place = AnyTop(rng);
        if (rng.Chance(20)) place.quadrant = uint8_t(rng.Below(16));
        auto *const node = reinterpret_cast<Node *>(&W().node[rng.Below(10)]);
        if (gSide) StairsTool::PlaceIcon(&place, node);
        else original(tool.Get(), &place, node);
    });
}
DIFF_TEST(StairsTool_FindIcon, 0x78e5a2)
{
    using Icon = cRZAutoRefCount<nGZSceneGraph::cIRenderableNode>;
    const auto original = ctx.Original<void *(__thiscall *)(void *, void *, const char *)>(0x78e5a2);
    uint64_t found = 0, none = 0;
    CompareTool(ctx, 500, [&](Rng &rng, MadeStairs &tool) {
        gFlights.unmodeled = rng.Next() ^ (rng.Next() << 12);
        const char *const name = rng.Chance(50) ? "stairs icon" : "arrow";
        alignas(Icon) uint8_t bytes[sizeof(Icon)];
        if (gSide) ::new (bytes) Icon(StairsTool::FindIcon(name));
        else if (original(tool.Get(), bytes, name) != bytes) Log("another result");
        auto *const icon = reinterpret_cast<Icon *>(bytes);
        ++(*icon ? found : none);
        Log("icon %s", Name(icon->Get()).c_str());
        icon->~Icon();
    });
    fuzz::RequireOccurred(ctx, "an icon", found, 300);
    fuzz::RequireOccurred(ctx, "none", none, 300);
}
DIFF_TEST(StairsTool_OnCursorRested, 0x69b529)
{
    const auto original = ctx.Original<void(__cdecl *)(void *)>(0x69b529);
    StairsServices services;
    CompareSides(ctx, 1, 20, [&](Rng &rng) {
        services.Reset(rng);
        if (gSide) StairsTool::OnCursorRested(nullptr);
        else original(nullptr);
    });
}
