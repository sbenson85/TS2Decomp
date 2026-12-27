// cTSPerson's constructor 0x510c50, destructor 0x511990 and deleting destructor 0x512090 (src/ts/cTSPersonCtor.cpp), and the
// class's five vtables: ours are the compiler's, and each slot of them has to hold the member the game's table has there.
//
// Lifetime: both sides' persons are made over the same random bytes in one world of recording fakes (the services
// cTSObject's constructor uses, and a GZCOM that makes the two interactions, the routing aggregate, the string set and the
// inventory token, or fails to). Compared: the calls, the references left, the fetched option mask, and the objects word by
// word, a pointer to a heap block by the block's size and, in turn, its words. The destructors run on persons with every
// container filled, made by either constructor and destroyed by either destructor.
// Narrowed (docs/verification.md): the contents of new heap blocks are zero before either side writes them, so a word a
// constructor leaves unwritten in one compares as 0; the person's own unwritten bytes are compared as they are, but for
// cTSObject's padding, which its own test masks too (tests/ts_object_ctor.cpp).
#include "code_patch.h"
#include "free_recorder.h"
#include "hook/hooks.h"
#include "shape.h"
#include "simantics_treesim_services.h"
#include "ts_person_ours.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "game/owned.h"
#include "gz/cIGZCOM.h"
#include "ifaces/cITSMotives.h"
#include "rz/StaticGetters.h"
#include "simantics/OperandReader.h"
#include "simantics/PrimDispatch.h"
#include "simantics/PrimPerson.h"
#include "simantics/cTSInteraction.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSLearnedBehavior.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSRoutingObjectAggregate.h"
#include "ts/cTSStringSet.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <utility>
#include <vector>

extern "C" const uint8_t ts2_cTSPerson_vftable;
extern "C" const uint8_t ts2_cTSPerson_treesim_vftable;
extern "C" const uint8_t ts2_cTSPerson_unknown_vftable;
extern "C" const uint8_t ts2_cTSPerson_edith_vftable;
extern "C" const uint8_t ts2_cTSPersonITS_vftable;
extern "C" const uint8_t ts2_cTSLearnedBehaviors_vftable;
extern "C" const uint8_t ts2_cTSRelationshipTable_vftable;
extern "C" const uint8_t ts2_cTSRelationshipTable_serial_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSPerson_vftable=??_7cTSPerson@@6BcITSObject@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPerson_treesim_vftable=??_7cTSPerson@@6BcITSTreeSim@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPerson_unknown_vftable=??_7cTSPerson@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPerson_edith_vftable=??_7cTSPerson@@6BcEdithObject@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersonITS_vftable=??_7cTSPersonITS@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSLearnedBehaviors_vftable=??_7cTSLearnedBehaviors@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSRelationshipTable_vftable=??_7cTSRelationshipTable@@6BcITSRelationshipTable@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSRelationshipTable_serial_vftable=??_7cTSRelationshipTable@@6BcIGZSerializable@@@")

TS2_OWNED_STATIC(uint32_t, 1014408); // the application's option mask, fetched once
TS2_OWNED_STATIC(uint8_t, 10dac28);  // whether it is
TS2_OWNED_STATIC(uint32_t, 10faf94); // the application's own copy (src/app/AppInit.cpp)

namespace {
using namespace tsw;

// ---- the five faces ----

struct Face {
    uint32_t offset;
    uint32_t rva;     // the game's table
    unsigned slots;
    uint32_t baseRva; // cTSObject's table there (0: a face a person adds)
    unsigned baseSlots;
};
constexpr Face kFaces[] = {
    {0x000, 0xdced48, 368, cTSObject::kVTablePrimary, 359},
    {0x004, 0xdcf30c, 50, cTSObject::kVTableTreeSim, 50},
    {0x008, 0xdcf3d8, 6, cTSObject::kVTableUnknown, 6},
    {0x074, 0xdcf3f4, 14, cTSObject::kVTableEdith, 14},
    {0x2f0, 0xdcf430, 172, 0, 0},
};
constexpr unsigned kPrimary = 0, kTreeSim = 1, kPersonFace = 4;

const vtpair::Entry kPersonPairs[] = {
    {"cTSPerson", 0xdced48, [] { return static_cast<const void *>(&ts2_cTSPerson_vftable); }},
    {"cTSPerson@cITSTreeSim", 0xdcf30c, [] { return static_cast<const void *>(&ts2_cTSPerson_treesim_vftable); }},
    {"cTSPerson@cRZUnknown", 0xdcf3d8, [] { return static_cast<const void *>(&ts2_cTSPerson_unknown_vftable); }},
    {"cTSPerson@cIEdithObject", 0xdcf3f4, [] { return static_cast<const void *>(&ts2_cTSPerson_edith_vftable); }},
    {"cTSPerson@cITSPerson", 0xdcf430, [] { return static_cast<const void *>(&ts2_cTSPersonITS_vftable); }},
    // What a new person holds.
    {"cTSLearnedBehaviors", 0xdd4b60, [] { return static_cast<const void *>(&ts2_cTSLearnedBehaviors_vftable); }},
    {"cTSRelationshipTable", 0xdd4a68, [] { return static_cast<const void *>(&ts2_cTSRelationshipTable_vftable); }},
    {"cTSRelationshipTable@cIGZSerializable", 0xdd4ab4,
     [] { return static_cast<const void *>(&ts2_cTSRelationshipTable_serial_vftable); }},
};
REGISTER_VT_PAIRS(kPersonPairs);

// ---- the world ----

struct Fake {
    void **vt;
    uint32_t id;
    int32_t refs;
};
// The game's layout of the routing aggregate: its own face, the vbtable, then the virtual base's face.
struct RoutingFake {
    void **vt;
    const int32_t *vbtable;
    void **baseVt;
};

constexpr uint32_t kSelectorId = 1, kDefinitionId = 2, kStringSetId = 3, kTokenId = 4, kComId = 5, kInteractionIds = 0x10,
                   kHeldIds = 0x40;
constexpr int kInteractions = 2, kHeld = 48;

struct World {
    LifeFx life;
    void *selectorVt[81], *definitionVt[20], *countedVt[40], *comVt[14], *routingVt[28], *routingBaseVt[16];
    Fake selector, definition, stringSet, token, com, interactions[kInteractions], held[kHeld];
    RoutingFake routing;
    int32_t routingRefs;
    int made;              // interactions handed out since the last person
    bool interactionFails; // GZCOM has no interaction class
    std::vector<uint32_t> log;
    const uint8_t *person; // the person being made or destroyed, for offsets
};
World gWorld;
constexpr int32_t kRoutingVbtable[] = {-4, 4};

void Note(std::initializer_list<uint32_t> words)
{
    const difftest::NotCounted bookkeeping;
    gWorld.log.insert(gWorld.log.end(), words);
}
uint32_t PersonOffset(const void *pointer)
{
    const auto offset = static_cast<const uint8_t *>(pointer) - gWorld.person;
    return offset >= 0 && offset < static_cast<ptrdiff_t>(sizeof(cTSPerson)) ? static_cast<uint32_t>(offset) : 0xbad;
}

uint32_t __fastcall Fake_AddRef(Fake *self, void *) { return Note({self->id, 1}), static_cast<uint32_t>(++self->refs); }
uint32_t __fastcall Fake_Release(Fake *self, void *) { return Note({self->id, 2}), static_cast<uint32_t>(--self->refs); }
void *__fastcall Selector_GetDefinition(Fake *, void *) { return &gWorld.definition; }
void __fastcall Selector_AddLoad(Fake *self, void *) { Note({self->id, 60}); }
uint32_t __fastcall Selector_ReleaseLoad(Fake *self, void *) { return Note({self->id, 61}), 0; }
void *__fastcall Selector_GetFileRef(Fake *, void *) { return nullptr; }
int32_t __fastcall Definition_GetField(Fake *, void *, uint32_t index) { return index == 0x3a ? 8 : index == 0x3b ? 2 : 0; }
int32_t __fastcall Definition_GetWord(Fake *, void *, uint32_t) { return 0; }
uint32_t __fastcall Context_GetDefTable(void *, void *) { return 1; }
uint32_t __fastcall Routing_AddRef(void *, void *) { return Note({6, 1}), static_cast<uint32_t>(++gWorld.routingRefs); }
uint32_t __fastcall Routing_Release(void *, void *) { return Note({6, 2}), static_cast<uint32_t>(--gWorld.routingRefs); }
void __fastcall Routing_SetEdithObject(void *, void *, void *object) { Note({6, 3, PersonOffset(object)}); }
uint32_t __fastcall Com_GetClassObject(Fake *self, void *, uint32_t clsid, uint32_t iid, void **out)
{
    Note({self->id, 3, clsid, iid});
    const auto give = [&](Fake &object) { return ++object.refs, *out = &object, 1u; };
    if (clsid == cTSStringSet::kClassId && iid == cITSStringSet::kIid) return give(gWorld.stringSet);
    if (clsid == cTSInventoryToken::kClassId && iid == cITSInventoryToken::kInterfaceId) return give(gWorld.token);
    if (clsid == cTSInteraction::kClassId && iid == cTSInteraction::kInterfaceId) {
        if (gWorld.interactionFails || gWorld.made == kInteractions) return 0;
        return give(gWorld.interactions[gWorld.made++]);
    }
    if (clsid == cTSRoutingObjectAggregate::kClassId && iid == cITSRoutingObjectAggregate::kIid) {
        ++gWorld.routingRefs;
        *out = &gWorld.routing;
        return 1;
    }
    return 0;
}
cIGZCOM *__cdecl Stand_GZCOM() { return reinterpret_cast<cIGZCOM *>(&gWorld.com); }

template <class F> void *Address(F *function) { return reinterpret_cast<void *>(function); }

void BuildWorld(uint32_t seed)
{
    World &w = gWorld;
    BuildLife(w.life, seed);
    w.life.vtContext[24] = Address(&Context_GetDefTable);
    for (void **table : {w.selectorVt, w.definitionVt, w.countedVt, w.comVt})
        table[1] = Address(&Fake_AddRef), table[2] = Address(&Fake_Release);
    w.selectorVt[4] = Address(&Selector_GetDefinition);
    w.selectorVt[60] = Address(&Selector_AddLoad);
    w.selectorVt[61] = Address(&Selector_ReleaseLoad);
    w.selectorVt[70] = Address(&Selector_GetFileRef);
    w.definitionVt[3] = Address(&Definition_GetField);
    w.definitionVt[5] = Address(&Definition_GetWord);
    w.comVt[3] = Address(&Com_GetClassObject);
    w.routingBaseVt[1] = Address(&Routing_AddRef);
    w.routingBaseVt[2] = Address(&Routing_Release);
    w.routingBaseVt[3] = Address(&Routing_SetEdithObject);
    w.selector = {w.selectorVt, kSelectorId, 10};
    w.definition = {w.definitionVt, kDefinitionId, 10};
    w.stringSet = {w.countedVt, kStringSetId, 10};
    w.token = {w.countedVt, kTokenId, 10};
    w.com = {w.comVt, kComId, 10};
    for (uint32_t i = 0; i < kInteractions; ++i) w.interactions[i] = {w.countedVt, kInteractionIds + i, 10};
    for (uint32_t i = 0; i < kHeld; ++i) w.held[i] = {w.countedVt, kHeldIds + i, 10};
    w.routing = {w.routingVt, kRoutingVbtable, w.routingBaseVt};
    w.routingRefs = 10;
    w.made = 0;
    w.interactionFails = seed % 7 == 3;
    w.log.clear();
    gTrace.clear();
    gBase = &gWorld;
    gBaseSize = sizeof(gWorld);
}

std::vector<uint32_t> References()
{
    std::vector<uint32_t> out;
    const auto add = [&](int32_t refs) { out.push_back(static_cast<uint32_t>(refs)); };
    for (const Fake *fake : {&gWorld.selector, &gWorld.definition, &gWorld.stringSet, &gWorld.token}) add(fake->refs);
    for (const Fake &fake : gWorld.interactions) add(fake.refs);
    for (const Fake &fake : gWorld.held) add(fake.refs);
    add(gWorld.routingRefs);
    add(static_cast<int32_t>(gWorld.life.context.refs));
    for (const Cell *cell : {&gWorld.life.gate, &gWorld.life.serviceC, &gWorld.life.debug}) add(static_cast<int32_t>(cell->refs));
    return out;
}

// ---- the heap blocks of the persons ----

// The live blocks and their sizes, both heaps' (the CRT's, and the general allocator's through AllocatorScope). A new
// block is filled with zeros, so that words nobody writes compare.
struct Blocks {
    struct Block {
        uintptr_t at;
        size_t bytes;
    };
    static constexpr size_t kMost = 4096;
    static inline Block sBlocks[kMost];
    static inline size_t sCount = 0;
    static inline bool sOverflow = false;

    static void Allocated(void *p, size_t bytes)
    {
        if (!p || Find(p)) return; // the general allocator's blocks are reported more than once
        if (sCount == kMost) {
            sOverflow = true;
            return;
        }
        std::memset(p, 0, bytes);
        sBlocks[sCount++] = {reinterpret_cast<uintptr_t>(p), bytes};
    }
    static void Resized(void *p, size_t bytes)
    {
        if (Block *block = Find(p)) block->bytes = bytes;
    }
    static void Freed(void *p)
    {
        if (Block *block = Find(p)) *block = sBlocks[--sCount];
    }
    static Block *Find(const void *p)
    {
        for (size_t i = 0; i < sCount; ++i)
            if (sBlocks[i].at == reinterpret_cast<uintptr_t>(p)) return &sBlocks[i];
        return nullptr;
    }
    static const Block *Holding(uint32_t word) // an end pointer belongs to its block too
    {
        for (size_t i = 0; i < sCount; ++i)
            if (word - sBlocks[i].at <= sBlocks[i].bytes) return &sBlocks[i];
        return nullptr;
    }
    static constexpr difftest::HeapWatcher kWatcher = {&Allocated, &Resized, &Freed};

    Blocks()
    {
        sCount = 0;
        sOverflow = false;
        difftest::WatchHeap(&kWatcher);
    }
    ~Blocks() { difftest::WatchHeap(nullptr); }
    Blocks(const Blocks &) = delete;
    Blocks &operator=(const Blocks &) = delete;
};

// Compares two persons word by word: equal, a vtable pair, the same place in each person, or the same place in two heap
// blocks of one size, which are then compared the same way.
class SameObjects {
public:
    SameObjects(const void *original, const void *ours) : mPersons{Word(original), Word(ours)} {}

    // An empty text when they are the same, else where they differ.
    std::string Compare()
    {
        std::string difference = CompareRange(mPersons[0], mPersons[1], sizeof(cTSPerson), "person", true);
        for (size_t i = 0; i < mQueue.size() && difference.empty(); ++i) {
            const Pair pair = mQueue[i];
            difference = CompareRange(pair.original, pair.ours, pair.bytes, pair.path, false);
        }
        return difference;
    }

private:
    struct Pair {
        uint32_t original, ours;
        size_t bytes;
        std::string path;
    };
    static uint32_t Word(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
    static bool Padding(uint32_t offset)
    {
        static constexpr struct { uint32_t from, to; } kPads[] = {
            {0x31, 0x34}, {0x3e, 0x40}, {0x71, 0x74}, {0x87, 0x88}, {0x8e, 0x90}, {0x18a, 0x18c}, {0x1ce, 0x1d0}, {0x1e3, 0x1e4},
            {0x236, 0x238}, {0x281, 0x284}, {0x29e, 0x2a0}, {0x2a7, 0x2a8}, {0x2e4, 0x2e8}, {0x2e9, 0x2ec}};
        for (const auto &pad : kPads)
            if (offset >= pad.from && offset < pad.to) return true;
        return false;
    }

    std::string CompareRange(uint32_t original, uint32_t ours, size_t bytes, const std::string &path, bool person)
    {
        for (uint32_t at = 0; at < bytes; at += 4) {
            uint32_t words[2] = {};
            const size_t size = bytes - at < 4 ? bytes - at : 4;
            std::memcpy(&words[0], reinterpret_cast<const void *>(uintptr_t{original + at}), size);
            std::memcpy(&words[1], reinterpret_cast<const void *>(uintptr_t{ours + at}), size);
            for (uint32_t b = 0; b < 4 && person; ++b)
                if (Padding(at + b)) words[0] &= ~(0xffu << b * 8), words[1] &= ~(0xffu << b * 8);
            if (SameWord(words[0], words[1], path, at)) continue;
            char text[160];
            std::snprintf(text, sizeof(text), "%s+0x%x: 0x%x / 0x%x", path.c_str(), at, words[0], words[1]);
            return text;
        }
        return {};
    }
    bool SameWord(uint32_t original, uint32_t ours, const std::string &path, uint32_t at)
    {
        if (original - mPersons[0] < sizeof(cTSPerson)) return original - mPersons[0] == ours - mPersons[1];
        const Blocks::Block *const a = Blocks::Holding(original), *const b = Blocks::Holding(ours);
        if (!a && !b) return vtpair::Same(original, ours);
        if (!a || !b || a->bytes != b->bytes || original - a->at != ours - b->at) return false;
        const auto [known, isNew] = mPartner.try_emplace(static_cast<uint32_t>(a->at), static_cast<uint32_t>(b->at));
        if (!isNew) return known->second == b->at;
        char step[16];
        std::snprintf(step, sizeof(step), "+0x%x>", at);
        mQueue.push_back({static_cast<uint32_t>(a->at), static_cast<uint32_t>(b->at), a->bytes, path + step});
        return true;
    }

    const uint32_t mPersons[2];
    std::map<uint32_t, uint32_t> mPartner;
    std::vector<Pair> mQueue;
};

// ---- the functions under test ----

struct Originals {
    using ConstructFn = cTSPerson *(__thiscall *)(void *, void *, void *);
    using DestructFn = void(__thiscall *)(void *);
    ConstructFn construct;
    DestructFn destruct;
    explicit Originals(const difftest::Context &ctx)
        : construct(ctx.Original<ConstructFn>(0x510c50)), destruct(ctx.Original<DestructFn>(0x511990))
    {
    }
};

cTSPerson *Make(const Originals &originals, bool ours, void *memory, uint32_t seed)
{
    gWorld.person = static_cast<const uint8_t *>(memory);
    gWorld.made = 0;
    void *const registry = reinterpret_cast<void *>(uintptr_t{seed % 3 ? 0x12340000 + seed * 4 : 0});
    return ours ? cTSPersonHookAdapters::Construct(memory, nullptr, reinterpret_cast<cITSObjectSelector *>(&gWorld.selector),
                                                   static_cast<ObjectRegistry *>(registry))
                : originals.construct(memory, &gWorld.selector, registry);
}
void Destroy(const Originals &originals, bool ours, cTSPerson *person)
{
    if (ours) cTSPersonHookAdapters::Destruct(person, nullptr);
    else originals.destruct(person);
}

// What every test here runs in.
struct Scene {
    svcfx::AllocatorScope allocator;
    MotiveCurveSetsLoaded curveSets;
    shape::StandIn gzcom{0x1ae18d, &GZCOM, &Stand_GZCOM};
    uint32_t savedMask = ts2_rva_1014408, savedAppMask = ts2_rva_10faf94;
    uint8_t savedFetched = ts2_rva_10dac28;
    Scene()
    {
        gWorld.log.reserve(1 << 14);
        gTrace.reserve(1 << 14);
        ts2_rva_10faf94 = 0x24; // the application's option mask, as if already gathered
    }
    ~Scene()
    {
        gBase = nullptr;
        gBaseSize = 0;
        ts2_rva_10faf94 = savedAppMask;
        ts2_rva_1014408 = savedMask;
        ts2_rva_10dac28 = savedFetched;
    }
};

// The person counts itself through its motives and its learned behaviours. A destructor called directly runs with a
// reference of the caller's on top, so that those two going away do not delete the person under it.
void Hold(cTSPerson *person) { person->cTSObject::AddRef(); }

// ---- a person with everything in it ----

template <class T> T *Held(std::mt19937 &rng) { return reinterpret_cast<T *>(&gWorld.held[(rng() >> 8) % kHeld]); }
std::string RandomText(std::mt19937 &rng) { return std::string((rng() >> 8) % 40, static_cast<char>('a' + (rng() >> 8) % 26)); }

ActionRecord MakeRecord(std::mt19937 &rng)
{
    ActionRecord record;
    record.mStackObjectId = static_cast<uint16_t>(rng());
    record.mName.Text() = RandomText(rng);
    if ((rng() >> 8) % 4) record.mInteraction.Hold(Held<void>(rng));
    return record;
}
ScoreRecord MakeScore(std::mt19937 &rng)
{
    ScoreRecord score{};
    score.mTableAds.resize((rng() >> 8) % 3);
    score.mTraitAds.resize((rng() >> 8) % 3);
    for (auto &ads : score.mTraitAds) ads.resize((rng() >> 8) % 3);
    return score;
}

void Fill(cTSPerson *person, std::mt19937 &rng)
{
    cTSPersonITS &its = person->mITS;
    const auto count = [&] { return (rng() >> 8) % 4; };
    for (std::vector<ActionRecord> *records : {&its.mCandidates, &its.mRejected, &its.mChoices})
        for (uint32_t i = count(); i; --i) records->push_back(MakeRecord(rng));
    for (std::vector<ScoreRecord> *scores : {&its.mCandidateScores, &its.mRejectedScores})
        for (uint32_t i = count(); i; --i) scores->push_back(MakeScore(rng));
    for (uint32_t i = count(); i; --i) its.mRecentActions.emplace_back().mName.Text() = RandomText(rng);
    for (RefCountedDeque *queue : {static_cast<RefCountedDeque *>(&its.mPendingQueue),
                                   static_cast<RefCountedDeque *>(&its.mActionQueue), static_cast<RefCountedDeque *>(&its.mHistory)})
        for (uint32_t i = count() * 2; i; --i) {
            void *const entry = Held<void>(rng);
            queue->PushBack(&entry);
        }
    its.mSelectedInteraction = Held<cITSInteraction>(rng);
    for (uint32_t i = count(); i; --i) its.mReactions.emplace_back(Held<cIGZUnknown>(rng), static_cast<int16_t>(i), true);
    for (PersonRefVector *refs : {&its.mPending, &its.mRefsA, &its.mRefsB})
        for (uint32_t i = count(); i; --i) refs->PushBack(Held<void>(rng));
    if (const uint32_t incs = count()) {
        its.mMotiveIncs.mFirst = std::allocator<MotiveInc>().allocate(incs);
        its.mMotiveIncs.mLast = its.mMotiveIncs.mEnd = its.mMotiveIncs.mFirst + incs;
    }
    for (uint32_t i = count(); i; --i) {
        its.mClosePeople.insert(static_cast<int16_t>(rng()));
        its.mVisiblePeople.insert(static_cast<int16_t>(rng()));
        its.mVisibleObjects.push_back(static_cast<int16_t>(i));
        its.mVisibleIndex[static_cast<int16_t>(rng())] = 1;
        its.mAutonomyBiasRegions.push_back({});
        its.mGroupJoinMembers[{static_cast<int16_t>(rng()), static_cast<int16_t>(i)}].insert(static_cast<int16_t>(rng()));
        its.mFuriousSimRows.insert(static_cast<int16_t>(rng()));
        its.mUnidentified5BC.push_back({});
    }
    its.mActionName.Text() = RandomText(rng);
}

void Differ(difftest::Context &ctx, const char *what, uint32_t seed, const std::vector<uint32_t> &want,
            const std::vector<uint32_t> &got)
{
    size_t at = 0;
    while (at < want.size() && at < got.size() && want[at] == got[at]) ++at;
    ctx.Fail("%s, seed %u: %zu / %zu words, the first difference at %zu: 0x%x / 0x%x", what, seed, want.size(), got.size(), at,
             at < want.size() ? want[at] : 0xdead, at < got.size() ? got[at] : 0xdead);
}

struct Memory {
    alignas(16) uint8_t bytes[sizeof(cTSPerson) + 16];
    void Randomise(uint32_t seed)
    {
        std::mt19937 rng(seed * 2654435761u + 5);
        for (uint8_t &byte : bytes) byte = static_cast<uint8_t>(rng() >> 7);
    }
    bool GuardIntact(uint32_t seed) const
    {
        Memory fresh;
        fresh.Randomise(seed);
        return std::memcmp(fresh.bytes + sizeof(cTSPerson), bytes + sizeof(cTSPerson), 16) == 0;
    }
};

} // namespace

DIFF_TEST(TSPersonLife_Construct, 0x510c50)
{
    const Scene scene;
    const Originals originals(ctx);
    size_t withoutInteractions = 0;
    for (uint32_t seed = 0; seed < 300; ++seed) {
        BuildWorld(seed);
        const InstalledServices services(gWorld.life, seed % 3 != 0);
        Memory memory[2];
        const bool fetched = seed % 2 != 0;
        cTSPerson *made[2];
        std::vector<uint32_t> logs[2], refs[2];
        const Blocks blocks;
        for (int side = 0; side < 2; ++side) {
            memory[side].Randomise(seed);
            gWorld.log.clear();
            gTrace.clear();
            ts2_rva_10dac28 = fetched ? 1 : 0;
            ts2_rva_1014408 = 0x5a5a5a5a;
            made[side] = Make(originals, side == 1, memory[side].bytes, seed);
            const difftest::NotCounted bookkeeping;
            logs[side] = gWorld.log;
            logs[side].insert(logs[side].end(), gTrace.begin(), gTrace.end());
            logs[side].push_back(ts2_rva_10dac28);
            logs[side].push_back(ts2_rva_1014408);
            refs[side] = References();
            for (Fake &fake : gWorld.interactions) fake.refs = 10;
            for (Fake *fake : {&gWorld.selector, &gWorld.definition, &gWorld.stringSet, &gWorld.token}) fake->refs = 10;
            gWorld.routingRefs = 10;
        }
        ++ctx.cases;
        withoutInteractions += gWorld.interactionFails;
        {
            const difftest::NotCounted bookkeeping;
            for (int side = 0; side < 2; ++side) {
                if (made[side] != static_cast<void *>(memory[side].bytes)) ctx.Fail("seed %u: side %d returns another object", seed, side);
                if (!memory[side].GuardIntact(seed)) ctx.Fail("seed %u: side %d writes past the object", seed, side);
            }
            if (logs[0] != logs[1]) Differ(ctx, "the calls", seed, logs[0], logs[1]);
            for (int cell = 0; cell < 4; ++cell) // the lot's services count both sides together; their calls are in the trace
                refs[0].pop_back(), refs[1].pop_back();
            if (refs[0] != refs[1]) Differ(ctx, "the references", seed, refs[0], refs[1]);
            if (logs[0].back() != (fetched ? 0x5a5a5a5au : 0x24u)) ctx.Fail("seed %u: the option mask is not as expected", seed);
            const std::string difference = SameObjects(made[0], made[1]).Compare();
            if (!difference.empty()) ctx.Fail("seed %u: %s", seed, difference.c_str());
            for (int side = 0; side < 2; ++side)
                for (const Face &face : kFaces)
                    if (!vtpair::IsTableOf(vtpair::WordAt(made[side], face.offset), side ? vtpair::Side::Ours : vtpair::Side::Original,
                                           face.rva))
                        ctx.Fail("side %d: the table at +0x%x is not the person's", side, face.offset);
        }
        for (int side = 0; side < 2; ++side) {
            gWorld.person = memory[side].bytes;
            Hold(made[side]);
            Destroy(originals, side == 1, made[side]);
        }
        // The first person of the process makes the pools and statics that stay.
        if (seed != 0 && (Blocks::sCount != 0 || Blocks::sOverflow)) ctx.Fail("seed %u: %zu blocks are left", seed, Blocks::sCount);
        if (ctx.failures.size() > 8) return;
    }
    if (withoutInteractions < 30) ctx.Fail("only %zu cases without interactions", withoutInteractions);
}

// Either constructor's person, filled, then destroyed by either destructor.
DIFF_TEST(TSPersonLife_DestructMatrix, 0x511990, 0x510c50)
{
    const Scene scene;
    const Originals originals(ctx);
    static constexpr const char *kNames[] = {"theirs and theirs", "theirs, our destructor", "our constructor, theirs", "ours and ours"};
    for (int round = 0; round < 251; ++round) {
        const uint32_t seed = round ? static_cast<uint32_t>(round - 1) : 0; // the first case twice: one-time allocations
        std::vector<uint32_t> logs[4], refs[4];
        for (int combination = 0; combination < 4; ++combination) {
            BuildWorld(seed);
            const InstalledServices services(gWorld.life, seed % 3 != 0);
            Memory memory;
            memory.Randomise(seed);
            {
                const Blocks blocks;
                difftest::AllocationCounter counter;
                cTSPerson *const person = Make(originals, (combination & 2) != 0, memory.bytes, seed);
                {
                    std::mt19937 rng(seed * 747796405u + 3);
                    Fill(person, rng);
                }
                Hold(person);
                gWorld.log.clear();
                gTrace.clear();
                Destroy(originals, (combination & 1) != 0, person);
                counter.Stop();
                if (round != 0 && (counter.Blocks() != 0 || Blocks::sCount != 0 || Blocks::sOverflow))
                    ctx.Fail("%s, seed %u: %lld heap blocks, %zu of both heaps are left", kNames[combination], seed,
                             static_cast<long long>(counter.Blocks()), Blocks::sCount);
                if (person->mRefCount != 1)
                    ctx.Fail("%s, seed %u: %u references are left", kNames[combination], seed, person->mRefCount);
            }
            logs[combination] = gWorld.log;
            logs[combination].insert(logs[combination].end(), gTrace.begin(), gTrace.end());
            refs[combination] = References();
        }
        if (round == 0) continue;
        ++ctx.cases;
        for (int combination = 1; combination < 4; ++combination) {
            if (logs[combination] != logs[0]) Differ(ctx, kNames[combination], seed, logs[0], logs[combination]);
            if (refs[combination] != refs[0]) Differ(ctx, kNames[combination], seed, refs[0], refs[combination]);
        }
        for (size_t i = 0; i < 4 + kInteractions + kHeld + 1; ++i)
            if (refs[0][i] != 10) ctx.Fail("seed %u: fake %zu is left with %u references", seed, i, refs[0][i]);
        if (ctx.failures.size() > 8) return;
    }
}

// Slot 3 of the +8 face frees the 0x90c bytes with bit 0 set, on the routes the game takes: its own table, our table, and
// the hook on an object with the game's tables. The last reference gone does the same.
DIFF_TEST(TSPersonLife_DeletingDestructor, 0x512090)
{
    const Scene scene;
    const Originals originals(ctx);
    static constexpr const char *kRoutes[] = {"the game's table", "our table", "the hook", "their last reference", "our last reference"};
    shape::DeleteRecorder deletes;
    for (uint32_t flags : {0u, 1u, 2u, 3u, 0x101u, 0x100u}) {
        for (int route = 0; route < 5; ++route) {
            BuildWorld(1);
            const InstalledServices services(gWorld.life, false);
            void *const block = ::operator new(sizeof(cTSPerson));
            cTSPerson *const person = Make(originals, route == 1 || route == 4, block, 1);
            const bool byRelease = route >= 3;
            void *answer = nullptr;
            if (byRelease) {
                // As in the game, the person has let go of what counts it before its last holder lets go of it.
                Hold(person);
                person->mITS.mLearnedBehaviors = nullptr;
                person->mITS.mMotives = nullptr;
                if (person->mRefCount != 1) ctx.Fail("%s: %u references are left", kRoutes[route], person->mRefCount);
                deletes.Begin();
                reinterpret_cast<uint32_t(__thiscall *)(void *)>(shape::VTableAt(person, 0)[2])(person);
                deletes.End();
            } else {
                Hold(person);
                auto *const face = reinterpret_cast<uint8_t *>(person) + 8;
                deletes.Begin();
                answer = route == 2 ? cTSPersonHookAdapters::DeletingDestructor(person, nullptr, flags)
                                    : reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(shape::VTableAt(face, 0)[3])(face, flags);
                deletes.End();
            }
            ++ctx.cases;
            const bool expected = byRelease || (flags & 1) != 0;
            const bool freed = deletes.Deleted(block);
            if (!byRelease && answer != person) ctx.Fail("flags 0x%x, %s: answers %p", flags, kRoutes[route], answer);
            if (freed != expected) ctx.Fail("flags 0x%x, %s: freed is not %d", flags, kRoutes[route], expected);
            if (freed && !deletes.Is(deletes.Count() - 1, block, sizeof(cTSPerson)))
                ctx.Fail("flags 0x%x, %s: the block is not the last freed, with its size", flags, kRoutes[route]);
            if (gWorld.routingRefs != 10 || gWorld.selector.refs != 10) ctx.Fail("flags 0x%x, %s: not destroyed", flags, kRoutes[route]);
            deletes.Release();
            if (!freed) ::operator delete(block);
        }
    }
}

// ---- the vtables ----

namespace {

uint32_t RvaOf(const void *code)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(code) - reinterpret_cast<uintptr_t>(GameAddress<void>(0)));
}
// The functions a slot runs, one after the other: the entry, then past the jumps and the `this` adjustments of the game's
// thunks. A member that only passes the call on to cTSObject's is such a jump too.
std::vector<uint32_t> TargetsOf(const void *entry)
{
    auto *at = static_cast<const uint8_t *>(entry);
    std::vector<uint32_t> targets{RvaOf(at)};
    for (int hops = 0; hops < 4; ++hops) {
        const uint8_t *next = at;
        if (next[0] == 0x83 && (next[1] == 0xe9 || next[1] == 0xc1)) next += 3;      // sub / add ecx, imm8
        else if (next[0] == 0x81 && (next[1] == 0xe9 || next[1] == 0xc1)) next += 6; // the same with imm32
        if (next[0] == 0xe9) {
            int32_t distance;
            std::memcpy(&distance, next + 1, 4);
            at = next + 5 + distance;
        } else if (next[0] == 0xeb) {
            at = next + 2 + static_cast<int8_t>(next[1]);
        } else {
            break;
        }
        targets.push_back(RvaOf(at));
    }
    return targets;
}
bool Reaches(const void *entry, uint32_t rva)
{
    const std::vector<uint32_t> targets = TargetsOf(entry);
    return std::find(targets.begin(), targets.end(), rva) != targets.end();
}

struct SlotRow {
    unsigned slot;
    uint32_t rva; // the body, past the thunks
    const char *name;
    void *member; // the vcall thunk behind &Class::Member: names the slot our compiler gave it
};
#define PRIMARY_ROW(slot, rva, Method) {slot, rva, #Method, shape::MemberCodeWord(&cTSPerson::Method)},
#define FACE_ROW(slot, rva, Method) {slot, rva, #Method, shape::MemberCodeWord(&cTSPersonITS::Method)},

// The slots of the primary table that are a person's own: cTSObject's that it overrides, then the nine it adds.
const std::vector<SlotRow> &PrimaryRows()
{
    static const std::vector<SlotRow> rows = {
        PRIMARY_ROW(0, 0x51e870, QueryInterface)
        PRIMARY_ROW(1, 0x512780, AddRef)
        PRIMARY_ROW(2, 0x51fa00, Release)
        PRIMARY_ROW(3, 0x524440, Write)
        PRIMARY_ROW(4, 0x51e9d0, Read)
        PRIMARY_ROW(5, 0x519480, GetGZCLSID)
        PRIMARY_ROW(37, 0x520a10, SetLevel)
        PRIMARY_ROW(65, 0x518e00, GetFootprintRects)
        PRIMARY_ROW(119, 0x512b30, HasStateFlags14)
        PRIMARY_ROW(170, 0x51e7e0, SetFacing)
        PRIMARY_ROW(171, 0x520a90, SetPosition)
        PRIMARY_ROW(198, 0x51da50, InitializeObject)
        PRIMARY_ROW(211, 0x51db40, NotifyObjectEventA)
        PRIMARY_ROW(212, 0x51d860, NotifyObjectEventB)
        PRIMARY_ROW(234, 0x300a0, SetWalkPending)
        PRIMARY_ROW(259, 0x513170, DecayNeedStep)
        PRIMARY_ROW(299, 0x518060, GetNameInto)
        PRIMARY_ROW(330, 0x140fe0, PlaceFootprintRects)
        PRIMARY_ROW(331, 0x147480, UnplaceFootprintRects)
        PRIMARY_ROW(332, 0x51e4c0, RunPrimitive)
        PRIMARY_ROW(334, 0x51c800, HandleObjectReset)
        PRIMARY_ROW(335, 0x522340, UnidentifiedSlot335)
        PRIMARY_ROW(336, 0x51df90, OnDetach)
        PRIMARY_ROW(337, 0x51dd40, ShouldSkipReset)
        PRIMARY_ROW(340, 0x51dbd0, OnPhaseAdvance)
        PRIMARY_ROW(341, 0x51dd10, UnidentifiedSlot341)
        PRIMARY_ROW(343, 0x51e320, OnRunFinished)
        PRIMARY_ROW(345, 0x51d8f0, UnidentifiedSlot345)
        PRIMARY_ROW(359, 0x522e40, UpdateClosePeople)
        PRIMARY_ROW(360, 0x523fe0, UpdateVisiblePeople)
        PRIMARY_ROW(361, 0x522110, SetMotiveDelta)
        PRIMARY_ROW(362, 0x522300, TestInteractingWith)
        PRIMARY_ROW(363, 0x51d6f0, OnClosePeopleChanged)
        PRIMARY_ROW(364, 0x51e670, OnVisiblePeopleChanged)
        PRIMARY_ROW(365, 0x51da20, NotifyWantFearService)
        PRIMARY_ROW(366, 0x51b5b0, GetRankScale)
        PRIMARY_ROW(367, 0x517030, CollectReachableRooms)
    };
    return rows;
}
const std::vector<SlotRow> &TreeSimRows()
{
    static const std::vector<SlotRow> rows = {
        PRIMARY_ROW(7, 0x51b870, ReadOperand)
        PRIMARY_ROW(9, 0x5213b0, OnFramePopped)
        PRIMARY_ROW(36, 0x51b840, RunToCompletion)
    };
    return rows;
}
// Every slot of the cITSPerson face.
const std::vector<SlotRow> &PersonFaceRows()
{
    static const std::vector<SlotRow> rows = {
        FACE_ROW(0, 0x51e870, QueryInterface)
        FACE_ROW(1, 0x512780, AddRef)
        FACE_ROW(2, 0x51fa00, Release)
        FACE_ROW(3, 0x524440, Write)
        FACE_ROW(4, 0x51e9d0, Read)
        FACE_ROW(5, 0x519480, GetGZCLSID)
        FACE_ROW(6, 0x512840, UnidentifiedSlot6)
        FACE_ROW(7, 0x512840, GetPersonObject)
        FACE_ROW(8, 0x512840, GetSimObject)
        FACE_ROW(9, 0x512847, GetTreeSim)
        FACE_ROW(10, 0x51aa40, GetPersonData)
        FACE_ROW(11, 0x520a70, SetPersonData)
        FACE_ROW(12, 0x51aa50, GetPersonDataTable)
        FACE_ROW(13, 0x519d30, GetMotive)
        FACE_ROW(14, 0x520a30, SetMotive)
        FACE_ROW(15, 0x519d60, GetAutonomyScoreTable)
        FACE_ROW(16, 0x51a960, GetOldMotivePtr)
        FACE_ROW(17, 0x519d70, GetMotives)
        FACE_ROW(18, 0x517b40, GetMappedAgeStage)
        FACE_ROW(19, 0x51b480, GetAgeCategory)
        FACE_ROW(20, 0x51aa60, GetLifeStage)
        FACE_ROW(21, 0x51b0f0, BodyKind)
        FACE_ROW(22, 0x51b080, GetAgeFlag)
        FACE_ROW(23, 0x51b0e0, GetGenderFlag)
        FACE_ROW(24, 0x5144a0, DumpScoredInteractions)
        FACE_ROW(25, 0x519d90, GetNextClosePerson)
        FACE_ROW(26, 0x51a020, GetNextVisibleObject)
        FACE_ROW(27, 0x5194a0, FindLinkedSimRow)
        FACE_ROW(28, 0x519cd0, GetScaledMotive3)
        FACE_ROW(29, 0x51c040, HasLinkedObjectInfo)
        FACE_ROW(30, 0x51c210, PicksBestOnly)
        FACE_ROW(31, 0x51c0d0, IsAutonomyEnabled)
        FACE_ROW(32, 0x51c160, GetUnidentified492Bit1)
        FACE_ROW(33, 0x51c0a0, GetUnidentified3EABit0)
        FACE_ROW(34, 0x51c080, GetUnidentified3EABit1)
        FACE_ROW(35, 0x51b7d0, GetPersonFlags4A)
        FACE_ROW(36, 0x51c0b0, IsMale)
        FACE_ROW(37, 0x51c070, IsFemale)
        FACE_ROW(38, 0x51c090, IsHuman)
        FACE_ROW(39, 0x51bf60, IsBaby)
        FACE_ROW(40, 0x51c1c0, IsToddler)
        FACE_ROW(41, 0x51bf80, IsChild)
        FACE_ROW(42, 0x51c190, IsTeen)
        FACE_ROW(43, 0x51c220, IsYoungAdult)
        FACE_ROW(44, 0x51bef0, IsAdult)
        FACE_ROW(45, 0x51c010, IsElder)
        FACE_ROW(46, 0x51bf20, IsPet)
        FACE_ROW(47, 0x51bf30, IsYoungPet)
        FACE_ROW(48, 0x51bec0, IsPetCode19To50)
        FACE_ROW(49, 0x51bfe0, IsPetCodeAbove50)
        FACE_ROW(50, 0x5196e0, RequiresMinimumScore)
        FACE_ROW(51, 0x51c170, IsMotive11Negative)
        FACE_ROW(52, 0x517f70, GetAgeMask)
        FACE_ROW(53, 0x51bfb0, PassesMarker0xCBCheck)
        FACE_ROW(54, 0x51c140, IsSimObjectFlag2Set)
        FACE_ROW(55, 0x51c130, GetPersonFlags9EBit3)
        FACE_ROW(56, 0x51c0c0, IsAutonomyForced)
        FACE_ROW(57, 0x519d80, GetSimRow)
        FACE_ROW(58, 0x520a50, SetNeighborId)
        FACE_ROW(59, 0x522470, SetSearching)
        FACE_ROW(60, 0x51b760, GetActionStringInteractions)
        FACE_ROW(61, 0x51b770, GetActionStringEntries)
        FACE_ROW(62, 0x51a7d0, GetNextLinkedConstant)
        FACE_ROW(63, 0x518e60, GetAdjustedNextLinkedConstant1003)
        FACE_ROW(64, 0x5191d0, GetAvailableInfluence)
        FACE_ROW(65, 0x519c50, GetLinkedConstant100D)
        FACE_ROW(66, 0x518d90, GetPersonLinkFlag)
        FACE_ROW(67, 0x5195a0, GetLinkedFemaleTextOffset)
        FACE_ROW(68, 0x519a40, GetLinkedObjectInfo)
        FACE_ROW(69, 0x519aa0, GetLinkedText1)
        FACE_ROW(70, 0x5198e0, GetLinkedText2)
        FACE_ROW(71, 0x518040, GetLinkedObjectName)
        FACE_ROW(72, 0x5196c0, GetLinkedConstant1002)
        FACE_ROW(73, 0x51b570, GetLinkedConstant1001)
        FACE_ROW(74, 0x51aa30, GetPersonData3F)
        FACE_ROW(75, 0x51b120, GetScaledLinkedConstant)
        FACE_ROW(76, 0x51b780, GetPersonData45)
        FACE_ROW(77, 0x518db0, GetLinkedConstant101A)
        FACE_ROW(78, 0x517b90, GetInteractionFactor)
        FACE_ROW(79, 0x51a980, GetObjectBonus)
        FACE_ROW(80, 0x51ae30, GetObjectInfoA8)
        FACE_ROW(81, 0x51ae90, GetInfoA8Text)
        FACE_ROW(82, 0x51b290, GetSchoolConstant101A)
        FACE_ROW(83, 0x51b340, GetPersonData38)
        FACE_ROW(84, 0x51b350, GetSchoolConstant1002)
        FACE_ROW(85, 0x51b590, GetSchoolConstant1001)
        FACE_ROW(86, 0x51b390, GetSchoolObjectInfo)
        FACE_ROW(87, 0x51b3f0, GetSchoolText1)
        FACE_ROW(88, 0x51b2b0, GetSchoolText2)
        FACE_ROW(89, 0x51b370, CopySchoolName)
        FACE_ROW(90, 0x518360, GetMajorSemesterText1)
        FACE_ROW(91, 0x518290, GetMajorSemesterText2)
        FACE_ROW(92, 0x518400, GetMajorConstant1002)
        FACE_ROW(93, 0x518330, GetMajorConstant1003Total)
        FACE_ROW(94, 0x518d20, GetSemesterYear)
        FACE_ROW(95, 0x518cc0, GetSemester)
        FACE_ROW(96, 0x518c40, CopyMajorName)
        FACE_ROW(97, 0x518c20, CopyMajorText)
        FACE_ROW(98, 0x518c60, GetMajorObjectInfo)
        FACE_ROW(99, 0x518520, InterpolatePersonData53)
        FACE_ROW(100, 0x518ab0, RankPersonData04)
        FACE_ROW(101, 0x5187c0, GetPersonData04)
        FACE_ROW(102, 0x518840, FindMajorConstantAbove999)
        FACE_ROW(103, 0x5187d0, GetReversedADNibble)
        FACE_ROW(104, 0x518810, GetMajorConstantForAD)
        FACE_ROW(105, 0x518960, GetMajorConstantForKey)
        FACE_ROW(106, 0x518510, GetPersonDataAD)
        FACE_ROW(107, 0x518d10, GetPersonDataAC)
        FACE_ROW(108, 0x518cf0, GetMajorConstant2002_0)
        FACE_ROW(109, 0x5187a0, GetMajorConstant2002_4)
        FACE_ROW(110, 0x518a40, RankPersonData53)
        FACE_ROW(111, 0x5180f0, RankMajorConstant2002)
        FACE_ROW(112, 0x518270, GetMajorConstant2002_1)
        FACE_ROW(113, 0x51b790, GetPersonDataC8)
        FACE_ROW(114, 0x51aa80, GetRunningTargetObjectGuid)
        FACE_ROW(115, 0x51ac60, GetRunningTargetContainerGuid)
        FACE_ROW(116, 0x51aa70, GetTargetObjectId)
        FACE_ROW(117, 0x51ac50, GetTargetContainerId)
        FACE_ROW(118, 0x51a970, GetUnidentified5B6)
        FACE_ROW(119, 0x520bb0, SetTargetObjectId)
        FACE_ROW(120, 0x520bc0, SetTargetContainerId)
        FACE_ROW(121, 0x520a60, SetUnidentified5B6)
        FACE_ROW(122, 0x512120, PushInteraction)
        FACE_ROW(123, 0x51fa30, CancelInteraction)
        FACE_ROW(124, 0x512c00, TryCancelInteraction)
        FACE_ROW(125, 0x512a30, CanCancelInteraction)
        FACE_ROW(126, 0x512e40, GetPendingCount)
        FACE_ROW(127, 0x512e70, GetActionQueueCount)
        FACE_ROW(128, 0x5127d0, HasPendingBelowPriority)
        FACE_ROW(129, 0x5196f0, GetPendingAt)
        FACE_ROW(130, 0x519740, GetActionAt)
        FACE_ROW(131, 0x519bf0, GetPreviousInteraction)
        FACE_ROW(132, 0x518d80, GetCurrentInteraction)
        FACE_ROW(133, 0x518da0, GetSelectedInteraction)
        FACE_ROW(134, 0x512e50, GetStackObjectCount)
        FACE_ROW(135, 0x51a8d0, GetStackObjectAt)
        FACE_ROW(136, 0x51a910, GetStackObjectWordAt)
        FACE_ROW(137, 0x51b7f0, IsInteractingWith)
        FACE_ROW(138, 0x5212f0, HasPendingInterrupt)
        FACE_ROW(139, 0x519790, GetUnidentified2EC)
        FACE_ROW(140, 0x520a00, SetUnidentified2EC)
        FACE_ROW(141, 0x51bd70, UpdateUnidentified2EC)
        FACE_ROW(142, 0x518d40, GetAnimDefSource)
        FACE_ROW(143, 0x519c70, CopyMoodEntries)
        FACE_ROW(144, 0x51c530, IsPrimaryOwnerOf)
        FACE_ROW(145, 0x5197a0, GetInventory)
        FACE_ROW(146, 0x5197a0, GetSimInventory)
        FACE_ROW(147, 0x519c00, GetActionParameters)
        FACE_ROW(148, 0x519c30, GetUnidentified5F4)
        FACE_ROW(149, 0x5126f0, SetTemporaryObject)
        FACE_ROW(150, 0x516fd0, CollectReachableRooms)
        FACE_ROW(151, 0x520880, SetMirroredDataB2)
        FACE_ROW(152, 0x520860, SetMirroredDataB0)
        FACE_ROW(153, 0x512b50, CanPutInPersonalInventory)
        FACE_ROW(154, 0x512df0, StoreObjectRecords)
        FACE_ROW(155, 0x512e80, LoadFromSimInventory)
        FACE_ROW(156, 0x512fd0, LoadFromLotInventory)
        FACE_ROW(157, 0x519430, ReadObjectRecordIds)
        FACE_ROW(158, 0x520080, DeleteObjectRecords)
        FACE_ROW(159, 0x51e840, DecrementCooldownCounter)
        FACE_ROW(160, 0x51e7f0, DecayPersonDataAC)
        FACE_ROW(161, 0x51b7e0, HasLearnedBehaviorOfKind)
        FACE_ROW(162, 0x519c40, CollectLearnedBehaviors)
        FACE_ROW(163, 0x518d30, CollectRequiredCommands)
        FACE_ROW(164, 0x51c030, IsTargetCoolingDown)
        FACE_ROW(165, 0x51b620, RankPersonData14)
        FACE_ROW(166, 0x523f40, ApplyPetScale)
        FACE_ROW(167, 0x522430, SetExtraBit)
        FACE_ROW(168, 0x51c1e0, TestExtraBit)
        FACE_ROW(169, 0x512d50, ClearExtraWords)
        FACE_ROW(170, 0x51b7a0, GetExtraWord)
        FACE_ROW(171, 0x5212c0, SetExtraWord)
    };
    return rows;
}

// The hook of a person's own member behind a slot: not a base's, and not a body folded with other classes'.
const HookSpec *PersonHookBehind(const void *entry)
{
    for (uint32_t rva : TargetsOf(entry))
        for (const HookSpec *hook : RegisteredHooks())
            if (hook->rva == rva && std::strncmp(hook->name, "cTSPerson", 9) == 0) return hook;
    return nullptr;
}

} // namespace

// Each slot of our tables holds the member whose body the game has in that slot, and a person changes the same slots of
// cTSObject's tables in both.
DIFF_TEST(TSPersonVtable_SlotForSlot, 0xdced48, 0xdcf30c, 0xdcf3d8, 0xdcf3f4, 0xdcf430)
{
    const std::vector<SlotRow> none;
    const std::vector<SlotRow> *const rows[] = {&PrimaryRows(), &TreeSimRows(), &none, &none, &PersonFaceRows()};
    for (unsigned f = 0; f < 5; ++f) {
        const Face &face = kFaces[f];
        void *const *const game = shape::GameVTable(face.rva);
        void *const *const ours = vtpair::OurTable(face.rva);
        if (!ours) {
            ctx.Fail("no table of ours for 0x%x", face.rva);
            continue;
        }
        for (const SlotRow &row : *rows[f]) {
            ++ctx.cases;
            uint32_t offset = 0;
            if (!shape::VcallThunkOffset(row.member, &offset) || offset != row.slot * 4)
                ctx.Fail("+0x%x slot %u: our compiler has %s in slot %u", face.offset, row.slot, row.name, offset / 4);
            if (!Reaches(game[row.slot], row.rva))
                ctx.Fail("+0x%x slot %u: the game has 0x%x there, not %s", face.offset, row.slot, RvaOf(game[row.slot]), row.name);
        }
        if (!face.baseRva) {
            if (rows[f]->size() != face.slots) ctx.Fail("%zu of %u slots are listed", rows[f]->size(), face.slots);
            continue;
        }
        void *const *const gameBase = shape::GameVTable(face.baseRva);
        void *const *const ourBase = vtpair::OurTable(face.baseRva);
        for (unsigned slot = 0; slot < face.baseSlots; ++slot) {
            ++ctx.cases;
            const bool gameChanges = game[slot] != gameBase[slot], oursChanges = ours[slot] != ourBase[slot];
            if (gameChanges != oursChanges)
                ctx.Fail("+0x%x slot %u: the game's person %s it, ours %s it", face.offset, slot, gameChanges ? "overrides" : "keeps",
                         oursChanges ? "overrides" : "keeps");
        }
    }
}

// The hooks of the functions a slot reaches name our member, but must not call it through the slot: the game's object has
// the hooked original there, which would jump back to the hook for ever. Each hook runs on an object whose tables are
// nothing but traps, and the first one it hits must not be its own.
namespace {
constexpr DWORD kTrapHit = 0xe0545250;
struct Trap {
    int face = -1;
    unsigned slot = 0;
} gTrap;

template <unsigned Face, unsigned Slot> void __cdecl HitTrap()
{
    gTrap = {static_cast<int>(Face), Slot};
    RaiseException(kTrapHit, 0, 0, nullptr);
}
template <unsigned Face, unsigned... Slots> void FillTraps(void **table, std::integer_sequence<unsigned, Slots...>)
{
    ((table[Slots] = Address(&HitTrap<Face, Slots>)), ...);
}
void *gPersonTraps[5][368];

// Calls `code` with `self` in ecx and zeros for the arguments, whose number it does not know: the stack is put back.
__declspec(noinline) void CallWithZeros(void *code, void *self)
{
    __asm {
        push ebx
        push esi
        push edi
        mov ebx, esp
        mov eax, code
        mov ecx, self
        push 0
        push 0
        push 0
        push 0
        push 0
        push 0
        push 0
        push 0
        xor edx, edx
        call eax
        mov esp, ebx
        pop edi
        pop esi
        pop ebx
    }
}
// Runs it up to the first trap; a body that gets anywhere without one ends in a null pointer sooner or later, or returns.
void RunToFirstTrap(void *code, void *self)
{
    gTrap = {};
    __try {
        CallWithZeros(code, self);
    } __except (GetExceptionCode() == kTrapHit || GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER
                                                                                                : EXCEPTION_CONTINUE_SEARCH) {
    }
    __asm { emms } // what a body cut short, or one that answers a float, left on the x87 stack
}
} // namespace

DIFF_TEST(TSPersonVtable_HooksNeverLoop, 0xdced48, 0xdcf30c, 0xdcf3d8, 0xdcf3f4, 0xdcf430)
{
    FillTraps<0>(gPersonTraps[0], std::make_integer_sequence<unsigned, 368>());
    FillTraps<1>(gPersonTraps[1], std::make_integer_sequence<unsigned, 50>());
    FillTraps<2>(gPersonTraps[2], std::make_integer_sequence<unsigned, 6>());
    FillTraps<3>(gPersonTraps[3], std::make_integer_sequence<unsigned, 14>());
    FillTraps<4>(gPersonTraps[4], std::make_integer_sequence<unsigned, 172>());
    size_t hooked = 0;
    for (unsigned f = 0; f < 5; ++f) {
        void *const *const game = shape::GameVTable(kFaces[f].rva);
        for (unsigned slot = 0; slot < kFaces[f].slots; ++slot) {
            const HookSpec *const hook = PersonHookBehind(game[slot]);
            if (!hook) continue;
            ++hooked;
            ++ctx.cases;
            uint32_t offset;
            if (shape::VcallThunkOffset(hook->replacement, &offset)) ctx.Fail("%s: the hook is a virtual call", hook->name);
            alignas(16) uint8_t bytes[sizeof(cTSPerson)] = {};
            for (unsigned face = 0; face < 5; ++face) shape::VTableAt(bytes, kFaces[face].offset) = gPersonTraps[face];
            // A thunk's body takes the whole object, any other the face.
            const bool thunk = RvaOf(game[slot]) != hook->rva;
            RunToFirstTrap(hook->replacement, thunk ? bytes : bytes + kFaces[f].offset);
            if (gTrap.face >= 0 && Reaches(shape::GameVTable(kFaces[gTrap.face].rva)[gTrap.slot], hook->rva))
                ctx.Fail("%s (0x%x): the hook calls slot %u of the +0x%x face, its own", hook->name, hook->rva, gTrap.slot,
                         kFaces[gTrap.face].offset);
        }
    }
    if (hooked < 180) ctx.Fail("only %zu hooked slots", hooked);
}

// Calls through OurFace and OurPerson (tests/ts_person_ours.h) name the body: the object's tables here are null.
DIFF_TEST(TSPersonVtable_OursIsCalledDirectly, 0xdcf430)
{
    alignas(16) uint8_t bytes[sizeof(cTSPerson)] = {};
    auto *const person = reinterpret_cast<OurPerson *>(bytes);
    person->mITS.mPersonData[5] = 0x1234;
    ++ctx.cases;
    if ((Ours(person->mITS).GetPersonData(5, 0) & 0xffff) != 0x1234) ctx.Fail("OurFace::GetPersonData");
    if (Ours(person->mITS).GetPersonObject() != person) ctx.Fail("OurFace::GetPersonObject");
    if (person->GetGZCLSID() != 0x50455253) ctx.Fail("OurPerson::GetGZCLSID");
    if (person->UnplaceFootprintRects() != 0) ctx.Fail("OurPerson::UnplaceFootprintRects");
}

// ---- the slots that pass a call on, and the ones that do nothing ----

namespace {
struct Passed {
    uint32_t tag, self, words[7];
};
Passed gPassed;
uint32_t gAnswer;
const uint8_t *gSelf;

// A stand-in for the body behind a slot: what it was given, and an answer with every bit of it in use.
template <uint32_t Tag, class... A> uint32_t __fastcall Stand(const uint8_t *self, void *, A... args)
{
    gPassed = {Tag, static_cast<uint32_t>(self - gSelf), {}};
    uint32_t i = 0;
    ((gPassed.words[i++] = args), ...);
    return gAnswer;
}

struct Pass {
    const char *name;
    unsigned face, slot, arguments;
    uint32_t tag, mask; // how much of eax the callers read
};

template <unsigned... I> uint32_t CallSlot(void *code, void *self, const uint32_t *words, std::integer_sequence<unsigned, I...>)
{
    return reinterpret_cast<uint32_t(__thiscall *)(void *, decltype(words[I] + 0)...)>(code)(self, words[I]...);
}
uint32_t CallSlot(void *code, void *self, const uint32_t *words, unsigned count)
{
    switch (count) {
    case 0: return CallSlot(code, self, words, std::make_integer_sequence<unsigned, 0>());
    case 1: return CallSlot(code, self, words, std::make_integer_sequence<unsigned, 1>());
    case 2: return CallSlot(code, self, words, std::make_integer_sequence<unsigned, 2>());
    case 3: return CallSlot(code, self, words, std::make_integer_sequence<unsigned, 3>());
    default: return CallSlot(code, self, words, std::make_integer_sequence<unsigned, 7>());
    }
}
} // namespace

DIFF_TEST(TSPersonVtable_PassedOnSlots, 0x51b7e0, 0x518d30, 0x51c030, 0x51da50, 0x51e4c0, 0x51b870, 0x522110, 0x522300)
{
    using U = uint32_t;
    void *const *const primary = vtpair::OurTable(kFaces[kPrimary].rva);
    const shape::StandIn initialise{0x51da50, &PrimPersonObject::InitializePerson, &Stand<1, U>};
    const shape::StandIn dispatch{0x51e4c0, &PrimDispatchPerson::Dispatch, &Stand<2, U, U, U>};
    const shape::StandIn operand{0x51b870, &PersonOperandSource::Read, &Stand<3, U, U, U, U, U, U, U>};
    const shape::StandIn delta{0x522110, &PrimPersonObject::Prim1D, &Stand<4, U, U>};
    const shape::StandIn interacting{0x522300, &PrimPersonObject::Prim25, &Stand<5, U, U>};
    const shape::StandIn write{0x524440, primary[3], &Stand<6, U>};
    const shape::StandIn read{0x51e9d0, primary[4], &Stand<7, U>};
    const shape::StandIn kind{0x55cfe0, &cTSLearnedBehaviors::HasKind, &Stand<8, U>};
    const shape::StandIn commands{0x55c810, &cTSLearnedBehaviors::CollectRequiredCommands, &Stand<9, U>};
    const shape::StandIn cooling{0x55d1d0, &cTSLearnedBehaviors::IsTargetCoolingDown, &Stand<10>};
    static constexpr Pass kPasses[] = {
        {"InitializeObject", kPrimary, 198, 1, 1, 0},           {"RunPrimitive", kPrimary, 332, 3, 2, 0xff},
        {"SetMotiveDelta", kPrimary, 361, 2, 4, 0xffffffff},    {"TestInteractingWith", kPrimary, 362, 2, 5, 0xffffffff},
        {"ReadOperand", kTreeSim, 7, 7, 3, 0xffff},             {"Write", kPersonFace, 3, 1, 6, 0xff},
        {"Read", kPersonFace, 4, 1, 7, 0xff},                   {"HasLearnedBehaviorOfKind", kPersonFace, 161, 1, 8, 0xff},
        {"CollectRequiredCommands", kPersonFace, 163, 1, 9, 0}, {"IsTargetCoolingDown", kPersonFace, 164, 0, 10, 0xff},
    };
    std::mt19937 rng(12);
    alignas(8) uint8_t behaviors[sizeof(cTSLearnedBehaviors)] = {};
    for (int round = 0; round < 200; ++round)
        for (const Pass &pass : kPasses) {
            uint32_t words[7];
            for (uint32_t &word : words) word = rng();
            gAnswer = rng();
            Passed passed[2];
            uint32_t answers[2];
            for (int side = 0; side < 2; ++side) {
                alignas(16) uint8_t bytes[sizeof(cTSPerson)] = {};
                for (const Face &face : kFaces)
                    shape::VTableAt(bytes, face.offset) =
                        side ? const_cast<void **>(vtpair::OurTable(face.rva)) : shape::GameVTable(face.rva);
                RawPointer(reinterpret_cast<cTSPerson *>(bytes)->mITS.mLearnedBehaviors) = reinterpret_cast<cTSLearnedBehaviors *>(behaviors);
                gSelf = pass.tag >= 8 ? behaviors : bytes;
                gPassed = {};
                void *const self = bytes + kFaces[pass.face].offset;
                answers[side] = CallSlot(shape::VTableAt(self, 0)[pass.slot], self, words, pass.arguments) & pass.mask;
                passed[side] = gPassed;
            }
            ++ctx.cases;
            if (passed[0].tag != pass.tag) ctx.Fail("%s: the original reaches %u", pass.name, passed[0].tag);
            if (std::memcmp(&passed[0], &passed[1], sizeof(Passed)) != 0 || answers[0] != answers[1])
                ctx.Fail("%s: tag %u / %u, this +0x%x / +0x%x, first word 0x%x / 0x%x, answer 0x%x / 0x%x", pass.name, passed[0].tag,
                         passed[1].tag, passed[0].self, passed[1].self, passed[0].words[0], passed[1].words[0], answers[0], answers[1]);
            if (ctx.failures.size() > 8) return;
        }
}

// The five faces' own IUnknown, the cITSPerson face's class id and ways back to the person, and the three slots a person
// leaves empty.
DIFF_TEST(TSPersonVtable_IdentitySlots, 0x512780, 0x51fa00, 0x512840, 0x512847)
{
    const Scene scene;
    const Originals originals(ctx);
    BuildWorld(4);
    const InstalledServices services(gWorld.life, false);
    const auto memory = std::make_unique<Memory[]>(2);
    static constexpr uint32_t kIds[] = {1, 0x3ac12b12, 0x9b25d760, 0x9b25d761, 0x9b25d762, 0xfc5ecc3d, 0, 0x12345678};
    std::vector<uint32_t> seen[2];
    for (int side = 0; side < 2; ++side) {
        cTSPerson *const person = Make(originals, side == 1, memory[side].bytes, 4);
        Hold(person);
        std::vector<uint32_t> &out = seen[side];
        const auto call = [&](unsigned f, unsigned slot, std::initializer_list<uint32_t> words) {
            void *const self = memory[side].bytes + kFaces[f].offset;
            return CallSlot(shape::VTableAt(self, 0)[slot], self, words.begin(), static_cast<unsigned>(words.size()));
        };
        const auto offset = [&](uint32_t pointer) { return PersonOffset(reinterpret_cast<const void *>(uintptr_t{pointer})); };
        for (unsigned f = 0; f < 5; ++f)
            for (uint32_t id : kIds) {
                uint32_t got = 0;
                out.push_back(call(f, 0, {id, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&got))}) & 0xff);
                out.push_back(got ? offset(got) : 0xffff);
                out.push_back(person->mRefCount);
                out.push_back(call(f, 1, {}));
                out.push_back(call(f, 2, {}));
            }
        out.push_back(call(kPersonFace, 5, {}));
        for (unsigned slot : {6u, 7u, 8u, 9u}) out.push_back(offset(call(kPersonFace, slot, {})));
        const std::vector<uint8_t> before(memory[side].bytes, memory[side].bytes + sizeof(cTSPerson));
        call(kPrimary, 234, {0xffffffff});
        call(kPrimary, 330, {});
        out.push_back(call(kPrimary, 331, {}) & 0xff);
        if (std::memcmp(before.data(), memory[side].bytes, before.size()) != 0) ctx.Fail("side %d: an empty slot writes", side);
        person->mRefCount = 3; // the two of its own and ours
        Destroy(originals, side == 1, person);
    }
    ++ctx.cases;
    if (seen[0] != seen[1]) Differ(ctx, "identity", 4, seen[0], seen[1]);
    if (seen[0].back() != 0) ctx.Fail("slot 331 answers %u", seen[0].back());
}
