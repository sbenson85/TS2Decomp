// Differential tests for what the object tool does to the floors, the ground and the walls round an object
// (src/ts/cTSUserToolObjectSurroundings.size.cpp), and for cTSUserToolObject::DeleteObjectOf.
//
// The members call each other, the rules for floors and the questions about objects for real on each side. What the undo
// records would do to the world is stood in: logged, and for a corner's height done, so that a height asked for after a
// change is the new one. Taking up a group of stairs (tested with the placement rules) is logged too. The world:
// tests/user_tool_ground_fx.h.
//
// Narrowings (docs/verification.md): the pointers these follow without a check are set.
// 0x67a8a7 narrowed: the tool has its floor record, both callees use it unchecked.
// 0x67a5b9 narrowed: the tool has its floor and height records, 0x67a78d and 0x67a872 use them unchecked; the positions
//   are ones on a lot, where the original's rounding by a truncation and a correction (0x67a5f0 on) is floor and ceil.
// 0x681429 and 0x68271c narrowed: the tool has its height record, 0x6814d9 and 0x682859 use it unchecked.
// 0x681c92 narrowed: the tool has its wall record, 0x681d89 uses it unchecked; the active object is there and has a
//   tracker, 0x7de9f0 calls through both unchecked.
// 0x67e132 narrowed: the active object is a multi-tile one, 0x67c6d9 calls through its tracker unchecked, and the tool has
//   its records, 0x67e1b5 on use them unchecked. The argument is one position: the original never reads it. There is a
//   world: 0x67e415 asks, but the tool's floor changes need one. The original takes it from another cache of the same
//   service (0x20e0b2, cell 0x10cc298), which holds the same world here.
// 0x682390 narrowed: the parts' tiles are inside a lot. 0x68250f adds them up as signed bytes, ours as 32-bit words.
// 0x6812d4 narrowed: the model has an object, 0x67cbc4 reads it unchecked.
#include "user_tool_ground_fx.h"

#include "ts/ObjectPlacementPermissions.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/FloorElevationRules.h"

#include <cstdint>
#include <cstring>
#include <new>

using namespace groundfx;

namespace {

using Pattern = cTSUserToolUndoableFloorPattern;
using Elevation = cTSUserToolUndoableFloorElevation;
using Wall = cTSUserToolUndoableWall;

constexpr uint32_t kTrials = 4000;

// The parts 0x67e132 looks for.
constexpr uint32_t kPartGuids[] = {0xd338f8fa, 0xd3269e95, 0x7338fa2a, 0x13269e9e, 0xb338fa36, 0x533e03cf, 0x5338faa5,
                                   0x3338fa90, 0x934e15c5, 0xf34e15fb, 0xd3269e74, 0x93269e80, 0xd3269e84};

uint32_t gMovable; // bit (hash of the corner and its height): the corner may be moved. Bit (group): so may the group

struct RecordStands {
    static void __fastcall LayFloor(void *self, void *, const Tile *tile, const WorldName *pattern)
    {
        Log("%s lays %s at %d %d %d/%d", Name(self).c_str(), Text(*pattern), tile->x, tile->y, tile->level, tile->segments);
    }
    static void __fastcall ReplaceBothSides(void *self, void *, const Tile *tile, const WorldName *pattern)
    {
        Log("%s replaces %d %d %d/%d with %s", Name(self).c_str(), tile->x, tile->y, tile->level, tile->segments,
            Text(*pattern));
    }
    static void Move(const char *how, void *self, const Tile *corner, float elevation, int32_t near_, int32_t cost)
    {
        Log("%s %s %d %d %d to %08x near %d cost %d", Name(self).c_str(), how, corner->x, corner->y, corner->level,
            Bits(elevation), near_, cost);
        ElevationAt(*corner) = elevation;
    }
    static void __fastcall SetCorner(void *self, void *, const Tile *corner, float elevation, int32_t cost)
    {
        Move("sets", self, corner, elevation, 0, cost);
    }
    static void __fastcall MoveCorner(void *self, void *, const Tile *corner, float elevation, bool near_, int32_t cost)
    {
        Move("moves", self, corner, elevation, near_, cost);
    }
    static void __fastcall MoveLevels(void *self, void *, const Tile *corner, float elevation, bool near_, int32_t cost)
    {
        Move("moves the levels of", self, corner, elevation, near_, cost);
    }
    static void __fastcall PlacePost(void *self, void *, const LayerVertex *vertex, const uint32_t *wallId)
    {
        Log("%s places post %u at %s", Name(self).c_str(), *wallId, Words(vertex, 3).c_str());
    }
    static bool __cdecl CanSetElevation(const Tile *corner, float elevation, uint32_t checks, SnapState *report)
    {
        if (report) Die("elevation rules", "report");
        Log("may %d %d %d be at %08x (%#x)", corner->x, corner->y, corner->level, Bits(elevation), checks);
        return Bit(gMovable, TileHash(corner) + Bits(elevation) / 8192);
    }
    static bool __cdecl PickUpGroup(uint32_t group, cTSUserToolUndoableModularStairs *stairs, SnapState *state)
    {
        if (state != &Tool()->mSnapState) Die("pick up group", "report");
        Log("%s is to take group %u", Name(stairs).c_str(), group);
        return Bit(gMovable, group);
    }
};

struct SurroundingServices {
    GroundServices ground;
    Cell otherWorldCache{0x10cc298, &gWorld.worldDb};
    shape::StandIn layFloor{0x6b7d2c, &Pattern::LayFloor, &RecordStands::LayFloor};
    shape::StandIn replaceBothSides{0x6b7bc9, &Pattern::ReplaceBothSides, &RecordStands::ReplaceBothSides};
    shape::StandIn setCorner{0x6b8480, &Elevation::SetCorner, &RecordStands::SetCorner};
    shape::StandIn moveCorner{0x6b8419, &Elevation::MoveCorner, &RecordStands::MoveCorner};
    shape::StandIn moveLevels{0x6b84dc, &Elevation::MoveLevels, &RecordStands::MoveLevels};
    shape::StandIn placePost{0x6bb444, &Wall::PlacePost, &RecordStands::PlacePost};
    shape::StandIn canSetElevation{0x7900f0, &floorelevation::CanSetElevation, &RecordStands::CanSetElevation};
    shape::StandIn pickUpGroup{0x797639, &placementrules::PickUpGroup, &RecordStands::PickUpGroup};

    void Reset(Rng &rng)
    {
        ground.Reset(rng);
        gMovable = rng.Next() | (rng.Next() << 12);
        cTSUserToolObject *const tool = Tool();
        tool->mDefaultPattern = {"default"};
        tool->mEmptyPattern = {"none"};
        for (FakeObject &object : W().object) {
            object.level = int16_t(rng.Below(3));
            if (rng.Chance(20)) object.kind = 0xa;
        }
    }
};

// A member of the tool, which has its records: `body(rng, call, active object)`.
template <class Ours, class Body>
void CompareTool(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    SurroundingServices services;
    Compare(ctx, rva, ours, outcomes, kTrials, [&](Rng &rng, auto call) {
        services.Reset(rng);
        body(rng, call, GiveRecords(rng));
        LogChildren();
    });
}

GroundCursorPos AnyPosition(Rng &rng, uint32_t span = 32)
{
    return {rng.Quarter(2, span), rng.Quarter(2, span), int32_t(rng.Below(3))};
}
FakeObject *AnyObjectOrNull(Rng &rng) { return rng.Chance(92) ? &W().object[rng.Below(kObjects)] : nullptr; }

} // namespace

// ==== floors ====

DIFF_TEST(ToolGround_SetFloorPattern, 0x67a8a7)
{
    CompareTool(ctx, 0x67a8a7, &cTSUserToolObject::SetFloorPattern, 50, [](Rng &rng, auto call, FakeObject *) {
        const Tile quarter = AnyQuarters(rng);
        const WorldName pattern{rng.Pick(kPatterns)};
        call(Tool(), &quarter, &pattern, rng.Chance(50));
    });
}
DIFF_TEST(ToolGround_FitFloor, 0x67fab0)
{
    CompareTool(ctx, 0x67fab0, &cTSUserToolObject::FitFloor, 100, [](Rng &rng, auto call, FakeObject *object) {
        const Tile quarter = AnyQuarters(rng);
        Log("answer %d", call(Tool(), object, &quarter));
    });
}
DIFF_TEST(ToolGround_SetFloorBetween, 0x67a5b9)
{
    CompareTool(ctx, 0x67a5b9, &cTSUserToolObject::SetFloorBetween, 500, [](Rng &rng, auto call, FakeObject *) {
        const GroundCursorPos from = AnyPosition(rng, 16);
        const GroundCursorPos to = AnyPosition(rng, 16);
        const auto level = int32_t(rng.Below(4));
        // Often the height some corners have, or one within the tolerance of it.
        float height = float(level) * 3.0f + (rng.Chance(30) ? 0.75f : 0.0f);
        if (rng.Chance(20)) height += 0.00001f;
        const WorldName pattern{rng.Pick(kPatterns)};
        call(Tool(), height, from, to, level, &pattern, rng.Chance(60));
    });
}
DIFF_TEST(ToolGround_PickUpStairsAndLandings, 0x67e132)
{
    CompareTool(ctx, 0x67e132, &cTSUserToolObject::PickUpStairsAndLandings, 500, [](Rng &rng, auto call, FakeObject *) {
        // A few parts of many: the lead part of three objects in a row.
        FakeObject *const object = &W().object[0];
        for (int record = 0; record < 2; ++record) SetRecordObject(record, rng.Chance(97) ? object : nullptr);
        const int parts = 1 + int(rng.Below(6));
        const uint32_t first = rng.Below(uint32_t(std::size(kPartGuids)));
        for (int i = 0; i < parts; ++i) {
            FakeObject &part = W().object[i];
            part.multiTile = true;
            part.trackerMissing = false;
            for (FakeObject *&held : part.held) held = nullptr; // nothing may hold a part of itself
            W().tracker[i].lead = &W().tracker[0];
            W().tracker[i].next = i + 1 < parts ? &W().tracker[i + 1] : nullptr;
            part.info = &W().info[i];
            W().info[i].dataId = rng.Chance(70) ? kPartGuids[(first + uint32_t(i)) % std::size(kPartGuids)] : rng.Pick(kPartGuids);
            // In sixteenths of a tile, as the simulator keeps them; now and then on the edge at 0.
            for (int32_t &at : part.fixed) at = rng.Chance(8) ? 0 : int32_t(rng.Below(8 * 16)) + 1;
        }
        for (FakeObject &other : W().object) {
            if (rng.Chance(50)) other.attribute[0x3b] = 0x13; // modular stairs
            other.group = other.id; // so that it shows which stairs are picked up first
        }
        W().tileObjects = int32_t(rng.Below(5));
        const GroundCursorPos position = AnyPosition(rng);
        call(Tool(), &position);
    });
}

// ==== heights ====

constexpr float kShortfalls[] = {0.0005f, 0.001f, 0.0015f}; // round the tolerance

DIFF_TEST(ToolGround_LowerGroundUnderDeck, 0x67a1c1)
{
    SurroundingServices services;
    Compare(ctx, 0x67a1c1, &cTSUserToolObject::LowerGroundUnderDeck, 200, kTrials, [&](Rng &rng, auto call) {
        services.Reset(rng);
        if (rng.Chance(92)) Give(Tool()->mHeightUndoable, 3);
        // Short of the needed height by less than the tolerance, by just that, or by more.
        if (rng.Chance(40)) F().levelHeight = 3.0f + rng.Pick(kShortfalls), F().foundationHeight = 0.0f;
        else if (rng.Chance(50)) F().foundationHeight = 0.0f;
        const int32_t minX = int32_t(rng.Below(5)), minY = int32_t(rng.Below(5));
        const int32_t maxX = minX + int32_t(rng.Below(5));
        call(Tool(), minX, minY, maxX, minY + int32_t(rng.Below(5)), int32_t(rng.Below(3)));
    });
}
DIFF_TEST(ToolGround_FlattenGround, 0x681429)
{
    CompareTool(ctx, 0x681429, &cTSUserToolObject::FlattenGround, 100, [](Rng &rng, auto call, FakeObject *) {
        const Tile tile = AnyQuarters(rng);
        Log("answer %d", call(Tool(), AnyObjectOrNull(rng), &tile));
    });
}
DIFF_TEST(ToolGround_RaiseCeiling, 0x68271c)
{
    CompareTool(ctx, 0x68271c, &cTSUserToolObject::RaiseCeiling, 200, [](Rng &rng, auto call, FakeObject *) {
        const Tile tile = AnyQuarters(rng);
        // Lower than a wall by less than the tolerance, by just that, or by more.
        if (rng.Chance(40)) F().wallHeight = 3.0f + rng.Pick(kShortfalls);
        Log("answer %d", call(Tool(), AnyObjectOrNull(rng), &tile));
    });
}

// ==== walls ====

DIFF_TEST(ToolGround_PlaceEndPosts, 0x681c92)
{
    // A wall's ends: the footprint segments are made up from the object.
    const auto collect = [](ifaces::cTSObject *object, worldobjects::FootprintSegmentSet *out) -> void {
        const auto *const fake = static_cast<FakeObject *>(object);
        for (int i = 0; i < fake->rectCount; ++i) {
            worldobjects::FootprintSegment segment;
            std::memcpy(segment.v, fake->rects[i], sizeof(segment.v));
            out->insert(segment);
        }
    };
    const shape::StandIn segments{0x7de9f0, &worldobjects::CollectFootprintSegments,
                                  static_cast<void(__cdecl *)(ifaces::cTSObject *, worldobjects::FootprintSegmentSet *)>(collect)};
    CompareTool(ctx, 0x681c92, &cTSUserToolObject::PlaceEndPosts, 200, [](Rng &rng, auto call, FakeObject *object) {
        FakeInfo &master = W().master[object->id];
        if (rng.Chance(80)) {
            master.definition = &W().definition[object->id];
            master.definition->has45 = true, master.definition->field45 = 8;
        }
        const difftest::AllocationCounter allocations;
        call(Tool());
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

// ==== all of it ====

DIFF_TEST(ToolGround_FitSurroundings, 0x682390)
{
    CompareTool(ctx, 0x682390, &cTSUserToolObject::FitSurroundings, 1000, [](Rng &rng, auto call, FakeObject *object) {
        cTSUserToolObject *const tool = Tool();
        if (rng.Chance(5)) tool->mFloorUndoable = nullptr;
        if (rng.Chance(5)) tool->mHeightUndoable = nullptr;
        for (int record = 0; record < 2; ++record) W().record[record].Object()->mMode = rng.Chance(90) ? 1u : rng.Below(4);
        // One that goes under a deck.
        if (rng.Chance(40)) object->attribute[0x3b] = 0x3d, object->notifiesWorld = true;
        const GroundCursorPos position = AnyPosition(rng, 24);
        const int32_t facing = int32_t(rng.Below(8));
        call(tool, &position, &facing);
    });
}

// ==== selling the object under the mouse ====

namespace {

void CompareDeleteObjectOf(difftest::Context &ctx, size_t outcomes)
{
    RecordServices services;
    static Table table = T().tool;
    table.On(95, [](void *, void *, cTSUserToolUndoableObject *record) -> void {
        Log("pushes the record of %s: count %u mode %u cost %08x", Name(record->mObject.Get()).c_str(), record->mRefCount,
            record->mMode, Bits(record->mValueToFloor));
    });
    Compare(ctx, 0x6812d4, &cTSUserToolObject::DeleteObjectOf, outcomes, kTrials, [&](Rng &rng, auto call) {
        services.Reset(rng);
        MakeRealObjectRecords();
        SetTable(W().tool, table);
        FakeModel *const model = &W().model[rng.Below(kObjects)];
        const difftest::AllocationCounter allocations;
        Log("answer %d", call(Tool(), reinterpret_cast<nTSSG::cIObject *>(model)));
        Log("messages %zu, left %llu", W().posted.size(), static_cast<unsigned long long>(allocations.Blocks()));
    });
}

} // namespace

DIFF_TEST(UserToolObject_DeleteObjectOf, 0x6812d4) { CompareDeleteObjectOf(ctx, 300); }
// A record that cannot delete its object: the real one always can, once it has picked it up.
DIFF_TEST(UserToolObject_DeleteObjectOfRefused, 0x6812d4)
{
    const auto refuse = [](cTSUserToolUndoableObject *record, void *) -> bool {
        Log("does not delete %s", Name(record->mObject.Get()).c_str());
        return false;
    };
    const shape::StandIn deleteObject{0x6b6909, &cTSUserToolUndoableObject::DeleteObject,
                                      static_cast<bool(__fastcall *)(cTSUserToolUndoableObject *, void *)>(refuse)};
    CompareDeleteObjectOf(ctx, 300);
}
