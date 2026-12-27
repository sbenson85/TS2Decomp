// Differential tests for cTSMemorySimulator (src/ts/cTSMemorySimulator.h): Create, the deleting destructor and every slot of
// both faces through both vtables. The definitions and memories it makes are the side's own (tests/ts_memory_records.cpp
// tests them by themselves); what they hold is compared.
//
// The original side is a simulator from the original factory 0x4993d0, ours one from our Create, each carrying copies of its
// side's tables whose AddRef and deleting destructor log (docs/standalone-shape.md, "Tests"). The world is
// tests/ts_memory_fixture.h, with a fake list that counts what is pushed.
//
// Narrowings (demands beyond what the game relies on, docs/verification.md):
// 0x4993d0, 0x499630 and 0x499480: allocation failure is not injected.
#include "ts_memory_fixture.h"

#include "ts/cTSMemorySimulator.h"

#include <cstdlib>

using namespace memfx;

namespace {
using Simulator = cTSMemorySimulator;
constexpr ClassTables kSimulator = {
    {Simulator::kVTable, Simulator::kSimulatorVTable}, {6, 7}, {&OurTable<Simulator, 0>, &OurTable<Simulator, 1>}};
const vtpair::Entry kPairs[] = {
    {"cTSMemorySimulator", Simulator::kVTable, &OurTable<Simulator, 0>},
    {"cTSMemorySimulator +8", Simulator::kSimulatorVTable, &OurTable<Simulator, 1>},
};
REGISTER_VT_PAIRS(kPairs);
constexpr uint32_t kDefinitionCount = 0x10; // the map's size

// The simulator (its primary face) of the side's factory, which gives the +8 face.
void *NewSimulator(difftest::Context &ctx, int side)
{
    void *const face = side ? static_cast<void *>(Simulator::Create()) : ctx.Original<void *(__cdecl *)()>(0x4993d0)();
    return face ? At(face, -8) : nullptr;
}

std::vector<void *> gPushed; // what the list holds, each counted
int gSide;

uint32_t CallCount(void *item, unsigned slot)
{
    return reinterpret_cast<uint32_t(__thiscall *)(void *)>((*static_cast<void ***>(item))[slot])(item);
}
uint32_t AnswerClear(Obj *, uint32_t *)
{
    for (void *item : gPushed) CallCount(item, 2);
    gPushed.clear();
    return fuzz::DirtyBool(true);
}
// The item is a memory's primary face; what it holds goes into the log.
uint32_t AnswerPushBack(Obj *, uint32_t *a)
{
    void *const item = reinterpret_cast<void *>(a[0]);
    const bool memory = shape::VTableAt(item, 0) == TableOf(kInstance, gSide, 0);
    Ev(memory);
    difftest::NotCounted bookkeeping;
    if (memory) CaptureInstance(gEv, item, gSide, true, false);
    CallCount(item, 1);
    gPushed.push_back(item);
    return fuzz::DirtyBool(true);
}
uint32_t AnswerSize(Obj *, uint32_t *) { return uint32_t(gPushed.size()); }

// The definitions' catalog resources are of one string set number, as the resource's answers want it.
void ShareStringSet()
{
    for (unsigned i = 0; i < kObjects; ++i) F(fDefinitions + i).value[3] = 0x40;
    F(fCatalog).value[0] = 0x40;
}

struct Seen {
    uint64_t loaded, again, several, none, forgotten, deletes;
} gSeen;

enum Kind : uint32_t { kQueryInterface, kAddRef, kRelease, kCounts, kInit, kShutdown, kGetDefinition, kGetMemories };
struct Op {
    uint32_t kind, a;
};

struct World {
    int side;
    Globals globals;
    void *simulator;
    std::vector<uint32_t> definitions; // the definitions given, by first appearance
    World(difftest::Context &ctx, fuzz::Side which, uint32_t seed) : side(which == fuzz::Side::Ours)
    {
        gSide = side;
        std::mt19937 r(seed * 2654435761u + 23);
        LayWorld(r);
        LayPerson(r);
        F(fList).Set(3, "", 0, &AnswerSize);
        F(fList).Set(9, "x", 0, &AnswerPushBack); // the item: logged by the custom
        F(fList).Set(14, "", 0, &AnswerClear);
        ShareStringSet();
        globals.Set(0x10cc288, &F(fGlobals));
        simulator = NewSimulator(ctx, side);
        Dress(kSimulator, simulator, side);
    }
    ~World()
    {
        AnswerClear(nullptr, nullptr);
        Free(kSimulator, simulator, side);
    }
    World(const World &) = delete;
    World &operator=(const World &) = delete;
};

void ApplyGetDefinition(World &w, Blob &b, uint32_t guid)
{
    void *const definition = Call<void *>(kSimulator, w.side, w.simulator, 1, 6, guid);
    if (!definition) return b.push_back(0);
    if (!w.side) ++(gEv.empty() ? gSeen.again : gSeen.loaded);
    size_t i = 0;
    while (i < w.definitions.size() && w.definitions[i] != P(definition)) ++i;
    if (i == w.definitions.size()) w.definitions.push_back(P(definition));
    b.push_back(uint32_t(i + 1));
    void *const object = At(definition, -8);
    b.push_back(shape::VTableAt(object, 0) == TableOf(kDefinition, w.side, 0));
    CaptureDefinition(b, object, w.side, true);
}

Blob ApplyOp(World &w, const Op &op)
{
    Blob b;
    std::mt19937 r(op.a);
    void *const t = w.simulator;
    gEv.clear();
    gEv.reserve(1 << 14);
    switch (op.kind) {
    case kQueryInterface: {
        const unsigned face = r() % 2;
        const uint32_t iid = DrawIid(r, Simulator::kIid);
        CallQueryInterface(b, kSimulator, w.side, t, face, iid, r() % 8 == 0);
        break;
    }
    case kAddRef: b.push_back(Call<uint32_t>(kSimulator, w.side, t, r() % 2, 1)); break;
    case kRelease: {
        const uint32_t left = Call<uint32_t>(kSimulator, w.side, t, r() % 2, 2);
        b.push_back(left);
        if (!w.side && !left) ++gSeen.deletes;
        break;
    }
    case kCounts: b.push_back(Call<uint32_t>(kSimulator, w.side, t, 0, 4 + r() % 2)); break; // RemoveRef, RefCount
    case kInit: Call<void>(kSimulator, w.side, t, 1, 3); break;
    case kShutdown:
        if (!w.side && shape::Word(t, kDefinitionCount)) ++gSeen.forgotten;
        Call<void>(kSimulator, w.side, t, 1, 4);
        w.definitions.clear();
        break;
    case kGetDefinition: ApplyGetDefinition(w, b, r() % 8 ? 0x100 + r() % (kObjects + 1) + (r() % 3 << 12) : r()); break;
    case kGetMemories: {
        gRecords.clear();
        for (unsigned n = r() % 6; n; --n) gRecords.push_back(DrawRecord(r));
        cITSPerson *const person = r() % 12 ? ThePerson() : nullptr;
        void *const list = r() % 12 ? &F(fList) : nullptr;
        b.push_back(Call<bool>(kSimulator, w.side, t, 1, 5, person, list));
        if (!w.side && person && list && gPushed.size() > 1) ++gSeen.several;
        if (!w.side && person && list && gPushed.empty()) ++gSeen.none;
        break;
    }
    }
    b.push_back(shape::Word(t, 4));
    b.push_back(shape::Word(t, kDefinitionCount));
    CaptureFakes(b);
    b.push_back(uint32_t(gPerson.refs));
    b.insert(b.end(), gEv.begin(), gEv.end());
    return b;
}
} // namespace

// 0x4993d0: the +8 face of an empty simulator, on dirty heap blocks.
DIFF_TEST(MemorySimulator_Create, 0x4993d0)
{
    AllocatorScope allocator;
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        ctx.Mark(side ? "ours" : "original");
        ResetAll();
        {
            void *junk[64];
            for (void *&p : junk) {
                p = std::malloc(Simulator::kSize);
                if (p) std::memset(p, 0x5a, Simulator::kSize);
            }
            for (void *p : junk) std::free(p);
        }
        void *const t = NewSimulator(ctx, side);
        if (!t) return ctx.Fail("no simulator");
        for (unsigned f = 0; f < 2; ++f)
            if (shape::VTableAt(t, kFaces[f]) != TableOf(kSimulator, side, f)) ctx.Fail("side %d face %u has another table", side, f);
        blobs[side] = {shape::Word(t, 4), shape::Word(t, kDefinitionCount)};
        Free(kSimulator, t, side);
    }
    SameBlob(ctx, blobs[0], blobs[1], "Create", 0);
}

// Every slot of both faces, in random sequences on one simulator (0x499630 and 0x499480 share its definitions).
DIFF_TEST(MemorySimulator_Slots, 0x499480)
{
    AllocatorScope allocator;
    CheckSlots(ctx, kSimulator, 0, {0x4997f0, 0x146a50, 0x1f9aa0, 0x499380, 0x1b9538, 0x147a30});
    CheckSlots(ctx, kSimulator, 1, {0x49982f, 0x146a55, 0x1f9aa5, 0x140fe0, 0x499840, 0x499480, 0x499630});
    gSeen = {};
    fuzz::SequenceOptions options;
    options.seeds = 400;
    options.steps = 24;
    fuzz::RunSequence(
        ctx, "MemorySimulator", options, [&](fuzz::Side side, uint32_t seed) { return World(ctx, side, seed); },
        [](std::mt19937 &r, uint32_t) {
            static const uint32_t kinds[] = {kQueryInterface, kQueryInterface, kAddRef,        kRelease,       kCounts,
                                             kInit,           kShutdown,       kGetDefinition, kGetDefinition, kGetDefinition,
                                             kGetDefinition,  kGetMemories,    kGetMemories,   kGetMemories,   kGetMemories};
            const uint32_t kind = kinds[r() % std::size(kinds)];
            return Op{kind, r()};
        },
        &ApplyOp, [](const Op &op) { return "kind " + std::to_string(op.kind) + " (" + std::to_string(op.a) + ")"; });
    fuzz::RequireOccurred(ctx, "a definition was loaded", gSeen.loaded, 50);
    fuzz::RequireOccurred(ctx, "a definition was found again", gSeen.again, 50);
    fuzz::RequireOccurred(ctx, "a person with several memories", gSeen.several, 50);
    fuzz::RequireOccurred(ctx, "a person with no memories to show", gSeen.none, 50);
    fuzz::RequireOccurred(ctx, "loaded definitions were forgotten", gSeen.forgotten, 20);
    fuzz::RequireOccurred(ctx, "a release to zero", gSeen.deletes, 20);
}

// 0x499380 (primary slot 3): the definitions let go, the map and the block freed.
DIFF_TEST(MemorySimulator_DeletingDestructor, 0x499380)
{
    AllocatorScope allocator;
    uint64_t held = 0;
    for (const uint32_t seed : fuzz::Seeds(200)) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 25);
            Globals globals;
            LayWorld(r);
            globals.Set(0x10cc288, &F(fGlobals));
            ShareStringSet();
            void *const t = NewSimulator(ctx, side);
            for (unsigned n = r() % 4; n; --n) Call<void *>(kSimulator, side, t, 1, 6, 0x100 + r() % kObjects);
            if (!side) held += shape::Word(t, kDefinitionCount);
            const uint32_t flags = DrawFlags(r);
            gEv.clear();
            difftest::FreeRecorder rec;
            void *const result = Call<void *>(kSimulator, side, t, 0, 3, flags);
            rec.Stop();
            Blob &b = blobs[side];
            b = {result == t, rec.Freed(t)};
            AddFrees(b, rec);
            if (!rec.Freed(t)) ::operator delete(t);
            CaptureFakes(b);
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "DeletingDestructor", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "a definition was held", held, 50);
}
