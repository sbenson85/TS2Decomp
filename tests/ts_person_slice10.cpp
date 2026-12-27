// Differential tests for cTSPerson slice 10b (lane 261221ag, src/ts/cTSPersonSlice10.cpp):
//   - 0x512120 / 0x51fa30 cITSPerson slots 122 / 123 (PushInteraction, CancelInteraction)
//   - 0x51c800 primary slot 334 (HandleObjectReset)
//   - 0x522470 cITSPerson slot 59 (SetSearching) and its parts 0x522ab0 (RebuildFuriousSimRows) and 0x522c80
//     (RebuildGroup); its third part, 0x5224d0, has its own test in ts_person_slice10_prereqs.cpp and runs for real here
//   - 0x516fd0 cITSPerson slot 150 (CollectReachableRooms)
//
// The person is memory of its size with real queues, reactions, sets and maps in it. Its faces and every other object are
// fakes whose slots log the call (who, slot, arguments) and answer with junk above the width the original reads. Compared:
// the result, the ordered log, the queues (contents and storage words), the interaction slots, the reactions, the
// containers, Person Data, the globals, every object's reference count and the heap blocks each call leaves.
//
// Stood in for on both sides, because each has its own test: PrimPersonObject::StartInteraction, PublishPendingQueue and
// PublishActionQueue (the stand-ins log what is in the queues at that moment), cTSTreeSim::StartTree,
// cEdithObjectTestSim::Begin and RunCheckTree, ObjectPlacement::ValidateInPlace, GetWorldDB and GZCOM. CancelFrontPending,
// CancelFrontAction and the deque members run for real.
//
// Narrowing (docs/verification.md):
//   - The order of the AddRef and Release calls among themselves and the other calls is not compared, the counts at the end
//     are; a call on an interaction nobody holds any more fails the test. (The original takes and drops a reference around
//     several steps that ours writes as one.)
//   - Temporary blocks are compared by what is left at the end, not by how many were taken: ours empties a queue from the
//     back before it fills it again, the original assigns over what is there.
//   - Unchecked in the original, so never null here: the interaction pushed, queue entries, the current interaction outside
//     a sub queue push, the current and the previous interaction when an object is removed, a stack object of an
//     interaction that runs immediately, other persons and their Sim objects, tokens.
#include "code_patch.h"
#include "difftest.h"
#include "ts_person_ours.h"
#include "shape.h"
#include "vt_pairs.h"

#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "rz/cGZAllocatorService.h"
#include "simantics/EdithObjectTestSim.h"
#include "simantics/PrimPerson.h"
#include "simantics/TreeSim.h"
#include "simantics/cEdithObjectModule.h"
#include "simantics/cTSInteraction.h"
#include "ts/cEdithObjectRoomConnectivityGraph.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSAutonomyConstantsClient.h"
#include "ts/cTSInventory.h"
#include "ts/cTSPerson.h"
#include "ts/cTSRoutingObjectAggregate.h"
#include "world/ObjectPlacement.h"
#include "world/cWorldDB.h"

#include <bit>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <random>
#include <vector>

TS2_OWNED_STATIC(uint32_t, 1014408);

namespace {

uint32_t Pick(std::mt19937 &rng, uint32_t n) { return (rng() >> 8) % n; }
bool Chance(std::mt19937 &rng, uint32_t oneIn) { return Pick(rng, oneIn) == 0; }
template <typename T, size_t N> T PickOf(std::mt19937 &rng, const T (&values)[N])
{
    return values[Pick(rng, static_cast<uint32_t>(N))];
}

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDeleteSized(void *p, size_t size) { ::operator delete(p, size); }

template <typename T> struct ScopedGlobal {
    T &slot;
    T saved;
    explicit ScopedGlobal(T &target) : slot(target), saved(target) {}
    ~ScopedGlobal() { slot = saved; }
    ScopedGlobal(const ScopedGlobal &) = delete;
    ScopedGlobal &operator=(const ScopedGlobal &) = delete;
};

// ---- the call log ----

using Log = std::vector<uint32_t>;
Log *gLog = nullptr;
uint32_t gJunk = 0; // above every narrow answer

template <class... W> void Note(W... words)
{
    difftest::NotCounted nc;
    (gLog->push_back(static_cast<uint32_t>(words)), ...);
}
uint32_t Wide(uint16_t v) { return (gJunk & 0xffff0000u) | v; }
uint32_t WideBool(bool yes) { return (gJunk & 0xffffff00u) | (yes ? 1 + (gJunk >> 8 & 0x7f) : 0u); }

template <class F> void Slot(void **vtable, unsigned slot, F function)
{
    vtable[slot] = reinterpret_cast<void *>(function);
}

// ---- both allocators over the counted process heap ----

void *__fastcall ServiceAllocate(void *, void *, uint32_t bytes) { return std::malloc(bytes); }
void __fastcall ServiceFree(void *, void *, void *mem) { std::free(mem); }

class Allocators {
public:
    Allocators() : mService(ts2_rva_10c95d4), mGuard(ts2_rva_10c95d8)
    {
        Slot(mVTable, 3, &ServiceAllocate);
        Slot(mVTable, 4, &ServiceFree);
        mService.slot = &mObject;
        mGuard.slot = INT32_MIN;
    }

private:
    void *mVTable[6]{};
    void **mObject = mVTable;
    ScopedGlobal<void *> mService;
    ScopedGlobal<int> mGuard;
    shape::CodePatch mNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch mDelete{0x824624, shape::CodeOf(&GameDeleteSized)};
};

template <class F> long long BlocksLeft(F &&call)
{
    difftest::AllocationCounter counter;
    call();
    counter.Stop();
    return counter.Blocks();
}

// ============================================================================
// The world: a person and what it deals with
// ============================================================================

struct FakeObject { // a cTSObject
    void **vt = nullptr;
    uint32_t id = 0;
    int32_t refs = 1;
    uint16_t objectId = 0;
    uint16_t reactionCount = 0; // attribute 0x3e
    bool beingDeleted = false;  // flag 0x1000
    bool available = true;
};
struct FakeEntry { // a cITSTreeTableEntry
    void **vt = nullptr;
    bool runImmediately = false;
};
struct FakeInteraction { // a cITSInteraction
    void **vt = nullptr;
    uint32_t id = 0;
    int32_t refs = 0;
    uint32_t serial = 0;
    bool hasSerial = false;
    FakeObject *stackObject = nullptr;
    FakeObject *groupObject = nullptr;
    FakeEntry *entry = nullptr;
    int32_t index = -1;
    int32_t priority = 0;
    uint16_t typeSubQueue = 0;
    uint16_t allowSubQueue = 0;
    int16_t actionTree = 0;
    int16_t arguments[4]{};
    bool passed = false;
    bool flag1 = false, flag6 = false, flag8 = false, flag10 = false;
    uint32_t name = 0; // stands for the string: whose name it carries
};
struct FakeToken { // a cITSInventoryToken
    void **vt = nullptr;
    uint32_t id = 0;
    uint32_t guid = 0;
    int16_t count = 0;
    int16_t properties[3]{};
};
struct FakeInventory {
    void **vt = nullptr;
    std::vector<FakeToken *> tokens;
};
struct FakeOther { // another person's cITSPerson
    void **vt = nullptr;
    uint32_t id = 0;
    FakeObject *sim = nullptr;
    bool hasCurrent = true;
    uint16_t inGroup = 1;
    uint16_t linked = 0;
    uint16_t entry = 0;
    uint16_t object = 0;
};
struct FakeGraph {
    void **vt = nullptr;
};
struct FakeModule { // a cEdithObjectModule: the persons and the graph also at their places in the real one
    void **vt = nullptr;
    uint8_t beforePersons[offsetof(cEdithObjectModule, mPersons) - sizeof(void **)]{};
    cEdithObjectModule::PersonFaceList persons{};
    uint8_t beforeGraph[offsetof(cEdithObjectModule, mRoomConnectivityGraph) - offsetof(cEdithObjectModule, mPersons) -
                        sizeof(cEdithObjectModule::PersonFaceList)]{};
    void *graph = nullptr;
};
static_assert(offsetof(FakeModule, graph) == 0x1b30);
struct FakeRouting { // a cITSRoutingObjectAggregate: its virtual base's face follows the vbptr
    void **vt = nullptr;
    const int32_t *vbtable = nullptr;
    void **baseVt = nullptr;
    int32_t refs = 1;
};
const int32_t kRoutingVbtable[2] = {-4, 4};

constexpr uint32_t kPersonDataCount = 0x100;
constexpr int kObjects = 5;
constexpr int kInteractionCount = 40;
constexpr int kFirstFresh = 28; // what the COM fake hands out
constexpr int kOthers = 5;

struct Tables {
    void *self[368]{}, *face[180]{}, *treeSim[40]{}, *stack[20]{}, *object[368]{}, *interaction[84]{}, *entry[100]{};
    void *token[32]{}, *inventory[32]{}, *other[180]{}, *module[64]{}, *graph[4]{}, *globals[60]{}, *hood[48]{};
    void *neighbors[20]{}, *table[48]{}, *services[70]{}, *com[8]{}, *world[96]{}, *routing[40]{}, *routingBase[20]{};
    Tables();
};
const Tables &Vt()
{
    static const Tables tables;
    return tables;
}
template <size_t N> void **Table(void *const (&table)[N]) { return const_cast<void **>(table); }

struct World {
    // The answers.
    uint16_t personData[kPersonDataCount]{};
    uint32_t flags = 0;
    uint16_t selfObjectId = 9;
    uint16_t simRow = 5;
    uint16_t linkedRow = 0;
    bool available = true;
    bool pendingInterrupt = false;
    bool inputBlocked = false;
    bool checkPasses = true;
    bool debugging = false;
    bool answersRouting = true;
    bool framesDropReactions = true;
    bool insideLot = true;
    bool validInPlace = true;
    uint32_t planAnswers = 0;
    float found[2]{};
    int32_t foundLevel = 0;
    float lotSize[2]{};
    int32_t cell[2]{};
    int32_t cellLevel = 1;
    int16_t cellSlot = 0;
    FakeObject *container = nullptr;
    int32_t facing = 0;
    int32_t frames = 0;
    uint32_t nextSerial = 1000;
    int freshMade = 0;
    bool usedAfterRelease = false;
    int side = 0; // 0 the original, 1 ours

    FakeObject objects[kObjects];
    FakeObject sim; // the person's own Sim object
    FakeInteraction interactions[kInteractionCount];
    FakeEntry entries[2];
    FakeOther others[kOthers];
    std::vector<ifaces::cITSPerson *> otherList;
    FakeInventory inventory;
    FakeInventory *simInventory = nullptr;
    std::vector<FakeToken> tokens;
    std::unique_ptr<FakeModule> module{new FakeModule};
    bool hasModule = true;
    FakeGraph graph;
    FakeRouting routing;
    void **stack = Table(Vt().stack);
    void **globals = Table(Vt().globals);
    void **hood = Table(Vt().hood);
    void **neighbors = Table(Vt().neighbors);
    void **table = Table(Vt().table);
    void **services = Table(Vt().services);
    void **com = Table(Vt().com);
    void **world = Table(Vt().world);

    std::unique_ptr<uint8_t[]> memory{new uint8_t[sizeof(cTSPerson)]{}};
    cTSPerson *person = reinterpret_cast<OurPerson *>(memory.get());
    cTSPersonITS &its = person->mITS;

    World();
    ~World();
    World(const World &) = delete;
    World &operator=(const World &) = delete;

    uint32_t IdOf(const void *pointer) const;
    // Fills one of the person's references without counting it: the person is never destroyed.
    void Lend(size_t offset, void *object) { std::memcpy(memory.get() + offset, &object, sizeof(object)); }
    // The interaction in a slot or queue holds one reference.
    cITSInteraction *Take(FakeInteraction &interaction)
    {
        ++interaction.refs;
        return reinterpret_cast<cITSInteraction *>(&interaction);
    }
    void Queue(RefCountedDeque &queue, FakeInteraction &interaction)
    {
        void *const item = &interaction;
        queue.PushBack(&item);
    }
};
World *gWorld = nullptr;

constexpr uint32_t kSelfWord = 0xf0;
constexpr uint32_t kFaceWord = 0xf1;
constexpr uint32_t kSimWord = 0xf2;

uint32_t World::IdOf(const void *pointer) const
{
    if (!pointer) return 0;
    if (pointer == person) return kSelfWord;
    if (pointer == &person->mITS) return kFaceWord;
    if (pointer == &sim) return kSimWord;
    for (const FakeObject &object : objects)
        if (pointer == &object) return 0x100 + object.id;
    for (const FakeInteraction &interaction : interactions) {
        if (pointer == &interaction) return 0x200 + interaction.id;
        if (pointer == &interaction.name) return 0x300 + interaction.id;
    }
    if (pointer == &services) return 0xe0;
    if (pointer == &globals) return 0xe1;
    return 0xbadbad;
}
uint32_t IdOf(const void *pointer) { return gWorld->IdOf(pointer); }

// ---- the person's faces ----

uint32_t __fastcall Self_FindInterface(void *, void *, uint32_t classId, uint32_t iid, void **out)
{
    Note(0x1009, classId, iid);
    if (gWorld->answersRouting) *out = &gWorld->routing;
    return WideBool(gWorld->answersRouting);
}
void __fastcall Self_SetAttribute(void *, void *, uint32_t index, uint32_t value) { Note(0x100e, index, value); }
uint32_t __fastcall Self_TestFlags(void *, void *, uint32_t mask)
{
    Note(0x1019, mask);
    return WideBool((gWorld->flags & mask) != 0);
}
void __fastcall Self_SetFlags(void *, void *, uint32_t mask, uint32_t on)
{
    Note(0x101a, mask, on & 0xff);
    if (on & 0xff)
        gWorld->flags |= mask;
    else
        gWorld->flags &= ~mask;
}
int32_t __fastcall Self_FacingNotch(void *, void *)
{
    Note(0x102b);
    return gWorld->facing;
}
uint32_t __fastcall Self_ObjectId(void *, void *)
{
    Note(0x102f);
    return Wide(gWorld->selfObjectId);
}
void *__fastcall Self_Module(void *, void *)
{
    Note(0x103f);
    return gWorld->hasModule ? gWorld->module.get() : nullptr;
}
void *__fastcall Self_TreeOwner(void *, void *)
{
    Note(0x1059);
    return &gWorld->services;
}
uint32_t __fastcall Self_EntryTree(void *, void *, uint32_t entry)
{
    Note(0x105d, entry);
    return Wide(static_cast<uint16_t>(0x1000 + entry));
}
void __fastcall Self_SetFacing(void *, void *, int32_t *facing, uint32_t flag) { Note(0x10aa, *facing, flag); }
void __fastcall Self_SetPosition(void *, void *, uint32_t *position, uint32_t height, uint32_t flags)
{
    Note(0x10ab, position[0], position[1], position[2], height, flags);
}
void __fastcall Self_PutInContainer(void *, void *, void *container, int32_t slot, uint32_t flag)
{
    Note(0x10ae, IdOf(container), slot, flag);
}
void __fastcall Self_RemoveFromContainer(void *, void *, uint32_t flag, uint32_t partOnly)
{
    Note(0x10af, flag & 0xff, partOnly & 0xff);
}
uint32_t __fastcall Self_PlanRoute(void *, void *, const TSObjectRouteRequest *r, float *out, int32_t *facing)
{
    Note(0x10ba, r->mHasOrigin, r->mX, r->mY, r->mLevel, r->mDirection, r->mSameRoom, r->mAvoidOccupied, r->mAvoidWalls,
         r->mRespectByteTiles, r->mClearAttr2aBit8, r->mUseMargin, r->mApproachRotation, r->mDestObjectId,
         r->mDestFacingNotch, r->mAllowedDirectionsMask, std::bit_cast<uint32_t>(out[0]),
         std::bit_cast<uint32_t>(out[1]), std::bit_cast<uint32_t>(out[2]), facing != nullptr);
    const bool found = (gWorld->planAnswers & 1) != 0;
    gWorld->planAnswers >>= 1;
    if (found) {
        std::memcpy(out, gWorld->found, sizeof(gWorld->found));
        std::memcpy(out + 2, &gWorld->foundLevel, 4);
    }
    return WideBool(found);
}
void __fastcall Self_CellPosition(void *, void *, int32_t *cell, int32_t *level, void **container, int16_t *slot,
                                  uint8_t *isPlaced)
{
    Note(0x10bb, cell[0], cell[1]);
    std::memcpy(cell, gWorld->cell, sizeof(gWorld->cell));
    *level = gWorld->cellLevel;
    *container = gWorld->container;
    *slot = gWorld->cellSlot;
    *isPlaced = 1;
}
uint32_t __fastcall Self_Available(void *, void *)
{
    Note(0x10bc);
    return WideBool(gWorld->available);
}
uint32_t __fastcall Self_Notify(void *, void *, uint32_t event, uint32_t subject, void *args, uint32_t a, uint32_t b)
{
    Note(0x10ee, event, subject, args != nullptr, a, b);
    return gJunk;
}

void *__fastcall Face_Sim(void *, void *)
{
    Note(0x2008);
    return &gWorld->sim;
}
uint32_t __fastcall Face_GetData(void *, void *, uint32_t field, uint32_t flag)
{
    Note(0x200a, field, flag);
    return Wide(gWorld->personData[field]);
}
void __fastcall Face_SetData(void *, void *, uint32_t field, uint32_t value, uint32_t flag)
{
    Note(0x200b, field, value & 0xffff, flag);
    gWorld->personData[field] = static_cast<uint16_t>(value);
}
uint32_t __fastcall Face_LinkedRow(void *, void *, void *inventory)
{
    Note(0x201b, inventory == &gWorld->inventory);
    return Wide(gWorld->linkedRow);
}
uint32_t __fastcall Face_SimRow(void *, void *)
{
    Note(0x2039);
    return Wide(gWorld->simRow);
}
uint32_t __fastcall Face_Push(void *, void *, FakeInteraction *interaction)
{
    Note(0x207a, IdOf(interaction), IdOf(interaction->groupObject));
    gWorld->Queue(gWorld->its.mPendingQueue, *interaction);
    return gJunk;
}
uint32_t(__thiscall *gOriginalCancel)(void *, uint32_t) = nullptr;
uint32_t __fastcall Face_Cancel(void *, void *, uint32_t serial)
{
    Note(0x207b, serial);
    return gWorld->side == 0 ? gOriginalCancel(&gWorld->its, serial) : Ours(gWorld->its).CancelInteraction(serial);
}
void *__fastcall Face_Current(void *, void *)
{
    Note(0x2084);
    return gWorld->its.mCurrentInteraction.Get();
}
uint32_t __fastcall Face_PendingInterrupt(void *, void *)
{
    Note(0x208a);
    return WideBool(gWorld->pendingInterrupt);
}

void *__fastcall TreeSim_Stack(void *, void *)
{
    Note(0x3004);
    return &gWorld->stack;
}
void __fastcall TreeSim_FramePopped(void *, void *)
{
    Note(0x3009);
    std::vector<cTSPersonObjectRecord> &reactions = gWorld->its.mReactions;
    if (gWorld->framesDropReactions && !reactions.empty() && reactions.back().mFrame > gWorld->frames)
        reactions.pop_back();
}
uint32_t __fastcall TreeSim_CallTree(void *, void *, void *owner, uint32_t stackObjectId, uint32_t treeId,
                                     uint32_t runObjectId, uint32_t word, uint16_t *args, uint32_t result, uint32_t flag)
{
    Note(0x300f, owner == &gWorld->hood, stackObjectId & 0xffff, treeId & 0xffff, runObjectId & 0xffff, word, args[0],
         args[3], result, flag, IdOf(ts2_rva_10daca8), IdOf(ts2_rva_10dacac));
    return gJunk;
}
void __fastcall Stack_Pop(void *, void *, uint32_t debugging, void *context)
{
    Note(0x3106, debugging & 0xff, IdOf(context));
    --gWorld->frames;
}
int32_t __fastcall Stack_Count(void *, void *)
{
    Note(0x310a);
    return gWorld->frames;
}

// ---- other objects ----

uint32_t __fastcall Object_AddRef(FakeObject *self, void *) { return ++self->refs; }
uint32_t __fastcall Object_Release(FakeObject *self, void *) { return --self->refs; }
uint32_t __fastcall Object_GetAttribute(FakeObject *self, void *, uint32_t index)
{
    Note(0x400d, IdOf(self), index);
    return Wide(self->reactionCount);
}
void __fastcall Object_SetAttribute(FakeObject *self, void *, uint32_t index, uint32_t value)
{
    Note(0x400e, IdOf(self), index, value & 0xffff);
    self->reactionCount = static_cast<uint16_t>(value);
}
uint32_t __fastcall Object_TestFlags(FakeObject *self, void *, uint32_t mask)
{
    Note(0x4019, IdOf(self), mask);
    return WideBool(self->beingDeleted);
}
uint32_t __fastcall Object_ObjectId(FakeObject *self, void *)
{
    Note(0x402f, IdOf(self));
    return Wide(self->objectId);
}
void *__fastcall Object_TreeOwner(FakeObject *self, void *)
{
    Note(0x4059, IdOf(self));
    return &gWorld->hood;
}
uint32_t __fastcall Object_Available(FakeObject *self, void *)
{
    Note(0x40bc, IdOf(self));
    return WideBool(self->available);
}
void __fastcall Object_TryQueued(FakeObject *self, void *, void *other, uint32_t flag)
{
    Note(0x40cc, IdOf(self), IdOf(other), flag & 0xff);
}
uint32_t __fastcall Object_Notify(FakeObject *self, void *, uint32_t event, uint32_t subject, void *args, uint32_t a,
                                  uint32_t b)
{
    Note(0x40ee, IdOf(self), event, subject & 0xffff, args != nullptr, a, b);
    return gJunk;
}

// ---- interactions ----

// Every call but AddRef and Release is noted; one on an interaction nobody holds is an error.
uint32_t Seen(const FakeInteraction *self, uint32_t slot)
{
    if (self->refs <= 0) gWorld->usedAfterRelease = true;
    Note(0x5000 + slot, IdOf(self));
    return 0;
}
uint32_t __fastcall Interaction_AddRef(FakeInteraction *self, void *) { return ++self->refs; }
uint32_t __fastcall Interaction_Release(FakeInteraction *self, void *) { return --self->refs; }
uint32_t __fastcall Interaction_SetUp(FakeInteraction *self, void *, void *actor, void *object, int32_t index,
                                      uint32_t priority, void *extra)
{
    Seen(self, 8);
    Note(IdOf(actor), IdOf(object), index, priority, IdOf(extra));
    self->index = index;
    self->priority = static_cast<int32_t>(priority);
    return gJunk;
}
void __fastcall Interaction_ClearIds(FakeInteraction *self, void *) { Seen(self, 10); }
uint32_t __fastcall Interaction_ActionTree(FakeInteraction *self, void *)
{
    Seen(self, 13);
    return Wide(static_cast<uint16_t>(self->actionTree));
}
void *__fastcall Interaction_Arguments(FakeInteraction *self, void *)
{
    Seen(self, 15);
    return self->arguments;
}
void *__fastcall Interaction_StackObject(FakeInteraction *self, void *)
{
    Seen(self, 16);
    return self->stackObject;
}
int32_t __fastcall Interaction_Index(FakeInteraction *self, void *)
{
    Seen(self, 18);
    return self->index;
}
uint32_t __fastcall Interaction_AllowSub(FakeInteraction *self, void *)
{
    Seen(self, 19);
    return Wide(self->allowSubQueue);
}
uint32_t __fastcall Interaction_TypeSub(FakeInteraction *self, void *)
{
    Seen(self, 20);
    return Wide(self->typeSubQueue);
}
int32_t __fastcall Interaction_Priority(FakeInteraction *self, void *)
{
    Seen(self, 22);
    return self->priority;
}
void __fastcall Interaction_Ignore(FakeInteraction *self, void *, uint32_t word)
{
    Seen(self, 23);
    Note(word);
}
void *__fastcall Interaction_Entry(FakeInteraction *self, void *)
{
    Seen(self, 24);
    return self->entry;
}
void *__fastcall Interaction_Name(FakeInteraction *self, void *)
{
    Seen(self, 25);
    return &self->name;
}
void __fastcall Interaction_SetName(FakeInteraction *self, void *, uint32_t *name)
{
    Seen(self, 26);
    Note(IdOf(name));
    self->name = *name;
}
void __fastcall Interaction_AssignSerial(FakeInteraction *self, void *)
{
    Seen(self, 28);
    self->serial = ++gWorld->nextSerial;
    self->hasSerial = true;
}
uint32_t __fastcall Interaction_HasSerial(FakeInteraction *self, void *)
{
    Seen(self, 29);
    return WideBool(self->hasSerial);
}
uint32_t __fastcall Interaction_Serial(FakeInteraction *self, void *)
{
    Seen(self, 30);
    return self->serial;
}
uint32_t __fastcall Interaction_Flag1(FakeInteraction *self, void *)
{
    Seen(self, 33);
    return WideBool(self->flag1);
}
uint32_t __fastcall Interaction_Passed(FakeInteraction *self, void *)
{
    Seen(self, 39);
    return WideBool(self->passed);
}
void __fastcall Interaction_SetFlag4(FakeInteraction *self, void *, uint32_t on)
{
    Seen(self, 42);
    Note(on & 0xff);
}
uint32_t __fastcall Interaction_Flag6(FakeInteraction *self, void *)
{
    Seen(self, 45);
    return WideBool(self->flag6);
}
uint32_t __fastcall Interaction_Flag10(FakeInteraction *self, void *)
{
    Seen(self, 47);
    return (gJunk & 0xffffff00u) | (self->flag10 ? 1u : 0u); // a bool: 0 or 1, and Person Data keeps the byte
}
void __fastcall Interaction_SetFlag10(FakeInteraction *self, void *, uint32_t on)
{
    Seen(self, 48);
    Note(on & 0xff);
    self->flag10 = (on & 0xff) != 0;
}
void __fastcall Interaction_SetFlag8(FakeInteraction *self, void *, uint32_t on)
{
    Seen(self, 54);
    Note(on & 0xff);
    self->flag8 = (on & 0xff) != 0;
}
void *__fastcall Interaction_GroupObject(FakeInteraction *self, void *)
{
    Seen(self, 63);
    return self->groupObject;
}
void __fastcall Interaction_SetGroupObject(FakeInteraction *self, void *, FakeObject *object)
{
    Seen(self, 65);
    Note(IdOf(object));
    self->groupObject = object;
}
void __fastcall Interaction_CancelLinked(FakeInteraction *self, void *, void *exceptPerson)
{
    Seen(self, 67);
    Note(IdOf(exceptPerson));
}
uint32_t __fastcall Entry_RunImmediately(FakeEntry *self, void *)
{
    Note(0x5110);
    return WideBool(self->runImmediately);
}

// ---- services ----

uint32_t __fastcall Services_InputBlocked(void *, void *)
{
    Note(0x6035);
    return (gJunk & 0xffffff00u) | (gWorld->inputBlocked ? 1u : 0u);
}
void *__fastcall Services_OwnEntry(void *, void *)
{
    Note(0x603f);
    return &gWorld->entries[1];
}
uint32_t __fastcall Com_Create(void *, void *, uint32_t classId, uint32_t iid, void **out)
{
    Note(0x6103, classId, iid, *out != nullptr);
    FakeInteraction &fresh = gWorld->interactions[kFirstFresh + gWorld->freshMade++];
    fresh.refs = 1;
    *out = &fresh;
    return gJunk | 1;
}
uint32_t __fastcall World_IsInside(void *, void *, const int32_t *tile)
{
    Note(0x6247, tile[0], tile[1], tile[2]);
    return WideBool(gWorld->insideLot);
}
float __fastcall World_Width(void *, void *)
{
    Note(0x624f);
    return gWorld->lotSize[0];
}
float __fastcall World_Height(void *, void *)
{
    Note(0x6250);
    return gWorld->lotSize[1];
}
void __fastcall Routing_Stop(FakeRouting *, void *) { Note(0x6305); }
uint32_t __fastcall Routing_Release(void ***base, void *)
{
    if (base != &gWorld->routing.baseVt) Note(0xbad);
    return --gWorld->routing.refs;
}
void *__fastcall Globals_Hood(void *, void *)
{
    Note(0x6406);
    return &gWorld->hood;
}
void *__fastcall Globals_Neighbors(void *, void *)
{
    Note(0x640a);
    return &gWorld->neighbors;
}
void *__fastcall Globals_Table(void *, void *)
{
    Note(0x641a);
    return &gWorld->table;
}
void *__fastcall Hood_SimInventory(void *, void *, uint32_t row)
{
    Note(0x6527, row & 0xffff);
    return gWorld->simInventory;
}
void *__fastcall Neighbors_Get(void *, void *, int32_t id, uint32_t includeAll)
{
    Note(0x6610, id, includeAll & 0xff);
    return nullptr;
}
// Not noted: ours reads both fields without the virtual call.
void *__fastcall Module_Persons(FakeModule *self, void *) { return &self->persons; }
void __fastcall Module_TryQueuedWith(void *, void *, void *object) { Note(0x6732, IdOf(object)); }
void *__fastcall Module_Graph(FakeModule *self, void *) { return self->graph; }
uint32_t __fastcall Graph_Collect(void *, void *, void *person, int32_t room, ReachableRoomSet *out)
{
    Note(0x6800, IdOf(person), room, out->size());
    for (int32_t i = 0; i < room % 5; ++i) out->insert(room + i);
    return gJunk & 0xffffff00u; // no answer is needed: slot 150 does not look
}

uint32_t __fastcall Token_Guid(FakeToken *self, void *)
{
    Note(0x7006, self->id);
    return self->guid;
}
uint32_t __fastcall Token_Count(FakeToken *self, void *)
{
    Note(0x7012, self->id);
    return Wide(static_cast<uint16_t>(self->count));
}
int16_t **__fastcall Token_Property(FakeToken *self, void *, int16_t **out, uint32_t index)
{
    Note(0x7018, self->id, index & 0xffff);
    *out = self->properties + static_cast<int16_t>(index);
    return out;
}
FakeToken ***__fastcall Inventory_Begin(FakeInventory *self, void *, FakeToken ***out)
{
    Note(0x711c);
    *out = self->tokens.data();
    return out;
}
FakeToken ***__fastcall Inventory_End(FakeInventory *self, void *, FakeToken ***out)
{
    Note(0x711d);
    *out = self->tokens.data() + self->tokens.size();
    return out;
}

void *__fastcall Other_Sim(FakeOther *self, void *)
{
    Note(0x8008, self->id);
    return self->sim;
}
uint32_t __fastcall Other_GetData(FakeOther *self, void *, uint32_t field, uint32_t flag)
{
    Note(0x800a, self->id, field, flag);
    return Wide(field == 0xa4 ? self->inGroup : field == 0x15 ? self->entry : self->object);
}
uint32_t __fastcall Other_LinkedRow(FakeOther *self, void *, void *inventory)
{
    Note(0x801b, self->id, inventory != nullptr);
    return Wide(self->linked);
}
void *__fastcall Other_Current(FakeOther *self, void *)
{
    Note(0x8084, self->id);
    return self->hasCurrent ? self : nullptr;
}

Tables::Tables()
{
    Slot(self, 9, &Self_FindInterface);
    Slot(self, 14, &Self_SetAttribute);
    Slot(self, 25, &Self_TestFlags);
    Slot(self, 26, &Self_SetFlags);
    Slot(self, 43, &Self_FacingNotch);
    Slot(self, 47, &Self_ObjectId);
    Slot(self, 63, &Self_Module);
    Slot(self, 89, &Self_TreeOwner);
    Slot(self, 93, &Self_EntryTree);
    Slot(self, 170, &Self_SetFacing);
    Slot(self, 171, &Self_SetPosition);
    Slot(self, 174, &Self_PutInContainer);
    Slot(self, 175, &Self_RemoveFromContainer);
    Slot(self, 186, &Self_PlanRoute);
    Slot(self, 187, &Self_CellPosition);
    Slot(self, 188, &Self_Available);
    Slot(self, 238, &Self_Notify);
    Slot(face, 8, &Face_Sim);
    Slot(face, 10, &Face_GetData);
    Slot(face, 11, &Face_SetData);
    Slot(face, 27, &Face_LinkedRow);
    Slot(face, 57, &Face_SimRow);
    Slot(face, 122, &Face_Push);
    Slot(face, 123, &Face_Cancel);
    Slot(face, 132, &Face_Current);
    Slot(face, 138, &Face_PendingInterrupt);
    Slot(treeSim, 4, &TreeSim_Stack);
    Slot(treeSim, 9, &TreeSim_FramePopped);
    Slot(treeSim, 15, &TreeSim_CallTree);
    Slot(stack, 6, &Stack_Pop);
    Slot(stack, 10, &Stack_Count);
    Slot(object, 1, &Object_AddRef);
    Slot(object, 2, &Object_Release);
    Slot(object, 13, &Object_GetAttribute);
    Slot(object, 14, &Object_SetAttribute);
    Slot(object, 25, &Object_TestFlags);
    Slot(object, 47, &Object_ObjectId);
    Slot(object, 89, &Object_TreeOwner);
    Slot(object, 188, &Object_Available);
    Slot(object, 204, &Object_TryQueued);
    Slot(object, 238, &Object_Notify);
    Slot(interaction, 1, &Interaction_AddRef);
    Slot(interaction, 2, &Interaction_Release);
    Slot(interaction, 8, &Interaction_SetUp);
    Slot(interaction, 10, &Interaction_ClearIds);
    Slot(interaction, 13, &Interaction_ActionTree);
    Slot(interaction, 15, &Interaction_Arguments);
    Slot(interaction, 16, &Interaction_StackObject);
    Slot(interaction, 18, &Interaction_Index);
    Slot(interaction, 19, &Interaction_AllowSub);
    Slot(interaction, 20, &Interaction_TypeSub);
    Slot(interaction, 22, &Interaction_Priority);
    Slot(interaction, 23, &Interaction_Ignore);
    Slot(interaction, 24, &Interaction_Entry);
    Slot(interaction, 25, &Interaction_Name);
    Slot(interaction, 26, &Interaction_SetName);
    Slot(interaction, 28, &Interaction_AssignSerial);
    Slot(interaction, 29, &Interaction_HasSerial);
    Slot(interaction, 30, &Interaction_Serial);
    Slot(interaction, 33, &Interaction_Flag1);
    Slot(interaction, 39, &Interaction_Passed);
    Slot(interaction, 42, &Interaction_SetFlag4);
    Slot(interaction, 45, &Interaction_Flag6);
    Slot(interaction, 47, &Interaction_Flag10);
    Slot(interaction, 48, &Interaction_SetFlag10);
    Slot(interaction, 54, &Interaction_SetFlag8);
    Slot(interaction, 63, &Interaction_GroupObject);
    Slot(interaction, 65, &Interaction_SetGroupObject);
    Slot(interaction, 67, &Interaction_CancelLinked);
    Slot(entry, 16, &Entry_RunImmediately);
    Slot(services, 53, &Services_InputBlocked);
    Slot(services, 63, &Services_OwnEntry);
    Slot(com, 3, &Com_Create);
    Slot(world, 71, &World_IsInside);
    Slot(world, 79, &World_Width);
    Slot(world, 80, &World_Height);
    Slot(routing, 5, &Routing_Stop);
    Slot(routingBase, 2, &Routing_Release);
    Slot(globals, 6, &Globals_Hood);
    Slot(globals, 10, &Globals_Neighbors);
    Slot(globals, 26, &Globals_Table);
    Slot(hood, 39, &Hood_SimInventory);
    Slot(neighbors, 16, &Neighbors_Get);
    Slot(module, 45, &Module_Persons);
    Slot(module, 50, &Module_TryQueuedWith);
    Slot(module, 53, &Module_Graph);
    Slot(graph, 0, &Graph_Collect);
    Slot(token, 6, &Token_Guid);
    Slot(token, 18, &Token_Count);
    Slot(token, 24, &Token_Property);
    Slot(inventory, 28, &Inventory_Begin);
    Slot(inventory, 29, &Inventory_End);
    Slot(other, 8, &Other_Sim);
    Slot(other, 10, &Other_GetData);
    Slot(other, 27, &Other_LinkedRow);
    Slot(other, 132, &Other_Current);
}

World::World()
{
    const Tables &vt = Vt();
    shape::VTableAt(person, 0) = Table(vt.self);
    shape::VTableAt(person, 4) = Table(vt.treeSim);
    shape::VTableAt(person, offsetof(cTSPerson, mITS)) = Table(vt.face);
    Lend(0x40, &globals);  // mContext
    Lend(0x48, &services); // mServiceC
    ::new (&its.mPendingQueue) RefCountedDeque();
    ::new (&its.mActionQueue) RefCountedDeque();
    ::new (&its.mHistory) RefCountedDeque();
    ::new (&its.mReactions) std::vector<cTSPersonObjectRecord>();
    ::new (&its.mFuriousSimRows) std::set<int16_t>();
    ::new (&its.mGroupJoinMembers) std::map<std::pair<int16_t, int16_t>, std::set<int16_t>>();
    ::new (&its.mAutonomyBiasRegions) std::vector<AutonomyBiasRegion>();
    person->mBaseFootprintBuilt = 1;
    its.mReactionCountCurrent = 77;

    for (int i = 0; i < kObjects; ++i) {
        objects[i].vt = Table(vt.object);
        objects[i].id = static_cast<uint32_t>(i) + 1;
        objects[i].objectId = static_cast<uint16_t>(0x20 + i);
    }
    sim.vt = Table(vt.object);
    sim.objectId = 0x99;
    for (int i = 0; i < kInteractionCount; ++i) {
        interactions[i].vt = Table(vt.interaction);
        interactions[i].id = static_cast<uint32_t>(i) + 1;
        interactions[i].serial = static_cast<uint32_t>(i) + 1;
        interactions[i].name = static_cast<uint32_t>(i) + 1;
    }
    for (FakeEntry &entry : entries) entry.vt = Table(vt.entry);
    entries[1].runImmediately = true;
    inventory.vt = Table(vt.inventory);
    simInventory = &inventory;
    module->vt = Table(vt.module);
    graph.vt = Table(vt.graph);
    module->graph = &graph;
    routing.vt = Table(vt.routing);
    routing.vbtable = kRoutingVbtable;
    routing.baseVt = Table(vt.routingBase);
}

World::~World()
{
    its.mPendingQueue.~PersonInteractionQueue();
    its.mActionQueue.~PersonInteractionQueue();
    its.mHistory.~PersonInteractionQueue();
    its.mReactions.~vector();
    its.mFuriousSimRows.~set();
    its.mGroupJoinMembers.~map();
    its.mAutonomyBiasRegions.~vector();
}

// ---- the stand-ins ----

void NoteQueue(const RefCountedDeque &queue)
{
    Note(queue.Size());
    for (uint32_t i = 0; i < queue.Size(); ++i) Note(IdOf(*queue.At(i)));
}
void __fastcall Stand_Start(void *self, void *, FakeInteraction *interaction)
{
    Note(0x9001, IdOf(self), IdOf(interaction), gWorld->its.mHistory.Size());
    cTSPersonITS &its = gWorld->its;
    ++interaction->refs;
    cITSInteraction *&current = RawPointer(its.mCurrentInteraction);
    cITSInteraction *&previous = RawPointer(its.mPreviousInteraction);
    if (previous) --reinterpret_cast<FakeInteraction *>(previous)->refs;
    previous = current;
    current = reinterpret_cast<cITSInteraction *>(interaction);
}
void __fastcall Stand_PublishPending(void *self, void *)
{
    Note(0x9002, IdOf(self));
    NoteQueue(gWorld->its.mPendingQueue);
}
void __fastcall Stand_PublishAction(void *self, void *)
{
    Note(0x9003, IdOf(self));
    NoteQueue(gWorld->its.mActionQueue);
}
uint32_t __fastcall Stand_StartTree(void *self, void *, void *owner, uint32_t treeId, uint32_t value)
{
    Note(0x9004, static_cast<uint8_t *>(self) - gWorld->memory.get(), IdOf(owner), treeId & 0xffff, value & 0xffff);
    return gJunk;
}
uint32_t __fastcall Stand_Begin(void *, void *, void *person, void *stackObject, uint32_t flagA, uint32_t flagB)
{
    Note(0x9005, IdOf(person), IdOf(stackObject), flagA & 0xff, flagB & 0xff);
    return gJunk;
}
void __fastcall Stand_RunCheck(void *, void *, FakeInteraction *interaction, uint32_t mode, void *recorder,
                               uint32_t runTree, uint32_t extra, uint32_t bypass)
{
    Note(0x9006, IdOf(interaction), mode, recorder == &gWorld->entries[1], runTree, extra, bypass);
    interaction->passed = gWorld->checkPasses;
}
uint32_t __cdecl Stand_ValidateInPlace(void *subject, void *state)
{
    Note(0x9007, IdOf(subject), state != nullptr);
    return WideBool(gWorld->validInPlace);
}
void *__cdecl Stand_WorldDB() { return &gWorld->world; }
void *__cdecl Stand_GZCOM() { return &gWorld->com; }

struct Stands {
    cEdithObjectTestSim forTable;
    shape::StandIn start{0x520360, &PrimPersonObject::StartInteraction, &Stand_Start};
    shape::StandIn publishPending{0x5208a0, &PrimPersonObject::PublishPendingQueue, &Stand_PublishPending};
    shape::StandIn publishAction{0x520e40, &PrimPersonObject::PublishActionQueue, &Stand_PublishAction};
    shape::StandIn startTree{0x577e10, shape::VirtualMemberCode(&cTSTreeSim::StartTree, vtpair::OurTable(cTSTreeSim::kVTable)),
                             &Stand_StartTree};
    shape::StandIn begin{0x451060, shape::VirtualMemberCode(&cEdithObjectTestSim::Begin, shape::VTableAt(&forTable, 0)),
                         &Stand_Begin};
    shape::StandIn runCheck{0x451f00,
                            shape::VirtualMemberCode(&cEdithObjectTestSim::RunCheckTree, shape::VTableAt(&forTable, 0)),
                            &Stand_RunCheck};
    shape::StandIn validate{0x7e87a0, &ObjectPlacement::ValidateInPlace, &Stand_ValidateInPlace};
    shape::StandIn worldDB{0x20e0b2, &GetWorldDB, &Stand_WorldDB};
    shape::StandIn gzcom{0x1ae18d, &GZCOM, &Stand_GZCOM};
};

// ---- one case, both sides ----

struct Outcome {
    uint32_t result = 0;
    Log log;
    Log state;
    long long blocks = 0;
    bool usedAfterRelease = false;
};

void AddQueue(Log &state, const RefCountedDeque &queue)
{
    const auto *const words = reinterpret_cast<const uint32_t *>(&queue);
    state.insert(state.end(), {words[2], words[3], words[4]}); // the map's size, the offset, the count
    for (uint32_t i = 0; i < queue.Size(); ++i) state.push_back(IdOf(*queue.At(i)));
}

Log StateOf(World &w)
{
    Log state;
    AddQueue(state, w.its.mPendingQueue);
    AddQueue(state, w.its.mActionQueue);
    AddQueue(state, w.its.mHistory);
    for (const void *slot : {w.its.mCurrentInteraction.Get(), w.its.mPreviousInteraction.Get(), w.its.mSelectedInteraction.Get()})
        state.push_back(IdOf(slot));
    for (const cTSPersonObjectRecord &record : w.its.mReactions) state.push_back(IdOf(record.mObject));
    state.push_back(w.its.mReactionCountCurrent);
    state.push_back(w.person->mBaseFootprintBuilt);
    state.push_back(w.flags);
    for (const FakeObject &object : w.objects) {
        state.push_back(static_cast<uint32_t>(object.refs));
        state.push_back(object.reactionCount);
    }
    for (const FakeInteraction &interaction : w.interactions) {
        state.push_back(static_cast<uint32_t>(interaction.refs));
        state.push_back(interaction.name);
        state.push_back(interaction.serial);
        state.push_back(IdOf(interaction.groupObject));
    }
    state.push_back(static_cast<uint32_t>(w.routing.refs));
    state.push_back(IdOf(ts2_rva_10daca8));
    state.push_back(IdOf(ts2_rva_10dacac));
    state.insert(state.end(), std::begin(w.personData), std::end(w.personData));
    state.push_back(0xaaaa);
    for (int16_t row : w.its.mFuriousSimRows) state.push_back(static_cast<uint32_t>(row));
    state.push_back(static_cast<uint32_t>(w.its.mGroupLeaderSimRow));
    for (const auto &[key, members] : w.its.mGroupJoinMembers) {
        state.insert(state.end(), {0xbbbb, static_cast<uint32_t>(key.first), static_cast<uint32_t>(key.second)});
        for (int16_t member : members) state.push_back(static_cast<uint32_t>(member));
    }
    state.push_back(static_cast<uint32_t>(w.its.mAutonomyBiasRegions.size()));
    return state;
}

// Builds the same world for each side with `build`, runs `call(world, side)` and compares what came of it.
template <class Build, class Call>
Outcome RunCase(difftest::Context &ctx, uint32_t seed, Build &&build, Call &&call)
{
    Outcome out[2];
    for (int side = 0; side < 2; ++side) {
        World w;
        gWorld = &w;
        w.side = side;
        gLog = &out[side].log;
        std::mt19937 rng(seed * 2654435761u + 17u);
        gJunk = rng();
        ts2_rva_10daca8 = nullptr;
        ts2_rva_10dacac = nullptr;
        build(w, rng);
        out[side].blocks = BlocksLeft([&] { out[side].result = call(w, side); });
        out[side].state = StateOf(w);
        out[side].usedAfterRelease = w.usedAfterRelease;
        gWorld = nullptr;
        gLog = nullptr;
    }
    ++ctx.cases;
    if (out[0].result != out[1].result) ctx.Fail("seed %u: %u vs %u", seed, out[0].result, out[1].result);
    if (out[0].log != out[1].log) {
        size_t at = 0;
        while (at < out[0].log.size() && at < out[1].log.size() && out[0].log[at] == out[1].log[at]) ++at;
        ctx.Fail("seed %u: calls differ at word %zu (%zu vs %zu words): %x vs %x", seed, at, out[0].log.size(),
                 out[1].log.size(), at < out[0].log.size() ? out[0].log[at] : 0u,
                 at < out[1].log.size() ? out[1].log[at] : 0u);
    }
    if (out[0].state != out[1].state) {
        size_t at = 0;
        while (at < out[0].state.size() && at < out[1].state.size() && out[0].state[at] == out[1].state[at]) ++at;
        ctx.Fail("seed %u: the state differs at word %zu (%zu vs %zu)", seed, at, out[0].state.size(), out[1].state.size());
    }
    if (out[0].blocks != out[1].blocks) ctx.Fail("seed %u: %lld vs %lld blocks", seed, out[0].blocks, out[1].blocks);
    for (int side = 0; side < 2; ++side)
        if (out[side].usedAfterRelease) ctx.Fail("seed %u side %d: a released interaction was used", seed, side);
    return out[0];
}

// How often each kind of call was seen in the original's logs, so that a test that no longer reaches a branch fails.
struct Reached {
    const char *what;
    uint32_t word;
    size_t atLeast;
    size_t seen = 0;
};
template <size_t N> void Tally(Reached (&reached)[N], const Log &log)
{
    for (Reached &r : reached)
        for (uint32_t word : log) r.seen += word == r.word;
}
template <size_t N> void Check(difftest::Context &ctx, const Reached (&reached)[N])
{
    for (const Reached &r : reached)
        if (r.seen < r.atLeast) ctx.Fail("%s: only %zu times: the fixture no longer gets there", r.what, r.seen);
}

constexpr int32_t kPriorities[] = {-1, 0, 1, 5, 20, 50};

// An interaction with random facts; its stack and group objects among the world's, or none.
void Randomize(World &w, std::mt19937 &rng, FakeInteraction &interaction)
{
    interaction.stackObject = Chance(rng, 4) ? nullptr : &w.objects[Pick(rng, 3)];
    interaction.groupObject = Chance(rng, 2) ? nullptr : &w.objects[Pick(rng, 3)];
    interaction.priority = PickOf(rng, kPriorities);
    interaction.flag6 = Chance(rng, 2);
    interaction.flag10 = Chance(rng, 2);
    interaction.allowSubQueue = Chance(rng, 3) ? 0 : 0x100;
    interaction.actionTree = static_cast<int16_t>(rng());
    for (int16_t &argument : interaction.arguments) argument = static_cast<int16_t>(rng());
}

// Queues interactions from `first` on, with the front of the storage used up to a random place.
int FillQueue(World &w, std::mt19937 &rng, RefCountedDeque &queue, int first, uint32_t most)
{
    const uint32_t skipped = Pick(rng, 5);
    void *const nothing = nullptr;
    for (uint32_t i = 0; i < skipped; ++i) queue.PushBack(&nothing);
    for (uint32_t n = Pick(rng, most + 1); n != 0; --n) w.Queue(queue, w.interactions[first++]);
    for (uint32_t i = 0; i < skipped; ++i) queue.PopFront();
    return first;
}

// The interaction slots and queues of a person on a lot.
void BuildInteractions(World &w, std::mt19937 &rng)
{
    for (FakeInteraction &interaction : w.interactions) Randomize(w, rng, interaction);
    RawPointer(w.its.mCurrentInteraction) = w.Take(w.interactions[1]);
    RawPointer(w.its.mPreviousInteraction) = w.Take(w.interactions[2]);
    if (Chance(rng, 2)) RawPointer(w.its.mSelectedInteraction) = w.Take(w.interactions[3]);
    int next = 4;
    next = FillQueue(w, rng, w.its.mPendingQueue, next, 7);
    next = FillQueue(w, rng, w.its.mActionQueue, next, 7);
    FillQueue(w, rng, w.its.mHistory, next, 4);
    for (uint16_t &word : w.personData) word = static_cast<uint16_t>(Chance(rng, 2) ? 0 : rng());
    w.pendingInterrupt = Chance(rng, 2);
}

// ============================================================================
// Slots 122 and 123
// ============================================================================

DIFF_TEST(TSPerson10_PushInteraction, 0x512120)
{
    Allocators allocators;
    Stands stands;
    ScopedGlobal running(ts2_rva_10daca8);
    ScopedGlobal runningFor(ts2_rva_10dacac);
    const auto original = ctx.Original<uint32_t(__thiscall *)(cTSPersonITS *, FakeInteraction *)>(0x512120);
    Reached reached[] = {{"an immediate run", 0x300f, 1000}, {"cancelled entries", 0x40ee, 500},
                         {"named after another", 0x501a, 500}, {"queued as an action", 0x9003, 500},
                         {"queued as pending", 0x9002, 500}};
    size_t refused = 0;
    for (uint32_t seed = 0; seed < 12000; ++seed) {
        const Outcome out = RunCase(
            ctx, seed,
            [&](World &w, std::mt19937 &rng) {
                BuildInteractions(w, rng);
                FakeInteraction &pushed = w.interactions[0];
                pushed.refs = 1;
                pushed.typeSubQueue = Chance(rng, 3) ? 0x100 : 0;
                static constexpr int32_t kIndices[] = {-2, -1, -3, 0, 7};
                pushed.index = PickOf(rng, kIndices);
                pushed.entry = Chance(rng, 6) ? nullptr : &w.entries[Pick(rng, 2)];
                pushed.flag1 = Chance(rng, 3);
                pushed.hasSerial = Chance(rng, 2);
                pushed.stackObject = &w.objects[Pick(rng, 3)];
                if (pushed.typeSubQueue != 0 && Chance(rng, 8)) {
                    --w.interactions[1].refs;
                    RawPointer(w.its.mCurrentInteraction) = nullptr;
                }
                w.inputBlocked = Chance(rng, 2);
                w.checkPasses = !Chance(rng, 4);
                if (Chance(rng, 3)) {
                    ts2_rva_10daca8 = w.Take(w.interactions[3]);
                    ts2_rva_10dacac = Chance(rng, 3) ? static_cast<void *>(&w.services) : &w.its;
                }
            },
            [&](World &w, int side) {
                FakeInteraction *const pushed = &w.interactions[0];
                return side == 0 ? original(&w.its, pushed) & 0xff
                                 : Ours(w.its).PushInteraction(reinterpret_cast<cITSInteraction *>(pushed)) & 0xffu;
            });
        Tally(reached, out.log);
        refused += out.result == 0;
    }
    Check(ctx, reached);
    if (refused < 1000) ctx.Fail("only %zu refused", refused);
}

DIFF_TEST(TSPerson10_CancelInteraction, 0x51fa30)
{
    Allocators allocators;
    Stands stands;
    ScopedGlobal running(ts2_rva_10daca8);
    ScopedGlobal runningFor(ts2_rva_10dacac);
    gOriginalCancel = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(0x51fa30);
    Reached reached[] = {{"a fresh interaction", 0x6103, 500}, {"a cancelled queue entry", 0x40ee, 1000},
                         {"cancelled with the current one", 0x207b, 1000}, {"actions published", 0x9003, 1000},
                         {"pending published", 0x9002, 1000}};
    size_t notFound = 0;
    for (uint32_t seed = 0; seed < 12000; ++seed) {
        uint32_t serial = 0;
        const Outcome out = RunCase(
            ctx, seed,
            [&](World &w, std::mt19937 &rng) {
                BuildInteractions(w, rng);
                // Serials now and then shared, so that one call takes several entries.
                if (Chance(rng, 4))
                    for (int i = 4; i < kFirstFresh; ++i) w.interactions[i].serial = 100 + Pick(rng, 3);
                if (Chance(rng, 6)) {
                    --w.interactions[1].refs;
                    RawPointer(w.its.mCurrentInteraction) = nullptr;
                }
                const uint32_t kind = Pick(rng, 4);
                serial = kind == 0 ? w.interactions[1].serial
                         : kind == 1 ? w.interactions[3].serial
                                     : w.interactions[4 + Pick(rng, 14)].serial;
            },
            [&](World &w, int side) {
                return side == 0 ? gOriginalCancel(&w.its, serial) & 0xff : uint32_t(Ours(w.its).CancelInteraction(serial));
            });
        Tally(reached, out.log);
        notFound += out.result == 0;
    }
    Check(ctx, reached);
    if (notFound < 500) ctx.Fail("only %zu not found", notFound);
}

// ============================================================================
// Primary slot 334
// ============================================================================

DIFF_TEST(TSPerson10_HandleObjectReset, 0x51c800)
{
    Allocators allocators;
    Stands stands;
    ScopedGlobal running(ts2_rva_10daca8);
    ScopedGlobal runningFor(ts2_rva_10dacac);
    const auto original = ctx.Original<uint32_t(__thiscall *)(cTSPerson *, FakeObject *)>(0x51c800);
    Reached reached[] = {{"a restarted main tree", 0x9004, 2000}, {"a popped frame", 0x3106, 1000},
                         {"a reaction without frames", 0x400e, 500}, {"a middle of the lot", 0x624f, 500},
                         {"a planned place", 0x10ba, 1000}, {"back in the container", 0x10ae, 300},
                         {"left out of a group", 0x5041, 1000}, {"a queued action started", 0x40cc, 1000},
                         {"cleared ids", 0x500a, 1000}};
    for (uint32_t seed = 0; seed < 16000; ++seed) {
        bool wholePerson = false;
        const Outcome out = RunCase(
            ctx, seed,
            [&](World &w, std::mt19937 &rng) {
                BuildInteractions(w, rng);
                wholePerson = Chance(rng, 3);
                w.flags = (Chance(rng, 30) ? 0x800u : 0u) | (Chance(rng, 6) ? 0x1000u : 0u) | (Chance(rng, 8) ? 0x40u : 0u) |
                          (rng() & 0xf);
                FakeObject &removed = w.objects[0];
                removed.beingDeleted = Chance(rng, 3);
                // In use or not: Person Data 0x9d and 0x50 name objects.
                w.personData[0x9d] = Chance(rng, 6) ? removed.objectId : 1;
                w.personData[0x50] = Chance(rng, 6) ? removed.objectId : 2;
                w.personData[0] = Chance(rng, 3) ? 3 : 0;
                w.personData[0x40] = Chance(rng, 4) ? 0x100 : 0;

                w.frames = static_cast<int32_t>(Pick(rng, 8));
                w.framesDropReactions = !Chance(rng, 4);
                int32_t frame = 0;
                for (uint32_t n = Pick(rng, 4); n != 0; --n) {
                    frame += static_cast<int32_t>(Pick(rng, 4));
                    FakeObject &object = w.objects[Pick(rng, kObjects)];
                    ++object.reactionCount;
                    w.its.mReactions.emplace_back(reinterpret_cast<cIGZUnknown *>(&object), static_cast<int16_t>(frame),
                                                  Chance(rng, 2));
                }
                if (Chance(rng, 2)) w.Lend(0x44, &w.services); // mDebugService
                w.answersRouting = !Chance(rng, 5);
                w.insideLot = !Chance(rng, 4);
                w.validInPlace = !Chance(rng, 3);
                w.planAnswers = Pick(rng, 4);
                w.found[0] = static_cast<float>(Pick(rng, 640)) * 0.1f;
                w.found[1] = static_cast<float>(Pick(rng, 640)) * 0.1f;
                w.foundLevel = static_cast<int32_t>(Pick(rng, 5));
                w.lotSize[0] = static_cast<float>(Pick(rng, 130)) * 0.5f;
                w.lotSize[1] = static_cast<float>(Pick(rng, 130)) * 0.5f;
                w.cell[0] = static_cast<int32_t>(rng() & 0x3fffff);
                w.cell[1] = static_cast<int32_t>(rng() & 0x3fffff);
                w.cellLevel = 1 + static_cast<int32_t>(Pick(rng, 5));
                w.cellSlot = static_cast<int16_t>(static_cast<int32_t>(Pick(rng, 4)) - 1);
                w.container = Chance(rng, 2) ? nullptr : &w.objects[Pick(rng, kObjects)];
                w.facing = static_cast<int32_t>(Pick(rng, 8));
            },
            [&](World &w, int side) {
                FakeObject *const removed = wholePerson ? nullptr : &w.objects[0];
                return side == 0 ? original(w.person, removed) & 0xff
                                 : w.person->cTSPerson::HandleObjectReset(
                                       reinterpret_cast<ifaces::cTSObject *>(removed)) & 0xffu;
            });
        Tally(reached, out.log);
        if (out.result != 1) ctx.Fail("seed %u: answered %u", seed, out.result);
    }
    Check(ctx, reached);
}

// ============================================================================
// Slot 59 and its parts
// ============================================================================

constexpr uint32_t kFuriousToken = 0xcf505ab0;
constexpr int16_t kRows[] = {0, 1, 5, 7, -2, 32767, -32768};

void BuildBiasInputs(World &w, std::mt19937 &rng)
{
    static constexpr int32_t kOff[] = {1, -1, 0x100};
    ts2_rva_10dac4c = Chance(rng, 20) ? PickOf(rng, kOff) : 0;
    ts2_rva_1014408 = Chance(rng, 20) ? rng() & ~4u : rng() | 4u;
    w.available = !Chance(rng, 15);
    w.simRow = static_cast<uint16_t>(PickOf(rng, kRows));
    w.linkedRow = static_cast<uint16_t>(PickOf(rng, kRows));
    if (Chance(rng, 20)) w.simInventory = nullptr;

    w.tokens.resize(Pick(rng, 7));
    for (FakeToken &token : w.tokens) {
        token.vt = Table(Vt().token);
        token.id = static_cast<uint32_t>(w.inventory.tokens.size()) + 1;
        token.guid = Chance(rng, 4) ? rng() : kFuriousToken;
        static constexpr int16_t kCounts[] = {-1, 0, 1, 2, 2, 2, 3};
        token.count = PickOf(rng, kCounts);
        for (int16_t &property : token.properties) property = PickOf(rng, kRows);
        w.inventory.tokens.push_back(&token);
    }
    for (int i = 0; i < kOthers; ++i) {
        FakeOther &other = w.others[i];
        other.vt = Table(Vt().other);
        other.id = static_cast<uint32_t>(i) + 1;
        other.sim = Chance(rng, 5) ? &w.sim : &w.objects[i];
        other.hasCurrent = !Chance(rng, 6);
        other.inGroup = Chance(rng, 6) ? 0 : 0x100;
        other.linked = Chance(rng, 5) ? static_cast<uint16_t>(PickOf(rng, kRows)) : w.linkedRow;
        other.entry = static_cast<uint16_t>(PickOf(rng, kRows));
        other.object = static_cast<uint16_t>(Chance(rng, 2) ? 3 : PickOf(rng, kRows));
        w.objects[i].available = !Chance(rng, 6);
        w.objects[i].objectId = static_cast<uint16_t>(PickOf(rng, kRows));
    }
    for (uint32_t n = Pick(rng, kOthers + 1); n != 0; --n)
        w.otherList.push_back(reinterpret_cast<ifaces::cITSPerson *>(&w.others[n - 1]));
    w.module->persons = {w.otherList.data(), w.otherList.data() + w.otherList.size(), w.otherList.data() + w.otherList.size()};

    // What the last time left.
    for (uint32_t n = Pick(rng, 3); n != 0; --n) w.its.mFuriousSimRows.insert(PickOf(rng, kRows));
    for (uint32_t n = Pick(rng, 3); n != 0; --n)
        w.its.mGroupJoinMembers[{PickOf(rng, kRows), PickOf(rng, kRows)}].insert(PickOf(rng, kRows));
    w.its.mGroupLeaderSimRow = 88;
    w.its.mAutonomyBiasRegions.resize(Pick(rng, 3));
}

template <class Call> void RunBias(difftest::Context &ctx, uint32_t salt, Call &&call)
{
    Allocators allocators;
    ScopedGlobal off(ts2_rva_10dac4c);
    ScopedGlobal features(ts2_rva_1014408);
    ScopedGlobal running(ts2_rva_10daca8);
    ScopedGlobal runningFor(ts2_rva_10dacac);
    size_t rows = 0, members = 0;
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        uint32_t flag = 0;
        RunCase(
            ctx, seed ^ salt,
            [&](World &w, std::mt19937 &rng) {
                BuildBiasInputs(w, rng);
                flag = (rng() & 0xffffff00u) | (Chance(rng, 3) ? 0u : 1 + Pick(rng, 255)); // the low byte counts
            },
            [&](World &w, int side) {
                call(w, side, flag);
                rows += w.its.mFuriousSimRows.size();
                members += w.its.mGroupJoinMembers.size();
                return 0u;
            });
    }
    if (rows + members < 4000) ctx.Fail("only %zu rows and %zu groups: the fixture gathers nothing", rows, members);
}

DIFF_TEST(TSPerson10_RebuildFuriousSimRows, 0x522ab0)
{
    const auto original = ctx.Original<void(__thiscall *)(cTSPerson *, void *)>(0x522ab0);
    RunBias(ctx, 0x522ab0, [&](World &w, int side, uint32_t) {
        if (side == 0) original(w.person, w.simInventory);
        else w.person->RebuildFuriousSimRows(reinterpret_cast<cITSInventory *>(w.simInventory));
    });
}

DIFF_TEST(TSPerson10_RebuildGroup, 0x522c80)
{
    const auto original = ctx.Original<void(__thiscall *)(cTSPerson *, void *, uint32_t)>(0x522c80);
    RunBias(ctx, 0x522c80, [&](World &w, int side, uint32_t flag) {
        if (side == 0) original(w.person, w.simInventory, flag);
        else w.person->RebuildGroup(reinterpret_cast<cITSInventory *>(w.simInventory), flag);
    });
}

DIFF_TEST(TSPerson10_SetSearching, 0x522470)
{
    const auto original = ctx.Original<void(__thiscall *)(cTSPersonITS *, uint32_t)>(0x522470);
    RunBias(ctx, 0x522470, [&](World &w, int side, uint32_t flag) {
        if (side == 0) original(&w.its, flag);
        else Ours(w.its).SetSearching(flag);
    });
}

// ============================================================================
// Slot 150
// ============================================================================

DIFF_TEST(TSPerson10_CollectReachableRooms, 0x516fd0)
{
    Allocators allocators;
    ScopedGlobal running(ts2_rva_10daca8);
    ScopedGlobal runningFor(ts2_rva_10dacac);
    const auto original = ctx.Original<uint32_t(__thiscall *)(cTSPersonITS *, ReachableRoomSet *, int32_t)>(0x516fd0);
    size_t roomsSeen = 0;
    for (uint32_t seed = 0; seed < 600; ++seed) {
        int32_t room = 0;
        uint32_t before = 0;
        Log rooms[2];
        RunCase(
            ctx, seed,
            [&](World &w, std::mt19937 &rng) {
                w.hasModule = !Chance(rng, 5);
                if (Chance(rng, 5)) w.module->graph = nullptr;
                room = static_cast<int32_t>(rng() & 0x8000ffffu);
                before = Pick(rng, 40);
            },
            [&](World &w, int side) {
                ReachableRoomSet out;
                for (uint32_t i = 0; i < before; ++i) out.insert(1000 + static_cast<int32_t>(i));
                const uint32_t result =
                    side == 0 ? original(&w.its, &out, room) & 0xff : uint32_t(Ours(w.its).CollectReachableRooms(&out, room));
                difftest::NotCounted nc;
                for (int32_t r : out) rooms[side].push_back(static_cast<uint32_t>(r));
                rooms[side].push_back(static_cast<uint32_t>(out.bucket_count()));
                return result;
            });
        roomsSeen += rooms[0].size() - 1;
        if (rooms[0] != rooms[1]) ctx.Fail("seed %u: rooms differ (%zu vs %zu)", seed, rooms[0].size(), rooms[1].size());
    }
    if (roomsSeen < 200) ctx.Fail("only %zu rooms", roomsSeen);
}

// ============================================================================
// RefCountedDeque: the members this slice added
// ============================================================================

DIFF_TEST(TSPerson10_DequeAssign, 0x50d180)
{
    Allocators allocators;
    // The toolchain's _Assign_range over two iterators {proxy, offset}: hidden in every queue's copy assignment.
    struct Iterator {
        const void *deque;
        uint32_t offset;
    };
    const auto original = ctx.Original<void(__thiscall *)(RefCountedDeque *, Iterator, Iterator)>(0x50d180);
    ScopedGlobal running(ts2_rva_10daca8);
    ScopedGlobal runningFor(ts2_rva_10dacac);
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        RunCase(
            ctx, seed,
            [&](World &w, std::mt19937 &rng) {
                const int next = FillQueue(w, rng, w.its.mPendingQueue, 0, 9);
                FillQueue(w, rng, w.its.mActionQueue, Chance(rng, 3) ? 0 : next, 9);
            },
            [&](World &w, int side) {
                RefCountedDeque &from = w.its.mActionQueue;
                const uint32_t offset = reinterpret_cast<const uint32_t *>(&from)[3];
                if (side == 0) original(&w.its.mPendingQueue, {&from, offset}, {&from, offset + from.Size()});
                else w.its.mPendingQueue.Assign(from);
                return 0u;
            });
    }
}

} // namespace
