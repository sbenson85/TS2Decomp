// Differential tests for the update steps of cTSWantSimulator that the scored-wants dump runs (lane 261221af,
// src/ts/cTSWantSimulatorScoring.cpp):
//   0x5510f0 WantMemoryStore::CollectMemoriesForNode   0x495990 PlaceWant
//   0x4978e0 GatherCandidates                          0x495650 ChooseWants
//   0x492160 ScoreCandidates (and std::sort 0x484e00)  0x48dfe0 PassesCheckTree
//   0x4865b0 ScoreWant                                 0x48cdf0 IndexOfMatchingEvent
//
// Side 0 is the original RVA on a simulator carrying copies of the game's vtables, side 1 our member on one carrying ours
// (tests/ts_want_simulator_shape.h). Wants, nodes, definitions and the engine objects are fakes with seeded answers; the
// wants GatherCandidates makes are real on each side (the image's constructors and pool on side 0). Compared: the calls with
// an effect or an argument worth checking, in order; the results; every list, map and counter the functions write; all
// reference counts; and that nothing leaks (AllocationCounter, the instance pool, the counts after the teardown).
//
// Narrowings (docs/verification.md):
//   - Plain getters (GetGuid, GetParam, GetWantNode, ...) have no side effects: how often each side asks is not compared,
//     nor are temporary AddRef / Release pairs. The final counts are.
//   - Candidates, their definitions and nodes, and the stores' memories are never null (unchecked in the original; the
//     game's own callers never store one). List slots are, as in game.
//   - ScoreWant: the original builds the sim's name for a log message its release build no longer writes; ours does not.
//     The tuned secondary aspiration share is positive, as the shipped tuning is.
//   - The check tree answers 0 or 1, as cTSTreeSim::CallTree does (the original passes its byte on as it is).
//   - The list "too long" throws at 2^28 elements are out of reach.
#include "cas_body_part_system.h" // bpt::Env
#include "code_patch.h"
#include "difftest.h"
#include "rz_fixed_pool.h"
#include "ts_persist_world.h" // pworld::Patches
#include "ts_want_simulator_shape.h"

#include "game/game.h"
#include "rz/RZFastFixedAllocators.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "simantics/BconTable.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "ts/cTSWantNode.h"
#include "ts/cTSWantSimulator.h"
#include "ts/cTSWantTreeManager.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#include <random>
#include <vector>

#include <malloc.h>

namespace wantclosure {

using W = cTSWantSimulator;
using Rng = std::mt19937;

// ---- the log: one event, up to five words ----
enum Op : int32_t {
    kMatchesEvent, kIsMoreGeneral, kEquals, kSetWeight, kSetCheckState, kClearParent, kNodeMatches, kElapsed, kTick, kScore,
    kAgeStage, kMotive, kPersonData, kAttribute, kRelCount, kRelValue, kBcon, kBconValue, kScoreMotive, kScoreAttribute,
    kBuildMode, kSecondary, kFindTree, kCallTree, kPlace, kCheck, kFindObject,
};
using Event = std::array<int32_t, 6>;
std::vector<Event> gLog;
void Log(Op op, int32_t a = 0, int32_t b = 0, int32_t c = 0, int32_t d = 0, int32_t e = 0)
{
    difftest::NotCounted untracked;
    gLog.push_back({op, a, b, c, d, e});
}

uint32_t gSeed;
// A seeded yes/no about a pair, the same on both sides however often it is asked: yes once in `oneIn`.
bool Relation(uint32_t salt, int32_t a, int32_t b, uint32_t oneIn)
{
    uint32_t h = gSeed * 0x9e3779b1u ^ salt * 0x85ebca6bu ^ static_cast<uint32_t>(a) * 0xc2b2ae35u ^
                 static_cast<uint32_t>(b) * 0x27d4eb2fu;
    h ^= h >> 15, h *= 0x2c1b3c6du, h ^= h >> 12, h *= 0x297a2d39u, h ^= h >> 15;
    return h % oneIn == 0;
}

// ---- fakes on the interfaces our headers declare ----

struct FakeDefinition : cITSWantDefinition {
    int32_t refs = 1;
    uint32_t id = 0, flags = 0, rule = 0;
    uint8_t fear = 0;
    cRZString tree{""};

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return static_cast<uint32_t>(++refs); }
    uint32_t Release() override { return static_cast<uint32_t>(--refs); }
    uint32_t GetId() override { return id; }
    cRZString *GetName() override { return nullptr; }
    cRZString *GetCategory() override { return nullptr; }
    int32_t GetScore() override { return 0; }
    int32_t GetInfluence() override { return 0; }
    uint8_t IsFear() override { return fear; }
    uint32_t GetLevel() override { return 0; }
    cGZPersistResourceKey *GetPrimaryIcon() override { return nullptr; }
    cGZPersistResourceKey *GetSecondaryIcon() override { return nullptr; }
    void GetString(uint32_t, cIGZString *) override {}
    cRZString *GetCheckTree() override { return &tree; }
    cRZString *GetFeedbackTree() override { return nullptr; }
    cRZString *GetSimArrayTree() override { return nullptr; }
    uint32_t GetObjectType() override { return 0; }
    uint32_t GetIntegerOperator() override { return rule; }
    int32_t GetIntegerMultiplier() override { return 0; }
    uint32_t GetGameVersionFlags() override { return flags; }
    void WriteProperties(cIGZPropertySetString *) override {}
    void ReadProperties(cIGZPropertySetString *) override {}
};

struct FakeNode : cITSWantNode {
    int32_t tag = 0, refs = 1;
    FakeDefinition *definition = nullptr;
    WantNodeList children;
    uint32_t id = 0, subject = 0, object = 0, integer = 0;
    uint8_t visible = 1, inherits = 0, regenerates = 0;
    int32_t depth = 0, lifetime = 0, frequency = 0, score = 0;
    int32_t range[2] = {}, weights[7] = {};
    uint8_t factors = 0, superZero = 0;    // a bit per factor
    uint32_t ageFlags = 0, traitFlags = 0; // a bit per value
    int32_t aspirations = 0;               // any common bit
    int32_t bounds[4][2] = {};             // person data, aspiration score, mood, relationship
    uint8_t hasBounds = 0;                 // a bit per pair
    int32_t personDataIndex = 0;
    uint32_t matchOneIn = 1;

    bool Bounds(int which, int32_t *lo, int32_t *hi)
    {
        if (!(hasBounds >> which & 1)) return false;
        *lo = bounds[which][0], *hi = bounds[which][1];
        return true;
    }
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return static_cast<uint32_t>(++refs); }
    uint32_t Release() override { return static_cast<uint32_t>(--refs); }
    void Detach() override {}
    void SetId(uint32_t) override {}
    void SetParent(cITSWantNode *) override {}
    void AddChild(cITSWantNode *) override {}
    void RemoveChild(cITSWantNode *) override {}
    void SetProperties(cIGZPropertySetString *) override {}
    uint32_t GetNodeId() override { return static_cast<uint32_t>(tag); }
    uint32_t GetId() override { return id; }
    cITSWantNode *GetParent() override { return nullptr; }
    WantNodeList *GetChildren() override { return &children; }
    int32_t GetDepth() override { return depth; }
    cITSWantDefinition *GetDefinition() override { return definition; }
    uint32_t GetSubjectType() override { return subject; }
    uint32_t GetObjectField() override { return object; }
    uint32_t GetIntegerField() override { return integer; }
    uint8_t IsVisible() override { return visible; }
    uint8_t InheritsSubject() override { return inherits; }
    uint8_t Regenerates() override { return regenerates; }
    int32_t GetLifetime() override { return lifetime; }
    int32_t GetAdFrequency() override { return frequency; }
    int32_t GetScore() override { return score; }
    int32_t GetInfluence() override { return 0; }
    void GetScoreRange(int32_t *min, int32_t *max) override { *min = range[0], *max = range[1]; }
    bool HasFactor(int32_t factor) override { return factors >> factor & 1; }
    uint8_t IsSuperZero(int32_t factor) override { return superZero >> factor & 1; }
    int32_t GetWeight(int32_t factor) override { return weights[factor]; }
    bool GetAgeFlag(int32_t age) override { return ageFlags >> (age & 31) & 1; }
    bool GetAspirationFlag(int32_t aspiration) override { return (aspirations & aspiration) != 0; }
    bool GetPersonalityFlag(int32_t trait) override { return traitFlags >> trait & 1; }
    bool GetPersonDataRange(int32_t *min, int32_t *max) override { return Bounds(0, min, max); }
    bool GetAspirationScoreRange(int32_t *min, int32_t *max) override { return Bounds(1, min, max); }
    bool GetMoodRange(int32_t *min, int32_t *max) override { return Bounds(2, min, max); }
    bool GetRelationshipRange(int32_t *min, int32_t *max) override { return Bounds(3, min, max); }
    int32_t GetPersonDataIndex() override { return personDataIndex; }
    bool Matches(void *instance) override;
};

struct FakeWant : cITSWantInstance {
    int32_t tag = 0, refs = 1;
    FakeDefinition *definition = nullptr;
    FakeNode *node = nullptr;
    FakeWant *parent = nullptr;
    WantInstanceParam param{};
    uint32_t paramGuid = 0, id = 0;
    int16_t paramSim = 0;
    int32_t score = 0, influence = 0, checkState = 0;
    float weight = 0.0f;
    bool locked = false, hasId = false, transient = false;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return static_cast<uint32_t>(++refs); }
    uint32_t Release() override { return static_cast<uint32_t>(--refs); }
    bool Equals(cITSWantInstance *other) override
    {
        const auto *o = static_cast<FakeWant *>(other);
        Log(kEquals, tag, o->tag);
        return this == o || Relation(1, tag, o->tag, 6);
    }
    bool MatchesEvent(const cTSWantInstance *event) override
    {
        const int32_t other = static_cast<const FakeWant *>(reinterpret_cast<const cITSWantInstance *>(event))->tag;
        Log(kMatchesEvent, tag, other);
        return Relation(2, tag, other, 5);
    }
    bool IsMoreGeneralThan(cITSWantInstance *other) override
    {
        const int32_t otherTag = static_cast<FakeWant *>(other)->tag;
        Log(kIsMoreGeneral, tag, otherTag);
        return Relation(3, tag, otherTag, 9);
    }
    void FormatDescription(cIGZString *, bool, char, char) override {}
    void GetTooltipString(cIGZString *) override {}
    cGZPersistResourceKey GetPrimaryIcon() override { return {}; }
    cGZPersistResourceKey GetSecondaryIcon() override { return {}; }
    int32_t GetLevel() override { return 0; }
    int16_t GetSimId() override { return 77; }
    cITSWantDefinition *GetDefinition() override { return definition; }
    uint32_t GetGuid() override { return definition->id; }
    WantInstanceParam *GetParam() override { return &param; }
    int16_t GetParamSimId() override { return paramSim; }
    uint32_t GetParamGuid() override { return paramGuid; }
    ifaces::cITSObjectSelector *GetTargetSelector() override { return nullptr; }
    int32_t GetScore() override { return score; }
    int32_t GetInfluence() override { return influence; }
    cITSWantNode *GetWantNode() override { return node; }
    cITSWantInstance *GetParentInstance() override { return parent; }
    bool IsLocked() override { return locked; }
    bool HasId() override { return hasId; }
    uint32_t GetId() override { return id; }
    float GetWeight() override { return weight; }
    int32_t GetCheckState() override { return checkState; }
    bool IsFulfilled() override { return false; }
    bool IsTransient() override { return transient; }
    void SetLocked(bool) override {}
    void SetParamSimId(int16_t) override {}
    void SetSimId(int16_t) override {}
    void SetId(uint32_t) override {}
    void SetWeight(float value) override
    {
        Log(kSetWeight, tag, std::bit_cast<int32_t>(value));
        weight = value;
    }
    void SetScore(int32_t) override {}
    void SetInfluence(int32_t) override {}
    void SetWantNode(cITSWantNode *) override {}
    void ClearParentInstance() override { Log(kClearParent, tag); }
    void SetCheckState(int32_t state) override
    {
        Log(kSetCheckState, tag, state);
        checkState = state;
    }
    void SetFulfilled(bool) override {}
    void SetTransient(bool) override {}
};

bool FakeNode::Matches(void *instance)
{
    const int32_t other = static_cast<FakeWant *>(static_cast<cITSWantInstance *>(instance))->tag;
    Log(kNodeMatches, tag, other);
    return Relation(4, tag, other, matchOneIn);
}

struct FakeTrees : cITSWantTreeManager {
    WantTreeRefMap trees;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    cIGZUnknown *GetDefinition(uint32_t) override { return nullptr; }
    WantTreeRefMap *GetTrees() override { return &trees; }
    WantTreeRefMap *GetDefinitions() override { return nullptr; }
    bool LoadTreesFromFile(uint32_t) override { return false; }
    bool Reload() override { return false; }
};

// ---- the engine's objects: a role's vtable, only the slots the functions call ----
struct Engine {
    void **vt;
    int32_t refs;
};
struct EngineState {
    int32_t age, count, value, secondary, tick;
    float motive;
    int16_t percent, percentGrilled;
    uint32_t treeId;
    bool relationships, controller, hasObject, hasBehavior;
    uint8_t treeAnswer;
};
EngineState gEngine;
Engine gPerson, gNeighbor, gRelations, gGlobals, gController, gServices, gTuning, gObject, gTreeSim, gBehavior, gObjects;
void *gPersonVt[120], *gNeighborVt[40], *gRelationsVt[20], *gGlobalsVt[40], *gControllerVt[30], *gServicesVt[90],
    *gTuningVt[20], *gObjectVt[100], *gTreeSimVt[30], *gBehaviorVt[50], *gObjectsVt[50];

uint32_t __fastcall EngineAddRef(Engine *self, void *) { return static_cast<uint32_t>(++self->refs); }
uint32_t __fastcall EngineRelease(Engine *self, void *) { return static_cast<uint32_t>(--self->refs); }
// Garbage above the bytes and words a slot really returns.
constexpr uint32_t kJunkByte = 0x5a5a5a00u, kJunkWord = 0x3c3c0000u;

float __fastcall PersonMotive(Engine *, void *, uint32_t motive)
{
    Log(kMotive, static_cast<int32_t>(motive));
    return gEngine.motive;
}
uint32_t __fastcall PersonField(Engine *, void *, uint32_t field, uint32_t flag)
{
    Log(kPersonData, static_cast<int32_t>(field), static_cast<int32_t>(flag));
    return kJunkWord | static_cast<uint16_t>(gEngine.value);
}
const char *__fastcall NeighborName(Engine *, void *) { return "x"; } // the original's unused message only
void *__fastcall NeighborData(Engine *self, void *) { return self; }
void *__fastcall NeighborRelations(Engine *, void *) { return gEngine.relationships ? &gRelations : nullptr; }
uint32_t __fastcall NeighborAttribute(Engine *, void *, int32_t field)
{
    Log(kAttribute, field);
    return kJunkWord | static_cast<uint16_t>(gEngine.value);
}
uint32_t __fastcall RelationCount(Engine *, void *, uint32_t sim)
{
    Log(kRelCount, static_cast<int32_t>(sim));
    return static_cast<uint32_t>(gEngine.count);
}
int32_t __fastcall RelationValue(Engine *, void *, uint32_t sim, uint32_t kind)
{
    Log(kRelValue, static_cast<int32_t>(sim), static_cast<int32_t>(kind));
    return gEngine.value;
}
void *__fastcall GlobalsController(Engine *, void *) { return gEngine.controller ? &gController : nullptr; }
void *__fastcall GlobalsObjects(Engine *, void *) { return &gObjects; }
void *__fastcall ObjectsFind(Engine *, void *, uint32_t guid)
{
    Log(kFindObject, static_cast<int32_t>(guid));
    return gEngine.hasObject ? &gObject : nullptr;
}
uint32_t __fastcall ControllerBuildMode(Engine *, void *)
{
    Log(kBuildMode);
    return 0;
}
uint32_t __fastcall ServicesAge(Engine *, void *, int32_t age)
{
    Log(kAgeStage, age);
    return static_cast<uint32_t>(gEngine.age);
}
uint32_t __fastcall TuningValue(Engine *, void *, uint32_t index)
{
    Log(kBconValue, static_cast<int32_t>(index));
    return kJunkWord | static_cast<uint16_t>(index == 0x2e ? gEngine.percentGrilled : gEngine.percent);
}
void *__fastcall ObjectTreeSim(Engine *, void *) { return &gTreeSim; }
uint32_t __fastcall ObjectId(Engine *, void *) { return kJunkWord | 0x8123u; }
uint32_t __fastcall BehaviorFind(Engine *, void *, cRZString *name, uint32_t skipGlobal, uint32_t skipSemiGlobal)
{
    Log(kFindTree, static_cast<int32_t>(name->mString.size()), static_cast<uint8_t>(skipGlobal),
        static_cast<uint8_t>(skipSemiGlobal));
    return kJunkWord | gEngine.treeId;
}
uint32_t __fastcall TreeCall(Engine *, void *, void *owner, uint32_t objectId, uint32_t treeId, uint32_t otherId, uint32_t count,
                             uint16_t *arguments, uint32_t result, uint32_t flag)
{
    Log(kCallTree, owner == &gBehavior, static_cast<int32_t>(objectId), static_cast<int32_t>(treeId),
        static_cast<int32_t>(otherId), static_cast<int32_t>(count));
    int32_t words[4];
    std::memcpy(words, arguments, sizeof words);
    Log(kCallTree, words[0], words[1], words[2], words[3]);
    Log(kCallTree, static_cast<int32_t>(result), static_cast<int32_t>(flag));
    return kJunkByte | gEngine.treeAnswer;
}

template <size_t N> void InitVt(void *(&vt)[N], Engine &engine)
{
    std::memset(vt, 0, sizeof vt);
    vt[1] = reinterpret_cast<void *>(&EngineAddRef);
    vt[2] = reinterpret_cast<void *>(&EngineRelease);
    engine = {vt, 1};
}

// ---- stand-ins ----
std::vector<uint32_t> gElapsed; // the stopwatch's answers, the last one repeated
size_t gElapsedAt;
void __fastcall StandStart(cRZStopwatch *, void *) {}
uint32_t __fastcall StandElapsed(cRZStopwatch *self, void *)
{
    const uint32_t answer = gElapsed[(std::min)(gElapsedAt++, gElapsed.size() - 1)];
    Log(kElapsed, self->mMode, static_cast<int32_t>(answer));
    return answer;
}
int32_t __fastcall StandTick(WantMemoryStore *, void *)
{
    Log(kTick);
    return gEngine.tick;
}
int16_t __cdecl StandSecondary(void *person)
{
    Log(kSecondary, person == &gPerson);
    return static_cast<int16_t>(gEngine.secondary);
}
uint8_t __cdecl StandBcon(uint32_t instance, uint32_t interfaceId, void **table)
{
    Log(kBcon, static_cast<int32_t>(instance), static_cast<int32_t>(interfaceId), *table == nullptr);
    ++gTuning.refs;
    *table = &gTuning;
    return 1;
}
const WantSimContext *gContext;
float __fastcall StandScore(W *, void *, WantSimContext *context, FakeWant *want, std::vector<float> *details)
{
    Log(kScore, context == gContext, want->tag, details == nullptr);
    return static_cast<float>(want->score) / 8.0f;
}
uint32_t __fastcall StandCheck(W *, void *, WantSimContext *context, FakeWant *want)
{
    Log(kCheck, context == gContext, want->tag);
    return kJunkByte | static_cast<uint32_t>(!Relation(5, want->tag, 0, 4));
}
W *gSim;
WantRefList *gWants, *gFears;
int32_t __fastcall StandPlace(W *, void *, WantSimContext *context, FakeWant *want, WantRefList *list, int32_t *filled,
                              const WantRefList *previous)
{
    Log(kPlace, context == gContext, want->tag, list == gWants ? 1 : list == gFears ? 2 : 0, *filled,
        previous == &gSim->mPreviousWants ? 1 : previous == &gSim->mPreviousFears ? 2 : 0);
    if (Relation(6, want->tag, *filled, 2)) ++*filled;
    return -1;
}
uint32_t __fastcall SlotScoreMotive(W *, void *, void *who, uint32_t apply)
{
    Log(kScoreMotive, who == &gNeighbor, static_cast<uint8_t>(apply));
    return static_cast<uint32_t>(gEngine.value);
}
uint32_t __fastcall SlotScoreAttribute(W *, void *, void *who, uint32_t apply)
{
    Log(kScoreAttribute, who == &gPerson, static_cast<uint8_t>(apply));
    return static_cast<uint32_t>(gEngine.value);
}

// ---- the instance pool 0x1015d58: pages from an arena, never reused within a case ----
class PoolScope {
public:
    explicit PoolScope(difftest::Context &ctx) : mPool(ctx.image.At<GamePool>(0x1015d58)), mSaved(*mPool)
    {
        sVt[0] = reinterpret_cast<void *>(&AllocBlock);
        sVt[1] = reinterpret_cast<void *>(&FreeBlock);
        sVt[2] = reinterpret_cast<void *>(&NewPage);
        sVt[3] = reinterpret_cast<void *>(&FreePage);
        mArena = static_cast<uint8_t *>(_aligned_malloc(kPages * kPage, kPage));
        sActive = this;
        Reset();
    }
    ~PoolScope()
    {
        std::memcpy(static_cast<void *>(mPool), &mSaved, sizeof mSaved);
        _aligned_free(mArena);
        sActive = nullptr;
    }
    PoolScope(const PoolScope &) = delete;
    PoolScope &operator=(const PoolScope &) = delete;
    void Reset()
    {
        mUsed = 0;
        mPool->vtable = sVt;
        mPool->mFull = nullptr;
        mPool->mCurrent = NewPage(nullptr, nullptr);
    }
    // Blocks handed out and not given back.
    int32_t Live() const
    {
        int32_t live = 0;
        for (uint32_t i = 0; i < mUsed; ++i) live += static_cast<int32_t>(PageAt(i)->used & 0xffff); // less the full mark
        return live;
    }

private:
    static constexpr uint32_t kPages = 128, kPage = 0x1000, kBlocks = 68, kBlock = 0x3c;
    static inline PoolScope *sActive = nullptr;
    static inline void *sVt[4] = {};
    GamePool *mPool;
    GamePool mSaved;
    uint8_t *mArena = nullptr;
    uint32_t mUsed = 0;

    RZFixedPage *PageAt(uint32_t i) const { return reinterpret_cast<RZFixedPage *>(mArena + i * kPage); }
    using Common = rz::cRZFastFixedAllocator2Common;
    using Sized = rz::cRZFastFixedAllocator2<kBlock>;
    static void *__fastcall AllocBlock(void *pool, void *) { return static_cast<Common *>(pool)->Common::Alloc(); }
    static void __fastcall FreeBlock(void *pool, void *, void *block) { static_cast<Sized *>(pool)->Sized::Free(block); }
    static RZFixedPage *__fastcall NewPage(void *, void *)
    {
        PoolScope *s = sActive;
        if (s->mUsed == kPages) std::abort(); // the cases are far smaller
        RZFixedPage *page = s->PageAt(s->mUsed++);
        page->next = page->prev = page;
        page->used = 0;
        uint8_t *const first = reinterpret_cast<uint8_t *>(page) + 0x10;
        page->freeList = first;
        for (uint32_t i = 0; i < kBlocks; ++i) {
            void *const next = i + 1 < kBlocks ? first + (i + 1) * kBlock : nullptr;
            std::memset(first + i * kBlock, 0xcd, kBlock);
            std::memcpy(first + i * kBlock, &next, sizeof next);
        }
        return page;
    }
    static void __fastcall FreePage(void *, void *, RZFixedPage *) {}
};

// ---- the world ----
constexpr int kDefinitions = 6, kNodes = 48, kWants = 96;
struct World {
    difftest::Context &ctx;
    bpt::Env env;
    pworld::Patches patches;
    PoolScope pool;
    void **globalsCache, **servicesCache;
    void *saved[2];
    std::unique_ptr<FakeDefinition[]> definitions{new FakeDefinition[kDefinitions]};
    std::unique_ptr<FakeNode[]> nodes{new FakeNode[kNodes]};
    std::unique_ptr<FakeWant[]> wants{new FakeWant[kWants]};
    FakeTrees trees;
    alignas(8) unsigned char simBuffer[sizeof(W)];

    explicit World(difftest::Context &c)
        : ctx(c), env(c), pool(c), globalsCache(c.image.At<void *>(0x10cc288)), servicesCache(c.image.At<void *>(0x10cc290))
    {
        patches.Heap();
        patches.Both(0x1c982b, &cRZStopwatch::Start, &StandStart);
        patches.Both(0x1c9256, &cRZStopwatch::Elapsed, &StandElapsed);
        patches.Both(0x551320, &WantMemoryStore::AdvanceToTick, &StandTick);
        patches.Both(0x54add0, &WantGetSecondaryAspiration, &StandSecondary);
        patches.Both(0x54a770, &GetBconTable, &StandBcon);
        InitVt(gPersonVt, gPerson), InitVt(gNeighborVt, gNeighbor), InitVt(gRelationsVt, gRelations);
        InitVt(gGlobalsVt, gGlobals), InitVt(gControllerVt, gController), InitVt(gServicesVt, gServices);
        InitVt(gTuningVt, gTuning), InitVt(gObjectVt, gObject), InitVt(gTreeSimVt, gTreeSim);
        InitVt(gBehaviorVt, gBehavior), InitVt(gObjectsVt, gObjects);
        auto set = [](void **vt, int slot, auto fn) { vt[slot] = reinterpret_cast<void *>(fn); };
        set(gPersonVt, 10, &PersonField), set(gPersonVt, 13, &PersonMotive);
        set(gNeighborVt, 8, &NeighborName), set(gNeighborVt, 10, &NeighborData), set(gNeighborVt, 12, &NeighborRelations);
        set(gNeighborVt, 16, &NeighborAttribute);
        set(gRelationsVt, 5, &RelationCount), set(gRelationsVt, 9, &RelationValue);
        set(gGlobalsVt, 23, &GlobalsController), set(gGlobalsVt, 26, &GlobalsObjects);
        set(gObjectsVt, 42, &ObjectsFind);
        set(gControllerVt, 19, &ControllerBuildMode), set(gServicesVt, 74, &ServicesAge), set(gTuningVt, 11, &TuningValue);
        set(gObjectVt, 6, &ObjectTreeSim), set(gObjectVt, 47, &ObjectId);
        set(gTreeSimVt, 15, &TreeCall), set(gBehaviorVt, 31, &BehaviorFind);
        saved[0] = *globalsCache, saved[1] = *servicesCache;
        *globalsCache = &gGlobals, *servicesCache = &gServices;
        wantshape::ClearPatches();
        wantshape::gPatch[0][11] = reinterpret_cast<void *>(&SlotScoreMotive);
        wantshape::gPatch[0][12] = reinterpret_cast<void *>(&SlotScoreAttribute);
    }
    ~World()
    {
        *globalsCache = saved[0], *servicesCache = saved[1];
        wantshape::ClearPatches();
        wantshape::gRoute = 0;
    }

    // Both sides start here with the same seed.
    void Reset(int side, uint32_t seed, Rng &rng)
    {
        wantshape::gRoute = side;
        gSeed = seed;
        gLog.clear();
        gElapsed.assign(1, 0), gElapsedAt = 0;
        pool.Reset();
        for (Engine *e : {&gPerson, &gNeighbor, &gRelations, &gGlobals, &gController, &gServices, &gTuning, &gObject, &gTreeSim,
                          &gBehavior, &gObjects})
            e->refs = 1;
        gEngine = {};
        for (int i = 0; i < kDefinitions; ++i) {
            FakeDefinition &d = definitions[i];
            d.refs = 1;
            d.id = 0x100u + static_cast<uint32_t>(i) * (i & 1 ? 0x70000001u : 0x10003u); // both signs
            d.fear = rng() % 3 == 0 ? static_cast<uint8_t>(1 + rng() % 200) : 0;
            d.flags = rng() % 6 ? 3 : 4; // mOptionMask is 1 or 2
            d.rule = 3 + rng() % 3;
            d.tree.mString.assign(rng() % 5 ? "CT" + std::string(i, 'x') : "");
        }
        for (int i = 0; i < kNodes; ++i) {
            FakeNode &n = nodes[i];
            n.tag = 500 + i, n.refs = 1;
            n.children.clear();
            n.refs = 1; // the children released theirs
            n.definition = &definitions[rng() % kDefinitions];
            n.id = rng() % 4;
            n.subject = rng() % 7, n.object = rng() % 3, n.integer = rng() % 3;
            n.visible = rng() % 4 ? static_cast<uint8_t>(1 + rng() % 255) : 0;
            n.inherits = static_cast<uint8_t>(rng() % 2);
            n.regenerates = rng() % 3 == 0 ? static_cast<uint8_t>(1 + rng() % 255) : 0;
            n.depth = static_cast<int32_t>(rng() % 4);
            n.lifetime = rng() % 3 ? static_cast<int32_t>(rng() % 60) : static_cast<int32_t>(rng() % 3) - 1;
            n.matchOneIn = 1 + rng() % 3;
        }
        for (int i = 0; i < kNodes; ++i) nodes[i].refs = 1;
        for (int i = 0; i < kWants; ++i) {
            FakeWant &w = wants[i];
            w.tag = i, w.refs = 1;
            w.node = &nodes[rng() % kNodes];
            w.definition = rng() % 2 ? w.node->definition : &definitions[rng() % kDefinitions];
            w.parent = nullptr;
            w.param.kind = rng() % 7;
            w.param.value = rng() % 3 ? rng() % 3 : 0u - rng() % 3;
            w.param.extra = static_cast<int16_t>(rng() % 5 - 2);
            w.paramGuid = rng(), w.paramSim = static_cast<int16_t>(rng());
            w.id = rng() % 100;
            w.score = static_cast<int32_t>(rng() % 24) - 6, w.influence = static_cast<int32_t>(rng() % 2);
            w.checkState = 7;
            w.weight = static_cast<float>(static_cast<int32_t>(rng() % 9) - 3);
            w.locked = rng() % 6 == 0, w.hasId = rng() % 2 != 0, w.transient = rng() % 6 == 0;
        }
    }

    W *BuildSim(Rng &rng)
    {
        std::memset(simBuffer, 0x5c, sizeof simBuffer);
        gSim = wantshape::Construct(simBuffer);
        gSim->mPaused = 0;
        gSim->mOptionMask = rng() % 2 ? 1 : 2;
        for (int32_t sim : {0, 1, 2, -1})
            if (rng() % 4) gSim->mMap84[sim] = static_cast<int32_t>(rng() % 4) - 1;
        return gSim;
    }
    // `list` with `count` entries, one in `nullOneIn` empty (0: none).
    void Fill(WantRefList &list, Rng &rng, uint32_t count, uint32_t nullOneIn)
    {
        for (uint32_t i = 0; i < count; ++i)
            list.PushBack(nullOneIn && rng() % nullOneIn == 0 ? nullptr : static_cast<cITSWantInstance *>(&wants[rng() % kWants]));
    }
};

FakeWant *AsFake(void *want) { return static_cast<FakeWant *>(static_cast<cITSWantInstance *>(want)); }

using State = std::vector<int64_t>;
void Put(State &s, const WantRefList &list)
{
    s.push_back(list.Size());
    for (void **it = list.mFirst; it != list.mLast; ++it) s.push_back(*it ? AsFake(*it)->tag : -1);
}
void PutCheckResults(State &s, W *sim)
{
    s.push_back(static_cast<int64_t>(sim->mRefMapA8.size()));
    for (const auto &[want, passes] : sim->CheckResults()) s.push_back(AsFake(want.object)->tag), s.push_back(passes);
}
void PutCounts(State &s, const World &world)
{
    for (int i = 0; i < kWants; ++i) s.push_back(world.wants[i].refs), s.push_back(world.wants[i].checkState);
    for (int i = 0; i < kNodes; ++i) s.push_back(world.nodes[i].refs);
    for (const Engine *e : {&gPerson, &gNeighbor, &gTuning, &gObject, &gBehavior}) s.push_back(e->refs);
}

struct Outcome {
    std::vector<Event> log;
    State state;
};
void Compare(difftest::Context &ctx, const char *what, uint32_t seed, const Outcome (&out)[2])
{
    const Outcome &a = out[0], &b = out[1];
    if (a.log != b.log) {
        const auto [x, y] = std::mismatch(a.log.begin(), a.log.end(), b.log.begin(), b.log.end());
        const Event none = {-1};
        const Event &p = x == a.log.end() ? none : *x, &q = y == b.log.end() ? none : *y;
        ctx.Fail("%s seed %u: event %d of %zu / %zu: %d(%d %d %d %d %d) vs %d(%d %d %d %d %d)", what, seed,
                 static_cast<int>(x - a.log.begin()), a.log.size(), b.log.size(), p[0], p[1], p[2], p[3], p[4], p[5], q[0], q[1],
                 q[2], q[3], q[4], q[5]);
    }
    if (a.state != b.state) {
        const auto [x, y] = std::mismatch(a.state.begin(), a.state.end(), b.state.begin(), b.state.end());
        ctx.Fail("%s seed %u: state word %d of %zu / %zu: %lld vs %lld", what, seed, static_cast<int>(x - a.state.begin()),
                 a.state.size(), b.state.size(), x == a.state.end() ? -99LL : static_cast<long long>(*x),
                 y == b.state.end() ? -99LL : static_cast<long long>(*y));
    }
}
// The cases must reach what they are about.
void Expect(difftest::Context &ctx, const char *what, uint32_t count)
{
    if (count == 0) ctx.Fail("no case reached: %s", what);
}

// ======================================================================================================================

void TestIndexOfMatchingEvent(difftest::Context &ctx)
{
    using Fn = int32_t(__thiscall *)(W *, cITSWantInstance *, WantRefList *, void **);
    World world(ctx);
    uint32_t found = 0, missed = 0;
    for (uint32_t seed = 0; seed < 1000; ++seed) {
        ++ctx.cases;
        Outcome out[2];
        for (int side = 0; side < 2; ++side) {
            Rng rng(seed);
            world.Reset(side, seed, rng);
            WantRefList list{};
            world.Fill(list, rng, rng() % 9, 4);
            W *const sim = reinterpret_cast<W *>(world.simBuffer); // not used
            cITSWantInstance *const want = &world.wants[rng() % kWants];
            void *match = &list;
            const int32_t index = side == 0 ? ctx.Original<Fn>(0x48cdf0)(sim, want, &list, &match)
                                            : sim->IndexOfMatchingEvent(want, &list, &match);
            ++(index >= 0 ? found : missed);
            out[side].state = {index, match ? AsFake(match)->tag : -1};
            Put(out[side].state, list);
            PutCounts(out[side].state, world);
            out[side].log = gLog;
        }
        Compare(ctx, "IndexOfMatchingEvent", seed, out);
    }
    Expect(ctx, "a match", found);
    Expect(ctx, "no match", missed);
}

ifaces::cITSWantInstance *AsMemory(FakeWant &want)
{
    return reinterpret_cast<ifaces::cITSWantInstance *>(static_cast<cITSWantInstance *>(&want));
}

// Puts `count` memories into the store under their definitions' ids.
void FillStore(World &world, WantMemoryStore &store, Rng &rng, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i) store.byGuid[world.wants[i].definition->id].Append(AsMemory(world.wants[i]));
    if (rng() % 2) (void)store.byGuid[world.definitions[rng() % kDefinitions].id];
}

void TestCollectMemoriesForNode(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(WantMemoryStore *, cITSWantNode *, MemoryList *);
    World world(ctx);
    uint32_t collected = 0;
    for (uint32_t seed = 0; seed < 1000; ++seed) {
        ++ctx.cases;
        Outcome out[2];
        for (int side = 0; side < 2; ++side) {
            Rng rng(seed);
            world.Reset(side, seed, rng);
            State &state = out[side].state;
            long long blocks;
            {
                difftest::AllocationCounter counter;
                {
                    alignas(8) unsigned char raw[sizeof(WantMemoryStore)];
                    WantMemoryStore &store = *reinterpret_cast<WantMemoryStore *>(raw);
                    store.Construct();
                    FillStore(world, store, rng, rng() % 30);
                    MemoryList list;
                    if (rng() % 2) list.Append(AsMemory(world.wants[90]));
                    for (int call = 0; call < 2; ++call) {
                        cITSWantNode *const node = &world.nodes[rng() % kNodes];
                        if (side == 0) ctx.Original<Fn>(0x5510f0)(&store, node, &list);
                        else store.CollectMemoriesForNode(node, &list);
                    }
                    {
                        difftest::NotCounted untracked;
                        collected += list.size;
                        state.push_back(list.size), state.push_back(static_cast<int64_t>(store.byGuid.size()));
                        for (MemoryNode *it = list.head->next; it != list.head; it = it->next) {
                            state.push_back(AsFake(it->memory)->tag);
                            if (it->next->prev != it) ctx.Fail("CollectMemoriesForNode seed %u: broken back link", seed);
                        }
                        PutCounts(state, world);
                    }
                    store.Destruct();
                }
                blocks = counter.Blocks();
            }
            if (blocks != 0) ctx.Fail("CollectMemoriesForNode seed %u side %d: %lld blocks left", seed, side, blocks);
            PutCounts(state, world);
            out[side].log = gLog;
        }
        Compare(ctx, "CollectMemoriesForNode", seed, out);
    }
    Expect(ctx, "a collected memory", collected);
}

void TestScoreCandidates(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, WantSimContext *, WantRefList *);
    World world(ctx);
    world.patches.Both(0x4865b0, &W::ScoreWant, &StandScore);
    for (uint32_t seed = 0; seed < 600; ++seed) {
        ++ctx.cases;
        Outcome out[2];
        for (int side = 0; side < 2; ++side) {
            Rng rng(seed);
            world.Reset(side, seed, rng);
            const uint32_t spread = seed % 3 == 0 ? 3 : 100000; // many ties, or few
            for (int i = 0; i < kWants; ++i) {
                world.wants[i].score = static_cast<int32_t>(rng() % spread) - static_cast<int32_t>(spread / 3);
                if (seed % 5 == 1) world.wants[i].score = i; // already sorted, one way or the other
                if (seed % 5 == 2) world.wants[i].score = -i;
            }
            W *const sim = world.BuildSim(rng);
            WantRefList list{};
            const uint32_t count = seed < 70 ? seed : rng() % 400; // past std::sort's 32-element insertion sort
            if (seed % 5 == 1 || seed % 5 == 2)
                for (uint32_t i = 0; i < count; ++i)
                    list.PushBack(static_cast<cITSWantInstance *>(&world.wants[i * kWants / count]));
            else world.Fill(list, rng, count, 0);
            WantSimContext context{};
            gContext = &context;
            if (side == 0) ctx.Original<Fn>(0x492160)(sim, &context, &list);
            else sim->ScoreCandidates(&context, &list);
            for (uint32_t i = 1; i < list.Size(); ++i)
                if (AsFake(list.mFirst[i - 1])->weight < AsFake(list.mFirst[i])->weight)
                    ctx.Fail("ScoreCandidates seed %u: not sorted", seed);
            Put(out[side].state, list);
            PutCounts(out[side].state, world);
            out[side].log = gLog;
            wantshape::Destroy(sim);
        }
        Compare(ctx, "ScoreCandidates", seed, out);
    }
}

void TestScoreWant(difftest::Context &ctx)
{
    using Fn = float(__thiscall *)(W *, WantSimContext *, cITSWantInstance *, std::vector<float> *);
    World world(ctx);
    uint32_t excluded = 0, partial = 0, secondaryShare = 0;
    bool factorReached[7] = {};
    for (uint32_t seed = 0; seed < 20000; ++seed) {
        ++ctx.cases;
        Outcome out[2];
        for (int side = 0; side < 2; ++side) {
            Rng rng(seed);
            world.Reset(side, seed, rng);
            auto below = [&](int32_t from, int32_t to) { return from + static_cast<int32_t>(rng() % static_cast<uint32_t>(to - from)); };
            alignas(4) int16_t personData[0xe8];
            for (int16_t &word : personData) word = static_cast<int16_t>(below(-100, 1100));
            const int16_t aspirations[] = {0, 1, 2, 4, 0x100, 0x104};
            personData[46] = aspirations[rng() % 6];
            personData[58] = static_cast<int16_t>(below(-1, 8));
            const int32_t secondaries[] = {-1, 0, 1, 2, 4, 0x100, 0x102};
            gEngine.secondary = secondaries[rng() % 7];
            gEngine.age = below(0, 8), gEngine.count = below(0, 5), gEngine.value = below(-120, 120);
            gEngine.motive = static_cast<float>(below(-1000, 1000)) / 8.0f;
            gEngine.percent = static_cast<int16_t>(below(1, 100)), gEngine.percentGrilled = static_cast<int16_t>(below(1, 100));
            gEngine.relationships = rng() % 5 != 0, gEngine.controller = rng() % 2 != 0;
            gEngine.tick = below(0, 200);

            FakeNode &node = world.nodes[0];
            node.range[0] = below(-50, 100), node.range[1] = node.range[0] + below(0, 200);
            for (int32_t &weight : node.weights) weight = rng() % 3 ? below(0, 100) : 0;
            if (rng() % 12 == 0) std::fill(std::begin(node.weights), std::end(node.weights), 0);
            node.factors = static_cast<uint8_t>(rng() | rng()), node.superZero = static_cast<uint8_t>(rng() & rng() & rng());
            node.ageFlags = rng(), node.traitFlags = rng() & (rng() % 8 ? ~0u : 0u);
            node.aspirations = static_cast<int32_t>(rng() & 0x107);
            node.score = below(-3, 5);
            node.hasBounds = static_cast<uint8_t>(rng() | rng());
            for (auto &pair : node.bounds) pair[0] = below(-120, 120), pair[1] = rng() % 8 ? below(-120, 120) : pair[0];
            const int32_t indices[] = {0, 1, 0xe7, 0xe8, below(1, 0xe8), -1};
            node.personDataIndex = indices[rng() % 6];
            node.lifetime = rng() % 3 ? below(1, 150) : below(-1, 2);
            node.frequency = rng() % 2 ? below(1, 60) : below(-1, 1);

            FakeWant &want = world.wants[0], &cause = world.wants[1];
            want.node = rng() % 40 ? &node : nullptr;
            want.parent = rng() % 3 ? &cause : nullptr;
            want.paramSim = static_cast<int16_t>(rng() % 5 ? rng() : 0);
            cause.hasId = rng() % 5 != 0, cause.id = static_cast<uint32_t>(below(0, 150));

            W *const sim = world.BuildSim(rng);
            sim->mUnidentified110 = rng() % 12 == 0 ? static_cast<uint8_t>(1 + rng() % 255) : 0;
            sim->mCurrentStore = reinterpret_cast<WantMemoryStore *>(world.simBuffer); // StandTick does not read it
            WantSimContext context{};
            context.neighbor = rng() % 5 ? reinterpret_cast<ifaces::cITSNeighbor *>(&gNeighbor) : nullptr;
            context.person = rng() % 3 ? &gPerson : nullptr;
            context.attributes = rng() % 8 ? personData : nullptr;
            long long blocks;
            float result;
            State &state = out[side].state;
            {
                difftest::AllocationCounter counter;
                {
                    std::vector<float> details;
                    if (rng() % 2) details.push_back(-1.0f);
                    std::vector<float> *const wanted = rng() % 4 ? &details : nullptr;
                    result = side == 0 ? ctx.Original<Fn>(0x4865b0)(sim, &context, &want, wanted)
                                       : sim->ScoreWant(&context, &want, wanted);
                    difftest::NotCounted untracked;
                    for (float value : details) state.push_back(std::bit_cast<int32_t>(value));
                    if (details.size() >= 12) {
                        const float *const row = details.data() + details.size() - 12;
                        for (int i = 0; i < 7; ++i) factorReached[i] |= row[i] > 0.0f;
                        excluded += row[8] != 0.0f, partial += row[11] > 0.0f && row[11] < 1.0f;
                        secondaryShare += row[1] > 0.0f && row[1] < 1.0f;
                    }
                }
                blocks = counter.Blocks();
            }
            if (blocks != 0) ctx.Fail("ScoreWant seed %u side %d: %lld blocks left", seed, side, blocks);
            state.push_back(std::bit_cast<int32_t>(result));
            PutCounts(state, world);
            out[side].log = gLog;
            sim->mCurrentStore = nullptr;
            context.person = nullptr, context.neighbor = nullptr; // the fakes were never counted for it
            wantshape::Destroy(sim);
        }
        Compare(ctx, "ScoreWant", seed, out);
    }
    for (bool reached : factorReached) Expect(ctx, "every factor above 0", reached);
    Expect(ctx, "an excluded want", excluded);
    Expect(ctx, "a lifetime partly gone", partial);
    Expect(ctx, "the secondary aspiration's share", secondaryShare);
}

void SetUpCheckTree(W *sim, Rng &rng)
{
    gEngine.hasObject = rng() % 8 != 0, gEngine.hasBehavior = rng() % 8 != 0;
    gEngine.controller = true; // FindWantObject asks it when there is no object
    gEngine.treeId = rng() % 8 ? 0x1000 + rng() % 0x100 : 0;
    gEngine.treeAnswer = rng() % 2; // CallTree answers 0 or 1 (cTSTreeSim::ReturnedTrue)
    if (rng() % 3 && gEngine.hasObject) sim->mWantObject.object = &gObject, ++gObject.refs;
    if (gEngine.hasBehavior) sim->mWantDefRecordObject.object = &gBehavior, ++gBehavior.refs;
    sim->mPaused = rng() % 8 ? 0 : static_cast<uint8_t>(1 + rng() % 255);
}
void SeedCheckResults(World &world, W *sim, Rng &rng, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i) {
        FakeWant &want = world.wants[rng() % kWants];
        const bool passes = rng() % 2 != 0;
        if (sim->CheckResults().emplace(static_cast<void *>(static_cast<cITSWantInstance *>(&want)), passes).second) ++want.refs;
    }
}

void TestPassesCheckTree(difftest::Context &ctx)
{
    using Fn = bool(__thiscall *)(W *, WantSimContext *, cITSWantInstance *);
    World world(ctx);
    uint32_t ran = 0, answers[2] = {};
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        ++ctx.cases;
        Outcome out[2];
        for (int side = 0; side < 2; ++side) {
            Rng rng(seed);
            world.Reset(side, seed, rng);
            W *const sim = world.BuildSim(rng);
            SetUpCheckTree(sim, rng);
            SeedCheckResults(world, sim, rng, rng() % 12);
            WantSimContext context{};
            context.simId = static_cast<int16_t>(rng());
            State &state = out[side].state;
            for (int call = 0; call < 6; ++call) {
                cITSWantInstance *const want = &world.wants[rng() % 24];
                const bool passes =
                    side == 0 ? ctx.Original<Fn>(0x48dfe0)(sim, &context, want) : sim->PassesCheckTree(&context, want);
                state.push_back(passes);
                ++answers[passes];
            }
            for (const Event &event : gLog) ran += event[0] == kCallTree;
            PutCheckResults(state, sim);
            PutCounts(state, world);
            out[side].log = gLog;
            wantshape::Destroy(sim);
            PutCounts(state, world);
        }
        Compare(ctx, "PassesCheckTree", seed, out);
    }
    Expect(ctx, "a check tree run", ran);
    Expect(ctx, "a want refused", answers[0]);
}

void TestPlaceWant(difftest::Context &ctx)
{
    using Fn = int32_t(__thiscall *)(W *, WantSimContext *, cITSWantInstance *, WantRefList *, int32_t *, const WantRefList *);
    World world(ctx);
    world.patches.Both(0x48dfe0, &W::PassesCheckTree, &StandCheck);
    uint32_t placed = 0, replaced = 0, turnedAway = 0, restored = 0;
    for (uint32_t seed = 0; seed < 30000; ++seed) {
        ++ctx.cases;
        Outcome out[2];
        for (int side = 0; side < 2; ++side) {
            Rng rng(seed);
            world.Reset(side, seed, rng);
            W *const sim = world.BuildSim(rng);
            WantRefList list{}, previous{};
            world.Fill(list, rng, rng() % 6, rng() % 4 ? 2 : 0);
            world.Fill(previous, rng, rng() % 6, 4);
            WantSimContext context{};
            gContext = &context;
            const uint32_t pick = rng() % 4;
            cITSWantInstance *want = &world.wants[rng() % kWants];
            if (pick == 0 && previous.Size() && previous.mFirst[0]) want = static_cast<cITSWantInstance *>(previous.mFirst[0]);
            if (pick == 1 && list.Size() && list.mFirst[0]) want = static_cast<cITSWantInstance *>(list.mFirst[0]);
            int32_t used = 0;
            for (uint32_t i = 0; i < list.Size(); ++i) used += list.mFirst[i] != nullptr;
            int32_t filled = rng() % 10 ? used : static_cast<int32_t>(list.Size() + rng() % 2);
            const int32_t before = filled;
            State &state = out[side].state;
            const int32_t slot = side == 0 ? ctx.Original<Fn>(0x495990)(sim, &context, want, &list, &filled, &previous)
                                           : sim->PlaceWant(&context, want, &list, &filled, &previous);
            placed += slot >= 0 && filled > before, replaced += slot >= 0 && filled == before;
            turnedAway += slot < 0 && filled > before;
            restored += slot >= 0 && static_cast<uint32_t>(slot) < previous.Size() &&
                        list.mFirst[slot] == previous.mFirst[slot] && list.mFirst[slot] != static_cast<void *>(want);
            state = {slot, filled};
            Put(state, list), Put(state, previous);
            PutCounts(state, world);
            out[side].log = gLog;
            wantshape::Destroy(sim);
        }
        Compare(ctx, "PlaceWant", seed, out);
    }
    Expect(ctx, "a want in a free slot", placed);
    Expect(ctx, "a want in another's slot", replaced);
    Expect(ctx, "a want turned away", turnedAway);
    Expect(ctx, "an earlier want back in its slot", restored);
}

// `whole`: with the real PlaceWant and PassesCheckTree.
void TestChooseWants(difftest::Context &ctx, bool whole)
{
    using Fn = void(__thiscall *)(W *, WantSimContext *, WantRefList *, WantRefList *, WantRefList *, uint32_t, uint32_t, uint32_t);
    World world(ctx);
    if (!whole) {
        world.patches.Both(0x495990, &W::PlaceWant, &StandPlace);
        world.patches.Both(0x48dfe0, &W::PassesCheckTree, &StandCheck);
    }
    uint32_t detached = 0, changed = 0;
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        ++ctx.cases;
        Outcome out[2];
        for (int side = 0; side < 2; ++side) {
            Rng rng(seed);
            world.Reset(side, seed, rng);
            W *const sim = world.BuildSim(rng);
            SetUpCheckTree(sim, rng);
            SeedCheckResults(world, sim, rng, rng() % 6);
            WantRefList candidates{}, wants{}, fears{};
            world.Fill(candidates, rng, rng() % 24, 0);
            world.Fill(wants, rng, rng() % 7, 3), world.Fill(fears, rng, rng() % 5, 3);
            world.Fill(sim->mPreviousWants, rng, rng() % 7, 3), world.Fill(sim->mPreviousFears, rng, rng() % 5, 3);
            gWants = &wants, gFears = &fears;
            WantSimContext context{};
            context.simId = static_cast<int16_t>(rng());
            gContext = &context;
            State &state = out[side].state;
            Put(state, wants);
            const State start = state;
            const bool replaceWants = rng() % 2 != 0, replaceFears = rng() % 2 != 0, detach = rng() % 2 != 0;
            if (side == 0)
                ctx.Original<Fn>(0x495650)(sim, &context, &candidates, &wants, &fears, kJunkByte | uint32_t(replaceWants),
                                           kJunkByte | uint32_t(replaceFears), kJunkByte | uint32_t(detach));
            else sim->ChooseWants(&context, &candidates, &wants, &fears, replaceWants, replaceFears, detach);
            State now;
            Put(now, wants);
            changed += now != start, detached += detach;
            Put(state, wants), Put(state, fears), Put(state, candidates), Put(state, sim->mPreviousWants), Put(state, sim->mPreviousFears);
            PutCheckResults(state, sim);
            PutCounts(state, world);
            out[side].log = gLog;
            wantshape::Destroy(sim);
        }
        Compare(ctx, whole ? "ChooseWants whole" : "ChooseWants", seed, out);
    }
    Expect(ctx, "a detaching pass", detached);
    Expect(ctx, "a changed slot", changed);
}

// ---- GatherCandidates ----

const cTSWantInstance *AsMade(const void *want)
{
    return static_cast<const cTSWantInstance *>(static_cast<const cITSWantInstance *>(want));
}
// What a made want is, without its address: its node, id, parameter and the same of its parents.
int64_t Describe(const cTSWantInstance *want)
{
    uint64_t h = 17;
    for (; want; want = static_cast<const cTSWantInstance *>(want->mParentInstance)) {
        const int64_t words[] = {want->mSimId, want->mGuid, want->mParam.kind, want->mParam.value, want->mParam.extra,
                                 static_cast<const FakeNode *>(want->mWantNode)->tag, want->mId, want->mFlags, want->mRefCount};
        for (int64_t word : words) h = (h * 1000003) ^ static_cast<uint64_t>(word);
    }
    return static_cast<int64_t>(h);
}

void TestGatherCandidates(difftest::Context &ctx)
{
    using Fn = bool(__thiscall *)(W *, uint32_t);
    World world(ctx);
    uint32_t links = 0, open = 0, candidateCount = 0, unfinished = 0, abandoned = 0;
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        ++ctx.cases;
        Outcome out[2];
        for (int side = 0; side < 2; ++side) {
            Rng rng(seed);
            world.Reset(side, seed, rng);
            if (seed % 3 == 0) {
                gElapsed.clear();
                const uint32_t answers[] = {0, 99, 100, 101, 499, 500, 501, 3000};
                for (int i = 0; i < 6; ++i) gElapsed.push_back(answers[rng() % (i < 2 ? 5 : 8)]);
            }
            // Trees: a node's children come after it.
            const uint32_t treeCount = rng() % 6;
            uint32_t next = treeCount;
            for (uint32_t i = 0; i < next; ++i)
                for (uint32_t c = i < treeCount ? rng() % 4 : rng() % 3; c && next < kNodes; --c)
                    world.nodes[i].children.emplace_back(static_cast<cITSWantNode *>(&world.nodes[next++]));
            for (uint32_t i = 0; i < next; ++i) {
                FakeNode &node = world.nodes[i];
                if (rng() % 3) node.subject = 0, node.integer = 0; // children that go on from most memories
                if (rng() % 2) node.definition = &world.definitions[rng() % 2];
            }
            for (uint32_t i = 0; i < treeCount; ++i) world.trees.trees.emplace(rng() % 1000 * 8 + i, WantTreeRef(&world.nodes[i]));

            W *const sim = world.BuildSim(rng);
            sim->mUpdateContext.simId = static_cast<int16_t>(rng());
            sim->mDefinitions.object = static_cast<cITSWantTreeManager *>(&world.trees);
            sim->mUpdateClock = 30 + rng() % 90;
            auto tree = world.trees.trees.begin();
            if (rng() % 6 == 0)
                for (uint32_t skip = rng() % (treeCount + 1); skip; --skip) ++tree;
            sim->mNextTree = tree;
            for (int i = 0; i < kWants; ++i) {
                if (rng() % 2) world.wants[i].definition = &world.definitions[rng() % 2];
                if (rng() % 2) world.wants[i].param = {};
            }
            alignas(8) unsigned char raw[sizeof(WantMemoryStore)];
            WantMemoryStore &store = *reinterpret_cast<WantMemoryStore *>(raw);
            store.Construct();
            FillStore(world, store, rng, rng() % (seed % 4 ? 12 : 26));
            sim->mCurrentStore = &store;

            State &state = out[side].state;
            const uint32_t budgets[] = {0, 100, 500, 1000};
            const uint32_t budget = budgets[rng() % 4];
            State before;
            PutCounts(before, world);
            long long blocks;
            {
                difftest::AllocationCounter counter;
                for (int call = 0; call < 8; ++call) {
                    const bool isDone = side == 0 ? ctx.Original<Fn>(0x4978e0)(sim, budget) : sim->GatherCandidates(budget);
                    difftest::NotCounted untracked;
                    state.push_back(isDone), state.push_back(std::distance(sim->mNextTree, world.trees.trees.end()));
                    state.push_back(sim->mCandidates.Size());
                    unfinished += !isDone;
                    if (isDone) break;
                }
                {
                    difftest::NotCounted untracked;
                    candidateCount += sim->mCandidates.Size();
                    for (void **it = sim->mCandidates.mFirst; it != sim->mCandidates.mLast; ++it) state.push_back(Describe(AsMade(*it)));
                    std::vector<std::pair<int64_t, int64_t>> chain; // the map is in address order
                    for (const auto &[link, memory] : sim->mRefMap98)
                        chain.emplace_back(Describe(AsMade(link.object)), AsFake(memory.object)->tag);
                    std::sort(chain.begin(), chain.end());
                    for (const auto &[link, memory] : chain) state.push_back(link), state.push_back(memory);
                    links += static_cast<uint32_t>(chain.size()), open += static_cast<uint32_t>(sim->mOpenChainLinks.size());
                    for (const auto &[key, list] : sim->mOpenChainLinks) {
                        state.push_back(static_cast<const FakeNode *>(key)->tag);
                        for (void **it = list.mFirst; it != list.mLast; ++it) state.push_back(Describe(AsMade(*it)));
                    }
                    for (const Event &event : gLog) abandoned += event[0] == kElapsed && event[2] >= 500;
                    PutCounts(state, world);
                    state.push_back(world.pool.Live());
                }
                // Everything the call made goes with what holds it.
                sim->mCandidates.ReleaseAndFree();
                sim->mRefMap98.clear();
                sim->mOpenChainLinks.clear();
                blocks = counter.Blocks();
            }
            state.push_back(static_cast<int64_t>(store.byGuid.size()));
            state.push_back(blocks);
            State after;
            PutCounts(after, world);
            if (world.pool.Live() != 0) ctx.Fail("GatherCandidates seed %u side %d: %d wants left", seed, side, world.pool.Live());
            if (after != before) ctx.Fail("GatherCandidates seed %u side %d: a memory or node still counted", seed, side);
            out[side].log = gLog;
            sim->mCurrentStore = nullptr;
            sim->mDefinitions.object = nullptr;
            wantshape::Destroy(sim);
            store.Destruct();
            world.trees.trees.clear();
        }
        Compare(ctx, "GatherCandidates", seed, out);
    }
    for (int i = 0; i < kNodes; ++i) world.nodes[i].children.clear();
    Expect(ctx, "a candidate", candidateCount);
    Expect(ctx, "a chain link", links);
    Expect(ctx, "an open chain", open);
    Expect(ctx, "a slice that ran out", unfinished);
    Expect(ctx, "a tree given up", abandoned);
}

} // namespace wantclosure

DIFF_TEST(WantSimulator_IndexOfMatchingEvent, 0x48cdf0) { wantclosure::TestIndexOfMatchingEvent(ctx); }
DIFF_TEST(WantMemoryStore_CollectMemoriesForNode, 0x5510f0) { wantclosure::TestCollectMemoriesForNode(ctx); }
DIFF_TEST(WantSimulator_ScoreCandidates, 0x492160) { wantclosure::TestScoreCandidates(ctx); }
DIFF_TEST(WantSimulator_ScoreWant, 0x4865b0) { wantclosure::TestScoreWant(ctx); }
DIFF_TEST(WantSimulator_PassesCheckTree, 0x48dfe0) { wantclosure::TestPassesCheckTree(ctx); }
DIFF_TEST(WantSimulator_PlaceWant, 0x495990) { wantclosure::TestPlaceWant(ctx); }
DIFF_TEST(WantSimulator_ChooseWants, 0x495650) { wantclosure::TestChooseWants(ctx, false); }
DIFF_TEST(WantSimulator_ChooseWantsWhole, 0x495650) { wantclosure::TestChooseWants(ctx, true); }
DIFF_TEST(WantSimulator_GatherCandidates, 0x4978e0) { wantclosure::TestGatherCandidates(ctx); }
