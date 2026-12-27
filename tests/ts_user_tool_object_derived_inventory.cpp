// Differential tests for the inventory's object tool (src/ts/cTSUserToolInventoryObject.h, vtable 0xde8580), in the object
// tool's world (tests/user_tool_object_fx.h). The object tool's own slots, which these go on to, are stood in on both sides
// (tests/ts_user_tool_object.cpp tests them).
//
// Narrowings (docs/verification.md):
// 0x67beaf narrowed: the record in hand is there, 0x67befe calls through it unchecked.
#include "user_tool_object_derived_fx.h"

#include "ifaces/cIGZVariantStub.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cTSUserToolInventoryObject.h"

#include <cstdint>
#include <cstring>

using namespace derivedfx;

#pragma comment(linker, "/alternatename:_InventoryToolTable=??_7cTSUserToolInventoryObject@@6B@")
#pragma comment(linker, "/alternatename:_InventoryBaseTable=??_7cTSUserToolObject@@6B@")
extern "C" void *const InventoryToolTable[], *const InventoryBaseTable[];

namespace {

using InventoryTool = cTSUserToolInventoryObject;
using Base = cTSUserToolObject;

constexpr uint32_t kTrials = 2000;
constexpr uint32_t kPutAwayCommand = 0x918c559d;

const void *OwnTable() { return InventoryToolTable; }
const vtpair::Entry kPairs[] = {{"cTSUserToolInventoryObject", InventoryTool::kVTable, &OwnTable}};
REGISTER_VT_PAIRS(kPairs);

struct Answers {
    bool starts;
    uint32_t handled;
    uint32_t id; // the variant's
};
Answers gAnswers;

class Variant final : public ifaces::cIGZVariantStub<Variant> {
public:
    TOOLFX_UNASKED
    uint32_t *AsUint32Ref() override { return &gAnswers.id; }
};

struct Stand {
    static uint32_t __fastcall Init(void *, void *, uint32_t word)
    {
        Log("base init %u", word);
        return fuzz::DirtyBool(gAnswers.starts);
    }
    static uint32_t __fastcall Slot10(void *, void *, cIGZMessage2Standard *message, uint32_t handled)
    {
        Log("base message %#x %u", message->GetType(), handled & 0xff);
        return gAnswers.handled;
    }
    static uint32_t __fastcall TakeObject(FakeUndoable *record, void *, void *object)
    {
        Log("%s takes %s", Name(record).c_str(), Name(object).c_str());
        return fuzz::DirtyBool(true);
    }
};
struct Services {
    shape::StandIn init{0x67bf1d, shape::VirtualMemberCode(&Base::Init, InventoryBaseTable), &Stand::Init};
    shape::StandIn slot10{0x67c356, shape::VirtualMemberCode(&Base::UnidentifiedSlot10, InventoryBaseTable), &Stand::Slot10};
    shape::StandIn take{0x6b6878, &cTSUserToolUndoableObject::PickUpObject, &Stand::TakeObject};
};

void ResetInventory(Rng &rng)
{
    gAnswers.starts = rng.Chance(85);
    gAnswers.handled = rng.Chance(50) ? 0x101 : 0;
    // The id is a 16-bit word.
    gAnswers.id = rng.Chance(85) ? rng.Below(kObjects) : rng.Chance(50) ? 0xffffu : 77u;
    if (rng.Chance(50)) gAnswers.id |= rng.Next() << 16;
    GiveRecords(rng, 70);
    Tool()->mLeftInPlace = rng.Chance(30);
    W().noObjectTable = false;
    static Table record, tool;
    record = T().record;
    record
        .On(16, [](FakeUndoable *self, void *, uint32_t type) -> void { Log("%s is of type %u", Name(self).c_str(), type); })
        .On(17, [](FakeUndoable *self, void *, uint32_t type) -> void { Log("%s is about %#x", Name(self).c_str(), type); });
    for (FakeUndoable &undoable : W().record) SetTable(undoable.bytes, record);
    tool = T().tool;
    tool.On(90, [](void *, void *, void *undoable) -> void { Log("%s has its object", Name(undoable).c_str()); });
    SetTable(W().tool, tool);
}
// Some objects with ids that are negative as signed words.
void GiveHighIds(Rng &rng)
{
    for (FakeObject &object : W().object) {
        if (rng.Chance(20)) object.id = 0x8000 + int(rng.Below(9));
    }
}

template <class R, class... A> ToolCode<InventoryTool, R, A...> Slot(difftest::Context &ctx, int slot, uint32_t rva)
{
    return SlotCode<InventoryTool, R, A...>(ctx, slot, rva, InventoryToolTable);
}

} // namespace

DIFF_TEST(InventoryTool_Create, 0x67b938)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x67b938);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? static_cast<void *>(InventoryTool::Create()) : create();
        auto *const tool = static_cast<InventoryTool *>(made);
        Log("table %d count %u in place %d", HasTable(made, 0, InventoryTool::kVTable), tool->mRefCount, tool->mLeftInPlace);
        for (const uint32_t id : tool->mMessageIds) Log("hears %#x", id);
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        DestructorOf(made)(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(InventoryTool_DeletingDestructor, 0x679cfa)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x67b938);
    if (shape::GameVTable(InventoryTool::kVTable)[16] != GameAddress<void>(0x679cfa)) ctx.Fail("slot 16 is another function");
    CompareSeeded(ctx, 8, 200, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? static_cast<void *>(InventoryTool::Create()) : create();
        auto *const tool = static_cast<InventoryTool *>(block);
        HoldRecord(tool->mUndoable, rng.Chance(75) ? 0 : -1);
        HoldRecord(tool->mStairsUndoable, rng.Chance(75) ? 6 : -1);
        tool->mDisabledObjectIds.resize(rng.Below(4));
        // Bit 0 alone says whether the block goes.
        const uint32_t flags = rng.Below(4);
        const void *const result = DestructorOf(block)(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
            ::operator delete(block, sizeof(InventoryTool));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

DIFF_TEST(InventoryTool_Init, 0x67beaf)
{
    const Services services;
    static Variant variant;
    CompareTool<InventoryTool>(ctx, Slot<bool, void *>(ctx, 4, 0x67beaf), 50, kTrials, &ResetInventory, [](Rng &rng, auto call) {
        void *const object = rng.Chance(90) ? static_cast<ifaces::cIGZVariant *>(&variant) : nullptr;
        Log("starts %d", call(object));
        Log("left in place %d", Tool()->mLeftInPlace);
    });
}
DIFF_TEST(InventoryTool_OnMessage, 0x67c261)
{
    const Services services;
    uint64_t posted = 0;
    CompareTool<InventoryTool>(
        ctx, Slot<uint32_t, cIGZMessage2Standard *, uint32_t>(ctx, 10, 0x67c261), 30, kTrials, &ResetInventory,
        [&](Rng &rng, auto call) {
            GiveHighIds(rng);
            cRZMessage2Standard message;
            message.AddRef();
            message.SetType(rng.Chance(75) ? kPutAwayCommand : kPutAwayCommand + 1);
            // Whether it is handled already is a byte.
            const uint32_t handled = 0x4400u + (rng.Chance(20) ? 1 + rng.Below(2) : 0);
            const bool any = rng.Chance(90);
            const uint32_t answer = call(any ? static_cast<cIGZMessage2Standard *>(&message) : nullptr, handled);
            Log("handled %d", (answer & 0xff) != 0);
            posted += W().posted.size();
        });
    fuzz::RequireOccurred(ctx, "an object was put away", posted, 100);
}
DIFF_TEST(InventoryTool_ClassId, 0x67b9b1)
{
    CompareTool<InventoryTool>(ctx, Slot<uint32_t>(ctx, 15, 0x67b9b1), 1, 4, &ResetInventory,
                               [](Rng &, auto call) { Log("%#x", call()); });
}
DIFF_TEST(InventoryTool_OnObjectCreated, 0x67ef36)
{
    CompareTool<InventoryTool>(ctx, Slot<void, cTSUserToolUndoableObject *>(ctx, 90, 0x67ef36), 50, kTrials, &ResetInventory,
                               [](Rng &rng, auto call) {
                                   GiveHighIds(rng);
                                   call(rng.Chance(90) ? W().record[rng.Below(kRecords)].Object() : nullptr);
                               });
}

// What the object tool asks of it. The game's bodies are folded ones that answer no.
DIFF_TEST(InventoryTool_Answers, 0x67b938)
{
    const auto askFor = [](Rng &rng, auto call) {
        Tool()->mSuppressUndoCost = Tool()->mPlacesMore = Tool()->mPlacingNew = true;
        W().inventoryMode = true;
        Log("%d", call(kFirstMasterGuid + rng.Below(kObjects)));
    };
    const auto ask = [](Rng &, auto call) {
        Tool()->mSuppressUndoCost = Tool()->mPlacesMore = Tool()->mPlacingNew = true;
        Log("%d", call());
    };
    for (const int slot : {51, 82, 84, 85}) {
        CompareTool<InventoryTool>(ctx, Slot<bool>(ctx, slot, 0x147480), 1, 4, &ResetInventory, ask);
    }
    CompareTool<InventoryTool>(ctx, Slot<bool, uint32_t>(ctx, 83, 0x18a7a0), 1, 4, &ResetInventory, askFor);
}
