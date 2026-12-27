// Differential tests for the leaves under cTSPerson slice 10 (lane 261221ad):
//   - 0x5224d0 cTSPerson::RebuildAutonomyBiasRegions (src/ts/cTSPersonSlice10Prereqs.cpp)
//   - 0x4252f0 / 0x428330 cEdithObjectModule slots 50 / 53 (src/simantics/cEdithObjectModule.cpp)
//   - 0x427970 cEdithObjectRoomConnectivityGraph slot 0 (src/ts/cEdithObjectRoomConnectivityGraph.cpp)
//   - 0x7e87a0 / 0x7e88a0 ObjectPlacement::ValidateInPlace / ValidatePartInPlace (src/world/ObjectPlacement.cpp)
//
// Every game object is a fake whose slots log the call (who, slot, arguments) and answer with junk above the width the
// original reads. Compared: the result, the ordered log, reference counts, the containers written, and the blocks each
// call allocates and frees (the allocator service is stood in with malloc / free, so its blocks are counted too).
//
// Narrowing (docs/verification.md):
//   - 0x5224d0: finite tunings; non-null tokens, neighbour manager, object table and GetSimObject() (unchecked in the
//     original). AutonomyBiasRegion::mPad0E is not compared: the original leaves the stack's bytes there and nothing
//     reads them.
//   - 0x4252f0: non-null persons and Sim objects (unchecked in the original).
//   - 0x427970: edges name existing nodes; non-null Sim object and function table (unchecked in the original). The check
//     tree's id is compared as 16 bits: the original pushes a stack word whose upper half it never wrote.
//   - 0x7e87a0 / 0x7e88a0: non-null main object of each part (unchecked in the original). ValidateSteps,
//     CheckSlotAttachment and the ground height are stood in on both sides; the reports are real.
#include "code_patch.h"
#include "difftest.h"
#include "ts_person_ours.h"
#include "shape.h"

#include "ifaces/ObjectModule.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "simantics/PrimSpatialHelpers.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cEdithObjectRoomConnectivityGraph.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSAutonomyConstantsClient.h"
#include "ts/cTSInventory.h"
#include "ts/cTSPerson.h"
#include "world/ObjectPlacement.h"
#include "world/SnapState.h"
#include "world/WorldHeights.h"
#include "world/cWorldDB.h"

#include <algorithm>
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
uint32_t Dirty16(std::mt19937 &rng, int16_t v) { return (rng() & 0xffff0000u) | static_cast<uint16_t>(v); }
// An al answer: yes as any nonzero byte, junk above it.
uint32_t DirtyBool(std::mt19937 &rng, bool yes) { return (rng() & 0xffffff00u) | (yes ? 1 + Pick(rng, 255) : 0u); }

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

template <class... W> void Note(W... words)
{
    difftest::NotCounted nc;
    (gLog->push_back(static_cast<uint32_t>(words)), ...);
}

template <class F> void Slot(void **vtable, unsigned slot, F function)
{
    vtable[slot] = reinterpret_cast<void *>(function);
}

// ---- both allocators over the counted process heap ----

void *__fastcall ServiceAllocate(void *, void *, uint32_t bytes) { return std::malloc(bytes); }
void __fastcall ServiceFree(void *, void *, void *mem) { std::free(mem); }

class Allocators {
public:
    Allocators() : mService(*GameAddress<void *>(0x10c95d4)), mGuard(*GameAddress<int32_t>(0x10c95d8))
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
    ScopedGlobal<int32_t> mGuard;
    shape::CodePatch mNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch mDelete{0x824624, shape::CodeOf(&GameDeleteSized)};
};

struct Heap {
    size_t allocations = 0;
    long long blocks = 0;
    long long bytes = 0;
    bool operator==(const Heap &) const = default;
};
template <class F> Heap Counting(F &&call)
{
    difftest::AllocationCounter counter;
    call();
    counter.Stop();
    return {counter.Allocations(), counter.Blocks(), counter.Bytes()};
}

// ============================================================================
// 1. cTSPerson::RebuildAutonomyBiasRegions (0x5224d0)
// ============================================================================

constexpr uint32_t kFurious = 0xcf505ab0;
constexpr uint32_t kGroup = 0xef5079e1;
constexpr uint32_t kAttraction = 0x2f4d6811;

struct FakeSim { // a cTSObject
    void **vt;
    uint32_t id;
    uint32_t available;
    nTSWorld::WorldPoint position;
    uint32_t room;
};
struct FakePerson { // a cITSPerson
    void **vt;
    uint32_t id;
    FakeSim *sim;
};
struct FakeNeighbor {
    void **vt;
    uint32_t id;
    uint32_t handle;
};
struct FakeToken {
    void **vt;
    uint32_t id;
    uint32_t guid;
    uint32_t count;
    std::vector<int16_t> properties;
};
struct FakeInventory {
    void **vt;
    std::vector<FakeToken *> tokens;
};

constexpr int kSims = 6;
struct BiasWorld {
    void **globalsVt;
    void **neighborsVt;
    void **objectsVt;
    FakeNeighbor neighbors[kSims];
    bool hasNeighbor[kSims];
    FakePerson persons[kSims];
    bool hasPerson[kSims];
    FakeSim sims[kSims];
    int16_t rows[kSims];
    uint32_t selfAvailable;
    uint32_t selfRow;
};
BiasWorld *gBias = nullptr;

void *__fastcall Globals_Neighbors(void *, void *)
{
    Note(0x10a);
    return &gBias->neighborsVt;
}
void *__fastcall Globals_Objects(void *, void *)
{
    Note(0x11a);
    return &gBias->objectsVt;
}
void *__fastcall Neighbors_Get(void *, void *, int32_t id, uint32_t includeAll)
{
    Note(0x210, id, includeAll & 0xff);
    for (int i = 0; i < kSims; ++i)
        if (gBias->rows[i] == id) return gBias->hasNeighbor[i] ? &gBias->neighbors[i] : nullptr;
    return nullptr;
}
uint32_t __fastcall Neighbor_Handle(FakeNeighbor *self, void *)
{
    Note(0x30f, self->id);
    return self->handle;
}
void *__fastcall Objects_Find(void *, void *, uint32_t handle)
{
    Note(0x42b, handle);
    for (int i = 0; i < kSims; ++i)
        if (gBias->neighbors[i].handle == handle) return gBias->hasPerson[i] ? &gBias->persons[i] : nullptr;
    return nullptr;
}
void *__fastcall Person_Sim(FakePerson *self, void *)
{
    Note(0x508, self->id);
    return self->sim;
}
uint32_t __fastcall Sim_Available(FakeSim *self, void *)
{
    Note(0x6bc, self->id);
    return self->available;
}
void *__fastcall Sim_Position(FakeSim *self, void *, nTSWorld::WorldPoint *out)
{
    Note(0x62a, self->id);
    *out = self->position;
    return out;
}
uint32_t __fastcall Sim_Room(FakeSim *self, void *)
{
    Note(0x683, self->id);
    return self->room;
}
uint32_t __fastcall Self_Available(void *, void *)
{
    Note(0x7bc);
    return gBias->selfAvailable;
}
uint32_t __fastcall Self_Row(void *, void *)
{
    Note(0x739);
    return gBias->selfRow;
}
uint32_t __fastcall Token_Guid(FakeToken *self, void *)
{
    Note(0x806, self->id);
    return self->guid;
}
uint32_t __fastcall Token_Count(FakeToken *self, void *)
{
    Note(0x812, self->id);
    return self->count;
}
int16_t **__fastcall Token_Property(FakeToken *self, void *, int16_t **out, uint32_t index)
{
    Note(0x818, self->id, index & 0xffff);
    *out = self->properties.data() + static_cast<int16_t>(index);
    return out;
}
FakeToken ***__fastcall Inventory_Begin(FakeInventory *self, void *, FakeToken ***out)
{
    Note(0x91c);
    *out = self->tokens.data();
    return out;
}
FakeToken ***__fastcall Inventory_End(FakeInventory *self, void *, FakeToken ***out)
{
    Note(0x91d);
    *out = self->tokens.data() + self->tokens.size();
    return out;
}

// The parts of a cTSPerson the function reads, in memory of its size.
struct BiasPerson {
    std::unique_ptr<uint8_t[]> memory{new uint8_t[sizeof(cTSPerson)]{}};
    cTSPerson *person = reinterpret_cast<OurPerson *>(memory.get());

    BiasPerson(void **vtable, void **faceVtable, void *globals)
    {
        shape::VTableAt(person, 0) = vtable;
        shape::VTableAt(person, offsetof(cTSPerson, mITS)) = faceVtable;
        shape::VTableAt(person, offsetof(cTSPerson, mContext)) = static_cast<void **>(globals); // borrowed: no AddRef
        ::new (&person->mITS.mAutonomyBiasRegions) std::vector<AutonomyBiasRegion>();
        ::new (&person->mITS.mFuriousSimRows) std::set<int16_t>();
    }
    ~BiasPerson()
    {
        person->mITS.mFuriousSimRows.~set();
        person->mITS.mAutonomyBiasRegions.~vector();
    }
    BiasPerson(const BiasPerson &) = delete;
    BiasPerson &operator=(const BiasPerson &) = delete;
};

Log RegionWords(const std::vector<AutonomyBiasRegion> &regions)
{
    Log words;
    for (const AutonomyBiasRegion &r : regions)
        for (uint32_t w : {std::bit_cast<uint32_t>(r.mX), std::bit_cast<uint32_t>(r.mY), uint32_t(r.mLevel),
                           uint32_t(uint16_t(r.mRoomId)), std::bit_cast<uint32_t>(r.mWeight),
                           std::bit_cast<uint32_t>(r.mInnerRadius), std::bit_cast<uint32_t>(r.mOuterRadius),
                           uint32_t(r.mFlags)})
            words.push_back(w);
    return words;
}

DIFF_TEST(TSPerson10_RebuildAutonomyBiasRegions, 0x5224d0)
{
    Allocators allocators;
    const auto orig = ctx.Original<void(__thiscall *)(cTSPerson *, void *)>(0x5224d0);

    void *globalsVt[32]{}, *neighborsVt[20]{}, *objectsVt[48]{}, *neighborVt[20]{}, *personVt[12]{}, *simVt[200]{};
    void *selfVt[200]{}, *selfFaceVt[64]{}, *tokenVt[32]{}, *inventoryVt[32]{};
    Slot(globalsVt, 10, &Globals_Neighbors);
    Slot(globalsVt, 26, &Globals_Objects);
    Slot(neighborsVt, 16, &Neighbors_Get);
    Slot(neighborVt, 15, &Neighbor_Handle);
    Slot(objectsVt, 43, &Objects_Find);
    Slot(personVt, 8, &Person_Sim);
    Slot(simVt, 188, &Sim_Available);
    Slot(simVt, 42, &Sim_Position);
    Slot(simVt, 131, &Sim_Room);
    Slot(selfVt, 188, &Self_Available);
    Slot(selfFaceVt, 57, &Self_Row);
    Slot(tokenVt, 6, &Token_Guid);
    Slot(tokenVt, 18, &Token_Count);
    Slot(tokenVt, 24, &Token_Property);
    Slot(inventoryVt, 28, &Inventory_Begin);
    Slot(inventoryVt, 29, &Inventory_End);

    ScopedGlobal<int32_t> off(ts2_rva_10dac4c);
    ScopedGlobal<uint32_t> features(ts2_rva_1014408);
    float *const tunings[] = {&ts2_rva_101453c, &ts2_rva_1014540, &ts2_rva_1014544, &ts2_rva_1014548, &ts2_rva_101454c,
                              &ts2_rva_1014550, &ts2_rva_1014568, &ts2_rva_101456c, &ts2_rva_1014570};
    std::vector<std::unique_ptr<ScopedGlobal<float>>> savedTunings;
    for (float *t : tunings) savedTunings.push_back(std::make_unique<ScopedGlobal<float>>(*t));

    static constexpr int16_t kRows[kSims] = {0, 1, 7, -2, 32767, -32768};
    static constexpr float kTunings[] = {-1.0f, 0.0f, 0.25f, 1.0f, 1.5f, 3.0f, 4.0f, 7.3f};
    static constexpr int16_t kStrengths[] = {0, 1, -1, 33, 50, -77, 100, 32767, -32768};
    static constexpr int16_t kFewCounts[] = {0, 1, -3};
    static constexpr int32_t kOff[] = {1, -1, 0x100};
    static constexpr float kPlaces[] = {-3.5f, 0.0f, 1.25f, 17.5f, 40.0f};
    static constexpr uint32_t kGuids[] = {kFurious, kGroup, kAttraction};
    size_t regionsSeen = 0;

    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 rng(seed ^ 0x5224d0u);
        ts2_rva_10dac4c = Chance(rng, 20) ? PickOf(rng, kOff) : 0;
        ts2_rva_1014408 = Chance(rng, 20) ? rng() & ~4u : rng() | 4u;
        for (float *t : tunings) *t = PickOf(rng, kTunings);

        BiasWorld world{};
        world.globalsVt = globalsVt;
        world.neighborsVt = neighborsVt;
        world.objectsVt = objectsVt;
        world.selfAvailable = DirtyBool(rng, !Chance(rng, 20));
        world.selfRow = Dirty16(rng, PickOf(rng, kRows));
        for (int i = 0; i < kSims; ++i) {
            const uint32_t id = i + 1;
            world.rows[i] = kRows[i];
            world.neighbors[i] = {neighborVt, id, 0x1000u * id + 5};
            world.hasNeighbor[i] = !Chance(rng, 10);
            world.persons[i] = {personVt, id, &world.sims[i]};
            world.hasPerson[i] = !Chance(rng, 10);
            FakeSim &sim = world.sims[i];
            sim.vt = simVt;
            sim.id = id;
            sim.available = DirtyBool(rng, !Chance(rng, 8));
            sim.position.x = PickOf(rng, kPlaces);
            sim.position.y = PickOf(rng, kPlaces);
            sim.position.level = static_cast<int32_t>(Pick(rng, 5)) - 1;
            sim.room = Dirty16(rng, static_cast<int16_t>(static_cast<int32_t>(Pick(rng, 5)) - 1));
        }
        gBias = &world;

        const int16_t leader = PickOf(rng, kRows);
        std::vector<FakeToken> tokens(Pick(rng, 8));
        FakeInventory inventory{inventoryVt, {}};
        for (FakeToken &token : tokens) {
            token.vt = tokenVt;
            token.id = static_cast<uint32_t>(inventory.tokens.size()) + 1;
            token.guid = Chance(rng, 10) ? rng() : PickOf(rng, kGuids);
            // The count is read as 16 bits; the list always has the three properties a branch may read.
            token.count = Dirty16(rng, Chance(rng, 6) ? PickOf(rng, kFewCounts) : static_cast<int16_t>(2 + Pick(rng, 3)));
            const int16_t row = Chance(rng, 12) ? int16_t(99) : Chance(rng, 2) ? leader : PickOf(rng, kRows);
            const int16_t strength = PickOf(rng, kStrengths);
            const auto other = static_cast<int16_t>(rng());
            if (token.guid == kFurious) token.properties = {row, other, strength};
            else token.properties = {strength, row, other};
            inventory.tokens.push_back(&token);
        }
        void *const passed = Chance(rng, 30) ? nullptr : &inventory;

        std::vector<int16_t> furious;
        for (uint32_t n = Pick(rng, 3); n != 0; --n) furious.push_back(PickOf(rng, kRows));
        const uint32_t before = Pick(rng, 4); // regions of the last time, with and without room left
        const uint32_t reserved = Pick(rng, 6);

        Log logs[2], regions[2];
        Heap heap[2];
        for (int side = 0; side < 2; ++side) {
            BiasPerson p(selfVt, selfFaceVt, &world.globalsVt);
            p.person->mITS.mGroupLeaderSimRow = leader;
            p.person->mITS.mFuriousSimRows.insert(furious.begin(), furious.end());
            p.person->mITS.mAutonomyBiasRegions.reserve(reserved);
            p.person->mITS.mAutonomyBiasRegions.resize(before);
            gLog = &logs[side];
            heap[side] = Counting([&] {
                if (side == 0) orig(p.person, passed);
                else p.person->RebuildAutonomyBiasRegions(static_cast<cITSInventory *>(passed));
            });
            regions[side] = RegionWords(p.person->mITS.mAutonomyBiasRegions);
        }
        gLog = nullptr;
        ++ctx.cases;
        regionsSeen += regions[0].size() / 8;
        if (logs[0] != logs[1]) ctx.Fail("seed %u: calls differ (%zu vs %zu words)", seed, logs[0].size(), logs[1].size());
        if (regions[0] != regions[1])
            ctx.Fail("seed %u: regions differ (%zu vs %zu)", seed, regions[0].size() / 8, regions[1].size() / 8);
        if (heap[0] != heap[1]) ctx.Fail("seed %u: heap use differs", seed);
    }
    gBias = nullptr;
    if (regionsSeen < 1000) ctx.Fail("only %zu regions made: the fixture no longer reaches the tail", regionsSeen);
}

// ============================================================================
// 2. cEdithObjectModule slots 50 and 53 (0x4252f0, 0x428330)
// ============================================================================

cEdithObjectModule *gTrimmedModule = nullptr; // when set, the first action started drops the last person

void __fastcall Sim_TryStart(FakeSim *self, void *, void *object, uint32_t flag)
{
    Note(0x6cc, self->id, static_cast<FakeSim *>(object)->id, flag);
    if (gTrimmedModule) --gTrimmedModule->mPersons.mEnd;
    gTrimmedModule = nullptr;
}

DIFF_TEST(TSPerson10_ModuleTryQueuedActionsWith, 0x4252f0)
{
    const auto orig = ctx.Original<void(__thiscall *)(void *, void *)>(0x4252f0);
    void *personVt[12]{}, *simVt[210]{};
    Slot(personVt, 8, &Person_Sim);
    Slot(simVt, 204, &Sim_TryStart);

    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed ^ 0x4252f0u);
        FakeSim sims[5]{};
        for (uint32_t i = 0; i < 5; ++i) {
            sims[i].vt = simVt;
            sims[i].id = i + 1;
        }
        const uint32_t count = seed % 7;
        FakePerson persons[6]{};
        ifaces::cITSPerson *list[7]{};
        for (uint32_t i = 0; i < count; ++i) {
            persons[i] = {personVt, i + 1, &sims[Pick(rng, 4)]};
            list[i] = reinterpret_cast<ifaces::cITSPerson *>(&persons[i]);
        }
        FakeSim &object = sims[Pick(rng, 5)];
        const bool trims = Chance(rng, 3);

        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            // Raw storage: only the person list is read.
            alignas(cEdithObjectModule) uint8_t storage[sizeof(cEdithObjectModule)]{};
            auto *const module = reinterpret_cast<cEdithObjectModule *>(storage);
            module->mPersons = {list, list + count, list + 7};
            gTrimmedModule = trims ? module : nullptr;
            gLog = &logs[side];
            if (side == 0) orig(module, &object);
            else module->cEdithObjectModule::TryQueuedActionsWith(reinterpret_cast<ifaces::cTSObject *>(&object));
        }
        gLog = nullptr;
        gTrimmedModule = nullptr;
        ++ctx.cases;
        if (logs[0] != logs[1]) ctx.Fail("seed %u: calls differ (%zu vs %zu words)", seed, logs[0].size(), logs[1].size());
    }
}

DIFF_TEST(TSPerson10_ModuleRoomConnectivityGraph, 0x428330)
{
    const auto orig = ctx.Original<void *(__thiscall *)(void *)>(0x428330);
    std::vector<uint32_t> words(sizeof(cEdithObjectModule) / 4 + 8);
    for (uint32_t i = 0; i < words.size(); ++i) words[i] = 0x51000000u + i; // every word its own value
    for (uint32_t at = 0; at < 8; ++at) {
        auto *const module = reinterpret_cast<cEdithObjectModule *>(&words[at]);
        ++ctx.cases;
        if (orig(module) != module->cEdithObjectModule::GetRoomConnectivityGraph()) ctx.Fail("at word %u: another field", at);
    }
}

// ============================================================================
// 3. cEdithObjectRoomConnectivityGraph::CollectReachableRooms (0x427970)
// ============================================================================

struct FakePortal { // a cTSObject; also its own function table and tree owner
    void **vt;
    void **functionsVt;
    uint32_t id;
    int32_t refs;
    uint32_t flags;
    uint32_t tree;
    uint32_t objectId;
};
constexpr int kPortals = 6;
struct GraphWorld {
    void **moduleVt;
    void **simVt;
    void **personVt;
    FakePortal portals[kPortals];
    bool present[kPortals];
    uint32_t runs;
    uint32_t answers; // one bit per tree run
    uint32_t junk;
};
GraphWorld *gGraph = nullptr;

void *__fastcall Module_Find(void *, void *, int32_t number)
{
    Note(0xa1d, number);
    const int i = number - 1;
    return i >= 0 && i < kPortals && gGraph->present[i] ? &gGraph->portals[i] : nullptr;
}
uint32_t __fastcall Portal_AddRef(FakePortal *self, void *)
{
    ++self->refs;
    Note(0xb01, self->id, self->refs);
    return self->refs;
}
uint32_t __fastcall Portal_Release(FakePortal *self, void *)
{
    --self->refs;
    Note(0xb02, self->id, self->refs);
    return self->refs;
}
uint32_t __fastcall Portal_Attribute(FakePortal *self, void *, uint32_t index)
{
    Note(0xb0d, self->id, index);
    return self->flags;
}
uint32_t __fastcall Portal_ObjectId(FakePortal *self, void *)
{
    Note(0xb2f, self->id);
    return self->objectId;
}
void *__fastcall Portal_TreeOwner(FakePortal *self, void *)
{
    Note(0xb59, self->id);
    return self;
}
void *__fastcall Portal_Functions(FakePortal *self, void *)
{
    Note(0xb5b, self->id);
    return &self->functionsVt;
}
uint32_t __fastcall Functions_Tree(uint8_t *self, void *, uint32_t index)
{
    const auto *const portal = reinterpret_cast<FakePortal *>(self - offsetof(FakePortal, functionsVt));
    Note(0xc09, portal->id, index);
    return portal->tree;
}
void *__fastcall GraphPerson_Sim(void *, void *)
{
    Note(0xd08);
    return &gGraph->simVt;
}
uint32_t __fastcall GraphSim_RunTree(void *, void *, FakePortal *owner, uint32_t subject, uint32_t tree, uint16_t *args,
                                     uint32_t result, uint32_t flag, uint32_t keepTemps)
{
    Note(0xef0, owner->id, subject, tree & 0xffff, result, flag, keepTemps & 0xff);
    for (int i = 0; i < 9; ++i) Note(args[i]);
    const bool yes = (gGraph->answers >> (gGraph->runs++ & 31) & 1) != 0;
    return (gGraph->junk & 0xffffff00u) | (yes ? 0x80u : 0u);
}

DIFF_TEST(TSPerson10_GraphCollectReachableRooms, 0x427970)
{
    using Graph = cEdithObjectRoomConnectivityGraph;
    Allocators allocators;
    const auto orig = ctx.Original<uint32_t(__thiscall *)(void *, void *, int32_t, ReachableRoomSet *)>(0x427970);

    void *moduleVt[32]{}, *simVt[244]{}, *personVt[12]{}, *portalVt[96]{}, *functionsVt[12]{};
    Slot(moduleVt, 29, &Module_Find);
    Slot(personVt, 8, &GraphPerson_Sim);
    Slot(simVt, 240, &GraphSim_RunTree);
    Slot(portalVt, 1, &Portal_AddRef);
    Slot(portalVt, 2, &Portal_Release);
    Slot(portalVt, 13, &Portal_Attribute);
    Slot(portalVt, 47, &Portal_ObjectId);
    Slot(portalVt, 89, &Portal_TreeOwner);
    Slot(portalVt, 91, &Portal_Functions);
    Slot(functionsVt, 9, &Functions_Tree);

    static constexpr uint16_t kFlags[] = {0, 3, 4, 8, 0xc, 0xfff3, 0x10, 0xffff};
    static constexpr uint32_t kStamps[] = {0, 1, 41, 0x7fffffff, 0xfffffffe, 0xffffffff};
    static constexpr int16_t kRoomIds[] = {-1, 0, 1, 2, 3, 9, 500, 32767, -32768, -7, 12, 13};
    size_t roomsSeen = 0;

    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 rng(seed ^ 0x427970u);
        std::vector<int16_t> roomIds(std::begin(kRoomIds), std::end(kRoomIds));
        std::shuffle(roomIds.begin(), roomIds.end(), rng);
        const uint32_t nodeCount = Pick(rng, 11);
        const uint32_t stamp = PickOf(rng, kStamps);

        std::vector<Graph::RoomNode> nodes(nodeCount);
        for (uint32_t n = 0; n < nodeCount; ++n) {
            nodes[n].mRoomId = roomIds[n];
            nodes[n].mVisitedStamp = Chance(rng, 2) ? stamp : 0;
            nodes[n].mQueuedStamp = Chance(rng, 2) ? stamp : 0;
            for (uint32_t e = Pick(rng, 5); e != 0; --e) {
                Graph::RoomEdge edge{};
                for (size_t w = 0; w < sizeof(edge) / 2; ++w)
                    reinterpret_cast<uint16_t *>(&edge)[w] = static_cast<uint16_t>(rng());
                edge.mFromNode = static_cast<int32_t>(Chance(rng, 5) ? Pick(rng, nodeCount) : n);
                edge.mToNode = static_cast<int32_t>(Pick(rng, nodeCount));
                edge.mPortalObjectId = Chance(rng, 3) ? 0 : static_cast<int32_t>(1 + Pick(rng, kPortals + 1));
                edge.mEntryObjectId = static_cast<int16_t>(Chance(rng, 10) ? -3 : 1 + Pick(rng, kPortals + 1));
                nodes[n].mEdges.push_back(edge);
            }
        }

        const int16_t room = nodeCount != 0 && !Chance(rng, 8) ? roomIds[Pick(rng, nodeCount)] : roomIds.back();
        // Only the whole word -1 means no room; past that the low half names it.
        const int32_t start = Chance(rng, 16) ? -1 : Chance(rng, 6) ? static_cast<int32_t>(Dirty16(rng, room)) : room;
        const uint32_t outBefore = Chance(rng, 2) ? Pick(rng, 100) : 0;

        GraphWorld world{};
        world.moduleVt = moduleVt;
        world.simVt = simVt;
        world.personVt = personVt;
        world.answers = Chance(rng, 3) ? 0xffffffffu : rng();
        world.junk = rng();
        for (int i = 0; i < kPortals; ++i) {
            FakePortal &portal = world.portals[i];
            portal = {portalVt, functionsVt, static_cast<uint32_t>(i) + 1, 1 + static_cast<int32_t>(Pick(rng, 3))};
            portal.flags = Dirty16(rng, static_cast<int16_t>(PickOf(rng, kFlags)));
            portal.tree = rng();
            portal.objectId = rng();
            world.present[i] = !Chance(rng, 6);
        }

        Log logs[2], rooms[2], stamps[2];
        Heap heap[2];
        bool results[2]{};
        for (int side = 0; side < 2; ++side) {
            GraphWorld own = world;
            gGraph = &own;
            Graph graph(reinterpret_cast<ifaces::ObjectModule *>(&own.moduleVt));
            graph.mNodes = nodes;
            for (uint32_t n = 0; n < nodeCount; ++n) graph.mNodeOfRoom[roomIds[n]] = static_cast<int32_t>(n);
            graph.mWalkStamp = stamp;
            ReachableRoomSet out;
            for (uint32_t i = 0; i < outBefore; ++i) out.insert(1000 + static_cast<int32_t>(i));

            gLog = &logs[side];
            heap[side] = Counting([&] {
                results[side] = side == 0 ? (orig(&graph, &own.personVt, start, &out) & 0xff) != 0
                                          : graph.CollectReachableRooms(
                                                reinterpret_cast<ifaces::cITSPerson *>(&own.personVt), start, &out);
            });
            gLog = nullptr;
            for (int32_t r : out) rooms[side].push_back(static_cast<uint32_t>(r));
            rooms[side].push_back(static_cast<uint32_t>(out.bucket_count()));
            stamps[side].push_back(graph.mWalkStamp);
            for (const Graph::RoomNode &node : graph.mNodes) {
                stamps[side].push_back(node.mVisitedStamp);
                stamps[side].push_back(node.mQueuedStamp);
            }
            for (int i = 0; i < kPortals; ++i)
                if (own.portals[i].refs != world.portals[i].refs) ctx.Fail("seed %u side %d: portal %d leaked", seed, side, i);
        }
        gGraph = nullptr;
        ++ctx.cases;
        roomsSeen += rooms[0].size() - 1;
        if (results[0] != results[1]) ctx.Fail("seed %u: %d vs %d", seed, results[0], results[1]);
        if (logs[0] != logs[1]) ctx.Fail("seed %u: calls differ (%zu vs %zu words)", seed, logs[0].size(), logs[1].size());
        if (rooms[0] != rooms[1]) ctx.Fail("seed %u: rooms differ (%zu vs %zu)", seed, rooms[0].size(), rooms[1].size());
        if (stamps[0] != stamps[1]) ctx.Fail("seed %u: stamps differ", seed);
        if (heap[0] != heap[1])
            ctx.Fail("seed %u: heap use differs (%lld vs %lld blocks)", seed, heap[0].blocks, heap[1].blocks);
    }
    if (roomsSeen < 4000) ctx.Fail("only %zu rooms reached: the fixture no longer walks", roomsSeen);
}

// ============================================================================
// 4. ObjectPlacement::ValidatePartInPlace and ValidateInPlace (0x7e88a0, 0x7e87a0)
// ============================================================================

using ObjectPlacement::SnapErrorReport;
using ObjectPlacement::SnapState;

struct FakePlaced;
struct FakeSlot { // a cITSObjectSlot
    void **vt;
    uint32_t id;
};
struct FakeHost { // a part's tracker
    void **vt;
    uint32_t id;
    int32_t refs;
    FakeHost *lead;
    FakeHost *next;
    FakePlaced *main;
};
struct FakePlaced { // a cTSObject
    void **vt;
    uint32_t id;
    float position[3];
    int32_t facing;
    float height;
    uint32_t flags;
    uint32_t containerSlot;
    int32_t slotFacing;
    FakeSlot *slot;
    FakePlaced *container;
    FakeHost *tracker;
    uint32_t hasTracker;
};
uint32_t gAnswers = 0; // the stood-in checks' answers, one bit per call

bool NextAnswer()
{
    const bool yes = (gAnswers & 1) != 0;
    gAnswers = gAnswers >> 1 | gAnswers << 31;
    return yes;
}

uint32_t __fastcall Placed_Query(FakePlaced *self, void *, uint32_t iid, void **out)
{
    Note(0x1000, self->id, iid);
    if (self->tracker) {
        ++self->tracker->refs;
        *out = self->tracker; // also handed out with a "no": the caller releases it all the same
    }
    return self->hasTracker;
}
uint32_t __fastcall Placed_Attribute(FakePlaced *self, void *, uint32_t index)
{
    Note(0x100d, self->id, index);
    return self->flags;
}
void *__fastcall Placed_Position(FakePlaced *self, void *, float *out)
{
    Note(0x102a, self->id);
    std::memcpy(out, self->position, sizeof(self->position));
    return out;
}
int32_t __fastcall Placed_Facing(FakePlaced *self, void *)
{
    Note(0x102b, self->id);
    return self->facing;
}
float __fastcall Placed_Height(FakePlaced *self, void *)
{
    Note(0x102c, self->id);
    return self->height;
}
void *__fastcall Placed_Slot(FakePlaced *self, void *, int32_t index)
{
    Note(0x1044, self->id, index);
    return self->slot;
}
void *__fastcall Placed_Container(FakePlaced *self, void *)
{
    Note(0x1047, self->id);
    return self->container;
}
uint32_t __fastcall Placed_ContainerSlot(FakePlaced *self, void *)
{
    Note(0x104a, self->id);
    return self->containerSlot;
}
int32_t __fastcall Placed_SlotFacing(FakePlaced *self, void *, FakeSlot *slot, uint32_t arg)
{
    Note(0x1054, self->id, slot->id, arg);
    return self->slotFacing;
}
void *__fastcall Slot_AsSlot(FakeSlot *self, void *)
{
    static FakeSlot record{nullptr, 77};
    Note(0x1103, self->id);
    return &record;
}
uint32_t __fastcall Host_AddRef(FakeHost *self, void *)
{
    ++self->refs;
    Note(0x1201, self->id, self->refs);
    return self->refs;
}
uint32_t __fastcall Host_Release(FakeHost *self, void *)
{
    --self->refs;
    Note(0x1202, self->id, self->refs);
    return self->refs;
}
void *__fastcall Host_Lead(FakeHost *self, void *)
{
    Note(0x1206, self->id);
    return self->lead;
}
void *__fastcall Host_Next(FakeHost *self, void *)
{
    Note(0x1207, self->id);
    return self->next;
}
void *__fastcall Host_Main(FakeHost *self, void *)
{
    Note(0x120b, self->id);
    return self->main;
}

uint32_t IdOf(const void *placed) { return placed ? static_cast<const FakePlaced *>(placed)->id : 0; }

// The stood-in checks report too, so the order of the findings shows.
void Report(SnapState *state, int32_t code, const float *at)
{
    if (state) state->Add(SnapErrorReport(code, ObjectPlacement::Vec3{at[0], at[1], at[2]}));
}
bool __cdecl StandAttachment(ifaces::cTSObject *object, const float *at, ifaces::cTSObject *container, int32_t slot,
                             SnapState *state)
{
    Note(0x2001, IdOf(object), std::bit_cast<uint32_t>(at[0]), std::bit_cast<uint32_t>(at[1]),
         std::bit_cast<uint32_t>(at[2]), IdOf(container), slot, state != nullptr);
    const bool ok = NextAnswer();
    if (!ok) Report(state, 0x40, at);
    return ok;
}
bool __cdecl StandSteps(ifaces::cTSObject *subject, const float *at, const int32_t *facing, float size, float size2,
                        uint32_t word, SnapState *state)
{
    Note(0x2002, IdOf(subject), std::bit_cast<uint32_t>(at[0]), std::bit_cast<uint32_t>(at[1]),
         std::bit_cast<uint32_t>(at[2]), *facing, std::bit_cast<uint32_t>(size), std::bit_cast<uint32_t>(size2), word,
         state != nullptr);
    const bool ok = NextAnswer();
    if (!ok) Report(state, 0x41, at);
    return ok;
}
bool __cdecl StandPart(ifaces::cTSObject *subject, ifaces::cTSObject *container, SnapState *state)
{
    Note(0x2003, IdOf(subject), IdOf(container), state != nullptr);
    const bool ok = NextAnswer();
    const float at[3] = {static_cast<float>(IdOf(subject)), 0.0f, 0.0f};
    if (!ok) Report(state, 0x42, at);
    return ok;
}
double __cdecl StandGroundHeight(const nTSWorld::WorldPoint *at) { return at->x * 0.25 + at->y * 0.5 + at->level; }

Log SnapWords(const SnapState &state)
{
    Log words;
    const auto add = [&](const SnapErrorReport &r) {
        for (uint32_t w : {uint32_t(r.Code()), uint32_t(r.GetKind()), std::bit_cast<uint32_t>(r.Position().x),
                           std::bit_cast<uint32_t>(r.Position().y), std::bit_cast<uint32_t>(r.Position().z),
                           uint32_t(shape::P(r.Object()))})
            words.push_back(w);
    };
    for (const SnapErrorReport &r : state.Reports()) add(r);
    for (const auto &[code, r] : state.ReportsByCode()) add(r);
    for (const auto &[at, r] : state.ReportsByPosition()) add(r);
    return words;
}

void FillPlacedVTable(void **vt)
{
    Slot(vt, 0, &Placed_Query);
    Slot(vt, 13, &Placed_Attribute);
    Slot(vt, 42, &Placed_Position);
    Slot(vt, 43, &Placed_Facing);
    Slot(vt, 44, &Placed_Height);
    Slot(vt, 68, &Placed_Slot);
    Slot(vt, 71, &Placed_Container);
    Slot(vt, 74, &Placed_ContainerSlot);
    Slot(vt, 84, &Placed_SlotFacing);
}

DIFF_TEST(TSPerson10_ValidatePartInPlace, 0x7e88a0)
{
    using ObjectPlacement::ValidatePartInPlace;
    Allocators allocators;
    shape::StandIn attachment(0x7ebb10, &primspatial::SpatialChecks::CheckSlotAttachment, &StandAttachment);
    shape::StandIn steps(0x7ebde0, &ObjectPlacement::ValidateSteps, &StandSteps);
    shape::StandIn ground(0x7e4680, &worldheights::GroundHeightAt, &StandGroundHeight);
    const auto orig = ctx.Original<uint32_t(__cdecl *)(void *, void *, SnapState *)>(0x7e88a0);

    void *placedVt[96]{}, *slotVt[8]{};
    FillPlacedVTable(placedVt);
    Slot(slotVt, 3, &Slot_AsSlot);
    static constexpr uint16_t kFlags[] = {0, 8, 0xc, 0xfff7, 0xffff, 0x800};
    size_t turned = 0;

    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 rng(seed ^ 0x7e88a0u);
        FakeSlot slot{slotVt, 5};
        FakePlaced container{placedVt, 2};
        FakePlaced subject{placedVt, 1};
        for (FakePlaced *p : {&subject, &container}) {
            p->position[0] = static_cast<float>(Pick(rng, 40)) * 0.25f;
            p->position[1] = static_cast<float>(Pick(rng, 40)) * 0.25f;
            p->position[2] = std::bit_cast<float>(static_cast<int32_t>(Pick(rng, 5)) - 1);
            p->facing = static_cast<int32_t>(Pick(rng, 8));
            p->height = static_cast<float>(Pick(rng, 9)) * 0.5f;
            p->flags = Dirty16(rng, static_cast<int16_t>(PickOf(rng, kFlags)));
            p->containerSlot = Dirty16(rng, static_cast<int16_t>(static_cast<int32_t>(Pick(rng, 6)) - 2));
            p->slot = Chance(rng, 6) ? nullptr : &slot;
        }
        // A slot's facing plus the container's, negative and past one turn too (the remainder keeps the sign).
        container.slotFacing = static_cast<int32_t>(Pick(rng, 28)) - 14;
        if (Chance(rng, 2)) subject.facing = (container.slotFacing + container.facing) % 8;
        FakePlaced *const holder = Chance(rng, 4) ? nullptr : &container;
        const bool withState = Chance(rng, 2);
        const uint32_t answers = rng();

        Log logs[2], findings[2];
        Heap heap[2];
        bool results[2]{};
        for (int side = 0; side < 2; ++side) {
            SnapState state;
            SnapState *const passed = withState ? &state : nullptr;
            gAnswers = answers;
            gLog = &logs[side];
            heap[side] = Counting([&] {
                results[side] = side == 0 ? (orig(&subject, holder, passed) & 0xff) != 0
                                          : ValidatePartInPlace(reinterpret_cast<ifaces::cTSObject *>(&subject),
                                                                reinterpret_cast<ifaces::cTSObject *>(holder), passed);
            });
            gLog = nullptr;
            findings[side] = SnapWords(state);
        }
        ++ctx.cases;
        turned += !findings[0].empty() && findings[0][0] == 0x2c;
        if (results[0] != results[1]) ctx.Fail("seed %u: %d vs %d", seed, results[0], results[1]);
        if (logs[0] != logs[1]) ctx.Fail("seed %u: calls differ (%zu vs %zu words)", seed, logs[0].size(), logs[1].size());
        if (findings[0] != findings[1]) ctx.Fail("seed %u: findings differ", seed);
        if (heap[0] != heap[1]) ctx.Fail("seed %u: heap use differs", seed);
    }
    if (turned < 100) ctx.Fail("only %zu wrong facings reported", turned);
}

DIFF_TEST(TSPerson10_ValidateInPlace, 0x7e87a0)
{
    using ObjectPlacement::ValidateInPlace;
    Allocators allocators;
    shape::StandIn part(0x7e88a0, &ObjectPlacement::ValidatePartInPlace, &StandPart);
    const auto orig = ctx.Original<uint32_t(__cdecl *)(void *, SnapState *)>(0x7e87a0);

    void *placedVt[96]{}, *hostVt[16]{};
    FillPlacedVTable(placedVt);
    Slot(hostVt, 1, &Host_AddRef);
    Slot(hostVt, 2, &Host_Release);
    Slot(hostVt, 6, &Host_Lead);
    Slot(hostVt, 7, &Host_Next);
    Slot(hostVt, 11, &Host_Main);

    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 rng(seed ^ 0x7e87a0u);
        const uint32_t partCount = Pick(rng, 5);
        const uint32_t trackerKind = Pick(rng, 4); // 0: none; 1: one handed out with a "no"; else a real one
        const bool hasContainer = Chance(rng, 2);
        const bool withState = Chance(rng, 2);
        const uint32_t answers = Chance(rng, 3) ? 0xffffffffu : rng();
        const uint32_t queryAnswer = DirtyBool(rng, trackerKind > 1);

        Log logs[2], findings[2];
        Heap heap[2];
        bool results[2]{};
        for (int side = 0; side < 2; ++side) {
            FakePlaced placed[6]{};
            FakeHost hosts[5]{};
            for (uint32_t i = 0; i < 6; ++i) {
                placed[i].vt = placedVt;
                placed[i].id = i + 1;
            }
            for (uint32_t i = 0; i < 5; ++i)
                hosts[i] = {hostVt, i + 1, 1, nullptr, i + 1 < partCount ? &hosts[i + 1] : nullptr, &placed[i]};
            FakeHost &tracker = hosts[partCount > 1 ? 1 : 4]; // the subject is not the lead part
            tracker.lead = partCount != 0 ? &hosts[0] : nullptr;
            FakePlaced &subject = placed[0];
            subject.container = hasContainer ? &placed[5] : nullptr;
            subject.tracker = trackerKind != 0 ? &tracker : nullptr;
            subject.hasTracker = queryAnswer;

            SnapState state;
            SnapState *const passed = withState ? &state : nullptr;
            gAnswers = answers;
            gLog = &logs[side];
            heap[side] = Counting([&] {
                results[side] = side == 0 ? (orig(&subject, passed) & 0xff) != 0
                                          : ValidateInPlace(reinterpret_cast<ifaces::cTSObject *>(&subject), passed);
            });
            gLog = nullptr;
            findings[side] = SnapWords(state);
            for (const FakeHost &host : hosts)
                if (host.refs != 1) ctx.Fail("seed %u side %d: part %u leaked", seed, side, host.id);
        }
        ++ctx.cases;
        if (results[0] != results[1]) ctx.Fail("seed %u: %d vs %d", seed, results[0], results[1]);
        if (logs[0] != logs[1]) ctx.Fail("seed %u: calls differ (%zu vs %zu words)", seed, logs[0].size(), logs[1].size());
        if (findings[0] != findings[1]) ctx.Fail("seed %u: findings differ", seed);
        if (heap[0] != heap[1]) ctx.Fail("seed %u: heap use differs", seed);
    }
}

} // namespace
