// Differential tests for the object tool's record of modular stairs (src/ts/cTSUserToolUndoableModularStairs.h, vtables
// 0xdec23c +0 and 0xdec2b4 +4).
//
// Every record, the stairs' and those of their objects, is built by its own side's constructor and taken down by its own
// side's destructor; StairsUndo_Slots calls the slots through its tables. The steps call each other and the objects'
// records for real on each side. The world: tests/user_tool_object_fx.h and tests/user_tool_record_fx.h.
//
// Narrowings (docs/verification.md): the pointers these follow without a check are set.
// 0x6bd7ec narrowed: every step has an object, 0x6bd860, 0x6bd88e and 0x6bd8af call through it unchecked.
// 0x6bdbf8 narrowed: every step has an object, 0x6bdc3e calls through it unchecked.
// 0x6bd9e2 and 0x6bd6c4 narrowed: the object table is there, 0x6bda56 and 0x6bd6e3 call through it unchecked.
// 0x6bd99d narrowed: the answer is compared as a 16-bit word. 0x6bd9cf hands on what the object's getter left in the upper
//   half of the register; the one caller reads the lower half (0x6bdaef).
#include "user_tool_record_fx.h"

#include "ts/cTSUserToolUndoableModularStairs.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

using namespace recordfx;

namespace {

using Stairs = cTSUserToolUndoableModularStairs;
using Adapters = cTSUserToolUndoableModularStairsAdapters;
using ObjectRecord = cTSUserToolUndoableObject;
using ObjectRecordRef = cRZAutoRefCount<ObjectRecord>;

constexpr uint32_t kTrials = 2000;

template <size_t FaceOffset> const void *OwnVTable()
{
    static const Stairs probe;
    const void *table;
    std::memcpy(&table, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {
    {"cTSUserToolUndoableModularStairs", Stairs::kVTable, &OwnVTable<0>},
    {"cTSUserToolUndoableModularStairs+4", Stairs::kMessageVTable, &OwnVTable<4>},
};
REGISTER_VT_PAIRS(kPairs);

FakeObject *AnyObject(Rng &rng) { return &W().object[rng.Below(kObjects)]; }
void **TableOf(void *face) { return static_cast<void **>(*static_cast<void **>(face)); }

// ---- what the stairs ask for besides the records' world ----

struct Shop {
    Plain catalog;
    // A build tool in the catalogue: its table, the table of its virtual bases, and its product face.
    struct Tool {
        void **vt;
        const int32_t *bases;
        Plain product;
    } railing;
    bool closed, soldOut;
    int32_t price;
} gShop;

struct ShopTables {
    Table globals = T().globals, catalog, product;
    ShopTables()
    {
        globals.On(16, [](Plain *, void *) -> void * { return gShop.closed ? nullptr : &gShop.catalog; });
        catalog.On(77, [](Plain *, void *, uint32_t key) -> void * {
            if (key != 0x2c7bf690) Die("user tool", std::to_string(key).c_str());
            return gShop.soldOut ? nullptr : &gShop.railing;
        });
        product.On(20, [](Plain *, void *) -> int32_t { return gShop.price; });
    }
};

struct StairsServices {
    RecordServices records;

    void Reset(Rng &rng)
    {
        records.Reset(rng);
        static ShopTables tables;
        W().globals.vt = tables.globals.Slots();
        MakeRealObjectRecords();
        Place(gShop.catalog, tables.catalog, "catalog");
        Place(gShop.railing.product, tables.product, "railing");
        // The product face is the second of the virtual bases (ts/cITSProduct.h).
        static const int32_t bases[] = {-4, 0x7000, int32_t(offsetof(Shop::Tool, product)) - 4, 0x7000};
        gShop.railing.vt = nullptr;
        gShop.railing.bases = bases;
        gShop.closed = rng.Chance(8);
        gShop.soldOut = rng.Chance(8);
        gShop.price = int32_t(rng.Below(200));
    }
};

// ---- the record under test ----

void LogObjects(const char *what, const Stairs::ObjectRecords &records)
{
    for (const ObjectRecordRef &record : records) {
        Log("%s: %s count %u mode %u cost %08x was at %s facing %d height %08x", what, Name(record->mObject.Get()).c_str(),
            record->mRefCount, record->mMode, Bits(record->mValueToFloor), Words(&record->mPosition, 3).c_str(),
            record->mFacing, Bits(record->mHeight));
    }
}
// Every field, and whose tables the record has.
void LogFields(const Stairs *record)
{
    const auto side = gSide ? vtpair::Side::Ours : vtpair::Side::Original;
    Log("tables %d %d", vtpair::IsTableOf(vtpair::WordAt(record, 0), side, Stairs::kVTable),
        vtpair::IsTableOf(vtpair::WordAt(record, 4), side, Stairs::kMessageVTable));
    Log("base %u %d %u %s %d %zu %zu %zu %08x %u %u", record->mRefCount, record->mListenForMessages, record->mState,
        Name(record->mWorldDB).c_str(), record->mFlag, record->mPreChildren.size(), record->mPostChildren.size(),
        record->mMidChildren.size(), Bits(record->mValueToFloor), record->mActionType, record->mSubType);
    for (const auto &child : record->mPreChildren) {
        Log("child of %s", Name(static_cast<ObjectRecord *>(child.Get())->mObject.Get()).c_str());
    }
    Log("mode %u, %zu steps, %zu others", record->mMode, record->mStepRecords.size(), record->mOtherRecords.size());
    LogObjects("step", record->mStepRecords);
    LogObjects("other", record->mOtherRecords);
}

// A record of the current side's.
class Record {
public:
    explicit Record(difftest::Context &ctx) : mCtx(ctx)
    {
        std::memset(mBytes, 0xcd, sizeof(mBytes));
        void *const made = gSide ? Adapters::Construct(Get(), nullptr)
                                 : ctx.Original<void *(__thiscall *)(void *)>(0x6bd4a0)(mBytes);
        if (made != mBytes) Log("the constructor returned another block");
    }
    ~Record()
    {
        if (gSide) {
            Adapters::Destruct(Get(), nullptr);
        } else {
            mCtx.Original<void(__thiscall *)(void *)>(0x6bd4d6)(mBytes);
        }
    }
    Record(const Record &) = delete;
    Record &operator=(const Record &) = delete;

    Stairs *Get() { return reinterpret_cast<Stairs *>(mBytes); }
    Stairs *operator->() { return Get(); }

    // A record in use: up to four steps and up to two other objects, children of it as AddObject makes them.
    void Fill(Rng &rng, bool everyObject = true)
    {
        Stairs *const r = Get();
        r->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
        r->mMode = rng.Below(4);
        FillObjects(rng, r->mStepRecords, rng.Below(5), everyObject);
        FillObjects(rng, r->mOtherRecords, rng.Below(3), everyObject);
    }

private:
    void FillObjects(Rng &rng, Stairs::ObjectRecords &records, uint32_t count, bool everyObject)
    {
        for (; count; --count) {
            const ObjectRecordRef record(NewObjectRecord());
            record->mWorldDB = Get()->mWorldDB;
            if (everyObject || rng.Chance(75)) record->mObject = AnyObject(rng);
            records.push_back(record);
            Get()->mPreChildren.push_back(cRZAutoRefCount<cITSUserToolUndoable>(record.Get()));
        }
    }

    difftest::Context &mCtx;
    alignas(8) uint8_t mBytes[sizeof(Stairs)];
};

// A member of the record: `body(rng, call, record)`; `call` takes the record first.
template <class Ours, class Body>
void CompareStairs(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, bool everyObject, Body body)
{
    StairsServices services;
    Compare(ctx, rva, ours, outcomes, kTrials, [&](Rng &rng, auto call) {
        services.Reset(rng);
        Record record(ctx);
        record.Fill(rng, everyObject);
        body(rng, call, record.Get());
        LogFields(record.Get());
    });
}

} // namespace

DIFF_TEST(StairsUndo_Constructor, 0x6bd4a0)
{
    CompareSides(ctx, 1, 4, [&](Rng &) {
        Record record(ctx);
        LogFields(record.Get());
    });
}
DIFF_TEST(StairsUndo_Create, 0x6bd7b4)
{
    // The factory's block goes back through the deleting destructor in its table.
    const auto create = ctx.Original<Stairs *(__cdecl *)()>(0x6bd7b4);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        Stairs *const record = gSide ? Stairs::Create() : create();
        LogFields(record);
        void **const table = TableOf(record);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[18])(record, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(StairsUndo_ClassId, 0x6bd7e6)
{
    ++ctx.cases;
    if (ctx.Original<uint32_t(__cdecl *)()>(0x6bd7e6)() != Stairs::ClassId()) ctx.Fail("another id");
}
DIFF_TEST(StairsUndo_Destructor, 0x6bd4d6)
{
    StairsServices services;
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
DIFF_TEST(StairsUndo_DeletingDestructor, 0x6bd4fe)
{
    StairsServices services;
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x6bd4a0);
    const auto destroy = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x6bd4fe);
    CompareSides(ctx, 4, 300, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        void *const block = ::operator new(sizeof(Stairs));
        auto *const record = static_cast<Stairs *>(block);
        if (gSide) Adapters::Construct(record, nullptr);
        else construct(block);
        // Bit 0 alone says whether the block goes.
        const uint32_t flags = rng.Below(4);
        void *const result = gSide ? Adapters::DeletingDestructor(record, nullptr, flags) : destroy(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            const auto side = gSide ? vtpair::Side::Ours : vtpair::Side::Original;
            Log("base tables %d %d", vtpair::IsTableOf(vtpair::WordAt(block, 0), side, cTSUserToolUndoable::kVTable),
                vtpair::IsTableOf(vtpair::WordAt(block, 4), side, cTSUserToolUndoable::kMsgVTable));
            ::operator delete(block, sizeof(Stairs));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(StairsUndo_Slots, 0x6bd6a4)
{
    StairsServices services;
    CompareSides(ctx, 500, 4 * kTrials, [&](Rng &rng) {
        services.Reset(rng);
        Record record(ctx);
        record.Fill(rng);
        // Slots 21 and 22 are one function in the game, two here. 10 and 28 are folded with other classes' getters.
        static constexpr int kSlots[] = {20, 21, 22, 23, 26, 27, 28, 10};
        const int slot = rng.Pick(kSlots);
        record->mFlag = rng.Chance(50);
        void **const table = TableOf(record.Get());
        if (slot == 10) {
            Log("flag %d", reinterpret_cast<bool(__thiscall *)(void *)>(table[slot])(record.Get()));
        } else if (slot == 26) {
            const uint32_t group = rng.Chance(85) ? kGroupIndex : 3;
            reinterpret_cast<void(__thiscall *)(void *, uint32_t)>(table[slot])(record.Get(), group);
        } else if (slot == 27) {
            void *const object = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[slot])(record.Get(), rng.Below(6));
            Log("slot 27: %s", Name(object).c_str());
        } else {
            Log("slot %d: %u", slot, reinterpret_cast<uint32_t(__thiscall *)(void *)>(table[slot])(record.Get()));
        }
        LogFields(record.Get());
    });
}

// ==== the steps of Do, Undo and Redo ====

DIFF_TEST(StairsUndo_DoSelf, 0x6bd6a4)
{
    CompareStairs(ctx, 0x6bd6a4, &Adapters::DoSelf, 200, true,
                  [](Rng &, auto call, Stairs *r) { Log("answer %u", call(r, nullptr)); });
}
DIFF_TEST(StairsUndo_UndoSelf, 0x6bd9da)
{
    CompareStairs(ctx, 0x6bd9da, &Adapters::UndoSelf, 200, true,
                  [](Rng &, auto call, Stairs *r) { Log("answer %u", call(r, nullptr)); });
}
DIFF_TEST(StairsUndo_CommitSelf, 0x6bdbb4)
{
    CompareStairs(ctx, 0x6bdbb4, &Adapters::CommitSelf, 20, true,
                  [](Rng &, auto call, Stairs *r) { Log("answer %u", call(r, nullptr)); });
}
DIFF_TEST(StairsUndo_Reverse, 0x6bdbcf)
{
    CompareStairs(ctx, 0x6bdbcf, &Stairs::Reverse, 200, true, [](Rng &, auto call, Stairs *r) { call(r); });
}
DIFF_TEST(StairsUndo_LinkNeighbours, 0x6bd7ec)
{
    CompareStairs(ctx, 0x6bd7ec, &Stairs::LinkNeighbours, 200, true, [](Rng &rng, auto call, Stairs *r) {
        // A tracker the object forwards to, but does not have.
        for (const ObjectRecordRef &step : r->mStepRecords) {
            static_cast<FakeObject *>(step->mObject.Get())->trackerMissing = rng.Chance(20);
        }
        call(r);
    });
}
DIFF_TEST(StairsUndo_GroupObjects, 0x6bd6c4)
{
    CompareStairs(ctx, 0x6bd6c4, &Stairs::GroupObjects, 200, false, [](Rng &, auto call, Stairs *r) { call(r); });
}
DIFF_TEST(StairsUndo_UpdateRoutingObstacles, 0x6bdbf8)
{
    CompareStairs(ctx, 0x6bdbf8, &Stairs::UpdateRoutingObstacles, 200, true, [](Rng &, auto call, Stairs *r) { call(r); });
}

// ==== for the tools ====

DIFF_TEST(StairsUndo_AddObject, 0x6bd51d)
{
    CompareStairs(ctx, 0x6bd51d, &Adapters::AddObject, 500, true, [](Rng &rng, auto call, Stairs *r) {
        const uint32_t guid = rng.Chance(90) ? kFirstMasterGuid + rng.Below(kObjects) : kUnknownGuid;
        const GroundCursorPos at{rng.Quarter(0, 80), rng.Quarter(0, 80), int32_t(rng.Below(3))};
        int32_t facing = int32_t(rng.Below(8));
        const float height = rng.Quarter(0, 40);
        const auto cost = int32_t(rng.Below(500));
        const bool isStep = rng.Chance(60), hasAttributeD = rng.Chance(50);
        Log("answer %d", call(r, nullptr, guid, &at, &facing, height, cost, isStep, hasAttributeD, rng.Below(0x10000)));
        Log("facing %d", facing);
    });
}
DIFF_TEST(StairsUndo_TakeGroup, 0x6bd9e2)
{
    CompareStairs(ctx, 0x6bd9e2, &Adapters::TakeGroup, 500, true, [](Rng &rng, auto call, Stairs *r) {
        for (FakeObject &object : W().object) {
            object.arguments[0] = int32_t(rng.Below(6));
            object.agrees = rng.Chance(80);
        }
        call(r, nullptr, rng.Chance(90) ? kGroupIndex : rng.Chance(50) ? Stairs::kNoGroup : 3u);
    });
}
DIFF_TEST(StairsUndo_GetObjectAt, 0x6bd971)
{
    CompareStairs(ctx, 0x6bd971, &Adapters::GetObjectAt, 200, false,
                  [](Rng &rng, auto call, Stairs *r) { Log("%s", Name(call(r, nullptr, rng.Below(6))).c_str()); });
}
DIFF_TEST(StairsUndo_RailingsOf, 0x6bd99d)
{
    StairsServices services;
    Compare(ctx, 0x6bd99d, &stairsundo::RailingsOf, 50, kTrials, [&](Rng &rng, auto call) {
        services.Reset(rng);
        Log("answer %d", int16_t(call(rng.Chance(90) ? AnyObject(rng) : nullptr)));
    });
}
