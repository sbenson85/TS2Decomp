// Differential tests for cTSObject's queries (src/ts/cTSObjectQuery.cpp): model slots, the selector's tables, the kind
// and data-word tests and the animation temp state. Each case builds the same random world twice
// (tests/ts_object_world.h) with the objects the slot reaches set up as fakes, and compares return value, recorded
// calls and changed bytes. Bool answers compare in al only; a bool argument passed on is compared in its low byte.
#include "ts_object_world.h"

#include <cstdint>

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
constexpr size_t kMaster = 0x1040;
constexpr size_t kFunctionTable = 0x1050;
constexpr size_t kTreeTable = 0x1060;
constexpr size_t kOwnTable = 0x1070;
constexpr size_t kEntries = 0x1100; // kMaxEntries entries, 0x10 apart
constexpr size_t kModelSlots = 0x1200;
constexpr size_t kMaxEntries = 8;

// What the fakes answer, chosen per case.
uint32_t gKind = 0;
uint32_t gObjectKey = 0;
uint32_t gRet = 0;
uint32_t gRetField = 0;
uint32_t gRetBool[4];
int32_t gEntryCount = 0;
uint32_t gEntryDebug[kMaxEntries];
uint32_t gEntryNoAutonomy[kMaxEntries];
void *gFound = nullptr;
void *gTable = nullptr;
uint32_t gArg = 0;

// The object's own slots the queries call.
void *__fastcall GetInteractionTableFake(void *self, void *, uint32_t notify)
{
    Note(87, self, notify & 0xffu);
    return gTable;
}

void *__fastcall GetFunctionTableFake(void *self, void *)
{
    Note(91, self);
    return tsworld::gWorld->At(kFunctionTable);
}

uint32_t __fastcall GetObjectKeyFake(void *self, void *)
{
    Note(95, self);
    return gObjectKey;
}

uint32_t __fastcall ObjectKindFake(void *self, void *)
{
    Note(98, self);
    return gKind;
}

uint32_t __fastcall ForwardsPrimitivesFake(void *self, void *)
{
    Note(104, self);
    return gRetBool[0];
}

uint32_t __fastcall GetAttribute29Or69Fake(void *self, void *)
{
    Note(111, self);
    return gRet;
}

uint32_t __fastcall GetDefinitionField45Fake(void *self, void *)
{
    Note(115, self);
    return gRetField;
}

uint32_t __fastcall HasAttributeFFake(void *self, void *)
{
    Note(133, self);
    return gRetBool[1];
}

uint32_t __fastcall IsKind8WithPlacementFlags50Fake(void *self, void *)
{
    Note(309, self);
    return gRetBool[2];
}

uint32_t __fastcall ModelHasPostTransformFake(void *self, void *)
{
    Note(326, self);
    return gRetBool[3];
}

// The definition answers a field from its index, so each field read shows in the answer.
int32_t __fastcall GetFieldFake(void *self, void *, uint32_t field)
{
    Note(3, self, field);
    return static_cast<int32_t>((gRetField >> (field & 31)) & 1 ? gRetField ^ field : 0);
}

int32_t __fastcall GetWordFieldFake(void *self, void *, uint32_t field)
{
    Note(5, self, field);
    return static_cast<int32_t>(gRetField ^ field);
}

// The selector: its definition, behaviour, function table, master, tree table and source file.
void *__fastcall GetDefinitionFake(void *self, void *)
{
    Note(4, self);
    return tsworld::gWorld->At(kDefinition);
}

void *__fastcall GetBehaviorFake(void *self, void *)
{
    Note(18, self);
    return tsworld::gWorld->At(0x700);
}

void *__fastcall SelectorFunctionTableFake(void *self, void *)
{
    Note(22, self);
    return tsworld::gWorld->At(0x710);
}

void *__fastcall GetMasterFake(void *self, void *)
{
    Note(27, self);
    return tsworld::gWorld->At(kMaster);
}

void *__fastcall GetTreeTableFake(void *self, void *, uint32_t notify)
{
    Note(29, self, notify & 0xffu);
    return tsworld::gWorld->At(kTreeTable);
}

void *__fastcall GetSourceFileRefFake(void *self, void *)
{
    Note(67, self);
    return tsworld::gWorld->At(0x720);
}

uint32_t __fastcall GetTreeIdFake(void *self, void *, uint32_t entry)
{
    Note(8, self, entry);
    return gRet ^ entry;
}

uint32_t __fastcall GetFalseTreeIdFake(void *self, void *, uint32_t entry)
{
    Note(9, self, entry);
    return ~gRet ^ entry;
}

void *__fastcall GetObjectDefTableFake(void *self, void *)
{
    Note(24, self);
    return tsworld::gWorld->At(kDefTable);
}

void *__fastcall FindMasterFake(void *self, void *, void *selector)
{
    Note(22, self, Rel(selector));
    return gFound;
}

uint32_t __fastcall GetCountFake(void *self, void *)
{
    Note(9, self);
    return static_cast<uint32_t>(gEntryCount);
}

void *__fastcall GetEntryFake(void *self, void *, uint32_t index)
{
    Note(12, self, index);
    return tsworld::gWorld->At(kEntries + 0x10 * (index % kMaxEntries));
}

size_t EntryIndex(void *self)
{
    return (static_cast<uint8_t *>(self) - tsworld::gWorld->At(kEntries)) / 0x10;
}

uint32_t __fastcall GetDebugOnlyFake(void *self, void *)
{
    Note(39, self);
    return gEntryDebug[EntryIndex(self)];
}

uint32_t __fastcall IsAutonomyDisabledFake(void *self, void *)
{
    Note(43, self);
    return gEntryNoAutonomy[EntryIndex(self)];
}

void *gObjectVt[330];
void *gDefinitionVt[8];
void *gSelectorVt[70];
void *gFunctionTableVt[12];
void *gGlobalsVt[26];
void *gDefTableVt[24];
void *gTreeTableVt[14];
void *gEntryVt[44];

template <typename Fn> void Set(void **vtable, size_t slot, Fn fn)
{
    vtable[slot] = reinterpret_cast<void *>(fn);
}

struct VtableSetup {
    VtableSetup()
    {
        Set(gObjectVt, 87, &GetInteractionTableFake);
        Set(gObjectVt, 91, &GetFunctionTableFake);
        Set(gObjectVt, 95, &GetObjectKeyFake);
        Set(gObjectVt, 98, &ObjectKindFake);
        Set(gObjectVt, 104, &ForwardsPrimitivesFake);
        Set(gObjectVt, 111, &GetAttribute29Or69Fake);
        Set(gObjectVt, 115, &GetDefinitionField45Fake);
        Set(gObjectVt, 133, &HasAttributeFFake);
        Set(gObjectVt, 309, &IsKind8WithPlacementFlags50Fake);
        Set(gObjectVt, 326, &ModelHasPostTransformFake);
        Set(gDefinitionVt, 3, &GetFieldFake);
        Set(gDefinitionVt, 5, &GetWordFieldFake);
        Set(gSelectorVt, 4, &GetDefinitionFake);
        Set(gSelectorVt, 18, &GetBehaviorFake);
        Set(gSelectorVt, 22, &SelectorFunctionTableFake);
        Set(gSelectorVt, 27, &GetMasterFake);
        Set(gSelectorVt, 29, &GetTreeTableFake);
        Set(gSelectorVt, 67, &GetSourceFileRefFake);
        Set(gFunctionTableVt, 8, &GetTreeIdFake);
        Set(gFunctionTableVt, 9, &GetFalseTreeIdFake);
        Set(gGlobalsVt, 24, &GetObjectDefTableFake);
        Set(gDefTableVt, 22, &FindMasterFake);
        Set(gTreeTableVt, 9, &GetCountFake);
        Set(gTreeTableVt, 12, &GetEntryFake);
        Set(gEntryVt, 39, &GetDebugOnlyFake);
        Set(gEntryVt, 43, &IsAutonomyDisabledFake);
    }
} const gVtableSetup;

// A bool answer: 0 or 1 in al under random high bytes.
uint32_t BoolRet(std::mt19937 &r)
{
    return (r() & 0xffffff00u) | (r() % 2);
}

// The world every case starts from. The data words stay random, so every flag bit is set on about half the cases;
// the words whose sign or zero matters are zeroed on some.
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
    w.Put<void *>(kSelector, gSelectorVt);
    w.Put<void *>(kMaster, gSelectorVt);
    w.Link(0x240, kSelector);
    w.Put<void *>(kFunctionTable, gFunctionTableVt);
    w.Put<void *>(kTreeTable, gTreeTableVt);
    w.Put<void *>(kOwnTable, gTreeTableVt);
    if (r() % 2) w.Link(0x244, kOwnTable);
    else w.Put<void *>(0x244, nullptr);
    for (size_t i = 0; i < kMaxEntries; ++i) {
        w.Put<void *>(kEntries + 0x10 * i, gEntryVt);
        gEntryDebug[i] = r() % 3 ? BoolRet(r) & ~1u : BoolRet(r);
        gEntryNoAutonomy[i] = r() % 3 ? BoolRet(r) & ~1u : BoolRet(r);
    }
    gEntryCount = static_cast<int32_t>(r() % 9) - 1;
    if (r() % 8 == 0) gEntryCount = -static_cast<int32_t>(r() % 0x10000);

    // The model slot vector: begin, end, capacity.
    const uint32_t models = r() % 7;
    w.Link(0x260, kModelSlots);
    w.Link(0x264, kModelSlots + 4 * models);
    w.Link(0x268, kModelSlots + 4 * (models + r() % 3));

    // The animation temp state: the saved flag clear on half the cases.
    if (r() % 2) w.Put<uint8_t>(0x280, 0);
    for (const size_t word : {0x0c4u, 0x0f4u, 0x11eu}) // data words 0xf, 0x27, 0x3c
        if (r() % 3 == 0) w.Put<uint16_t>(word, 0);
    if (r() % 3 == 0) w.Put<uint16_t>(0x0f4, static_cast<uint16_t>(r() % 3)); // word 0x27 near zero

    gKind = r() % 4 ? r() % 11 : r();
    switch (r() % 3) {
    case 0: gObjectKey = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(w.data)); break;
    case 1: gObjectKey = r(); break;
    default: gObjectKey = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(w.data)) + (r() % 2 ? 4 : 0); break;
    }
    gRet = r();
    gRetField = r() % 3 ? r() : 0;
    for (uint32_t &b : gRetBool) b = BoolRet(r);
    gFound = r() % 3 ? w.At(kMaster) : nullptr;
    gTable = r() % 4 ? w.At(kTreeTable) : nullptr;
    gArg = r();
}

using Fn0 = uint32_t(__thiscall *)(void *);
using Fn1 = uint32_t(__thiscall *)(void *, uint32_t);

cTSObject *Object(World &w)
{
    return w.Object();
}

// A value-returning slot with no arguments, compared under `mask`.
void CompareGetter(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t mask, uint32_t (*ours)(cTSObject *))
{
    const Fn0 original = ctx.Original<Fn0>(rva);
    tsworld::Compare(
        ctx, name, 1500, Build, [original, mask](World &w) { return original(w.data) & mask; },
        [ours, mask](World &w) { return ours(Object(w)) & mask; });
}

// A pointer-returning slot with no arguments; the pointer compares as an offset.
void ComparePointerGetter(difftest::Context &ctx, const char *name, uint32_t rva, const void *(*ours)(cTSObject *))
{
    const Fn0 original = ctx.Original<Fn0>(rva);
    tsworld::Compare(
        ctx, name, 400, Build, [original](World &w) { return RelWord(original(w.data)); },
        [ours](World &w) { return Rel(ours(Object(w))); });
}

// A one-argument slot returning a word.
void CompareGetter1(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t (*ours)(cTSObject *, uint32_t))
{
    const Fn1 original = ctx.Original<Fn1>(rva);
    tsworld::Compare(
        ctx, name, 400, Build, [original](World &w) { return original(w.data, gArg); },
        [ours](World &w) { return ours(Object(w), gArg); });
}

// An index argument: mostly near the model slot range (negative and past the end included).
void CompareIndexedPointer(difftest::Context &ctx, const char *name, uint32_t rva,
                           const void *(*ours)(cTSObject *, uint32_t))
{
    const Fn1 original = ctx.Original<Fn1>(rva);
    auto prepare = [](World &w, uint32_t seed) {
        Build(w, seed);
        std::mt19937 r(seed * 40503u + 11);
        gArg = r() % 4 ? static_cast<uint32_t>(static_cast<int32_t>(r() % 12) - 3) : r();
    };
    tsworld::Compare(
        ctx, name, 1500, prepare, [original](World &w) { return RelWord(original(w.data, gArg)); },
        [ours](World &w) { return Rel(ours(Object(w), gArg)); });
}

void CompareAction(difftest::Context &ctx, const char *name, uint32_t rva, void (*ours)(cTSObject *))
{
    const Fn0 original = ctx.Original<Fn0>(rva);
    tsworld::Compare(
        ctx, name, 400, Build, [original](World &w) { return original(w.data), 0u; },
        [ours](World &w) { return ours(Object(w)), 0u; });
}

} // namespace

DIFF_TEST(TSObject_GetModelSlotCount, 0x533fd0)
{
    CompareGetter(ctx, "GetModelSlotCount", 0x533fd0, ~0u, [](cTSObject *o) { return o->cTSObject::GetModelSlotCount(); });
}

DIFF_TEST(TSObject_GetModelSlot, 0x530be0)
{
    CompareIndexedPointer(ctx, "GetModelSlot", 0x530be0, [](cTSObject *o, uint32_t i) -> const void * {
        return o->cTSObject::GetModelSlot(static_cast<int32_t>(i));
    });
}

DIFF_TEST(TSObject_GetInteractionTable, 0x530c70)
{
    // The notify flag is a bool: 0 or 1 in the low byte, random high bytes (the original passes that byte on unchanged;
    // the test asks no more than a C++ bool can hold); the selector sees the low byte.
    const Fn1 original = ctx.Original<Fn1>(0x530c70);
    auto prepare = [](World &w, uint32_t seed) {
        Build(w, seed);
        gArg = (gArg & 0xffffff00u) | (seed & 1u);
    };
    tsworld::Compare(
        ctx, "GetInteractionTable", 1500, prepare, [original](World &w) { return RelWord(original(w.data, gArg)); },
        [](World &w) { return Rel(Object(w)->cTSObject::GetInteractionTable((gArg & 0xffu) != 0)); });
}

DIFF_TEST(TSObject_GetTreeOwner, 0x52f0e0)
{
    ComparePointerGetter(ctx, "GetTreeOwner", 0x52f0e0, [](cTSObject *o) -> const void * { return o->cTSObject::GetTreeOwner(); });
}

DIFF_TEST(TSObject_GetSourceFileRef, 0x530a00)
{
    ComparePointerGetter(ctx, "GetSourceFileRef", 0x530a00,
                         [](cTSObject *o) -> const void * { return o->cTSObject::GetSourceFileRef(); });
}

DIFF_TEST(TSObject_GetFunctionTable, 0x52f9c0)
{
    ComparePointerGetter(ctx, "GetFunctionTable", 0x52f9c0,
                         [](cTSObject *o) -> const void * { return o->cTSObject::GetFunctionTable(); });
}

DIFF_TEST(TSObject_GetEntryTreeId, 0x530c60)
{
    CompareGetter1(ctx, "GetEntryTreeId", 0x530c60, [](cTSObject *o, uint32_t e) { return o->cTSObject::GetEntryTreeId(e); });
}

DIFF_TEST(TSObject_GetEntryFalseTreeId, 0x52f7c0)
{
    CompareGetter1(ctx, "GetEntryFalseTreeId", 0x52f7c0,
                   [](cTSObject *o, uint32_t e) { return o->cTSObject::GetEntryFalseTreeId(e); });
}

DIFF_TEST(TSObject_GetMasterDefinitionField3D, 0x542b10)
{
    CompareGetter(ctx, "GetMasterDefinitionField3D", 0x542b10, ~0u,
                  [](cTSObject *o) { return static_cast<uint32_t>(o->cTSObject::GetMasterDefinitionField3D()); });
}

DIFF_TEST(TSObject_IsKind8Or9, 0x533cc0)
{
    CompareGetter(ctx, "IsKind8Or9", 0x533cc0, 0xffu, [](cTSObject *o) -> uint32_t { return o->cTSObject::IsKind8Or9(); });
}

DIFF_TEST(TSObject_IsKind5Object, 0x533ca0)
{
    CompareGetter(ctx, "IsKind5Object", 0x533ca0, 0xffu, [](cTSObject *o) -> uint32_t { return o->cTSObject::IsKind5Object(); });
}

DIFF_TEST(TSObject_IsKind2Object, 0x533c80)
{
    CompareGetter(ctx, "IsKind2Object", 0x533c80, 0xffu, [](cTSObject *o) -> uint32_t { return o->cTSObject::IsKind2Object(); });
}

DIFF_TEST(TSObject_IsKind9OrAttributeFlag400, 0x531270)
{
    CompareGetter(ctx, "IsKind9OrAttributeFlag400", 0x531270, 0xffu,
                  [](cTSObject *o) -> uint32_t { return o->cTSObject::IsKind9OrAttributeFlag400(); });
}

DIFF_TEST(TSObject_HasFlag0OrAttribute28Bit12, 0x533c50)
{
    CompareGetter(ctx, "HasFlag0OrAttribute28Bit12", 0x533c50, 0xffu,
                  [](cTSObject *o) -> uint32_t { return o->cTSObject::HasFlag0OrAttribute28Bit12(); });
}

DIFF_TEST(TSObject_SaveAnimationTempState, 0x53d660)
{
    CompareAction(ctx, "SaveAnimationTempState", 0x53d660, [](cTSObject *o) { o->cTSObject::SaveAnimationTempState(); });
}

DIFF_TEST(TSObject_RestoreAnimationTempState, 0x53d220)
{
    CompareAction(ctx, "RestoreAnimationTempState", 0x53d220, [](cTSObject *o) { o->cTSObject::RestoreAnimationTempState(); });
}

DIFF_TEST(TSObject_UnidentifiedSlot107, 0x531160)
{
    CompareGetter(ctx, "UnidentifiedSlot107", 0x531160, 0xffu,
                  [](cTSObject *o) -> uint32_t { return o->cTSObject::UnidentifiedSlot107(); });
}

DIFF_TEST(TSObject_GetAttribute29Or69, 0x5309a0)
{
    CompareGetter(ctx, "GetAttribute29Or69", 0x5309a0, ~0u,
                  [](cTSObject *o) { return static_cast<uint32_t>(o->cTSObject::GetAttribute29Or69()); });
}

DIFF_TEST(TSObject_GetScaledAttribute29Or69, 0x52f8d0)
{
    CompareGetter(ctx, "GetScaledAttribute29Or69", 0x52f8d0, ~0u,
                  [](cTSObject *o) { return static_cast<uint32_t>(o->cTSObject::GetScaledAttribute29Or69()); });
}

DIFF_TEST(TSObject_GetRugMaterialKind, 0x530bc0)
{
    CompareGetter(ctx, "GetRugMaterialKind", 0x530bc0, 0xffffu,
                  [](cTSObject *o) -> uint32_t { return o->cTSObject::GetRugMaterialKind(); });
}

DIFF_TEST(TSObject_HasAutonomousInteractions, 0x52e050)
{
    CompareGetter(ctx, "HasAutonomousInteractions", 0x52e050, 0xffu,
                  [](cTSObject *o) -> uint32_t { return o->cTSObject::HasAutonomousInteractions(); });
}

DIFF_TEST(TSObject_GetDefinitionField45, 0x52f0f0)
{
    CompareGetter(ctx, "GetDefinitionField45", 0x52f0f0, ~0u,
                  [](cTSObject *o) { return static_cast<uint32_t>(o->cTSObject::GetDefinitionField45()); });
}

DIFF_TEST(TSObject_ShouldDeleteOnLotReset, 0x533b30)
{
    CompareGetter(ctx, "ShouldDeleteOnLotReset", 0x533b30, 0xffu,
                  [](cTSObject *o) -> uint32_t { return o->cTSObject::ShouldDeleteOnLotReset(); });
}

DIFF_TEST(TSObject_HasDefinitionFields27Or28Or45, 0x533be0)
{
    // The original does not check the definition, so every case has one.
    const Fn0 original = ctx.Original<Fn0>(0x533be0);
    auto prepare = [](World &w, uint32_t seed) {
        Build(w, seed);
        w.Link(0x238, kDefinition);
    };
    tsworld::Compare(
        ctx, "HasDefinitionFields27Or28Or45", 1500, prepare, [original](World &w) { return original(w.data) & 0xffu; },
        [](World &w) -> uint32_t { return Object(w)->cTSObject::HasDefinitionFields27Or28Or45(); });
}

DIFF_TEST(TSObject_HasSlotFlag1A, 0x533ae0)
{
    // The tree id's low word decides; clear it on some cases.
    const Fn0 original = ctx.Original<Fn0>(0x533ae0);
    auto prepare = [](World &w, uint32_t seed) {
        Build(w, seed);
        if (seed % 3 == 0) gRet = (gRet & 0xffff0000u) | 0x1a;
    };
    tsworld::Compare(
        ctx, "HasSlotFlag1A", 400, prepare, [original](World &w) { return original(w.data) & 0xffu; },
        [](World &w) -> uint32_t { return Object(w)->cTSObject::HasSlotFlag1A(); });
}

DIFF_TEST(TSObject_HasPostTransform, 0x52ec00)
{
    CompareGetter(ctx, "HasPostTransform", 0x52ec00, 0xffu,
                  [](cTSObject *o) -> uint32_t { return o->cTSObject::HasPostTransform(); });
}

DIFF_TEST(TSObject_IsAttribute8Bit5Set, 0x533c70)
{
    CompareGetter(ctx, "IsAttribute8Bit5Set", 0x533c70, 0xffu,
                  [](cTSObject *o) -> uint32_t { return o->cTSObject::IsAttribute8Bit5Set(); });
}

DIFF_TEST(TSObject_IsAttribute8Bit9Set, 0x533ad0)
{
    CompareGetter(ctx, "IsAttribute8Bit9Set", 0x533ad0, 0xffu,
                  [](cTSObject *o) -> uint32_t { return o->cTSObject::IsAttribute8Bit9Set(); });
}

DIFF_TEST(TSObject_IsAttribute8Bit11Set, 0x533bc0)
{
    CompareGetter(ctx, "IsAttribute8Bit11Set", 0x533bc0, 0xffu,
                  [](cTSObject *o) -> uint32_t { return o->cTSObject::IsAttribute8Bit11Set(); });
}

DIFF_TEST(TSObject_IsAttribute8Bit12Set, 0x53cca0)
{
    CompareGetter(ctx, "IsAttribute8Bit12Set", 0x53cca0, 0xffu,
                  [](cTSObject *o) -> uint32_t { return o->cTSObject::IsAttribute8Bit12Set(); });
}

DIFF_TEST(TSObject_IsAttribute28Bit5Set, 0x52e040)
{
    CompareGetter(ctx, "IsAttribute28Bit5Set", 0x52e040, 0xffu,
                  [](cTSObject *o) -> uint32_t { return o->cTSObject::IsAttribute28Bit5Set(); });
}

DIFF_TEST(TSObject_HasAttribute3C, 0x53de10)
{
    CompareGetter(ctx, "HasAttribute3C", 0x53de10, 0xffu, [](cTSObject *o) -> uint32_t { return o->cTSObject::HasAttribute3C(); });
}

DIFF_TEST(TSObject_HasAttributeF, 0x533ac0)
{
    CompareGetter(ctx, "HasAttributeF", 0x533ac0, 0xffu, [](cTSObject *o) -> uint32_t { return o->cTSObject::HasAttributeF(); });
}

DIFF_TEST(TSObject_HasPositiveAttribute27, 0x533bb0)
{
    CompareGetter(ctx, "HasPositiveAttribute27", 0x533bb0, 0xffu,
                  [](cTSObject *o) -> uint32_t { return o->cTSObject::HasPositiveAttribute27(); });
}
