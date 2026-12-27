// Differential tests for cTSLearnedBehavior (one behaviour with its score) and cTSLearnedBehaviors (the collector) in
// src/ts/cTSLearnedBehavior.*. Fixture: tests/ts_services_fixture.h (the game's managers as recording fakes).
//
// Two routes (docs/lane/test/shape-classes.md): our object through our own vtables, in the slot where the game's vtable
// holds the original RVA; and the RVA hook's adapter on an object with the game's vtables, whose own slot is a trap.
#include "ts/cTSLearnedBehavior.h"
#include "ts_services_fixture.h"

#include "game/owned.h"
#include "simantics/ServiceRefVector.h"
#include "ts/DataTableValue.h"
#include "ts/cTSString.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <new>
#include <random>
#include <string>
#include <vector>

using CommandGuids = std::map<int32_t, uint32_t>;
TS2_OWNED_STATIC(CommandGuids, 10db07c);

namespace {
using namespace svcfx;
using Behavior = cTSLearnedBehavior;
using Behaviors = cTSLearnedBehaviors;

constexpr uint32_t kPersonId = 0x5a69d3d5, kNeighborId = 0x3b43bf8a;
constexpr unsigned kBehaviors = 4; // behaviour objects (the fakes from kObject on, each with a definition)
enum : unsigned { kGlobals, kObjectDefs, kNeighbors, kNeighbor, kPerson, kRecord, kTarget, kTree, kOut, kObject, kDefinition = kObject + kBehaviors, kOld = kDefinition + kBehaviors };

enum Route { kVTableRoute, kAdapterRoute, kRoutes };
constexpr int kVTableRouteAlone = 1; // a route count for Compare: the first route only
const char *const kRouteNames[] = {"vtable", "adapter"};

// ---- the two classes' vtables ----

constexpr uint32_t kBehaviorFaces[] = {0, 8};
constexpr uint32_t kBehaviorTables[] = {Behavior::kOriginalVTable, Behavior::kOriginalFaceVTable};
constexpr unsigned kBehaviorSlots[] = {6, 10};
constexpr uint32_t kCollectorTables[] = {Behaviors::kOriginalVTable};
constexpr unsigned kCollectorSlots = 6;

// Our vtables: the words our constructors store.
void **const *OurBehaviorTables()
{
    static void **tables[2];
    if (!tables[0]) {
        alignas(8) uint8_t bytes[sizeof(Behavior)];
        auto *behavior = ::new (bytes) Behavior(0, 0);
        for (unsigned f = 0; f < 2; ++f) tables[f] = shape::VTableAt(bytes, kBehaviorFaces[f]);
        behavior->Behavior::~Behavior();
    }
    return tables;
}
const shape::OurTables<1> &OurCollector()
{
    static constexpr uint32_t kFace[] = {0};
    return shape::Ours<Behaviors>(kFace);
}

int gTraps = 0;
void *gTrapped[2][10];

uint32_t BehaviorWord(uint32_t word, unsigned index)
{
    if (index != 0 && index != 2) return word;
    void **const *ours = OurBehaviorTables();
    const uint32_t trapped[] = {P(gTrapped[0]), P(gTrapped[1])};
    return shape::VtCode(word, 2, shape::GameTables{kBehaviorTables}, ours, trapped);
}

// A behaviour with the game's vtables, as the original makes it (inline in Collect; there is no constructor to call).
Behavior *GameBehavior(void *bytes, uint32_t id, int32_t score)
{
    Behavior *behavior = ::new (bytes) Behavior(id, score);
    for (unsigned f = 0; f < 2; ++f) shape::VTableAt(bytes, kBehaviorFaces[f]) = shape::GameVTable(kBehaviorTables[f]);
    return behavior;
}

// One side's behaviour object and how its functions are called.
struct Subject {
    difftest::Context &ctx;
    bool original;
    Route route;
    alignas(8) uint8_t bytes[sizeof(Behavior)];

    Subject(difftest::Context &c, bool isOriginal, Route r, uint32_t id, int32_t score) : ctx(c), original(isOriginal), route(r)
    {
        if (original || route == kAdapterRoute) GameBehavior(bytes, id, score);
        else ::new (bytes) Behavior(id, score);
    }
    // Calls the function at `rva` (a slot of `face`) with the face's address as `this`.
    template <class Fn, class... A> auto Call(unsigned face, uint32_t rva, void *adapter, A... args)
    {
        void *self = bytes + kBehaviorFaces[face];
        const unsigned slot = shape::SlotOf(kBehaviorTables[face], kBehaviorSlots[face], rva);
        if (original) return ctx.Original<Fn>(rva)(self, args...);
        if (route == kVTableRoute) return reinterpret_cast<Fn>(shape::VTableAt(self, 0)[slot])(self, args...);
        for (unsigned f = 0; f < 2; ++f) {
            std::memcpy(gTrapped[f], shape::GameVTable(kBehaviorTables[f]), kBehaviorSlots[f] * sizeof(void *));
            shape::VTableAt(bytes, kBehaviorFaces[f]) = gTrapped[f];
        }
        gTrapped[face][slot] = shape::TrapFor<shape::Count<gTraps>>(sizeof...(A));
        return reinterpret_cast<Fn>(adapter)(self, args...);
    }
    void Capture(Blob &b) const
    {
        const auto *words = reinterpret_cast<const uint32_t *>(bytes);
        for (unsigned i = 0; i < sizeof(bytes) / 4; ++i) b.push_back(BehaviorWord(words[i], i));
    }
};
template <class Fn> void *Code(Fn *function) { return reinterpret_cast<void *>(function); }

// ---- the world ----

uint32_t FindObject(Obj *self, uint32_t *a)
{
    const uint32_t index = a[0] % (kBehaviors + 1);
    return index < kBehaviors && !(self->value[0] >> index & 1) ? P(&F(kObject + index)) : 0;
}

// The behaviour objects: value[0] of the table says which are missing, one definition in six is.
void BuildObjects(Globals &globals, std::mt19937 &rng, bool someMissing)
{
    globals.Set(kAppCell, &F(kGlobals));
    F(kGlobals).Set(24, "", &F(kObjectDefs));
    F(kObjectDefs).value[0] = someMissing ? rng() & rng() & rng() : 0;
    F(kObjectDefs).Set(14, "d", 0, FindObject);
    for (unsigned i = 0; i < kBehaviors; ++i) {
        Obj &object = F(kObject + i), &definition = F(kDefinition + i);
        object.Set(4, "", someMissing && rng() % 6 == 0 ? nullptr : static_cast<const void *>(&definition));
        definition.Set(3, "d", 0x93 + rng() % 10); // the six numbers and some on either side
    }
}
constexpr ValueKinds kValueKinds[] = {{kObjectDefs, "d"}, {kTarget, "d"}};

// Runs `body(side is the original, route, rng, blob)` on both sides of every seed and route and compares the blobs, the
// calls and the fakes' reference counts.
template <class Body> void Compare(difftest::Context &ctx, const char *what, unsigned seeds, Body &&body, int routes = kRoutes)
{
    for (int route = 0; route < routes; ++route)
        for (uint32_t seed = 0; seed < seeds; ++seed) {
            Blob blobs[2];
            gTraps = 0;
            for (int side = 0; side < 2; ++side) {
                ResetAll();
                std::mt19937 rng(seed * 7919u + 17);
                Globals globals;
                Blob &b = blobs[side];
                body(side == 0, Route(route), globals, rng, b);
                b.insert(b.end(), gEv.begin(), gEv.end());
                CaptureFakes(b, kValueKinds);
            }
            const std::string name = std::string(what) + " (" + kRouteNames[route] + ")";
            Same(ctx, blobs[0], blobs[1], name.c_str(), seed);
            if (gTraps) ctx.Fail("%s seed %u: the adapter dispatched through its own slot", name.c_str(), seed);
        }
}
int32_t Score(std::mt19937 &rng)
{
    static constexpr int32_t kEdges[] = {0, 999, 1000, 1001, -1000, INT32_MIN, INT32_MAX};
    return rng() % 2 ? kEdges[rng() % 7] : int32_t(rng() % 2400) - 200;
}

// The interface ids asked for: the interfaces of both classes, their neighbours and unknown ones.
constexpr uint32_t kIds[] = {1, 0, 2, cITSLearnedBehavior::kIid, cITSLearnedBehavior::kIid - 1, cITSLearnedBehavior::kIid + 1, kPersonId, 0xffffffff};
constexpr uint32_t kUnset = 0x5e5e5e5e;

// An interface handed out, as its offset in the object.
uint32_t Offset(uint32_t out, const void *object) { return out == kUnset ? kUnset : out - P(object); }

// ---- the string-table loader's stand-in: the arguments, and a short text naming them ----
cTSString *__fastcall StandTableText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t type)
{
    for (uint32_t word : {table & 0xffff, entry & 0xffff, group, type}) Ev(word);
    self->ConstructEmpty();
    char text[12];
    std::snprintf(text, sizeof(text), "t%x.%x", entry & 0xffff, group & 0xffff);
    self->mString.FromChar(text);
    return self;
}
// The caller's string: the text assigned, by content (it lives on the callee's stack).
uint32_t LogAssign(Obj *, uint32_t *a)
{
    const auto *text = reinterpret_cast<const cRZString *>(uintptr_t(a[0]));
    Ev(uint32_t(text->mString.size()));
    for (char c : text->mString) Ev(uint8_t(c));
    return 0;
}

void CompareText(difftest::Context &ctx, const char *what, uint32_t rva, void *adapter)
{
    shape::StandIn tableText{
        0x1d0e90, static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct), &StandTableText};
    Compare(ctx, what, 200, [&](bool original, Route route, Globals &globals, std::mt19937 &rng, Blob &b) {
        BuildObjects(globals, rng, false);
        const uint32_t id = rng() % kBehaviors;
        Obj &object = F(kObject + id);
        object.Set(18, "", &F(kTree));
        object.Set(49, "p", rng());
        object.Set(53, "p", rng());
        F(kTree).Set(11, "", rng());
        F(kOut).Set(16, "p", 0, LogAssign);
        Subject subject(ctx, original, route, id, Score(rng));
        const uint32_t fromTable = rng() % 2 ? 0 : 1 + rng() % 255;
        const uint32_t answer = subject.Call<uint32_t(__thiscall *)(void *, void *, uint32_t)>(1, rva, adapter, static_cast<void *>(&F(kOut)), fromTable);
        b.push_back(answer & 0xff);
        subject.Capture(b);
    });
}
} // namespace

DIFF_TEST(LearnedBehavior_QueryInterface, 0x55d2f0)
{
    Compare(ctx, "QueryInterface", 256, [&](bool original, Route route, Globals &, std::mt19937 &rng, Blob &b) {
        Subject subject(ctx, original, route, rng(), Score(rng));
        const uint32_t id = kIds[rng() % 8];
        uint32_t out = kUnset;
        const bool wanted = rng() % 4 != 0;
        const uint32_t answer = subject.Call<uint32_t(__thiscall *)(void *, uint32_t, uint32_t *)>(
            0, 0x55d2f0, Code(&cTSLearnedBehaviorAdapters::QueryInterface), id, wanted ? &out : static_cast<uint32_t *>(nullptr));
        b.push_back(answer & 0xff);
        b.push_back(Offset(out, subject.bytes));
        subject.Capture(b);
    });
}

DIFF_TEST(LearnedBehavior_GetKind, 0x55cf70)
{
    Compare(ctx, "GetKind", 400, [&](bool original, Route route, Globals &globals, std::mt19937 &rng, Blob &b) {
        BuildObjects(globals, rng, true);
        Subject subject(ctx, original, route, rng() % 64, Score(rng));
        b.push_back(subject.Call<uint32_t(__thiscall *)(void *)>(1, 0x55cf70, Code(&cTSLearnedBehaviorAdapters::GetKind)));
        subject.Capture(b);
    });
}

DIFF_TEST(LearnedBehavior_IsLearned, 0x55d1c0)
{
    Compare(ctx, "IsLearned", 200, [&](bool original, Route route, Globals &, std::mt19937 &rng, Blob &b) {
        Subject subject(ctx, original, route, rng(), Score(rng));
        b.push_back(subject.Call<uint32_t(__thiscall *)(void *)>(1, 0x55d1c0, Code(&cTSLearnedBehaviorAdapters::IsLearned)) & 0xff);
        subject.Capture(b);
    });
}

DIFF_TEST(LearnedBehavior_GetObjectData, 0x55cf60)
{
    Compare(ctx, "GetObjectData", 100, [&](bool original, Route route, Globals &globals, std::mt19937 &rng, Blob &b) {
        BuildObjects(globals, rng, true);
        Subject subject(ctx, original, route, rng(), Score(rng));
        b.push_back(Norm(subject.Call<uint32_t(__thiscall *)(void *)>(1, 0x55cf60, Code(&cTSLearnedBehaviorAdapters::GetObjectData))));
        subject.Capture(b);
    });
}

DIFF_TEST(LearnedBehavior_GetName, 0x55ced0)
{
    CompareText(ctx, "GetName", 0x55ced0, Code(&cTSLearnedBehaviorAdapters::GetName));
}

DIFF_TEST(LearnedBehavior_GetDescription, 0x55cc50)
{
    CompareText(ctx, "GetDescription", 0x55cc50, Code(&cTSLearnedBehaviorAdapters::GetDescription));
}

// The folded getters (slots 3 and 5 of the interface, nobody's hook): our vtable's against the bodies the game's holds.
DIFF_TEST(LearnedBehavior_Getters, 0x147a30)
{
    std::mt19937 rng(5);
    for (int i = 0; i < 64; ++i) {
        const uint32_t id = rng();
        const int32_t score = Score(rng);
        uint32_t answers[2][2];
        for (int side = 0; side < 2; ++side) {
            alignas(8) uint8_t bytes[sizeof(Behavior)];
            if (side == 0) GameBehavior(bytes, id, score);
            else ::new (bytes) Behavior(id, score);
            auto *face = static_cast<cITSLearnedBehavior *>(reinterpret_cast<Behavior *>(bytes));
            answers[side][0] = face->GetBehaviorId();
            answers[side][1] = uint32_t(face->GetScore());
        }
        ++ctx.cases;
        if (std::memcmp(answers[0], answers[1], sizeof(answers[0])))
            ctx.Fail("id %x / %x, score %d / %d", answers[0][0], answers[1][0], answers[0][1], answers[1][1]);
    }
}

// Slot 3: the block is freed (its size given) only with bit 0. Sides: the original, our vtable's, and the hook's adapter on
// an object with the game's vtables, as two of cTSPerson's own functions (0x55c810, 0x55cfe0) make it.
DIFF_TEST(LearnedBehavior_DeletingDestructor, 0x55c780)
{
    shape::DeleteRecorder deletes;
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        uint32_t seen[3][3];
        for (int side = 0; side < 3; ++side) {
            void *block = ::operator new(sizeof(Behavior));
            if (side != 1) GameBehavior(block, 7, 8);
            else ::new (block) Behavior(7, 8);
            const unsigned slot = shape::SlotOf(Behavior::kOriginalVTable, kBehaviorSlots[0], 0x55c780);
            deletes.Begin();
            void *answer = side == 2 ? cTSLearnedBehaviorAdapters::DeletingDestructor(static_cast<Behavior *>(block), nullptr, flags)
                                     : reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(shape::VTableAt(block, 0)[slot])(block, flags);
            deletes.End();
            seen[side][0] = answer == block;
            seen[side][1] = uint32_t(deletes.Count());
            seen[side][2] = deletes.Is(0, block, sizeof(Behavior));
            const bool freed = deletes.Deleted(block);
            deletes.Release();
            if (!freed) ::operator delete(block);
        }
        for (int ours = 1; ours < 3; ++ours) {
            ++ctx.cases;
            if (std::memcmp(seen[0], seen[ours], sizeof(seen[0])) || seen[0][1] != (flags & 1))
                ctx.Fail("flags %u, %s: original (%u %u %u), ours (%u %u %u)", flags, ours == 1 ? "vtable" : "adapter", seen[0][0],
                         seen[0][1], seen[0][2], seen[ours][0], seen[ours][1], seen[ours][2]);
        }
    }
}

// ================= cTSLearnedBehaviors =================

namespace {
// The collector's words: the vtable as a code (the base's, left by a destructor, as another), the target as its record.
void CaptureCollector(Blob &b, const void *bytes)
{
    const auto *words = static_cast<const uint32_t *>(bytes);
    const shape::OurTables<1> &ours = OurCollector();
    const bool base = words[0] == P(shape::GameVTable(cRZUnknown::kVTable)) || words[0] == P(ours.destroyed);
    b.push_back(base ? 0xba5e : shape::VtCode(words[0], 1, shape::GameTables{kCollectorTables}, ours.face));
    b.push_back(words[1]);
    b.push_back(Norm(words[2]));
}
bool GameCollector(bool original, Route route) { return original || route == kAdapterRoute; }

// Builds the side's collector in `bytes`: the original's constructor, or ours (the vtable route).
Behaviors *MakeCollector(difftest::Context &ctx, bool original, Route route, void *bytes)
{
    if (GameCollector(original, route)) return ctx.Original<Behaviors *(__thiscall *)(void *)>(0x55c6d0)(bytes);
    return ::new (bytes) Behaviors;
}
void DropCollector(difftest::Context &ctx, bool original, Route route, Behaviors *collector)
{
    if (GameCollector(original, route)) ctx.Original<void(__thiscall *)(void *)>(0x55c730)(collector);
    else collector->Behaviors::~Behaviors();
}

// An entry of the neighbour's score map.
struct Node {
    Node *next, *previous;
    uint32_t words[4]; // [1] the behaviour, [3] its score
};
struct Map {
    float maxLoadFactor;
    Node *head;
};

constexpr uint32_t kNoise = 0x5a5a5a00; // above the bool in al

// The target's QueryInterface: value[0] says what it is (1 a person, 2 a neighbour, 3 both).
uint32_t QueryTarget(Obj *self, uint32_t *a)
{
    const bool person = a[0] == kPersonId && self->value[0] & 1, neighbor = a[0] == kNeighborId && self->value[0] & 2;
    if (!person && !neighbor) return kNoise;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = P(&F(person ? kPerson : kNeighbor));
    return kNoise | 1;
}

// One seed's neighbour with its scores: the map may be empty or missing.
struct Scores {
    Node head, nodes[12];
    Map map;

    void Build(std::mt19937 &rng)
    {
        const unsigned count = rng() % 13;
        Node *last = &head;
        for (unsigned i = 0; i < count; ++i) {
            Node &node = nodes[i];
            node.words[0] = rng();
            node.words[1] = rng() % 64;
            node.words[2] = rng();
            node.words[3] = uint32_t(Score(rng));
            last->next = &node;
            node.previous = last;
            last = &node;
        }
        last->next = &head;
        head.previous = last;
        for (uint32_t &word : head.words) word = 0xcdcdcdcd;
        map = {1.0f, &head};
    }
};

// The vector's elements: the fakes as their records, a collected behaviour by its words.
void CaptureElements(Blob &b, const ServiceRefVector &out)
{
    b.push_back(out.Size());
    for (void **at = out.mFirst; at != out.mLast; ++at) {
        const auto *words = reinterpret_cast<const uint32_t *>(static_cast<const uint8_t *>(*at) - 8);
        for (unsigned i = 0; i < sizeof(Behavior) / 4; ++i) b.push_back(BehaviorWord(words[i], i));
    }
}
} // namespace

DIFF_TEST(LearnedBehaviors_ConstructDestruct, 0x55c6d0, 0x55c730)
{
    Compare(ctx, "Construct, Destruct", 16, [&](bool original, Route route, Globals &, std::mt19937 &rng, Blob &b) {
        alignas(8) uint8_t bytes[sizeof(Behaviors)];
        std::memset(bytes, 0xcd, sizeof(bytes));
        void *made;
        if (original) made = ctx.Original<void *(__thiscall *)(void *)>(0x55c6d0)(bytes);
        else if (route == kAdapterRoute) made = cTSLearnedBehaviorsAdapters::Construct(bytes, nullptr);
        else made = ::new (bytes) Behaviors;
        b.push_back(made == bytes);
        CaptureCollector(b, bytes);
        auto *collector = static_cast<Behaviors *>(made);
        if (rng() % 2) collector->SetTarget(reinterpret_cast<cIGZUnknown *>(&F(kTarget)));
        CaptureCollector(b, bytes);
        if (original) ctx.Original<void(__thiscall *)(void *)>(0x55c730)(bytes);
        else if (route == kAdapterRoute) cTSLearnedBehaviorsAdapters::Destruct(collector, nullptr);
        else collector->Behaviors::~Behaviors();
        // The target's word is left as it was by the original and is nobody's afterwards: the vtable and the count only.
        const auto *words = reinterpret_cast<const uint32_t *>(bytes);
        b.push_back(words[0] == P(shape::GameVTable(cRZUnknown::kVTable)) || words[0] == P(OurCollector().destroyed));
        b.push_back(words[1]);
    });
}

DIFF_TEST(LearnedBehaviors_QueryInterface, 0x55d340)
{
    Compare(ctx, "QueryInterface", 256, [&](bool original, Route route, Globals &, std::mt19937 &rng, Blob &b) {
        alignas(8) uint8_t bytes[sizeof(Behaviors)];
        Behaviors *collector = MakeCollector(ctx, original, route, bytes);
        const uint32_t id = kIds[rng() % 8];
        uint32_t out = kUnset;
        uint32_t *wanted = rng() % 4 ? &out : nullptr;
        using Fn = uint32_t(__thiscall *)(void *, uint32_t, uint32_t *);
        uint32_t answer;
        if (original) answer = ctx.Original<Fn>(0x55d340)(bytes, id, wanted);
        else if (route == kAdapterRoute) answer = reinterpret_cast<Fn>(Code(&cTSLearnedBehaviorsAdapters::QueryInterface))(bytes, id, wanted);
        else answer = reinterpret_cast<Fn>(shape::VTableAt(bytes, 0)[shape::SlotOf(Behaviors::kOriginalVTable, kCollectorSlots, 0x55d340)])(bytes, id, wanted);
        b.push_back(answer & 0xff);
        b.push_back(Offset(out, bytes));
        CaptureCollector(b, bytes);
        DropCollector(ctx, original, route, collector);
    });
}

// 0x55c7a0 is the compiler's own function and is not hooked: only our vtable reaches ours, so there is no adapter to ask.
DIFF_TEST(LearnedBehaviors_DeletingDestructor, 0x55c7a0)
{
    shape::DeleteRecorder deletes;
    Compare(ctx, "deleting destructor", 32, [&](bool original, Route route, Globals &, std::mt19937 &rng, Blob &b) {
        void *block = ::operator new(sizeof(Behaviors));
        Behaviors *collector = MakeCollector(ctx, original, route, block);
        if (rng() % 2) collector->SetTarget(reinterpret_cast<cIGZUnknown *>(&F(kTarget)));
        const uint32_t flags = rng() % 4;
        const unsigned slot = shape::SlotOf(Behaviors::kOriginalVTable, kCollectorSlots, 0x55c7a0);
        gEv.reserve(gEv.size() + 64); // the target's release is logged while deletes are counted
        deletes.Begin();
        void *answer = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(shape::VTableAt(block, 0)[slot])(block, flags);
        deletes.End();
        b.push_back(answer == block);
        b.push_back(uint32_t(deletes.Count()));
        b.push_back(deletes.Is(0, block, sizeof(Behaviors)));
        const bool freed = deletes.Deleted(block);
        deletes.Release();
        if (!freed) ::operator delete(block);
    }, kVTableRouteAlone);
}

// Not asked: no target's neighbour or record, and a target that is neither a person nor a neighbour (a null call in the
// original).
DIFF_TEST(LearnedBehaviors_Collect, 0x55cce0)
{
    AllocatorScope allocator;
    unsigned collected = 0, dropped = 0;
    Compare(ctx, "Collect", 600, [&](bool original, Route route, Globals &globals, std::mt19937 &rng, Blob &b) {
        BuildObjects(globals, rng, true);
        Scores scores;
        scores.Build(rng);
        F(kGlobals).Set(10, "", &F(kNeighbors));
        F(kTarget).value[0] = 1 + rng() % 3;
        F(kTarget).Set(0, "dx", 0, QueryTarget);
        F(kPerson).Set(57, "", rng());
        F(kNeighbors).Set(16, "dd", &F(kNeighbor));
        F(kNeighbor).Set(14, "d", &F(kRecord));
        F(kRecord).Set(23, "d", rng() % 16 ? static_cast<const void *>(&scores.map) : nullptr);

        alignas(8) uint8_t bytes[sizeof(Behaviors)];
        Behaviors *collector = MakeCollector(ctx, original, route, bytes);
        if (rng() % 16) collector->SetTarget(reinterpret_cast<cIGZUnknown *>(&F(kTarget)));

        // What the caller's vector held is released first; its storage is used again.
        ServiceRefVector out{};
        for (unsigned i = rng() % 4; i; --i) out.PushBack(&F(kOld + i - 1));
        const uint32_t kinds = rng() % 4 ? rng() & 0x3f : 0x3f;
        const int32_t minimum = rng() % 3 ? 0 : Score(rng);
        using Fn = void(__thiscall *)(void *, ServiceRefVector *, uint32_t, int32_t);
        if (original) ctx.Original<Fn>(0x55cce0)(collector, &out, kinds, minimum);
        else if (route == kAdapterRoute) cTSLearnedBehaviorsAdapters::Collect(collector, nullptr, &out, kinds, minimum);
        else collector->Collect(&out, kinds, minimum);
        b.push_back(uint32_t(out.mEnd - out.mFirst));
        CaptureElements(b, out);
        CaptureCollector(b, bytes);
        (out.Size() ? collected : dropped) += 1;
        out.ReleaseAndFree();
        DropCollector(ctx, original, route, collector);
    });
    if (!collected || !dropped) ctx.Fail("the seeds gave %u full and %u empty collections", collected, dropped);
}

namespace {
// The target, one it may be a person, a neighbour or both of, and the way from either to the score tables.
void BuildTarget(std::mt19937 &rng, Scores &scores)
{
    F(kGlobals).Set(10, "", &F(kNeighbors));
    F(kTarget).value[0] = 1 + rng() % 3;
    F(kTarget).Set(0, "dx", 0, QueryTarget);
    F(kPerson).Set(57, "", rng());
    F(kNeighbors).Set(16, "dd", &F(kNeighbor));
    F(kNeighbor).Set(14, "d", &F(kRecord));
    F(kRecord).Set(23, "d", rng() % 16 ? static_cast<const void *>(&scores.map) : nullptr);
}
} // namespace

// Not asked, as for Collect: no target's neighbour or record, and a target that is neither a person nor a neighbour.
DIFF_TEST(LearnedBehaviors_HasKind, 0x55cfe0)
{
    unsigned answers[2] = {};
    Compare(ctx, "HasKind", 600, [&](bool original, Route route, Globals &globals, std::mt19937 &rng, Blob &b) {
        BuildObjects(globals, rng, true);
        Scores scores;
        scores.Build(rng);
        BuildTarget(rng, scores);
        F(kRecord).Set(21, "d", rng() % 8 ? kNoise | 1 : kNoise);

        alignas(8) uint8_t bytes[sizeof(Behaviors)];
        Behaviors *collector = MakeCollector(ctx, original, route, bytes);
        if (rng() % 16) collector->SetTarget(reinterpret_cast<cIGZUnknown *>(&F(kTarget)));
        const uint32_t kinds = rng() & rng() & 0x3f;
        using Fn = uint32_t(__thiscall *)(void *, uint32_t);
        uint32_t answer;
        if (original) answer = ctx.Original<Fn>(0x55cfe0)(collector, kinds) & 0xff;
        else if (route == kAdapterRoute) answer = cTSLearnedBehaviorsAdapters::HasKind(collector, nullptr, kinds);
        else answer = collector->HasKind(kinds);
        ++answers[answer != 0];
        b.push_back(answer);
        CaptureCollector(b, bytes);
        DropCollector(ctx, original, route, collector);
    });
    if (answers[0] < 100 || answers[1] < 100) ctx.Fail("the seeds gave %u no and %u yes", answers[0], answers[1]);
}

// ---- the commands an object needs ----

namespace {
struct CommandWorld {
    uint32_t functions[kBehaviors], numbers[kBehaviors]; // the definitions' fields 0x4b and 0x4c
    int16_t constants[16];
    uint32_t constantCount;
    bool hasConstants;
} gCommands;

uint32_t DefinitionField(Obj *self, uint32_t *a)
{
    const auto index = static_cast<unsigned>(self - &F(kDefinition));
    return a[0] == 0x4b ? gCommands.functions[index] : a[0] == 0x4c ? gCommands.numbers[index] : 0xbad;
}
uint32_t RequiredConstants(Obj *, uint32_t *a)
{
    if (!gCommands.hasConstants) return kNoise;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = P(&F(kOld + 3));
    ++F(kOld + 3).refs;
    return kNoise | 1;
}
uint32_t Constant(Obj *, uint32_t *a)
{
    const uint16_t value = a[0] < 16 ? static_cast<uint16_t>(gCommands.constants[a[0]]) : 0;
    return 0x5a5a0000 | value; // the answer is a word
}

// The static map of command GUIDs, built for one side (the game builds it at start-up) and gone again after it.
struct CommandMap {
    CommandMap() { ::new (&ts2_rva_10db07c) CommandGuids; }
    ~CommandMap()
    {
        ts2_rva_10db07c.~CommandGuids();
        std::memset(static_cast<void *>(&ts2_rva_10db07c), 0, sizeof(CommandGuids));
    }
    CommandMap(const CommandMap &) = delete;
    CommandMap &operator=(const CommandMap &) = delete;
};
} // namespace

DIFF_TEST(LearnedBehaviors_CollectRequiredCommands, 0x55c810)
{
    AllocatorScope allocator;
    unsigned collected = 0, dropped = 0, filled = 0;
    Compare(ctx, "CollectRequiredCommands", 1500, [&](bool original, Route route, Globals &globals, std::mt19937 &rng, Blob &b) {
        BuildObjects(globals, rng, true);
        Scores scores;
        scores.Build(rng);
        // GUIDs and behaviour ids from the same few, so that some of the commands are known.
        for (Node &node : scores.nodes) node.words[1] = rng() % 8;
        BuildTarget(rng, scores);
        if (rng() % 8) F(kTarget).value[0] |= 1; // a neighbour alone needs nothing
        F(kObjectDefs).Set(10, "", rng() % 4 ? kBehaviors + 1 : rng() % kBehaviors);
        F(kObjectDefs).Set(13, "d", 0, FindObject);
        for (unsigned i = 0; i < kBehaviors; ++i) {
            gCommands.functions[i] = rng() % 4 ? 0x95 : 0x93 + rng() % 10;
            gCommands.numbers[i] = rng() % 6;
            F(kDefinition + i).Set(3, "d", 0, DefinitionField);
            F(kObject + i).Set(28, "", rng() % 8);
        }
        for (unsigned i = 0; i < 16; ++i)
            gCommands.constants[i] = static_cast<int16_t>(i % 2 ? int(rng() % 9) - 1 : int(rng() % 6)); // number, level
        gCommands.constantCount = rng() % 13;
        gCommands.hasConstants = rng() % 8 != 0;
        F(kOut).Set(18, "", &F(kTree));
        F(kTree).Set(29, "ddx", 0, RequiredConstants);
        F(kOld + 3).Set(9, "", gCommands.constantCount);
        F(kOld + 3).Set(11, "d", 0, Constant);
        static constexpr uint32_t kLevels[] = {0, 1, 2, 5, 0xffff, 0x7fff, 0x8000};
        F(kPerson).Set(66, "", 0x5a5a0000 | kLevels[rng() % 7]);
        F(kPerson).Set(68, "", rng() % 8 ? static_cast<const void *>(&F(kOut)) : nullptr);

        CommandMap map;
        if (rng() % 4 == 0) ts2_rva_10db07c[static_cast<int32_t>(rng() % 6)] = rng() % 8; // filled before: not again

        alignas(8) uint8_t bytes[sizeof(Behaviors)];
        Behaviors *collector = MakeCollector(ctx, original, route, bytes);
        if (rng() % 16) collector->SetTarget(reinterpret_cast<cIGZUnknown *>(&F(kTarget)));
        ServiceRefVector out{};
        for (unsigned i = rng() % 4; i; --i) out.PushBack(&F(kOld + i - 1));
        using Fn = void(__thiscall *)(void *, ServiceRefVector *);
        if (original) ctx.Original<Fn>(0x55c810)(collector, &out);
        else if (route == kAdapterRoute) cTSLearnedBehaviorsAdapters::CollectRequiredCommands(collector, nullptr, &out);
        else collector->CollectRequiredCommands(&out);
        b.push_back(uint32_t(out.mEnd - out.mFirst));
        CaptureElements(b, out);
        CaptureCollector(b, bytes);
        for (const auto &[number, guid] : ts2_rva_10db07c) {
            b.push_back(uint32_t(number));
            b.push_back(guid);
        }
        filled += ts2_rva_10db07c.size() > 1;
        (out.Size() ? collected : dropped) += 1;
        out.ReleaseAndFree();
        DropCollector(ctx, original, route, collector);
    });
    if (collected < 500 || dropped < 100 || filled < 500)
        ctx.Fail("the seeds gave %u full and %u empty collections, %u filled maps", collected, dropped, filled);
}

// ---- the target's cooldown ----

namespace {
constexpr uint32_t kObjectId = 0x9b25d761; // cITSObject
void *gObjectTable[308];                   // the fakes' tables end before the slot asked for here
struct CooldownCell {
    bool present;
    int32_t value;
} gCooldown[2];

uint32_t QueryObject(Obj *, uint32_t *a)
{
    if (a[0] != kObjectId || !F(kTarget).value[0]) return kNoise;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = P(&F(kPerson));
    return kNoise | 1;
}
void *__fastcall ObjectDataTables(Obj *, void *)
{
    Ev(307);
    return &F(kRecord);
}
uint32_t CooldownValue(Obj *, uint32_t *a)
{
    const auto *key = reinterpret_cast<const DataTableValue *>(uintptr_t(a[1]));
    auto *out = reinterpret_cast<DataTableValue *>(uintptr_t(a[2]));
    Ev(key->GetKind());
    Ev(uint32_t(key->AsInt()));
    const CooldownCell &cell = gCooldown[key->AsInt() == 2];
    if (!cell.present) return kNoise;
    out->SetInt(cell.value);
    return kNoise | 1;
}
} // namespace

// Narrowing (0x55d1d0, 0x55d360): the cells hold integers, as TickTargetCooldown (0x55d360) writes them (its test,
// tests/ts_person_slice6.cpp, does the same). The original (0x55d1d0) reads the cell's payload word whatever its kind;
// ours asks for the integer, so a float or a flag there would differ.
DIFF_TEST(LearnedBehaviors_IsTargetCoolingDown, 0x55d1d0)
{
    unsigned answers[2] = {};
    Compare(ctx, "IsTargetCoolingDown", 800, [&](bool original, Route route, Globals &, std::mt19937 &rng, Blob &b) {
        F(kTarget).value[0] = rng() % 8 != 0;
        F(kTarget).Set(0, "dx", 0, QueryObject);
        F(kRecord).Set(21, "d", rng() % 8 ? kNoise | 1 : kNoise);
        F(kRecord).Set(26, "dxx", 0, CooldownValue);
        std::memcpy(gObjectTable, F(kPerson).vt, kSlots * sizeof(void *));
        gObjectTable[307] = reinterpret_cast<void *>(&ObjectDataTables);
        F(kPerson).vt = gObjectTable;
        static constexpr int32_t kValues[] = {-2, -1, 0, 1, 2, 300};
        for (CooldownCell &cell : gCooldown) cell = {rng() % 8 != 0, kValues[rng() % 6]};

        alignas(8) uint8_t bytes[sizeof(Behaviors)];
        Behaviors *collector = MakeCollector(ctx, original, route, bytes);
        if (rng() % 16) collector->SetTarget(reinterpret_cast<cIGZUnknown *>(&F(kTarget)));
        using Fn = uint32_t(__thiscall *)(void *);
        uint32_t answer;
        if (original) answer = ctx.Original<Fn>(0x55d1d0)(collector) & 0xff;
        else if (route == kAdapterRoute) answer = cTSLearnedBehaviorsAdapters::IsTargetCoolingDown(collector, nullptr);
        else answer = collector->IsTargetCoolingDown();
        ++answers[answer != 0];
        b.push_back(answer);
        CaptureCollector(b, bytes);
        DropCollector(ctx, original, route, collector);
    });
    if (answers[0] < 100 || answers[1] < 100) ctx.Fail("the seeds gave %u no and %u yes", answers[0], answers[1]);
}
