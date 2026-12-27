// Differential tests for the object tool's record of one object (src/ts/cTSUserToolUndoableObject.h, vtables 0xdebb54 +0
// and 0xdebbbc +4) and the helpers it is built on: the reward products (src/ui/RewardProducts.h), the business prices
// (src/ts/TSNeighborhoodHelpers.h), worldobjects::HasTileCorners, cSupportChanged's constructor and
// cTSUserToolUndoable::ListenFor.
//
// Every record under test is built by its own side's constructor and taken down by its own side's destructor, so its vtables
// are that side's; UndoObject_Slots calls the slots through them. The steps call each other for real on each side. The
// world: tests/user_tool_object_fx.h and tests/user_tool_record_fx.h.
//
// Narrowings (docs/verification.md): the pointers these follow without a check are set.
// 0x6b59aa narrowed: mHadFlagBit (+0x7c) is not compared. The original leaves it as the memory was (0x6b5a0b stores +0x7d
//   and +0x7e only), ours clears it; TakeFlagBit writes it before anything reads it.
// 0x6b6481 narrowed: a record with a mode has an object, 0x6b6511 and 0x6b6587 call through it unchecked.
// 0x6b6710 narrowed: the definition's master has a definition, 0x6b6772 calls through it unchecked.
// 0x6b6abc narrowed: the object table is there, 0x6b6ca3 calls through it unchecked.
// 0x6b5fab narrowed: the attributes and arguments set are compared as 16-bit words. 0x6b6abc hands some ids over with the
//   upper half of the register as it was; the setters (0x53d6f0, 0x53dbe0) read the lower half.
// 0x54c8f0 and 0x54ccb0 narrowed: prices whose product is below 2^22, where the original's rounding by adding a constant (0x54c90d,
//   0x54cd6d) and ours agree; the most expensive thing in the catalogue is far below it.
#include "user_tool_record_fx.h"

#include "rz/cRZMessage2Standard.h"
#include "ts/cTSUserToolUndoableObject.h"
#include "ui/ObjectRewards.h"
#include "ui/RewardProducts.h"
#include "world/WorldMessageData.h"
#include "world/WorldObjectQueries.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <new>

using namespace recordfx;

namespace {

using Undoable = cTSUserToolUndoableObject;
using Adapters = cTSUserToolUndoableObjectAdapters;
using Tile = nTSWorld::WorldTile;

constexpr uint32_t kTrials = 2000;
constexpr uint32_t kVTable = 0xdebb54;
constexpr uint32_t kMessageVTable = 0xdebbbc;

template <size_t FaceOffset> const void *OwnVTable()
{
    static const Undoable probe;
    const void *table;
    std::memcpy(&table, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {
    {"cTSUserToolUndoableObject", kVTable, &OwnVTable<0>},
    {"cTSUserToolUndoableObject+4", kMessageVTable, &OwnVTable<4>},
};
REGISTER_VT_PAIRS(kPairs);

FakeObject *AnyObject(Rng &rng) { return &W().object[rng.Below(kObjects)]; }
FakeObject *AnyObjectOrNull(Rng &rng) { return rng.Chance(90) ? AnyObject(rng) : nullptr; }
// The table a face calls through.
void **TableOf(void *face) { return static_cast<void **>(*static_cast<void **>(face)); }

// Every field, and whose tables the record has.
void LogFields(const Undoable *record, bool flagBitSet)
{
    const auto side = gSide ? vtpair::Side::Ours : vtpair::Side::Original;
    Log("tables %d %d", vtpair::IsTableOf(vtpair::WordAt(record, 0), side, kVTable),
        vtpair::IsTableOf(vtpair::WordAt(record, 4), side, kMessageVTable));
    for (const uint32_t id : record->mMessageIds) Log("listens for %#x", id);
    Log("base %u %d %u %s %d %zu %zu %zu %08x %u %u", record->mRefCount, record->mListenForMessages, record->mState,
        Name(record->mWorldDB).c_str(), record->mFlag, record->mPreChildren.size(), record->mPostChildren.size(),
        record->mMidChildren.size(), Bits(record->mValueToFloor), record->mActionType, record->mSubType);
    Log("mode %u guid %u %s was at %s facing %d in %s %d height %08x flags %d %d %d", record->mMode, record->mObjectGuid,
        Name(record->mObject.Get()).c_str(), Words(&record->mPosition, 3).c_str(), record->mFacing,
        Name(record->mContainer.Get()).c_str(), record->mContainerSlot, Bits(record->mHeight),
        flagBitSet && record->mHadFlagBit, record->mWasOnLot, record->mDeletedByTool);
}

// A record of the current side's.
class Record {
public:
    explicit Record(difftest::Context &ctx) : mCtx(ctx)
    {
        std::memset(mBytes, 0xcd, sizeof(mBytes));
        void *const made = gSide ? Adapters::Construct(Get(), nullptr)
                                 : ctx.Original<void *(__thiscall *)(void *)>(0x6b59aa)(mBytes);
        if (made != mBytes) Log("the constructor returned another block");
    }
    ~Record()
    {
        if (!Get()) return;
        if (gSide) {
            Adapters::Destruct(Get(), nullptr);
        } else {
            mCtx.Original<void(__thiscall *)(void *)>(0x6b5a25)(mBytes);
        }
    }
    Record(const Record &) = delete;
    Record &operator=(const Record &) = delete;

    Undoable *Get() { return reinterpret_cast<Undoable *>(mBytes); }
    Undoable *operator->() { return Get(); }

    // A record in use; one without a mode may have no object.
    void Fill(Rng &rng)
    {
        Undoable *const r = Get();
        r->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
        r->mMode = rng.Below(4);
        r->mObjectGuid = rng.Below(50);
        if (r->mMode != Undoable::kModeNone || rng.Chance(60)) r->mObject = AnyObject(rng);
        r->mPosition = {rng.Quarter(0, 80), rng.Quarter(0, 80), int32_t(rng.Below(3))};
        r->mFacing = int32_t(rng.Below(8));
        if (rng.Chance(40)) r->mContainer = AnyObject(rng);
        r->mContainerSlot = int16_t(int32_t(rng.Below(4)) - 1);
        r->mHeight = rng.Quarter(0, 40);
        r->mHadFlagBit = rng.Chance(50);
        r->mWasOnLot = rng.Chance(70);
        r->mDeletedByTool = rng.Chance(30);
        r->mValueToFloor = float(rng.Below(400));
    }

private:
    difftest::Context &mCtx;
    alignas(8) uint8_t mBytes[sizeof(Undoable)];
};

// A member of the record: `body(rng, call, record)`; `call` takes the record first.
template <class Ours, class Body>
void CompareRecord(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    RecordServices services;
    Compare(ctx, rva, ours, outcomes, kTrials, [&](Rng &rng, auto call) {
        services.Reset(rng);
        Record record(ctx);
        record.Fill(rng);
        body(rng, call, record.Get());
        LogFields(record.Get(), true);
    });
}
// One without a record.
template <class Ours, class Body>
void CompareHelper(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    RecordServices services;
    Compare(ctx, rva, ours, outcomes, kTrials, [&](Rng &rng, auto call) {
        services.Reset(rng);
        body(rng, call);
    });
}

void Forward(Rng &, auto call, Undoable *record) { call(record); }

} // namespace

// ==== the record ====

DIFF_TEST(UndoObject_Constructor, 0x6b59aa)
{
    CompareSides(ctx, 1, 4, [&](Rng &) {
        Record record(ctx);
        LogFields(record.Get(), false);
    });
}
DIFF_TEST(UndoObject_Create, 0x6b5c93)
{
    // The factory's block goes back through the deleting destructor in its table.
    const auto create = ctx.Original<Undoable *(__cdecl *)()>(0x6b5c93);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        Undoable *const record = gSide ? Undoable::Create() : create();
        LogFields(record, false);
        void **const table = TableOf(record);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[18])(record, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(UndoObject_ClassId, 0x6b5cc8)
{
    ++ctx.cases;
    if (ctx.Original<uint32_t(__cdecl *)()>(0x6b5cc8)() != Undoable::ClassId()) ctx.Fail("another id");
}
DIFF_TEST(UndoObject_Destructor, 0x6b5a25)
{
    RecordServices services;
    CompareSides(ctx, 50, 300, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            Record record(ctx);
            record.Fill(rng);
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(UndoObject_DeletingDestructor, 0x6b5a89)
{
    RecordServices services;
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x6b59aa);
    const auto destroy = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x6b5a89);
    CompareSides(ctx, 20, 300, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        void *const block = ::operator new(sizeof(Undoable));
        auto *const record = static_cast<Undoable *>(block);
        if (gSide) Adapters::Construct(record, nullptr);
        else construct(block);
        if (rng.Chance(80)) record->mObject = AnyObject(rng);
        if (rng.Chance(80)) record->mContainer = AnyObject(rng);
        // Bit 0 alone says whether the block goes.
        const uint32_t flags = rng.Below(4);
        void *const result = gSide ? Adapters::DeletingDestructor(record, nullptr, flags) : destroy(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            const auto side = gSide ? vtpair::Side::Ours : vtpair::Side::Original;
            Log("base tables %d %d", vtpair::IsTableOf(vtpair::WordAt(block, 0), side, cTSUserToolUndoable::kVTable),
                vtpair::IsTableOf(vtpair::WordAt(block, 4), side, cTSUserToolUndoable::kMsgVTable));
            ::operator delete(block, sizeof(Undoable));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(UndoObject_Slots, 0x6b5aab)
{
    RecordServices services;
    CompareSides(ctx, 500, 4 * kTrials, [&](Rng &rng) {
        services.Reset(rng);
        Record record(ctx);
        record.Fill(rng);
        // Slots 21 and 22 are one function in the game, two here.
        static constexpr int kSlots[] = {4, 20, 21, 22, 23, 10};
        const int slot = rng.Pick(kSlots);
        record->mFlag = rng.Chance(50);
        void **const table = TableOf(record.Get());
        if (slot == 4) {
            reinterpret_cast<void(__thiscall *)(void *)>(table[slot])(record.Get());
        } else if (slot == 10) {
            Log("flag %d", reinterpret_cast<bool(__thiscall *)(void *)>(table[slot])(record.Get()));
        } else {
            Log("slot %d: %u", slot, reinterpret_cast<uint32_t(__thiscall *)(void *)>(table[slot])(record.Get()));
        }
        LogFields(record.Get(), true);
    });
}
DIFF_TEST(UndoObject_Shutdown, 0x6b643a) { CompareRecord(ctx, 0x6b643a, &Adapters::Shutdown, 50, [](Rng &, auto call, Undoable *r) { call(r, nullptr); }); }
DIFF_TEST(UndoObject_DoSelf, 0x6b5aab)
{
    CompareRecord(ctx, 0x6b5aab, &Adapters::DoSelf, 200, [](Rng &rng, auto call, Undoable *r) {
        if (rng.Chance(10)) r->mObject = nullptr;
        Log("answer %u", call(r, nullptr));
    });
}
DIFF_TEST(UndoObject_UndoSelf, 0x6b611e)
{
    CompareRecord(ctx, 0x6b611e, &Adapters::UndoSelf, 200, [](Rng &, auto call, Undoable *r) { Log("answer %u", call(r, nullptr)); });
}
DIFF_TEST(UndoObject_CommitSelf, 0x6b6168)
{
    CompareRecord(ctx, 0x6b6168, &Adapters::CommitSelf, 200, [](Rng &, auto call, Undoable *r) { Log("answer %u", call(r, nullptr)); });
}
DIFF_TEST(UndoObject_DoMessage, 0x6b5b9c)
{
    CompareRecord(ctx, 0x6b5b9c, &Adapters::DoMessage, 20, [](Rng &rng, auto call, Undoable *r) {
        static Table refuses;
        refuses.On(0, [](Plain *, void *, uint32_t iid, void **) -> bool {
            Log("message asked for %#x", iid);
            return false;
        });
        Plain refusing;
        refusing.vt = refuses.Slots();
        cRZMessage2Standard message;
        message.AddRef();
        message.AddRef();
        message.SetType(rng.Chance(85) ? 0x82 : 0x83);
        const FakeObject *const about =
            r->mObject && rng.Chance(75) ? static_cast<FakeObject *>(r->mObject.Get()) : AnyObject(rng);
        message.SetData1(uint32_t(about->id) | (rng.Chance(15) ? 0x10000u : 0u));
        void *const what = rng.Chance(5) ? nullptr : rng.Chance(5) ? static_cast<void *>(&refusing) : &message;
        cIGZMessageTarget2 *const face = r;
        // Through the adapter or the record's own table.
        if (rng.Chance(50)) {
            Log("answer %d", call(face, nullptr, what));
        } else {
            void **const table = TableOf(face);
            Log("answer %d", reinterpret_cast<bool(__thiscall *)(void *, void *)>(table[3])(face, what));
        }
        Log("message count %u", message.Release());
    });
}

// ==== for the tools ====

DIFF_TEST(UndoObject_CreateObject, 0x6b66e3)
{
    CompareRecord(ctx, 0x6b66e3, &Undoable::CreateObject, 200, [](Rng &rng, auto call, Undoable *r) {
        Log("answer %d", call(r, rng.Chance(85) ? kFirstMasterGuid + rng.Below(kObjects) : kUnknownGuid));
    });
}
DIFF_TEST(UndoObject_MakeObject, 0x6b6710)
{
    CompareRecord(ctx, 0x6b6710, &Undoable::MakeObject, 200, [](Rng &rng, auto call, Undoable *r) {
        Log("answer %d", call(r, rng.Chance(85) ? kFirstMasterGuid + rng.Below(kObjects) : kUnknownGuid));
    });
}
DIFF_TEST(UndoObject_PickUpObject, 0x6b6878)
{
    CompareRecord(ctx, 0x6b6878, &Undoable::PickUpObject, 200,
                  [](Rng &rng, auto call, Undoable *r) { Log("answer %d", call(r, AnyObjectOrNull(rng))); });
}
DIFF_TEST(UndoObject_DeleteObject, 0x6b6909)
{
    CompareRecord(ctx, 0x6b6909, &Undoable::DeleteObject, 200,
                  [](Rng &, auto call, Undoable *r) { Log("answer %d", call(r)); });
}
DIFF_TEST(UndoObject_PlaceInSlot, 0x6b68ed)
{
    CompareRecord(ctx, 0x6b68ed, &Undoable::PlaceInSlot, 50, [](Rng &rng, auto call, Undoable *r) {
        FakeObject *const container = AnyObjectOrNull(rng);
        Log("answer %d", call(r, container, int16_t(int32_t(rng.Below(6)) - 2)));
    });
}
DIFF_TEST(UndoObject_PutInSlot, 0x6b6040)
{
    CompareRecord(ctx, 0x6b6040, &Undoable::PutInSlot, 50, [](Rng &rng, auto call, Undoable *r) {
        FakeObject *const container = AnyObjectOrNull(rng);
        call(r, container, int16_t(int32_t(rng.Below(6)) - 2));
    });
}
DIFF_TEST(UndoObject_PlaceAt, 0x6b6981)
{
    CompareRecord(ctx, 0x6b6981, &Undoable::PlaceAt, 50, [](Rng &rng, auto call, Undoable *r) {
        const GroundCursorPos at{rng.Quarter(0, 80), rng.Quarter(0, 80), int32_t(rng.Below(3))};
        Log("answer %d", call(r, &at, rng.Quarter(0, 40)));
    });
}
DIFF_TEST(UndoObject_PutAt, 0x6b61e9)
{
    CompareRecord(ctx, 0x6b61e9, &Undoable::PutAt, 50, [](Rng &rng, auto call, Undoable *r) {
        const GroundCursorPos at{rng.Quarter(0, 80), rng.Quarter(0, 80), int32_t(rng.Below(3))};
        call(r, &at, rng.Quarter(0, 40));
    });
}
DIFF_TEST(UndoObject_GetPosition, 0x6b6028)
{
    CompareRecord(ctx, 0x6b6028, &Undoable::GetPosition, 50, [](Rng &, auto call, Undoable *r) {
        const GroundCursorPos at = call(r);
        Log("at %s", Words(&at, 3).c_str());
    });
}
DIFF_TEST(UndoObject_DestroyObject, 0x6b5e91)
{
    CompareRecord(ctx, 0x6b5e91, &Undoable::DestroyObject, 20, [](Rng &rng, auto call, Undoable *r) {
        W().noObjectTable = rng.Chance(20);
        call(r);
    });
}

// ==== the steps ====

DIFF_TEST(UndoObject_Reverse, 0x6b6481)
{
    CompareRecord(ctx, 0x6b6481, &Undoable::Reverse, 500,
                  [](Rng &rng, auto call, Undoable *r) { call(r, rng.Chance(40)); });
}
DIFF_TEST(UndoObject_RememberPlace, 0x6b6097)
{
    CompareRecord(ctx, 0x6b6097, &Undoable::RememberPlace, 50, [](Rng &rng, auto call, Undoable *r) { call(r, AnyObject(rng)); });
}
DIFF_TEST(UndoObject_TakeFlagBit, 0x6b6450)
{
    CompareRecord(ctx, 0x6b6450, &Undoable::TakeFlagBit, 50, [](Rng &rng, auto call, Undoable *r) { Forward(rng, call, r); });
}
DIFF_TEST(UndoObject_RestoreFlagBit, 0x6b61bd)
{
    CompareRecord(ctx, 0x6b61bd, &Undoable::RestoreFlagBit, 50, [](Rng &rng, auto call, Undoable *r) { Forward(rng, call, r); });
}
DIFF_TEST(UndoObject_PostModelChanged, 0x6b69a5)
{
    CompareRecord(ctx, 0x6b69a5, &Undoable::PostModelChanged, 20, [](Rng &rng, auto call, Undoable *r) { Forward(rng, call, r); });
}
DIFF_TEST(UndoObject_PostSupportChange, 0x6b6dc7)
{
    CompareRecord(ctx, 0x6b6dc7, &Undoable::PostSupportChange, 100,
                  [](Rng &rng, auto call, Undoable *r) { call(r, rng.Chance(50)); });
}
DIFF_TEST(UndoObject_PostSupportChangeAt, 0x6b6ea0)
{
    CompareRecord(ctx, 0x6b6ea0, &Undoable::PostSupportChangeAt, 100, [](Rng &rng, auto call, Undoable *r) {
        r->mObject = AnyObject(rng);
        const WorldPoint at{rng.Quarter(-4, 80), rng.Quarter(-4, 80), int32_t(rng.Below(5)) - 1};
        call(r, &at, rng.Chance(50));
    });
}
DIFF_TEST(UndoObject_SetStateFlag1, 0x6b5dbb)
{
    CompareHelper(ctx, 0x6b5dbb, &Undoable::SetStateFlag1, 50,
                  [](Rng &rng, auto call) { call(AnyObjectOrNull(rng), rng.Chance(50)); });
}
DIFF_TEST(UndoObject_TakeOffLot, 0x6b613b)
{
    CompareHelper(ctx, 0x6b613b, &Undoable::TakeOffLot, 50, [](Rng &rng, auto call) { call(AnyObjectOrNull(rng)); });
}

// ==== the steps that need no record ====

DIFF_TEST(UndoObject_AnnounceRugAdded, 0x6b634d)
{
    CompareHelper(ctx, 0x6b634d, &objectundo::AnnounceRugAdded, 10, [](Rng &rng, auto call) { call(AnyObjectOrNull(rng)); });
}
DIFF_TEST(UndoObject_AnnounceRugRemoved, 0x6b5cce)
{
    CompareHelper(ctx, 0x6b5cce, &objectundo::AnnounceRugRemoved, 10, [](Rng &rng, auto call) { call(AnyObjectOrNull(rng)); });
}
DIFF_TEST(UndoObject_MarkForSale, 0x6b622d)
{
    CompareHelper(ctx, 0x6b622d, &objectundo::MarkForSale, 100, [](Rng &rng, auto call) { call(AnyObject(rng)); });
}
DIFF_TEST(UndoObject_UpdateElevatorLinks, 0x6b6abc)
{
    CompareHelper(ctx, 0x6b6abc, &objectundo::UpdateElevatorLinks, 300, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObjectOrNull(rng);
        if (object && rng.Chance(80)) object->attribute[0x3b] = 0x76, object->multiTile = true;
        call(object, 1 + rng.Below(3));
    });
}
DIFF_TEST(UndoObject_SetElevatorLinks, 0x6b5fab)
{
    CompareHelper(ctx, 0x6b5fab, &objectundo::SetElevatorLinks, 100, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        const int32_t below = int32_t(rng.Below(0x9000)) - 1;
        call(object, below, int32_t(rng.Below(0x9000)) - 1);
    });
}
DIFF_TEST(UndoObject_FindElevatorNeighbours, 0x6b5c3f)
{
    CompareHelper(ctx, 0x6b5c3f, &objectundo::FindElevatorNeighbours, 50, [](Rng &rng, auto call) {
        const Tile tile{int32_t(rng.Below(20)), int32_t(rng.Below(20)), int32_t(rng.Below(3))};
        int16_t above[2] = {0x5a5a, 0x5a5a}, below[2] = {0x5a5a, 0x5a5a};
        call(&tile, &above[0], &below[0], reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb));
        Log("above %d %#x below %d %#x", above[0], above[1], below[0], below[1]);
    });
}
DIFF_TEST(UndoObject_ElevatorOnTile, 0x6b5ecf)
{
    CompareHelper(ctx, 0x6b5ecf, &objectundo::ElevatorOnTile, kObjects / 2, [](Rng &rng, auto call) {
        const Tile tile{int32_t(rng.Below(20)), int32_t(rng.Below(20)), int32_t(rng.Below(3))};
        Log("answer %d", call(&tile, reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb)));
    });
}
DIFF_TEST(UndoObject_ModelInterface, 0x6b5920)
{
    // The answer is a counted reference returned through a hidden first argument.
    using Fn = void **(__cdecl *)(void **out, void *model, uint32_t iid, void *unused);
    CompareHelper(ctx, 0x6b5920, reinterpret_cast<Fn>(&objectundo::ModelInterface), 10, [](Rng &rng, auto call) {
        void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
        Log("returns out %d", call(&out, &W().model[rng.Below(kObjects)], 1u + rng.Below(5), nullptr) == &out);
        Log("found %s", Name(out).c_str()); // its count is the caller's: Finish() names it
    });
}

// ==== what they are built on ====

DIFF_TEST(UndoObject_SupportChangedConstructor, 0x6b5965)
{
    using nTSWorld::cSupportChanged;
    using Fn = cSupportChanged *(__fastcall *)(void *, void *, bool, int32_t, const Tile *, int32_t);
    const Fn ours = [](void *memory, void *, bool added, int32_t supporter, const Tile *tile, int32_t objectId) {
        return ::new (memory) cSupportChanged(added, supporter, tile, objectId);
    };
    Compare(ctx, 0x6b5965, ours, 50, 200, [](Rng &rng, auto call) {
        alignas(8) uint8_t block[sizeof(cSupportChanged)];
        std::memset(block, 0xcd, sizeof(block));
        const Tile tile{int32_t(rng.Below(50)), int32_t(rng.Below(50)), int32_t(rng.Below(5)), int8_t(rng.Below(16)),
                        {0xa1, 0xa2, 0xa3}};
        const bool added = rng.Chance(50);
        const auto *const made = call(block, nullptr, added, 1 + int32_t(rng.Below(2)), &tile, int32_t(rng.Below(300)) - 1);
        Log("returns the block %d, table %d, count %u", static_cast<const void *>(made) == block,
            vtpair::IsTable(vtpair::WordAt(block), 0xdd36d4), vtpair::WordAt(block, 4));
        Log("%d %d %s segments %#x object %d", made->mAdded, made->mSupporter, Words(&made->mX, 3).c_str(), made->mSegments,
            made->mObjectId);
    });
}
DIFF_TEST(UndoObject_ListenFor, 0x78f0f9)
{
    CompareRecord(ctx, 0x78f0f9, &cTSUserToolUndoableAdapters::ListenFor, 20, [](Rng &rng, auto call, Undoable *r) {
        for (uint32_t n = rng.Below(4); n; --n) call(r, nullptr, 0x80 + rng.Below(5));
    });
}
DIFF_TEST(UndoObject_HasTileCorners, 0x7dfdd0)
{
    CompareHelper(ctx, 0x7dfdd0, &worldobjects::HasTileCorners, 2, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObject(rng);
        Log("answer %d", call(object));
    });
}

DIFF_TEST(UndoObject_IsCareerReward, 0x777f30)
{
    CompareHelper(ctx, 0x777f30, static_cast<bool(__cdecl *)(cITSObject *)>(&IsCareerReward), 2, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObjectOrNull(rng);
        if (object && rng.Chance(10)) object->info->linked = nullptr;
        if (object && rng.Chance(10)) object->info = nullptr;
        Log("answer %d", call(reinterpret_cast<cITSObject *>(object)));
    });
}
DIFF_TEST(UndoObject_SpendAspirationPoints, 0x778195)
{
    CompareHelper(ctx, 0x778195, &SpendAspirationPoints, 20,
                  [](Rng &rng, auto call) { Log("answer %d", call(reinterpret_cast<cITSObject *>(AnyObjectOrNull(rng)))); });
}
DIFF_TEST(UndoObject_RefundAspirationPoints, 0x778227)
{
    CompareHelper(ctx, 0x778227, &RefundAspirationPoints, 20,
                  [](Rng &rng, auto call) { Log("answer %d", call(reinterpret_cast<cITSObject *>(AnyObjectOrNull(rng)))); });
}
DIFF_TEST(UndoObject_MoveCareerRewardTokenOfSelector, 0x7782e6)
{
    using Fn = bool(__cdecl *)(cITSObjectSelector *, bool);
    CompareHelper(ctx, 0x7782e6, static_cast<Fn>(&MoveCareerRewardToken), 30, [](Rng &rng, auto call) {
        auto *const master = rng.Chance(90) ? &W().master[rng.Below(kObjects)] : nullptr;
        Log("answer %d", call(reinterpret_cast<cITSObjectSelector *>(master), rng.Chance(50)));
    });
}
DIFF_TEST(UndoObject_MoveCareerRewardTokenOfObject, 0x7782bb)
{
    using Fn = bool(__cdecl *)(cITSObject *, bool);
    CompareHelper(ctx, 0x7782bb, static_cast<Fn>(&MoveCareerRewardToken), 30, [](Rng &rng, auto call) {
        FakeObject *const object = AnyObjectOrNull(rng);
        if (object && rng.Chance(10)) object->info->linked = nullptr;
        if (object && rng.Chance(10)) object->info = nullptr;
        Log("answer %d", call(reinterpret_cast<cITSObject *>(object), rng.Chance(50)));
    });
}

DIFF_TEST(UndoObject_WholesaleFactor, 0x54c810)
{
    CompareHelper(ctx, 0x54c810, &WholesaleFactor, 30, [](Rng &, auto call) { Log("%08x", Bits(call())); });
}
DIFF_TEST(UndoObject_WholesalePrice, 0x54c8f0)
{
    CompareHelper(ctx, 0x54c8f0, &WholesalePrice, 200, [](Rng &rng, auto call) {
        for (int i = 0; i < 20; ++i) {
            const int32_t price = int32_t(rng.Below(i < 10 ? 60 : 4000000)) - 8;
            Log("%d is %d", price, call(price));
        }
    });
}
DIFF_TEST(UndoObject_PriceForLotBusiness, 0x54ccb0)
{
    CompareHelper(ctx, 0x54ccb0, &PriceForLotBusiness, 200, [](Rng &rng, auto call) {
        for (int i = 0; i < 20; ++i) {
            const int32_t price = int32_t(rng.Below(i < 10 ? 60 : 1500000)) - 8;
            Log("%d is %d", price, call(price));
        }
    });
}
