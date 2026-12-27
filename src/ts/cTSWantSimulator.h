#pragma once
// cTSWantSimulator (wants and fears): layout from the constructor 0x4855d0 and destructor 0x485ba0.
// Bases: cITSWantSimulator (+0), cIGZMessageTarget2 (+4), cITSDataContainer (+8). Size 0x114.
// Field names are tentative where only the container shape is known (node sizes from the
// constructor's head allocations and the destructor's erase helpers).
// Standalone shape (lane GA, docs/standalone-shape.md): a real class on its three faces; our constructor (the hook on
// 0x4855d0, the class's switch) builds every simulator with our vtables, and every slot and helper is ours; the RVA hooks
// are one-statement adapters (cTSWantSimulatorAdapters).
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/cITSDataContainer.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include "rz/CountedRefVector.h"
#include "rz/MessageIdSet.h"
#include "simantics/ServiceRefVector.h"
#include <vector>

// An intrusive reference held in a tree node: released through slot 2 when the node is destroyed
// (0x483be0 / 0x483c80 release the node's pointers this way). Never copied by our code.
struct WantRef {
    void *object;
    WantRef() : object(nullptr) {}
    explicit WantRef(void *p) : object(p) {}
    WantRef(const WantRef &) = delete;
    WantRef &operator=(const WantRef &) = delete;
    ~WantRef();
    bool operator<(const WantRef &other) const { return object < other.object; }
};

class cITSWantInstance;

// A vector of counted pointers whose block comes from the allocator service (begin, end, capacity
// limit). Destroyed as 0x1e6a40 does: each non-null element released (slot 2), the block freed
// through FreeThroughAllocatorService (0x197100) with its capacity, the pointers zeroed.
struct WantRefList : ServiceRefVector {
    WantRefList() : ServiceRefVector{} {}
    WantRefList(const WantRefList &) = delete;
    ~WantRefList();
    // 0x485e10 (__thiscall, ret 4): copy assignment: Assign of the other list's entries, nothing for the list itself.
    WantRefList &operator=(const WantRefList &other);

    // 0x483930 (__thiscall, ret 8): std::vector<counted pointer>::_Assign_counted_range in allocator-service storage.
    void Assign(void **first, uint32_t count);
    // 0x4850c0 (__thiscall, ret 8): assigns from the intrusive MemoryNode ring range [first, last).
    void AssignFromMemoryNodes(struct MemoryNode *first, struct MemoryNode *last);

    // The entry at `index`, and its counted assignment (null empties it; src/ts/cTSWantSimulatorScoring.cpp).
    cITSWantInstance *At(uint32_t index) const;
    void SetAt(uint32_t index, cITSWantInstance *want);
    void Sort(bool(__cdecl *isBefore)(cITSWantInstance *a, cITSWantInstance *b)); // std::sort
};
static_assert(sizeof(CountedServiceVector) == sizeof(WantRefList), "WantRefList matches CountedServiceVector layout");

// Value of the 0x7c map: three dwords (node size 0x20); vf28 / vf29 read the first two.
struct WantInstancePair {
    uint32_t first;
    uint32_t second;
    uint32_t third;
};

// The check tree answers of one ChooseWants pass, by what the wants are about (the order is 0x486280's): two instances of the
// same want share an answer. The keys are counted wants.
struct WantCheckOrder {
    using is_transparent = void; // looked up by plain pointer, without a counted key
    bool operator()(cITSWantInstance *a, cITSWantInstance *b) const;
    bool operator()(const WantRef &a, const WantRef &b) const { return (*this)(Want(a), Want(b)); }
    bool operator()(const WantRef &a, cITSWantInstance *b) const { return (*this)(Want(a), b); }
    bool operator()(cITSWantInstance *a, const WantRef &b) const { return (*this)(a, Want(b)); }

private:
    static cITSWantInstance *Want(const WantRef &ref) { return static_cast<cITSWantInstance *>(ref.object); }
};
using WantCheckResults = std::map<WantRef, bool, WantCheckOrder>;
static_assert(sizeof(WantCheckResults) == sizeof(std::map<WantRef, uint32_t>), "WantCheckResults layout");

// A resource key returned by value (type, group, instance, resource).
// The per-sim "memories" record uses {kMemoriesRecordType, hood group, sim id, 0} (lane CY).
struct WantResourceKey {
    uint32_t type;
    uint32_t group;
    uint32_t instance;
    uint32_t resource;
};

class cIGZString;
class cITSWantDefinition;
class cITSWantInstance;
class cITSWantNode;
class cTSWantInstance; // 0x3c bytes, pooled (0x54e570); its own class (cITSWantInstance + cIGZSerializable at +4)
namespace ifaces {
class cITSWantInstance; // the instance's primary vtable (generated from db/methods)
class cITSNeighbor;
class cITSPerson;
class cIGZIStream;
class cIGZOStream;
} // namespace ifaces

// A want's parameter (cITSWantInstance slot 14 returns &instance+0x14): kind 1 is a sim id (value), kind 3 is
// level-checked against the simulator's +0x84 map (IsWantAllowed), kind 6 a guid.
struct WantInstanceParam {
    uint32_t kind;  // 0x00
    uint32_t value; // 0x04
    int16_t extra;  // 0x08
    uint16_t padding; // left as it was by Construct

    // 0x54e500 (22 B, __thiscall): zeroes kind, value and extra (leaves the padding untouched) and returns this.
    __declspec(noinline) WantInstanceParam *Construct();
    bool Matches(const WantInstanceParam *other) const; // 0x54e620 ret 4
};
static_assert(sizeof(WantInstanceParam) == 0xc, "WantInstanceParam size");

// One memory in a WantMemoryStore list: a 0xc-byte node from the allocator service (GZServiceAllocator<MemoryNode>,
// matching 0x3b1d10), holding a counted instance. The head node of a list is allocated the same way and has no
// instance.
struct MemoryNode {
    MemoryNode *next;                  // 0x0
    MemoryNode *prev;                  // 0x4
    ifaces::cITSWantInstance *memory;  // 0x8
};
static_assert(sizeof(MemoryNode) == 0xc, "MemoryNode size");

// A std::list<counted cTSWantInstance*>, the value of the store's map (map node 0x1c: key 0x10, list head 0x14, size 0x18).
// Destroyed as the original does: the ring is cut open, every instance released and every node freed through the
// allocator service, then the head.
struct MemoryList {
    MemoryNode *head;
    uint32_t size;
    MemoryList();
    MemoryList(const MemoryList &) = delete;
    MemoryList &operator=(const MemoryList &) = delete;
    ~MemoryList();
    // 0x551930 (also inlined in WantMemoryStore::Read): a node before the head holding `memory`, counted once.
    void Append(ifaces::cITSWantInstance *memory);
};
static_assert(sizeof(MemoryList) == 8, "MemoryList size");

// Record and stream constants of the save path (lane CY, notes/feedback/CY.md "Record format").
constexpr uint32_t kMemoriesRecordType = 0xcd95548e;  // key type of the per-sim record
constexpr uint32_t kSegmentIid = 0x656b8f0c;          // cITSPersistSystem::FindSegment iid (cIGZPersistDBSegment)
constexpr uint32_t kIStreamIid = 0x051b11bd;          // record QI on load
constexpr uint32_t kOStreamIid = 0xc51b11cb;          // record QI on save
constexpr uint32_t kSerializableIid = 0xe4fda3d4;     // cIGZSerializable, on each cTSWantInstance
constexpr uint32_t kWantsVersion = 6;                 // WriteSimWants; ReadSimWants refuses > 6
constexpr uint32_t kMemoryStoreVersion = 2;           // WantMemoryStore::Write; Read refuses > 2
constexpr uint32_t kDefaultMemoryGuid = 0xad9acd9a;   // AddDefaultMemory adds one when a store has none

// Per-sim memories (lane CY): a non-polymorphic 0x10-byte object, operator new(0x10), one per sim id in
// cTSWantSimulator::mMemoryStores. Its functions sit at 0x5509c0..0x551930 next to cTSWantInstance's.
struct WantMemoryStore {
    uint32_t lastTick;   // 0x00 = 0x3fffffff (ctor); SyncTick sets it to the simulator's GetTick (+0x8c)
    int32_t nextId;      // 0x04 highest memory id; AddMemory numbers new memories (+= max(1, tick - lastTick))
    std::map<uint32_t, MemoryList> byGuid; // 0x08 guid of the want's definition -> its memories (empty lists stay)

    WantMemoryStore *Construct();                      // 0x5509c0, 74 B, ret 0
    void Destruct();                                   // 0x550b70, 32 B: erase 0x550970, delete head (0x1c)
    void Clear();                                      // 0x5516d0, 37 B: erase all, size 0
    void SyncTick();                                   // 0x551360, 26 B: lastTick = globals slot 4 -> slot 26 GetTick
    void AddMemory(ifaces::cITSWantInstance *want);    // 0x550cb0, 205 B, ret 4, EH
    bool Read(ifaces::cIGZIStream *stream);            // 0x551380, 789 B, ret 4, EH
    bool Write(ifaces::cIGZOStream *stream);           // 0x551700, 551 B, ret 4, EH
    // Lane GG (src/ts/cTSWantSimulatorGG.cpp):
    int32_t AdvanceToTick();                           // 0x551320, 45 B: nextId += max(0, tick - lastTick), lastTick = tick
    void CollectMemories(MemoryList *out, bool all);              // 0x550d80, 620 B, ret 8, EH: counted copies appended to `out`
    void CollectMemoriesForGuid(uint32_t guid, MemoryList *out); // 0x550ff0, 246 B, ret 8, EH: counted non-hidden memories of `guid`
    // 0x551220, 254 B, ret 0xc, EH: appends non-transient memories matching `wantNode` and compatible with `param`.
    void CollectMatchingMemories(cITSWantNode *wantNode, const WantInstanceParam *param, MemoryList *out);
    // 0x5510f0, 290 B, ret 8, EH (lane 261221af): appends the non-transient memories of `node`'s want that match it.
    void CollectMemoriesForNode(cITSWantNode *node, MemoryList *out);
    void RestartIds(int32_t id);                       // 0x5516a0, 35 B, ret 4: nextId = id, lastTick = the tick
    void AddToIds(int32_t amount);                     // 0x551350, 10 B, ret 4: nextId += amount
};

// 0x499000 (lane GF, cdecl): `out` built as the decimal text of `value` (FormatDecimal, 4 digits). Returns out.
class cRZString;
cRZString *__cdecl WantFloatText(cRZString *out, float value);

// Lane 261221aa (src/ts/cTSWantSimulatorLeaves.cpp): bottom-up leaf helpers.
// 0x498d20 (cdecl): builds `out` as a copy of `in` with `"` doubled to `""`, wrapped in `"..."` when non-empty.
cRZString *__cdecl WantQuoteCsv(cRZString *out, const cRZString *in);
// 0x487bc0 (cdecl): ascending signed id comparator (calls cITSWantInstance::GetId, slot 24).
bool __cdecl WantCompareByIdAsc(cITSWantInstance *a, cITSWantInstance *b);
// 0x487b90 (cdecl): descending float weight comparator (calls cITSWantInstance::GetWeight, slot 25).
bool __cdecl WantCompareByWeightDesc(cITSWantInstance *a, cITSWantInstance *b);
// 0x484fe0 (cdecl): copies `count` node->memory pointers from `first` into `dest` (AddRef, rollback on throw).
// `ownerList` is the owning WantRefList kept on the original unwind frame (preserved for ABI).
void **__cdecl WantCopyMemoryNodes(MemoryNode *first, uint32_t count, void **dest, void *ownerList);
// 0x54add0 (cdecl): returns secondary aspiration token 0x53d08989 property 0 from person's inventory, or -1.
int16_t __cdecl WantGetSecondaryAspiration(ifaces::cITSPerson *person);
// 0x499110 (cdecl): clamped linear interpolation factor in [0.0f, 1.0f] for `value` within [min, max].
float __cdecl WantLerpFactor(int32_t min, int32_t max, int32_t value);
// 0x491e80 (stdcall): constructs `out` from `node` and optional ancestor `parent`.
WantInstanceParam *__stdcall WantBuildInstanceParam(WantInstanceParam *out, cITSWantInstance *parent, cITSWantNode *node);
static_assert(sizeof(WantMemoryStore) == 0x10, "WantMemoryStore size");

// A sim an update or an event is about: its id, its live person and its neighbour (both counted), its Person Data. On the
// stack for a sim id, and in the simulator (mUpdateContext).
struct WantSimContext {
    int16_t simId = 0;                         // 0x00
    void *person = nullptr;                    // 0x04 the live object (GscObjectTable FindObjectByHandle of the neighbour's
                                               //      person data id), when the sim has a neighbour and is instantiated
    ifaces::cITSNeighbor *neighbor = nullptr;  // 0x08 cITSNeighborManager GetNeighbor(simId, 1)
    const int16_t *attributes = nullptr;       // 0x0c the Person Data words of the person, else of the neighbour, else null

    WantSimContext() = default;
    explicit WantSimContext(int16_t sim) { Construct(sim); }
    WantSimContext(const WantSimContext &other) { Assign(other); }
    WantSimContext &operator=(const WantSimContext &other) { return *Assign(other); }
    ~WantSimContext() { Destruct(); }

    WantSimContext *Construct(int16_t simId); // 0x4854b0, 287 B, EH: the fields are overwritten, not released
    void Destruct();                          // 0x257a90, 80 B, EH: releases the neighbour, then the person
    WantSimContext *Assign(const WantSimContext &other); // 0x485e40 ret 4 (lane GF): copy, the two pointers counted
};
static_assert(sizeof(WantSimContext) == 0x10, "WantSimContext size");

// An object's array of sim ids, as ForEachWantOf copies it: storage from the allocator service.
using WantSimIdList = std::vector<uint16_t, GZServiceAllocator<uint16_t>>;
static_assert(sizeof(WantSimIdList) == 0xc, "WantSimIdList size");

// The want tree manager's tables: a guid or tree id -> the counted definition or root node (cTSWantTreeManager.h).
using WantResourceMap = std::map<uint32_t, cRZAutoRefCount<cIGZUnknown>>;

// 0x496a20 (cdecl): the sim's influence level kept in 0..4, its influence within that level's limits.
void __cdecl WantClampInfluence(ifaces::cITSPerson *person, void *curve);

// cITSWantSimulator (vftable 0xdcad10, 64 slots): the want simulator's primary face. Slots 3..61 in slot order, the
// virtual destructor at slot 62 (the scalar deleting destructor 0x4862e0), slot 63 after it. The names are tentative.
class cITSWantSimulator : public cIGZUnknown {
public:
    virtual uint32_t Init() = 0;                                                  // slot 3, 0x4905e0 (lane IV)
    virtual uint32_t Shutdown() = 0;                                              // slot 4, 0x496720 (lane IV)
    virtual uint32_t AddCategoryWant(uint32_t category, uint32_t guid) = 0;      // slot 5, 0x486430 (lane IV)
    virtual uint8_t StoreSimWants(int16_t simId) = 0;                             // slot 6
    virtual uint8_t RestoreSimWants(uint32_t simId) = 0;                          // slot 7 (callers pass a whole dword: Counts)
    virtual uint8_t SaveAllSims(uint8_t copyLivePersons) = 0;                     // slot 8
    virtual uint32_t LevelForObject(void *person) = 0;                            // slot 9
    virtual uint32_t LevelForKey(void *person) = 0;                               // slot 10
    virtual uint32_t ScoreMotiveA2(void *person, uint8_t apply) = 0;              // slot 11
    virtual uint32_t ScoreAttributeA2(void *person, uint8_t apply) = 0;           // slot 12
    virtual int32_t ScaledAttributeB2(void *person, uint8_t scale) = 0;           // slot 13
    virtual int32_t ClampedAttributeB0(void *person) = 0;                         // slot 14
    virtual int32_t PositiveAttributeA1(void *person) = 0;                        // slot 15
    virtual uint8_t CountsForPerson(void *person, int32_t *outA, int32_t *outB) = 0; // slot 16
    virtual uint8_t Counts(uint32_t type, int32_t *outA, int32_t *outB) = 0;      // slot 17
    virtual uint8_t ValueForPerson(void *person, int32_t *out) = 0;               // slot 18
    virtual uint8_t Value48(int16_t key, int32_t *out) = 0;                       // slot 19
    virtual void *Value40(int16_t key) = 0;                                       // slot 20
    virtual WantRefList *List30(int16_t key) = 0;                                 // slot 21
    virtual WantRefList *List38(int16_t key) = 0;                                 // slot 22
    virtual cITSWantDefinition *GetWantDefinition(uint32_t guid) = 0;             // slot 23
    virtual WantResourceMap *GetWantDefinitions() = 0;                            // slot 24
    virtual WantRefList *GetCategoryWants(uint32_t category) = 0;                 // slot 25
    virtual uint32_t GetTick() = 0;                                               // slot 26, folded 0x22fa70
    virtual void GetWantText(uint32_t key, uint32_t index, cIGZString *out) = 0;  // slot 27
    virtual WantResourceKey *KeyFirst(WantResourceKey *out, int16_t key) = 0;     // slot 28
    virtual WantResourceKey *KeySecond(WantResourceKey *out, int16_t key) = 0;    // slot 29
    virtual uint8_t Find84(int16_t key, int32_t *out) = 0;                        // slot 30
    virtual void SpendRewardPoints(ifaces::cITSPerson *person, int32_t amount) = 0; // slot 31
    virtual uint32_t RecordWant(uint32_t simId, cITSWantInstance *want) = 0;      // slot 32
    virtual uint32_t RecordPersonWant(void *person, cITSWantInstance *want) = 0;  // slot 33
    virtual uint32_t ForEachWantOf(uint32_t simId, uint32_t guid, const WantInstanceParam *param, uint32_t extra) = 0; // slot 34
    virtual void QueueSimUpdate(int16_t simId, int32_t priority) = 0;             // slot 35
    virtual void RecheckWants(int16_t simId) = 0;                                 // slot 36
    virtual void RollLifetimeWant(int16_t simId, uint8_t checkTrees, uint8_t random) = 0; // slot 37
    virtual void Update() = 0;                                                    // slot 38, 0x491e00 (lane GG)
    virtual void SetNeighborAspirationScore(ifaces::cITSNeighbor *neighbor, int32_t value, uint8_t isScore) = 0; // slot 39
    virtual uint32_t SetAspirationScore(void *person, int32_t value, uint32_t isScore) = 0; // slot 40
    virtual uint32_t MidpointScoreForPerson(void *person, int32_t level) = 0;     // slot 41
    virtual int32_t ScoreForValue(int32_t key, int32_t value) = 0;                // slot 42
    virtual int32_t ValueForScore(int32_t key, int32_t score) = 0;                // slot 43
    virtual void UpdateInfluence(ifaces::cITSPerson *person) = 0;                 // slot 44
    virtual void ResetMemories(int16_t simId) = 0;                                // slot 45
    virtual void ClearMemoryFlags(int16_t simId) = 0;                             // slot 46
    virtual void SetMemoryIds(uint32_t simId, int32_t nextId) = 0;                // slot 47, 0x496660 (lane GG)
    virtual void AddMemoryIds(uint32_t simId, int32_t amount) = 0;                // slot 48, 0x490520 (lane GG)
    virtual uint32_t SetPersonSlotCounts(void *person, uint32_t wantSlots, uint32_t fearSlots) = 0; // slot 49
    virtual uint32_t SetSlotCounts(uint32_t simId, uint32_t wantSlots, uint32_t fearSlots) = 0; // slot 50
    virtual void SetValue48(int16_t simId, int32_t value) = 0;                    // slot 51
    virtual void DumpScoredWants(int16_t simId, uint8_t withMemories, uint8_t plainName, uint8_t keepOptions) = 0; // slot 52, 0x489210 (lane GF)
    virtual void WriteDebugXml() = 0;                                             // slot 53, 0x488820 (lane GG)
    virtual void ValidateDefinitions(uint8_t allStrings) = 0;                     // slot 54
    virtual void FlushUpdates() = 0;                                              // slot 55
    virtual void TogglePaused() = 0;                                              // slot 56
    virtual uint8_t IsPaused() = 0;                                               // slot 57
    virtual bool SaveTreeTestCase() = 0;                                          // slot 58, 0x4908e0
    virtual bool RunTreeTests() = 0;                                              // slot 59, 0x494a70
    virtual void LoadMemoryHistory(int16_t simId) = 0;                            // slot 60, 0x490300
    virtual void SaveMemoryHistory(int16_t simId) = 0;                            // slot 61, 0x48ca60
    virtual ~cITSWantSimulator() = default;                                       // slot 62
    virtual int32_t ScaledMotiveB2(void *person, uint8_t scale) = 0;              // slot 63
};

// The face offsets (base offsets are no constant expressions: the tests check them).
namespace wantsim {
constexpr uint32_t kMessageFace = 4;
constexpr uint32_t kContainerFace = 8;

// Words of a sim's Person Data, which the live person and the neighbour both answer for.
enum PersonDataField : uint32_t {
    kPersonAge = 0x3a,
    kPersonAspirationScore = 0xa0, // -100..100, what the meter shows
    kPersonRewardPoints = 0xa1,    // in tens
    kPersonAspirationValue = 0xa2, // in tens
    kPersonInfluenceLevel = 0xb0,  // 0..4
    kPersonLowestInfluence = 0xb1,
    kPersonInfluence = 0xb2,
    kPersonWantsNotLoadable = 0xba,
    kPersonAspirationFixed = 0xc1, // set: the aspiration score stays as it is
};
constexpr int32_t kStoredUnit = 10; // the points one step of a word kept "in tens" stands for

// The aspiration score at the start of each level's band, and the end of the last one (0xdcab20).
constexpr int32_t kBandScores[] = {-100, -50, 0, 25, 50, 75, 100};
} // namespace wantsim

class cTSWantSimulator : public cITSWantSimulator, public cIGZMessageTarget2, public cITSDataContainer {
public:
    static constexpr uint32_t kVTable = 0xdcad10;
    static constexpr uint32_t kMessageVTable = 0xdcae14;
    static constexpr uint32_t kContainerVTable = 0xdcae28;

    // Lane CY: meanings from the save/load path (notes/feedback/CY.md); lane DB renamed the fields to the
    // names the Ghidra struct cTSWantSimulator uses.
    int32_t mRefCount;                                      // 0x0c
    uint8_t mInitialized;                                   // 0x10 (vf3 Init sets, vf4 Shutdown clears)
    MessageIdSet mMessageIds;                               // 0x14 message ids registered for
    WantRef mInfluenceCurve;                                // 0x1c influence curve (LoadTuning)
    WantRef mInverseInfluenceCurve;                         // 0x20 inverse influence curve (slot 8 scales a motive; vf13, vf63)
    WantRef mDefinitions;                                   // 0x24: want definition manager (new 0x44, ctor
                                                            //    0x551c40, by Init); slot 23 GetWantDefinition = its slot 5
    std::map<int16_t, WantMemoryStore *> mMemoryStores;     // 0x28: sim id -> WantMemoryStore* (value is
                                                            //    the pointer; vf17 loads the sim when absent)
    std::map<int16_t, WantRefList> mWants;                  // 0x30: sim id -> want slots (padded to 4 with null)
    std::map<int16_t, WantRefList> mFears;                  // 0x38: sim id -> fear slots (padded to 3 with null)
    std::map<int16_t, WantRef> mLifetimeWants;              // 0x40: sim id -> cTSWantInstance (vf20)
    std::map<int16_t, int16_t> mMap48;                      // 0x48 sim id -> short saved last in the record (vf19 adds 1)
    std::map<int16_t, WantRefList> mMap50;                  // 0x50 copy of mWants[sim] taken when the sim is queued with priority 0/1
    std::map<int16_t, WantRefList> mMap58;                  // 0x58 copy of mFears[sim], likewise (QueueSimUpdate)
    std::map<int32_t, WantRefList> mCategoryWants;          // 0x60: category flag (1..0x100) -> its wants (vf5
                                                            //    AddCategoryWant, vf25; int32 keys, 0x4864ca)
    WantRefList mDefaultWants;                              // 0x68 default wants (LoadTuning)
    std::map<int32_t, std::vector<int32_t>> mLevelTables;   // 0x74 thresholds per key (vf9, vf10)
    std::map<int16_t, WantInstancePair> mMap7c;             // 0x7c (vf28, vf29; vf27 GetWantText reads node+0x1c)
    std::map<int32_t, int32_t> mMap84;                      // 0x84 (vf30; IsWantAllowed checks kind-3 params against it)
    uint32_t mTick;                                         // 0x8c: slot 26 GetTick; vf38 adds 2; memory ids
    WantRef mWantDefRecordObject;                           // 0x90 released in the destructor
    WantRef mWantObject;                                    // 0x94 released in the destructor
    std::map<WantRef, WantRef> mRefMap98;                   // 0x98 chain link -> the memory it copies (GatherCandidates;
                                                            //    both counted)
    std::map<const cITSWantNode *, WantRefList> mOpenChainLinks; // 0xa0 want tree node -> the chain links that can still
                                                            //    go on from it (GatherCandidates)
    std::map<WantRef, uint32_t> mRefMapA8;                  // 0xa8 key released; used through CheckResults
    // The map at +0xa8 is ordered by WantCheckOrder and holds bools. The member keeps its older declaration because the
    // layout and destructor tests (tests/ts_want_simulator.cpp) fill it with fakes that cannot be ordered; both types have
    // the same nodes, and nothing but this accessor searches it.
    WantCheckResults &CheckResults() { return reinterpret_cast<WantCheckResults &>(mRefMapA8); }
    int32_t mOptionMask;                                    // 0xb0: = 1, Init sets GetOptionMask(); wants
                                                            //    whose definition flags (def slot 19) miss it are dropped
    uint32_t mPendingPriority;                              // 0xb4: value taken from the queue node
    uint32_t mUpdateState;                                  // 0xb8: RunUpdate's state (0 idle)
    WantSimContext mUpdateContext;                          // 0xbc the sim RunUpdate works on (sim 0: none)
    WantMemoryStore *mCurrentStore;                         // 0xcc: the store of mUpdateContext's sim (cleared
                                                            //    when that store is deleted)
    uint32_t mUpdateClock;                                  // 0xd0 mCurrentStore's ids at the start of the update
    WantRefList mPreviousWants;                             // 0xd4 the wants the sim had before the update (ChooseWants)
    WantRefList mPreviousFears;                             // 0xe0 the fears it had
    WantRefList mCandidates;                                // 0xec the update's candidates; cleared by RestoreSimWants when
                                                            //    the sim is the update's
    WantResourceMap::iterator mNextTree;                    // 0xf8 the next want tree of GatherCandidates
    std::map<int16_t, int32_t> mPendingSims;                // 0xfc: the real key is int16 sim id ->
                                                            //    priority (vf35 QueueSimUpdate); vf55 drains it
    struct DebugOptions {
        uint8_t agesMemories;     // AgeUnusedMemories after every update: set by the constructor, toggled by slot 46
        uint8_t keepDumpOptions;  // the dump is repeated after the selected sim's updates, as it was last asked for:
        uint8_t dumpWithMemories;
        uint8_t dumpPlainName;
    };
    DebugOptions mDebugOptions;                             // 0x104
    uint8_t mPaused;                                        // 0x108 toggled by vf56, read by vf57
    WantMemoryStore *mHistoryStore;                         // 0x10c the store the test tools and the history files work on
    // Byte +0x110 is cleared in the constructor (0x4855d0) and read by ScoreWant (0x4865b0): non-zero scores every want by
    // the middle of its range. ChooseTestWants (0x48ceb0) sets it while it runs, so that a test repeats.
    uint8_t mUnidentified110;                               // 0x110
    bool ScoresByRangeOnly() const { return mUnidentified110 != 0; }
    uint8_t mUpdating;                                      // 0x111: vf38's re-entry guard

    // 0x4855d0 (the constructor hook's adapter: placement new; the class's switch): the containers empty, +0x10 cleared,
    // +0xb0 = 1, +0x104 = 1, the six message ids in the set; +0xb4, the padding at +0xbe and +0xcc left as they were.
    cTSWantSimulator();
    // 0x485ba0 (the deleting destructor 0x4862e0 is slot 62): members in reverse order, the counted pointers released
    // in between (WantRef members); out of line (lane FI's rule).
    ~cTSWantSimulator() override;

    // ---- cIGZUnknown (all three faces) ----
    bool QueryInterface(uint32_t id, void **out) override; // 0x4927b0 slot 0; thunks 0x4927f9 (+4), 0x492801 (+8)
    uint32_t AddRef() override { return uint32_t(++mRefCount); } // slot 1, folded 0x15e520
    uint32_t Release() override;                            // 0x494800 slot 2; thunks 0x49481a (+4), 0x494822 (+8)

    // ---- cITSWantSimulator, ours ----
    uint8_t StoreSimWants(int16_t simId) override;          // 0x4985e0 slot 6
    uint8_t RestoreSimWants(uint32_t simId) override;       // 0x493510 slot 7 (the sim id is the low half)
    uint8_t SaveAllSims(uint8_t copyLivePersons) override;  // 0x4952b0 slot 8
    uint32_t LevelForObject(void *person) override;         // 0x48d280 slot 9
    uint32_t LevelForKey(void *person) override;            // 0x48d330 slot 10
    uint32_t ScoreMotiveA2(void *person, uint8_t apply) override;    // 0x48d3c0 slot 11
    uint32_t ScoreAttributeA2(void *person, uint8_t apply) override; // 0x48d430 slot 12
    int32_t ScaledAttributeB2(void *person, uint8_t scale) override; // 0x48d7c0 slot 13
    int32_t ClampedAttributeB0(void *person) override;      // 0x48d710 slot 14
    int32_t PositiveAttributeA1(void *person) override;     // 0x48de30 slot 15
    uint8_t CountsForPerson(void *person, int32_t *outA, int32_t *outB) override; // 0x48d9d0 slot 16
    uint8_t Counts(uint32_t type, int32_t *outA, int32_t *outB) override;         // 0x48d940 slot 17
    uint8_t ValueForPerson(void *person, int32_t *out) override; // 0x48da40 slot 18
    uint8_t Value48(int16_t key, int32_t *out) override;    // 0x48da10 slot 19
    void *Value40(int16_t key) override;                    // 0x48d920 slot 20
    WantRefList *List30(int16_t key) override;              // 0x48dcb0 slot 21
    WantRefList *List38(int16_t key) override;              // 0x48dca0 slot 22
    cITSWantDefinition *GetWantDefinition(uint32_t guid) override; // 0x48dfc0 slot 23
    // GetWantText (slot 27) for a string of ours.
    void WantText(uint32_t key, uint32_t index, cRZString *out) { GetWantText(key, index, reinterpret_cast<cIGZString *>(out)); }
    WantResourceMap *GetWantDefinitions() override;         // 0x48dfd0 slot 24
    uint32_t GetTick() override { return mTick; }           // slot 26, folded 0x22fa70
    WantResourceKey *KeyFirst(WantResourceKey *out, int16_t key) override;  // 0x48dbe0 slot 28
    WantResourceKey *KeySecond(WantResourceKey *out, int16_t key) override; // 0x48dc40 slot 29
    uint8_t Find84(int16_t key, int32_t *out) override;     // 0x48da70 slot 30
    // The event of a want like `want` (its guid and parameter) happened to the sim: ForEachWantOf.
    uint32_t RecordWant(uint32_t simId, cITSWantInstance *want) override;     // 0x4918f0 slot 32
    uint32_t RecordPersonWant(void *person, cITSWantInstance *want) override; // 0x491920 slot 33
    void QueueSimUpdate(int16_t simId, int32_t priority) override;       // 0x494870 slot 35
    uint32_t MidpointScoreForPerson(void *person, int32_t level) override; // 0x495fa0 slot 41
    int32_t ScoreForValue(int32_t key, int32_t value) override;          // 0x491aa0 slot 42
    void ResetMemories(int16_t simId) override;             // 0x487a70 slot 45
    uint32_t SetPersonSlotCounts(void *person, uint32_t wantSlots, uint32_t fearSlots) override; // 0x496290 slot 49
    void FlushUpdates() override;                           // 0x48d1e0 slot 55
    void TogglePaused() override;                           // 0x497460 slot 56
    uint8_t IsPaused() override;                            // 0x496920 slot 57
    int32_t ScaledMotiveB2(void *person, uint8_t scale) override; // 0x48d740 slot 63

    // ---- lane IV (src/ts/cTSWantSimulatorIV.cpp) ----
    // 0x4905e0 slot 3: once; the option mask, a new want tree manager (Init), the tuning, the cheats, the highest level per
    // aspiration key of the object definitions (+0x84), the message ids registered. Returns the set's head pointer (what the
    // original leaves in eax); an Init that finds the simulator initialised returns 1 (the original: an unread stack word).
    uint32_t Init() override;
    // 0x496720 slot 4: Init undone (see the .cpp). Returns +0x20's Release result (0 when +0x20 was null or not
    // initialised: the original's eax is left over there).
    uint32_t Shutdown() override;
    // 0x486430 slot 5: a want of the guid appended to the category's list. Returns 0 (the original's eax is left over).
    uint32_t AddCategoryWant(uint32_t category, uint32_t guid) override;

    // ---- the want tree test tools, src/ts/cTSWantSimulatorSliceB.cpp ----
    bool SaveTreeTestCase() override;                       // 0x4908e0 slot 58, EH
    bool RunTreeTests() override;                           // 0x494a70 slot 59, EH
    void LoadMemoryHistory(int16_t simId) override;         // 0x490300 slot 60, EH
    void SaveMemoryHistory(int16_t simId) override;         // 0x48ca60 slot 61, EH
    bool LoadTestWants(const cRZString *path, WantRefList *out, int32_t *wantSlots, int32_t *fearSlots); // 0x493730 ret 0x10, EH
    bool SaveTestWants(const cRZString *path, const WantRefList *list, int32_t wantSlots, int32_t fearSlots); // 0x4987c0 ret 0x10, EH
    void ChooseTestWants(WantRefList *out);                 // 0x48ceb0 ret 4, EH

    // ---- events, scores and slots, src/ts/cTSWantSimulatorSlots.cpp ----
    static cTSWantSimulator *Create();                                             // 0x48d210
    WantRefList *GetCategoryWants(uint32_t category) override;                     // 0x48d840 slot 25
    void GetWantText(uint32_t key, uint32_t index, cIGZString *out) override;      // 0x48dad0 slot 27 (int16 key)
    void SpendRewardPoints(ifaces::cITSPerson *person, int32_t amount) override;   // 0x496930 slot 31
    uint32_t ForEachWantOf(uint32_t simId, uint32_t guid, const WantInstanceParam *param, uint32_t extra) override; // 0x491960 slot 34
    void RecheckWants(int16_t simId) override;                                     // 0x494540 slot 36
    void RollLifetimeWant(int16_t simId, uint8_t checkTrees, uint8_t random) override; // 0x4944c0 slot 37
    void SetNeighborAspirationScore(ifaces::cITSNeighbor *neighbor, int32_t value, uint8_t isScore) override; // 0x495d00 slot 39
    uint32_t SetAspirationScore(void *person, int32_t value, uint32_t isScore) override; // 0x495e30 slot 40
    int32_t ValueForScore(int32_t key, int32_t score) override;                    // 0x492840 slot 43
    void UpdateInfluence(ifaces::cITSPerson *person) override;                     // 0x48ec20 slot 44
    void ClearMemoryFlags(int16_t simId) override;                                 // 0x497480 slot 46
    uint32_t SetSlotCounts(uint32_t simId, uint32_t wantSlots, uint32_t fearSlots) override; // 0x496010 slot 50
    void SetValue48(int16_t simId, int32_t value) override;                        // 0x4962c0 slot 51
    void ValidateDefinitions(uint8_t allStrings) override;                         // 0x497590 slot 54
    void ApplyScore(WantSimContext *context, int32_t score, int32_t influence);    // 0x487250 ret 0xc, EH
    void CollectSimArray(cRZString *treeName, int16_t simId, WantSimIdList *out);  // 0x48dcc0 ret 0xc, EH
    bool RecordEvent(int16_t simId, uint32_t guid, const WantInstanceParam *param, uint32_t extra); // 0x491140 ret 0x10, EH
    void SnapshotWants(int16_t simId);                                             // 0x4963e0 (hook: an adapter)
    void RunFeedbackTree(WantSimContext *context, cITSWantInstance *want, bool fulfilled, int32_t score, int32_t influence,
                         uint32_t extra);                                          // 0x491bb0 ret 0x18, EH
    void ChooseLifetimeWant(WantSimContext *context, uint8_t checkTrees, uint8_t random); // 0x487790 ret 0xc, EH
    void CollectVisibleWants(std::set<uint32_t> *out);                             // 0x495360 ret 4, EH

    // ---- cIGZMessageTarget2 (+4) ----
    bool DoMessage(void *message) override;                 // 0x487dd0 (lane GG)

    // ---- cITSDataContainer (+8) ----
    bool CollectReferenced(ifaces::cITSDataImportExportContext *) override { return false; } // slot 3, folded 0x18a7a0
    bool Export(ifaces::cITSDataImportExportContext *) override { return false; }            // slot 4, folded 0x18a7a0
    bool Import(ifaces::cITSDataImportExportContext *context) override; // slot 5, 0x492fd0 (lane GG)

    // ---- lane GG (src/ts/cTSWantSimulatorGG.cpp; slot 53 in cTSWantSimulatorGGDebug.cpp) ----
    void Update() override;                                  // 0x491e00 slot 38
    void SetMemoryIds(uint32_t simId, int32_t nextId) override; // 0x496660 slot 47
    void AddMemoryIds(uint32_t simId, int32_t amount) override; // 0x490520 slot 48
    void WriteDebugXml() override;                           // 0x488820 slot 53
    void *FindWantObject();                                 // 0x48df40: +0x94 looked up when empty
    void RestartTick(bool advanceFirst);                    // 0x494a00 ret 4: stores caught up, the tick back to 0

    // ---- non-virtual members (hooked through adapters) ----
    bool WriteSimWants(int16_t simId, ifaces::cIGZOStream *stream); // 0x4983a0 ret 8, EH
    bool ReadSimWants(int16_t simId, ifaces::cIGZIStream *stream); // 0x492970 ret 8, EH
    bool ReadSimRecord(int16_t simId, WantResourceKey *key); // 0x492ea0 ret 8, EH
    WantMemoryStore *GetMemoryStore(int16_t simId);         // 0x48d650 ret 4, EH
    void AddDefaultMemory(int16_t simId);                   // 0x486310 ret 4, EH
    void DeleteSim(int16_t simId);                          // 0x487be0 ret 4, EH (messages 0x9d/0x9e)
    bool IsWantAllowed(ifaces::cITSWantInstance *want);     // 0x48e2f0 ret 4

    // ---- the update of one sim after another, src/ts/cTSWantSimulatorUpdate.cpp ----
    // 0x4880b0 ret 8, EH: the next step of the update in progress; with none, one is begun for `simId` (which must be
    // queued) or, for 0, for the selected sim or else the first one queued. Gathering stops after about `budgetMs`.
    void RunUpdate(uint32_t budgetMs, int16_t simId);
    // 0x4921e0 ret 4, EH: marks the memories no open want chain is made of; one still marked the next time is dropped.
    __declspec(noinline) void AgeUnusedMemories(int16_t simId); // out of line, as in the original (the tests stand in for it)

    // ---- lane GF: the scored-wants dump (slot 52) and its helpers, src/ts/cTSWantSimulatorDump.cpp ----
    // 0x489210 (slot 52; nothing in the image calls it but the vtable, so no adapter): runs the sim's update to the end and
    // writes its scored wants and fears as a CSV (or .dwh) table, then opens the file with the shell.
    void DumpScoredWants(int16_t simId, uint8_t withMemories, uint8_t plainName, uint8_t keepOptions) override;
    // 0x48ce50 ret 0xc: the index of the first non-null entry of `list` whose slot 3 matches `want` (*out that entry), or -1
    // (*out null). Does not use `this`.
    int32_t IndexOfMatch(void *want, WantRefList *list, void **out);

    // ---- lane 261221af: finding, scoring and choosing wants, src/ts/cTSWantSimulatorScoring.cpp ----
    bool GatherCandidates(uint32_t budgetMs);                                     // 0x4978e0 ret 4, EH: false = call again
    void ScoreCandidates(WantSimContext *context, WantRefList *candidates);       // 0x492160 ret 8
    float ScoreWant(WantSimContext *context, cITSWantInstance *want, std::vector<float> *details); // 0x4865b0 ret 0xc, EH
    // 0x495650 ret 0x1c: fills the free slots of `wants` and `fears` from `candidates` (best first). replaceWants /
    // replaceFears empty every slot that is not locked first. `detach` drops the chosen wants' parents at the end and lets the
    // check tree answers of the slots stand for the candidates.
    void ChooseWants(WantSimContext *context, WantRefList *candidates, WantRefList *wants, WantRefList *fears, bool replaceWants,
                     bool replaceFears, bool detach);
    int32_t PlaceWant(WantSimContext *context, cITSWantInstance *want, WantRefList *list, int32_t *filled,
                      const WantRefList *previous);                               // 0x495990 ret 0x14, EH
    bool PassesCheckTree(WantSimContext *context, cITSWantInstance *want);        // 0x48dfe0 ret 8, EH
    // 0x48cdf0 ret 0xc: IndexOfMatch by event (slot 4). Does not use `this`.
    int32_t IndexOfMatchingEvent(cITSWantInstance *want, WantRefList *list, void **out);

private:
    static constexpr int32_t kUpdateAfterChange = 3; // the queue priority after a sim's slots changed
    static constexpr uint32_t kFlushBudgetMs = 100;  // a step's time when updates are run to the end

    // Inlined in GatherCandidates, ScoreWant and ChooseWants.
    void AddCandidate(const WantInstanceParam &param, cITSWantNode *node, cITSWantInstance *parent);
    void AppendChainLink(MemoryList &chain, cITSWantInstance *memory, cITSWantNode *node, cITSWantInstance *parent);
    float LifetimeFactor(cITSWantInstance *want, cITSWantNode *node);
    float AspirationScoreFactor(cITSWantNode *node, const WantSimContext &context);
    int32_t KeepWants(WantSimContext *context, WantRefList *list, bool replaceAll);
    int32_t ScaleToRange(int32_t raw, uint8_t scale);
    // The states of RunUpdate (mUpdateState).
    enum UpdateState : uint32_t { kUpdateIdle, kUpdateGathering, kUpdateScoring, kUpdateChoosing, kUpdateFinishing };
    void BeginUpdate(int16_t simId);                                              // inlined in RunUpdate, as are these
    // Inlined in the original too; out of line here so that line coverage sees them run.
    __declspec(noinline) void EnsureCurrentStore();
    __declspec(noinline) void ChooseUpdatedWants();
    void FinishUpdate();
    void CollectChainMemories(std::set<const cITSWantInstance *> *out);           // inlined in AgeUnusedMemories
    void FinishPendingUpdate(int16_t simId);                                      // inlined in StoreSimWants, DeleteSim, ResetMemories
    void KeepCurrentWants(int16_t simId);                                         // inlined (0x4963e0, slot 50)
    bool DropDisallowedWants(WantSimContext *context, WantRefList *list);         // inlined in RecheckWants
    void DestroyMemoryStore(std::map<int16_t, WantMemoryStore *>::iterator entry); // inlined in DeleteSim, ResetMemories
};

static_assert(sizeof(cTSWantSimulator) == 0x114, "cTSWantSimulator size");
static_assert(offsetof(cTSWantSimulator, mMemoryStores) == 0x28, "mMemoryStores");
static_assert(offsetof(cTSWantSimulator, mLevelTables) == 0x74, "mLevelTables");
static_assert(offsetof(cTSWantSimulator, mRefMap98) == 0x98, "mRefMap98");
static_assert(offsetof(cTSWantSimulator, mOptionMask) == 0xb0, "mOptionMask");
static_assert(offsetof(cTSWantSimulator, mPreviousWants) == 0xd4, "mPreviousWants");
static_assert(offsetof(cTSWantSimulator, mPendingSims) == 0xfc, "mPendingSims");
static_assert(offsetof(cTSWantSimulator, mNextTree) == 0xf8, "mNextTree");
static_assert(offsetof(cTSWantSimulator, mDebugOptions) == 0x104, "mDebugOptions");
static_assert(offsetof(cTSWantSimulator, mPaused) == 0x108, "mPaused");
// Lane CY: the fields the save/load path touches.
static_assert(offsetof(cTSWantSimulator, mDefinitions) == 0x24, "mDefinitions (definitions)");
static_assert(offsetof(cTSWantSimulator, mWants) == 0x30, "mWants (wants)");
static_assert(offsetof(cTSWantSimulator, mFears) == 0x38, "mFears (fears)");
static_assert(offsetof(cTSWantSimulator, mLifetimeWants) == 0x40, "mLifetimeWants (lifetime wants)");
static_assert(offsetof(cTSWantSimulator, mMap48) == 0x48, "mMap48");
static_assert(offsetof(cTSWantSimulator, mCategoryWants) == 0x60, "mCategoryWants (category wants)");
static_assert(offsetof(cTSWantSimulator, mTick) == 0x8c, "mTick (tick)");
static_assert(offsetof(cTSWantSimulator, mPendingPriority) == 0xb4, "mPendingPriority (pending priority)");
static_assert(offsetof(cTSWantSimulator, mUpdateState) == 0xb8, "mUpdateState (update state)");
static_assert(offsetof(cTSWantSimulator, mUpdateContext) == 0xbc, "mUpdateContext (current sim)");
static_assert(offsetof(cTSWantSimulator, mCurrentStore) == 0xcc, "mCurrentStore (current store)");
static_assert(offsetof(cTSWantSimulator, mCandidates) == 0xec, "mCandidates");
static_assert(offsetof(cTSWantSimulator, mUnidentified110) == 0x110, "mUnidentified110");
static_assert(offsetof(cTSWantSimulator, mUpdating) == 0x111, "mUpdating");
static_assert(offsetof(WantMemoryStore, byGuid) == 0x08, "WantMemoryStore map");
static_assert(offsetof(cTSWantSimulator, mRefCount) == 0x0c, "mRefCount");

// The old entry points (RVA hooks): one-statement forwards to our members, `this` the face of the slot (__fastcall with
// the dummy edx = __thiscall). They serve direct calls and objects that still carry the game's vtables.
struct cTSWantSimulatorAdapters {
    using Self = cTSWantSimulator;
    static Self *__fastcall Construct(void *memory, void *);
    static void __fastcall Destruct(cTSWantSimulator *self, void *);
    static uint32_t __fastcall Release(cTSWantSimulator *self, void *);
    static int32_t __fastcall PositiveAttributeA1(cTSWantSimulator *self, void *, void *person);
    static cITSWantDefinition *__fastcall GetWantDefinition(cTSWantSimulator *self, void *, uint32_t guid);
    static WantResourceMap *__fastcall GetWantDefinitions(cTSWantSimulator *self, void *);
    static void __fastcall TogglePaused(cTSWantSimulator *self, void *);
    static uint8_t __fastcall IsPaused(cTSWantSimulator *self, void *);
    static WantMemoryStore *__fastcall GetMemoryStore(cTSWantSimulator *self, void *, int16_t simId);
    static void __fastcall AddDefaultMemory(cTSWantSimulator *self, void *, int16_t simId);
    static bool __fastcall IsWantAllowed(cTSWantSimulator *self, void *, ifaces::cITSWantInstance *want);
    static bool __fastcall WriteSimWants(cTSWantSimulator *self, void *, int16_t simId, ifaces::cIGZOStream *stream);
    static bool __fastcall ReadSimWants(cTSWantSimulator *self, void *, int16_t simId, ifaces::cIGZIStream *stream);
    static bool __fastcall ReadSimRecord(cTSWantSimulator *self, void *, int16_t simId, WantResourceKey *key);
    static void __fastcall DeleteSim(cTSWantSimulator *self, void *, int16_t simId);
    static void __fastcall FlushUpdates(cTSWantSimulator *self, void *);
    // Lane GG (src/ts/cTSWantSimulatorGG.cpp):
    static void *__fastcall FindWantObject(cTSWantSimulator *self, void *);
    static void __fastcall SnapshotWants(cTSWantSimulator *self, void *, WantSimContext context); // 0x4963e0 ret 0x10
};
