// Differential tests for the sixth cTSObject slice (src/ts/cTSObjectSlice6.cpp): Detach (slot 200), SaveToFileRef
// (slot 264), the timed effect queue (slots 281-283), SetPhaseState (slot 296), UnplaceFootprintRects (slot 331) with
// RemoveRouteObstacles (0x5aead0), and the companion object (slots 353 / 355). Each case builds the same random world
// twice (tests/ts_object_world.h); every object the fields lead to is a recording fake in the world.
//
// Fakes follow the game's own bodies where a case depends on their answers: GetObjectId gives the word at +0x1cc,
// GetAttribute the attribute words at +0xa6 (0 past 0x72), GetFixedPosition the address +0x1d0 (cTSObject's 0x542b60,
// 0x52f900, 0x52fbe0). Their high bits are random. The bool answers are 0 or 1 in al under random high bytes (the
// callees return bool).
//
// Narrowings (docs/verification.md):
// - Detach: after the call, the storage of the emptied vectors (named entries / pairs, components, object arrays) is put
//   back on both sides: the element destructors leave each side's own string vtable in dead storage. The material map
//   is empty in TSObject_Detach; TSObject_DetachMaterialOverrides fills it (a real map, its subset names short, the
//   image's sized delete 0x824624 ours for the test's length). The inner object arrays have no storage; strings are
//   short.
// - QueueTimedEffect / UpdateEffectQueue: each element's +0x10 word is zeroed after the call (the originals leave
//   whatever their stack held in the element they queue; nothing reads it). ClearEffectQueue compares it as it moves. The queue
//   never needs to grow (at most 15 queued before a push).
// - SetPhaseState: the multi-tile tracker query always answers (0x53e7a0 calls through what it got unchecked), and the
//   message allocation never fails.
// - UnplaceFootprintRects: the bool return compares in al.
#include "gz/cGZMessageServer2.h"
#include "vt_pairs.h"
#include "rz/RZMemory.h"
#include "rz/cRZMessage2Standard.h"
#include "code_patch.h"
#include "shape.h"
#include "ts_object_world.h"

#include "hook/hooks.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

using tsworld::Note;
using tsworld::Rel;
using tsworld::World;

uint32_t gRandom = 0; // the fakes' answers, drawn in call order
uint32_t NextRandom()
{
    gRandom = gRandom * 1664525u + 1013904223u;
    return gRandom;
}

uint32_t BoolAnswer()
{
    const uint32_t answer = NextRandom();
    return (answer & 0xffffff00u) | ((answer >> 8) & 1u);
}

template <typename Fn> void Set(void **vtable, size_t slot, Fn fn)
{
    vtable[slot] = reinterpret_cast<void *>(fn);
}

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

// ---- The world ----

constexpr size_t kTreeVtable = 0x004;   // cTSObject::mTreeSim
constexpr size_t kStackVtable = 0x01c;  // the tree sim's stack
constexpr size_t kDefaultArgs = 0x034;
constexpr size_t kContext = 0x040;
constexpr size_t kServices = 0x044;     // debug service, service C, gate
constexpr size_t kComponents = 0x078;   // cEdithObject::mComponents
constexpr size_t kData = 0x0a6;         // attribute words
constexpr size_t kStringSet = 0x18c;
constexpr size_t kObjectArrays = 0x198;
constexpr size_t kCursors = 0x1a4;
constexpr size_t kInventory = 0x1c0;
constexpr size_t kRegistry = 0x1c4;
constexpr size_t kAttachment = 0x1c8;
constexpr size_t kObjectId = 0x1cc;
constexpr size_t kPosition = 0x1d0;
constexpr size_t kStateFlags = 0x230;
constexpr size_t kDefinition = 0x238;
constexpr size_t kField23C = 0x23c;
constexpr size_t kSelector = 0x240;
constexpr size_t kInteraction = 0x244;
constexpr size_t kSlotVectors = 0x248; // three RefPtrVectors, 0xc apart
constexpr size_t kMap = 0x288;
constexpr size_t kCompanionId = 0x2a4;
constexpr size_t kNamedEntries = 0x2a8;
constexpr size_t kNamedPairs = 0x2b4;
constexpr size_t kDataTables = 0x2c4;
constexpr size_t kEffects = 0x2d8;

constexpr size_t kCompanion = 0x1000;
constexpr size_t kGlobals = 0x1300;
constexpr size_t kSimulator = 0x1310;
constexpr size_t kRoutes = 0x1320;       // the context's route manager
constexpr size_t kCachedRoutes = 0x1330; // the image's cached route manager
constexpr size_t kDefTable = 0x1340;
constexpr size_t kObjectTable = 0x1350;
constexpr size_t kPersist = 0x1360;
constexpr size_t kFileRef = 0x1370;
constexpr size_t kTables = 0x1380;
constexpr size_t kTracker = 0x1400;
constexpr size_t kHost = 0x1410;
constexpr size_t kModel = 0x1420;      // +4: its vbtable pointer; the virtual base at kModelBase
constexpr size_t kModelVbtable = 0x1430;
constexpr size_t kModelBase = 0x1440;
constexpr size_t kVisualEffects = 0x1450; // four, 0x10 apart
constexpr size_t kManagers = 0x1490;      // two, 0x10 apart
constexpr size_t kEffectStorage = 0x1500; // room for 16
constexpr size_t kRecord = 0x1690;        // the companion's definition record (past the effect storage)
constexpr size_t kSlotStorage = 0x1700;   // three blocks of 0x20
constexpr size_t kArrayStorage = 0x1800;
constexpr size_t kCursorStorage = 0x1840;
constexpr size_t kEntryStorage = 0x1880;
constexpr size_t kPairStorage = 0x1940;
constexpr size_t kMapHead = 0x1a40;
constexpr size_t kComponentStorage = 0x1a80;
constexpr size_t kCounted = 0x1b00; // counted objects, 0x10 apart
constexpr size_t kRegistryList = 0x2000; // begin / end words (the registry's +0x1a24 / +0x1a28), then the list
constexpr size_t kRegistryEntries = 0x2100; // six, 0x10 apart
constexpr size_t kAllocService = 0x2200; // fake allocator service for mObjectArrays inner vector deallocation
constexpr size_t kInnerArrayBuf = 0x2220; // four inner int16_t buffers, 0x20 apart

constexpr int kEffectCapacity = 16;
constexpr size_t kEffectSize = sizeof(TSObjectEffect);

// Counted objects: what each of the object's counted fields may hold.
enum Counted : size_t {
    kCountedStringSet, kCountedInventory, kCountedAttachment, kCountedDefinition, kCounted23C, kCountedSelector,
    kCountedInteraction, kCountedServices, kCountedSlotElements = kCountedServices + 3, kCountedComponents = 14,
    kCountedTotal = 18
};
constexpr size_t CountedAt(size_t i) { return kCounted + 0x10 * i; }

void *gObjVt[400];
void *gTreeVt[50];
void *gStackVt[16];
void *gCountedVt[62];
void *gGlobalsVt[27];
void *gSimulatorVt[19];
void *gRoutesVt[35];
void *gDefTableVt[15];
void *gObjectTableVt[17];
void *gPersistVt[73];
void *gFileRefVt[12];
void *gTablesVt[18];
void *gTrackerVt[7];
void *gHostVt[12];
void *gModelVt[120];
void *gEffectVt[6];
void *gManagerVt[5];
void *gAllocVt[5];

uint32_t gTicks = 0;
bool gDefTableMissing = false;
bool gDetachCase = false; // only Detach tests its context and object definitions for null

// ---- Object fakes (gObjVt) ----

uint32_t __fastcall QueryInterfaceFake(void *self, void *, uint32_t iid, void **out)
{
    Note(0, self, iid);
    *out = tsworld::gWorld->At(kTracker); // the object is always part of a multi-tile group (no null test follows)
    return BoolAnswer();
}
uint32_t __fastcall AddRefFake(void *self, void *) { return Note(1, self), NextRandom(); }
uint32_t __fastcall ReleaseFake(void *self, void *) { return Note(2, self), NextRandom(); }
uint32_t __fastcall FindModelInterfaceFake(void *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    Note(9, self, classId, iid);
    const uint32_t answer = BoolAnswer();
    if (answer & 1) *out = tsworld::gWorld->At(kModel);
    return answer;
}
uint32_t __fastcall GetAttributeFake(void *self, void *, uint32_t index)
{
    Note(13, self, index);
    uint16_t value = 0;
    if (index < 0x72) std::memcpy(&value, static_cast<uint8_t *>(self) + kData + 2 * index, 2);
    return (NextRandom() & 0xffff0000u) | value;
}
void __fastcall SetAttributeFake(void *self, void *, uint32_t index, uint32_t value) { Note(14, self, index, value); }
void *__fastcall GetFixedPositionFake(void *self, void *) { return Note(33, self), static_cast<uint8_t *>(self) + kPosition; }
uint32_t __fastcall GetCategoryFake(void *self, void *)
{
    Note(36, self);
    const uint32_t answer = NextRandom();
    return (answer & 0xffff0000u) | ((answer >> 4) % 3 == 2 ? 0xffffu : (answer >> 4) % 3);
}
uint32_t __fastcall GetFacingNotchFake(void *self, void *) { return Note(43, self), NextRandom() % 8; }
uint32_t __fastcall GetObjectIdFake(void *self, void *)
{
    Note(47, self);
    uint16_t id;
    std::memcpy(&id, static_cast<uint8_t *>(self) + kObjectId, 2);
    return (NextRandom() & 0xffff0000u) | id;
}
uint32_t __fastcall HasLinkedObjectFake(void *self, void *) { return Note(72, self), BoolAnswer(); }
uint32_t __fastcall ObjectKindFake(void *self, void *)
{
    Note(98, self);
    static constexpr uint32_t kKinds[] = {8, 0xb, 0xc, 0x13, 2};
    const uint32_t answer = NextRandom();
    return answer % 6 < 5 ? kKinds[answer % 6] : answer;
}
uint32_t __fastcall ForwardsPrimitivesFake(void *self, void *) { return Note(104, self), BoolAnswer(); }
uint32_t __fastcall HasSiteFlag12Fake(void *self, void *) { return Note(145, self), BoolAnswer(); }
void __fastcall SetFacingFake(void *self, void *, int32_t *facing, uint32_t flag) { Note(170, self, *facing, flag); }
void __fastcall RemoveFromContainerSlotFake(void *self, void *, uint32_t flag, uint32_t partOnly)
{
    Note(175, self, flag, partOnly);
}
uint32_t __fastcall IsAvailableFake(void *self, void *) { return Note(188, self), BoolAnswer(); }
void __fastcall SetFixedPositionFake(void *self, void *, void *pairs, uint32_t category, uint32_t flag)
{
    Note(197, self, Rel(pairs), category, flag);
}
uint32_t __fastcall HasPendingRouteWaitFake(void *self, void *) { return Note(219, self), BoolAnswer(); }
void __fastcall UpdateRoutingObstaclesFake(void *self, void *) { Note(223, self); }
uint32_t __fastcall IsRoutingContainerFake(void *self, void *) { return Note(225, self), BoolAnswer(); }
void *__fastcall GetResolvedObjectFake(void *self, void *)
{
    Note(280, self);
    return NextRandom() % 4 ? tsworld::gWorld->At(kCompanion) : nullptr;
}
void __fastcall Slot336Fake(void *self, void *) { Note(336, self); }
// CreateCompanionObject (slot 353) sometimes makes one: a small id, the companion's or one the registry has no object for.
void __fastcall CreateCompanionFake(void *self, void *)
{
    Note(353, self);
    const uint32_t answer = NextRandom();
    if (answer % 3) {
        const uint16_t id = static_cast<uint16_t>((answer >> 8) % 8);
        std::memcpy(static_cast<uint8_t *>(self) + kCompanionId, &id, 2);
    }
}
void __fastcall RemoveCompanionFake(void *self, void *) { Note(354, self); }
void __fastcall UpdateCompanionFake(void *self, void *) { Note(355, self); }

// ---- Other fakes ----

void __fastcall DetachComponentsFake(void *self, void *) { Note(1042, self); }
void __fastcall TreeSaveFake(void *self, void *, void *fileRef) { Note(1049, self, Rel(fileRef)); }
void __fastcall ClearAllFake(void *self, void *) { Note(2015, self); }
void __fastcall AttachmentSlot8Fake(void *self, void *, uint32_t value) { Note(3008, self, value); }
uint32_t __fastcall ReleaseLoadRefFake(void *self, void *) { return Note(3061, self), NextRandom(); }

void *__fastcall GetSimulatorFake(void *self, void *) { return Note(4003, self), tsworld::gWorld->At(kSimulator); }
void *__fastcall GetRouteManagerFake(void *self, void *) { return Note(4018, self), tsworld::gWorld->At(kRoutes); }
void *__fastcall GetObjectDefTableFake(void *self, void *)
{
    Note(4024, self);
    return gDefTableMissing ? nullptr : tsworld::gWorld->At(kDefTable);
}
void *__fastcall GetObjectTableFake(void *self, void *) { return Note(4026, self), tsworld::gWorld->At(kObjectTable); }
uint32_t __fastcall GetTicksFake(void *self, void *) { return Note(5018, self), gTicks; }

uint32_t __fastcall RemoveObstacleFake(void *self, void *, uint32_t id) { return Note(6024, self, id), BoolAnswer(); }
uint32_t __fastcall RemovePortalFake(void *self, void *, uint32_t id) { return Note(6029, self, id), BoolAnswer(); }
uint32_t __fastcall RemoveLinkFake(void *self, void *, uint32_t id) { return Note(6034, self, id), BoolAnswer(); }

void *__fastcall FindRecordFake(void *self, void *, uint32_t id)
{
    Note(7014, self, id);
    return NextRandom() % 4 ? tsworld::gWorld->At(kRecord) : nullptr;
}
// The registry's list holds up to six entries (numbers 1..6); the new id is one of them, 0, past the end or negative.
uint32_t __fastcall CreateObjectFake(void *self, void *, void *definition, uint32_t a1, uint32_t a2, uint32_t a3)
{
    Note(8016, self, Rel(definition), a1, a2, a3);
    const uint32_t answer = NextRandom();
    // Negative ids include 0x8000 + a listed number, which the registry must not find.
    const uint32_t low = (answer >> 8) % 9;
    const uint32_t id = answer % 8 ? low : answer % 16 < 8 ? 0x8000u | low : (answer >> 8) | 0x8000u;
    return (answer & 0xffff0000u) | (id & 0xffffu);
}

void NoteKey(uint32_t slot, const void *self, const cGZPersistResourceKey &key)
{
    Note(slot, self, key.type, key.group, key.instance, key.resource);
}
uint32_t __fastcall SaveResourceFake(void *self, void *, void *resource, void *segment)
{
    return Note(9016, self, Rel(resource), Rel(segment)), BoolAnswer();
}
uint32_t __fastcall DeleteResourceFake(void *self, void *, const cGZPersistResourceKey *key)
{
    return NoteKey(9017, self, *key), BoolAnswer();
}
uint32_t __fastcall WriteToFileRefFake(void *self, void *, void *resource, void *fileRef, uint32_t instance)
{
    return Note(9072, self, Rel(resource), Rel(fileRef), instance), NextRandom();
}
uint32_t __fastcall GetGroupFake(void *self, void *) { return Note(10011, self), NextRandom(); }
void __fastcall SetKeyFake(void *self, void *, const cGZPersistResourceKey *key) { NoteKey(11004, self, *key); }
uint32_t __fastcall IsDirtyFake(void *self, void *) { return Note(11014, self), BoolAnswer(); }
void __fastcall SetDirtyFake(void *self, void *, uint32_t dirty) { Note(11015, self, dirty); }
uint32_t __fastcall IsEmptyFake(void *self, void *) { return Note(11017, self), BoolAnswer(); }

void *__fastcall GetHostFake(void *self, void *) { return Note(12006, self), tsworld::gWorld->At(kHost); }
void *__fastcall GetMainObjectFake(void *self, void *)
{
    Note(13011, self);
    return tsworld::gWorld->At(NextRandom() % 2 ? kCompanion : 0);
}
void __fastcall SetTreeHiddenFake(void *self, void *, uint32_t hidden, uint32_t pinned) { Note(14119, self, hidden, pinned); }
void __fastcall StartEffectFake(void *self, void *, uint32_t how) { Note(15003, self, how); }
uint32_t __fastcall IsEffectRunningFake(void *self, void *) { return Note(15005, self), BoolAnswer(); }
uint32_t __fastcall RemoveByInstanceFake(void *self, void *, void *effect)
{
    return Note(16004, self, Rel(effect)), BoolAnswer();
}
void __fastcall AllocFreeFake(void *self, void *, void *block) { Note(18004, self, Rel(block)); }

struct Setup {
    Setup()
    {
        Set(gObjVt, 0, &QueryInterfaceFake);
        Set(gObjVt, 1, &AddRefFake);
        Set(gObjVt, 2, &ReleaseFake);
        Set(gObjVt, 9, &FindModelInterfaceFake);
        Set(gObjVt, 13, &GetAttributeFake);
        Set(gObjVt, 14, &SetAttributeFake);
        Set(gObjVt, 33, &GetFixedPositionFake);
        Set(gObjVt, 36, &GetCategoryFake);
        Set(gObjVt, 43, &GetFacingNotchFake);
        Set(gObjVt, 47, &GetObjectIdFake);
        Set(gObjVt, 72, &HasLinkedObjectFake);
        Set(gObjVt, 98, &ObjectKindFake);
        Set(gObjVt, 104, &ForwardsPrimitivesFake);
        Set(gObjVt, 145, &HasSiteFlag12Fake);
        Set(gObjVt, 170, &SetFacingFake);
        Set(gObjVt, 175, &RemoveFromContainerSlotFake);
        Set(gObjVt, 188, &IsAvailableFake);
        Set(gObjVt, 197, &SetFixedPositionFake);
        Set(gObjVt, 219, &HasPendingRouteWaitFake);
        Set(gObjVt, 223, &UpdateRoutingObstaclesFake);
        Set(gObjVt, 225, &IsRoutingContainerFake);
        Set(gObjVt, 280, &GetResolvedObjectFake);
        Set(gObjVt, 336, &Slot336Fake);
        Set(gObjVt, 353, &CreateCompanionFake);
        Set(gObjVt, 354, &RemoveCompanionFake);
        Set(gObjVt, 355, &UpdateCompanionFake);
        Set(gTreeVt, 42, &DetachComponentsFake);
        Set(gTreeVt, 49, &TreeSaveFake);
        Set(gStackVt, 15, &ClearAllFake);
        Set(gCountedVt, 2, &ReleaseFake);
        Set(gCountedVt, 8, &AttachmentSlot8Fake);
        Set(gCountedVt, 61, &ReleaseLoadRefFake);
        Set(gGlobalsVt, 2, &ReleaseFake);
        Set(gGlobalsVt, 3, &GetSimulatorFake);
        Set(gGlobalsVt, 18, &GetRouteManagerFake);
        Set(gGlobalsVt, 24, &GetObjectDefTableFake);
        Set(gGlobalsVt, 26, &GetObjectTableFake);
        Set(gSimulatorVt, 18, &GetTicksFake);
        Set(gRoutesVt, 24, &RemoveObstacleFake);
        Set(gRoutesVt, 29, &RemovePortalFake);
        Set(gRoutesVt, 34, &RemoveLinkFake);
        Set(gDefTableVt, 14, &FindRecordFake);
        Set(gObjectTableVt, 16, &CreateObjectFake);
        Set(gPersistVt, 16, &SaveResourceFake);
        Set(gPersistVt, 17, &DeleteResourceFake);
        Set(gPersistVt, 72, &WriteToFileRefFake);
        Set(gFileRefVt, 11, &GetGroupFake);
        Set(gTablesVt, 2, &ReleaseFake);
        Set(gTablesVt, 4, &SetKeyFake);
        Set(gTablesVt, 14, &IsDirtyFake);
        Set(gTablesVt, 15, &SetDirtyFake);
        Set(gTablesVt, 17, &IsEmptyFake);
        Set(gTrackerVt, 2, &ReleaseFake);
        Set(gTrackerVt, 6, &GetHostFake);
        Set(gHostVt, 11, &GetMainObjectFake);
        Set(gModelVt, 119, &SetTreeHiddenFake);
        Set(gEffectVt, 3, &StartEffectFake);
        Set(gEffectVt, 5, &IsEffectRunningFake);
        Set(gManagerVt, 4, &RemoveByInstanceFake);
        Set(gAllocVt, 4, &AllocFreeFake);
    }
} const gSetup;

// ---- Image cells ----

// One image cell pointed at a world fake for a test's length (restored after).
struct ImageCell {
    void **cell;
    void *saved;
    ImageCell(difftest::Context &ctx, uint32_t rva) : cell(ctx.image.At<void *>(rva)), saved(*cell) {}
    ~ImageCell() { *cell = saved; }
    ImageCell(const ImageCell &) = delete;
    ImageCell &operator=(const ImageCell &) = delete;
};
ImageCell *gPersistCell = nullptr; // 0x10faf6c: the persist system both sides' service getters hand out
ImageCell *gRoutesCell = nullptr;  // 0x10cc2b8: the route manager CachedRouteManager (0x20dee0) hands out
ImageCell *gAllocCell = nullptr;   // 0x10c95d4: the allocator service cache (0x197100 / GZServiceAllocator)

// ---- Building ----

void PutCounted(World &w, std::mt19937 &r, size_t at, size_t counted, uint32_t nullOdds)
{
    if (r() % nullOdds == 0) w.Put<void *>(at, nullptr);
    else w.Link(at, CountedAt(counted));
}

// A vector at `at` over `storage`: `count` elements of `size` bytes, room for `capacity`.
void PutVector(World &w, size_t at, size_t storage, uint32_t count, uint32_t capacity, size_t size)
{
    w.Link(at, storage);
    w.Link(at + 4, storage + count * size);
    w.Link(at + 8, storage + capacity * size);
}

void PutWord(World &w, size_t object, uint32_t index, uint16_t value) { w.Put<uint16_t>(object + kData + 2 * index, value); }

uint32_t gEffectCount = 0;

void BuildEffects(World &w, std::mt19937 &r, uint32_t count)
{
    gEffectCount = count;
    std::vector<TSObjectEffect> effects(count);
    for (TSObjectEffect &e : effects) {
        static constexpr int32_t kPriorities[] = {0, 1, 2, 3, TSObjectEffect::kPlaying};
        e.mKind = r() % 3 ? static_cast<int32_t>(r() % 4) : static_cast<int32_t>(r());
        e.mEffect = reinterpret_cast<cITSVisualEffect *>(w.At(kVisualEffects + 0x10 * (r() % 4)));
        e.mPriority = r() % 6 ? kPriorities[r() % 5] : static_cast<int32_t>(r() % 64) - 32;
        const int32_t offset = static_cast<int32_t>(r() % 7) - 3;
        e.mEndTime = r() % 5 ? static_cast<int32_t>(gTicks) + offset : static_cast<int32_t>(r());
        e.mUnused = r(); // moved with its element by the queue slots
        e.mManager = reinterpret_cast<nGZSceneGraph::cITSEffectsExtension *>(w.At(kManagers + 0x10 * (r() % 2)));
    }
    std::make_heap(effects.begin(), effects.end(), TSObjectEffectLess());
    std::memset(w.At(kEffectStorage), 0, kEffectCapacity * kEffectSize);
    if (count) std::memcpy(w.At(kEffectStorage), effects.data(), count * kEffectSize);
    PutVector(w, kEffects, kEffectStorage, count, kEffectCapacity, kEffectSize);
    tsworld::gPointerCells.push_back(kEffects + 4);
    for (int i = 0; i < kEffectCapacity; ++i) {
        tsworld::gPointerCells.push_back(kEffectStorage + i * kEffectSize + 0x04);
        tsworld::gPointerCells.push_back(kEffectStorage + i * kEffectSize + 0x14);
    }
}

// After QueueTimedEffect / UpdateEffectQueue: every element's +0x10 word is zero again (see the narrowings at the top).
void ZeroEffectUnused(World &w)
{
    for (int i = 0; i < kEffectCapacity; ++i) w.Put<uint32_t>(kEffectStorage + i * kEffectSize + 0x10, 0);
}

// A short cRZString at `at` (a vtable word, the std::string's 16-byte buffer, its size and capacity 15, a count).
void PutShortString(World &w, std::mt19937 &r, size_t at)
{
    w.Put<uint32_t>(at + 0x14, r() % 16);
    w.Put<uint32_t>(at + 0x18, 15);
}

void Build(World &w, uint32_t seed)
{
    std::mt19937 r = tsworld::Randomize(w, seed);
    tsworld::gPointerCells.clear();
    gTicks = r() % 4 ? r() % 1000 : r();
    gDefTableMissing = r() % 3 == 0 && gDetachCase;

    // The object, its companion and the registry's entry objects share the object vtable.
    w.Put<void *>(0, gObjVt);
    w.Put<void *>(kCompanion, gObjVt);
    w.Put<void *>(kTreeVtable, gTreeVt);
    w.Put<void *>(kStackVtable, gStackVt);
    if (r() % 5 || !gDetachCase) w.Link(kContext, kGlobals);
    else w.Put<void *>(kContext, nullptr);
    for (size_t i = 0; i < 3; ++i) PutCounted(w, r, kServices + 4 * i, kCountedServices + i, 3);
    for (size_t i = 0; i < kCountedTotal; ++i) w.Put<void *>(CountedAt(i), gCountedVt);
    w.Put<void *>(kGlobals, gGlobalsVt);
    w.Put<void *>(kSimulator, gSimulatorVt);
    w.Put<void *>(kRoutes, gRoutesVt);
    w.Put<void *>(kCachedRoutes, gRoutesVt);
    w.Put<void *>(kDefTable, gDefTableVt);
    w.Put<void *>(kObjectTable, gObjectTableVt);
    w.Put<void *>(kPersist, gPersistVt);
    w.Put<void *>(kFileRef, gFileRefVt);
    w.Put<void *>(kTables, gTablesVt);
    w.Put<void *>(kTracker, gTrackerVt);
    w.Put<void *>(kHost, gHostVt);
    w.Put<void *>(kModel, gModelVt);
    w.Link(kModel + 4, kModelVbtable);
    w.Put<int32_t>(kModelVbtable, -4);
    w.Put<int32_t>(kModelVbtable + 4, static_cast<int32_t>(kModelBase - (kModel + 4)));
    w.Put<void *>(kModelBase, gCountedVt);
    for (size_t i = 0; i < 4; ++i) w.Put<void *>(kVisualEffects + 0x10 * i, gEffectVt);
    for (size_t i = 0; i < 2; ++i) w.Put<void *>(kManagers + 0x10 * i, gManagerVt);

    // Counted fields.
    PutCounted(w, r, kStringSet, kCountedStringSet, 4);
    PutCounted(w, r, kInventory, kCountedInventory, 4);
    PutCounted(w, r, kAttachment, kCountedAttachment, 3);
    PutCounted(w, r, kDefinition, kCountedDefinition, 4);
    PutCounted(w, r, kField23C, kCounted23C, 4);
    PutCounted(w, r, kSelector, kCountedSelector, 4);
    PutCounted(w, r, kInteraction, kCountedInteraction, 4);
    if (r() % 5) w.Link(kDataTables, kTables);
    else w.Put<void *>(kDataTables, nullptr);

    // Vectors Detach empties (inner word arrays may be non-empty so both sides exercise GZServiceAllocator::deallocate).
    std::memset(w.At(kArrayStorage), 0, 0x30);
    const uint32_t arrayCount = r() % 5;
    for (uint32_t i = 0; i < arrayCount; ++i) {
        if (r() % 2 != 0) {
            const uint32_t cap = 2 + (r() % 7);
            const uint32_t len = r() % (cap + 1);
            PutVector(w, kArrayStorage + 12 * i, kInnerArrayBuf + 0x20 * i, len, cap, sizeof(int16_t));
        }
    }
    PutVector(w, kObjectArrays, kArrayStorage, arrayCount, 4, 12);
    PutVector(w, kCursors, kCursorStorage, r() % 9, 8, 2);
    for (size_t v = 0; v < 3; ++v) {
        const size_t storage = kSlotStorage + 0x20 * v;
        const uint32_t count = r() % 5;
        for (uint32_t i = 0; i < count; ++i) {
            if (r() % 4) w.Link(storage + 4 * i, CountedAt(kCountedSlotElements + i));
            else w.Put<void *>(storage + 4 * i, nullptr);
        }
        PutVector(w, kSlotVectors + 0xc * v, storage, count, 8, 4);
    }
    const uint32_t entries = r() % 4;
    for (uint32_t i = 0; i < entries; ++i) PutShortString(w, r, kEntryStorage + 0x3c * i + 0x08);
    PutVector(w, kNamedEntries, kEntryStorage, entries, 3, 0x3c);
    const uint32_t pairs = r() % 4;
    for (uint32_t i = 0; i < pairs; ++i) {
        PutShortString(w, r, kPairStorage + 0x4c * i + 0x08);
        PutShortString(w, r, kPairStorage + 0x4c * i + 0x28);
    }
    PutVector(w, kNamedPairs, kPairStorage, pairs, 3, 0x4c);
    const uint32_t components = r() % 5;
    for (uint32_t i = 0; i < components; ++i) {
        if (r() % 4) w.Link(kComponentStorage + 8 * i + 4, CountedAt(kCountedComponents + i));
        else w.Put<void *>(kComponentStorage + 8 * i + 4, nullptr);
    }
    PutVector(w, kComponents, kComponentStorage, components, 4, 8);
    // An empty material map whose size word is not yet zero, so clearing it shows.
    w.Link(kMap, kMapHead);
    w.Put<uint32_t>(kMap + 4, r() % 3 ? 0 : r() % 5 + 1);
    w.Link(kMapHead, kMapHead);
    w.Link(kMapHead + 4, kMapHead);
    w.Link(kMapHead + 8, kMapHead);
    w.Put<uint8_t>(kMapHead + 12, 1);
    w.Put<uint8_t>(kMapHead + 13, 1);
    for (const size_t at : {kObjectArrays, kCursors, kSlotVectors, kSlotVectors + 0xc, kSlotVectors + 0x18,
                            kNamedEntries, kNamedPairs, kComponents})
        tsworld::gPointerCells.push_back(at + 4);
    for (const size_t at : {kContext, kServices, kServices + 4, kServices + 8, kStringSet, kInventory, kAttachment,
                            kDefinition, kField23C, kSelector, kInteraction, kDataTables})
        tsworld::gPointerCells.push_back(at);

    // The registry: up to six entries, some null; registry + 0x1a24 is kRegistryList.
    w.Put<void *>(kRegistry, w.At(kRegistryList) - 0x1a24);
    const uint32_t listed = r() % 7;
    for (uint32_t i = 0; i < listed; ++i) {
        w.Put<void *>(kRegistryEntries + 0x10 * i, gObjVt);
        if (r() % 5) w.Link(kRegistryList + 8 + 4 * i, kRegistryEntries + 0x10 * i);
        else w.Put<void *>(kRegistryList + 8 + 4 * i, nullptr);
    }
    w.Link(kRegistryList, kRegistryList + 8);
    w.Link(kRegistryList + 4, kRegistryList + 8 + 4 * listed);

    // Companion state: the id (0, listed, past the list, 0x8000 + a listed number, any), the wish flag, the
    // no-companion bit.
    const uint32_t idPick = r() % 7;
    const uint32_t id = idPick < 2 ? 0 : idPick < 5 ? r() % 8 : idPick < 6 ? 0x8000u | r() % 8 : r();
    w.Put<uint16_t>(kCompanionId, static_cast<uint16_t>(id));
    PutWord(w, 0, 8, static_cast<uint16_t>(r()));
    w.Put<uint32_t>(kStateFlags, r());
    // The companion stands where the object does, half the time; its attribute 1 matches the object's often.
    for (size_t i = 0; i < 3; ++i) {
        const uint32_t word = r() % 4 ? r() % 3 : r();
        w.Put<uint32_t>(kPosition + 4 * i, word);
        w.Put<uint32_t>(kCompanion + kPosition + 4 * i, r() % 3 ? word : r() % 3);
    }
    const uint16_t placement = static_cast<uint16_t>(r() % 3 ? r() % 4 : r());
    PutWord(w, 0, 1, placement);
    PutWord(w, kCompanion, 1, r() % 3 ? placement : static_cast<uint16_t>(r() % 4));
    // Attribute 0x3b of a main object is 0x9c often.
    PutWord(w, 0, 0x3b, r() % 2 ? 0x9c : static_cast<uint16_t>(r() % 3 ? 0x9b : r()));
    PutWord(w, kCompanion, 0x3b, r() % 2 ? 0x9c : static_cast<uint16_t>(r()));
    w.Put<uint16_t>(kObjectId, static_cast<uint16_t>(r() % 3 ? r() % 300 : r()));
    w.Put<uint16_t>(kCompanion + kObjectId, static_cast<uint16_t>(r()));

    BuildEffects(w, r, r() % 4 ? r() % 4 : r() % kEffectCapacity);
    w.Put<void *>(kAllocService, gAllocVt);
    *gPersistCell->cell = w.At(kPersist);
    *gRoutesCell->cell = w.At(kCachedRoutes);
    *gAllocCell->cell = w.At(kAllocService);
    gRandom = r();
}

struct Cells {
    ImageCell persist;
    ImageCell routes;
    ImageCell alloc;
    int32_t *allocGuard;
    int32_t savedAllocGuard;
    explicit Cells(difftest::Context &ctx)
        : persist(ctx, 0x10faf6c), routes(ctx, 0x10cc2b8), alloc(ctx, 0x10c95d4),
          allocGuard(ctx.image.At<int32_t>(0x10c95d8)), savedAllocGuard(*allocGuard)
    {
        *allocGuard = INT32_MIN;
        gPersistCell = &persist;
        gRoutesCell = &routes;
        gAllocCell = &alloc;
    }
    ~Cells()
    {
        *allocGuard = savedAllocGuard;
        gPersistCell = nullptr;
        gRoutesCell = nullptr;
        gAllocCell = nullptr;
    }
};

using Fn0 = uint32_t(__thiscall *)(void *);

// Compares a no-argument slot; `mask` keeps the return bits the slot defines (0 for void). `zeroUnused`: zero the
// effects' +0x10 words afterwards.
void CompareNoArgs(difftest::Context &ctx, const char *name, uint32_t rva, Fn0 ours, uint32_t mask, uint32_t cases,
                   bool zeroUnused = false)
{
    Cells cells(ctx);
    const Fn0 original = ctx.Original<Fn0>(rva);
    auto run = [mask, zeroUnused](Fn0 fn) {
        return [fn, mask, zeroUnused](World &w) {
            const uint32_t ret = fn(w.data) & mask;
            if (zeroUnused) ZeroEffectUnused(w);
            return ret;
        };
    };
    tsworld::Compare(ctx, name, cases, Build, run(original), run(ours));
}

// ---- Detach ----

// The dead storage of the vectors Detach empties, as it was before the call (see the narrowings at the top).
struct DeadStorage {
    size_t at;
    size_t bytes;
};
constexpr DeadStorage kDeadStorage[] = {
    {kArrayStorage, 0x30}, {kEntryStorage, 0x3c * 3}, {kPairStorage, 0x4c * 3}, {kComponentStorage, 0x20}};
uint8_t gDeadBytes[0x400];

void BuildDetach(World &w, uint32_t seed)
{
    gDetachCase = true;
    Build(w, seed);
    gDetachCase = false;
    size_t at = 0;
    for (const DeadStorage &d : kDeadStorage) std::memcpy(gDeadBytes + at, w.At(d.at), d.bytes), at += d.bytes;
}

void RestoreDeadStorage(World &w)
{
    size_t at = 0;
    for (const DeadStorage &d : kDeadStorage) std::memcpy(w.At(d.at), gDeadBytes + at, d.bytes), at += d.bytes;
}

// ---- Detach with material overrides ----

// The material entries the map holds: four counted objects past the others, with their own vtable so their releases
// are counted as well as recorded.
constexpr size_t kCountedMaterialEntries = kCountedTotal;
constexpr size_t kMaterialEntryCount = 4;
static_assert(CountedAt(kCountedMaterialEntries + kMaterialEntryCount) <= kRegistryList);
constexpr const char *kSubsetNames[] = {"body", "hair", "top", "bottom", "shoes", "frame", "cushion"};

void *gMaterialEntryVt[3];
uint32_t gMaterialReleases = 0;
uint32_t gHeldEntries = 0; // the non-null entries the case's map holds
uint8_t gSavedMap[sizeof(MaterialOverrideMap)];

uint32_t __fastcall MaterialEntryAddRefFake(void *self, void *) { return Note(1, self), NextRandom(); }
uint32_t __fastcall MaterialEntryReleaseFake(void *self, void *)
{
    ++gMaterialReleases;
    return Note(2, self), NextRandom();
}

const struct MaterialEntrySetup {
    MaterialEntrySetup()
    {
        Set(gMaterialEntryVt, 1, &MaterialEntryAddRefFake);
        Set(gMaterialEntryVt, 2, &MaterialEntryReleaseFake);
    }
} gMaterialEntrySetup;

MaterialOverrideMap &OverridesOf(World &w)
{
    return *std::launder(reinterpret_cast<MaterialOverrideMap *>(w.At(kMap)));
}

// The Detach world with one to six subset overrides in a real map at +0x288, some entries null.
void BuildDetachOverrides(World &w, uint32_t seed)
{
    BuildDetach(w, seed);
    std::mt19937 r(seed * 7 + 3);
    for (size_t i = 0; i < kMaterialEntryCount; ++i) w.Put<void *>(CountedAt(kCountedMaterialEntries + i), gMaterialEntryVt);
    MaterialOverrideMap &overrides = *::new (w.At(kMap)) MaterialOverrideMap;
    gHeldEntries = 0;
    for (uint32_t i = 0, wanted = 1 + r() % 6; i < wanted; ++i) {
        void *const entry = r() % 5 ? w.At(CountedAt(kCountedMaterialEntries + r() % kMaterialEntryCount)) : nullptr;
        const auto [it, added] = overrides.emplace(cRZString(kSubsetNames[r() % std::size(kSubsetNames)]),
                                                   static_cast<cITSModelMaterialEntry *>(entry));
        if (added && entry) ++gHeldEntries;
    }
    std::memcpy(gSavedMap, w.At(kMap), sizeof(gSavedMap));
    gMaterialReleases = 0;
}

void GameSizedDelete(void *block, size_t) { ::operator delete(block); }

// ---- SetPhaseState's message ----

int gMessageBlocks = 0;

struct FakeServer final : cIGZMessageServer2 {
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void NoteMessage(uint32_t slot, cIGZMessage2 *message)
    {
        const auto *const standard = static_cast<const cRZMessage2Standard *>(message);
        Note(slot, this, standard->mType, tsworld::RelWord(standard->mData[0]), tsworld::RelWord(standard->mData[1]),
             tsworld::RelWord(standard->mData[2]), tsworld::RelWord(standard->mData[3]), standard->mRefCount,
             standard->mFlags);
    }
    bool MessageSend(cIGZMessage2 *message) override { return NoteMessage(17003, message), true; }
    bool MessagePost(cIGZMessage2 *message, bool always) override
    {
        NoteMessage(17004, message);
        Note(17005, this, always);
        return true;
    }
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

uint32_t gPhaseState = 0;

void BuildPhase(World &w, uint32_t seed)
{
    Build(w, seed);
    static constexpr uint32_t kStates[] = {0, 1, 0x100, 0xff, 2};
    gPhaseState = gRandom % 6 < 5 ? kStates[gRandom % 6] : gRandom;
    gRandom = NextRandom();
}

// ---- QueueTimedEffect's arguments ----

struct QueueArgs {
    int32_t kind;
    size_t effect; // 0: none
    int32_t priority;
    int32_t duration;
    size_t manager;
} gQueue;

void BuildQueue(World &w, uint32_t seed)
{
    Build(w, seed);
    std::mt19937 r(seed + 77);
    if (gEffectCount == kEffectCapacity) BuildEffects(w, r, kEffectCapacity - 1); // room for the push
    gQueue.kind = r() % 3 ? static_cast<int32_t>(r() % 4) : static_cast<int32_t>(r());
    gQueue.effect = r() % 6 ? kVisualEffects + 0x10 * (r() % 4) : 0;
    gQueue.priority = r() % 5 ? static_cast<int32_t>(r() % 5) : static_cast<int32_t>(r());
    gQueue.duration = r() % 4 ? static_cast<int32_t>(r() % 7) - 3 : static_cast<int32_t>(r());
    gQueue.manager = kManagers + 0x10 * (r() % 2);
}

} // namespace

// 0x53dc20: Detach, slot 200 (the +4 tree sim's slot 37 lands here through its adjustor).
DIFF_TEST(TSObject_Detach, 0x53dc20)
{
    Cells cells(ctx);
    const Fn0 original = ctx.Original<Fn0>(0x53dc20);
    const Fn0 ours = Ours<Fn0>(&cTSObject::Detach);
    auto run = [](Fn0 fn) {
        return [fn](World &w) {
            fn(w.data);
            RestoreDeadStorage(w);
            return 0u;
        };
    };
    tsworld::Compare(ctx, "Detach", 3000, BuildDetach, run(original), run(ours));
}

// Detach on a filled material map: its clear() releases every entry the map counted (the node destructor 0x1d9ab0
// releases the entry and destroys the name), and the map is left empty. The map's size, whether it walks as empty, whether
// its head node is unchanged and the release count are compared besides the world, then the map is destroyed and its
// bytes put back.
DIFF_TEST(TSObject_DetachMaterialOverrides, 0x53dc20)
{
    Cells cells(ctx);
    const shape::CodePatch gameDelete{0x824624, reinterpret_cast<const void *>(&GameSizedDelete)};
    const Fn0 original = ctx.Original<Fn0>(0x53dc20);
    const Fn0 ours = Ours<Fn0>(&cTSObject::Detach);
    auto run = [&ctx](Fn0 fn) {
        return [fn, &ctx](World &w) {
            fn(w.data);
            RestoreDeadStorage(w);
            if (gMaterialReleases != gHeldEntries)
                ctx.Fail("DetachMaterialOverrides: %u of %u entries released", gMaterialReleases, gHeldEntries);
            // Compare what Detach left in the map before its bytes are put back: the size word, whether the tree
            // walks as empty, and whether the head node (outside the world) is still the one the case allocated.
            MaterialOverrideMap &overrides = OverridesOf(w);
            const auto left = static_cast<uint32_t>(overrides.size());
            const bool walksEmpty = overrides.begin() == overrides.end();
            const bool sameHead = std::memcmp(w.At(kMap), gSavedMap, sizeof(void *)) == 0;
            overrides.~MaterialOverrideMap();
            std::memcpy(w.At(kMap), gSavedMap, sizeof(gSavedMap));
            return (sameHead ? 0x20000u : 0u) | (walksEmpty ? 0x10000u : 0u) | left << 8 | gMaterialReleases;
        };
    };
    tsworld::Compare(ctx, "DetachMaterialOverrides", 1000, BuildDetachOverrides, run(original), run(ours));
}

// 0x53d590: SaveToFileRef, slot 264.
DIFF_TEST(TSObject_SaveToFileRef, 0x53d590)
{
    using Fn = uint32_t(__thiscall *)(void *, void *);
    Cells cells(ctx);
    const Fn original = ctx.Original<Fn>(0x53d590);
    const Fn ours = Ours<Fn>(&cTSObject::SaveToFileRef);
    auto run = [](Fn fn) { return [fn](World &w) { return fn(w.data, w.At(kFileRef)) & 0xffu; }; };
    tsworld::Compare(ctx, "SaveToFileRef", 3000, Build, run(original), run(ours));
}

// 0x52d400: QueueTimedEffect, slot 281.
DIFF_TEST(TSObject_QueueTimedEffect, 0x52d400)
{
    using Fn = void(__thiscall *)(void *, int32_t, void *, int32_t, int32_t, void *);
    Cells cells(ctx);
    const Fn original = ctx.Original<Fn>(0x52d400);
    const Fn ours = Ours<Fn>(&cTSObject::QueueTimedEffect);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            fn(w.data, gQueue.kind, gQueue.effect ? w.At(gQueue.effect) : nullptr, gQueue.priority, gQueue.duration,
               w.At(gQueue.manager));
            ZeroEffectUnused(w);
            return 0u;
        };
    };
    tsworld::Compare(ctx, "QueueTimedEffect", 4000, BuildQueue, run(original), run(ours));
}

// 0x52ea70: ClearEffectQueue, slot 282.
DIFF_TEST(TSObject_ClearEffectQueue, 0x52ea70)
{
    CompareNoArgs(ctx, "ClearEffectQueue", 0x52ea70, Ours<Fn0>(&cTSObject::ClearEffectQueue), 0, 2000);
}

// 0x52ee30: UpdateEffectQueue, slot 283.
DIFF_TEST(TSObject_UpdateEffectQueue, 0x52ee30)
{
    CompareNoArgs(ctx, "UpdateEffectQueue", 0x52ee30, Ours<Fn0>(&cTSObject::UpdateEffectQueue), 0, 5000, true);
}

// 0x53e7a0: SetPhaseState, slot 296.
DIFF_TEST(TSObject_SetPhaseState, 0x53e7a0)
{
    using Fn = void(__thiscall *)(void *, uint32_t);
    Cells cells(ctx);
    FakeServer server;
    ImageCell serverCell(ctx, 0x10f519c);
    *serverCell.cell = &server;
    shape::StandIn mallocs{0x1be3b0, &RZMemory::Malloc, &MessageMalloc};
    shape::StandIn frees{0x1be3a1, &RZMemory::Free, &MessageFree};
    const Fn original = ctx.Original<Fn>(0x53e7a0);
    const Fn ours = Ours<Fn>(&cTSObject::SetPhaseState);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            gMessageBlocks = 0;
            fn(w.data, gPhaseState);
            return static_cast<uint32_t>(gMessageBlocks);
        };
    };
    tsworld::Compare(ctx, "SetPhaseState", 4000, BuildPhase, run(original), run(ours));
}

// 0x544ed0: UnplaceFootprintRects, slot 331.
DIFF_TEST(TSObject_UnplaceFootprintRects, 0x544ed0)
{
    CompareNoArgs(ctx, "UnplaceFootprintRects", 0x544ed0, Ours<Fn0>(&cTSObject::UnplaceFootprintRects), 0xff, 3000);
}

// 0x5aead0: RemoveRouteObstacles (called directly by slot 331).
DIFF_TEST(TSObject_RemoveRouteObstacles, 0x5aead0)
{
    CompareNoArgs(ctx, "RemoveRouteObstacles", 0x5aead0, Ours<Fn0>(&cTSObject::RemoveRouteObstacles), 0, 3000);
}

// 0x5aab80: CreateCompanionObject, slot 353.
DIFF_TEST(TSObject_CreateCompanionObject, 0x5aab80)
{
    CompareNoArgs(ctx, "CreateCompanionObject", 0x5aab80, Ours<Fn0>(&cTSObject::CreateCompanionObject), 0, 4000);
}

// 0x5afa70: UpdateCompanionObject, slot 355.
DIFF_TEST(TSObject_UpdateCompanionObject, 0x5afa70)
{
    CompareNoArgs(ctx, "UpdateCompanionObject", 0x5afa70, Ours<Fn0>(&cTSObject::UpdateCompanionObject), 0, 5000);
}
