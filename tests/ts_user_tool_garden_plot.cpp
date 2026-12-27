// Differential tests for the tool that lays out garden plots (src/ts/cTSUserToolGardenPlot.h, vtable 0xdeb8dc).
//
// Tools are built, called through their own tables and destroyed by their own side's code, in the world of
// tests/user_tool_awning_fx.h. What the plots' records do to the lot is stood in: logged, with answers from the state.
// Compared: answers, what the records, the scene, the window and the undo manager are told in its order, the tool's fields,
// and the references to everything.
//
// Narrowings (docs/verification.md):
// 0x6b4019, 0x6b487b, 0x6b4612 and 0x6b4698 narrowed: the tool is initialised and active; 0x6b42c6 calls on the record and
//   0x6b4039 on the box's shape unchecked. The window's mouse and cancel events only reach an active tool.
// 0x6b4358 narrowed: a tile has the objects it counts; 0x6b438e asks each for its info unchecked.
// 0x6b4c42 narrowed: the catalogue knows the plot; 0x6b4c5e reads its definition unchecked.
// 0x6b4ca9 narrowed: no coordinate is -0.0, which the additions of 0.0 before the box is made would make 0.0; rounding a
//   position (0x7dd870) gives none on a lot.
// testselect: src/ts/cTSUserToolAwningParts.size.cpp
#include "user_tool_awning_fx.h"

#include "ts/ObjectPlacementPermissions.h"
#include "ts/OwnedObjects.h"
#include "ts/cTSUserToolAwningParts.h"
#include "ts/cTSUserToolGardenPlot.h"
#include "ts/cTSUserToolUndoableObject.h"

#include <cstdint>
#include <cstring>

using namespace areafx;

namespace {

using Garden = cTSUserToolGardenPlot;
using ObjectRecord = cTSUserToolUndoableObject;
using toolparts::AreaMode;

constexpr uint32_t kTrials = 2500;

const void *OwnVTable()
{
    static const Garden probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolGardenPlot", Garden::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

struct Plots {
    uint32_t animated;    // bit: the object's id
    uint32_t noRoom;      // bit (hash of the place): a plot may not stand there
    uint32_t unplaceable; // the same for its record
    uint32_t unturned, unmade;
    uint32_t made;        // how many there were
};
Plots gPlots;

FakeObject *ObjectOf(FakeUndoable *record) { return static_cast<FakeObject *>(record->Object()->mObject.Get()); }

struct PlotStands {
    static bool __fastcall CreateObject(FakeUndoable *self, void *, uint32_t guid)
    {
        const uint32_t number = gPlots.made++;
        const bool made = !Bit(gPlots.unmade, number);
        Log("%s makes %u: %d", Name(self).c_str(), guid, made);
        SetRecordObject(IndexOf(self), made ? &W().object[number % kObjects] : nullptr);
        return made;
    }
    static bool __fastcall PickUpObject(FakeUndoable *self, void *, FakeObject *object)
    {
        Log("%s picks up %s", Name(self).c_str(), Name(object).c_str());
        SetRecordObject(IndexOf(self), object);
        return object != nullptr;
    }
    static bool __fastcall DeleteObject(FakeUndoable *self, void *)
    {
        Log("%s deletes %s", Name(self).c_str(), Name(ObjectOf(self)).c_str());
        return true;
    }
    static bool __fastcall TurnObject(FakeUndoable *self, void *, const int32_t *facing)
    {
        Log("%s turns to %d", Name(self).c_str(), *facing);
        return !Bit(gPlots.unturned, uint32_t(ObjectOf(self)->id));
    }
    static bool __fastcall PlaceAt(FakeUndoable *self, void *, const float *position, float height)
    {
        Log("%s goes to %s, %08x", Name(self).c_str(), Words(position, 3).c_str(), Bits(height));
        return !Bit(gPlots.unplaceable, PointHash(position));
    }
    static bool __cdecl CanPlace(ifaces::cTSObject *object, const float *position, const int32_t *facing, float height,
                                 SnapState *state)
    {
        if (state) Die("can place", "state");
        return !Bit(gPlots.noRoom, PointHash(position) + uint32_t(static_cast<FakeObject *>(object)->id) / 4 +
                                       uint32_t(*facing) + uint32_t(int32_t(height)) * 3);
    }
    static void __cdecl CreateOwned(uint32_t guid, ifaces::cTSObject *owner, const WorldPoint *position)
    {
        Log("%#x of %s at %s", guid, Name(owner).c_str(), Words(position, 3).c_str());
    }
    static void *__cdecl TileObject(int32_t index, const Tile *tile, int32_t footprints)
    {
        if (footprints != 1) Die("tile object", "footprints");
        return &W().object[(TileHash(tile) + uint32_t(index) * 5) % kObjects];
    }
};

struct PlotServices {
    AreaServices area;
    shape::StandIn createObject{0x6b66e3, &ObjectRecord::CreateObject, &PlotStands::CreateObject};
    shape::StandIn pickUpObject{0x6b6878, &ObjectRecord::PickUpObject, &PlotStands::PickUpObject};
    shape::StandIn deleteObject{0x6b6909, &ObjectRecord::DeleteObject, &PlotStands::DeleteObject};
    shape::StandIn turnObject{0x6b6860, &ObjectRecord::TurnObject, &PlotStands::TurnObject};
    shape::StandIn placeAt{0x6b6981, &ObjectRecord::PlaceAt, &PlotStands::PlaceAt};
    shape::StandIn canPlace{0x7985d3, &placementrules::CanPlaceObject, &PlotStands::CanPlace};
    shape::StandIn createOwned{0x7979df, &objecttool::CreateOwnedObject, &PlotStands::CreateOwned};

    void Reset(Rng &rng)
    {
        area.Reset(rng);
        A().chosen = kFirstMasterGuid + rng.Below(kObjects);
        const auto mask = [&rng] { return rng.Next() ^ (rng.Next() << 12); };
        const auto few = [&] { return rng.Chance(60) ? 0u : mask() & mask() & mask(); };
        gPlots.animated = few();
        gPlots.noRoom = few();
        gPlots.unplaceable = few();
        gPlots.unturned = few();
        gPlots.unmade = few();
        gPlots.made = 0;
        for (int i = 0; i < kObjects; ++i) {
            FakeObject &object = W().object[i];
            W().info[i].dataId = rng.Chance(30) ? A().chosen : 40u + rng.Below(4);
            W().master[i].definition = &W().definition[i];
            W().definition[i].price = int32_t(rng.Below(400));
            if (rng.Chance(60)) {
                for (FakeObject *&held : object.held) held = nullptr;
            }
            Animate(object);
        }
    }

private:
    // The object table's class ends the run at slot 121, which the shared fake does not know.
    static void Animate(FakeObject &object)
    {
        constexpr size_t kInterfaceSlots = 359;
        static void *slots[kInterfaceSlots];
        if (!slots[0]) {
            std::memcpy(slots, *static_cast<const void *const *>(static_cast<const void *>(&object)), sizeof(slots));
            uint32_t(__fastcall *const answer)(FakeObject *) = [](FakeObject *self) -> uint32_t {
                return fuzz::DirtyBool(Bit(gPlots.animated, uint32_t(self->id)));
            };
            slots[121] = reinterpret_cast<void *>(answer);
        }
        void **const table = slots;
        std::memcpy(static_cast<void *>(&object), &table, sizeof(table));
    }
};

struct MadeGarden : MadeTool<Garden> {
    // Inside a run, over the one that tests/user_tool_object_fx.h sets for a whole test.
    shape::StandIn tileObject{0x7e3690, &worldobjects::TileObject, &PlotStands::TileObject};

    explicit MadeGarden(difftest::Context &ctx) : MadeTool(ctx, 0x6b3edd, 0x6b3f92) {}

    void LogState()
    {
        Garden *const tool = Get();
        Log("box %s %s stays %d drags %d", Name(tool->mBox.mShape.Get()).c_str(), Name(tool->mBox.mNode.Get()).c_str(),
            tool->mMayStay, tool->mDragging);
        Log("modes %d %d last %s start %s", tool->mMode, tool->mChosenMode, Words(&tool->mLast, 3).c_str(),
            Words(&tool->mStart, 3).c_str());
        Log("height %08x new %d affordable %d tiles %s", Bits(tool->mPlotHeight), tool->mNewPlots, tool->mAffordable,
            Words(&tool->mTiles, 6).c_str());
        Log("plot %u record %s cursor %s", tool->mPlotGuid, Name(tool->mPlots.Get()).c_str(),
            Name(tool->mCursorEffect).c_str());
        Log("base %d %d %d", tool->mUnidentified4C, tool->mCursorOnLot, tool->mHasValidPos);
    }
};

enum Step { kInit = 4, kShutdown = 5, kCommand = 11, kClassId = 15, kActivate = 38, kDeactivate = 49, kBreakOff = 50,
            kMove = 55, kPress = 56, kRelease = 57, kDrag = 58 };

// Some of the rooms the tool may be used in, which it asks about in an apartment.
void PrepareTool(MadeGarden &tool, Rng &rng)
{
    tool->mPlotGuid = kFirstMasterGuid + rng.Below(kObjects); // Init sets the chosen one
    tool->mUnidentified4C = tool->mCursorOnLot = 0;
    tool->mSuppressUndoCost = rng.Chance(30);
    tool->mAptSubLotToolsDisabled = rng.Chance(25);
    tool->mDisabledObjectIds.assign(rng.Below(3), 0);
}

struct Driver {
    MadeGarden &tool;
    Rng &rng;
    int32_t level = rng.Chance(75) ? 0 : 1;
    bool active = false;

    void Prepare(Step step)
    {
        const bool needsAll = step == kBreakOff || step == kPress || step == kRelease || step == kDrag;
        if (needsAll && !tool->mPlots) Run(kInit);
        if (needsAll && !active) Run(kActivate);
        if (step == kDrag && tool->mStart.x < 0.0f) Run(kPress); // a drag has a start
    }
    void Run(Step step)
    {
        Prepare(step);
        Log("step %d", step);
        // Near where the drag starts: every plot is a record.
        GroundCursorPos position = AnyPosition(rng, level);
        if (step == kDrag || step == kRelease) {
            position.x = tool->mStart.x + rng.Quarter(-2, 17);
            position.y = tool->mStart.y + rng.Quarter(-2, 17);
        }
        const uint32_t word = rng.Next();
        switch (step) {
        case kInit: Log("answers %d", tool.Slot<bool>(kInit, &A().choice)); break;
        case kShutdown:
            Log("answers %d", tool.Slot<bool>(kShutdown));
            tool.GiveWindow();
            break;
        case kCommand: tool.Slot<void>(kCommand, (word << 16) | rng.Below(5)); break;
        case kClassId: Log("answers %#x", tool.Slot<uint32_t>(kClassId)); break;
        case kActivate:
            tool.Slot<void>(kActivate);
            active = true;
            break;
        case kDeactivate:
            tool.Slot<void>(kDeactivate);
            active = false;
            break;
        case kBreakOff: tool.Slot<void>(kBreakOff); break;
        case kPress:
            tool->mButtonDown = true;
            tool.Slot<void>(kPress, &position);
            break;
        case kRelease:
            tool->mUnidentified4C = uint8_t(rng.Chance(8));
            tool->mButtonDown = false;
            tool.Slot<void>(kRelease, &position);
            break;
        case kDrag:
            tool->mUnidentified4C = uint8_t(rng.Chance(8));
            if (rng.Chance(15)) position = tool->mStart;
            else if (rng.Chance(15) && tool->mLast.x >= 0.0f) position = tool->mLast;
            if (rng.Chance(10)) position.level ^= 1; // the same place on another level is another place
            tool.Slot<void>(kDrag, &position);
            break;
        case kMove: tool.Slot<void>(kMove, &position); break;
        }
        tool.LogState();
    }
};
Step AnyStep(Rng &rng)
{
    static constexpr Step kSteps[] = {kInit, kShutdown, kCommand, kCommand, kActivate, kDeactivate, kBreakOff, kMove,
                                      kPress, kPress,   kRelease, kDrag,    kDrag,     kDrag};
    return rng.Pick(kSteps);
}

// The step after a few others, and one or none after it: the undo manager keeps the records it gets, and there are not many.
void CompareStep(difftest::Context &ctx, Step step, size_t outcomes)
{
    PlotServices services;
    uint64_t kept = 0, broken = 0;
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeGarden tool(ctx);
        PrepareTool(tool, rng);
        Driver driver{tool, rng};
        if (rng.Chance(85)) {
            driver.Run(kInit);
            driver.Run(kActivate);
        }
        for (uint32_t n = rng.Below(5); n; --n) {
            const Step other = AnyStep(rng);
            if (other != kRelease || step != kRelease) driver.Run(other);
        }
        if (rng.Chance(70) && (step == kRelease || step == kBreakOff)) {
            driver.Run(kPress);
            driver.Run(kDrag);
        }
        ++(tool->mMayStay ? kept : broken);
        driver.Run(step);
        if (rng.Chance(30) && step != kRelease) driver.Run(AnyStep(rng));
    });
    fuzz::RequireOccurred(ctx, "the plots may be placed", kept, 100);
    fuzz::RequireOccurred(ctx, "no plots, or they may not", broken, 100);
}

// One of the tool's functions in the middle of a drag: `body(rng, tool)`.
template <class Body> void CompareDrag(difftest::Context &ctx, size_t outcomes, Body body)
{
    PlotServices services;
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeGarden tool(ctx);
        PrepareTool(tool, rng);
        Driver driver{tool, rng};
        driver.Run(kInit);
        driver.Run(kActivate);
        driver.Run(kPress);
        if (rng.Chance(30)) driver.Run(kDrag);
        tool->mMode = rng.Chance(50) ? AreaMode::kCreate : AreaMode::kDemolish;
        body(rng, tool);
        tool.LogState();
    });
}
void PutTiles(Rng &rng, MadeGarden &tool)
{
    tool->mTiles.mFirst = AnyCell(rng, tool->mStart.level);
    tool->mTiles.mEnd = tool->mTiles.mFirst;
    tool->mTiles.mEnd.x += int32_t(rng.Below(4));
    tool->mTiles.mEnd.y += int32_t(rng.Below(4));
}

} // namespace

// ==== the class ====

DIFF_TEST(GardenPlotTool_Constructor, 0x6b3edd)
{
    PlotServices services;
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        services.Reset(rng);
        madefx::Made<Garden> tool(ctx, 0x6b3edd, 0x6b3f92);
        Log("table %d", HasTable(tool.Get(), 0, Garden::kVTable));
        // The guid (+0x74) is left as it was.
        Log("box %s flags %d %d fields %s", Words(&tool->mBox, 2).c_str(), tool->mMayStay, tool->mDragging,
            Words(&tool->mPlotGuid, 11).c_str());
        Log("affordable %d fields %s", tool->mAffordable, Words(&tool->mTiles, 7).c_str());
        Log("base %u %s", tool->mRefCount, Name(tool->mCursorEffect).c_str());
    });
}
DIFF_TEST(GardenPlotTool_Create, 0x6b431d)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6b431d);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? Garden::Create() : create();
        auto *const tool = static_cast<Garden *>(made);
        Log("table %d count %u modes %d %d", HasTable(made, 0, Garden::kVTable), tool->mRefCount, tool->mMode,
            tool->mChosenMode);
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        void **const table = *static_cast<void ***>(made);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
// What the tool still holds is let go of: Finish() reports every count.
DIFF_TEST(GardenPlotTool_Destructor, 0x6b3f92)
{
    PlotServices services;
    CompareSeeded(ctx, 20, 400, [&](Rng &rng) {
        services.Reset(rng);
        MadeGarden tool(ctx);
        PrepareTool(tool, rng);
        Driver driver{tool, rng};
        for (uint32_t n = rng.Below(5); n; --n) driver.Run(AnyStep(rng));
    });
}
DIFF_TEST(GardenPlotTool_DeletingDestructor, 0x6b3ff7)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6b431d);
    PlotServices services;
    CompareSides(ctx, 4, 300, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? Garden::Create() : create();
        auto *const tool = static_cast<Garden *>(block);
        if (rng.Chance(60)) Hold(tool->mPlots, &W().record[7], &W().record[7].count);
        if (rng.Chance(60)) Hold(tool->mBox.mShape, &A().shape, &A().shape.count);
        if (rng.Chance(60)) Hold(tool->mBox.mNode, &A().shapeNode, &A().shapeNode.count);
        const uint32_t flags = rng.Below(4);
        void **const table = *static_cast<void ***>(block);
        void *const result = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
            ::operator delete(block, sizeof(Garden));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

// ==== its slots ====

DIFF_TEST(GardenPlotTool_Init, 0x6b43b2) { CompareStep(ctx, kInit, 1500); }
DIFF_TEST(GardenPlotTool_Shutdown, 0x6b527e) { CompareStep(ctx, kShutdown, 1500); }
DIFF_TEST(GardenPlotTool_Command, 0x6b52bd) { CompareStep(ctx, kCommand, 1500); }
DIFF_TEST(GardenPlotTool_ClassId, 0x6b4352) { CompareStep(ctx, kClassId, 1500); }
DIFF_TEST(GardenPlotTool_OnActivateTool, 0x698134) { CompareStep(ctx, kActivate, 1500); }
DIFF_TEST(GardenPlotTool_OnDeactivateTool, 0x6b4237) { CompareStep(ctx, kDeactivate, 1500); }
DIFF_TEST(GardenPlotTool_BreakOff, 0x6b4019) { CompareStep(ctx, kBreakOff, 1500); }
DIFF_TEST(GardenPlotTool_Move, 0x6968e9) { CompareStep(ctx, kMove, 1500); }
DIFF_TEST(GardenPlotTool_Press, 0x6b4612) { CompareStep(ctx, kPress, 1500); }
DIFF_TEST(GardenPlotTool_Release, 0x6b487b) { CompareStep(ctx, kRelease, 1500); }
DIFF_TEST(GardenPlotTool_Drag, 0x6b4698) { CompareStep(ctx, kDrag, 1500); }

// ==== the steps of those ====

DIFF_TEST(GardenPlotTool_IsCreating, 0x698321)
{
    const auto original = ctx.Original<bool(__thiscall *)(const void *)>(0x698321);
    alignas(Garden) uint8_t bytes[sizeof(Garden)] = {};
    auto *const tool = reinterpret_cast<Garden *>(bytes);
    for (int32_t mode = -1; mode < 3; ++mode) {
        tool->mMode = static_cast<AreaMode>(mode);
        ++ctx.cases;
        if (original(tool) != tool->IsCreating()) ctx.Fail("mode %d", mode);
    }
}
DIFF_TEST(GardenPlotTool_ApplyMode, 0x6b52e7)
{
    CompareDrag(ctx, 4, [&](Rng &rng, MadeGarden &tool) {
        tool->mChosenMode = rng.Chance(50) ? AreaMode::kCreate : AreaMode::kDemolish;
        tool->mButtonDown = rng.Chance(50);
        tool.Call(ctx, 0x6b52e7, &Garden::ApplyMode);
    });
}
DIFF_TEST(GardenPlotTool_StartDrag, 0x6b52a5)
{
    CompareDrag(ctx, 500, [&](Rng &rng, MadeGarden &tool) {
        const GroundCursorPos position = AnyPosition(rng, int32_t(rng.Below(3)));
        tool->mDragging = rng.Chance(50);
        tool.Call(ctx, 0x6b52a5, &Garden::StartDrag, &position);
    });
}
DIFF_TEST(GardenPlotTool_PreviewArea, 0x6b4ca9)
{
    uint64_t allowed = 0, refused = 0;
    CompareDrag(ctx, 1500, [&](Rng &rng, MadeGarden &tool) {
        GroundCursorPos position = tool->mStart;
        if (rng.Chance(85)) position.x += rng.Quarter(-2, 17), position.y += rng.Quarter(-2, 17);
        if (rng.Chance(20)) position.level = int32_t(rng.Below(3));
        tool->mPlotHeight = rng.Quarter(0, 5);
        const bool stays = tool.Call(ctx, 0x6b4ca9, &Garden::PreviewArea, &position);
        ++(stays ? allowed : refused);
        Log("stays %d", stays);
    });
    fuzz::RequireOccurred(ctx, "a preview that may stay", allowed, 300);
    fuzz::RequireOccurred(ctx, "one that may not", refused, 300);
}
DIFF_TEST(GardenPlotTool_CheckPlacing, 0x6b45e8)
{
    CompareDrag(ctx, 1000, [&](Rng &rng, MadeGarden &tool) {
        PutTiles(rng, tool);
        Log("may %d", tool.Call(ctx, 0x6b45e8, &Garden::CheckPlacing, State()));
    });
}
DIFF_TEST(GardenPlotTool_CheckRemoving, 0x6b4423)
{
    uint64_t may = 0, not_ = 0;
    CompareDrag(ctx, 1000, [&](Rng &rng, MadeGarden &tool) {
        PutTiles(rng, tool);
        const bool removes = tool.Call(ctx, 0x6b4423, &Garden::CheckRemoving, State());
        ++(removes ? may : not_);
        Log("may %d", removes);
    });
    fuzz::RequireOccurred(ctx, "plots may go", may, 300);
    fuzz::RequireOccurred(ctx, "they may not", not_, 300);
}
DIFF_TEST(GardenPlotTool_FinishDrag, 0x6b42c6)
{
    CompareDrag(ctx, 500, [&](Rng &rng, MadeGarden &tool) {
        tool->mMayStay = rng.Chance(50);
        tool.Call(ctx, 0x6b42c6, &Garden::FinishDrag);
    });
}
DIFF_TEST(GardenPlotTool_UpdateCost, 0x6b4c42)
{
    CompareDrag(ctx, 500, [&](Rng &rng, MadeGarden &tool) {
        tool->mNewPlots = int32_t(rng.Below(17));
        tool.Call(ctx, 0x6b4c42, &Garden::UpdateCost);
    });
}
DIFF_TEST(GardenPlotTool_CanPlacePlots, 0x6b4076)
{
    uint64_t may = 0, not_ = 0;
    CompareDrag(ctx, 1000, [&](Rng &rng, MadeGarden &tool) {
        PutTiles(rng, tool);
        const bool can = tool.Call(ctx, 0x6b4076, &Garden::CanPlacePlots);
        ++(can ? may : not_);
        Log("can %d", can);
    });
    fuzz::RequireOccurred(ctx, "plots can be placed", may, 300);
    fuzz::RequireOccurred(ctx, "they cannot", not_, 300);
}
DIFF_TEST(GardenPlotTool_PlacePlots, 0x6b49b9)
{
    CompareDrag(ctx, 1000, [&](Rng &rng, MadeGarden &tool) {
        GroundCursorPos position = tool->mStart;
        position.x += rng.Quarter(-2, 17), position.y += rng.Quarter(-2, 17);
        Log("placed %d", tool.Call(ctx, 0x6b49b9, &Garden::PlacePlots, &position));
    });
}
DIFF_TEST(GardenPlotTool_RemovePlots, 0x6b50c4)
{
    CompareDrag(ctx, 1000, [&](Rng &rng, MadeGarden &tool) {
        PutTiles(rng, tool);
        Log("removed %d", tool.Call(ctx, 0x6b50c4, &Garden::RemovePlots, &tool->mLast));
    });
}
DIFF_TEST(GardenPlotTool_FindPlot, 0x6b4358)
{
    uint64_t found = 0;
    CompareDrag(ctx, 300, [&](Rng &rng, MadeGarden &tool) {
        const ifaces::cTSObject *const plot = tool.Call(ctx, 0x6b4358, &Garden::FindPlot, AnyCell(rng, tool->mStart.level));
        found += plot != nullptr;
        Log("finds %s", Name(plot).c_str());
    });
    fuzz::RequireOccurred(ctx, "a plot", found, 300);
}
