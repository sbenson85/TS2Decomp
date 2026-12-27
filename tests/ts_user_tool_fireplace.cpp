// Differential tests for the fireplace tool (src/ts/cTSUserToolFireplace.h, vtable 0xdea534), on a lot of its own
// (tests/ts_user_tool_fireplace_fx.h).
//
// Slots 81 (0x147480) and 93 (0x69bca2) are bodies folded with other classes': the tests call them through our table too.
// The links' maps are compared without their entries for kNoObject: 0x69d487, the only reader, answers the same without one.
// The materials an object has in the end are compared, not each time they are put on: 0x69c66d does it twice.
//
// Narrowings (docs/verification.md):
// 0x69bfed narrowed: every part of the chain is an object of the lot and a record makes its object, 0x69c05c and 0x69c42c
//   call through them unchecked; the objects have link data.
// 0x69c66d narrowed: the same, 0x69c6b0 and 0x69c89f. Its CanPlaceObject without a state (its answer is not used) is left
//   out, and so is the second round of materials.
// 0x69cbac narrowed: the objects have link data, 0x69cbd5 uses the answers unchecked.
// 0x69ccdb narrowed: a record has an object, 0x69cd05 calls through it unchecked.
// 0x69d900 narrowed: the catalogue has the product, 0x69d94a calls through it unchecked.
// 0x69da49 narrowed: a multi-tile object, 0x69da7d calls through its tracker unchecked.
// 0x69dd62 narrowed: the same, 0x69dda0.
// 0x69e03f narrowed: the fireplace in hand is there, 0x69e091 calls through it unchecked.
// 0x69e25f narrowed: a fireplace of kind 1 in hand, and a chimney, are multi-tile objects: 0x69dda0 as above, and 0x69e329
//   uses the chimney's id, which 0x69dd62 sets for such a one only, on the fireplace's first tile: a tile has a chimney once.
// 0x69e38e narrowed: an object that forwards its primitives has a tracker, 0x69e4f9.
// 0x69f2fc narrowed: the world has its partitions, 0x69f971 calls through them unchecked.
#include "ts_user_tool_fireplace_fx.h"

#include "ifaces/cIGZVariantStub.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

using namespace fireplacefx;

namespace {

constexpr uint32_t kTrials = 1500;

const void *OwnTable() { return FireplaceToolTable; }
const vtpair::Entry kPairs[] = {{"cTSUserToolFireplace", Fireplace::kVTable, &OwnTable}};
REGISTER_VT_PAIRS(kPairs);

LotObject *Lead(LotObject *object) { return object->tracker.lead->object; }
std::vector<LotObject *> &ChainOf() { return L().chain; }
LotObject *AnyOfChain(Rng &rng) { return ChainOf()[rng.Below(uint32_t(ChainOf().size()))]; }

// The chain as 0x69cbac lists it.
Fireplace::Chain ListOf(const std::vector<LotObject *> &chain)
{
    Fireplace::Chain list;
    for (const LotObject *const part : chain) list.push_back({part->id, part->kind, int16_t(part->price)});
    return list;
}
void LogChain(const Fireplace::Chain &chain)
{
    for (const Fireplace::ChainPart &part : chain) Log("part %d of kind %d for %d", part.id, part.kind, part.price);
}
// The fireplace in hand is there.
void HoldFireplace() { SetInHand(Hearth()->mUndoable, 0, L().held); }
void JoinHeld()
{
    if (!L().held->multiTile) Join(L().held, 1);
}
void LetGoOf(cRZAutoRefCount<Record> &ref) { ref = nullptr; }

} // namespace

// ==== making it ====

namespace {

alignas(8) uint8_t gMade[sizeof(Fireplace) + 4];

void LogMade(const Fireplace *tool)
{
    Log("table %d, count %u, picked %d, refusal %d", HasTable(tool, 0, Fireplace::kVTable), tool->mRefCount,
        tool->mPickedObjectId, tool->mRefusal);
    Log("holds %zu %zu %zu %zu, %zu %zu, %zu errors", tool->mPlacedParts.size(), tool->mRebuiltParts.size(),
        tool->mRemovedParts.size(), tool->mReplacedParts.size(), tool->mBelow.size(), tool->mAbove.size(),
        tool->mErrors.Reports().size());
}
// Something in each of its members.
void FillMade(Rng &rng, Fireplace *tool)
{
    ResetLot(rng);
    for (Records *const records :
         {&tool->mPlacedParts, &tool->mRebuiltParts, &tool->mRemovedParts, &tool->mReplacedParts}) {
        for (uint32_t n = rng.Below(4); n; --n) records->push_back(NewRecord(nullptr));
    }
    for (int32_t n = 0; n < 5; ++n) tool->mBelow[n] = tool->mAbove[n * 3] = n;
    tool->mErrors.Add(ObjectPlacement::SnapErrorReport(0x55, AsObject(L().clutter), 0));
}
void Destroy(difftest::Context &ctx, void *block)
{
    if (gSide) static_cast<Fireplace *>(block)->Fireplace::~Fireplace();
    else ctx.Original<void(__thiscall *)(void *)>(0x69b949)(block);
}
void *Construct(difftest::Context &ctx, void *block)
{
    return gSide ? ::new (block) Fireplace : ctx.Original<void *(__thiscall *)(void *)>(0x69b86e)(block);
}

} // namespace

DIFF_TEST(FireplaceTool_Constructor, 0x69b86e)
{
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        std::memset(gMade, 0xcd, sizeof(gMade));
        auto *const tool = reinterpret_cast<Fireplace *>(gMade);
        const void *const made = Construct(ctx, gMade);
        Log("returns the block %d, past the end %s", made == gMade, Words(tool + 1, 1).c_str());
        LogMade(tool);
        Destroy(ctx, gMade);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(FireplaceTool_Create, 0x69d44c)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x69d44c);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? static_cast<void *>(Fireplace::Create()) : create();
        LogMade(static_cast<Fireplace *>(made));
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        DestructorOf(made)(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(FireplaceTool_Destructor, 0x69b949)
{
    CompareSeeded(ctx, 4, 200, [&](Rng &rng) {
        std::memset(gMade, 0xcd, sizeof(gMade));
        Construct(ctx, gMade);
        FillMade(rng, reinterpret_cast<Fireplace *>(gMade));
        Destroy(ctx, gMade);
        Log("base table %d", HasTable(gMade, 0, cTSUserToolBase::kVTable));
    });
}
DIFF_TEST(FireplaceTool_DeletingDestructor, 0x69b9bd)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x69d44c);
    if (shape::GameVTable(Fireplace::kVTable)[16] != GameAddress<void>(0x69b9bd)) ctx.Fail("slot 16 is another function");
    CompareSeeded(ctx, 8, 200, [&](Rng &rng) {
        void *const block = gSide ? static_cast<void *>(Fireplace::Create()) : create();
        FillMade(rng, static_cast<Fireplace *>(block));
        // Bit 0 alone says whether the block goes.
        const uint32_t flags = rng.Below(4);
        const void *const result = DestructorOf(block)(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (flags & 1) return;
        Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
        ::operator delete(block, sizeof(Fireplace));
    });
}
DIFF_TEST(FireplaceTool_ClassId, 0x69d481)
{
    CompareLot(ctx, Slot<uint32_t>(ctx, 15, 0x69d481), 1, 20, [](Rng &, auto call) { Log("%#x", call()); });
}

namespace {

class FakeVariant final : public ifaces::cIGZVariantStub<FakeVariant> {
public:
    TOOLFX_UNASKED
    uint32_t value;
    uint32_t *AsUint32Ref() override { return &value; }
};

} // namespace

DIFF_TEST(FireplaceTool_Init, 0x69d900)
{
    CompareLot(ctx, Slot<bool, void *>(ctx, 4, 0x69d900), 100, kTrials, [](Rng &rng, auto call) {
        static FakeVariant variant;
        variant.value = rng.Below(100);
        Log("%d", call(rng.Chance(90) ? static_cast<ifaces::cIGZVariant *>(&variant) : nullptr));
    });
}
DIFF_TEST(FireplaceTool_Shutdown, 0x69e896)
{
    CompareLot(ctx, Slot<bool>(ctx, 5, 0x69e896), 100, kTrials, [](Rng &, auto call) { Log("%d", call()); });
}
// And slot 93 (0x69bca2, folded with the elevator tool's).
DIFF_TEST(FireplaceTool_ChangesTool, 0x69b9df)
{
    CompareLot(ctx, Slot<void>(ctx, 50, 0x69b9df), 1, 20, [](Rng &, auto call) { call(); });
    CompareLot(ctx, Slot<void, LotObject *>(ctx, 93, 0x69bca2), 1, 20, [](Rng &, auto call) { call(L().held); });
}

// ==== the mouse ====

DIFF_TEST(FireplaceTool_ButtonUp, 0x69e25f)
{
    uint64_t inserted = 0;
    CompareLot(ctx, Slot<void, void *>(ctx, 57, 0x69e25f), 400, 2 * kTrials, [&](Rng &rng, auto call) {
        JoinHeld();
        for (LotObject *const part : ChainOf()) {
            if (!part->multiTile) Join(part, 1);
        }
        Join(L().clutter, 1);
        if (!L().other->multiTile) Join(L().other, 1);
        // Once on each tile.
        std::vector<TileEntry> &onTile = L().onTile;
        const auto same = [](const TileEntry &a, const TileEntry &b) { return a.x == b.x && a.y == b.y; };
        onTile.erase(std::unique(onTile.begin(), onTile.end(), same), onTile.end());
        if (rng.Chance(80)) Hearth()->mPlacedParts.clear();
        if (rng.Chance(5)) {
            LetGoOf(Hearth()->mUndoable);
        } else if (!Hearth()->mUndoable->mObject.Get()) {
            Hearth()->mLinkedObjectActive = false; // no object at all
        }
        if (rng.Chance(80)) L().clutterCount = 0;
        const bool wasEmpty = Hearth()->mPlacedParts.empty();
        GroundCursorPos position = AnyPosition(rng);
        gNames[&position] = "the position";
        call(&position);
        gNames.erase(&position);
        inserted += wasEmpty && !Hearth()->mPlacedParts.empty();
    });
    fuzz::RequireOccurred(ctx, "a fireplace went into a chain", inserted, 200);
}
DIFF_TEST(FireplaceTool_Drag, 0x69e23f)
{
    CompareLot(ctx, Slot<void, GroundCursorPos *>(ctx, 58, 0x69e23f), 20, 200, [](Rng &rng, auto call) {
        GroundCursorPos position = AnyPosition(rng);
        call(&position);
    });
}

// ==== picking up and putting down ====

DIFF_TEST(FireplaceTool_CanPickUp, 0x69d813)
{
    uint64_t may = 0;
    CompareLot(ctx, Slot<bool, FakeModel *>(ctx, 80, 0x69d813), 200, kTrials, [&](Rng &rng, auto call) {
        LotObject *const object = rng.Chance(70) ? AnyOfChain(rng) : &L().object[rng.Below(uint32_t(L().used))];
        if (rng.Chance(5)) object->model.owner = nullptr;
        if (rng.Chance(20)) object->below = AnyOfChain(rng)->id;
        if (rng.Chance(5)) object->below = 77;
        if (rng.Chance(5)) AnyOfChain(rng)->linked = false;
        const bool answer = call(&object->model);
        may += answer;
        Log("%d", answer);
    });
    fuzz::RequireOccurred(ctx, "a fireplace may be picked up", may, 100);
}
DIFF_TEST(FireplaceTool_PickUpObjectAt, 0x69ee8d)
{
    uint64_t taken = 0, rest = 0;
    CompareLot(ctx, Slot<bool, int32_t, int32_t>(ctx, 68, 0x69ee8d), 400, 2 * kTrials, [&](Rng &rng, auto call) {
        LotObject *const object = AnyOfChain(rng);
        static const char *const kFireplaceNames[] = {"mantle ONE", "Mantle Two", "column", "something else"};
        std::strcpy(object->master.name, rng.Pick(kFireplaceNames));
        L().pickedId = rng.Chance(95) ? object->id : 77;
        if (rng.Chance(5)) LetGoOf(Hearth()->mUndoable);
        const auto x = int32_t(rng.Below(640)), y = int32_t(rng.Below(480));
        const bool answer = call(x, y);
        taken += answer;
        rest += answer && !Hearth()->mRebuiltParts.empty();
        Log("%d, record %s of %s, guid %#x", answer, Name(Hearth()->mUndoable.Get()).c_str(),
            Hearth()->mUndoable ? Name(Hearth()->mUndoable->mObject.Get()).c_str() : "", Hearth()->mObjectGuid);
    });
    fuzz::RequireOccurred(ctx, "a fireplace was picked up", taken, 500);
    fuzz::RequireOccurred(ctx, "the rest of its chain was made again", rest, 200);
    fuzz::RequireOccurred(ctx, "a slot was filled again", gSeen.contents, 100);
}
DIFF_TEST(FireplaceTool_PlaceAt, 0x69f2fc)
{
    uint64_t placed = 0, columns = 0, deep = 0;
    CompareLot(ctx, Slot<bool, const GroundCursorPos *>(ctx, 71, 0x69f2fc), 800, 3 * kTrials, [&](Rng &rng, auto call) {
        if (!Hearth()->mUndoable->mObject.Get()) Hearth()->mLinkedObjectActive = false;
        if (rng.Chance(60)) L().onTile.clear();
        if (rng.Chance(15)) L().emptyAt = int(rng.Below(8));
        if (rng.Chance(50)) L().rooms = L().roofed = 0;
        L().noPartitions = false;
        const GroundCursorPos position = AnyPosition(rng);
        const bool answer = call(&position);
        const size_t parts = Hearth()->mPlacedParts.size();
        placed += answer && parts > 0;
        columns += answer && parts > 0 && L().held->kind == Fireplace::kColumn;
        deep += parts > 5;
        Log("%d", answer);
    });
    fuzz::RequireOccurred(ctx, "a chimney was put up", placed, 500);
    fuzz::RequireOccurred(ctx, "one over a column", columns, 100);
    fuzz::RequireOccurred(ctx, "one of many parts", deep, 100);
    fuzz::RequireOccurred(ctx, "a part was refused", gSeen.refused, 100);
}
DIFF_TEST(FireplaceTool_RotateTo, 0x69f2e5)
{
    CompareLot(ctx, Slot<bool, const int32_t *>(ctx, 74, 0x69f2e5), 50, 300, [](Rng &rng, auto call) {
        const auto facing = int32_t(rng.Below(8));
        Log("%d", call(&facing));
    });
}
DIFF_TEST(FireplaceTool_RotateBy, 0x69fdb1)
{
    CompareLot(ctx, Slot<bool, int32_t>(ctx, 75, 0x69fdb1), 50, 300,
               [](Rng &rng, auto call) { Log("%d", call(int32_t(rng.Below(8)) - 4)); });
}
DIFF_TEST(FireplaceTool_SnapPosition, 0x69e9fb)
{
    CompareLot(ctx, Slot<GroundCursorPos *, GroundCursorPos *, const GroundCursorPos *>(ctx, 91, 0x69e9fb), 50, 300,
               [](Rng &rng, auto call) {
                   const GroundCursorPos position = AnyPosition(rng);
                   GroundCursorPos out{};
                   const bool same = call(&out, &position) == &out;
                   Log("%s, returns it %d", At(&out).c_str(), same);
               });
}
DIFF_TEST(FireplaceTool_CancelPlacement, 0x69e65d)
{
    CompareLot(ctx, Slot<void>(ctx, 67, 0x69e65d), 100, kTrials, [](Rng &, auto call) { call(); });
}
// And slot 81 (0x147480, folded: never another).
DIFF_TEST(FireplaceTool_DeleteHeldObject, 0x69ecf6)
{
    const auto another = Slot<bool>(ctx, 81, 0x147480);
    CompareLot(ctx, Slot<bool>(ctx, 70, 0x69ecf6), 100, kTrials, [&](Rng &, auto call) {
        Log("%d", call());
        Log("another %d", another());
    });
}

// ==== its price, its icons, other tools ====

DIFF_TEST(FireplaceTool_GetCost, 0x69bdce)
{
    CompareLot(ctx, Slot<int32_t>(ctx, 89, 0x69bdce), 50, 500, [](Rng &rng, auto call) {
        if (rng.Chance(10)) LetGoOf(Hearth()->mUndoable);
        Log("%d", call());
    });
}
DIFF_TEST(FireplaceTool_CreatePlacementIcons, 0x69ccdb)
{
    CompareLot(ctx, Slot<void>(ctx, 87, 0x69ccdb), 5, 500, [](Rng &rng, auto call) {
        HoldFireplace();
        if (rng.Chance(10)) LetGoOf(Hearth()->mUndoable);
        call();
    });
}
DIFF_TEST(FireplaceTool_UpdatePlacementIcons, 0x69e38e)
{
    CompareLot(ctx, Slot<void, const GroundCursorPos *>(ctx, 88, 0x69e38e), 200, kTrials, [](Rng &rng, auto call) {
        if (rng.Chance(5)) LetGoOf(Hearth()->mUndoable);
        ForParts(L().held, [&rng](LotObject *part, int) {
            for (int32_t &at : part->tracker.altTile) at = int32_t(rng.Below(5)) - 2;
        });
        const GroundCursorPos position = AnyPosition(rng);
        call(&position);
    });
}
DIFF_TEST(FireplaceTool_IsFireplaceOrElevator, 0x69d408)
{
    CompareLot(ctx, Slot<bool, LotObject *>(ctx, 92, 0x69d408), 2, 500, [](Rng &rng, auto call) {
        LotObject *const object = &L().object[rng.Below(uint32_t(L().used))];
        object->elevator = rng.Chance(20);
        Log("%d", call(object));
    });
}

// ==== the records and the links ====

DIFF_TEST(FireplaceTool_ClearPlaced, 0x69e674)
{
    CompareLot(ctx, Member(0x69e674, &Fireplace::ClearPlaced), 50, 500, [](Rng &, auto call) { call(); });
}
DIFF_TEST(FireplaceTool_PutBackTaken, 0x69e702)
{
    CompareLot(ctx, Member(0x69e702, &Fireplace::PutBackTaken), 50, 500, [](Rng &, auto call) { call(); });
}
DIFF_TEST(FireplaceTool_PushRecords, 0x69ea0f)
{
    CompareLot(ctx, Member(0x69ea0f, &Fireplace::PushRecords), 100, 500, [](Rng &rng, auto call) {
        if (rng.Chance(10)) LetGoOf(Hearth()->mUndoable);
        call();
    });
}

namespace {

// Links between the objects of the records, and some of them of several tiles.
void LinkPlaced(Rng &rng)
{
    HoldFireplace();
    std::vector<int32_t> ids{L().held->id, 77, Fireplace::kNoObject};
    for (const RecordRef &record : Hearth()->mPlacedParts) {
        auto *const object = reinterpret_cast<LotObject *>(record->mObject.Get());
        if (rng.Chance(40)) {
            LotObject *const lead = Build(rng, "placed part", 1 + int(rng.Below(3)), 2, 1.0f, 2.0f, 0, 0);
            SetObject(*AsFake(record.Get()), lead);
            ids.push_back(lead->id);
        } else {
            ids.push_back(object->id);
        }
    }
    for (const int32_t id : ids) {
        if (rng.Chance(80)) Hearth()->mBelow[id] = ids[rng.Below(uint32_t(ids.size()))];
        if (rng.Chance(80)) Hearth()->mAbove[id] = ids[rng.Below(uint32_t(ids.size()))];
    }
}

} // namespace

DIFF_TEST(FireplaceTool_RecordPlacement, 0x69ec4c)
{
    CompareLot(ctx, Slot<void>(ctx, 78, 0x69ec4c), 200, 500, [](Rng &rng, auto call) {
        LinkPlaced(rng);
        call();
    });
}
DIFF_TEST(FireplaceTool_TellLinks, 0x69e03f)
{
    CompareLot(ctx, Member(0x69e03f, &Fireplace::TellLinks), 200, 500, [](Rng &rng, auto call) {
        LinkPlaced(rng);
        call(rng.Chance(50));
    });
}
DIFF_TEST(FireplaceTool_TellObjectLinks, 0x69e1e5)
{
    CompareLot(ctx, Free(0x69e1e5, &Fireplace::TellObjectLinks), 100, 300, [](Rng &rng, auto call) {
        call(L().held, uint16_t(rng.Next()), uint16_t(rng.Next()));
    });
}
DIFF_TEST(FireplaceTool_NeighbourOf, 0x69d487)
{
    // A member of the map in the original.
    const auto original = ctx.Original<int32_t(__thiscall *)(const Fireplace::ObjectIds *, int32_t)>(0x69d487);
    CompareSeeded(ctx, 20, 300, [&](Rng &rng) {
        Fireplace::ObjectIds ids;
        for (uint32_t n = rng.Below(12); n; --n) ids[int32_t(rng.Below(20)) - 2] = int32_t(rng.Below(500)) - 1;
        for (int32_t id = -3; id < 20; ++id) Log("%d", gSide ? Fireplace::NeighbourOf(ids, id) : original(&ids, id));
    });
}

// ==== putting up a chimney ====

DIFF_TEST(FireplaceTool_AddPart, 0x69fc90)
{
    CompareLot(ctx, Member(0x69fc90, &Fireplace::AddPart), 100, 800, [](Rng &rng, auto call) {
        if (rng.Chance(15)) L().emptyAt = 0;
        if (rng.Chance(30)) L().refuseAt = 0;
        const GroundCursorPos position = AnyPosition(rng);
        auto facing = int32_t(rng.Below(8));
        int32_t id = -5;
        const float height = rng.Quarter(-1, 16);
        const bool added = call(0x900 + rng.Below(2), &Hearth()->mReplacedParts, &position, &facing, height,
                                rng.Chance(80) ? &id : nullptr);
        Log("%d id %d facing %d", added, id, facing);
    });
}
DIFF_TEST(FireplaceTool_BuildChimney, 0x69ce13)
{
    uint64_t built = 0;
    CompareLot(ctx, Member(0x69ce13, &Fireplace::BuildChimney), 400, 2 * kTrials, [&](Rng &rng, auto call) {
        if (!Hearth()->mUndoable->mObject.Get()) HoldFireplace();
        const GroundCursorPos position = AnyPosition(rng);
        int32_t lowest = rng.Chance(90) ? Fireplace::kNoObject : 0x123;
        const bool answer = call(&Hearth()->mPlacedParts, &lowest, &position);
        built += answer;
        Log("%d lowest %d", answer, lowest);
    });
    fuzz::RequireOccurred(ctx, "a chimney was built", built, 500);
    fuzz::RequireOccurred(ctx, "a part was refused", gSeen.refused, 100);
}

// ==== a chimney that is there ====

DIFF_TEST(FireplaceTool_HasChimneyBehind, 0x69da49)
{
    CompareLot(ctx, Member(0x69da49, &Fireplace::HasChimneyBehind), 2, kTrials, [](Rng &rng, auto call) {
        JoinHeld();
        if (rng.Chance(20)) L().clutter->kind = int32_t(rng.Below(5));
        Log("%d", call(L().held));
    });
}
DIFF_TEST(FireplaceTool_FindChimney, 0x69dd62)
{
    uint64_t found = 0;
    CompareLot(ctx, Member(0x69dd62, &Fireplace::FindChimney), 100, 2 * kTrials, [&](Rng &rng, auto call) {
        JoinHeld();
        int32_t id = -5;
        const bool answer = call(L().held, &id);
        found += answer;
        Log("%d %d", answer, id);
    });
    fuzz::RequireOccurred(ctx, "a chimney was found", found, 200);
}
DIFF_TEST(FireplaceTool_ListChain, 0x69cbac)
{
    CompareLot(ctx, Member(0x69cbac, &Fireplace::ListChain), 200, 800, [](Rng &rng, auto call) {
        LotObject *const object = AnyOfChain(rng);
        if (rng.Chance(10)) ChainOf().back()->above = 77;
        if (rng.Chance(10)) ChainOf().front()->below = 77;
        Fireplace::Chain chain = ListOf(ChainOf());
        call(object, &chain);
        LogChain(chain);
    });
}
DIFF_TEST(FireplaceTool_IsWholeChain, 0x69dc68)
{
    CompareLot(ctx, Member(0x69dc68, &Fireplace::IsWholeChain), 2, 500, [](Rng &, auto call) {
        const Fireplace::Chain chain = ListOf(ChainOf());
        const Fireplace::Chain none;
        Log("%d %d", call(&chain), call(&none));
    });
}
DIFF_TEST(FireplaceTool_RemoveChain, 0x69d334)
{
    CompareLot(ctx, Member(0x69d334, &Fireplace::RemoveChain), 100, 500, [](Rng &, auto call) {
        Fireplace::Chain chain = ListOf(ChainOf());
        call(&chain);
        LogChain(chain);
    });
}
DIFF_TEST(FireplaceTool_RebuildRest, 0x69c66d)
{
    CompareLot(ctx, Member(0x69c66d, &Fireplace::RebuildRest), 400, kTrials, [](Rng &rng, auto call) {
        Fireplace::Chain chain = ListOf(ChainOf());
        call(&chain, rng.Chance(85) ? &Hearth()->mRebuiltParts : &Hearth()->mPlacedParts, AnyOfChain(rng)->id);
        LogChain(chain);
    });
    fuzz::RequireOccurred(ctx, "a slot was filled again", gSeen.contents, 100);
}
DIFF_TEST(FireplaceTool_InsertIntoChain, 0x69bfed)
{
    uint64_t twice = 0, newChimney = 0;
    CompareLot(ctx, Member(0x69bfed, &Fireplace::InsertIntoChain), 400, 3 * kTrials, [&](Rng &rng, auto call) {
        HoldFireplace();
        if (rng.Chance(80)) Hearth()->mPlacedParts.clear();
        Fireplace::Chain chain = ListOf(ChainOf());
        const LotObject *const target = AnyOfChain(rng);
        const GroundCursorPos position = AnyPosition(rng);
        const size_t before = Hearth()->mPlacedParts.size();
        call(&chain, &Hearth()->mPlacedParts, target->id, &position);
        LogChain(chain);
        if (target->kind != Fireplace::kChimneyTop) return;
        ++(gSeen.refused ? twice : newChimney);
        gSeen.refused = 0;
        Log("%zu more", Hearth()->mPlacedParts.size() - before);
    });
    fuzz::RequireOccurred(ctx, "a new chimney took the place of a top part", newChimney, 200);
    fuzz::RequireOccurred(ctx, "a new chimney was refused", twice, 100);
}

// ==== what stands in the slots ====

DIFF_TEST(FireplaceTool_RemoveSlotObjects, 0x69bcb8)
{
    CompareLot(ctx, Member(0x69bcb8, &Fireplace::RemoveSlotObjects), 100, 800, [](Rng &rng, auto call) {
        LotObject *const object = AnyOfChain(rng);
        Fill(rng, object);
        Fireplace::SlotContents contents{{1, 0x77}};
        call(object, &Hearth()->mRemovedParts, &contents);
        for (const auto &[slot, guid] : std::map<int32_t, uint32_t>(contents.begin(), contents.end())) Log("%d: %#x", slot, guid);
    });
}
DIFF_TEST(FireplaceTool_PutBackSlotObjects, 0x69b9ef)
{
    CompareLot(ctx, Member(0x69b9ef, &Fireplace::PutBackSlotObjects), 50, 300, [](Rng &rng, auto call) {
        Fireplace::SlotContents contents;
        for (uint32_t n = rng.Below(6); n; --n) contents[int32_t(rng.Below(9))] = rng.Next();
        HoldFireplace();
        call(Hearth()->mUndoable.Get(), &contents);
    });
}

// ==== the rest ====

DIFF_TEST(FireplaceTool_ShowErrors, 0x69e7ec)
{
    CompareLot(ctx, Member(0x69e7ec, &Fireplace::ShowErrors), 1, 20, [](Rng &, auto call) { call(); });
}
DIFF_TEST(FireplaceTool_PostPickedUp, 0x69e7fb)
{
    CompareLot(ctx, Member(0x69e7fb, &Fireplace::PostPickedUp), 5, 100, [](Rng &rng, auto call) {
        LotObject *const object = &L().object[rng.Below(uint32_t(L().used))];
        if (rng.Chance(20)) object->id = 0x9000;
        call(object);
    });
}

namespace {

template <class Code> void CompareKind(difftest::Context &ctx, const Code &code)
{
    CompareLot(ctx, code, 2, 500, [](Rng &rng, auto call) {
        LotObject *const object = AnyLotObject(rng);
        if (object && rng.Chance(60)) object->kind = 1 + int32_t(rng.Below(4));
        if (object && rng.Chance(60)) object->linked = rng.Chance(85);
        call(object);
    });
}
// With the `below` it hands over, which counts when the answer is yes.
template <bool (__cdecl *Ours)(ifaces::cTSObject *, int32_t *)> struct WithBelow {
    uint32_t rva;
    void operator()(LotObject *object) const
    {
        int32_t below = 0;
        const bool is = gSide ? Ours(object, &below)
                              : reinterpret_cast<bool(__cdecl *)(LotObject *, int32_t *)>(GameAddress<void>(rva))(object, &below);
        Log("%d %d", is, is ? below : 0);
    }
};
template <bool (__cdecl *Ours)(ifaces::cTSObject *)> struct Plainly {
    uint32_t rva;
    void operator()(LotObject *object) const
    {
        Log("%d", gSide ? Ours(object) : reinterpret_cast<bool(__cdecl *)(LotObject *)>(GameAddress<void>(rva))(object));
    }
};

} // namespace

DIFF_TEST(FireplaceTool_IsChimney, 0x69dc96) { CompareKind(ctx, WithBelow<&Fireplace::IsChimney>{0x69dc96}); }
DIFF_TEST(FireplaceTool_IsChimneyTop, 0x69dcc8) { CompareKind(ctx, WithBelow<&Fireplace::IsChimneyTop>{0x69dcc8}); }
DIFF_TEST(FireplaceTool_IsFireplace, 0x69dcfa) { CompareKind(ctx, Plainly<&Fireplace::IsFireplace>{0x69dcfa}); }
DIFF_TEST(FireplaceTool_IsColumn, 0x69dd2e) { CompareKind(ctx, Plainly<&Fireplace::IsColumn>{0x69dd2e}); }

namespace {

template <class Code> void CompareStep(difftest::Context &ctx, const Code &code)
{
    CompareLot(ctx, code, 5, 200, [](Rng &rng, auto call) {
        L().held->facing = int32_t(rng.Below(8));
        int32_t x = 5, y = 6;
        call(L().held, &x, &y);
        Log("%d %d", x, y);
    });
}

} // namespace

DIFF_TEST(FireplaceTool_ChimneyStep, 0x69d7c5) { CompareStep(ctx, Free(0x69d7c5, &Fireplace::ChimneyStep)); }
DIFF_TEST(FireplaceTool_ChimneyStepUp, 0x69d777) { CompareStep(ctx, Free(0x69d777, &Fireplace::ChimneyStepUp)); }

DIFF_TEST(FireplaceTool_FindChimneyGuids, 0x69d4b0)
{
    // The original hands over four pointers.
    const auto original =
        ctx.Original<void(__cdecl *)(const char *, uint32_t *, uint32_t *, uint32_t *, uint32_t *)>(0x69d4b0);
    CompareLot(ctx, 0, 30, 800, [&](Rng &rng, int) {
        static const char *const kFireplaceNames[] = {"mantle ONE", "Mantle Two", "column", "something else"};
        const char *const name = rng.Pick(kFireplaceNames);
        Fireplace::ChimneyGuids guids{1, 2, 3, 4};
        if (gSide) Fireplace::FindChimneyGuids(name, &guids);
        else original(name, &guids.segment, &guids.top, &guids.topFP, &guids.foundation);
        Log("%#x %#x %#x %#x", guids.segment, guids.top, guids.topFP, guids.foundation);
    });
}
DIFF_TEST(FireplaceTool_GuidOfObject, 0x69d73f)
{
    CompareLot(ctx, Free(0x69d73f, &Fireplace::GuidOfObject), 5, 200, [](Rng &rng, auto call) {
        Log("%#x", call(int16_t(kFirstId - 2 + int32_t(rng.Below(12)))));
    });
}
DIFF_TEST(FireplaceTool_FitsBetweenWalls, 0x69bab2)
{
    CompareLot(ctx, Free(0x69bab2, &Fireplace::FitsBetweenWalls), 2, 800, [](Rng &rng, auto call) {
        if (rng.Chance(70)) L().walls = Mask(rng) & Mask(rng);
        Log("%d", call(rng.Chance(80) ? L().held : AnyLotObject(rng)));
    });
}
DIFF_TEST(FireplaceTool_ListTileSides, 0x69d5b6)
{
    CompareLot(ctx, Free(0x69d5b6, &Fireplace::ListTileSides), 50, 200, [](Rng &rng, auto call) {
        const WorldTile tile{int32_t(rng.Below(40)) - 2, int32_t(rng.Below(40)) - 2, int32_t(rng.Below(5)) - 1};
        WallSegment sides[4] = {};
        call(&tile, sides);
        for (const WallSegment &side : sides) Log("%s", Words(&side, 6).c_str());
    });
}
DIFF_TEST(FireplaceTool_IsOverFoundation, 0x69dbca)
{
    CompareLot(ctx, Free(0x69dbca, &Fireplace::IsOverFoundation), 2, 800, [](Rng &rng, auto call) {
        GroundCursorPos position = AnyPosition(rng);
        if (rng.Chance(80)) position.level = 0;
        if (rng.Chance(80)) { // often just the height between the grounds
            const WorldPoint here{position.x, position.y, 0}, over{position.x, position.y, 1};
            L().wallHeight = float(float(Stands::GroundHeightAt(&over)) - Stands::GroundHeightAt(&here));
        }
        Log("%d", call(&position));
    });
}
DIFF_TEST(FireplaceTool_IsClearTile, 0x69dfe4)
{
    CompareLot(ctx, Free(0x69dfe4, &Fireplace::IsClearTile), 2, 800, [](Rng &rng, auto call) {
        for (FakeObject &object : W().object) object.attribute[0x2a] = uint16_t(rng.Chance(80) ? rng.Next() | 1 : rng.Next());
        L().clutterCount = int(rng.Below(4));
        const WorldTile tile{int32_t(rng.Below(40)) - 2, int32_t(rng.Below(40)) - 2, int32_t(rng.Below(3)) - 1};
        Log("%d", call(&tile));
    });
}
