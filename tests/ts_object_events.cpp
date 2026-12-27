// Differential tests for cTSObject's tree events, placement changes and slot updates (src/ts/cTSObjectEvents.cpp).
// Each case builds the same random world twice (tests/ts_object_world.h) with the object's own slots, its tree sim,
// function table, registry, simulator and counted slot objects as fakes, and compares return value, recorded calls
// and changed bytes. Pointers handed to fakes are recorded as world offsets (Rel).
#include "ts_object_world.h"

#include <cstdint>

namespace {

using tsworld::Note;
using tsworld::Rel;
using tsworld::World;

// Where the objects the object's fields point at live in the world.
constexpr size_t kTreeSimVt = 0x004; // the tree sim's vtable word inside the object
constexpr size_t kFunctionTable = 0x1000;
constexpr size_t kRegistry = 0x1010;
constexpr size_t kGlobals = 0x1020;
constexpr size_t kSimulator = 0x1030;
constexpr size_t kPosition = 0x1040;
constexpr size_t kOut = 0x1050;      // GetCellPosition's outputs: cell (8), level (4), container (4), slot (4), flag
constexpr size_t kOwner = 0x1080;    // the tree owner
constexpr size_t kArgs = 0x1090;     // tree arguments / messages
constexpr size_t kHeld = 0x1400;     // objects the slots hold, 0x300 apart (each starts with the object vtable)
constexpr size_t kCounted = 0x2400;  // counted slot objects, 0x10 apart
constexpr size_t kRouting = 0x2500;  // routing slot entries
constexpr size_t kModels = 0x2540;   // model slot entries
constexpr size_t kMaxHeld = 3;
constexpr size_t kMaxCounted = 6;
constexpr size_t kMaxEntries = 8;

// What the fakes answer, chosen per case.
uint32_t gBool[6];
uint32_t gWord[4];
uint32_t gTreeId = 0;
int32_t gSlotCount = 0;
uint32_t gHeldChoice = 0;
void *gLinked = nullptr;
void *gSimulator = nullptr;
int16_t gGlobals[9];
uint16_t gTempsAfterCall[8];
uint32_t gArg[7];

// The object's own slots.
void *__fastcall GetFixedPositionFake(void *self, void *)
{
    Note(33, self);
    return tsworld::gWorld->At(kPosition);
}

uint32_t __fastcall GetObjectIdFake(void *self, void *)
{
    Note(47, self);
    return gWord[0];
}

uint32_t __fastcall GetSlotCountFake(void *self, void *)
{
    Note(66, self);
    return static_cast<uint32_t>(gSlotCount);
}

// Slot `index` holds nothing, the object itself, or one of the held objects, by the case's choice.
void *__fastcall GetSlotObjectFake(void *self, void *, int32_t index)
{
    Note(69, self, index);
    switch ((gHeldChoice >> (2 * (index & 15))) & 3) {
    case 0: return nullptr;
    case 1: return self;
    default: return tsworld::gWorld->At(kHeld + 0x300 * (static_cast<uint32_t>(index) % kMaxHeld));
    }
}

void *__fastcall GetLinkedObjectFake(void *self, void *)
{
    Note(71, self);
    return gLinked;
}

uint32_t __fastcall GetContainerSlotFake(void *self, void *)
{
    Note(74, self);
    return gWord[1];
}

void *__fastcall GetTreeOwnerFake(void *self, void *)
{
    Note(89, self);
    return tsworld::gWorld->At(kOwner);
}

void *__fastcall GetFunctionTableFake(void *self, void *)
{
    Note(91, self);
    return tsworld::gWorld->At(kFunctionTable);
}

uint32_t __fastcall ForwardsPrimitivesFake(void *self, void *)
{
    Note(104, self);
    return gBool[0];
}

uint32_t __fastcall HasAutonomousInteractionsFake(void *self, void *)
{
    Note(114, self);
    return gBool[1];
}

uint32_t __fastcall HasAttribute3CFake(void *self, void *)
{
    Note(130, self);
    return gBool[2];
}

void __fastcall PutInContainerSlotFake(void *self, void *, void *container, int32_t slot, uint32_t flag)
{
    Note(174, self, Rel(container), slot, flag);
}

uint32_t __fastcall IsAvailableFake(void *self, void *)
{
    Note(188, self);
    return gBool[3];
}

uint32_t __fastcall NotifyObjectEventFake(void *self, void *, uint32_t kind, uint32_t subject, void *args, uint32_t a3,
                                          uint32_t a4)
{
    Note(238, self, kind, subject, Rel(args), a3, a4);
    return gWord[2];
}

uint32_t __fastcall RunTreeFake(void *self, void *, void *owner, uint32_t subject, uint32_t tree, void *args,
                                uint32_t result, uint32_t flag, uint32_t keepTemps)
{
    Note(240, self, Rel(owner), subject, tree, Rel(args), result, flag, keepTemps & 0xffu);
    return gWord[3];
}

void __fastcall RunTreeByNameFake(void *self, void *, void *owner, uint32_t a2, void *message, uint32_t a4,
                                    uint32_t flag, uint32_t a6, uint32_t a7)
{
    Note(241, self, Rel(owner), a2, Rel(message), a4, flag, a6, a7);
}

uint32_t __fastcall Slot349Fake(void *self, void *, uint32_t arg, uint32_t objectId)
{
    Note(349, self, arg, objectId);
    return gWord[2];
}

uint32_t __fastcall UnplaceFootprintRectsFake(void *self, void *)
{
    Note(331, self);
    return gBool[4];
}

// Slots that take nothing and whose answer no caller reads: each records its slot.
template <uint32_t Slot> void __fastcall RecordFake(void *self, void *)
{
    Note(Slot, self);
}

// The tree sim (the object's +4 face).
uint32_t __fastcall CallTreeFake(void *self, void *, void *owner, uint32_t subject, uint32_t tree, uint32_t objectId,
                                 uint32_t one, void *args, uint32_t result, uint32_t flag)
{
    Note(15, self, Rel(owner), subject, tree, objectId, one, Rel(args), result, flag);
    // The tree changes the object's temps, as a real one may.
    for (size_t i = 0; i < 8; ++i) tsworld::gWorld->Put<uint16_t>(0x096 + 2 * i, gTempsAfterCall[i]);
    return gWord[3];
}

uint32_t __fastcall RunToCompletionFake(void *self, void *, uint32_t a, uint32_t b, uint32_t c)
{
    Note(36, self, a, b, c);
    return gWord[3];
}

// The function table, registry, globals and simulator.
uint32_t __fastcall GetTreeIdFake(void *self, void *, uint32_t entry)
{
    Note(8, self, entry);
    return gTreeId ^ (entry << 16);
}

uint32_t __fastcall GetFalseTreeIdFake(void *self, void *, uint32_t entry)
{
    Note(9, self, entry);
    return gTreeId ^ 0x5a5a0000u ^ (entry << 16);
}

uint32_t __fastcall NotifyObjectErrorFake(void *self, void *, int32_t objectId, uint32_t kind, uint32_t flag)
{
    Note(74, self, objectId, kind, flag);
    return gWord[2];
}

void *__fastcall GetSimulatorFake(void *self, void *)
{
    Note(3, self);
    return gSimulator;
}

uint32_t __fastcall GetGlobalFake(void *self, void *, int32_t index)
{
    Note(15, self, index);
    return (gWord[0] & 0xffff0000u) | static_cast<uint16_t>(gGlobals[index % 9]);
}

// Counted slot objects.
uint32_t __fastcall AddRefFake(void *self, void *)
{
    Note(1, self);
    return 2;
}

uint32_t __fastcall ReleaseFake(void *self, void *)
{
    Note(2, self);
    return 1;
}

void *gObjectVt[360];
void *gTreeSimVt[48];
void *gFunctionTableVt[12];
void *gRegistryVt[80];
void *gGlobalsVt[8];
void *gSimulatorVt[20];
void *gCountedVt[4];

template <typename Fn> void Set(void **vtable, size_t slot, Fn fn)
{
    vtable[slot] = reinterpret_cast<void *>(fn);
}

struct VtableSetup {
    VtableSetup()
    {
        Set(gObjectVt, 33, &GetFixedPositionFake);
        Set(gObjectVt, 47, &GetObjectIdFake);
        Set(gObjectVt, 66, &GetSlotCountFake);
        Set(gObjectVt, 69, &GetSlotObjectFake);
        Set(gObjectVt, 71, &GetLinkedObjectFake);
        Set(gObjectVt, 74, &GetContainerSlotFake);
        Set(gObjectVt, 89, &GetTreeOwnerFake);
        Set(gObjectVt, 91, &GetFunctionTableFake);
        Set(gObjectVt, 104, &ForwardsPrimitivesFake);
        Set(gObjectVt, 114, &HasAutonomousInteractionsFake);
        Set(gObjectVt, 130, &HasAttribute3CFake);
        Set(gObjectVt, 174, &PutInContainerSlotFake);
        Set(gObjectVt, 188, &IsAvailableFake);
        Set(gObjectVt, 208, &RecordFake<208>);
        Set(gObjectVt, 209, &RecordFake<209>);
        Set(gObjectVt, 210, &RecordFake<210>);
        Set(gObjectVt, 215, &RecordFake<215>);
        Set(gObjectVt, 216, &RecordFake<216>);
        Set(gObjectVt, 217, &RecordFake<217>);
        Set(gObjectVt, 218, &RecordFake<218>);
        Set(gObjectVt, 238, &NotifyObjectEventFake);
        Set(gObjectVt, 240, &RunTreeFake);
        Set(gObjectVt, 241, &RunTreeByNameFake);
        Set(gObjectVt, 330, &RecordFake<330>);
        Set(gObjectVt, 331, &UnplaceFootprintRectsFake);
        Set(gObjectVt, 341, &RecordFake<341>);
        Set(gObjectVt, 349, &Slot349Fake);
        Set(gObjectVt, 354, &RecordFake<354>);
        Set(gObjectVt, 355, &RecordFake<355>);
        Set(gTreeSimVt, 15, &CallTreeFake);
        Set(gTreeSimVt, 36, &RunToCompletionFake);
        Set(gTreeSimVt, 44, &RecordFake<44>);
        Set(gTreeSimVt, 47, &RecordFake<47>);
        Set(gFunctionTableVt, 8, &GetTreeIdFake);
        Set(gFunctionTableVt, 9, &GetFalseTreeIdFake);
        Set(gRegistryVt, 74, &NotifyObjectErrorFake);
        Set(gGlobalsVt, 3, &GetSimulatorFake);
        Set(gSimulatorVt, 15, &GetGlobalFake);
        Set(gCountedVt, 1, &AddRefFake);
        Set(gCountedVt, 2, &ReleaseFake);
    }
} const gVtableSetup;

// A bool answer: 0 or 1 in al under random high bytes.
uint32_t BoolRet(std::mt19937 &r)
{
    return (r() & 0xffffff00u) | (r() % 2);
}

// A counted slot entry: null or one of the counted objects.
void *PickCounted(World &w, std::mt19937 &r)
{
    return r() % 5 ? w.At(kCounted + 0x10 * (r() % kMaxCounted)) : nullptr;
}

// The world every case starts from. The data and state words stay random; those whose zero, sign or equality matters
// are set on some cases.
void Build(World &w, uint32_t seed)
{
    std::mt19937 r = tsworld::Randomize(w, seed);
    w.Put<void *>(0x000, gObjectVt);
    w.Put<void *>(kTreeSimVt, gTreeSimVt);
    w.Put<void *>(kFunctionTable, gFunctionTableVt);
    w.Put<void *>(kRegistry, gRegistryVt);
    w.Link(0x1c4, kRegistry); // mObjectRegistry
    w.Put<void *>(kGlobals, gGlobalsVt);
    w.Link(0x040, kGlobals); // mTreeSim.mContext
    w.Put<void *>(kSimulator, gSimulatorVt);
    for (size_t i = 0; i < kMaxHeld; ++i) w.Put<void *>(kHeld + 0x300 * i, gObjectVt);
    for (size_t i = 0; i < kMaxCounted; ++i) w.Put<void *>(kCounted + 0x10 * i, gCountedVt);

    // The placement nesting count near zero on most cases; the initialized flag clear on some.
    if (r() % 4) w.Put<int16_t>(0x084, static_cast<int16_t>(static_cast<int32_t>(r() % 5) - 2));
    if (r() % 3 == 0) w.Put<uint8_t>(0x086, 0);
    // The owner the object last applied: the same as now on half the cases.
    if (r() % 2) w.Put<uint16_t>(0x1dc, w.Get<uint16_t>(0x0a6 + 2 * 0x1d));
    if (r() % 2) w.Put<uint32_t>(0x298, w.Get<uint32_t>(0x294));

    // The routing and model slot vectors: begin, end, capacity, each entry null or a counted object.
    tsworld::gPointerCells.clear();
    for (const size_t entries : {kRouting, kModels}) {
        for (size_t i = 0; i < kMaxEntries; ++i) {
            w.Put<void *>(entries + 4 * i, PickCounted(w, r));
            tsworld::gPointerCells.push_back(entries + 4 * i);
        }
    }
    const uint32_t routing = r() % 7;
    w.Link(0x254, kRouting);
    w.Link(0x258, kRouting + 4 * routing);
    w.Link(0x25c, kRouting + 4 * (routing + r() % 2));
    const uint32_t models = r() % 7;
    w.Link(0x260, kModels);
    w.Link(0x264, kModels + 4 * models);
    w.Link(0x268, kModels + 4 * (models + r() % 2));
    tsworld::gPointerCells.push_back(kOut + 0x0c); // GetCellPosition's container

    for (uint32_t &b : gBool) b = BoolRet(r);
    for (uint32_t &v : gWord) v = r();
    gTreeId = r() % 3 ? r() : r() & 0xffff0000u;
    gSlotCount = static_cast<int32_t>(r() % 6) - 1;
    gHeldChoice = r();
    gLinked = r() % 2 ? w.At(kHeld) : nullptr;
    gSimulator = r() % 6 ? w.At(kSimulator) : nullptr;
    // Globals near the creation date the object holds (data words 0x2d, 0x2e, 0x2f), so both borrows happen.
    for (int16_t &g : gGlobals) g = static_cast<int16_t>(r());
    for (int i = 0; i < 3; ++i) {
        const auto created = w.Get<int16_t>(0x0a6 + 2 * (0x2d + i));
        const int global = i == 0 ? 8 : i == 1 ? 7 : 1;
        if (r() % 4) gGlobals[global] = static_cast<int16_t>(created + static_cast<int>(r() % 5) - 2);
    }
    for (uint16_t &t : gTempsAfterCall) t = static_cast<uint16_t>(r());
    for (uint32_t &a : gArg) a = r();
}

// A world pointer or another value for a pointer argument.
void *ArgPointer(World &w, size_t at, uint32_t pick)
{
    return pick % 4 ? w.At(at) : nullptr;
}

using Fn0 = void(__thiscall *)(void *);

// A slot with no arguments and no answer.
void CompareAction(difftest::Context &ctx, const char *name, uint32_t rva, void (*ours)(cTSObject *))
{
    const Fn0 original = ctx.Original<Fn0>(rva);
    tsworld::Compare(
        ctx, name, 600, Build, [original](World &w) { return original(w.data), 0u; },
        [ours](World &w) { return ours(w.Object()), 0u; });
}

} // namespace

DIFF_TEST(TSObject_SetVerticalExtent, 0x5457d0)
{
    using Fn = void(__thiscall *)(void *, float, float);
    const Fn original = ctx.Original<Fn>(0x5457d0);
    auto bottom = [] { return static_cast<float>(static_cast<int32_t>(gArg[0] % 4000) - 2000) / 7.0f; };
    auto top = [] { return static_cast<float>(static_cast<int32_t>(gArg[1] % 4000) - 2000) / 3.0f; };
    tsworld::Compare(
        ctx, "SetVerticalExtent", 300, Build, [&](World &w) { return original(w.data, bottom(), top()), 0u; },
        [&](World &w) { return w.Object()->cTSObject::SetVerticalExtent(bottom(), top()), 0u; });
}

DIFF_TEST(TSObject_PlaceInContainerSlot, 0x546840)
{
    using Fn = void(__thiscall *)(void *, void *, int32_t);
    const Fn original = ctx.Original<Fn>(0x546840);
    tsworld::Compare(
        ctx, "PlaceInContainerSlot", 400, Build,
        [original](World &w) { return original(w.data, ArgPointer(w, kHeld, gArg[0]), gArg[1]), 0u; },
        [](World &w) {
            auto *const container = static_cast<ifaces::cTSObject *>(ArgPointer(w, kHeld, gArg[0]));
            return w.Object()->cTSObject::PlaceInContainerSlot(container, static_cast<int32_t>(gArg[1])), 0u;
        });
}

DIFF_TEST(TSObject_NotifyEvent12, 0x5435d0)
{
    CompareAction(ctx, "NotifyEvent12", 0x5435d0, [](cTSObject *o) { o->cTSObject::NotifyEvent12(); });
}

DIFF_TEST(TSObject_NotifyEvent50, 0x5435a0)
{
    CompareAction(ctx, "NotifyEvent50", 0x5435a0, [](cTSObject *o) { o->cTSObject::NotifyEvent50(); });
}

DIFF_TEST(TSObject_NotifyEvent49AndRemoveCompanion, 0x5343a0)
{
    CompareAction(ctx, "NotifyEvent49AndRemoveCompanion", 0x5343a0,
                  [](cTSObject *o) { o->cTSObject::NotifyEvent49AndRemoveCompanion(); });
}

DIFF_TEST(TSObject_GetCellPosition, 0x542b90)
{
    using Fn = void(__thiscall *)(void *, void *, void *, void *, void *, void *);
    const Fn original = ctx.Original<Fn>(0x542b90);
    tsworld::Compare(
        ctx, "GetCellPosition", 600, Build,
        [original](World &w) {
            original(w.data, w.At(kOut), w.At(kOut + 8), w.At(kOut + 0x0c), w.At(kOut + 0x10), w.At(kOut + 0x14));
            return 0u;
        },
        [](World &w) {
            void *const container = w.At(kOut + 0x0c);
            w.Object()->cTSObject::GetCellPosition(reinterpret_cast<int32_t *>(w.At(kOut)),
                                        reinterpret_cast<int32_t *>(w.At(kOut + 8)),
                                        static_cast<ifaces::cTSObject **>(container),
                                        reinterpret_cast<int16_t *>(w.At(kOut + 0x10)),
                                        reinterpret_cast<uint8_t *>(w.At(kOut + 0x14)));
            return 0u;
        });
}

DIFF_TEST(TSObject_LoadOrQueueModel, 0x534510)
{
    CompareAction(ctx, "LoadOrQueueModel", 0x534510, [](cTSObject *o) { o->cTSObject::LoadOrQueueModel(); });
}

DIFF_TEST(TSObject_UnidentifiedSlot203, 0x53af30)
{
    CompareAction(ctx, "UnidentifiedSlot203", 0x53af30, [](cTSObject *o) { o->cTSObject::UnidentifiedSlot203(); });
}

DIFF_TEST(TSObject_NotifyTransformChanged, 0x534b30)
{
    CompareAction(ctx, "NotifyTransformChanged", 0x534b30, [](cTSObject *o) { o->cTSObject::NotifyTransformChanged(); });
}

DIFF_TEST(TSObject_BeginPlacementChange, 0x541530)
{
    CompareAction(ctx, "BeginPlacementChange", 0x541530, [](cTSObject *o) { o->cTSObject::BeginPlacementChange(); });
}

DIFF_TEST(TSObject_EndPlacementChange, 0x5425a0)
{
    CompareAction(ctx, "EndPlacementChange", 0x5425a0, [](cTSObject *o) { o->cTSObject::EndPlacementChange(); });
}

DIFF_TEST(TSObject_UnplaceFootprintIfPlaced, 0x534040)
{
    CompareAction(ctx, "UnplaceFootprintIfPlaced", 0x534040, [](cTSObject *o) { o->cTSObject::UnplaceFootprintIfPlaced(); });
}

DIFF_TEST(TSObject_ApplyPlacementChange, 0x534260)
{
    CompareAction(ctx, "ApplyPlacementChange", 0x534260, [](cTSObject *o) { o->cTSObject::ApplyPlacementChange(); });
}

DIFF_TEST(TSObject_FinishReset, 0x53e990)
{
    CompareAction(ctx, "FinishReset", 0x53e990, [](cTSObject *o) { o->cTSObject::FinishReset(); });
}

DIFF_TEST(TSObject_StampCreationDate, 0x533ce0)
{
    CompareAction(ctx, "StampCreationDate", 0x533ce0, [](cTSObject *o) { o->cTSObject::StampCreationDate(); });
}

DIFF_TEST(TSObject_PrepareNeedStep, 0x53e6f0)
{
    CompareAction(ctx, "PrepareNeedStep", 0x53e6f0, [](cTSObject *o) { o->cTSObject::PrepareNeedStep(); });
}

DIFF_TEST(TSObject_UnidentifiedSlot232, 0x5ae520)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    const Fn original = ctx.Original<Fn>(0x5ae520);
    tsworld::Compare(
        ctx, "UnidentifiedSlot232", 300, Build, [original](World &w) { return original(w.data, gArg[0]); },
        [](World &w) { return w.Object()->cTSObject::UnidentifiedSlot232(gArg[0]); });
}

// Slot 236 passes the tree sim's completion bool on: the fake's answer has a random high part and a low byte that is
// zero on half the cases, and only the low byte (the uint8_t the callers test) is compared. Both answers must be drawn.
DIFF_TEST(TSObject_RunToCompletion, 0x53de20)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t);
    const Fn original = ctx.Original<Fn>(0x53de20);
    uint32_t completed[2] = {};
    auto build = [](World &w, uint32_t seed) {
        Build(w, seed);
        gWord[3] = seed % 2 ? gWord[3] | 1u : gWord[3] & ~0xffu;
    };
    tsworld::Compare(
        ctx, "RunToCompletion", 300, build,
        [original, &completed](World &w) {
            const uint32_t done = original(w.data, gArg[0], gArg[1], gArg[2]) & 0xffu;
            return ++completed[done != 0], done;
        },
        [](World &w) { return uint32_t{w.Object()->cTSObject::RunObjectToCompletion(gArg[0], gArg[1], gArg[2])}; });
    if (!completed[0] || !completed[1]) ctx.Fail("RunToCompletion: %u false / %u true answers", completed[0], completed[1]);
}

namespace {

using EventFn = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, void *, uint32_t, uint32_t);
using OurEvent = uint8_t (cTSObject::*)(uint32_t, uint32_t, uint16_t *, uint32_t, bool);

// NotifyObjectEvent / NotifyObjectFalseEvent: the event kind small on most cases, the keep-temps word a bool.
void CompareEvent(difftest::Context &ctx, const char *name, uint32_t rva, OurEvent ours)
{
    const EventFn original = ctx.Original<EventFn>(rva);
    const auto oursFn = tsworld::Ours<uint8_t(__thiscall *)(cTSObject *, uint32_t, uint32_t, uint16_t *, uint32_t, bool)>(ours);
    auto prepare = [](World &w, uint32_t seed) {
        Build(w, seed);
        if (gArg[0] % 4) gArg[0] %= 0x40;
        gArg[4] = (gArg[4] & 0xffffff00u) | (gArg[4] >> 8 & 1);
    };
    tsworld::Compare(
        ctx, name, 600, prepare,
        [original](World &w) {
            return original(w.data, gArg[0], gArg[1], ArgPointer(w, kArgs, gArg[2]), gArg[3], gArg[4]) & 0xffu;
        },
        [oursFn](World &w) -> uint32_t {
            return oursFn(w.Object(), gArg[0], gArg[1], static_cast<uint16_t *>(ArgPointer(w, kArgs, gArg[2])),
                          gArg[3], (gArg[4] & 0xff) != 0);
        });
}

} // namespace

DIFF_TEST(TSObject_NotifyObjectEvent, 0x53d340)
{
    CompareEvent(ctx, "NotifyObjectEvent", 0x53d340, &cTSObject::NotifyObjectEvent);
}

DIFF_TEST(TSObject_NotifyObjectFalseEvent, 0x53d270)
{
    CompareEvent(ctx, "NotifyObjectFalseEvent", 0x53d270, &cTSObject::NotifyObjectFalseEvent);
}

DIFF_TEST(TSObject_ReportAnimError, 0x53d560)
{
    // The flag is a bool: the original passes its low byte on, and callers only pass 0 or 1, so the low byte is 0 or 1
    // here (narrowed beyond the original, docs/verification.md) under random high bytes.
    using Fn = void(__thiscall *)(void *, const char *, uint32_t);
    const Fn original = ctx.Original<Fn>(0x53d560);
    auto message = [](World &w) { return reinterpret_cast<const char *>(ArgPointer(w, kArgs, gArg[0])); };
    auto prepare = [](World &w, uint32_t seed) {
        Build(w, seed);
        gArg[1] = (gArg[1] & 0xffffff00u) | (gArg[1] >> 8 & 1);
    };
    tsworld::Compare(
        ctx, "ReportAnimError", 300, prepare, [&](World &w) { return original(w.data, message(w), gArg[1]), 0u; },
        [&](World &w) { return w.Object()->cTSObject::ReportAnimError(message(w), (gArg[1] & 0xff) != 0), 0u; });
}

DIFF_TEST(TSObject_RunTree, 0x53d3a0)
{
    // keepTemps is a byte: 0 or 1 under random high bytes; the call's answer compares in al.
    using Fn = uint32_t(__thiscall *)(void *, void *, uint32_t, uint32_t, void *, uint32_t, uint32_t, uint32_t);
    const Fn original = ctx.Original<Fn>(0x53d3a0);
    auto prepare = [](World &w, uint32_t seed) {
        Build(w, seed);
        gArg[6] = (gArg[6] & 0xffffff00u) | (gArg[6] >> 8 & 1);
    };
    tsworld::Compare(
        ctx, "RunTree", 600, prepare,
        [original](World &w) {
            return original(w.data, ArgPointer(w, kOwner, gArg[0]), gArg[1], gArg[2], ArgPointer(w, kArgs, gArg[3]),
                            gArg[4], gArg[5], gArg[6]) &
                   0xffu;
        },
        [](World &w) -> uint32_t {
            return w.Object()->cTSObject::RunTree(static_cast<ifaces::TreeOwner *>(ArgPointer(w, kOwner, gArg[0])), gArg[1],
                                       gArg[2], static_cast<uint16_t *>(ArgPointer(w, kArgs, gArg[3])), gArg[4],
                                       gArg[5], static_cast<uint8_t>(gArg[6]));
        });
}

namespace {

using SlotFn = void(__thiscall *)(void *, int32_t, void *);
using OurSlot = void (cTSObject::*)(int32_t, cIGZUnknown *);

// AddRoutingSlot / SetModelSlot: an index near the vector's range, the new slot null, a counted object or the entry
// already there.
void CompareSlotReplace(difftest::Context &ctx, const char *name, uint32_t rva, size_t entries, OurSlot ours)
{
    const SlotFn original = ctx.Original<SlotFn>(rva);
    const auto oursFn = tsworld::Ours<void(__thiscall *)(cTSObject *, int32_t, cIGZUnknown *)>(ours);
    auto pickSlot = [entries](World &w) -> cIGZUnknown * {
        if (gArg[1] % 4 == 0)
            return w.Get<cIGZUnknown *>(entries + 4 * (static_cast<uint32_t>(gArg[0]) % kMaxEntries));
        return gArg[1] % 5 ? reinterpret_cast<cIGZUnknown *>(w.At(kCounted + 0x10 * (gArg[1] % kMaxCounted))) : nullptr;
    };
    auto prepare = [](World &w, uint32_t seed) {
        Build(w, seed);
        gArg[0] = gArg[0] % 4 ? static_cast<uint32_t>(static_cast<int32_t>(gArg[0] % 12) - 3) : gArg[0];
    };
    tsworld::Compare(
        ctx, name, 600, prepare,
        [original, pickSlot](World &w) { return original(w.data, static_cast<int32_t>(gArg[0]), pickSlot(w)), 0u; },
        [oursFn, pickSlot](World &w) { return oursFn(w.Object(), static_cast<int32_t>(gArg[0]), pickSlot(w)), 0u; });
}

} // namespace

DIFF_TEST(TSObject_AddRoutingSlot, 0x53da30)
{
    CompareSlotReplace(ctx, "AddRoutingSlot", 0x53da30, kRouting, &cTSObject::AddRoutingSlot);
}

DIFF_TEST(TSObject_SetModelSlot, 0x53db40)
{
    CompareSlotReplace(ctx, "SetModelSlot", 0x53db40, kModels, &cTSObject::SetModelSlot);
}
