// Differential tests for the events, scores and slots of cTSWantSimulator (lane 261221an, src/ts/cTSWantSimulatorSlots.cpp).
//
// Side 0 is the original RVA on a simulator carrying copies of the game's vtables, side 1 ours on one carrying ours
// (tests/ts_want_simulator_shape.h). Below the function under test everything of the want system runs for real, the original's
// on side 0 and ours on side 1; the engine (globals, sims, objects, trees, tables, message server) is fakes with seeded
// answers. After every case the calls with an effect, the results, the words of every sim, all the simulator's lists and maps,
// the memories, every reference count and what is still allocated are compared.
//
// Narrowings (docs/verification.md):
//   - Plain getters have no side effects: how often each side asks is not compared, nor are temporary AddRef / Release pairs.
//     The final counts are.
//   - Person data are 16-bit words: what a caller leaves above them is not compared.
//   - Slot 25's "none" list is a static of each side: compared as "empty, and no category's list".
//   - RestoreSimWants (slot 7) is logged only; tests/ts_want_simulator.cpp has its own test.
//   - The generator of 0x487790 is seeded from the clock: a stand-in seeds it with the case's number on both sides.
//   - Slots 40 and 50 return nothing anyone reads.
//   - A want's SetId is logged only when it changes the id: the original clears the ids of a sim's wants twice in a row
//     (0x4963e0, then its caller 0x491140).
//   - As with real wants, an event matches only wants of its own definition; the original clears the matched slot in the list
//     (wants or fears) the want's definition names, ours in the list the event's names.
//   - The constructor leaves +0xb4, +0xbe and +0xcc as they were: WantSimSliceA_Create does not compare them.
#include "cas_body_part_system.h" // bpt::Env
#include "code_patch.h"
#include "difftest.h"
#include "rz_fixed_pool.h"
#include "ts_persist_world.h" // pworld::Patches
#include "ts_string_fake.h"
#include "ts_want_simulator_shape.h"

#include "game/game.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/BconTableStub.h"
#include "ifaces/GscObjectTableStub.h"
#include "ifaces/SimServiceCStub.h"
#include "ifaces/cIGZMessageServer2Stub.h"
#include "ifaces/cIGZPersistResourceManagerStub.h"
#include "ifaces/cITSBehaviorConstantsStub.h"
#include "ifaces/cITSBehaviorStub.h"
#include "ifaces/cITSDataTablesStub.h"
#include "ifaces/cITSGameStateControllerStub.h"
#include "ifaces/cITSGlobalsStub.h"
#include "ifaces/cITSNeighborManagerStub.h"
#include "ifaces/cITSNeighborStub.h"
#include "ifaces/cITSObjectSelectorStub.h"
#include "ifaces/cITSPersistSystemStub.h"
#include "ifaces/cITSPersonStub.h"
#include "ifaces/cITSPiecewiseFunctionStub.h"
#include "ifaces/cTSBehaviorStub.h"
#include "ifaces/cTSObjectStub.h"
#include "ifaces/cTSTreeSimStub.h"
#include "rz/RZFastFixedAllocators.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "simantics/BconTable.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "ts/cTSWantNode.h"
#include "ts/cTSWantSimulator.h"
#include "ts/cTSWantTreeManager.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

#include <malloc.h>

namespace wantslice {

using W = cTSWantSimulator;
using Rng = std::mt19937;

// ---- the log and the state ----
enum Op : int32_t {
    kMatchesEvent, kSetLocked, kSetId, kSetScore, kSetInfluence, kSetWantNode, kSetCheckState, kSetFulfilled, kSetTransient,
    kSetData, kSetAttribute, kSetLevel, kSetInfluenceWord, kPost, kRestore, kFindTree, kCallTree, kEvaluate, kHasEntry, kBoolEntry,
    kConstants, kConstant, kBcon, kBconValue, kArgument, kFindObject, kGroup, kGetResource, kGetString, kAge,
};
using Words = std::vector<int32_t>;
std::vector<Words> gLog;
template <class... A> void Log(Op op, A... args)
{
    difftest::NotCounted untracked;
    gLog.push_back({static_cast<int32_t>(op), static_cast<int32_t>(args)...});
}
uint32_t CountOf(Op op)
{
    return static_cast<uint32_t>(std::count_if(gLog.begin(), gLog.end(), [op](const Words &words) { return words[0] == op; }));
}

struct State {
    std::vector<int64_t> words;
    template <class... A> void Put(A... values)
    {
        difftest::NotCounted untracked;
        (words.push_back(static_cast<int64_t>(values)), ...);
    }
};

uint32_t gSeed;
// A seeded answer about a pair, the same on both sides however often it is asked.
uint32_t Answer(uint32_t salt, uint32_t a, uint32_t b = 0)
{
    uint32_t h = gSeed * 0x9e3779b1u ^ salt * 0x85ebca6bu ^ a * 0xc2b2ae35u ^ b * 0x27d4eb2fu;
    h ^= h >> 15, h *= 0x2c1b3c6du, h ^= h >> 12, h *= 0x297a2d39u, h ^= h >> 15;
    return h;
}
bool Relation(uint32_t salt, uint32_t a, uint32_t b, uint32_t oneIn) { return Answer(salt, a, b) % oneIn == 0; }

[[noreturn]] void NotAFake(const char *iface, const char *slot)
{
    std::fprintf(stderr, "wantslice: %s::%s called\n", iface, slot);
    std::fflush(stderr);
    std::abort();
}
#define WANTSLICE_UNASKED [[noreturn]] void Unasked(const char *iface, const char *slot) const { NotAFake(iface, slot); }

// ---- the want system's own interfaces ----

struct FakeDefinition : cITSWantDefinition {
    int32_t refs = 1;
    uint32_t id = 0, flags = 0, rule = 0, level = 0;
    int32_t score = 0, influence = 0;
    uint8_t fear = 0;
    cRZString check{""}, feedback{""}, simArray{""}, name{"n"};
    cGZPersistResourceKey icons[2] = {};
    uint32_t missingString = 0; // the first text that answers '#...'

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return static_cast<uint32_t>(++refs); }
    uint32_t Release() override { return static_cast<uint32_t>(--refs); }
    uint32_t GetId() override { return id; }
    cRZString *GetName() override { return &name; }
    cRZString *GetCategory() override { return &name; }
    int32_t GetScore() override { return score; }
    int32_t GetInfluence() override { return influence; }
    uint8_t IsFear() override { return fear; }
    uint32_t GetLevel() override { return level; }
    cGZPersistResourceKey *GetPrimaryIcon() override { return &icons[0]; }
    cGZPersistResourceKey *GetSecondaryIcon() override { return &icons[1]; }
    void GetString(uint32_t index, cIGZString *out) override
    {
        Log(kGetString, id, index, out->Strlen());
        const cRZString text(index == missingString ? "#missing" : index % 2 ? "" : "text");
        out->Copy(text);
    }
    cRZString *GetCheckTree() override { return &check; }
    cRZString *GetFeedbackTree() override { return &feedback; }
    cRZString *GetSimArrayTree() override { return &simArray; }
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
    uint8_t visible = 1;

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
    uint32_t GetId() override { return 0; }
    cITSWantNode *GetParent() override { return nullptr; }
    WantNodeList *GetChildren() override { return &children; }
    int32_t GetDepth() override { return 0; }
    cITSWantDefinition *GetDefinition() override { return definition; }
    uint32_t GetSubjectType() override { return 0; }
    uint32_t GetObjectField() override { return 0; }
    uint32_t GetIntegerField() override { return 0; }
    uint8_t IsVisible() override { return visible; }
    uint8_t InheritsSubject() override { return 0; }
    uint8_t Regenerates() override { return 0; }
    int32_t GetLifetime() override { return 0; }
    int32_t GetAdFrequency() override { return 0; }
    int32_t GetScore() override { return 0; }
    int32_t GetInfluence() override { return 0; }
    void GetScoreRange(int32_t *, int32_t *) override {}
    bool HasFactor(int32_t) override { return false; }
    uint8_t IsSuperZero(int32_t) override { return 0; }
    int32_t GetWeight(int32_t) override { return 0; }
    bool GetAgeFlag(int32_t) override { return false; }
    bool GetAspirationFlag(int32_t) override { return false; }
    bool GetPersonalityFlag(int32_t) override { return false; }
    bool GetPersonDataRange(int32_t *, int32_t *) override { return false; }
    bool GetAspirationScoreRange(int32_t *, int32_t *) override { return false; }
    bool GetMoodRange(int32_t *, int32_t *) override { return false; }
    bool GetRelationshipRange(int32_t *, int32_t *) override { return false; }
    int32_t GetPersonDataIndex() override { return 0; }
    bool Matches(void *) override { return false; }
};

struct FakeWant : cITSWantInstance {
    int32_t tag = 0, refs = 1;
    FakeDefinition *definition = nullptr;
    FakeNode *node = nullptr;
    WantInstanceParam param{};
    uint32_t paramGuid = 0, id = 0;
    int16_t paramSim = 0;
    int32_t score = 0, influence = 0, checkState = 0;
    bool locked = false, fulfilled = false, transient = false;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return static_cast<uint32_t>(++refs); }
    uint32_t Release() override { return static_cast<uint32_t>(--refs); }
    bool Equals(cITSWantInstance *) override { return false; }
    bool MatchesEvent(const cTSWantInstance *event) override
    {
        Log(kMatchesEvent, tag, event->mSimId, event->mGuid, event->mParam.kind, event->mParam.value, event->mParam.extra);
        // Like the real one, only an event of its own definition; the original clears the slot in the list that names.
        return event->mGuid == definition->id && !Relation(2, static_cast<uint32_t>(tag), event->mParam.kind, 3);
    }
    bool IsMoreGeneralThan(cITSWantInstance *) override { return false; }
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
    cITSWantInstance *GetParentInstance() override { return nullptr; }
    bool IsLocked() override { return locked; }
    bool HasId() override { return id != 0; }
    uint32_t GetId() override { return id; }
    float GetWeight() override { return 0.0f; }
    int32_t GetCheckState() override { return checkState; }
    bool IsFulfilled() override { return fulfilled; }
    bool IsTransient() override { return transient; }
    void SetLocked(bool value) override { Log(kSetLocked, tag, value), locked = value; }
    void SetParamSimId(int16_t) override {}
    void SetSimId(int16_t) override {}
    void SetId(uint32_t value) override // the original resets a sim's wants twice in a row; the second time changes nothing
    {
        if (id != value) Log(kSetId, tag, value);
        id = value;
    }
    void SetWeight(float) override {}
    void SetScore(int32_t value) override { Log(kSetScore, tag, value), score = value; }
    void SetInfluence(int32_t value) override { Log(kSetInfluence, tag, value), influence = value; }
    void SetWantNode(cITSWantNode *) override { Log(kSetWantNode, tag); }
    void ClearParentInstance() override {}
    void SetCheckState(int32_t state) override { Log(kSetCheckState, tag, state), checkState = state; }
    void SetFulfilled(bool value) override { Log(kSetFulfilled, tag, value), fulfilled = value; }
    void SetTransient(bool value) override { Log(kSetTransient, tag, value), transient = value; }
};

struct FakeTrees : cITSWantTreeManager {
    WantTreeRefMap trees, definitions;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    cIGZUnknown *GetDefinition(uint32_t guid) override
    {
        const auto found = definitions.find(guid);
        return found == definitions.end() ? nullptr : found->second.Get();
    }
    WantTreeRefMap *GetTrees() override { return &trees; }
    WantTreeRefMap *GetDefinitions() override { return &definitions; }
    bool LoadTreesFromFile(uint32_t) override { return false; }
    bool Reload() override { return false; }
};

// ---- the engine ----

// What the engine answers in a case.
struct EngineState {
    bool hasObject, hasHolder, hasArray, controller;
    int32_t targetCount;
    int16_t argument, factor, tableFactor;
};
EngineState gEngine;

struct FakeTreeSim : ifaces::cTSTreeSimStub<FakeTreeSim> {
    WANTSLICE_UNASKED
    uint8_t CallTree(ifaces::TreeOwner *owner, uint32_t objectId, uint32_t treeId, uint32_t otherId, uint32_t mode, uint16_t *arguments,
                     uint32_t result, uint32_t flag) override;
};
struct FakeSelector : ifaces::cITSObjectSelectorStub<FakeSelector> {
    WANTSLICE_UNASKED
    void *GetBehavior() override;
};
struct FakeConstants : ifaces::cITSBehaviorConstantsStub<FakeConstants> {
    int32_t refs = 1;
    WANTSLICE_UNASKED
    uint32_t Release() override { return static_cast<uint32_t>(--refs); }
    int16_t GetConstant(uint32_t index) override
    {
        Log(kConstant, index);
        return gEngine.factor;
    }
};
struct FakeSimBehavior : ifaces::cITSBehaviorStub<FakeSimBehavior> { // a sim's own
    WANTSLICE_UNASKED
    uint32_t GetConstants(uint32_t id, uint32_t iid, void *out) override;
};
struct FakeObject : ifaces::cTSObjectStub<FakeObject> { // the want object, the object with the sim array, a sim's object
    int32_t refs = 1;
    WANTSLICE_UNASKED
    uint32_t AddRef() override { return static_cast<uint32_t>(++refs); }
    uint32_t Release() override { return static_cast<uint32_t>(--refs); }
    ifaces::cTSTreeSim *GetTreeSim() override;
    uint16_t GetObjectId() override { return 0x8123; }
    int16_t GetArgument(uint32_t index) override
    {
        Log(kArgument, index);
        return gEngine.argument;
    }
    ifaces::TokenObjectInfo *GetObjectInfo() override;
    int32_t GetCinematicTargetCount() override { return gEngine.targetCount; }
    void *GetCinematicTarget(int32_t index) override;
};
struct FakeWantBehavior : ifaces::cTSBehaviorStub<FakeWantBehavior> { // of the want object's definition
    int32_t refs = 1;
    WANTSLICE_UNASKED
    void vf1_cTSBehavior() override { ++refs; }
    void vf2_cTSBehavior() override { --refs; }
    uint32_t FindTree(void *name, uint8_t skipGlobal, uint8_t skipSemiGlobal) override
    {
        const std::string &text = static_cast<const cRZString *>(name)->mString;
        Log(kFindTree, text[0], text.size(), skipGlobal, skipSemiGlobal);
        if (Relation(10, static_cast<uint32_t>(text.size()), static_cast<uint32_t>(text[0]), 10)) return 0x70000;
        return 0x70000 | (text[0] == 'C' ? 0x1000 : text[0] == 'F' ? 0x2000 : 0x3000) | static_cast<uint32_t>(text.size());
    }
};

struct FakePerson : ifaces::cITSPersonStub<FakePerson> {
    int32_t tag = 0, refs = 1;
    int16_t data[0x100] = {};
    WANTSLICE_UNASKED
    uint32_t AddRef() override { return static_cast<uint32_t>(++refs); }
    uint32_t Release() override { return static_cast<uint32_t>(--refs); }
    ifaces::cTSObject *GetSimObject() override;
    uint16_t GetPersonData(uint32_t field, uint32_t) override { return static_cast<uint16_t>(data[field]); }
    void SetPersonData(uint32_t field, uint32_t value, uint32_t flag) override
    {
        Log(kSetData, tag, field, static_cast<int16_t>(value), static_cast<uint8_t>(flag));
        data[field] = static_cast<int16_t>(value);
    }
    uint16_t *GetPersonDataTable() override { return reinterpret_cast<uint16_t *>(data); }
    uint32_t GetMappedAgeStage() override { return static_cast<uint32_t>(data[0x3a]) % 8; }
    void SetMirroredDataB0(uint32_t value) override
    {
        Log(kSetLevel, tag, value);
        data[0xb0] = static_cast<int16_t>(value);
    }
    void SetMirroredDataB2(uint32_t value) override
    {
        Log(kSetInfluenceWord, tag, value);
        data[0xb2] = static_cast<int16_t>(value);
    }
};
struct FakeNeighbor : ifaces::cITSNeighborStub<FakeNeighbor> {
    int32_t tag = 0, refs = 1;
    int16_t id = 0;
    int16_t data[0x100] = {};
    WANTSLICE_UNASKED
    void vf1_cITSNeighbor() override { ++refs; }
    void vf2_cITSNeighbor() override { --refs; }
    uint16_t GetId() override { return static_cast<uint16_t>(id); }
    ifaces::cITSDataTables *GetDataTables(uint8_t which) override;
    uint32_t GetPersonDataId() override { return 0x90000000u + static_cast<uint32_t>(tag); }
    uint16_t GetAttribute(int32_t field) override { return static_cast<uint16_t>(data[field]); }
    void SetAttribute(int32_t field, uint16_t value) override
    {
        Log(kSetAttribute, tag, field, static_cast<int16_t>(value));
        data[field] = static_cast<int16_t>(value);
    }
    uint16_t *GetAttributeBlock(uint8_t) override { return reinterpret_cast<uint16_t *>(data); }
};
struct FakeDataTables : ifaces::cITSDataTablesStub<FakeDataTables> {
    WANTSLICE_UNASKED
    bool HasEntry(uint32_t table, const void *key) override
    {
        uint32_t words[2]; // DataTableValue: the kind byte, the payload (the fake pool's handle: the text's length)
        std::memcpy(words, key, sizeof words);
        Log(kHasEntry, table, words[0] & 0xff, words[1]);
        return Answer(11, 0) % 4 != 0;
    }
    bool GetBoolEntry(uint32_t table, const char *key) override
    {
        Log(kBoolEntry, table, std::strlen(key));
        return Answer(12, 0) % 4 != 0;
    }
};

constexpr int kSims = 5;
constexpr int16_t kSimIds[kSims] = {3, 7, -5, 0x1234, 40};
struct FakeNeighborManager : ifaces::cITSNeighborManagerStub<FakeNeighborManager> {
    WANTSLICE_UNASKED
    ifaces::cITSNeighbor *GetNeighbor(int32_t id, uint8_t includeAll) override;
};
struct FakeObjectTable : ifaces::GscObjectTableStub<FakeObjectTable> {
    WANTSLICE_UNASKED
    void *FindObject(int32_t id) override;
    ifaces::cTSObject *FindObjectWithGuid(uint32_t guid) override;
    void *FindObjectByHandle(uint32_t handle) override;
};
struct FakeController : ifaces::cITSGameStateControllerStub<FakeController> {
    WANTSLICE_UNASKED
    bool IsBuildModeOnly() override { return false; }
};
struct FakeGlobals : ifaces::cITSGlobalsStub<FakeGlobals> {
    WANTSLICE_UNASKED
    ifaces::cITSWantSimulator *GetWantFearService() override;
    ifaces::cITSNeighborManager *GetNeighborManager() override;
    ifaces::cITSGameStateController *GetGameStateController() override;
    ifaces::GscObjectTable *GetObjectTable() override;
};
struct FakeServices : ifaces::SimServiceCStub<FakeServices> {
    WANTSLICE_UNASKED
    uint32_t MapAgeStage(int32_t age) override
    {
        Log(kAge, age);
        return static_cast<uint32_t>(age) % 8;
    }
};
struct FakeBconTable : ifaces::BconTableStub<FakeBconTable> {
    int32_t refs = 1;
    WANTSLICE_UNASKED
    void vf1_BconTable() override { ++refs; }
    void vf2_BconTable() override { --refs; }
    int16_t GetValue(uint32_t index) override
    {
        Log(kBconValue, index);
        return gEngine.tableFactor;
    }
};
struct FakeCurve : ifaces::cITSPiecewiseFunctionStub<FakeCurve> {
    int32_t refs = 1;
    WANTSLICE_UNASKED
    void vf1_cITSPiecewiseFunction() override { ++refs; }
    void vf2_cITSPiecewiseFunction() override { --refs; }
    float Evaluate(float x) override
    {
        Log(kEvaluate, std::bit_cast<int32_t>(x));
        return static_cast<float>(static_cast<int32_t>(Answer(13, static_cast<uint32_t>(x)) % 400) - 40) / 4.0f;
    }
};
struct FakeMessageServer : ifaces::cIGZMessageServer2Stub<FakeMessageServer> {
    WANTSLICE_UNASKED
    bool MessagePost(void *message, bool urgent) override;
};
struct FakePersistSystem : ifaces::cITSPersistSystemStub<FakePersistSystem> {
    WANTSLICE_UNASKED
    uint32_t GetGroupIdForPathChars(const char *path) override
    {
        Log(kGroup, path[0], std::strlen(path));
        return 0x7f001122;
    }
};
struct FakeIcon : cIGZUnknown {
    int32_t refs = 1;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return static_cast<uint32_t>(++refs); }
    uint32_t Release() override { return static_cast<uint32_t>(--refs); }
};
struct FakeResources : ifaces::cIGZPersistResourceManagerStub<FakeResources> {
    WANTSLICE_UNASKED
    uint8_t GetResource(const void *key, uint32_t interfaceId, void **out, int32_t loadFlags, uint32_t reserved) override;
};

FakeTreeSim gTreeSim;
FakeSelector gSelector;
FakeConstants gConstants;
FakeSimBehavior gSimBehavior;
FakeObject gWantObject, gHolder, gSimObject;
FakeWantBehavior gBehavior;
FakePerson gPersons[kSims];
FakeNeighbor gNeighbors[kSims];
bool gHasNeighbor[kSims], gIsLive[kSims];
FakeDataTables gDataTables;
FakeNeighborManager gNeighborManager;
FakeObjectTable gObjectTable;
FakeController gController;
FakeGlobals gGlobals;
FakeServices gServices;
FakeBconTable gBconTable;
FakeCurve gCurve;
FakeMessageServer gServer;
FakePersistSystem gPersist;
FakeIcon gIcon;
FakeResources gResources;
WantSimIdList *gSimArray;
W *gSim;

uint8_t FakeTreeSim::CallTree(ifaces::TreeOwner *owner, uint32_t objectId, uint32_t treeId, uint32_t otherId, uint32_t mode,
                              uint16_t *arguments, uint32_t result, uint32_t flag)
{
    const auto tree = static_cast<uint16_t>(treeId);
    const int count = tree < 0x2000 ? 8 : tree < 0x3000 ? 15 : 4;
    Log(kCallTree, static_cast<void *>(owner) == &gBehavior, static_cast<uint16_t>(objectId), tree, static_cast<uint16_t>(otherId),
        mode, static_cast<uint16_t>(result), static_cast<uint8_t>(flag));
    uint32_t mix = 0;
    for (int i = 0; i < count; ++i) Log(kCallTree, i, arguments[i]), mix = mix * 31 + arguments[i];
    return tree >= 0x3000 ? Answer(14, 0) % 8 != 0 : Answer(15, mix) % 3 != 0;
}
void *FakeSelector::GetBehavior() { return static_cast<ifaces::cITSBehavior *>(&gSimBehavior); }
uint32_t FakeSimBehavior::GetConstants(uint32_t id, uint32_t iid, void *out)
{
    Log(kConstants, id, iid, *static_cast<void **>(out) == nullptr);
    ++gConstants.refs;
    *static_cast<ifaces::cITSBehaviorConstants **>(out) = &gConstants;
    return 1;
}
ifaces::cTSTreeSim *FakeObject::GetTreeSim() { return &gTreeSim; }
ifaces::TokenObjectInfo *FakeObject::GetObjectInfo()
{
    return reinterpret_cast<ifaces::TokenObjectInfo *>(static_cast<ifaces::cITSObjectSelector *>(&gSelector));
}
void *FakeObject::GetCinematicTarget(int32_t index)
{
    Log(kArgument, index, 1);
    return gEngine.hasArray ? gSimArray : nullptr;
}
ifaces::cTSObject *FakePerson::GetSimObject() { return &gSimObject; }
ifaces::cITSDataTables *FakeNeighbor::GetDataTables(uint8_t which)
{
    Log(kHasEntry, which);
    return &gDataTables;
}
ifaces::cITSNeighbor *FakeNeighborManager::GetNeighbor(int32_t id, uint8_t)
{
    for (int i = 0; i < kSims; ++i)
        if (gHasNeighbor[i] && static_cast<int16_t>(id) == kSimIds[i]) return &gNeighbors[i];
    return nullptr;
}
void *FakeObjectTable::FindObject(int32_t id)
{
    Log(kFindObject, static_cast<int16_t>(id));
    return gEngine.hasHolder ? static_cast<ifaces::cTSObject *>(&gHolder) : nullptr;
}
ifaces::cTSObject *FakeObjectTable::FindObjectWithGuid(uint32_t guid)
{
    Log(kFindObject, guid, 1);
    return gEngine.hasObject ? &gWantObject : nullptr;
}
void *FakeObjectTable::FindObjectByHandle(uint32_t handle)
{
    const uint32_t i = handle - 0x90000000u;
    return i < kSims && gIsLive[i] ? static_cast<ifaces::cITSPerson *>(&gPersons[i]) : nullptr;
}
ifaces::cITSWantSimulator *FakeGlobals::GetWantFearService() { return reinterpret_cast<ifaces::cITSWantSimulator *>(gSim); }
ifaces::cITSNeighborManager *FakeGlobals::GetNeighborManager() { return &gNeighborManager; }
ifaces::cITSGameStateController *FakeGlobals::GetGameStateController() { return &gController; }
ifaces::GscObjectTable *FakeGlobals::GetObjectTable() { return &gObjectTable; }
bool FakeMessageServer::MessagePost(void *message, bool urgent)
{
    auto *const m = static_cast<cIGZMessage2Standard *>(message);
    const void *const about = m->GetIGZUnknown();
    int32_t who = about ? -2 : -1;
    for (int i = 0; i < kSims; ++i)
        if (about == static_cast<ifaces::cITSPerson *>(&gPersons[i])) who = i;
    Log(kPost, m->GetType(), who, m->HasIGZUnknown(), m->HasData1(), m->GetData1(), m->HasData2(), m->GetData2(), m->HasData3(),
        m->HasData4(), m->HasString(), m->HasExtra(), urgent);
    return true;
}
uint8_t FakeResources::GetResource(const void *key, uint32_t interfaceId, void **out, int32_t loadFlags, uint32_t reserved)
{
    uint32_t words[4];
    std::memcpy(words, key, sizeof words);
    Log(kGetResource, words[0], words[1], words[2], words[3], interfaceId, *out == nullptr, loadFlags, reserved);
    if (Relation(16, words[2], 0, 3)) return 0;
    ++gIcon.refs;
    *out = &gIcon;
    return 1;
}

// ---- stand-ins ----
void *__cdecl StandServer() { return static_cast<ifaces::cIGZMessageServer2 *>(&gServer); }
void *__cdecl StandResources() { return static_cast<ifaces::cIGZPersistResourceManager *>(&gResources); }
uint8_t __cdecl StandBcon(uint32_t instance, uint32_t interfaceId, void **table)
{
    Log(kBcon, instance, interfaceId, *table == nullptr);
    ++gBconTable.refs;
    *table = static_cast<ifaces::BconTable *>(&gBconTable);
    return 1;
}
cRZRandomSuper *__fastcall StandRandom(cRZRandomSuper *self, void *, uint32_t seed)
{
    self->Seed(seed == 0xffffffffu ? gSeed + 1 : 5);
    return self;
}
void *__cdecl StandMalloc(uint32_t bytes) { return ::operator new(bytes); }
void __cdecl StandFree(void *block) { ::operator delete(block); }
uint32_t __fastcall SlotRestore(W *, void *, uint32_t simId)
{
    Log(kRestore, static_cast<int16_t>(simId));
    return 1;
}

// The string pool of the data table values: a text's handle is its length.
struct FakePool {
    void **vt;
};
uint32_t __fastcall PoolIntern(FakePool *, void *, const char *text) { return static_cast<uint32_t>(std::strlen(text)); }
void __fastcall PoolRelease(FakePool *, void *, uint32_t) {}
struct FakeCommon {
    void **vt;
    FakePool *pool;
};
void *__fastcall CommonPool(FakeCommon *self, void *) { return self->pool; }

// A word of the image for as long as the scope lasts.
class CellScope {
public:
    CellScope(difftest::Context &ctx, uint32_t rva, uint32_t value) : mCell(ctx.image.At<uint32_t>(rva)), mSaved(*mCell)
    {
        *mCell = value;
    }
    CellScope(difftest::Context &ctx, uint32_t rva, void *value) : CellScope(ctx, rva, reinterpret_cast<uint32_t>(value)) {}
    ~CellScope() { *mCell = mSaved; }
    CellScope(const CellScope &) = delete;
    CellScope &operator=(const CellScope &) = delete;

private:
    uint32_t *mCell;
    uint32_t mSaved;
};

// The instance pool 0x1015d58 on pages of ours, never reused within a case.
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
    int32_t Live() const // blocks handed out and not given back
    {
        int32_t live = 0;
        for (uint32_t i = 0; i < mUsed; ++i) live += static_cast<int32_t>(PageAt(i)->used & 0xffff);
        return live;
    }

private:
    static constexpr uint32_t kPages = 32, kPage = 0x1000, kBlocks = 68, kBlock = 0x3c;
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
        PoolScope *const s = sActive;
        if (s->mUsed == kPages) std::abort(); // the cases are far smaller
        RZFixedPage *const page = s->PageAt(s->mUsed++);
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
constexpr int kDefinitions = 7, kNodes = 24, kWants = 48;
constexpr int32_t kStages = 8;

struct World {
    difftest::Context &ctx;
    bpt::Env env;
    pworld::Patches patches;
    PoolScope pool;
    void *poolVt[8] = {};
    void *commonVt[24] = {};
    FakePool stringPool{poolVt};
    FakeCommon common{commonVt, &stringPool};
    CellScope globalsCell, servicesCell, persistCell, commonCell, stringPoolCell, stringPoolGuard, noneGuard;
    std::unique_ptr<FakeDefinition[]> definitions{new FakeDefinition[kDefinitions]};
    std::unique_ptr<FakeNode[]> nodes{new FakeNode[kNodes]};
    std::unique_ptr<FakeWant[]> wants{new FakeWant[kWants]};
    FakeTrees trees;
    alignas(8) unsigned char simBuffer[sizeof(W)];

    explicit World(difftest::Context &c)
        : ctx(c), env(c), pool(c), globalsCell(c, 0x10cc288, static_cast<ifaces::cITSGlobals *>(&gGlobals)),
          servicesCell(c, 0x10cc290, static_cast<ifaces::SimServiceC *>(&gServices)),
          persistCell(c, 0x10faf6c, static_cast<ifaces::cITSPersistSystem *>(&gPersist)), commonCell(c, 0x10faf64, &common),
          stringPoolCell(c, 0x10fc59c, &stringPool), stringPoolGuard(c, 0x10fc5a0, 0x80000000u),
          noneGuard(c, 0x10daaa0, 0x80000000u) // slot 25's static: built (it is zeros), its atexit not wanted
    {
        poolVt[6] = reinterpret_cast<void *>(&PoolIntern), poolVt[7] = reinterpret_cast<void *>(&PoolRelease);
        commonVt[20] = reinterpret_cast<void *>(&CommonPool);
        patches.Heap();
        patches.Both(0x1be3b0, &RZMemory::Malloc, &StandMalloc);
        patches.Both(0x1be3a1, &RZMemory::Free, &StandFree);
        patches.Both(0x9c5a89, &GetCachedMessageServer, &StandServer);
        patches.Both(0x20deb5, &GetCachedPersistResourceManager, &StandResources);
        patches.Both(0x54a770, &GetBconTable, &StandBcon);
        patches.Both(0x1b8bde, &cRZRandomSuper::Construct, &StandRandom);
        wantshape::ClearPatches();
        wantshape::gPatch[0][7] = reinterpret_cast<void *>(&SlotRestore);
    }
    ~World()
    {
        wantshape::ClearPatches();
        wantshape::gRoute = 0;
        gSim = nullptr;
    }

    static int32_t Below(Rng &rng, int32_t from, int32_t to) // from <= x < to
    {
        return from + static_cast<int32_t>(rng() % static_cast<uint32_t>(to - from));
    }
    static int16_t Word(Rng &rng, int32_t low, int32_t high) // mostly in the range, at times anything
    {
        return static_cast<int16_t>(rng() % 12 ? Below(rng, low, high) : static_cast<int32_t>(rng()));
    }

    void FillPersonData(int16_t (&data)[0x100], Rng &rng)
    {
        std::memset(data, 0, sizeof data);
        data[0x3a] = static_cast<int16_t>(rng() % 24);
        data[0xa0] = Word(rng, -100, 101);
        data[0xa1] = Word(rng, 0, 3000);
        data[0xa2] = Word(rng, -1200, 1800);
        data[0xb0] = Word(rng, -1, 6);
        data[0xb1] = Word(rng, 0, 30);
        data[0xb2] = Word(rng, -10, 100);
        data[0xba] = rng() % 10 ? 0 : 1;
        data[0xc1] = rng() % 6 ? 0 : static_cast<int16_t>(1 + rng() % 0x8001);
    }

    // Both sides start here with the same seed.
    W *Begin(int side, uint32_t seed, Rng &rng)
    {
        wantshape::gRoute = side;
        gSeed = seed;
        pool.Reset();
        gEngine = {rng() % 8 != 0, rng() % 8 != 0, rng() % 8 != 0, true, static_cast<int32_t>(rng() % 5) - 1,
                   static_cast<int16_t>(rng()), static_cast<int16_t>(rng() % 5), static_cast<int16_t>(rng() % 5)};
        gConstants.refs = gBehavior.refs = gBconTable.refs = gCurve.refs = gIcon.refs = 1;
        for (FakeObject *object : {&gWantObject, &gHolder, &gSimObject}) object->refs = 1;
        for (int i = 0; i < kSims; ++i) {
            gHasNeighbor[i] = rng() % 10 != 0;
            gIsLive[i] = rng() % 3 != 0;
            gPersons[i].tag = gNeighbors[i].tag = i;
            gPersons[i].refs = gNeighbors[i].refs = 1;
            gNeighbors[i].id = kSimIds[i];
            FillPersonData(gPersons[i].data, rng);
            FillPersonData(gNeighbors[i].data, rng);
        }
        for (int i = 0; i < kDefinitions; ++i) {
            FakeDefinition &d = definitions[i];
            d.id = 0x100u + static_cast<uint32_t>(i) * (i & 1 ? 0x70000001u : 0x10003u); // both signs
            d.flags = rng() % 6 ? 3 : 4;                                                  // mOptionMask is 1 or 2
            d.rule = 3 + rng() % 3;
            d.level = rng() % 3;
            d.score = Below(rng, -2000, 4000), d.influence = Below(rng, -4, 8);
            d.fear = rng() % 3 == 0 ? static_cast<uint8_t>(1 + rng() % 255) : 0;
            const std::string tail(static_cast<size_t>(i), 'x');
            d.check.mString.assign(rng() % 3 ? "CT" + tail : "");
            d.feedback.mString.assign(rng() % 5 ? "FT" + tail : "");
            d.simArray.mString.assign(rng() % 3 == 0 ? "ST" + tail : "");
            for (cGZPersistResourceKey &icon : d.icons) icon = {rng() % 8, rng() % 8, rng() % 4 ? 1 + rng() % 90 : 0, rng() % 3};
            d.missingString = rng() % 7;
            d.refs = 1;
            trees.definitions[d.id] = static_cast<cIGZUnknown *>(&d);
        }
        for (int i = 0; i < kNodes; ++i) {
            FakeNode &n = nodes[i];
            n.tag = 500 + i, n.refs = 1;
            n.definition = &definitions[rng() % kDefinitions];
            n.visible = rng() % 3 ? static_cast<uint8_t>(1 + rng() % 255) : 0;
        }
        for (int i = 0; i < kWants; ++i) {
            FakeWant &w = wants[i];
            w.tag = i, w.refs = 1;
            w.node = rng() % 4 ? &nodes[rng() % kNodes] : nullptr;
            w.definition = &definitions[rng() % kDefinitions];
            w.param.kind = rng() % 7;
            w.param.value = rng() % 3 ? rng() % 3 : 0u - rng() % 3;
            w.param.extra = static_cast<int16_t>(rng() % 5 - 2);
            w.paramGuid = rng(), w.paramSim = static_cast<int16_t>(rng());
            w.id = rng() % 2 ? rng() % 100 : 0;
            w.score = Below(rng, -900, 3000), w.influence = Below(rng, -3, 6);
            w.checkState = 7;
            w.locked = rng() % 5 == 0, w.fulfilled = rng() % 2 != 0, w.transient = rng() % 4 == 0;
        }

        std::memset(simBuffer, 0x5c, sizeof simBuffer);
        gSim = wantshape::Construct(simBuffer);
        gSim->mPaused = rng() % 10 == 0;
        gSim->mOptionMask = rng() % 2 ? 1 : 2;
        gSim->mTick = 50 + rng() % 100;
        gSim->mDefinitions.object = static_cast<cITSWantTreeManager *>(&trees);
        if (rng() % 10) ++gBehavior.refs, gSim->mWantDefRecordObject.object = static_cast<ifaces::cTSBehavior *>(&gBehavior);
        if (rng() % 2) ++gCurve.refs, gSim->mInfluenceCurve.object = static_cast<ifaces::cITSPiecewiseFunction *>(&gCurve);
        for (int32_t key : {0, 1, 2, -1})
            if (rng() % 4) gSim->mMap84[key] = static_cast<int32_t>(rng() % 4) - 1;
        for (int32_t stage = 0; stage < kStages; ++stage) {
            if (rng() % 10 == 0) continue; // no table
            std::vector<int32_t> &table = gSim->mLevelTables[stage];
            const uint32_t sizes[] = {0, 1, 6, 7, 7, 7, 7, 8};
            int32_t value = rng() % 6 ? Below(rng, -30000, -2000) : Below(rng, 1, 3000); // at times all above 0
            for (uint32_t i = sizes[rng() % 8]; i > 0; --i) table.push_back(value), value += Below(rng, 1, 14000);
        }
        for (const int16_t id : kSimIds) {
            if (rng() % 6) FillList(gSim->mWants[id], rng, rng() % 7, 5);
            if (rng() % 6) FillList(gSim->mFears[id], rng, rng() % 5, 5);
            if (rng() % 3 == 0) FillList(gSim->mMap50[id], rng, rng() % 5, 5);
            if (rng() % 3 == 0) FillList(gSim->mMap58[id], rng, rng() % 5, 5);
            if (rng() % 3) {
                FakeWant &want = wants[rng() % kWants];
                ++want.refs, gSim->mLifetimeWants[id].object = static_cast<cITSWantInstance *>(&want);
            }
            if (rng() % 2) gSim->mMap48[id] = static_cast<int16_t>(Word(rng, -2, 6));
            if (rng() % 3 == 0) gSim->mPendingSims[id] = static_cast<int32_t>(rng() % 6);
            if (rng() % 3) AddStore(id, rng);
        }
        return gSim;
    }
    // `list` with `count` entries, one in `nullOneIn` empty (0: none).
    void FillList(WantRefList &list, Rng &rng, uint32_t count, uint32_t nullOneIn)
    {
        for (uint32_t i = 0; i < count; ++i)
            list.PushBack(nullOneIn && rng() % nullOneIn == 0 ? nullptr : static_cast<cITSWantInstance *>(&wants[rng() % kWants]));
    }
    void AddStore(int16_t id, Rng &rng)
    {
        auto *const store = static_cast<WantMemoryStore *>(::operator new(sizeof(WantMemoryStore)));
        store->Construct();
        store->lastTick = 40 + rng() % 40, store->nextId = Below(rng, 0, 200);
        for (uint32_t i = rng() % 6; i > 0; --i) {
            FakeWant &want = wants[rng() % kWants];
            store->byGuid[want.definition->id].Append(
                reinterpret_cast<ifaces::cITSWantInstance *>(static_cast<cITSWantInstance *>(&want)));
        }
        gSim->mMemoryStores[id] = store;
    }

    void PutWant(State &s, void *object) const
    {
        auto *const want = static_cast<cITSWantInstance *>(object);
        const auto *const fake = static_cast<const FakeWant *>(want);
        if (!want) s.Put(-1);
        else if (fake >= wants.get() && fake < wants.get() + kWants) s.Put(fake->tag);
        else {
            const auto *const made = static_cast<const cTSWantInstance *>(want);
            s.Put(-2, made->mRefCount, made->mSimId, made->mGuid, made->mParam.kind, made->mParam.value, made->mParam.extra,
                  made->mWantNode ? static_cast<FakeNode *>(made->mWantNode)->tag : 0, made->mParentInstance != nullptr, made->mId,
                  made->mScore, made->mInfluence, made->mFlags);
        }
    }
    void PutList(State &s, const WantRefList &list) const
    {
        s.Put(list.Size());
        for (void **it = list.mFirst; it != list.mLast; ++it) PutWant(s, *it);
    }
    void PutLists(State &s, const std::map<int16_t, WantRefList> &lists) const
    {
        s.Put(lists.size());
        for (const auto &[id, list] : lists) s.Put(id), PutList(s, list);
    }
    // Everything the simulator holds that the functions write, and the sims' words.
    void PutSim(State &s) const
    {
        PutLists(s, gSim->mWants), PutLists(s, gSim->mFears), PutLists(s, gSim->mMap50), PutLists(s, gSim->mMap58);
        s.Put(gSim->mLifetimeWants.size());
        for (const auto &[id, want] : gSim->mLifetimeWants) s.Put(id), PutWant(s, want.object);
        s.Put(gSim->mMap48.size(), gSim->mPendingSims.size(), gSim->mMemoryStores.size(), gSim->mLevelTables.size());
        for (const auto &[id, value] : gSim->mMap48) s.Put(id, value);
        for (const auto &[id, priority] : gSim->mPendingSims) s.Put(id, priority);
        for (const auto &[id, store] : gSim->mMemoryStores) {
            s.Put(id, store->lastTick, store->nextId, store->byGuid.size());
            for (const auto &[guid, memories] : store->byGuid) {
                s.Put(guid, memories.size);
                for (MemoryNode *it = memories.head->next; it != memories.head; it = it->next) PutWant(s, it->memory);
            }
        }
        s.Put(gSim->mRefMapA8.size());
        for (const auto &[want, passes] : gSim->CheckResults()) PutWant(s, want.object), s.Put(passes);
        s.Put(gSim->mWantObject.object == &gWantObject);
        for (int i = 0; i < kSims; ++i)
            for (const int field : {0xa0, 0xa1, 0xa2, 0xb0, 0xb1, 0xb2}) s.Put(gPersons[i].data[field], gNeighbors[i].data[field]);
    }
    void PutCounts(State &s) const
    {
        for (int i = 0; i < kWants; ++i) {
            const FakeWant &w = wants[i];
            s.Put(w.refs, w.id, w.locked, w.checkState, w.score, w.influence, w.fulfilled, w.transient);
        }
        for (int i = 0; i < kNodes; ++i) s.Put(nodes[i].refs);
        for (int i = 0; i < kDefinitions; ++i) s.Put(definitions[i].refs);
        for (int i = 0; i < kSims; ++i) s.Put(gPersons[i].refs, gNeighbors[i].refs);
        s.Put(gConstants.refs, gBehavior.refs, gBconTable.refs, gCurve.refs, gIcon.refs, gWantObject.refs, gHolder.refs,
              gSimObject.refs);
    }
    void End()
    {
        for (const auto &[id, store] : gSim->mMemoryStores) {
            store->Destruct();
            ::operator delete(store);
        }
        gSim->mMemoryStores.clear();
        gSim->mDefinitions.object = nullptr;
        wantshape::Destroy(gSim);
        gSim = nullptr;
        for (int i = 0; i < kNodes; ++i) WantNodeList().swap(nodes[i].children);
        trees.trees.clear();
        trees.definitions.clear();
    }
};

struct Outcome {
    std::vector<Words> log;
    State state;
};
std::string Text(const Words &words)
{
    std::string text;
    for (const int32_t word : words) text += (text.empty() ? "" : " ") + std::to_string(word);
    return text;
}
void Compare(difftest::Context &ctx, const char *what, uint32_t seed, const Outcome (&out)[2])
{
    if (out[0].log != out[1].log) {
        const auto &a = out[0].log, &b = out[1].log;
        const auto [x, y] = std::mismatch(a.begin(), a.end(), b.begin(), b.end());
        ctx.Fail("%s seed %u: event %d of %zu / %zu: [%s] vs [%s]", what, seed, static_cast<int>(x - a.begin()), a.size(), b.size(),
                 x == a.end() ? "none" : Text(*x).c_str(), y == b.end() ? "none" : Text(*y).c_str());
    }
    if (out[0].state.words != out[1].state.words) {
        const auto &a = out[0].state.words, &b = out[1].state.words;
        const auto [x, y] = std::mismatch(a.begin(), a.end(), b.begin(), b.end());
        ctx.Fail("%s seed %u: state word %d of %zu / %zu: %lld vs %lld", what, seed, static_cast<int>(x - a.begin()), a.size(),
                 b.size(), x == a.end() ? -99LL : static_cast<long long>(*x), y == b.end() ? -99LL : static_cast<long long>(*y));
    }
}
// The cases must reach what they are about.
void Expect(difftest::Context &ctx, const char *what, uint32_t count)
{
    if (count == 0) ctx.Fail("no case reached: %s", what);
}

// Runs `body(side, sim, rng, state)` on both sides of `cases` seeds; what is left allocated afterwards is a failure.
template <class Body> void ForSeeds(World &world, const char *what, uint32_t cases, Body body)
{
    for (uint32_t seed = 0; seed < cases; ++seed) {
        ++world.ctx.cases;
        Outcome out[2];
        for (int side = 0; side < 2; ++side) {
            Rng rng(seed);
            State &state = out[side].state;
            long long blocks;
            gLog.clear(); // its words were not counted, so neither may their release be
            {
                difftest::AllocationCounter counter;
                W *const sim = world.Begin(side, seed, rng);
                body(side, sim, rng, state);
                world.PutSim(state);
                world.PutCounts(state);
                world.End();
                blocks = counter.Blocks();
            }
            world.PutCounts(state);
            if (blocks != 0 || world.pool.Live() != 0)
                world.ctx.Fail("%s seed %u side %d: left %lld blocks, %d instances", what, seed, side, blocks, world.pool.Live());
            out[side].log = gLog;
        }
        Compare(world.ctx, what, seed, out);
    }
}

// A slot the side's way: the original RVA, or our vtable's entry.
template <class Fn, class... A> auto Slot(World &world, W *sim, uint32_t rva, A... args)
{
    return wantshape::Call<Fn>(world.ctx, sim, rva, 0, nullptr, args...);
}
// Narrow arguments with garbage above them.
uint32_t Wide(int16_t value, Rng &rng) { return rng() << 16 | static_cast<uint16_t>(value); }
uint32_t WideFlag(Rng &rng) { return (rng() & 0xffffff00u) | (rng() % 2 ? 1 + rng() % 255 : 0); }
int16_t AnySim(Rng &rng) { return rng() % 16 ? kSimIds[rng() % kSims] : static_cast<int16_t>(rng() % 2 ? 0 : 99); }
WantInstanceParam AnyParam(Rng &rng)
{
    WantInstanceParam param{};
    param.kind = rng() % 7, param.value = rng() % 2 ? rng() % 4 : rng(), param.extra = static_cast<int16_t>(rng() % 9 - 4);
    param.padding = static_cast<uint16_t>(rng());
    return param;
}
ifaces::cITSPerson *AnyPerson(Rng &rng) { return &gPersons[rng() % kSims]; }

// ======================================================================================================================

void TestCreate(difftest::Context &ctx)
{
    World world(ctx);
    State state[2];
    long long made[2];
    for (int side = 0; side < 2; ++side) {
        ++ctx.cases;
        long long left;
        {
            difftest::AllocationCounter counter;
            cTSWantSimulator *const sim = side == 0 ? ctx.Original<cTSWantSimulator *(__cdecl *)()>(0x48d210)() : W::Create();
            made[side] = counter.Blocks();
            // Not mPendingPriority, the padding at +0xbe and mCurrentStore, which the constructor leaves as they were.
            state[side].Put(sim->mRefCount, sim->mInitialized, sim->mTick, sim->mOptionMask, sim->mUpdateState, sim->mUpdateContext.simId,
                            sim->mPaused, sim->mUpdating, sim->mWants.size(), sim->mFears.size(),
                            sim->mPendingSims.size(), sim->mDefaultWants.Size(),
                            _msize(sim) >= sizeof(W));
            delete static_cast<cITSWantSimulator *>(sim);
            left = counter.Blocks();
        }
        if (left != 0) ctx.Fail("Create side %d: %lld blocks left", side, left);
    }
    for (size_t i = 0; i < state[0].words.size(); ++i)
        if (state[0].words[i] != state[1].words[i])
            ctx.Fail("Create: field %u is %lld, ours %lld", static_cast<unsigned>(i), state[0].words[i], state[1].words[i]);
    if (made[0] != made[1] || made[1] < 2) ctx.Fail("Create: %lld vs %lld blocks", made[0], made[1]);
}

void TestMatches(difftest::Context &ctx)
{
    using Fn = bool(__thiscall *)(const WantInstanceParam *, const WantInstanceParam *);
    uint32_t matched[9] = {};
    for (uint32_t seed = 0; seed < 20000; ++seed) {
        ++ctx.cases;
        Rng rng(seed);
        WantInstanceParam a = AnyParam(rng), b = rng() % 3 ? a : AnyParam(rng);
        a.kind = rng() % 9, b.kind = rng() % 6 ? a.kind : rng() % 9;
        if (rng() % 3 == 0) b.value = a.value ^ (rng() % 2 ? 0x10000u : 1u); // above and within the 16 bits of a sim id
        if (rng() % 4 == 0) ++b.extra;
        const bool theirs = ctx.Original<Fn>(0x54e620)(&a, &b), ours = a.Matches(&b);
        if (theirs != ours) ctx.Fail("Matches seed %u: %d vs %d (kinds %u %u)", seed, theirs, ours, a.kind, b.kind);
        matched[a.kind] += ours;
    }
    for (int kind = 0; kind < 7; ++kind) Expect(ctx, "a match of each kind", matched[kind]);
    if (matched[7] || matched[8]) ctx.Fail("Matches: an unknown kind matched");
}

void TestCategoryWants(difftest::Context &ctx)
{
    using Fn = WantRefList *(__thiscall *)(W *, uint32_t);
    World world(ctx);
    uint32_t found = 0;
    ForSeeds(world, "GetCategoryWants", 60, [&](int, W *sim, Rng &rng, State &state) {
        for (uint32_t bit = 0; bit < 10; ++bit)
            if (rng() % 4) world.FillList(sim->mCategoryWants[1 << bit], rng, 1 + rng() % 4, 3); // 8 and 0x200 are no category's
        sim->mCategoryWants[3].PushBack(nullptr);
        for (int32_t category = -2; category <= 0x204; ++category) {
            const WantRefList *const list = Slot<Fn>(world, sim, 0x48d840, category);
            const auto known = sim->mCategoryWants.find(category);
            const bool own = known != sim->mCategoryWants.end() && list == &known->second;
            state.Put(own, list->Size()), found += own;
        }
        state.Put(sim->mCategoryWants.size());
    });
    Expect(ctx, "a category's list", found);
}

void TestWantText(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, uint32_t, uint32_t, cRZString *);
    World world(ctx);
    tsfake::ManagerFixture strings(ctx);
    strings.InstallManagerOnly();
    tsfake::gAnswerer = [](const tsfake::Ask &ask, std::string &text) {
        Log(kGetResource, ask.type, ask.group, ask.instance, ask.keyWord3, ask.interfaceId, ask.loadFlags);
        text = "category text " + std::to_string(ask.instance);
        return ask.instance % 5 != 0;
    };
    uint32_t known = 0, unknown = 0;
    ForSeeds(world, "GetWantText", 400, [&](int, W *sim, Rng &rng, State &state) {
        for (int i = 0; i < 6; ++i) sim->mMap7c[static_cast<int16_t>(rng() % 8 - 3)] = {rng(), rng(), rng()};
        for (int call = 0; call < 4; ++call) {
            cRZString text("before");
            const auto key = static_cast<int16_t>(rng() % 10 - 4);
            Slot<Fn>(world, sim, 0x48dad0, Wide(key, rng), rng(), &text);
            for (const char c : text.mString) state.Put(c);
            ++(sim->mMap7c.contains(key) ? known : unknown);
        }
        state.Put(sim->mMap7c.size());
    });
    tsfake::gAnswerer = nullptr;
    Expect(ctx, "a known category", known);
    Expect(ctx, "an unknown category", unknown);
}

void TestSpendRewardPoints(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, ifaces::cITSPerson *, int32_t);
    World world(ctx);
    ForSeeds(world, "SpendRewardPoints", 1500, [&](int, W *sim, Rng &rng, State &) {
        const int32_t amount = rng() % 8 ? World::Below(rng, -40, 30000) : static_cast<int32_t>(rng());
        Slot<Fn>(world, sim, 0x496930, AnyPerson(rng), amount);
    });
}

void TestValueForScore(difftest::Context &ctx)
{
    using Fn = int32_t(__thiscall *)(W *, int32_t, int32_t);
    World world(ctx);
    ForSeeds(world, "ValueForScore", 150, [&](int, W *sim, Rng &rng, State &state) {
        if (rng() % 3 == 0) { // thresholds beyond what a value may be
            std::vector<int32_t> &wide = sim->mLevelTables[2];
            wide.clear();
            int32_t value = World::Below(rng, -400000, -200000);
            for (int i = 0; i < 7; ++i) wide.push_back(value), value += World::Below(rng, 1, 160000);
        }
        for (int32_t stage = 0; stage <= kStages; ++stage)
            for (int32_t score = -104; score <= 104; ++score) state.Put(Slot<Fn>(world, sim, 0x492840, stage, score));
        state.Put(Slot<Fn>(world, sim, 0x492840, 1, INT32_MIN), Slot<Fn>(world, sim, 0x492840, 1, INT32_MAX));
    });
}

// A score to set: as the score itself or as the value behind it, now and then out of range.
int32_t AnyScore(Rng &rng)
{
    switch (rng() % 4) {
    case 0: return World::Below(rng, -110, 111);
    case 1: return World::Below(rng, -20000, 20000);
    case 2: return World::Below(rng, -0x50008, -0x4fff8);
    default: return World::Below(rng, 0x4fff0, 0x50000);
    }
}
void TestSetNeighborAspirationScore(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, ifaces::cITSNeighbor *, int32_t, uint32_t);
    World world(ctx);
    uint32_t written = 0;
    ForSeeds(world, "SetNeighborAspirationScore", 4000, [&](int, W *sim, Rng &rng, State &) {
        ifaces::cITSNeighbor *const neighbor = rng() % 20 ? &gNeighbors[rng() % kSims] : nullptr;
        const int32_t value = AnyScore(rng);
        Slot<Fn>(world, sim, 0x495d00, neighbor, value, WideFlag(rng));
        written += CountOf(kSetAttribute);
    });
    Expect(ctx, "a score written", written);
}
void TestSetAspirationScore(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, ifaces::cITSPerson *, int32_t, uint32_t);
    World world(ctx);
    uint32_t written = 0;
    ForSeeds(world, "SetAspirationScore", 4000, [&](int, W *sim, Rng &rng, State &) {
        ifaces::cITSPerson *const person = rng() % 20 ? AnyPerson(rng) : nullptr;
        const int32_t value = AnyScore(rng);
        Slot<Fn>(world, sim, 0x495e30, person, value, WideFlag(rng));
        written += CountOf(kSetData);
    });
    Expect(ctx, "a score written", written);
}

void TestClampInfluence(difftest::Context &ctx)
{
    using Fn = void(__cdecl *)(ifaces::cITSPerson *, void *);
    World world(ctx);
    ForSeeds(world, "WantClampInfluence", 4000, [&](int side, W *, Rng &rng, State &) {
        ifaces::cITSPerson *const person = AnyPerson(rng);
        void *const curve = rng() % 2 ? static_cast<ifaces::cITSPiecewiseFunction *>(&gCurve) : nullptr;
        if (side == 0) ctx.Original<Fn>(0x496a20)(person, curve);
        else WantClampInfluence(person, curve);
    });
}
void TestUpdateInfluence(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, ifaces::cITSPerson *);
    World world(ctx);
    ForSeeds(world, "UpdateInfluence", 1500, [&](int, W *sim, Rng &rng, State &) {
        Slot<Fn>(world, sim, 0x48ec20, rng() % 10 ? AnyPerson(rng) : nullptr);
    });
}

void TestApplyScore(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, WantSimContext *, int32_t, int32_t);
    World world(ctx);
    uint32_t live = 0, away = 0, liveFactor = 0, awayFactor = 0;
    ForSeeds(world, "ApplyScore", 8000, [&](int side, W *sim, Rng &rng, State &) {
        WantSimContext context;
        context.Construct(AnySim(rng));
        const int32_t score = rng() % 10 ? World::Below(rng, -5000, 9000) : World::Below(rng, -400000, 400000);
        const int32_t influence = World::Below(rng, -6, 12);
        if (side == 0) ctx.Original<Fn>(0x487250)(sim, &context, score, influence);
        else sim->ApplyScore(&context, score, influence);
        live += CountOf(kSetData), away += CountOf(kSetAttribute);
        liveFactor += CountOf(kConstant), awayFactor += CountOf(kBconValue);
    });
    Expect(ctx, "a live sim", live);
    Expect(ctx, "a sim away", away);
    Expect(ctx, "a live sim with boundless influence", liveFactor);
    Expect(ctx, "a sim away with boundless influence", awayFactor);
}

// The array the want object's tree points at.
WantSimIdList AnySimArray(Rng &rng)
{
    WantSimIdList sims;
    for (uint32_t i = rng() % 5; i > 0; --i) sims.push_back(static_cast<uint16_t>(AnySim(rng)));
    return sims;
}
void TestCollectSimArray(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, cRZString *, uint32_t, WantSimIdList *);
    World world(ctx);
    uint32_t collected = 0;
    ForSeeds(world, "CollectSimArray", 4000, [&](int side, W *sim, Rng &rng, State &state) {
        WantSimIdList array = AnySimArray(rng), out;
        gSimArray = &array;
        if (rng() % 3 == 0) out = AnySimArray(rng);
        cRZString *const name = &world.definitions[rng() % kDefinitions].simArray;
        if (rng() % 4) name->mString.assign("ST" + std::string(rng() % 6, 'y'));
        const uint32_t simId = Wide(AnySim(rng), rng);
        if (side == 0) ctx.Original<Fn>(0x48dcc0)(sim, name, simId, &out);
        else sim->CollectSimArray(name, static_cast<int16_t>(simId), &out);
        state.Put(out.size());
        for (const uint16_t id : out) state.Put(id);
        collected += CountOf(kArgument) > 1 && gEngine.hasArray && !array.empty();
    });
    Expect(ctx, "an array", collected);
}

void TestForEachWantOf(difftest::Context &ctx)
{
    using Fn = uint8_t(__thiscall *)(W *, uint32_t, uint32_t, const WantInstanceParam *, uint32_t);
    World world(ctx);
    uint32_t fulfilled = 0, several = 0, missing = 0;
    ForSeeds(world, "ForEachWantOf", 5000, [&](int, W *sim, Rng &rng, State &state) {
        WantSimIdList array = AnySimArray(rng);
        gSimArray = &array;
        const FakeDefinition &definition = world.definitions[rng() % kDefinitions];
        const uint32_t guid = rng() % 12 ? definition.id : 0x55;
        const WantInstanceParam param = AnyParam(rng);
        const uint8_t result = Slot<Fn>(world, sim, 0x491960, Wide(AnySim(rng), rng), guid, &param, rng());
        state.Put(result);
        fulfilled += result != 0, missing += guid == 0x55;
        several += definition.simArray.mString[0] == 'S' && CountOf(kMatchesEvent) != 0;
    });
    Expect(ctx, "a want fulfilled", fulfilled);
    Expect(ctx, "the sims of an array", several);
    Expect(ctx, "an unknown want", missing);
}

void TestRecordEvent(difftest::Context &ctx)
{
    using Fn = bool(__thiscall *)(W *, uint32_t, uint32_t, const WantInstanceParam *, uint32_t);
    World world(ctx);
    uint32_t results[2] = {}, restored = 0, posted = 0;
    ForSeeds(world, "RecordEvent", 8000, [&](int side, W *sim, Rng &rng, State &state) {
        const uint32_t simId = Wide(AnySim(rng), rng), guid = world.definitions[rng() % kDefinitions].id, extra = rng();
        const WantInstanceParam param = AnyParam(rng);
        const bool result = side == 0 ? ctx.Original<Fn>(0x491140)(sim, simId, guid, &param, extra)
                                      : sim->RecordEvent(static_cast<int16_t>(simId), guid, &param, extra);
        state.Put(result), ++results[result];
        restored += CountOf(kRestore), posted += CountOf(kPost);
    });
    Expect(ctx, "nothing fulfilled", results[0]);
    Expect(ctx, "a want fulfilled", results[1]);
    Expect(ctx, "a sim loaded first", restored);
    Expect(ctx, "a message", posted);
}

void TestSnapshotWants(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, WantSimContext);
    World world(ctx);
    ForSeeds(world, "SnapshotWants", 1500, [&](int side, W *sim, Rng &rng, State &) {
        WantSimContext context; // passed by value: the callee releases its copy
        context.Construct(AnySim(rng));
        if (side == 0) ctx.Original<Fn>(0x4963e0)(sim, context);
        else cTSWantSimulatorAdapters::SnapshotWants(sim, nullptr, context);
    });
}

void TestRunFeedbackTree(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, WantSimContext *, cITSWantInstance *, uint32_t, int32_t, int32_t, uint32_t);
    World world(ctx);
    uint32_t ran = 0;
    ForSeeds(world, "RunFeedbackTree", 4000, [&](int side, W *sim, Rng &rng, State &) {
        WantSimContext context;
        context.Construct(AnySim(rng));
        cITSWantInstance *const want = &world.wants[rng() % kWants];
        const uint32_t fulfilled = (rng() & 0xffffff00u) | rng() % 2;
        const int32_t score = World::Below(rng, -5000, 9000), influence = World::Below(rng, -50, 50);
        const uint32_t extra = rng();
        if (side == 0) ctx.Original<Fn>(0x491bb0)(sim, &context, want, fulfilled, score, influence, extra);
        else sim->RunFeedbackTree(&context, want, static_cast<uint8_t>(fulfilled) != 0, score, influence, extra);
        ran += CountOf(kCallTree);
    });
    Expect(ctx, "a feedback tree", ran);
}

void TestRecheckWants(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, uint32_t);
    World world(ctx);
    uint32_t checked = 0;
    ForSeeds(world, "RecheckWants", 4000, [&](int, W *sim, Rng &rng, State &) {
        Slot<Fn>(world, sim, 0x494540, Wide(AnySim(rng), rng));
        checked += CountOf(kCallTree);
    });
    Expect(ctx, "a check tree", checked);
}

// The default wants the sim chooses from, its present lifetime want (at times) like one of them.
void SetDefaultWants(World &world, W *sim, int16_t simId, Rng &rng)
{
    world.FillList(sim->mDefaultWants, rng, rng() % 9, 0);
    if (sim->mDefaultWants.Size() == 0 || rng() % 3 == 0) return;
    const auto *const model = static_cast<FakeWant *>(sim->mDefaultWants.At(rng() % sim->mDefaultWants.Size()));
    FakeWant &current = world.wants[rng() % kWants];
    current.definition = model->definition, current.param = model->param;
    WantRef &lifetime = sim->mLifetimeWants[simId];
    if (lifetime.object) static_cast<cITSWantInstance *>(lifetime.object)->Release();
    ++current.refs, lifetime.object = static_cast<cITSWantInstance *>(&current);
}
void TestChooseLifetimeWant(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, WantSimContext *, uint32_t, uint32_t);
    World world(ctx);
    uint32_t chosen = 0, none = 0;
    ForSeeds(world, "ChooseLifetimeWant", 6000, [&](int side, W *sim, Rng &rng, State &) {
        const int16_t simId = AnySim(rng);
        SetDefaultWants(world, sim, simId, rng);
        WantSimContext context;
        context.Construct(simId);
        const uint32_t checkTrees = WideFlag(rng), random = WideFlag(rng);
        if (side == 0) ctx.Original<Fn>(0x487790)(sim, &context, checkTrees, random);
        else sim->ChooseLifetimeWant(&context, static_cast<uint8_t>(checkTrees), static_cast<uint8_t>(random));
        if (context.neighbor) ++(sim->mLifetimeWants[simId].object ? chosen : none);
    });
    Expect(ctx, "a want chosen", chosen);
    Expect(ctx, "no want to choose", none);
}
void TestRollLifetimeWant(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, uint32_t, uint32_t, uint32_t);
    World world(ctx);
    ForSeeds(world, "RollLifetimeWant", 2000, [&](int, W *sim, Rng &rng, State &) {
        const int16_t simId = AnySim(rng);
        SetDefaultWants(world, sim, simId, rng);
        const uint32_t checkTrees = WideFlag(rng), random = WideFlag(rng);
        Slot<Fn>(world, sim, 0x4944c0, Wide(simId, rng), checkTrees, random);
    });
}

void TestClearMemoryFlags(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, uint32_t);
    World world(ctx);
    uint32_t cleared = 0;
    ForSeeds(world, "ClearMemoryFlags", 1500, [&](int, W *sim, Rng &rng, State &state) {
        sim->mDebugOptions.agesMemories = rng() % 2 != 0;
        Slot<Fn>(world, sim, 0x497480, Wide(AnySim(rng), rng));
        state.Put(sim->mDebugOptions.agesMemories);
        cleared += CountOf(kSetTransient);
    });
    Expect(ctx, "a memory", cleared);
}

void TestSlotCounts(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, uint32_t, uint32_t, uint32_t);
    World world(ctx);
    uint32_t restored = 0, posted = 0;
    ForSeeds(world, "SetSlotCounts", 4000, [&](int, W *sim, Rng &rng, State &) {
        const uint32_t simId = Wide(AnySim(rng), rng), wantSlots = rng() % 8, fearSlots = rng() % 6;
        Slot<Fn>(world, sim, 0x496010, simId, wantSlots, fearSlots);
        restored += CountOf(kRestore), posted += CountOf(kPost);
    });
    Expect(ctx, "a sim loaded first", restored);
    Expect(ctx, "a message", posted);
}
void TestSetValue48(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, uint32_t, int32_t);
    World world(ctx);
    uint32_t posted = 0, unchanged = 0;
    ForSeeds(world, "SetValue48", 3000, [&](int, W *sim, Rng &rng, State &) {
        const int32_t value = rng() % 6 ? World::Below(rng, -2, 8) : static_cast<int32_t>(rng());
        Slot<Fn>(world, sim, 0x4962c0, Wide(AnySim(rng), rng), value);
        ++(CountOf(kPost) ? posted : unchanged);
    });
    Expect(ctx, "a change", posted);
    Expect(ctx, "the same value", unchanged);
}

// Want trees over the fake nodes: every node a root or the child of an earlier one.
void PlantTrees(World &world, Rng &rng)
{
    const int count = static_cast<int>(rng() % (kNodes + 1));
    for (int i = 0; i < count; ++i) {
        FakeNode *const node = &world.nodes[i];
        if (i == 0 || rng() % 4 == 0) world.trees.trees[rng()] = static_cast<cIGZUnknown *>(node);
        else world.nodes[rng() % static_cast<uint32_t>(i)].children.push_back(WantNodeRef(node));
    }
}
void TestCollectVisibleWants(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, std::set<uint32_t> *);
    World world(ctx);
    uint32_t collected = 0;
    ForSeeds(world, "CollectVisibleWants", 1500, [&](int side, W *sim, Rng &rng, State &state) {
        PlantTrees(world, rng);
        std::set<uint32_t> ids;
        for (uint32_t i = rng() % 4; i > 0; --i) ids.insert(rng());
        if (side == 0) ctx.Original<Fn>(0x495360)(sim, &ids);
        else sim->CollectVisibleWants(&ids);
        state.Put(ids.size());
        for (const uint32_t id : ids) state.Put(id);
        collected += static_cast<uint32_t>(ids.size());
    });
    Expect(ctx, "a visible want", collected);
}
void TestValidateDefinitions(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, uint32_t);
    World world(ctx);
    uint32_t icons = 0, texts = 0;
    ForSeeds(world, "ValidateDefinitions", 1500, [&](int, W *sim, Rng &rng, State &) {
        PlantTrees(world, rng);
        Slot<Fn>(world, sim, 0x497590, WideFlag(rng));
        icons += CountOf(kGetResource), texts += CountOf(kGetString);
    });
    Expect(ctx, "an icon", icons);
    Expect(ctx, "a text", texts);
}

} // namespace wantslice

DIFF_TEST(WantSimSliceA_Create, 0x48d210) { wantslice::TestCreate(ctx); }
DIFF_TEST(WantSimSliceA_ParamMatches, 0x54e620) { wantslice::TestMatches(ctx); }
DIFF_TEST(WantSimSliceA_GetCategoryWants, 0x48d840) { wantslice::TestCategoryWants(ctx); }
DIFF_TEST(WantSimSliceA_GetWantText, 0x48dad0) { wantslice::TestWantText(ctx); }
DIFF_TEST(WantSimSliceA_SpendRewardPoints, 0x496930) { wantslice::TestSpendRewardPoints(ctx); }
DIFF_TEST(WantSimSliceA_ValueForScore, 0x492840) { wantslice::TestValueForScore(ctx); }
DIFF_TEST(WantSimSliceA_SetNeighborAspirationScore, 0x495d00) { wantslice::TestSetNeighborAspirationScore(ctx); }
DIFF_TEST(WantSimSliceA_SetAspirationScore, 0x495e30) { wantslice::TestSetAspirationScore(ctx); }
DIFF_TEST(WantSimSliceA_ClampInfluence, 0x496a20) { wantslice::TestClampInfluence(ctx); }
DIFF_TEST(WantSimSliceA_UpdateInfluence, 0x48ec20) { wantslice::TestUpdateInfluence(ctx); }
DIFF_TEST(WantSimSliceA_ApplyScore, 0x487250) { wantslice::TestApplyScore(ctx); }
DIFF_TEST(WantSimSliceA_CollectSimArray, 0x48dcc0) { wantslice::TestCollectSimArray(ctx); }
DIFF_TEST(WantSimSliceA_ForEachWantOf, 0x491960) { wantslice::TestForEachWantOf(ctx); }
DIFF_TEST(WantSimSliceA_RecordEvent, 0x491140) { wantslice::TestRecordEvent(ctx); }
DIFF_TEST(WantSimSliceA_SnapshotWants, 0x4963e0) { wantslice::TestSnapshotWants(ctx); }
DIFF_TEST(WantSimSliceA_RunFeedbackTree, 0x491bb0) { wantslice::TestRunFeedbackTree(ctx); }
DIFF_TEST(WantSimSliceA_RecheckWants, 0x494540) { wantslice::TestRecheckWants(ctx); }
DIFF_TEST(WantSimSliceA_ChooseLifetimeWant, 0x487790) { wantslice::TestChooseLifetimeWant(ctx); }
DIFF_TEST(WantSimSliceA_RollLifetimeWant, 0x4944c0) { wantslice::TestRollLifetimeWant(ctx); }
DIFF_TEST(WantSimSliceA_ClearMemoryFlags, 0x497480) { wantslice::TestClearMemoryFlags(ctx); }
DIFF_TEST(WantSimSliceA_SlotCounts, 0x496010) { wantslice::TestSlotCounts(ctx); }
DIFF_TEST(WantSimSliceA_SetValue48, 0x4962c0) { wantslice::TestSetValue48(ctx); }
DIFF_TEST(WantSimSliceA_CollectVisibleWants, 0x495360) { wantslice::TestCollectVisibleWants(ctx); }
DIFF_TEST(WantSimSliceA_ValidateDefinitions, 0x497590) { wantslice::TestValidateDefinitions(ctx); }
