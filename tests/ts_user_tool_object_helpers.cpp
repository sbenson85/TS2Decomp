// Differential tests for the object tool's helpers: cTSUserToolObject's non-virtual members
// (src/ts/cTSUserToolObjectHelpers.size.cpp), the questions it asks about objects and the lot
// (src/ts/ObjectToolQueries.size.cpp), what the player may do with an object (src/ts/ObjectPlacementPermissions*.cpp) and
// the buy and build tools' shared helpers (src/ts/UserToolBuyBuildHelpers.size.cpp).
//
// The world they run in, what is compared and what is stood in: tests/user_tool_object_fx.h. The helpers call each other
// for real on each side (the original's at their RVAs, ours as ours).
//
// Every service the helpers use is cached already, as it is in the game; the getters that fetch one have their own tests.
//
// Narrowings (docs/verification.md): the pointers these follow without a check are set.
// 0x682a4f narrowed: the tool has its window, 0x682a76 calls through it unchecked.
// 0x67dfee narrowed: the tool has its window, 0x67e00f calls through it unchecked.
// 0x67ebdf narrowed: the active object is there and a multi-tile one, 0x67ec1c and 0x67ec37 call through both unchecked.
// 0x67c6ac narrowed: the object is a multi-tile one, 0x67c6d9 calls through its tracker unchecked.
// 0x67e7d4 narrowed: the tool has its stairs record, 0x797656 calls through it unchecked.
// 0x67a9c6 narrowed: with both records the active one has an object, 0x67cb8e calls through it unchecked.
// 0x67ea47 narrowed: every pair has both icons, 0x67eaa5 calls through each unchecked.
// 0x67e870 narrowed: every pair has both icons, 0x67e8c2 calls through each unchecked.
// 0x67b66f narrowed: the object table is there, 0x67b736 calls through it unchecked.
// 0x67b66f narrowed: the first redirected slot is not negative, 0x67b77c would count up to it one by one through 2^32.
#include "user_tool_object_fx.h"

#include "sg/SGNodeInterfaces.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/ObjectToolQueries.h"
#include "ts/UserToolBuyBuildHelpers.h"

#include <cstdint>
#include <cstring>
#include <vector>

using namespace toolfx;

namespace {

constexpr uint32_t kTrials = 3000;

FakeObject *AnyObject(Rng &rng) { return &W().object[rng.Below(kObjects)]; }
FakeObject *AnyObjectOrNull(Rng &rng) { return rng.Chance(90) ? AnyObject(rng) : nullptr; }
FakeObject *MultiTileObject(Rng &rng)
{
    FakeObject *const object = AnyObject(rng);
    object->multiTile = true;
    return object;
}
SnapState *StateOrNull(Rng &rng) { return rng.Chance(60) ? State() : nullptr; }
uint32_t AnyGuid(Rng &rng) { return rng.Chance(85) ? kFirstMasterGuid + rng.Below(kObjects) : kUnknownGuid; }

struct Position {
    float v[3];
    explicit Position(Rng &rng) : v{rng.Quarter(0, 80), rng.Quarter(0, 80), FromBits(int32_t(rng.Below(3)))} {}
};

// An out argument: junk before the call, logged after it.
template <class V> struct Out {
    V value;
    explicit Out() { std::memset(static_cast<void *>(&value), 0xa5, sizeof(value)); }
    void Log(const char *what) const { toolfx::Log("%s %s", what, Words(&value, int(sizeof(value) / 4)).c_str()); }
};

// A question about one object. `prepare` may change it.
template <class R, class Prepare>
void CompareQuestion(difftest::Context &ctx, uint32_t rva, R(__cdecl *ours)(ifaces::cTSObject *), bool nullable, Prepare prepare)
{
    Compare(ctx, rva, ours, 2, kTrials, [&](Rng &rng, auto call) {
        FakeObject *const object = nullable ? AnyObjectOrNull(rng) : AnyObject(rng);
        if (object) prepare(rng, *object);
        Log("answer %d", int(call(object)));
    });
}
template <class R> void CompareQuestion(difftest::Context &ctx, uint32_t rva, R(__cdecl *ours)(ifaces::cTSObject *), bool nullable)
{
    CompareQuestion(ctx, rva, ours, nullable, [](Rng &, FakeObject &) {});
}
// Without the object's record, or its master.
void DropRecords(Rng &rng, FakeObject &object)
{
    if (rng.Chance(15)) object.info->linked = nullptr;
    if (rng.Chance(15)) object.info = nullptr;
}
void DropMaster(Rng &rng, FakeObject &object)
{
    if (rng.Chance(15)) object.info->linked = nullptr;
}

} // namespace

// ==== questions about definitions ====

DIFF_TEST(ObjectTool_DefinitionOf, 0x67cb44)
{
    Compare(ctx, 0x67cb44, &objecttool::DefinitionOf, 5, kTrials,
            [](Rng &rng, auto call) { Log("%s", Name(call(AnyGuid(rng))).c_str()); });
}
DIFF_TEST(ObjectTool_DoorOrWindowTypeOf, 0x67cbec)
{
    Compare(ctx, 0x67cbec, &objecttool::DoorOrWindowTypeOf, 3, kTrials,
            [](Rng &rng, auto call) { Log("%d", call(AnyGuid(rng))); });
}
DIFF_TEST(ObjectTool_LinkedGuidOf, 0x67b3a1)
{
    Compare(ctx, 0x67b3a1, &objecttool::LinkedGuidOf, 5, kTrials,
            [](Rng &rng, auto call) { Log("%u", call(AnyGuid(rng))); });
}
DIFF_TEST(ObjectTool_LinkedFromGuidOf, 0x67bcfa)
{
    Compare(ctx, 0x67bcfa, &objecttool::LinkedFromGuidOf, 5, kTrials,
            [](Rng &rng, auto call) { Log("%u", call(AnyGuid(rng))); });
}

// ==== questions about one object ====

DIFF_TEST(ObjectTool_DoorOrWindowTypeOfObject, 0x67cc12)
{
    CompareQuestion(ctx, 0x67cc12, &objecttool::DoorOrWindowTypeOfObject, false, [](Rng &rng, FakeObject &object) {
        // The object's own definition counts, not its master's.
        if (rng.Chance(85)) object.info->definition = &W().definition[rng.Below(kObjects)];
        if (rng.Chance(15)) object.info = nullptr;
    });
}
DIFF_TEST(ObjectTool_HasWallAlignedPart, 0x67efda)
{
    CompareQuestion(ctx, 0x67efda, &objecttool::HasWallAlignedPart, false, [](Rng &rng, FakeObject &) {
        // Only one of many, so that a later part's shows too.
        const uint32_t aligned = rng.Below(kObjects);
        for (FakeObject &other : W().object) other.wallAligned = uint32_t(other.id) == aligned;
    });
}

DIFF_TEST(ObjectTool_HasDefinitionFlag45Bit2, 0x67c1ea)
{
    CompareQuestion(ctx, 0x67c1ea, &objecttool::HasDefinitionFlag45Bit2, false, DropMaster);
}
DIFF_TEST(ObjectTool_HasDefinitionFlag45Bit3, 0x67c21e)
{
    CompareQuestion(ctx, 0x67c21e, &objecttool::HasDefinitionFlag45Bit3, false, DropMaster);
}
DIFF_TEST(ObjectTool_HasNoLinkedObject, 0x67cb88)
{
    CompareQuestion(ctx, 0x67cb88, &objecttool::HasNoLinkedObject, false, DropRecords);
}
DIFF_TEST(ObjectTool_IsPlacementType3DNotifyingWorld, 0x67c1bc)
{
    CompareQuestion(ctx, 0x67c1bc, &objecttool::IsPlacementType3DNotifyingWorld, true, [](Rng &rng, FakeObject &object) {
        if (rng.Chance(50)) object.attribute[0x3b] = 0x3d;
    });
}
DIFF_TEST(ObjectTool_CanSell, 0x67cbc4) { CompareQuestion(ctx, 0x67cbc4, &objecttool::CanSell, false); }

DIFF_TEST(ObjectTool_GetLinkData, 0x67b9bd)
{
    Compare(ctx, 0x67b9bd, &objecttool::GetLinkData, 50, kTrials, [](Rng &rng, auto call) {
        Out<int32_t> first, second, kind;
        Log("answer %d", call(AnyObject(rng), &first.value, &second.value, &kind.value));
        first.Log("first");
        second.Log("second");
        kind.Log("kind");
    });
}
DIFF_TEST(ObjectTool_IsLinkable, 0x67c17a)
{
    Compare(ctx, 0x67c17a, &objecttool::IsLinkable, 20, kTrials, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        Log("answer %d", call(object, rng.Chance(50)));
    });
}
DIFF_TEST(ObjectTool_SetStateFlag80000, 0x67ef09)
{
    Compare(ctx, 0x67ef09, &objecttool::SetStateFlag80000, 50, kTrials, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        call(object, rng.Chance(50));
    });
}
DIFF_TEST(ObjectTool_SetStateFlag80000OnParts, 0x67eb44)
{
    Compare(ctx, 0x67eb44, &objecttool::SetStateFlag80000OnParts, 50, kTrials, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        call(object, rng.Chance(50));
    });
}
DIFF_TEST(ObjectTool_RefreshTransform, 0x67e9b5)
{
    CompareQuestion(ctx, 0x67e9b5, &objecttool::RefreshTransform, true,
                    [](Rng &rng, FakeObject &object) { object.trackerMissing = rng.Chance(20); });
}
DIFF_TEST(ObjectTool_SetModelValid, 0x67f341)
{
    Compare(ctx, 0x67f341, &objecttool::SetModelValid, 50, kTrials, [](Rng &rng, auto call) {
        FakeModel *const model = rng.Chance(90) ? &W().model[rng.Below(kObjects)] : nullptr;
        call(reinterpret_cast<nTSSG::cIObject *>(model), rng.Chance(60));
    });
}

// ==== slots of containers ====

DIFF_TEST(ObjectTool_GetSlotRedirection, 0x67bab0)
{
    Compare(ctx, 0x67bab0, &objecttool::GetSlotRedirection, 50, kTrials, [](Rng &rng, auto call) {
        Out<int32_t> otherId, first, last;
        const auto objectId = int16_t(rng.Below(0x9000));
        const int32_t lastSlot = int32_t(rng.Below(5)) - 1, lastContainerId = int32_t(rng.Below(0x9000)) - 1;
        Log("answer %d", call(objectId, lastSlot, lastContainerId, AnyObject(rng), &otherId.value, &first.value, &last.value));
        otherId.Log("other");
        first.Log("first");
        last.Log("last");
    });
}
DIFF_TEST(ObjectTool_FindSlotOnTile, 0x67b66f)
{
    Compare(ctx, 0x67b66f, &objecttool::FindSlotOnTile, 200, 5 * kTrials, [](Rng &rng, auto call) {
        World &w = W();
        w.tileObjects = int32_t(rng.Below(6));
        w.noObjectTable = false;
        FakeObject *const object = AnyObject(rng);
        if (rng.Chance(50)) object->attribute[4] = 0xffff;
        w.occupant[rng.Below(5)] = int16_t(object->id);
        for (FakeObject &other : w.object) {
            if (rng.Chance(70)) other.slotCount = FakeObject::kSlots;
            other.arguments[1] = int32_t(rng.Below(6));
        }
        const nTSWorld::WorldTile tile{int32_t(rng.Below(20)), int32_t(rng.Below(20)), int32_t(rng.Below(3))};
        const int32_t lastSlot = int32_t(rng.Below(4)) - 1;
        const int32_t lastContainerId = rng.Chance(40) ? -1 : int32_t(rng.Below(kObjects));
        const uint32_t cycle = rng.Below(12);
        Out<ifaces::cTSObject *> container;
        int16_t slot[2] = {0x5a5a, 0x5a5a};
        Log("answer %d", call(&tile, lastSlot, lastContainerId, object, cycle, &container.value, &slot[0]));
        Log("%s slot %d, %#x", Name(container.value).c_str(), slot[0], slot[1]);
    });
}

// ==== places ====

DIFF_TEST(ObjectTool_RotateTileStep, 0x6796db)
{
    Compare(ctx, 0x6796db, &objecttool::RotateTileStep, 60, kTrials, [](Rng &rng, auto call) {
        int32_t x = int32_t(rng.Below(9)) - 4, y = int32_t(rng.Below(9)) - 4;
        call(rng.Chance(50) ? 2 * rng.Below(8) : rng.Below(16) - 4, &x, &y);
        Log("%d %d", x, y);
    });
}
DIFF_TEST(ObjectTool_WallEndsAt, 0x682aee)
{
    Compare(ctx, 0x682aee, &objecttool::WallEndsAt, 2, kTrials, [](Rng &rng, auto call) {
        const Position vertex(rng);
        Log("answer %d", call(vertex.v));
    });
}
DIFF_TEST(ObjectTool_HighestCornerAround, 0x67c89c)
{
    Compare(ctx, 0x67c89c, &objecttool::HighestCornerAround, 6, kTrials, [](Rng &rng, auto call) {
        const Position at(rng);
        Log("%08x", Bits(call(at.v[0], at.v[1], int32_t(rng.Below(4)) - 1)));
    });
}
DIFF_TEST(ObjectTool_SlotWorldPosition, 0x67c79f)
{
    Compare(ctx, 0x67c79f, &objecttool::SlotWorldPosition, 100, kTrials, [](Rng &rng, auto call) {
        Out<WorldPoint> out;
        FakeObject *const object = AnyObjectOrNull(rng);
        Log("returns out %d", call(&out.value, rng.Below(FakeObject::kSlots), object) == &out.value);
        out.Log("at");
    });
}
DIFF_TEST(ObjectTool_PartPosition, 0x67c6ac)
{
    Compare(ctx, 0x67c6ac, &objecttool::PartPosition, 100, kTrials, [](Rng &rng, auto call) {
        Out<WorldPoint> out;
        FakeObject *const object = MultiTileObject(rng);
        FakeObject *const part = object->tracker->lead->object;
        if (rng.Chance(20)) object->tracker->lead->object = nullptr;
        const uint32_t guid = rng.Chance(80) ? W().object[part->id + int(rng.Below(3)) % (kObjects - part->id)].info->dataId
                                             : kUnknownGuid;
        Log("returns out %d", call(&out.value, object, guid) == &out.value);
        out.Log("at");
    });
}
DIFF_TEST(ObjectTool_SegmentBounds, 0x67c9bf)
{
    Compare(ctx, 0x67c9bf, &objecttool::SegmentBounds, 100, kTrials, [](Rng &rng, auto call) {
        worldobjects::FootprintSegmentSet segments;
        for (uint32_t n = rng.Below(5); n; --n) {
            segments.insert({{rng.Quarter(-2, 16), rng.Quarter(-2, 16), FromBits(int32_t(rng.Below(2))),
                              rng.Quarter(-2, 16), rng.Quarter(-2, 16), FromBits(int32_t(rng.Below(2)))}});
        }
        const Position at(rng);
        const int32_t facing = int32_t(rng.Below(8));
        Out<WorldPoint> first, last;
        WorldPoint *const firstOut = rng.Chance(95) ? &first.value : nullptr;
        WorldPoint *const lastOut = rng.Chance(95) ? &last.value : nullptr;
        Log("answer %d", call(&segments, at.v, &facing, firstOut, lastOut));
        first.Log("first");
        last.Log("last");
    });
}
DIFF_TEST(ObjectTool_FootprintBounds, 0x679f73)
{
    Compare(ctx, 0x679f73, &objecttool::FootprintBounds, 100, kTrials, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        const int32_t facing = int32_t(rng.Below(8));
        const WorldPoint at{rng.Quarter(0, 80), rng.Quarter(0, 80), int32_t(rng.Below(3))};
        Out<WorldPoint> smallest, largest;
        Log("answer %d", call(object, &facing, &at, &smallest.value, &largest.value));
        smallest.Log("smallest");
        largest.Log("largest");
    });
}
DIFF_TEST(ObjectTool_WallSegmentFromEnds, 0x679b89)
{
    Compare(ctx, 0x679b89, &objecttool::WallSegmentConstructors::FromEnds, 100, 200, [](Rng &rng, auto call) {
        const Position from(rng), to(rng);
        Out<worldstructure::WallSegment> out;
        Log("returns self %d", call(&out.value, nullptr, reinterpret_cast<const nTSWorld::LayerVertex *>(from.v),
                                    reinterpret_cast<const nTSWorld::LayerVertex *>(to.v)) == &out.value);
        out.Log("segment");
    });
}
DIFF_TEST(ObjectTool_WallSegmentCopy, 0x679b5e)
{
    Compare(ctx, 0x679b5e, &objecttool::WallSegmentConstructors::Copy, 100, 200, [](Rng &rng, auto call) {
        worldstructure::WallSegment from;
        const Position ends[2] = {Position(rng), Position(rng)};
        std::memcpy(static_cast<void *>(&from), ends, sizeof(from));
        Out<worldstructure::WallSegment> out;
        Log("returns self %d", call(&out.value, nullptr, &from) == &out.value);
        out.Log("segment");
    });
}
DIFF_TEST(ObjectTool_SnapErrorReportCopy, 0x679972)
{
    Compare(ctx, 0x679972, &objecttool::SnapErrorReportConstructors::Copy, 100, 200, [](Rng &rng, auto call) {
        const Position at(rng);
        FakeObject *const object = AnyObjectOrNull(rng);
        const uint32_t from[6] = {rng.Next(), Bits(at.v[0]), Bits(at.v[1]), Bits(at.v[2]), uint32_t(uintptr_t(object)),
                                  rng.Below(3)};
        Out<uint32_t[6]> out;
        auto *const self = reinterpret_cast<ObjectPlacement::SnapErrorReport *>(&out.value);
        // The copy's count of the object stays, for Finish() to see.
        Log("returns self %d", call(self, nullptr, reinterpret_cast<const ObjectPlacement::SnapErrorReport *>(from)) == self);
        out.Log("report");
    });
}
DIFF_TEST(ObjectTool_PostPlacementEnded, 0x67be06)
{
    Compare(ctx, 0x67be06, &objecttool::PostPlacementEnded, 1, 20, [](Rng &, auto call) { call(); });
}

// ==== what the player may do with an object ====

DIFF_TEST(PlacementRules_IsInUse, 0x797df7)
{
    CompareQuestion(ctx, 0x797df7, &placementrules::IsInUse, false, [](Rng &rng, FakeObject &) {
        // Only one of many in use, so that a part's use shows too.
        const uint32_t used = rng.Below(kObjects), counted = rng.Below(kObjects);
        for (FakeObject &other : W().object) {
            other.inUse = uint32_t(other.id) == used;
            other.attribute[0x3e] = uint32_t(other.id) == counted ? 2 : 0;
        }
    });
}
DIFF_TEST(PlacementRules_AreContentsInUse, 0x797ab7)
{
    CompareQuestion(ctx, 0x797ab7, &placementrules::AreContentsInUse, false);
}
DIFF_TEST(PlacementRules_HoldsPerson, 0x797be3) { CompareQuestion(ctx, 0x797be3, &placementrules::HoldsPerson, false); }
DIFF_TEST(PlacementRules_HasContents, 0x6b2f13) { CompareQuestion(ctx, 0x6b2f13, &placementrules::HasContents, false); }
DIFF_TEST(PlacementRules_IsPlacementTypeA7, 0x797db3)
{
    CompareQuestion(ctx, 0x797db3, &placementrules::IsPlacementTypeA7, false);
}
DIFF_TEST(PlacementRules_MovesWithContents, 0x797dcf)
{
    CompareQuestion(ctx, 0x797dcf, &placementrules::MovesWithContents, false);
}
DIFF_TEST(PlacementRules_IsMovable, 0x797efd) { CompareQuestion(ctx, 0x797efd, &placementrules::IsMovable, true); }
DIFF_TEST(PlacementRules_AreDormToolsDisabled, 0x79796d)
{
    Compare(ctx, 0x79796d, &placementrules::AreDormToolsDisabled, 2, 200,
            [](Rng &, auto call) { Log("answer %d", call()); });
}
DIFF_TEST(PlacementRules_BelongsToDorm, 0x797f27)
{
    CompareQuestion(ctx, 0x797f27, &placementrules::BelongsToDorm, false);
}
DIFF_TEST(PlacementRules_CanMoveObject, 0x7980b2)
{
    Compare(ctx, 0x7980b2, &placementrules::CanMoveObject, 20, 3 * kTrials, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        Log("answer %d", call(object, StateOrNull(rng)));
    });
}
DIFF_TEST(PlacementRules_CanDeleteObject, 0x79825f)
{
    Compare(ctx, 0x79825f, &placementrules::CanDeleteObject, 2, 3 * kTrials, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        Log("answer %d", call(object, StateOrNull(rng)));
    });
}
DIFF_TEST(PlacementRules_CanPlaceObject, 0x7985d3)
{
    Compare(ctx, 0x7985d3, &placementrules::CanPlaceObject, 100, kTrials, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        const Position at(rng);
        const int32_t facing = int32_t(rng.Below(8));
        Log("answer %d", call(object, at.v, &facing, rng.Quarter(0, 8), StateOrNull(rng)));
    });
}
DIFF_TEST(PlacementRules_CanMoveObjectTo, 0x798558)
{
    Compare(ctx, 0x798558, &placementrules::CanMoveObjectTo, 100, kTrials, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        const Position at(rng);
        Log("answer %d", call(object, at.v, rng.Quarter(0, 8), StateOrNull(rng)));
    });
}
DIFF_TEST(PlacementRules_CanPutInSlot, 0x7983e6)
{
    Compare(ctx, 0x7983e6, &placementrules::CanPutInSlot, 100, kTrials, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        FakeObject *const container = AnyObject(rng);
        Log("answer %d", call(object, container, rng.Below(FakeObject::kSlots), StateOrNull(rng)));
    });
}
DIFF_TEST(PlacementRules_CanLeaveObject, 0x7981f2)
{
    Compare(ctx, 0x7981f2, &placementrules::CanLeaveObject, 100, kTrials, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        Log("answer %d", call(object, StateOrNull(rng)));
    });
}
DIFF_TEST(PlacementRules_CanMoveGroup, 0x79802d)
{
    Compare(ctx, 0x79802d, &placementrules::CanMoveGroup, 10, 3 * kTrials, [](Rng &rng, auto call) {
        const uint32_t group = rng.Chance(90) ? kGroupIndex : 1;
        Log("answer %d", call(group, StateOrNull(rng)));
    });
}
DIFF_TEST(PlacementRules_PickUpGroup, 0x797639)
{
    Compare(ctx, 0x797639, &placementrules::PickUpGroup, 10, kTrials, [](Rng &rng, auto call) {
        auto *const stairs = reinterpret_cast<cTSUserToolUndoableModularStairs *>(&W().record[6]);
        const uint32_t group = rng.Chance(90) ? kGroupIndex : 1;
        Log("answer %d", call(group, stairs, StateOrNull(rng)));
    });
}
DIFF_TEST(PlacementRules_IsInListedRoom, 0x7eaed0)
{
    Compare(ctx, 0x7eaed0, &placementrules::IsInListedRoom, 2, kTrials, [](Rng &rng, auto call) {
        const Position at(rng);
        const std::vector<int32_t> rooms(rng.Below(3), 4);
        FakeObject *const object = AnyObject(rng);
        Log("answer %d", call(object, at.v, &rooms, StateOrNull(rng)));
    });
}

// ==== the buy and build tools' helpers ====

DIFF_TEST(UserToolBuyBuild_EnableToolShortcuts, 0x78d690)
{
    Compare(ctx, 0x78d690, &UserToolBuyBuildHelpersAdapters::EnableToolShortcuts, 3, 200, [](Rng &rng, auto call) {
        if (rng.Chance(20)) Tool()->mSceneGraphWin = nullptr;
        call(Tool(), nullptr, rng.Chance(50));
    });
}
DIFF_TEST(UserToolBuyBuild_HasPlacementType, 0x78e54e)
{
    Compare(ctx, 0x78e54e, &UserToolBuyBuildHelpersAdapters::HasPlacementType, 2, kTrials, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObjectOrNull(rng);
        const uint16_t type = object ? object->attribute[0x3b] : 0;
        const int32_t asked = rng.Chance(50) ? int16_t(type) : rng.Pick(kPlacementTypes);
        Log("answer %d", call(Tool(), nullptr, object, asked));
    });
}
DIFF_TEST(UserToolBuyBuild_ObjectGuid, 0x78e695)
{
    Compare(ctx, 0x78e695, &UserToolBuyBuildHelpersAdapters::ObjectGuid, 8, kTrials,
            [](Rng &rng, auto call) { Log("%#x", call(Tool(), nullptr, AnyObject(rng))); });
}
DIFF_TEST(UserToolBuyBuild_IsApartmentFixture, 0x78e3d4)
{
    Compare(ctx, 0x78e3d4, &UserToolBuyBuildHelpersAdapters::IsApartmentFixture, 4, 3 * kTrials, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        const bool subLot = rng.Chance(50), baseLot = rng.Chance(50);
        // By its guid alone half the time.
        if (rng.Chance(50)) object->attribute[0x3b] = 1;
        Log("sub lot %d answer %d", subLot, call(Tool(), nullptr, object, subLot, baseLot));
    });
}
DIFF_TEST(UserToolBuyBuild_CanAfford, 0x78e121)
{
    Compare(ctx, 0x78e121, &UserToolBuyBuildHelpersAdapters::CanAfford, 2, kTrials, [](Rng &rng, auto call) {
        const int32_t cost = rng.Chance(70) ? W().funds + int32_t(rng.Below(3)) - 1 : int32_t(rng.Below(5)) - 2;
        Log("answer %d", call(Tool(), nullptr, cost));
    });
}
DIFF_TEST(UserToolBuyBuild_EnsureLevel, 0x78ea2b)
{
    Compare(ctx, 0x78ea2b, &UserToolBuyBuildHelpersAdapters::EnsureLevel, 10, kTrials, [](Rng &rng, auto call) {
        Log("answer %d", call(Tool(), nullptr, int32_t(rng.Below(12)) - 4));
    });
}
DIFF_TEST(UserToolBuyBuild_ShowSnapErrors, 0x78e94f)
{
    Compare(ctx, 0x78e94f, &UserToolBuyBuildHelpersAdapters::ShowSnapErrors, 50, kTrials, [](Rng &rng, auto call) {
        for (uint32_t n = rng.Below(4); n; --n) {
            State()->Add(ObjectPlacement::SnapErrorReport(int32_t(rng.Below(0x40)), AnyObject(rng), rng.Below(3)));
        }
        call(Tool(), nullptr, State(), rng.Below(2));
    });
}
DIFF_TEST(UserToolBuyBuild_ShowSnapError, 0x78e817)
{
    Compare(ctx, 0x78e817, &UserToolBuyBuildHelpersAdapters::ShowSnapError, 100, 2 * kTrials, [](Rng &rng, auto call) {
        const ObjectPlacement::Vec3 at{rng.Quarter(0, 80), rng.Quarter(0, 80), rng.Quarter(-3, 24)};
        const ObjectPlacement::SnapErrorReport report(int32_t(rng.Below(0x40)), at);
        UserToolBuyBuildHelpers::ShownPositions shown;
        shown.insert({1.0f, 2.0f, 3.0f});
        if (rng.Chance(20)) shown.insert(at);
        call(Tool(), nullptr, &report, &shown);
        for (const ObjectPlacement::Vec3 &position : shown) Log("shown %s", Words(&position, 3).c_str());
    });
}

namespace {

using Children = std::vector<cRZAutoRefCount<cITSUserToolUndoable>>;

template <class Ours> void CompareAddChild(difftest::Context &ctx, uint32_t rva, Ours ours)
{
    Compare(ctx, rva, ours, 5, 200, [](Rng &rng, auto call) {
        cTSUserToolUndoableObject *const record = W().record[10].Object();
        Children *const lists[] = {new (&record->mPreChildren) Children, new (&record->mPostChildren) Children,
                                   new (&record->mMidChildren) Children};
        for (uint32_t n = rng.Below(5) + 1; n; --n) {
            Plain *const child = rng.Chance(90) ? &W().child[rng.Below(4)] : nullptr;
            call(record, nullptr, reinterpret_cast<cITSUserToolUndoable *>(child));
        }
        for (Children *const list : lists) {
            Log("a list of %zu", list->size());
            for (const auto &child : *list) Log("child %s", Name(child.Get()).c_str());
        }
        for (const Plain &child : W().child) Log("child count %d", child.count.refs);
        for (Children *const list : lists) list->~Children();
    });
}

} // namespace

DIFF_TEST(UserToolUndoable_AddPostChild, 0x78edc0)
{
    CompareAddChild(ctx, 0x78edc0, &UserToolBuyBuildHelpersAdapters::AddPostChild);
}
DIFF_TEST(UserToolUndoable_AddPreChild, 0x78ee25)
{
    CompareAddChild(ctx, 0x78ee25, &UserToolBuyBuildHelpersAdapters::AddPreChild);
}
DIFF_TEST(UserToolUndoable_AddMidChild, 0x78ed5b)
{
    CompareAddChild(ctx, 0x78ed5b, &UserToolBuyBuildHelpersAdapters::AddMidChild);
}
DIFF_TEST(UserToolUndoableObject_IsPlacing, 0x6b5e7a)
{
    Compare(ctx, 0x6b5e7a, &cTSUserToolUndoableObject::IsPlacing, 2, 200,
            [](Rng &rng, auto call) { Log("answer %d", call(W().record[rng.Below(kRecords)].Object())); });
}
DIFF_TEST(UserToolUndoableObject_TurnObject, 0x6b6860)
{
    Compare(ctx, 0x6b6860, &cTSUserToolUndoableObject::TurnObject, 20, kTrials, [](Rng &rng, auto call) {
        int32_t facing = int32_t(rng.Below(8));
        Log("answer %d", call(W().record[rng.Below(kRecords)].Object(), &facing));
    });
}
DIFF_TEST(UserToolUndoableObject_SetObjectFacing, 0x6b6016)
{
    Compare(ctx, 0x6b6016, &cTSUserToolUndoableObject::SetObjectFacing, 20, kTrials, [](Rng &rng, auto call) {
        int32_t facing = int32_t(rng.Below(8));
        call(W().record[rng.Below(kRecords)].Object(), &facing);
    });
}

// ==== the object tool: what is being placed ====

DIFF_TEST(UserToolObject_ActiveUndoable, 0x67b182)
{
    Compare(ctx, 0x67b182, &cTSUserToolObject::ActiveUndoable, 3, 200,
            [](Rng &, auto call) { Log("%s", Name(call(Tool())).c_str()); });
}
DIFF_TEST(UserToolObject_ActiveObject, 0x67cb69)
{
    Compare(ctx, 0x67cb69, &cTSUserToolObject::ActiveObject, 10, kTrials,
            [](Rng &, auto call) { Log("%s", Name(call(Tool())).c_str()); });
}
DIFF_TEST(UserToolObject_HasActivePlacement, 0x67be89)
{
    Compare(ctx, 0x67be89, &cTSUserToolObject::HasActivePlacement, 2, kTrials,
            [](Rng &, auto call) { Log("answer %d", call(Tool())); });
}
DIFF_TEST(UserToolObject_IsTurnedByDrag, 0x67f078)
{
    Compare(ctx, 0x67f078, &cTSUserToolObject::IsTurnedByDrag, 2, 200,
            [](Rng &, auto call) { Log("answer %d", call(Tool())); });
}
DIFF_TEST(UserToolObject_SetObjectGuid, 0x67eafd)
{
    Compare(ctx, 0x67eafd, &cTSUserToolObject::SetObjectGuid, 1, kTrials,
            [](Rng &rng, auto call) { call(Tool(), AnyGuid(rng)); });
}
DIFF_TEST(UserToolObject_SwapLinkedObject, 0x67fa38)
{
    Compare(ctx, 0x67fa38, &cTSUserToolObject::SwapLinkedObject, 5, kTrials,
            [](Rng &, auto call) { call(Tool()); });
}
DIFF_TEST(UserToolObject_UseMaterials, 0x67ed6b)
{
    Compare(ctx, 0x67ed6b, &cTSUserToolObject::UseMaterials, 50, kTrials, [](Rng &rng, auto call) {
        const auto material = [&rng](int i) {
            return reinterpret_cast<cITSModelMaterialEntry *>(rng.Chance(70) ? &W().material[i] : nullptr);
        };
        cITSModelMaterialEntry *const first = material(0);
        call(Tool(), first, material(1));
    });
}

// ==== the object tool: moving it ====

DIFF_TEST(UserToolObject_UpdateGrabOffset, 0x682a4f)
{
    Compare(ctx, 0x682a4f, &cTSUserToolObject::UpdateGrabOffset, 100, kTrials, [](Rng &, auto call) {
        call(Tool());
        Log("%d %d", Tool()->mGrabScreenX, Tool()->mGrabScreenY);
    });
}
DIFF_TEST(UserToolObject_UpdateCursor, 0x682a15)
{
    Compare(ctx, 0x682a15, &cTSUserToolObject::UpdateCursor, 7, kTrials, [](Rng &rng, auto call) {
        if (rng.Chance(15)) Tool()->mSceneGraphWin = nullptr;
        call(Tool());
    });
}
DIFF_TEST(UserToolObject_TurnToValidFacing, 0x67a351)
{
    Compare(ctx, 0x67a351, &cTSUserToolObject::TurnToValidFacing, 200, 3 * kTrials, [](Rng &, auto call) { call(Tool()); });
}
DIFF_TEST(UserToolObject_FaceRoad, 0x67a49d)
{
    Compare(ctx, 0x67a49d, &cTSUserToolObject::FaceRoad, 20, kTrials, [](Rng &, auto call) { call(Tool()); });
}
DIFF_TEST(UserToolObject_KeepInsideLotEdge, 0x67ebdf)
{
    Compare(ctx, 0x67ebdf, &cTSUserToolObject::KeepInsideLotEdge, 100, kTrials, [](Rng &rng, auto call) {
        HoldRecord(Tool()->mUndoable, 0);
        HoldRecord(Tool()->mLinkedUndoable, 1);
        for (int record = 0; record < 2; ++record) SetRecordObject(record, MultiTileObject(rng));
        // Mostly the four facings along the lot's edges.
        int32_t facing = int32_t(rng.Below(4)) * 2;
        if (rng.Chance(80)) Tool()->ActiveObject()->SetFacingAndNotify(&facing);
        GroundCursorPos position{rng.Quarter(0, 80), rng.Quarter(0, 80), 1};
        call(Tool(), &position);
        Log("at %s", Words(&position, 3).c_str());
    });
}
DIFF_TEST(UserToolObject_PickRoofPosition, 0x67e965)
{
    Compare(ctx, 0x67e965, &cTSUserToolObject::PickRoofPosition, 100, kTrials, [](Rng &rng, auto call) {
        if (rng.Chance(10)) Tool()->mSceneGraphWin = nullptr;
        Out<WorldPoint> out;
        const int32_t x = int32_t(rng.Below(300));
        Log("roof %d", call(Tool(), x, int32_t(rng.Below(300)), &out.value));
        out.Log("at");
    });
}
DIFF_TEST(UserToolObject_PickScenePosition, 0x67dfee)
{
    Compare(ctx, 0x67dfee, &cTSUserToolObject::PickScenePosition, 100, kTrials, [](Rng &rng, auto call) {
        Out<WorldPoint> out;
        const int32_t x = int32_t(rng.Below(300));
        Log("answer %d", call(Tool(), x, int32_t(rng.Below(300)), &out.value));
        out.Log("at");
    });
}
DIFF_TEST(UserToolObject_PickUpStairsAt, 0x67e7d4)
{
    Compare(ctx, 0x67e7d4, &cTSUserToolObject::PickUpStairsAt, 10, 3 * kTrials, [](Rng &rng, auto call) {
        Tool()->mStairsUndoable.~cRZAutoRefCount();
        HoldRecord(Tool()->mStairsUndoable, 6);
        const GroundCursorPos position{rng.Quarter(0, 80), rng.Quarter(0, 80), int32_t(rng.Below(3))};
        Log("answer %d", call(Tool(), position));
    });
}

// ==== the object tool: ending it ====

DIFF_TEST(UserToolObject_DeleteActiveObject, 0x67b275)
{
    Compare(ctx, 0x67b275, &cTSUserToolObject::DeleteActiveObject, 50, 3 * kTrials,
            [](Rng &, auto call) { call(Tool()); });
}
DIFF_TEST(UserToolObject_EndPlacement, 0x67a9c6)
{
    Compare(ctx, 0x67a9c6, &cTSUserToolObject::EndPlacement, 200, kTrials, [](Rng &rng, auto call) {
        // A pair of records has the active one's object; the other's may be missing.
        cTSUserToolUndoableObject *const active = Tool()->ActiveUndoable();
        if (active && !active->mObject) SetRecordObject(Tool()->mLinkedObjectActive ? 1 : 0, AnyObject(rng));
        call(Tool(), rng.Chance(50));
    });
}
DIFF_TEST(UserToolObject_PostObjectPickedUp, 0x67f07f)
{
    Compare(ctx, 0x67f07f, &cTSUserToolObject::PostObjectPickedUp, 50, 3 * kTrials,
            [](Rng &rng, auto call) { call(Tool(), AnyObject(rng)); });
}
DIFF_TEST(UserToolObject_RevertSurroundings, 0x67a984)
{
    Compare(ctx, 0x67a984, &cTSUserToolObject::RevertSurroundings, 8, 300, [](Rng &, auto call) { call(Tool()); });
}

// ==== the object tool: its looks ====

DIFF_TEST(UserToolObject_ShowModelInsideWorld, 0x682919)
{
    Compare(ctx, 0x682919, &cTSUserToolObject::ShowModelInsideWorld, 50, kTrials, [](Rng &rng, auto call) {
        const Position at(rng);
        WorldPoint point;
        std::memcpy(&point, at.v, sizeof(point));
        call(Tool(), reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb), &point, AnyObject(rng));
    });
}
DIFF_TEST(UserToolObject_CreateIconNode, 0x67adfa)
{
    Compare(ctx, 0x67adfa, &cTSUserToolObject::CreateIconNode, 2, 300,
            [](Rng &, auto call) { Log("%s", Name(call(Tool(), "some model")).c_str()); });
}
DIFF_TEST(UserToolObject_AddPlacementIcons, 0x67ad53)
{
    Compare(ctx, 0x67ad53, &cTSUserToolObject::AddPlacementIcons, 2, 300, [](Rng &, auto call) { call(Tool()); });
}
DIFF_TEST(UserToolObject_IconNode, 0x67fa7f)
{
    Compare(ctx, 0x67fa7f, &cTSUserToolObject::IconNode, 7, kTrials, [](Rng &rng, auto call) {
        const uint32_t index = rng.Below(4);
        Log("%s", Name(call(Tool(), index, rng.Below(3))).c_str());
    });
}
DIFF_TEST(UserToolObject_ShowPlacementIcons, 0x67ea47)
{
    Compare(ctx, 0x67ea47, &cTSUserToolObject::ShowPlacementIcons, 6, kTrials,
            [](Rng &rng, auto call) { call(Tool(), rng.Below(3)); });
}
DIFF_TEST(UserToolObject_MovePlacementIcons, 0x67d792)
{
    Compare(ctx, 0x67d792, &cTSUserToolObject::MovePlacementIcons, 100, kTrials, [](Rng &rng, auto call) {
        const float position[3] = {rng.Quarter(0, 80), rng.Quarter(0, 80), rng.Quarter(0, 8)};
        const float rotation[4] = {0.0f, 0.5f, rng.Quarter(0, 8), 1.0f};
        call(Tool(), rng.Below(4), position, rotation);
    });
}
DIFF_TEST(UserToolObject_ClearPlacementIcons, 0x67e870)
{
    Compare(ctx, 0x67e870, &cTSUserToolObject::ClearPlacementIcons, 6, kTrials, [](Rng &, auto call) { call(Tool()); });
}
DIFF_TEST(UserToolObject_ForgetPlacementIcons, 0x67ad20)
{
    Compare(ctx, 0x67ad20, &cTSUserToolObject::ForgetPlacementIcons, 1, 200, [](Rng &, auto call) { call(Tool()); });
}
