// Differential tests for cTSObject's field slots (src/ts/cTSObjectFields.cpp): data words, owner tables, temps, flags,
// counted pointers and the small getters. Each case builds the same random world twice (tests/ts_object_world.h) with
// the objects the slot reaches set up as fakes, and compares return value, recorded calls and changed bytes.
// SetCastsShadow posts to a recording message server; the original's null dereference when the message cannot be
// allocated (ORIGINAL-BUG) is not run.
#include "code_patch.h"
#include "gz/cGZMessageServer2.h"
#include "rz/RZMemory.h"
#include "rz/cRZMessage2Standard.h"
#include "ts_object_world.h"

#include <bit>
#include <cstdlib>
#include <iterator>

namespace {

using tsworld::Note;
using tsworld::Rel;
using tsworld::RelWord;
using tsworld::World;

// Where the objects the object's fields point at live in the world.
constexpr size_t kDefinition = 0x1000;
constexpr size_t kGlobals = 0x1010;
constexpr size_t kDefTable = 0x1020;
constexpr size_t kSelector = 0x1030;
constexpr size_t kOtherSelector = 0x1040;
constexpr size_t kCountedA = 0x1050;
constexpr size_t kCountedB = 0x1060;
constexpr size_t kChildren = 0x1100; // 16 held objects, 0x10 apart
constexpr size_t kSlotVector = 0x1200;
constexpr size_t kTable1 = 0x1300;
constexpr size_t kTable2 = 0x1400;
constexpr size_t kOut = 0x1500;
constexpr size_t kHeldCount = 16;

// What the fakes answer, chosen per case.
uint32_t gRet = 0;
uint32_t gRetField = 0;
uint32_t gRetBool = 0;
int32_t gSlotCount = 0;
void *gHeld[kHeldCount];
void *gXmto = nullptr;
uint32_t gArg[3];

uint32_t __fastcall FindModelInterfaceFake(void *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    Note(9, self, classId, iid, Rel(out));
    return gRetBool;
}

// Fills each word only on some cases, so the words GetFixedPositionCopy zeroes first show when an override leaves them.
void __fastcall CopyFixedPositionFake(void *self, void *, uint32_t *out)
{
    Note(34, self, Rel(out));
    if (gRet & 1) out[0] = gRet;
    if (gRet & 2) out[1] = ~gRet;
}

uint32_t __fastcall GetObjectIdFake(void *self, void *)
{
    Note(47, self);
    return gRet;
}

int32_t __fastcall GetSlotCountFake(void *self, void *)
{
    Note(66, self);
    return gSlotCount;
}

void *__fastcall GetSlotObjectFake(void *self, void *, uint32_t index)
{
    Note(69, self, index);
    return index < kHeldCount ? gHeld[index] : nullptr;
}

// SetOwner on a held object; the flag is a byte.
void __fastcall SetOwnerFake(void *self, void *, uint32_t ownerId, uint32_t ownerData, uint32_t propagate)
{
    Note(38, self, ownerId, ownerData, propagate & 0xffu);
}

int32_t __fastcall GetFieldFake(void *self, void *, uint32_t field)
{
    Note(3, self, field);
    return static_cast<int32_t>(gRetField);
}

void *__fastcall GetObjectDefTableFake(void *self, void *)
{
    Note(24, self);
    return tsworld::gWorld->At(kDefTable);
}

void *__fastcall GetXmtoSelectorFake(void *self, void *)
{
    Note(37, self);
    return gXmto;
}

uint32_t __fastcall AddRefFake(void *self, void *)
{
    Note(1, self);
    return 7;
}

uint32_t __fastcall ReleaseFake(void *self, void *)
{
    Note(2, self);
    return 6;
}

void *gObjectVt[72];
void *gChildVt[40];
void *gDefinitionVt[8];
void *gGlobalsVt[26];
void *gDefTableVt[40];
void *gCountedVt[4];

struct VtableSetup {
    VtableSetup()
    {
        gObjectVt[9] = reinterpret_cast<void *>(&FindModelInterfaceFake);
        gObjectVt[34] = reinterpret_cast<void *>(&CopyFixedPositionFake);
        gObjectVt[38] = reinterpret_cast<void *>(&SetOwnerFake); // only a wrong recursion into itself reaches it
        gObjectVt[47] = reinterpret_cast<void *>(&GetObjectIdFake);
        gObjectVt[66] = reinterpret_cast<void *>(&GetSlotCountFake);
        gObjectVt[69] = reinterpret_cast<void *>(&GetSlotObjectFake);
        gChildVt[38] = reinterpret_cast<void *>(&SetOwnerFake);
        gDefinitionVt[3] = reinterpret_cast<void *>(&GetFieldFake);
        gGlobalsVt[24] = reinterpret_cast<void *>(&GetObjectDefTableFake);
        gDefTableVt[37] = reinterpret_cast<void *>(&GetXmtoSelectorFake);
        gCountedVt[1] = reinterpret_cast<void *>(&AddRefFake);
        gCountedVt[2] = reinterpret_cast<void *>(&ReleaseFake);
    }
} const gVtableSetup;

// An index argument: mostly a word near the tables' ranges (negative and past the end included) under random high bits.
uint32_t IndexArg(std::mt19937 &r)
{
    if (r() % 4 == 0) return r();
    return (r() & 0xffff0000u) | static_cast<uint16_t>(static_cast<int32_t>(r() % 0x90) - 8);
}

// A byte flag argument: 0 or 1 in the low byte, random high bytes.
uint32_t FlagArg(std::mt19937 &r)
{
    return (r() & 0xffffff00u) | (r() % 3 ? r() % 2 : r() & 0xffu);
}

// The world every case starts from: the object's vtable, definition, context, owner tables, slot vector and held objects.
void Build(World &w, uint32_t seed)
{
    std::mt19937 r = tsworld::Randomize(w, seed);
    w.Put<void *>(0x000, gObjectVt);

    w.Put<void *>(kDefinition, gDefinitionVt);
    if (r() % 4) w.Link(0x238, kDefinition);
    else w.Put<void *>(0x238, nullptr);

    w.Put<void *>(kGlobals, gGlobalsVt);
    w.Link(0x40, kGlobals); // mTreeSim.mContext
    w.Put<void *>(kDefTable, gDefTableVt);
    gXmto = w.At(r() % 2 ? kSelector : kOtherSelector);
    switch (r() % 3) {
    case 0: w.Link(0x240, kSelector); break;
    case 1: w.Link(0x240, kOtherSelector); break;
    default: w.Put<void *>(0x240, nullptr); break;
    }

    w.Put<void *>(kCountedA, gCountedVt);
    w.Put<void *>(kCountedB, gCountedVt);

    w.Link(0x088, kTable1);
    w.Put<int16_t>(0x08c, static_cast<int16_t>(static_cast<int32_t>(r() % 0x48) - 4));
    w.Link(0x090, kTable2);
    w.Put<int16_t>(0x094, static_cast<int16_t>(static_cast<int32_t>(r() % 0x48) - 4));

    w.Link(0x248, kSlotVector);
    w.Link(0x24c, kSlotVector + 4 * (r() % kHeldCount));
    gSlotCount = static_cast<int32_t>(r() % 14) - 3;
    for (size_t i = 0; i < kHeldCount; ++i) {
        w.Put<void *>(kChildren + 0x10 * i, gChildVt);
        switch (r() % 4) {
        case 0: gHeld[i] = nullptr; break;
        case 1: gHeld[i] = w.data; break;
        default: gHeld[i] = w.At(kChildren + 0x10 * i); break;
        }
    }

    gRet = r();
    gRetField = r() % 3 ? 0 : r();
    gRetBool = (r() & 0xffffff00u) | (r() & 1u);
    gArg[0] = r();
    gArg[1] = r();
    gArg[2] = r();
}

template <typename Choose> auto Prepare(Choose choose)
{
    return [choose](World &w, uint32_t seed) {
        Build(w, seed);
        std::mt19937 r(seed * 40503u + 11);
        choose(w, r);
    };
}

void Nothing(World &, std::mt19937 &) {}

using Fn0 = uint32_t(__thiscall *)(void *);
using Fn1 = uint32_t(__thiscall *)(void *, uint32_t);
using Fn2 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
using Fn3 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t);
using FnF = float(__thiscall *)(void *);

cTSObject *Object(World &w)
{
    return w.Object();
}

int32_t *OutWords(World &w)
{
    return reinterpret_cast<int32_t *>(w.At(kOut));
}

uint32_t OutArg(World &w)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(w.At(kOut)));
}

// A value-returning slot with no arguments, compared under `mask`.
void CompareGetter(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t mask, uint32_t (*ours)(cTSObject *))
{
    const Fn0 original = ctx.Original<Fn0>(rva);
    tsworld::Compare(
        ctx, name, 400, Prepare(Nothing), [original, mask](World &w) { return original(w.data) & mask; },
        [ours, mask](World &w) { return ours(Object(w)) & mask; });
}

// A pointer-returning slot with no arguments; the pointer compares as an offset.
void ComparePointerGetter(difftest::Context &ctx, const char *name, uint32_t rva, const void *(*ours)(cTSObject *))
{
    const Fn0 original = ctx.Original<Fn0>(rva);
    tsworld::Compare(
        ctx, name, 400, Prepare(Nothing), [original](World &w) { return RelWord(original(w.data)); },
        [ours](World &w) { return Rel(ours(Object(w))); });
}

// A one-argument setter (ret 4) whose return value is not part of its contract.
void CompareSetter1(difftest::Context &ctx, const char *name, uint32_t rva, void (*ours)(cTSObject *, uint32_t))
{
    const Fn1 original = ctx.Original<Fn1>(rva);
    tsworld::Compare(
        ctx, name, 400, Prepare(Nothing), [original](World &w) { return original(w.data, gArg[0]), 0u; },
        [ours](World &w) { return ours(Object(w), gArg[0]), 0u; });
}

} // namespace

DIFF_TEST(TSObject_GetGZCLSID, 0x52fb70)
{
    CompareGetter(ctx, "GetGZCLSID", 0x52fb70, ~0u, [](cTSObject *o) { return o->cTSObject::GetGZCLSID(); });
}

DIFF_TEST(TSObject_GetEdithObject, 0x52df40)
{
    // Only through the vtable, so never on a null object: the original's null test (a base conversion's) is not run.
    const Fn0 original = ctx.Original<Fn0>(0x52df40);
    tsworld::Compare(
        ctx, "GetEdithObject", 50, Prepare(Nothing), [original](World &w) { return RelWord(original(w.data)); },
        [](World &w) { return Rel(Object(w)->cTSObject::GetEdithObject()); });
}

DIFF_TEST(TSObject_QueryModelInterface, 0x52de00)
{
    const Fn3 original = ctx.Original<Fn3>(0x52de00);
    tsworld::Compare(
        ctx, "QueryModelInterface", 400, Prepare(Nothing),
        [original](World &w) { return original(w.data, gArg[0], gArg[1], OutArg(w)) & 0xffu; },
        [](World &w) -> uint32_t { return Object(w)->cTSObject::QueryModelInterface(gArg[0], gArg[1], static_cast<void **>(static_cast<void *>(w.At(kOut)))); });
}

DIFF_TEST(TSObject_SetAttribute, 0x53d6f0)
{
    const Fn2 original = ctx.Original<Fn2>(0x53d6f0);
    auto prepare = Prepare([](World &, std::mt19937 &r) { gArg[0] = IndexArg(r); });
    tsworld::Compare(
        ctx, "SetAttribute", 3000, prepare, [original](World &w) { return original(w.data, gArg[0], gArg[1]), 0u; },
        [](World &w) { return Object(w)->cTSObject::SetAttribute(gArg[0], gArg[1]), 0u; });
}

namespace {

void CompareIndexedGet(difftest::Context &ctx, const char *name, uint32_t rva, int16_t (*ours)(cTSObject *, uint32_t))
{
    const Fn1 original = ctx.Original<Fn1>(rva);
    auto prepare = Prepare([](World &, std::mt19937 &r) { gArg[0] = IndexArg(r); });
    tsworld::Compare(
        ctx, name, 3000, prepare, [original](World &w) { return original(w.data, gArg[0]) & 0xffffu; },
        [ours](World &w) -> uint32_t { return static_cast<uint16_t>(ours(Object(w), gArg[0])); });
}

void CompareIndexedSet(difftest::Context &ctx, const char *name, uint32_t rva, void (*ours)(cTSObject *, uint32_t, uint32_t))
{
    const Fn2 original = ctx.Original<Fn2>(rva);
    auto prepare = Prepare([](World &, std::mt19937 &r) { gArg[0] = IndexArg(r); });
    tsworld::Compare(
        ctx, name, 3000, prepare, [original](World &w) { return original(w.data, gArg[0], gArg[1]), 0u; },
        [ours](World &w) { return ours(Object(w), gArg[0], gArg[1]), 0u; });
}

} // namespace

DIFF_TEST(TSObject_GetOwnerWord, 0x52f0b0)
{
    CompareIndexedGet(ctx, "GetOwnerWord", 0x52f0b0, [](cTSObject *o, uint32_t i) { return o->cTSObject::GetOwnerWord(i); });
}

DIFF_TEST(TSObject_SetOwnerWord, 0x53d6b0)
{
    CompareIndexedSet(ctx, "SetOwnerWord", 0x53d6b0, [](cTSObject *o, uint32_t i, uint32_t v) { o->cTSObject::SetOwnerWord(i, v); });
}

DIFF_TEST(TSObject_GetOwner2Word, 0x530a20)
{
    CompareIndexedGet(ctx, "GetOwner2Word", 0x530a20, [](cTSObject *o, uint32_t i) { return o->cTSObject::GetOwner2Word(i); });
}

DIFF_TEST(TSObject_SetOwner2Word, 0x53db10)
{
    CompareIndexedSet(ctx, "SetOwner2Word", 0x53db10, [](cTSObject *o, uint32_t i, uint32_t v) { o->cTSObject::SetOwner2Word(i, v); });
}

DIFF_TEST(TSObject_GetArgument, 0x530c10)
{
    CompareIndexedGet(ctx, "GetArgument", 0x530c10, [](cTSObject *o, uint32_t i) { return o->cTSObject::GetArgument(i); });
}

DIFF_TEST(TSObject_SetArgument, 0x53dbe0)
{
    CompareIndexedSet(ctx, "SetArgument", 0x53dbe0, [](cTSObject *o, uint32_t i, uint32_t v) { o->cTSObject::SetArgument(i, v); });
}

DIFF_TEST(TSObject_GetOwnerWordCount, 0x530480)
{
    CompareGetter(ctx, "GetOwnerWordCount", 0x530480, 0xffffu, [](cTSObject *o) -> uint32_t { return static_cast<uint16_t>(o->cTSObject::GetOwnerWordCount()); });
}

DIFF_TEST(TSObject_SetOwnerWordCount, 0x53d810)
{
    CompareSetter1(ctx, "SetOwnerWordCount", 0x53d810, [](cTSObject *o, uint32_t v) { o->cTSObject::SetOwnerWordCount(v); });
}

DIFF_TEST(TSObject_SetOwner2WordCount, 0x53d820)
{
    CompareSetter1(ctx, "SetOwner2WordCount", 0x53d820, [](cTSObject *o, uint32_t v) { o->cTSObject::SetOwner2WordCount(v); });
}

namespace {

// A mask argument: one or a few bits, or random.
uint32_t MaskArg(std::mt19937 &r)
{
    switch (r() % 3) {
    case 0: return 1u << (r() % 32);
    case 1: return r() & r();
    default: return r();
    }
}

void CompareTest(difftest::Context &ctx, const char *name, uint32_t rva, uint8_t (*ours)(cTSObject *, uint32_t))
{
    const Fn1 original = ctx.Original<Fn1>(rva);
    auto prepare = Prepare([](World &, std::mt19937 &r) { gArg[0] = MaskArg(r); });
    tsworld::Compare(
        ctx, name, 2000, prepare, [original](World &w) { return original(w.data, gArg[0]) & 0xffu; },
        [ours](World &w) -> uint32_t { return ours(Object(w), gArg[0]); });
}

void CompareMaskSet(difftest::Context &ctx, const char *name, uint32_t rva, void (*ours)(cTSObject *, uint32_t, uint8_t))
{
    const Fn2 original = ctx.Original<Fn2>(rva);
    auto prepare = Prepare([](World &, std::mt19937 &r) {
        gArg[0] = MaskArg(r);
        gArg[1] = FlagArg(r);
    });
    tsworld::Compare(
        ctx, name, 2000, prepare, [original](World &w) { return original(w.data, gArg[0], gArg[1]), 0u; },
        [ours](World &w) { return ours(Object(w), gArg[0], static_cast<uint8_t>(gArg[1])), 0u; });
}

} // namespace

DIFF_TEST(TSObject_TestFlags, 0x530440)
{
    CompareTest(ctx, "TestFlags", 0x530440, [](cTSObject *o, uint32_t m) { return o->cTSObject::TestFlags(m); });
}

DIFF_TEST(TSObject_SetFlags, 0x53d7d0)
{
    CompareMaskSet(ctx, "SetFlags", 0x53d7d0, [](cTSObject *o, uint32_t m, uint8_t on) { o->cTSObject::SetFlags(m, on); });
}

DIFF_TEST(TSObject_SetStateFlags, 0x53d800)
{
    CompareSetter1(ctx, "SetStateFlags", 0x53d800, [](cTSObject *o, uint32_t v) { o->cTSObject::SetStateFlags(v); });
}

DIFF_TEST(TSObject_GetStateFlags, 0x530450)
{
    CompareGetter(ctx, "GetStateFlags", 0x530450, ~0u, [](cTSObject *o) { return o->cTSObject::GetStateFlags(); });
}

DIFF_TEST(TSObject_TestSecondaryFlags, 0x530780)
{
    CompareTest(ctx, "TestSecondaryFlags", 0x530780, [](cTSObject *o, uint32_t m) { return o->cTSObject::TestSecondaryFlags(m); });
}

DIFF_TEST(TSObject_SetSecondaryFlags, 0x53d990)
{
    CompareMaskSet(ctx, "SetSecondaryFlags", 0x53d990, [](cTSObject *o, uint32_t m, uint8_t on) { o->cTSObject::SetSecondaryFlags(m, on); });
}

DIFF_TEST(TSObject_GetLowStateFlags, 0x52fbd0)
{
    CompareGetter(ctx, "GetLowStateFlags", 0x52fbd0, ~0u, [](cTSObject *o) { return o->cTSObject::GetLowStateFlags(); });
}

DIFF_TEST(TSObject_CopyFixedPosition, 0x542b70)
{
    const Fn1 original = ctx.Original<Fn1>(0x542b70);
    tsworld::Compare(
        ctx, "CopyFixedPosition", 200, Prepare(Nothing), [original](World &w) { return original(w.data, OutArg(w)), 0u; },
        [](World &w) { return Object(w)->cTSObject::CopyFixedPosition(OutWords(w)), 0u; });
}

DIFF_TEST(TSObject_GetFixedPositionCopy, 0x542630)
{
    const Fn1 original = ctx.Original<Fn1>(0x542630);
    tsworld::Compare(
        ctx, "GetFixedPositionCopy", 200, Prepare(Nothing), [original](World &w) { return RelWord(original(w.data, OutArg(w))); },
        [](World &w) { return Rel(Object(w)->cTSObject::GetFixedPositionCopy(OutWords(w))); });
}

DIFF_TEST(TSObject_SetOwner, 0x545b00)
{
    const Fn3 original = ctx.Original<Fn3>(0x545b00);
    auto prepare = Prepare([](World &w, std::mt19937 &r) {
        // Often the owner already set (in part or whole), so both early-out tests and the stores are reached.
        gArg[0] = (r() & 0xffff0000u) | (r() % 2 ? w.Get<uint16_t>(0x0e0) : r() & 0xffffu);
        gArg[1] = r() % 2 ? w.Get<uint32_t>(0x294) : r();
        gArg[2] = FlagArg(r);
    });
    tsworld::Compare(
        ctx, "SetOwner", 3000, prepare, [original](World &w) { return original(w.data, gArg[0], gArg[1], gArg[2]), 0u; },
        [](World &w) { return Object(w)->cTSObject::SetOwner(gArg[0], gArg[1], static_cast<uint8_t>(gArg[2])), 0u; });
}

namespace {

// The message server SetCastsShadow sends through: records each message's type, data, references and flags.
int gMessageBlocks = 0;

struct FakeServer final : cIGZMessageServer2 {
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool MessageSend(cIGZMessage2 *message) override
    {
        const auto *const standard = static_cast<const cRZMessage2Standard *>(message);
        Note(3, this, standard->mType, standard->mData[0], standard->mRefCount, standard->mFlags);
        return true;
    }
    bool MessagePost(cIGZMessage2 *, bool) override { return Note(4, this), true; }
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

} // namespace

DIFF_TEST(TSObject_SetCastsShadow, 0x5455e0)
{
    MessageMemory memory;
    FakeServer server;
    ServerScope scope(ctx, &server);
    const Fn1 original = ctx.Original<Fn1>(0x5455e0);
    auto prepare = Prepare([](World &w, std::mt19937 &r) {
        gArg[0] = (r() & 0xffffff00u) | (r() % 2 ? w.Get<uint8_t>(0x1e2) : r() & 0xffu);
        gMessageBlocks = 0;
    });
    // The blocks still held afterwards close the trace: the message must be freed.
    tsworld::Compare(
        ctx, "SetCastsShadow", 2000, prepare,
        [original](World &w) {
            original(w.data, gArg[0]);
            tsworld::gTrace.push_back(static_cast<uint32_t>(gMessageBlocks));
            return 0u;
        },
        [](World &w) {
            Object(w)->cTSObject::SetCastsShadow(static_cast<uint8_t>(gArg[0]));
            tsworld::gTrace.push_back(static_cast<uint32_t>(gMessageBlocks));
            return 0u;
        });
}

DIFF_TEST(TSObject_GetFacingNotch, 0x546ad0)
{
    CompareGetter(ctx, "GetFacingNotch", 0x546ad0, ~0u, [](cTSObject *o) { return static_cast<uint32_t>(o->cTSObject::GetFacingNotch()); });
}

namespace {

void CompareFloat(difftest::Context &ctx, const char *name, uint32_t rva, float (*ours)(cTSObject *))
{
    const FnF original = ctx.Original<FnF>(rva);
    tsworld::Compare(
        ctx, name, 400, Prepare(Nothing), [original](World &w) { return std::bit_cast<uint32_t>(original(w.data)); },
        [ours](World &w) { return std::bit_cast<uint32_t>(ours(Object(w))); });
}

} // namespace

DIFF_TEST(TSObject_GetStandingHeight, 0x541840)
{
    CompareFloat(ctx, "GetStandingHeight", 0x541840, [](cTSObject *o) { return o->cTSObject::GetStandingHeight(); });
}

DIFF_TEST(TSObject_GetHeightOffset, 0x541850)
{
    CompareFloat(ctx, "GetHeightOffset", 0x541850, [](cTSObject *o) { return o->cTSObject::GetHeightOffset(); });
}

DIFF_TEST(TSObject_GetPortalPointOffset, 0x545ce0)
{
    CompareFloat(ctx, "GetPortalPointOffset", 0x545ce0, [](cTSObject *o) { return o->cTSObject::GetPortalPointOffset(); });
}

DIFF_TEST(TSObject_SetObjectId, 0x53d7b0)
{
    CompareSetter1(ctx, "SetObjectId", 0x53d7b0, [](cTSObject *o, uint32_t v) { o->cTSObject::SetObjectId(v); });
}

DIFF_TEST(TSObject_SetLightingOverride, 0x53d750)
{
    const Fn2 original = ctx.Original<Fn2>(0x53d750);
    tsworld::Compare(
        ctx, "SetLightingOverride", 400, Prepare(Nothing), [original](World &w) { return original(w.data, gArg[0], gArg[1]), 0u; },
        [](World &w) { return Object(w)->cTSObject::SetLightingOverride(static_cast<uint8_t>(gArg[0]), gArg[1]), 0u; });
}

DIFF_TEST(TSObject_GetLightingOverride, 0x52f990)
{
    const Fn1 original = ctx.Original<Fn1>(0x52f990);
    static bool withOut;
    auto prepare = Prepare([](World &, std::mt19937 &r) { withOut = r() % 2; });
    tsworld::Compare(
        ctx, "GetLightingOverride", 400, prepare,
        [original](World &w) { return original(w.data, withOut ? OutArg(w) : 0u) & 0xffu; },
        [](World &w) -> uint32_t {
            return Object(w)->cTSObject::GetLightingOverride(withOut ? reinterpret_cast<uint32_t *>(w.At(kOut)) : nullptr);
        });
}

DIFF_TEST(TSObject_GetDefinitionField12, 0x5307a0)
{
    // Never without a definition: neither side tests for one.
    const Fn0 original = ctx.Original<Fn0>(0x5307a0);
    auto prepare = Prepare([](World &w, std::mt19937 &) { w.Link(0x238, kDefinition); });
    tsworld::Compare(
        ctx, "GetDefinitionField12", 200, prepare, [original](World &w) { return original(w.data); },
        [](World &w) { return static_cast<uint32_t>(Object(w)->cTSObject::GetDefinitionField12()); });
}

DIFF_TEST(TSObject_SnapshotDataWord7, 0x52f8c0)
{
    CompareGetter(ctx, "SnapshotDataWord7", 0x52f8c0, ~0u, [](cTSObject *o) -> uint32_t { return o->cTSObject::SnapshotDataWord7(); });
}

DIFF_TEST(TSObject_SnapshotDataWord56, 0x52f8b0)
{
    CompareGetter(ctx, "SnapshotDataWord56", 0x52f8b0, ~0u, [](cTSObject *o) -> uint32_t { return o->cTSObject::SnapshotDataWord56(); });
}

DIFF_TEST(TSObject_SetUnidentified284, 0x53d930)
{
    CompareSetter1(ctx, "SetUnidentified284", 0x53d930, [](cTSObject *o, uint32_t v) { o->cTSObject::SetUnidentified284(v); });
}

DIFF_TEST(TSObject_GetUnidentified23C, 0x530730)
{
    // Set +0x23c explicitly (null, linked world addresses, or high-bit sentinel >= 0x80000000) so a random
    // 32-bit filler word can never collide with the other side's user-mode World heap buffer under Rel().
    const Fn0 original = ctx.Original<Fn0>(0x530730);
    auto prepare = Prepare([](World &w, std::mt19937 &r) {
        switch (r() % 4) {
        case 0: w.Put<uint32_t>(0x23c, 0); break;
        case 1: w.Link(0x23c, kCountedA); break;
        case 2: w.Link(0x23c, kCountedB); break;
        default: w.Put<uint32_t>(0x23c, 0x80000000u | r()); break;
        }
    });
    tsworld::Compare(
        ctx, "GetUnidentified23C", 400, prepare, [original](World &w) { return RelWord(original(w.data)); },
        [](World &w) { return Rel(Object(w)->cTSObject::GetUnidentified23C()); });
}

namespace {

// A counted-pointer setter: the field holds null, A or B; the argument is null, the same object, A or B.
void CompareCountedSet(difftest::Context &ctx, const char *name, uint32_t rva, size_t field, void (*ours)(cTSObject *, void *))
{
    const Fn1 original = ctx.Original<Fn1>(rva);
    static size_t at;
    at = field;
    auto pick = [](World &w, std::mt19937 &r) -> void * {
        switch (r() % 3) {
        case 0: return nullptr;
        case 1: return w.At(kCountedA);
        default: return w.At(kCountedB);
        }
    };
    auto prepare = Prepare([pick](World &w, std::mt19937 &r) {
        w.Put<void *>(at, pick(w, r));
        gArg[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(r() % 4 ? pick(w, r) : w.Get<void *>(at)));
    });
    tsworld::gPointerCells = {field};
    tsworld::Compare(
        ctx, name, 400, prepare, [original](World &w) { return original(w.data, gArg[0]), 0u; },
        [ours](World &w) { return ours(Object(w), reinterpret_cast<void *>(static_cast<uintptr_t>(gArg[0]))), 0u; });
    tsworld::gPointerCells.clear();
}

} // namespace

DIFF_TEST(TSObject_SetUnidentified23C, 0x53d940)
{
    CompareCountedSet(ctx, "SetUnidentified23C", 0x53d940, 0x23c,
                      [](cTSObject *o, void *p) { o->cTSObject::SetUnidentified23C(static_cast<cIGZUnknown *>(p)); });
}

DIFF_TEST(TSObject_SetObjectInfo, 0x53dad0)
{
    CompareCountedSet(ctx, "SetObjectInfo", 0x53dad0, 0x240,
                      [](cTSObject *o, void *p) { o->cTSObject::SetObjectInfo(static_cast<cITSObjectSelector *>(p)); });
}

DIFF_TEST(TSObject_GetAttributeTable, 0x52f970)
{
    ComparePointerGetter(ctx, "GetAttributeTable", 0x52f970, [](cTSObject *o) -> const void * { return o->cTSObject::GetAttributeTable(); });
}

DIFF_TEST(TSObject_GetSlot, 0x530740)
{
    const Fn1 original = ctx.Original<Fn1>(0x530740);
    auto prepare = Prepare([](World &, std::mt19937 &r) {
        const uint32_t odd[] = {0x80000000u, 0x7fffffffu, ~0u, 0x10000u};
        gArg[0] = r() % 8 ? static_cast<uint32_t>(static_cast<int32_t>(r() % 16) - 3) : odd[r() % std::size(odd)];
    });
    tsworld::Compare(
        ctx, "GetSlot", 3000, prepare, [original](World &w) { return RelWord(original(w.data, gArg[0])); },
        [](World &w) { return Rel(Object(w)->cTSObject::GetSlot(static_cast<int32_t>(gArg[0]))); });
}

DIFF_TEST(TSObject_HasLinkedObject, 0x533b20)
{
    // The container word is zero in a third of the worlds.
    const Fn0 original = ctx.Original<Fn0>(0x533b20);
    auto prepare = Prepare([](World &w, std::mt19937 &r) {
        if (r() % 3 == 0) w.Put<uint16_t>(0x0aa, 0);
    });
    tsworld::Compare(
        ctx, "HasLinkedObject", 400, prepare, [original](World &w) { return original(w.data) & 0xffu; },
        [](World &w) -> uint32_t { return Object(w)->cTSObject::HasLinkedObject(); });
}

DIFF_TEST(TSObject_GetContainerId, 0x52f8a0)
{
    CompareGetter(ctx, "GetContainerId", 0x52f8a0, 0xffffu, [](cTSObject *o) -> uint32_t { return static_cast<uint16_t>(o->cTSObject::GetContainerId()); });
}

DIFF_TEST(TSObject_GetContainerSlot, 0x52f830)
{
    CompareGetter(ctx, "GetContainerSlot", 0x52f830, 0xffffu, [](cTSObject *o) -> uint32_t { return static_cast<uint16_t>(o->cTSObject::GetContainerSlot()); });
}

DIFF_TEST(TSObject_GetTileBytes, 0x542660)
{
    const Fn1 original = ctx.Original<Fn1>(0x542660);
    tsworld::Compare(
        ctx, "GetTileBytes", 200, Prepare(Nothing), [original](World &w) { return RelWord(original(w.data, OutArg(w))); },
        [](World &w) { return Rel(Object(w)->cTSObject::GetTileBytes(w.At(kOut))); });
}

DIFF_TEST(TSObject_ForwardsPrimitives, 0x533c30)
{
    CompareGetter(ctx, "ForwardsPrimitives", 0x533c30, 0xffu, [](cTSObject *o) -> uint32_t { return o->cTSObject::ForwardsPrimitives(); });
}

DIFF_TEST(TSObject_GetCastsShadow, 0x531240)
{
    CompareGetter(ctx, "GetCastsShadow", 0x531240, 0xffu, [](cTSObject *o) -> uint32_t { return o->cTSObject::GetCastsShadow(); });
}

DIFF_TEST(TSObject_GetOwnerId, 0x542c10)
{
    CompareGetter(ctx, "GetOwnerId", 0x542c10, 0xffffu, [](cTSObject *o) -> uint32_t { return o->cTSObject::GetOwnerId(); });
}

DIFF_TEST(TSObject_GetOwnerData, 0x542690)
{
    CompareGetter(ctx, "GetOwnerData", 0x542690, ~0u, [](cTSObject *o) { return o->cTSObject::GetOwnerData(); });
}

DIFF_TEST(TSObject_GetFlagsWord, 0x52f9b0)
{
    CompareGetter(ctx, "GetFlagsWord", 0x52f9b0, 0xffffu, [](cTSObject *o) -> uint32_t { return o->cTSObject::GetFlagsWord(); });
}

DIFF_TEST(TSObject_GetPlacementFlags, 0x542ca0)
{
    CompareGetter(ctx, "GetPlacementFlags", 0x542ca0, 0xffffu, [](cTSObject *o) -> uint32_t { return o->cTSObject::GetPlacementFlags(); });
}
