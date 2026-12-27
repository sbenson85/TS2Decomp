// Differential tests for cTSObject's assorted slots in src/ts/cTSObjectMisc.cpp. Each case builds the same random world
// twice (tests/ts_object_world.h): the object with recording fakes for its own slots, a second object (`other`) with
// the same fakes, the tree sim's CallTree, the cIEdithObject face's QueryComponents, the context's object table, the
// definition, an object-info record, a model with a virtual base, and counted data tables. Return value, recorded calls
// and changed bytes are compared. GetDataTables creates its tables through a stand-in GZCOM on both sides, and
// NotifyDataWord7Changed posts to a recording message server with counted allocations (allocation failure is not
// run).
#include "gz/cGZMessageServer2.h"
#include "vt_pairs.h"
#include "rz/RZMemory.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "code_patch.h"
#include "shape.h"
#include "ts_object_world.h"

#include "hook/hooks.h"

#include <cstdint>
#include <cstdlib>
#include <utility>
#include <vector>

namespace {

using tsworld::Note;
using tsworld::Rel;
using tsworld::World;

// Where the objects the object's fields point at live in the world.
constexpr size_t kOther = 0x1000;     // a second object, 0x300 bytes
constexpr size_t kGlobals = 0x1400;   // the tree sim's context
constexpr size_t kObjTable = 0x1410;  // the context's object table
constexpr size_t kDefinition = 0x1420;
constexpr size_t kInfo = 0x1430;      // the object info record GetObjectInfo answers
constexpr size_t kInfoDef = 0x1440;   // its definition
constexpr size_t kModel = 0x1450;     // a model: vtable, then its vbtable pointer
constexpr size_t kVbtable = 0x1460;
constexpr size_t kModelBase = 0x1470; // the model's virtual base (counted)
constexpr size_t kTables = 0x1480;    // counted data tables
constexpr size_t kOtherTables = 0x1490;
constexpr size_t kOwner = 0x14a0;     // the tree owner GetTreeOwner answers
constexpr size_t kOverrides = 0x1500; // material override entries, 0x10 apart
constexpr size_t kArgs = 0x1600;      // the tree's arguments
constexpr size_t kSink = 0x1700;
constexpr size_t kRoutingSlot = 0x1800; // the routing face GetRoutingSlot answers

// What the fakes answer, chosen per case.
uint32_t gKind = 0;        // one byte per call, rotated
uint32_t gApplied = 0;     // one bit per ApplyMaterialOverride call, rotated
uint32_t gOverrideCount = 0;
uint32_t gRet = 0;
uint32_t gRetBool = 0;
uint32_t gTreeId = 0;
uint32_t gRoutingSlotCount = 0;
bool gModelFound = false;
uint32_t gArg[2];

uint32_t __fastcall FindModelInterfaceFake(void *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    Note(9, self, classId, iid, out != nullptr); // `out` is a stack local on both sides
    // A model is handed out on most cases; now and then even when the answer is false.
    if (gModelFound || (gRet & 0x100)) *out = tsworld::gWorld->At(kModel);
    return (gRetBool & 0xffffff00u) | (gModelFound ? 1u : 0u);
}

uint32_t __fastcall GetObjectIdFake(void *self, void *)
{
    Note(47, self);
    return gRet ^ Rel(self);
}

uint32_t __fastcall SnapshotDataWord7Fake(void *self, void *)
{
    Note(54, self);
    return gRet >> 3;
}

void __fastcall NotifyStateChangedFake(void *self, void *)
{
    Note(56, self);
}

void *__fastcall GetObjectInfoFake(void *self, void *)
{
    Note(61, self);
    return tsworld::gWorld->At(kInfo);
}

void *__fastcall GetTreeOwnerFake(void *self, void *)
{
    Note(89, self);
    return tsworld::gWorld->At(kOwner);
}

uint32_t __fastcall GetEntryTreeIdFake(void *self, void *, uint32_t entry)
{
    Note(93, self, entry);
    return gTreeId;
}

uint32_t __fastcall ObjectKindFake(void *self, void *)
{
    Note(98, self);
    const uint32_t kind = gKind & 0xff;
    gKind = (gKind >> 8) | (kind << 24);
    return kind;
}

uint32_t __fastcall GetPlacementFlagsFake(void *self, void *)
{
    Note(153, self);
    return gRet;
}

void __fastcall UpdateRoutingObstaclesFake(void *self, void *)
{
    Note(223, self);
}

uint32_t __fastcall ApplyMaterialOverrideFake(void *self, void *, void *entry)
{
    Note(290, self, Rel(entry));
    const uint32_t bit = gApplied & 1;
    gApplied = (gApplied >> 1) | (bit << 31);
    return (gRet & 0xffffff00u) | bit;
}

uint32_t __fastcall GetMaterialOverrideCountFake(void *self, void *)
{
    Note(291, self);
    return gOverrideCount;
}

void *__fastcall GetMaterialOverrideAtFake(void *self, void *, uint32_t index)
{
    Note(293, self, index);
    return tsworld::gWorld->At(kOverrides + 0x10 * (index % 16));
}

void __fastcall SetPhaseStateFake(void *self, void *, uint32_t state)
{
    Note(296, self, state);
}

void __fastcall NotifyDataWord7ChangedFake(void *self, void *)
{
    Note(344, self);
}

uint32_t __fastcall CallTreeFake(void *self, void *, void *owner, uint32_t word1a, uint32_t treeId, uint32_t word18,
                                 uint32_t word1c, uint16_t *args, uint32_t result, uint32_t flag16)
{
    Note(1015, self, Rel(owner), word1a, treeId, word18, word1c, Rel(args), result, flag16);
    return gRet;
}

uint32_t __fastcall QueryComponentsFake(void *self, void *, uint32_t iid, void **out)
{
    Note(2006, self, iid, Rel(out));
    return gRetBool;
}

void *__fastcall GetObjectTableFake(void *self, void *)
{
    Note(3026, self);
    return tsworld::gWorld->At(kObjTable);
}

void __fastcall RequestObjectDeleteFake(void *self, void *, uint32_t objectId)
{
    Note(4019, self, objectId);
}

int32_t __fastcall GetFieldFake(void *self, void *, uint32_t index)
{
    Note(5003, self, index);
    return static_cast<int32_t>(gRetBool & 0x1ff) - 0x100 * static_cast<int32_t>(gRetBool >> 31);
}

int32_t __fastcall GetWordFieldFake(void *self, void *, uint32_t index)
{
    Note(5005, self, index);
    return static_cast<int32_t>(gRet);
}

void *__fastcall GetDefinitionFake(void *self, void *)
{
    Note(6004, self);
    return tsworld::gWorld->At(kInfoDef);
}

void __fastcall AddSkinTextureKeysFake(void *self, void *, void *sink)
{
    Note(7102, self, Rel(sink));
}

uint32_t __fastcall AddRefFake(void *self, void *)
{
    Note(8001, self);
    return 7;
}

uint32_t __fastcall ReleaseFake(void *self, void *)
{
    Note(8002, self);
    return 6;
}

void __fastcall SetDirtyFake(void *self, void *, uint32_t dirty)
{
    Note(8015, self, dirty);
}

void __fastcall GetNameIntoFake(void *self, void *, void *text, uint32_t flag)
{
    Note(299, self, Rel(text), flag);
}

uint32_t __fastcall GetRoutingSlotCountFake(void *self, void *)
{
    Note(250, self);
    return gRoutingSlotCount;
}

void *__fastcall GetRoutingSlotFake(void *self, void *, uint32_t index)
{
    Note(251, self, index);
    return (gRet & 0x200) ? nullptr : tsworld::gWorld->At(kRoutingSlot);
}

void __fastcall NegateSecondRoutingSlotRadiusFake(void *self, void *)
{
    Note(329, self);
}

void __fastcall SetNegatesActorRadiusFake(void *self, void *, uint32_t value)
{
    Note(11024, self, value & 0xffu); // a bool: only the low byte is defined
}

void *gObjectVt[360];
void *gTreeSimVt[16];
void *gEdithVt[8];
void *gGlobalsVt[27];
void *gObjTableVt[20];
void *gDefinitionVt[6];
void *gInfoVt[5];
void *gModelVt[103];
void *gCountedVt[16];
void *gRoutingSlotVt[25];

template <typename Fn> void Set(void **vtable, size_t slot, Fn fn)
{
    vtable[slot] = reinterpret_cast<void *>(fn);
}

struct VtableSetup {
    VtableSetup()
    {
        Set(gObjectVt, 9, &FindModelInterfaceFake);
        Set(gObjectVt, 47, &GetObjectIdFake);
        Set(gObjectVt, 54, &SnapshotDataWord7Fake);
        Set(gObjectVt, 56, &NotifyStateChangedFake);
        Set(gObjectVt, 61, &GetObjectInfoFake);
        Set(gObjectVt, 89, &GetTreeOwnerFake);
        Set(gObjectVt, 93, &GetEntryTreeIdFake);
        Set(gObjectVt, 98, &ObjectKindFake);
        Set(gObjectVt, 153, &GetPlacementFlagsFake);
        Set(gObjectVt, 223, &UpdateRoutingObstaclesFake);
        Set(gObjectVt, 250, &GetRoutingSlotCountFake);
        Set(gObjectVt, 251, &GetRoutingSlotFake);
        Set(gObjectVt, 290, &ApplyMaterialOverrideFake);
        Set(gObjectVt, 291, &GetMaterialOverrideCountFake);
        Set(gObjectVt, 293, &GetMaterialOverrideAtFake);
        Set(gObjectVt, 296, &SetPhaseStateFake);
        Set(gObjectVt, 299, &GetNameIntoFake);
        Set(gObjectVt, 329, &NegateSecondRoutingSlotRadiusFake);
        Set(gObjectVt, 344, &NotifyDataWord7ChangedFake);
        Set(gTreeSimVt, 15, &CallTreeFake);
        Set(gEdithVt, 6, &QueryComponentsFake);
        Set(gGlobalsVt, 26, &GetObjectTableFake);
        Set(gObjTableVt, 19, &RequestObjectDeleteFake);
        Set(gDefinitionVt, 3, &GetFieldFake);
        Set(gDefinitionVt, 5, &GetWordFieldFake);
        Set(gInfoVt, 4, &GetDefinitionFake);
        Set(gModelVt, 102, &AddSkinTextureKeysFake);
        Set(gCountedVt, 1, &AddRefFake);
        Set(gCountedVt, 2, &ReleaseFake);
        Set(gCountedVt, 15, &SetDirtyFake);
        Set(gRoutingSlotVt, 24, &SetNegatesActorRadiusFake);
    }
} const gVtableSetup;

// A kind near the ones the slots ask for (2, 8, 10-12), or any byte.
uint32_t PickKind(std::mt19937 &r)
{
    static constexpr uint8_t kKinds[] = {2, 8, 9, 0, 3, 10, 11, 12};
    return r() % 4 ? kKinds[r() % 8] : r() & 0xff;
}

void Build(World &w, uint32_t seed)
{
    std::mt19937 r = tsworld::Randomize(w, seed);
    w.Put<void *>(0x000, gObjectVt);
    w.Put<void *>(0x004, gTreeSimVt);   // mTreeSim
    w.Put<void *>(0x074, gEdithVt);     // mTreeSim's cIEdithObject face
    w.Link(0x040, kGlobals);            // mTreeSim.mContext
    w.Put<void *>(kOther, gObjectVt);
    w.Put<void *>(kOther + 4, gTreeSimVt);
    w.Put<void *>(kGlobals, gGlobalsVt);
    w.Put<void *>(kObjTable, gObjTableVt);
    w.Put<void *>(kDefinition, gDefinitionVt);
    w.Link(0x238, kDefinition);         // mDefinition
    w.Put<void *>(kInfo, gInfoVt);
    w.Put<void *>(kInfoDef, gDefinitionVt);

    // The model: its vbtable's entry 1 leads from model + 4 to the counted base.
    w.Put<void *>(kModel, gModelVt);
    w.Link(kModel + 4, kVbtable);
    w.Put<int32_t>(kVbtable, 0);
    w.Put<int32_t>(kVbtable + 4, static_cast<int32_t>(kModelBase - (kModel + 4)));
    w.Put<void *>(kModelBase, gCountedVt);

    w.Put<void *>(kTables, gCountedVt);
    w.Put<void *>(kOtherTables, gCountedVt);
    w.Put<void *>(kRoutingSlot, gRoutingSlotVt);
    switch (r() % 3) {
    case 0: w.Put<void *>(0x2c4, nullptr); break;
    case 1: w.Link(0x2c4, kTables); break;
    default: w.Link(0x2c4, kOtherTables); break;
    }

    // Flags and words whose zero matters are zero on some cases, equal snapshots on others.
    if (r() % 2) w.Put<uint8_t>(0x086, 0);                        // mInitialized
    if (r() % 2) w.Put<uint8_t>(0x291, 0);                        // mPlacementDirty
    if (r() % 2) w.Put<uint8_t>(0x292, 0);                        // mRefreshingPlacement
    if (r() % 2) w.Put<uint16_t>(0x1de, w.Get<uint16_t>(0x0b4)); // data word 7 snapshot
    if (r() % 2) w.Put<uint16_t>(0x1e0, w.Get<uint16_t>(0x152)); // data word 0x56 snapshot
    if (r() % 3 == 0) w.Put<uint16_t>(0x2a4, 0);                 // mCompanionObjectId

    gKind = 0;
    for (int i = 0; i < 4; ++i) gKind |= PickKind(r) << (8 * i);
    gApplied = r() % 3 ? ~0u : r();
    gOverrideCount = r() % 6;
    gRet = r();
    gRetBool = (r() & 0xffffff00u) | (r() & 1u);
    gModelFound = r() % 3 != 0;
    // A third of the cases have no tree: a zero low word under a random high word.
    gTreeId = r() % 3 ? r() : r() & 0xffff0000u;
    // Routing slot counts around zero, now and then one with the sign bit set.
    gRoutingSlotCount = r() % 4 ? r() % 4 : r();
    gArg[0] = r();
    gArg[1] = r();
}

using Fn0 = uint32_t(__thiscall *)(void *);
using Fn1 = uint32_t(__thiscall *)(void *, uint32_t);
using Fn2 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);

template <typename Fn, typename Member> Fn Ours(Member member)
{
    void *code = shape::MemberCodeWord(member);
    uint32_t offset = 0;
    if (shape::VcallThunkOffset(code, &offset)) {
        auto *const vt = vtpair::OurTable(cTSObject::kVTablePrimary);
        return reinterpret_cast<Fn>(vt[offset / 4]);
    }
    return reinterpret_cast<Fn>(code);
}

// A slot with no arguments, both sides through the thiscall ABI, the answer compared under `mask`.
template <typename Member>
void CompareNoArgs(difftest::Context &ctx, const char *name, uint32_t rva, Member member, uint32_t mask,
                   uint32_t cases = 1000)
{
    const Fn0 original = ctx.Original<Fn0>(rva);
    const Fn0 ours = Ours<Fn0>(member);
    tsworld::Compare(
        ctx, name, cases, Build, [original, mask](World &w) { return original(w.data) & mask; },
        [ours, mask](World &w) { return ours(w.data) & mask; });
}

// A slot whose argument is a world address (`at`), or null on some cases when `maybeNull`.
template <typename Member>
void CompareAddressArg(difftest::Context &ctx, const char *name, uint32_t rva, Member member, uint32_t mask,
                       size_t at, bool maybeNull)
{
    const Fn1 original = ctx.Original<Fn1>(rva);
    const Fn1 ours = Ours<Fn1>(member);
    auto arg = [at, maybeNull](World &w) -> uint32_t {
        if (maybeNull && gArg[0] % 5 == 0) return 0;
        return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(w.At(at)));
    };
    tsworld::Compare(
        ctx, name, 1000, Build, [original, mask, arg](World &w) { return original(w.data, arg(w)) & mask; },
        [ours, mask, arg](World &w) { return ours(w.data, arg(w)) & mask; });
}

// The message server NotifyDataWord7Changed sends through: records each message's type, data, references and flags.
int gMessageBlocks = 0;

struct FakeServer final : cIGZMessageServer2 {
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool MessageSend(cIGZMessage2 *message) override
    {
        const auto *const standard = static_cast<const cRZMessage2Standard *>(message);
        Note(9003, this, standard->mType, standard->mData[0], standard->mData[1], standard->mData[2],
             standard->mData[3], standard->mRefCount, standard->mFlags);
        return true;
    }
    bool MessagePost(cIGZMessage2 *, bool) override { return Note(9004, this), true; }
    bool AddNotification(cIGZMessageTarget2 *, uint32_t) override { return true; }
    bool RemoveNotification(cIGZMessageTarget2 *, uint32_t) override { return true; }
    int32_t GeneralMessagePostToTarget(cIGZMessage2 *, cIGZMessageTarget2 *) override { return 1; }
    int32_t CancelGeneralMessagePostsToTarget(cIGZMessageTarget2 *) override { return 0; }
    bool OnTick(uint32_t) override { return true; }
    uint32_t GetMessageQueueSize() override { return 0; }
    void SetAlwaysClearQueueOnTick(bool) override {}
    uint32_t RefCount() override { return 1; }
    bool CreateMessage(uint32_t, uint32_t, void **) override { return false; }
};

// Pointer cells (tsworld::gPointerCells) for one test, cleared again however it ends.
struct PointerCellsScope {
    explicit PointerCellsScope(std::vector<size_t> cells) { tsworld::gPointerCells = std::move(cells); }
    ~PointerCellsScope() { tsworld::gPointerCells.clear(); }
};

// Puts `server` in the cell both sides' GetCachedMessageServer reads.
struct ServerScope {
    void **cell;
    void *saved;
    ServerScope(difftest::Context &ctx, cIGZMessageServer2 *server) : cell(ctx.image.At<void *>(0x10f519c)), saved(*cell)
    {
        *cell = server;
    }
    ~ServerScope() { *cell = saved; }
};

// The game's allocator is not set up here: both sides' Malloc and Free are these, which count the blocks still held.
void *__cdecl MessageMalloc(uint32_t size)
{
    ++gMessageBlocks;
    return std::malloc(size);
}

void __cdecl MessageFree(void *block)
{
    --gMessageBlocks;
    std::free(block);
}

struct MessageMemory {
    shape::StandIn mallocs{0x1be3b0, &RZMemory::Malloc, &MessageMalloc};
    shape::StandIn frees{0x1be3a1, &RZMemory::Free, &MessageFree};
};

// The COM registry GetDataTables asks for its tables: GetClassObject (slot 3) records the request and hands out the
// world's counted tables.
uint32_t __fastcall GetClassObjectFake(void *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    Note(10003, self, classId, iid, Rel(out));
    *out = tsworld::gWorld->At(gRet % 2 ? kTables : kOtherTables);
    return gRetBool;
}

void *gComVt[4] = {nullptr, nullptr, nullptr, reinterpret_cast<void *>(&GetClassObjectFake)};
void *gCom = gComVt;

void *__cdecl GZCOMStandIn()
{
    return &gCom;
}

} // namespace

DIFF_TEST(TSObject_AddModelSkinTextureKeys, 0x53a210)
{
    CompareAddressArg(ctx, "AddModelSkinTextureKeys", 0x53a210, &cTSObject::AddModelSkinTextureKeys, 0u, kSink, true);
}

DIFF_TEST(TSObject_GetInventoryEntry, 0x530c30)
{
    const Fn0 original = ctx.Original<Fn0>(0x530c30);
    const Fn0 ours = Ours<Fn0>(&cTSObject::GetInventoryEntry);
    tsworld::Compare(
        ctx, "GetInventoryEntry", 100, Build, [original](World &w) { return tsworld::RelWord(original(w.data)); },
        [ours](World &w) { return tsworld::RelWord(ours(w.data)); });
}

DIFF_TEST(TSObject_GetMaterialOverrideCount, 0x52fd30)
{
    CompareNoArgs(ctx, "GetMaterialOverrideCount", 0x52fd30, &cTSObject::GetMaterialOverrideCount, ~0u, 200);
}

DIFF_TEST(TSObject_CopyMaterialOverridesFrom, 0x52de80)
{
    CompareAddressArg(ctx, "CopyMaterialOverridesFrom", 0x52de80, &cTSObject::CopyMaterialOverridesFrom, 0xffu, kOther,
                      true);
}

DIFF_TEST(TSObject_IsPersonOrHasField2B, 0x533ff0)
{
    CompareNoArgs(ctx, "IsPersonOrHasField2B", 0x533ff0, &cTSObject::IsPersonOrHasField2B, 0xffu);
}

DIFF_TEST(TSObject_GetDataTables, 0x52f920)
{
    shape::StandIn com{0x1ae18d, &GZCOM, &GZCOMStandIn};
    PointerCellsScope cells({0x2c4});
    const Fn0 original = ctx.Original<Fn0>(0x52f920);
    const Fn0 ours = Ours<Fn0>(&cTSObject::GetDataTables);
    tsworld::Compare(
        ctx, "GetDataTables", 1000, Build, [original](World &w) { return tsworld::RelWord(original(w.data)); },
        [ours](World &w) { return tsworld::RelWord(ours(w.data)); });
}

DIFF_TEST(TSObject_SetDataTables, 0x53d710)
{
    PointerCellsScope cells({0x2c4});
    const Fn1 original = ctx.Original<Fn1>(0x53d710);
    const Fn1 ours = Ours<Fn1>(&cTSObject::SetDataTables);
    // Null, the tables already held, or one of the two counted tables.
    auto arg = [](World &w) -> uint32_t {
        switch (gArg[0] % 4) {
        case 0: return 0;
        case 1: return w.Get<uint32_t>(0x2c4);
        case 2: return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(w.At(kTables)));
        default: return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(w.At(kOtherTables)));
        }
    };
    tsworld::Compare(
        ctx, "SetDataTables", 1000, Build, [original, arg](World &w) { return original(w.data, arg(w)), 0u; },
        [ours, arg](World &w) { return ours(w.data, arg(w)), 0u; });
}

DIFF_TEST(TSObject_IsKind8WithPlacementFlags50, 0x533b80)
{
    CompareNoArgs(ctx, "IsKind8WithPlacementFlags50", 0x533b80, &cTSObject::IsKind8WithPlacementFlags50, 0xffu);
}

DIFF_TEST(TSObject_QueryEdithInterface, 0x52ddf0)
{
    const Fn2 original = ctx.Original<Fn2>(0x52ddf0);
    const Fn2 ours = Ours<Fn2>(&cTSObject::QueryEdithInterface);
    auto out = [](World &w) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(w.At(kSink))); };
    tsworld::Compare(
        ctx, "QueryEdithInterface", 300, Build,
        [original, out](World &w) { return original(w.data, gArg[0], out(w)) & 0xffu; },
        [ours, out](World &w) { return ours(w.data, gArg[0], out(w)) & 0xffu; });
}

DIFF_TEST(TSObject_RunEntryTreeOf, 0x57ecf0)
{
    const Fn2 original = ctx.Original<Fn2>(0x57ecf0);
    const Fn2 ours = Ours<Fn2>(&cTSObject::RunEntryTreeOf);
    auto at = [](World &w, size_t offset) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(w.At(offset))); };
    tsworld::Compare(
        ctx, "RunEntryTreeOf", 1000, Build,
        [original, at](World &w) { return original(w.data, at(w, kOther), at(w, kArgs)), 0u; },
        [ours, at](World &w) { return ours(w.data, at(w, kOther), at(w, kArgs)), 0u; });
}

DIFF_TEST(TSObject_AfterPrimitive, 0x534520)
{
    CompareNoArgs(ctx, "AfterPrimitive", 0x534520, &cTSObject::AfterPrimitive, 0u);
}

DIFF_TEST(TSObject_OnRunFinished, 0x534600)
{
    const Fn2 original = ctx.Original<Fn2>(0x534600);
    const Fn2 ours = Ours<Fn2>(&cTSObject::OnRunFinished);
    tsworld::Compare(
        ctx, "OnRunFinished", 1000, Build, [original](World &w) { return original(w.data, gArg[0], gArg[1]), 0u; },
        [ours](World &w) { return ours(w.data, gArg[0], gArg[1]), 0u; });
}

DIFF_TEST(TSObject_NotifyDataWord7Changed, 0x5343f0)
{
    MessageMemory memory;
    FakeServer server;
    ServerScope scope(ctx, &server);
    const Fn0 original = ctx.Original<Fn0>(0x5343f0);
    const Fn0 ours = Ours<Fn0>(&cTSObject::NotifyDataWord7Changed);
    auto prepare = [](World &w, uint32_t seed) {
        Build(w, seed);
        gMessageBlocks = 0;
    };
    // The blocks still held afterwards close the trace: the message must be freed.
    auto run = [](Fn0 fn, World &w) {
        fn(w.data);
        tsworld::gTrace.push_back(static_cast<uint32_t>(gMessageBlocks));
        return 0u;
    };
    tsworld::Compare(
        ctx, "NotifyDataWord7Changed", 1000, prepare, [&](World &w) { return run(original, w); },
        [&](World &w) { return run(ours, w); });
}

DIFF_TEST(TSObject_SetDefaultDataWords, 0x533f60)
{
    CompareNoArgs(ctx, "SetDefaultDataWords", 0x533f60, &cTSObject::SetDefaultDataWords, 0u, 200);
}

DIFF_TEST(TSObject_GetDefaultRoomWeight, 0x52f980)
{
    CompareNoArgs(ctx, "GetDefaultRoomWeight", 0x52f980, &cTSObject::GetDefaultRoomWeight, ~0u, 200);
}

DIFF_TEST(TSObject_RemoveCompanionObject, 0x5aecf0)
{
    CompareNoArgs(ctx, "RemoveCompanionObject", 0x5aecf0, &cTSObject::RemoveCompanionObject, 0u);
}

DIFF_TEST(TSObject_WriteNameInto, 0x530c40)
{
    CompareAddressArg(ctx, "WriteNameInto", 0x530c40, &cTSObject::WriteNameInto, 0u, kSink, true);
}

DIFF_TEST(TSObject_NegateSecondRoutingSlotRadius, 0x5312b0)
{
    CompareNoArgs(ctx, "NegateSecondRoutingSlotRadius", 0x5312b0, &cTSObject::NegateSecondRoutingSlotRadius, 0u, 2000);
}

DIFF_TEST(TSObject_OnPhaseAdvance, 0x534500)
{
    const Fn1 original = ctx.Original<Fn1>(0x534500);
    const Fn1 ours = Ours<Fn1>(&cTSObject::OnPhaseAdvance);
    tsworld::Compare(
        ctx, "OnPhaseAdvance", 200, Build, [original](World &w) { return original(w.data, gArg[0]), 0u; },
        [ours](World &w) { return ours(w.data, gArg[0]), 0u; });
}
