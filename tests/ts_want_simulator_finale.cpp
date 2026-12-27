// Differential tests for the last functions of cTSWantSimulator (lane 261222i, src/ts/cTSWantSimulatorUpdate.cpp):
//   0x4880b0 RunUpdate              0x485e10 WantRefList::operator=
//   0x4921e0 AgeUnusedMemories      0x257a90 WantSimContext::~WantSimContext
//
// Side 0 is the original RVA on a simulator carrying copies of the game's vtables, side 1 our member on one carrying ours
// (tests/ts_want_simulator_shape.h). RunUpdate is called a step at a time until the queue is empty. Its steps' own work
// (GatherCandidates, ScoreCandidates, ChooseWants, ChooseLifetimeWant, AgeUnusedMemories, the dump) is stood in: each has
// its own differential test. The messages are real on each side and read when they are posted. Compared after every call:
// the calls in order with what the simulator held then, every field the update writes, and all reference counts; at the
// end, that nothing is left allocated.
//
// Narrowings (docs/verification.md):
//   - The steps' own work is not run by the RunUpdate tests (WantSimulator_RunUpdate, WantSimulator_FlushRunsUpdates): the
//     stand-ins compare the arguments and the state each is called with. What they stand in for is tested by
//       ChooseWants 0x495650         WantSimulator_ChooseWants, WantSimulator_ChooseWantsWhole (_dump_closure.cpp)
//       GatherCandidates 0x4978e0    WantSimulator_GatherCandidates (_dump_closure.cpp)
//       ScoreCandidates 0x492160     WantSimulator_ScoreCandidates (_dump_closure.cpp)
//       ChooseLifetimeWant 0x487790  WantSimSliceA_ChooseLifetimeWant (_slice_a.cpp)
//       AgeUnusedMemories 0x4921e0   WantSimulator_AgeUnusedMemories (here)
//   - A want's plain getters have no side effects: how often each side asks is not compared.
//   - RunUpdate's RestoreSimWants call cannot happen in the game: GetMemoryStore (0x48d650) inserts a store when the sim has
//     none (0x48d6e0), and from that call (0x4881bf) to the test for a person and a store (0x488268, 0x488275 on) nothing
//     takes it out again. The test reaches the call with a stand-in that keeps the store out of the table.
#include "cas_body_part_system.h" // bpt::Env
#include "code_patch.h"
#include "difftest.h"
#include "ts_persist_world.h" // pworld::Patches
#include "ts_want_simulator_shape.h"

#include "ifaces/GscObjectTableStub.h"
#include "ifaces/cIGZMessageServer2Stub.h"
#include "ifaces/cITSGlobalsStub.h"
#include "ifaces/cITSNeighborStub.h"
#include "ifaces/cITSPersonStub.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "ts/cTSWantTreeManager.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <random>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace wantfinale {

using W = cTSWantSimulator;
using Rng = std::mt19937;

std::vector<std::string> gLog;
void Log(const char *format, ...)
{
    difftest::NotCounted untracked;
    char text[256];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    gLog.emplace_back(text);
}

#define FINALE_UNASKED                                                                                                        \
    [[noreturn]] void Unasked(const char *iface, const char *slot) const                                                      \
    {                                                                                                                         \
        std::fprintf(stderr, "wantfinale: %s::%s called\n", iface, slot);                                                     \
        std::fflush(stderr);                                                                                                  \
        std::abort();                                                                                                         \
    }

uint32_t gSeed;
// A seeded yes/no about an ordered pair, the same on both sides: no once in `oneIn`.
bool Holds(int32_t a, int32_t b, uint32_t oneIn)
{
    uint32_t h = gSeed * 0x9e3779b1u ^ static_cast<uint32_t>(a) * 0xc2b2ae35u ^ static_cast<uint32_t>(b) * 0x27d4eb2fu;
    h ^= h >> 15, h *= 0x2c1b3c6du, h ^= h >> 12;
    return h % oneIn != 0;
}

// ---- fakes ----
struct FakeDefinition : cITSWantDefinition {
    uint32_t level = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetId() override { return 0; }
    cRZString *GetName() override { return nullptr; }
    cRZString *GetCategory() override { return nullptr; }
    int32_t GetScore() override { return 0; }
    int32_t GetInfluence() override { return 0; }
    uint8_t IsFear() override { return 0; }
    uint32_t GetLevel() override { return level; }
    cGZPersistResourceKey *GetPrimaryIcon() override { return nullptr; }
    cGZPersistResourceKey *GetSecondaryIcon() override { return nullptr; }
    void GetString(uint32_t, cIGZString *) override {}
    cRZString *GetCheckTree() override { return nullptr; }
    cRZString *GetFeedbackTree() override { return nullptr; }
    cRZString *GetSimArrayTree() override { return nullptr; }
    uint32_t GetObjectType() override { return 0; }
    uint32_t GetIntegerOperator() override { return 0; }
    int32_t GetIntegerMultiplier() override { return 0; }
    uint32_t GetGameVersionFlags() override { return 0; }
    void WriteProperties(cIGZPropertySetString *) override {}
    void ReadProperties(cIGZPropertySetString *) override {}
};

struct FakeWant : cITSWantInstance {
    int32_t tag = 0, refs = 1;
    FakeDefinition *definition = nullptr;
    FakeWant *parent = nullptr;
    WantInstanceParam param{};
    uint32_t guid = 0, id = 0;
    int32_t score = 0, influence = 0;
    bool hasId = false, fulfilled = false, transient = false;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return static_cast<uint32_t>(++refs); }
    uint32_t Release() override { return static_cast<uint32_t>(--refs); }
    bool Equals(cITSWantInstance *other) override { return Holds(tag, static_cast<FakeWant *>(other)->tag, 4); }
    bool MatchesEvent(const cTSWantInstance *) override { return false; }
    bool IsMoreGeneralThan(cITSWantInstance *) override { return false; }
    void FormatDescription(cIGZString *, bool, char, char) override {}
    void GetTooltipString(cIGZString *) override {}
    cGZPersistResourceKey GetPrimaryIcon() override { return {}; }
    cGZPersistResourceKey GetSecondaryIcon() override { return {}; }
    int32_t GetLevel() override { return 0; }
    int16_t GetSimId() override { return 0; }
    cITSWantDefinition *GetDefinition() override { return definition; }
    uint32_t GetGuid() override { return guid; }
    WantInstanceParam *GetParam() override { return &param; }
    int16_t GetParamSimId() override { return 0; }
    uint32_t GetParamGuid() override { return 0; }
    ifaces::cITSObjectSelector *GetTargetSelector() override { return nullptr; }
    int32_t GetScore() override { return score; }
    int32_t GetInfluence() override { return influence; }
    cITSWantNode *GetWantNode() override { return nullptr; }
    cITSWantInstance *GetParentInstance() override { return parent; }
    bool IsLocked() override { return false; }
    bool HasId() override { return hasId; }
    uint32_t GetId() override { return id; }
    float GetWeight() override { return 0.0f; }
    int32_t GetCheckState() override { return 0; }
    bool IsFulfilled() override { return fulfilled; }
    bool IsTransient() override { return transient; }
    void SetLocked(bool) override {}
    void SetParamSimId(int16_t) override {}
    void SetSimId(int16_t) override {}
    void SetId(uint32_t) override {}
    void SetWeight(float) override {}
    void SetScore(int32_t) override {}
    void SetInfluence(int32_t) override {}
    void SetWantNode(cITSWantNode *) override {}
    void ClearParentInstance() override {}
    void SetCheckState(int32_t) override {}
    void SetFulfilled(bool value) override { Log("SetFulfilled %d %d", tag, value), fulfilled = value; }
    void SetTransient(bool value) override { Log("SetTransient %d %d", tag, value), transient = value; }
};
int32_t TagOf(const void *want) { return want ? static_cast<const FakeWant *>(static_cast<const cITSWantInstance *>(want))->tag : -1; }

struct FakePerson : ifaces::cITSPersonStub<FakePerson> {
    FINALE_UNASKED
    int32_t refs = 1;
    uint16_t row = 0;
    uint32_t AddRef() override { return static_cast<uint32_t>(++refs); }
    uint32_t Release() override
    {
        Log("release person %d", static_cast<int>(row));
        return static_cast<uint32_t>(--refs);
    }
    uint16_t GetSimRow() override { return row; }
};
struct FakeNeighbor : ifaces::cITSNeighborStub<FakeNeighbor> {
    FINALE_UNASKED
    int32_t refs = 1;
    void vf1_cITSNeighbor() override { ++refs; } // AddRef / Release
    void vf2_cITSNeighbor() override { Log("release neighbour"), --refs; }
};

constexpr int kSims = 5, kWants = 40;
constexpr int16_t kSimIds[kSims] = {1, 2, 3, 700, -4};
constexpr int kNobody = -1;

// What the world answers in a case.
struct Scenario {
    int selected;         // the selected sim, or kNobody
    bool live[kSims];     // the sim has a person
    bool neighbor[kSims];
    bool keepsStore;      // false: GetMemoryStore's store does not reach the table
    int gatherCalls;      // how many the gathering takes
    int32_t tick;
};
Scenario gCase;
FakePerson gPersons[kSims];
FakeNeighbor gNeighbors[kSims];
int16_t gPersonData[kSims][4];
FakeWant *gWants;
alignas(WantMemoryStore) unsigned char gStoreBytes[kSims + 1][sizeof(WantMemoryStore)]; // the last: any other sim's
int gGathers;

int SimIndex(int16_t simId)
{
    for (int i = 0; i < kSims; ++i)
        if (kSimIds[i] == simId) return i;
    return kSims;
}
WantMemoryStore *StoreOf(int16_t simId) { return reinterpret_cast<WantMemoryStore *>(gStoreBytes[SimIndex(simId)]); }
int WhichStore(const void *store)
{
    for (int i = 0; i <= kSims; ++i)
        if (store == gStoreBytes[i]) return i;
    return store ? -2 : -1;
}
int WhichPerson(const void *person)
{
    for (int i = 0; i < kSims; ++i)
        if (person == static_cast<ifaces::cITSPerson *>(&gPersons[i])) return i;
    return person ? -2 : -1;
}

struct FakeObjectTable : ifaces::GscObjectTableStub<FakeObjectTable> {
    FINALE_UNASKED
    ifaces::cITSPerson *GetSelectedPerson() override
    {
        Log("GetSelectedPerson");
        return gCase.selected == kNobody ? nullptr : &gPersons[gCase.selected];
    }
} gObjectTable;
struct FakeGlobals : ifaces::cITSGlobalsStub<FakeGlobals> {
    FINALE_UNASKED
    ifaces::GscObjectTable *GetObjectTable() override { return &gObjectTable; }
} gGlobals;
struct FakeMessageServer : ifaces::cIGZMessageServer2Stub<FakeMessageServer> {
    FINALE_UNASKED
    bool MessagePost(void *posted, bool urgent) override
    {
        auto *const m = static_cast<cIGZMessage2Standard *>(posted);
        Log("post %08x person %d data %d %u, %d %u, %d %d, %d %d urgent %d", m->GetType(), WhichPerson(m->GetIGZUnknown()),
            m->HasData1(), m->GetData1(), m->HasData2(), m->GetData2(), m->HasData3(), m->HasData4(), m->HasString(),
            m->HasExtra(), urgent);
        return true;
    }
} gServer;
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
FakeTrees *gTrees;

// ---- what the simulator holds, as text ----
std::string Tags(const WantRefList &list)
{
    std::string text = "[";
    for (uint32_t i = 0; i < list.Size(); ++i) text += std::to_string(TagOf(list.At(i))) + " ";
    return text + "]";
}
void LogState(const char *when, W *w)
{
    difftest::NotCounted untracked;
    const WantSimContext &c = w->mUpdateContext;
    const int dataOf = SimIndex(c.simId);
    Log("%s: state %u priority %u sim %d person %d neighbour %d data %d padding %x store %d clock %u first tree %d", when,
        w->mUpdateState, w->mPendingPriority, c.simId, WhichPerson(c.person), c.neighbor != nullptr,
        !c.attributes ? -1 : dataOf < kSims && c.attributes == gPersonData[dataOf], reinterpret_cast<const uint16_t *>(&c)[1],
        WhichStore(w->mCurrentStore), w->mUpdateClock, w->mNextTree == gTrees->trees.begin());
    Log("  before %s %s", Tags(w->mPreviousWants).c_str(), Tags(w->mPreviousFears).c_str());
    Log("  candidates %s links %zu open %zu", Tags(w->mCandidates).c_str(), w->mRefMap98.size(), w->mOpenChainLinks.size());
    std::string queue;
    for (const auto &[sim, priority] : w->mPendingSims) queue += std::to_string(sim) + ":" + std::to_string(priority) + " ";
    Log("  queue %s maps %zu %zu %zu %zu %zu %zu", queue.c_str(), w->mWants.size(), w->mFears.size(), w->mMap50.size(),
        w->mMap58.size(), w->mLifetimeWants.size(), w->mMemoryStores.size());
}

// ---- stand-ins ----
void *__cdecl StandServer() { return static_cast<ifaces::cIGZMessageServer2 *>(&gServer); }
void *__cdecl StandMalloc(uint32_t bytes) { return ::operator new(bytes); }
void __cdecl StandFree(void *block) { ::operator delete(block); }
WantSimContext *__fastcall StandContext(WantSimContext *c, void *, int16_t simId)
{
    Log("context %d", simId);
    const int i = SimIndex(simId);
    c->simId = simId;
    c->person = gCase.live[i] ? static_cast<ifaces::cITSPerson *>(&gPersons[i]) : nullptr;
    c->neighbor = gCase.neighbor[i] ? &gNeighbors[i] : nullptr;
    if (c->person) ++gPersons[i].refs;
    if (c->neighbor) ++gNeighbors[i].refs;
    c->attributes = c->person || c->neighbor ? gPersonData[i] : nullptr;
    return c;
}
WantMemoryStore *__fastcall StandStore(W *w, void *, int16_t simId)
{
    Log("store %d", simId);
    WantMemoryStore *const store = StoreOf(simId);
    if (gCase.keepsStore) w->mMemoryStores[simId] = store;
    return store;
}
int32_t __fastcall StandAdvance(WantMemoryStore *store, void *)
{
    Log("advance %d", WhichStore(store));
    return gCase.tick;
}
bool __fastcall StandGather(W *w, void *, uint32_t budgetMs)
{
    LogState("gather", w);
    Log("budget %u", budgetMs);
    w->mCandidates.PushBack(static_cast<cITSWantInstance *>(&gWants[gGathers % kWants]));
    w->mOpenChainLinks[reinterpret_cast<const cITSWantNode *>(16)];
    return ++gGathers % gCase.gatherCalls == 0;
}
void __fastcall StandScore(W *w, void *, WantSimContext *context, WantRefList *list)
{
    Log("score %d %d", context == &w->mUpdateContext, list == &w->mCandidates);
}
// Keeps some slots, empties or changes others, and may add or drop one.
void ChangeSlots(WantRefList *list, uint32_t salt)
{
    Rng rng(gSeed * 31 + salt);
    for (uint32_t i = 0; i < list->Size(); ++i)
        if (const uint32_t pick = rng() % 4; pick == 0) list->SetAt(i, nullptr);
        else if (pick == 1) list->SetAt(i, &gWants[rng() % kWants]);
    if (rng() % 3 == 0) list->PushBack(static_cast<cITSWantInstance *>(&gWants[rng() % kWants]));
}
void __fastcall StandChoose(W *w, void *, WantSimContext *context, WantRefList *candidates, WantRefList *wants,
                            WantRefList *fears, uint32_t replaceWants, uint32_t replaceFears, uint32_t detach)
{
    const int16_t simId = context->simId;
    Log("choose %d %d %d %d replace %u %u detach %u", context == &w->mUpdateContext, candidates == &w->mCandidates,
        wants == &w->mWants.at(simId), fears == &w->mFears.at(simId), replaceWants & 0xff, replaceFears & 0xff, detach & 0xff);
    ChangeSlots(wants, 1), ChangeSlots(fears, 2);
}
void __fastcall StandLifetime(W *w, void *, WantSimContext *context, uint32_t checkTrees, uint32_t random)
{
    Log("lifetime %d %u %u", context == &w->mUpdateContext, checkTrees & 0xff, random & 0xff);
}
void __fastcall StandAge(W *w, void *, int16_t simId)
{
    LogState("age", w);
    Log("age %d", simId);
}
uint32_t __fastcall SlotRestore(W *w, void *, uint32_t simId)
{
    LogState("restore", w);
    Log("restore %u", simId);
    return 1;
}
void __fastcall SlotDump(W *w, void *, uint32_t simId, uint32_t withMemories, uint32_t plainName, uint32_t keepOptions)
{
    LogState("dump", w);
    Log("dump %d %u %u %u", static_cast<int16_t>(simId), withMemories & 0xff, plainName & 0xff, keepOptions & 0xff);
    w->mUpdateContext.simId = 0; // as the dump leaves it
}

struct CellScope {
    void **at;
    void *saved;
    CellScope(difftest::Context &ctx, uint32_t rva, void *value) : at(ctx.image.At<void *>(rva)), saved(*at) { *at = value; }
    ~CellScope() { *at = saved; }
    CellScope(const CellScope &) = delete;
    CellScope &operator=(const CellScope &) = delete;
};

struct World {
    bpt::Env env;
    pworld::Patches patches;
    CellScope globals;
    std::unique_ptr<FakeWant[]> wants{new FakeWant[kWants]};
    FakeDefinition definitions[4];
    FakeTrees trees;
    alignas(8) unsigned char simBuffer[sizeof(W)];

    explicit World(difftest::Context &ctx) : env(ctx), globals(ctx, 0x10cc288, static_cast<ifaces::cITSGlobals *>(&gGlobals))
    {
        gWants = wants.get(), gTrees = &trees;
        patches.Heap();
        patches.Both(0x48d650, &W::GetMemoryStore, &StandStore);
        for (uint32_t i = 1; i < 4; ++i) trees.trees[i];
        for (int i = 0; i < kSims; ++i) gPersons[i].row = static_cast<uint16_t>(kSimIds[i]);
        wantshape::ClearPatches();
        wantshape::gPatch[0][7] = reinterpret_cast<void *>(&SlotRestore);
        wantshape::gPatch[0][52] = reinterpret_cast<void *>(&SlotDump);
    }
    ~World()
    {
        wantshape::ClearPatches();
        wantshape::gRoute = 0;
    }

    // Both sides start here with the same seed.
    W *Begin(int side, uint32_t seed, Rng &rng)
    {
        wantshape::gRoute = side;
        gSeed = seed;
        gGathers = 0;
        for (int i = 0; i < kSims; ++i) gPersons[i].refs = gNeighbors[i].refs = 1;
        for (int i = 0; i < 4; ++i) definitions[i].level = i < 3 ? 0 : 1 + rng() % 5;
        for (int i = 0; i < kWants; ++i) {
            FakeWant &want = wants[i];
            want.tag = i, want.refs = 1, want.parent = nullptr;
            want.definition = &definitions[rng() % 4];
            want.guid = rng() % 6 ? 100 + rng() % 4 : kDefaultMemoryGuid;
            want.param.kind = rng() % 7, want.param.value = rng() % 6 ? rng() % 3 : 0u - rng() % 3;
            want.id = rng() % 6 ? rng() % 6 : 0u - rng() % 4;
            want.score = static_cast<int32_t>(rng() % 5 ? 10 : 20), want.influence = static_cast<int32_t>(rng() % 5 ? 1 : 2);
            want.hasId = rng() % 6 == 0, want.fulfilled = rng() % 2 != 0, want.transient = rng() % 8 == 0;
        }
        std::memset(simBuffer, 0x5c, sizeof simBuffer);
        W *const sim = wantshape::Construct(simBuffer);
        sim->mDefinitions.object = static_cast<cITSWantTreeManager *>(&trees);
        return sim;
    }
    void Fill(WantRefList &list, Rng &rng, uint32_t count)
    {
        for (uint32_t i = 0; i < count; ++i)
            list.PushBack(rng() % 5 ? static_cast<cITSWantInstance *>(&wants[rng() % kWants]) : nullptr);
    }
    void LogRefs() const
    {
        difftest::NotCounted untracked;
        std::string text;
        for (int i = 0; i < kWants; ++i) text += std::to_string(wants[i].refs) + " ";
        for (int i = 0; i < kSims; ++i) text += std::to_string(gPersons[i].refs) + "/" + std::to_string(gNeighbors[i].refs) + " ";
        gLog.push_back("refs " + text);
    }
};

void Compare(difftest::Context &ctx, const char *what, uint32_t seed, const std::vector<std::string> (&logs)[2])
{
    if (logs[0] == logs[1]) return;
    size_t at = 0;
    while (at < logs[0].size() && at < logs[1].size() && logs[0][at] == logs[1][at]) ++at;
    ctx.Fail("%s seed %u line %zu: \"%s\", ours \"%s\"", what, seed, at, at < logs[0].size() ? logs[0][at].c_str() : "(end)",
             at < logs[1].size() ? logs[1][at].c_str() : "(end)");
}
// Every path has to be taken by some seed.
struct Reached {
    const char *line;
    uint32_t count = 0;
};
void Count(std::vector<Reached> &reached, const std::vector<std::string> &log)
{
    for (Reached &r : reached)
        for (const std::string &line : log) r.count += line.find(r.line) != std::string::npos;
}
void Expect(difftest::Context &ctx, const std::vector<Reached> &reached)
{
    for (const Reached &r : reached)
        if (r.count == 0) ctx.Fail("no case reached \"%s\"", r.line);
}

// The chain link copies the memory.
void AddLink(W *sim, FakeWant &link, FakeWant &memory)
{
    ++link.refs, ++memory.refs; // both released again when the link is there already
    sim->mRefMap98.emplace(std::piecewise_construct, std::forward_as_tuple(static_cast<cITSWantInstance *>(&link)),
                           std::forward_as_tuple(static_cast<cITSWantInstance *>(&memory)));
}

// A simulator with sims in the queue; an earlier update's leftovers in the fields the next one sets.
void QueueSims(World &world, W *sim, Rng &rng)
{
    gCase.selected = static_cast<int>(rng() % (kSims + 2)) - 2;
    if (gCase.selected < 0) gCase.selected = kNobody;
    for (int i = 0; i < kSims; ++i) gCase.live[i] = rng() % 3 != 0, gCase.neighbor[i] = rng() % 4 != 0;
    gCase.keepsStore = rng() % 5 != 0;
    gCase.gatherCalls = 1 + static_cast<int>(rng() % 3);
    gCase.tick = static_cast<int32_t>(rng() % 5000);
    for (int i = 0; i < kSims; ++i) {
        const int16_t simId = kSimIds[i];
        if (rng() % 3 == 0) continue;
        sim->mPendingSims[simId] = rng() % 12 ? static_cast<int32_t>(rng() % 5) : -static_cast<int32_t>(rng() % 3);
        if (rng() % 6 == 0) continue;
        world.Fill(sim->mWants[simId], rng, rng() % 6), world.Fill(sim->mFears[simId], rng, rng() % 5);
        sim->mMap50[simId] = sim->mWants[simId], sim->mMap58[simId] = sim->mFears[simId];
        if (rng() % 2) world.Fill(sim->mMap50[simId], rng, rng() % 2), world.Fill(sim->mMap58[simId], rng, rng() % 2);
        if (rng() % 2) {
            FakeWant &want = world.wants[rng() % kWants];
            sim->mLifetimeWants[simId].object = static_cast<cITSWantInstance *>(&want), ++want.refs;
        }
    }
    sim->mPendingPriority = rng() % 5;
    sim->mUpdateClock = rng();
    world.Fill(sim->mPreviousWants, rng, rng() % 4), world.Fill(sim->mPreviousFears, rng, rng() % 4);
    world.Fill(sim->mCandidates, rng, rng() % 4);
    for (uint32_t i = rng() % 4; i > 0; --i) {
        FakeWant &link = world.wants[rng() % kWants], &memory = world.wants[rng() % kWants];
        AddLink(sim, link, memory);
    }
    sim->mOpenChainLinks[reinterpret_cast<const cITSWantNode *>(32)];
    sim->mDebugOptions = {static_cast<uint8_t>(rng() % 3), static_cast<uint8_t>(rng() % 3), static_cast<uint8_t>(rng() % 3),
                          static_cast<uint8_t>(rng() % 3)};
}

// The stand-ins for the steps' own work.
struct Steps {
    explicit Steps(World &world)
    {
        pworld::Patches &p = world.patches;
        p.Both(0x1be3b0, &RZMemory::Malloc, &StandMalloc);
        p.Both(0x1be3a1, &RZMemory::Free, &StandFree);
        p.Both(0x9c5a89, &GetCachedMessageServer, &StandServer);
        p.Both(0x4854b0, &WantSimContext::Construct, &StandContext);
        p.Both(0x551320, &WantMemoryStore::AdvanceToTick, &StandAdvance);
        p.Both(0x4978e0, &W::GatherCandidates, &StandGather);
        p.Both(0x492160, &W::ScoreCandidates, &StandScore);
        p.Both(0x495650, &W::ChooseWants, &StandChoose);
        p.Both(0x487790, &W::ChooseLifetimeWant, &StandLifetime);
        p.Both(0x4921e0, &W::AgeUnusedMemories, &StandAge);
    }
};

// `cases` seeds of `body(side, simulator, rng)` on both sides, each compared and checked for blocks left behind.
template <class Body>
void ForSeeds(difftest::Context &ctx, World &world, const char *what, uint32_t cases, std::vector<Reached> reached, Body body)
{
    for (uint32_t seed = 0; seed < cases; ++seed) {
        ++ctx.cases;
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            long long left;
            {
                difftest::AllocationCounter counter;
                Rng rng(seed);
                W *const sim = world.Begin(side, seed, rng);
                body(side, sim, rng);
                wantshape::Destroy(sim);
                left = counter.Blocks();
            }
            world.LogRefs(); // everything counted has been released again
            if (left != 0) ctx.Fail("%s seed %u side %d: %lld blocks left", what, seed, side, left);
            logs[side] = gLog;
        }
        Compare(ctx, what, seed, logs);
        Count(reached, logs[0]);
    }
    Expect(ctx, reached);
}

void TestRunUpdate(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, uint32_t, uint32_t);
    World world(ctx);
    const Steps steps(world);
    ForSeeds(ctx, world, "RunUpdate", 6000,
             {{"replace 1 1"}, {"replace 0 1"}, {"replace 0 0"}, {"lifetime 1 1 1"}, {"data 0 0, 0 0,"}, {"data 1 2, 0 0,"},
              {"data 0 0, 1 1,"}, {"restore 1"}, {"dump 1 1 0 1"}, {"dump 1 0 1 1"}, {"age -4"}, {"idle call"}, {"store lost"},
              {"unknown state"}},
             [&](int side, W *sim, Rng &rng) {
                 QueueSims(world, sim, rng);
                 auto step = [&](int16_t simId) {
                     const uint32_t budget = rng() % 200, simArgument = (rng() << 16) | static_cast<uint16_t>(simId);
                     Log("step %u for %d", budget, simId);
                     if (side == 0) ctx.Original<Fn>(0x4880b0)(sim, budget, simArgument);
                     else sim->RunUpdate(budget, static_cast<int16_t>(simArgument));
                     LogState("after", sim);
                 };
                 if (rng() % 8 == 0) {
                     sim->mUpdateState = 5 + rng() % 2;
                     Log("unknown state"), step(0);
                     sim->mUpdateState = 0;
                 }
                 for (int call = 0; call < 60 && (!sim->mPendingSims.empty() || sim->mUpdateState != 0); ++call) {
                     const uint32_t pick = rng() % 4; // any sim (at times one that is not queued), or the update's choice
                     step(pick == 0 ? kSimIds[rng() % kSims] : pick == 1 ? static_cast<int16_t>(99) : static_cast<int16_t>(0));
                     if (rng() % 6 == 0) Log("store lost"), sim->mCurrentStore = nullptr;
                 }
                 Log("idle call"), step(0), step(kSimIds[0]);
             });
}

// Whether the update empties every case's queue. Checked before FlushUpdates, whose loop would never end if it did not.
bool EndsInTime(difftest::Context &ctx, World &world, uint32_t cases)
{
    constexpr int kMaxSteps = 60; // five sims, each at most three calls to gather and four other steps
    for (uint32_t seed = 0; seed < cases; ++seed) {
        gLog.clear();
        Rng rng(seed);
        W *const sim = world.Begin(1, seed, rng);
        QueueSims(world, sim, rng);
        auto isBusy = [sim] { return !sim->mPendingSims.empty() || sim->mUpdateState != 0; };
        for (int step = 0; step < kMaxSteps && isBusy(); ++step) sim->RunUpdate(100, 0);
        const bool isStuck = isBusy();
        wantshape::Destroy(sim);
        if (!isStuck) continue;
        ctx.Fail("FlushUpdates seed %u: the queue is not empty after %d steps", seed, kMaxSteps);
        return false;
    }
    return true;
}

// The wait loop with the real update.
void TestFlush(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *);
    World world(ctx);
    const Steps steps(world);
    constexpr uint32_t kCases = 1000;
    if (!EndsInTime(ctx, world, kCases)) return;
    ForSeeds(ctx, world, "FlushUpdates", kCases, {{"budget 100"}, {"age 700"}, {"post"}}, [&](int, W *sim, Rng &rng) {
        QueueSims(world, sim, rng);
        wantshape::Call<Fn>(ctx, sim, 0x48d1e0, 0, nullptr);
        LogState("flushed", sim);
    });
}

void TestAgeUnusedMemories(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, uint32_t);
    World world(ctx);
    ForSeeds(ctx, world, "AgeUnusedMemories", 6000,
             {{"SetTransient 3 1"}, {"SetFulfilled 3 1"}, {"SetFulfilled 3 0"}, {"nothing to do"}}, [&](int side, W *sim, Rng &rng) {
                 constexpr int kMemories = 16; // the wants from there on are chain links
                 gCase.keepsStore = false;
                 const int16_t simId = kSimIds[rng() % kSims];
                 WantMemoryStore &store = *StoreOf(simId);
                 store.Construct();
                 for (int i = 0; i < kMemories; ++i)
                     if (rng() % 4)
                         store.byGuid[world.wants[i].guid].Append(
                             reinterpret_cast<ifaces::cITSWantInstance *>(static_cast<cITSWantInstance *>(&world.wants[i])));
                 for (int i = kMemories; i < kWants; ++i) {
                     FakeWant &link = world.wants[i];
                     if (i > kMemories && rng() % 3) link.parent = &world.wants[kMemories + rng() % static_cast<uint32_t>(i - kMemories)];
                     if (rng() % 5) AddLink(sim, link, world.wants[rng() % kMemories]);
                 }
                 for (uint32_t node = rng() % 5; node > 0; --node) {
                     WantRefList &links = sim->mOpenChainLinks[reinterpret_cast<const cITSWantNode *>(node * 16)];
                     for (uint32_t n = rng() % 6; n > 0; --n)
                         links.PushBack(static_cast<cITSWantInstance *>(&world.wants[kMemories + rng() % (kWants - kMemories)]));
                 }
                 for (int call = 0; call < 3; ++call) { // the second marks what the first did, and drops it
                     const size_t before = gLog.size();
                     const uint32_t argument = (rng() << 16) | static_cast<uint16_t>(simId);
                     if (side == 0) ctx.Original<Fn>(0x4921e0)(sim, argument);
                     else sim->AgeUnusedMemories(static_cast<int16_t>(argument));
                     if (gLog.size() == before + 1) Log("nothing to do"); // the store was asked for
                 }
                 store.Destruct();
             });
}

void TestCopyList(difftest::Context &ctx)
{
    using Fn = WantRefList *(__thiscall *)(WantRefList *, const WantRefList *);
    World world(ctx);
    ForSeeds(ctx, world, "WantRefList copy", 3000, {{"itself"}, {"to []"}}, [&](int side, W *, Rng &rng) {
        WantRefList lists[2];
        for (WantRefList &list : lists) {
            world.Fill(list, rng, rng() % 9);
            for (uint32_t drop = rng() % 3; drop > 0 && list.Size() != 0; --drop) // spare room
                if (rng() % 4 == 0) list.Clear();
        }
        const bool isSame = rng() % 6 == 0;
        if (isSame) Log("itself");
        WantRefList &to = lists[0];
        const WantRefList &from = isSame ? lists[0] : lists[1];
        WantRefList *const result = side == 0 ? ctx.Original<Fn>(0x485e10)(&to, &from) : &(to = from);
        Log("to %s", Tags(to).c_str());
        Log("from %s returned %d room %d", Tags(from).c_str(), result == &to, static_cast<int>(to.mEnd - to.mFirst));
        world.LogRefs();
    });
}

void TestReleaseContext(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(WantSimContext *);
    World world(ctx);
    ForSeeds(ctx, world, "WantSimContext release", 200, {{"release person"}, {"release neighbour"}}, [&](int side, W *, Rng &rng) {
        const int i = static_cast<int>(rng() % kSims);
        WantSimContext context;
        context.simId = kSimIds[i];
        if (rng() % 3) context.person = static_cast<ifaces::cITSPerson *>(&gPersons[i]);
        if (rng() % 3) context.neighbor = &gNeighbors[i];
        if (side == 0) ctx.Original<Fn>(0x257a90)(&context);
        else context.Destruct();
        Log("sim %d", context.simId);
        world.LogRefs();
        context.person = nullptr, context.neighbor = nullptr; // released already
    });
}

} // namespace wantfinale

DIFF_TEST(WantSimulator_RunUpdate, 0x4880b0) { wantfinale::TestRunUpdate(ctx); }
DIFF_TEST(WantSimulator_FlushRunsUpdates, 0x48d1e0) { wantfinale::TestFlush(ctx); }
DIFF_TEST(WantSimulator_AgeUnusedMemories, 0x4921e0) { wantfinale::TestAgeUnusedMemories(ctx); }
DIFF_TEST(WantRefList_CopyAssign, 0x485e10) { wantfinale::TestCopyList(ctx); }
DIFF_TEST(WantSimContext_Destruct, 0x257a90) { wantfinale::TestReleaseContext(ctx); }
