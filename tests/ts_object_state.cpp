// Differential tests for cTSObject's flag, count and state queries (src/ts/cTSObjectState.cpp). Each case builds the
// same random world twice (tests/ts_object_world.h) with the object's own slots, its function table and its frame
// resume service as fakes, and compares return value, recorded calls and changed bytes. Bool answers compare in al
// only; byte answers in al.
#include "ts_object_world.h"

#include <cstdint>

namespace {

using tsworld::Note;
using tsworld::Rel;
using tsworld::RelWord;
using tsworld::World;

// Where the objects the object's fields point at live in the world.
constexpr size_t kFunctionTable = 0x1000;
constexpr size_t kService = 0x1010;
constexpr size_t kRoutingSlots = 0x1100;

// What the fakes answer, chosen per case.
uint32_t gKind = 0;
uint32_t gFlagsWord = 0;
uint32_t gPlacementFlags = 0;
uint32_t gAttribute = 0;
uint32_t gAttribute67 = 0;
uint32_t gTreeId = 0;
void *gHelper = nullptr;
uint32_t gArg = 0;

uint32_t __fastcall GetAttributeFake(void *self, void *, uint32_t index)
{
    Note(13, self, index);
    return gAttribute ^ (index << 20);
}

void *__fastcall GetFunctionTableFake(void *self, void *)
{
    Note(91, self);
    return tsworld::gWorld->At(kFunctionTable);
}

// Each call answers a different kind, so a slot asking twice sees two answers.
uint32_t __fastcall ObjectKindFake(void *self, void *)
{
    Note(98, self);
    const uint32_t kind = gKind & 0xff;
    gKind = (gKind >> 8) | (kind << 24);
    return kind;
}

uint32_t __fastcall GetFlagsWordFake(void *self, void *)
{
    Note(152, self);
    return gFlagsWord;
}

uint32_t __fastcall GetPlacementFlagsFake(void *self, void *)
{
    Note(153, self);
    return gPlacementFlags;
}

uint32_t __fastcall GetAttribute67Fake(void *self, void *)
{
    Note(154, self);
    return gAttribute67;
}

uint32_t __fastcall GetTreeIdFake(void *self, void *, uint32_t entry)
{
    Note(8, self, entry);
    return gTreeId ^ (entry << 16);
}

uint32_t __fastcall GetFalseTreeIdFake(void *self, void *, uint32_t entry)
{
    Note(9, self, entry);
    return ~gTreeId ^ (entry << 16);
}

void *__fastcall GetFrameResumeHelperFake(void *self, void *)
{
    Note(6, self);
    return gHelper;
}

void *gObjectVt[360];
void *gFunctionTableVt[12];
void *gServiceVt[8];

template <typename Fn> void Set(void **vtable, size_t slot, Fn fn)
{
    vtable[slot] = reinterpret_cast<void *>(fn);
}

struct VtableSetup {
    VtableSetup()
    {
        Set(gObjectVt, 13, &GetAttributeFake);
        Set(gObjectVt, 91, &GetFunctionTableFake);
        Set(gObjectVt, 98, &ObjectKindFake);
        Set(gObjectVt, 152, &GetFlagsWordFake);
        Set(gObjectVt, 153, &GetPlacementFlagsFake);
        Set(gObjectVt, 154, &GetAttribute67Fake);
        Set(gFunctionTableVt, 8, &GetTreeIdFake);
        Set(gFunctionTableVt, 9, &GetFalseTreeIdFake);
        Set(gServiceVt, 6, &GetFrameResumeHelperFake);
    }
} const gVtableSetup;

// A kind near the ones the queries name (2, 8, 9, 10, 12), or any byte.
uint32_t PickKind(std::mt19937 &r)
{
    static constexpr uint8_t kKinds[] = {2, 8, 9, 10, 12, 0, 11};
    return r() % 4 ? kKinds[r() % 7] : r() & 0xff;
}

// The data words stay random, so every flag bit is set on about half the cases; the words whose sign or zero matters
// are zeroed or made negative on some.
void Build(World &w, uint32_t seed)
{
    std::mt19937 r = tsworld::Randomize(w, seed);
    w.Put<void *>(0x000, gObjectVt);
    w.Put<void *>(kFunctionTable, gFunctionTableVt);
    w.Put<void *>(kService, gServiceVt);
    w.Link(0x048, kService); // mTreeSim.mServiceC

    for (const size_t word : {0x0d8u, 0x154u}) { // data words 0x19 and 0x57
        switch (r() % 4) {
        case 0: w.Put<uint16_t>(word, 0); break;
        case 1: w.Put<uint16_t>(word, static_cast<uint16_t>(r() | 0x8000)); break;
        default: break;
        }
    }

    // The routing slot vector: begin, end, capacity.
    const uint32_t slots = r() % 7;
    w.Link(0x254, kRoutingSlots);
    w.Link(0x258, kRoutingSlots + 4 * slots);
    w.Link(0x25c, kRoutingSlots + 4 * (slots + r() % 3));

    gKind = 0;
    for (int i = 0; i < 4; ++i) gKind |= PickKind(r) << (8 * i);
    gFlagsWord = r();
    gPlacementFlags = r();
    gAttribute = r();
    gAttribute67 = r();
    // A third of the cases have no true tree (low word 0) or no false tree (low word 0xffff, so ~gTreeId has low word
    // 0), each under a random high word.
    gTreeId = r() % 3 ? r() : (r() & 0xffff0000u) | (r() % 2 ? 0xffffu : 0u);
    gHelper = r() % 2 ? w.At(0x1020) : nullptr;
    gArg = r();
}

using Fn0 = uint32_t(__thiscall *)(void *);
using Fn1 = uint32_t(__thiscall *)(void *, uint32_t);

// A slot with no arguments, its answer compared under `mask`.
void CompareGetter(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t mask, uint32_t (*ours)(cTSObject *))
{
    const Fn0 original = ctx.Original<Fn0>(rva);
    tsworld::Compare(
        ctx, name, 600, Build, [original, mask](World &w) { return original(w.data) & mask; },
        [ours, mask](World &w) { return ours(w.Object()) & mask; });
}

// A one-argument slot, its answer compared under `mask`; `prepareArg` picks the argument.
void CompareGetter1(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t mask,
                    uint32_t (*ours)(cTSObject *, uint32_t), uint32_t (*pickArg)(std::mt19937 &))
{
    const Fn1 original = ctx.Original<Fn1>(rva);
    auto prepare = [pickArg](World &w, uint32_t seed) {
        Build(w, seed);
        std::mt19937 r(seed * 40503u + 17);
        gArg = pickArg(r);
    };
    tsworld::Compare(
        ctx, name, 600, prepare, [original, mask](World &w) { return original(w.data, gArg) & mask; },
        [ours, mask](World &w) { return ours(w.Object(), gArg) & mask; });
}

uint32_t AnyWord(std::mt19937 &r)
{
    return r();
}

// A bool argument: 0 or 1 in the low byte under random high bytes.
uint32_t BoolArg(std::mt19937 &r)
{
    return (r() & 0xffffff00u) | (r() % 2);
}

// An index mostly near the routing slot range (negative and past the end included).
uint32_t NearIndex(std::mt19937 &r)
{
    return r() % 4 ? static_cast<uint32_t>(static_cast<int32_t>(r() % 12) - 3) : r();
}

} // namespace

#define TSOBJECT_BOOL_GETTER(Name, Rva)                                                                               \
    DIFF_TEST(TSObject_##Name, Rva)                                                                                    \
    {                                                                                                                  \
        CompareGetter(ctx, #Name, Rva, 0xffu, [](cTSObject *o) -> uint32_t { return o->cTSObject::Name(); });          \
    }

TSOBJECT_BOOL_GETTER(NotifiesWorldOnUnplace, 0x5312a0)
TSOBJECT_BOOL_GETTER(IsAttribute8Bit13Set, 0x52ddb0)
TSOBJECT_BOOL_GETTER(IsAttribute28Bit11Set, 0x52f0a0)
TSOBJECT_BOOL_GETTER(IsAttribute28Bit10Set, 0x52de70)
TSOBJECT_BOOL_GETTER(IsAttribute28Bit9Set, 0x53d330)
TSOBJECT_BOOL_GETTER(IsAttribute28Bit6Set, 0x534b50)
TSOBJECT_BOOL_GETTER(IsAttribute28Bit8Set, 0x52e0e0)
TSOBJECT_BOOL_GETTER(IsAttribute62Bit2Set, 0x53dc10)
TSOBJECT_BOOL_GETTER(IsAttribute62Bit4Set, 0x533d50)
TSOBJECT_BOOL_GETTER(IsAttribute62Bit5Set, 0x533d60)
TSOBJECT_BOOL_GETTER(IsSnowExemptFlag, 0x533cb0)
TSOBJECT_BOOL_GETTER(UnidentifiedSlot144, 0x541680)
TSOBJECT_BOOL_GETTER(HasSiteFlag12, 0x542610)
TSOBJECT_BOOL_GETTER(LacksSiteFlag12, 0x542620)
TSOBJECT_BOOL_GETTER(HasPlacementFlag12, 0x546a70)
TSOBJECT_BOOL_GETTER(UnidentifiedSlot189, 0x5432b0)
TSOBJECT_BOOL_GETTER(IsKind8Or9B, 0x541860)
TSOBJECT_BOOL_GETTER(HasTree6, 0x544f40)
TSOBJECT_BOOL_GETTER(IsIdle, 0x52de30)
TSOBJECT_BOOL_GETTER(NeedsRouteUpdate, 0x542fb0)
TSOBJECT_BOOL_GETTER(IsWalkPending, 0x533c90)

#undef TSOBJECT_BOOL_GETTER

DIFF_TEST(TSObject_GetAttribute67, 0x542b40)
{
    CompareGetter(ctx, "GetAttribute67", 0x542b40, 0xffffu,
                  [](cTSObject *o) -> uint32_t { return o->cTSObject::GetAttribute67(); });
}

DIFF_TEST(TSObject_CountPlacementCorners, 0x543490)
{
    CompareGetter(ctx, "CountPlacementCorners", 0x543490, ~0u,
                  [](cTSObject *o) { return static_cast<uint32_t>(o->cTSObject::CountPlacementCorners()); });
}

DIFF_TEST(TSObject_CountPlacementSegmentsB, 0x543440)
{
    CompareGetter(ctx, "CountPlacementSegmentsB", 0x543440, ~0u,
                  [](cTSObject *o) { return static_cast<uint32_t>(o->cTSObject::CountPlacementSegmentsB()); });
}

DIFF_TEST(TSObject_GetFootprintTileCount, 0x5433f0)
{
    CompareGetter(ctx, "GetFootprintTileCount", 0x5433f0, ~0u,
                  [](cTSObject *o) { return static_cast<uint32_t>(o->cTSObject::GetFootprintTileCount()); });
}

DIFF_TEST(TSObject_CountAttribute67LowBits, 0x5432c0)
{
    CompareGetter(ctx, "CountAttribute67LowBits", 0x5432c0, ~0u,
                  [](cTSObject *o) { return static_cast<uint32_t>(o->cTSObject::CountAttribute67LowBits()); });
}

DIFF_TEST(TSObject_GetKindRank, 0x5aebd0)
{
    CompareGetter(ctx, "GetKindRank", 0x5aebd0, ~0u,
                  [](cTSObject *o) { return static_cast<uint32_t>(o->cTSObject::GetKindRank()); });
}

DIFF_TEST(TSObject_GetRoutingSlotCount, 0x533fe0)
{
    CompareGetter(ctx, "GetRoutingSlotCount", 0x533fe0, ~0u, [](cTSObject *o) { return o->cTSObject::GetRoutingSlotCount(); });
}

DIFF_TEST(TSObject_IsBusy, 0x52df00)
{
    CompareGetter1(
        ctx, "IsBusy", 0x52df00, 0xffu,
        [](cTSObject *o, uint32_t queued) -> uint32_t { return o->cTSObject::IsBusy((queued & 0xff) != 0); }, BoolArg);
}

DIFF_TEST(TSObject_HasFalseTree, 0x533b00)
{
    CompareGetter1(
        ctx, "HasFalseTree", 0x533b00, 0xffu, [](cTSObject *o, uint32_t i) -> uint32_t { return o->cTSObject::HasFalseTree(i); },
        AnyWord);
}

DIFF_TEST(TSObject_GetRoutingSlot, 0x5309d0)
{
    const Fn1 original = ctx.Original<Fn1>(0x5309d0);
    auto prepare = [](World &w, uint32_t seed) {
        Build(w, seed);
        std::mt19937 r(seed * 40503u + 11);
        gArg = NearIndex(r);
    };
    tsworld::Compare(
        ctx, "GetRoutingSlot", 600, prepare, [original](World &w) { return RelWord(original(w.data, gArg)); },
        [](World &w) { return Rel(w.Object()->cTSObject::GetRoutingSlot(static_cast<int32_t>(gArg))); });
}

DIFF_TEST(TSObject_SetWalkPending, 0x53da20)
{
    // The flag is a byte: the original stores the argument's low byte.
    const Fn1 original = ctx.Original<Fn1>(0x53da20);
    tsworld::Compare(
        ctx, "SetWalkPending", 200, Build, [original](World &w) { return original(w.data, gArg), 0u; },
        [](World &w) { return w.Object()->cTSObject::SetWalkPending(static_cast<uint8_t>(gArg)), 0u; });
}
