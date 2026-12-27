// nTSSG::cLotSkirt's render groups (lane 261112r, row LT1a3; src/sg/cLotSkirtGroups.cpp).
// fakes: tests/ts_services_fixture.h.
//
// LotSkirt_ConfigureOceanReflection (0x2f7740): the framework (cell 0x10c9378) hands out the settings (slot 5; their
// slot 9 logs each key's text and the default in the value, then writes a byte (0, 1, 2, 0x80) or nothing) and, when
// the scene-graph cell 0x10cc458 is empty, the scene-graph system (else the cell holds it); the system's slot 36 gives
// the pool fake whose slot 9 answers a word (al decides). The lot terrain (+0xe4) and the skirt terrain (+0xf0) are hand
// vtables (x87 heights, slot 16: NaN payloads, infinities, both zeros, FLT_MAX, small exact values); the lot terrain's
// slot 4 gives a fake whose slot 24 (0x80) answers a word. +0x134 starts 0, 1, 2 or 0xff, +0x135 random, the render group
// (+0xe8) set or not, the viewer (+0x128) none or one of two hand viewers (125-slot vtables logging every call: their
// counts, the plane's four words, the names' text). The director framework's slot 3 makes viewer 0 (counted). The global
// normal 0xffebc8 is (0, 0, 1) or random words. Live re-reads: a chosen viewer slot (or the director getter) moves +0x128
// to viewer 1, the lot terrain's slot 24 may flip +0x135, the shapes' slot 93 may move the builder (+0x130) and the render
// group (+0xe8) and may return another range than the one it was handed. Stood in on both sides: RenderGroupRegistry
// 0xaeb370 (a fake whose slot 3 logs the name and answers a bit index, 32 and above included) and
// BindNamedBuilderItems 0xaed340. Operator new 0x824632 is ours on both sides. The filter handed to the viewer's slot 103
// (counted there) is then exercised: QueryInterface with its own id, 1 and another (result, what was written, the count),
// Accept on three node fakes (their QueryInterface for the renderable face answering or not, writing a reference or
// not; the reference's slot 86 writing the layer state and returning a decoy; the node's flags), RemoveRef / RefCount
// through the cRZUnknown face, then released to zero under a DeleteRecorder (the block, sized 0x14). Compared: the event
// log, every fake's count and value words, the hand objects' counts, the skirt's words (its pointers normalised) and the
// cells.
#include "code_patch.h"
#include "difftest.h"
#include "ts_services_fixture.h"

#include "game/vtable.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cLotSkirt.h"
#include "sg/cRenderGroupNameIterator.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <random>
#include <vector>

namespace lotskirtgroups_test {

using namespace svcfx;
using nTSSG::cLotSkirt;

enum : unsigned {
    kFw, kSettings, kSg, kPool, kCom, kLotSea, kShapes, kShapeA, kShapeB, kBuilder, kBuilder2, kGroup, kGroup2,
    kRegistry, kNode0, kNode1, kNode2, kRef
};
constexpr uint32_t kSettingsId = 0x0ac1887e, kSgId = 0x9a353ce8, kFilterIid = 0x8a67504e;
constexpr uint32_t evSetting = 0x7a540001u, evLotSlot = 0x7a540100u, evSkirtSlot = 0x7a540200u, evViewer = 0x7a540300u,
                   evBind = 0x7a540002u, evRegistry = 0x7a540003u, evDirector = 0x7a540004u, evFilter = 0x7a540005u;

const uint32_t kSpecial[] = {0x7fc00000u, 0xffc00001u, 0x7f800001u, 0xff800123u, 0x7fbfffffu, 0xff800000u,
                             0x7f800000u, 0x80000000u, 0x00000000u, 0x00000001u, 0x80000001u, 0x7f7fffffu,
                             0xff7fffffu, 0x00800000u, 0x7fe00000u, 0xffe00000u};

uint32_t Word(float f)
{
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}
uint32_t Hash(const char *s)
{
    if (!s) return 0;
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}

alignas(16) uint8_t gSkirt[0x13c + 0x10];
void Put(uint32_t offset, uint32_t value) { std::memcpy(gSkirt + offset, &value, 4); }
uint32_t Get(uint32_t offset)
{
    uint32_t v;
    std::memcpy(&v, gSkirt + offset, 4);
    return v;
}

struct World {
    uint32_t settingWrite[2]; // 0x100: nothing written
    bool sgCached;
    uint32_t pool, lotSea;
    bool flipSea;
    uint32_t skirtHeight, lotHeight;
    uint32_t normal[3];
    uint32_t bits[2];
    int swapSlot;   // the viewer slot (or -1: the director getter) that moves +0x128 to viewer 1; 0 none
    bool moveInShapes; // slot 93 moves the builder and the render group
    bool decoyRange;   // slot 93 returns another range
    uint32_t firstShape;
    // the filter's nodes
    uint32_t nodeAnswer[3];
    bool nodeWrites[3];
    uint32_t state[3][2];
    uint32_t flags[3];
    uint32_t otherIid;
    // per side
    nGZSceneGraph::cIVisibilityQueryFilter *filter;
};
World gW;

// The paths the original side reached over the seeds (the test fails when one is rare).
struct Reached {
    unsigned made, plainBind, seaBind, removed, swapped, nodesDrawn, flaggedDrawn;
};
Reached gReached;
bool gCounting;

// ---- hand objects ----
struct HandViewer {
    void **vt;
    uint32_t index;
    int32_t refs;
};
HandViewer gViewers[2];
void *gViewerTable[125];

struct HandTerrain {
    void **vt;
    uint32_t which; // 0 the lot terrain, 1 the skirt terrain
};
HandTerrain gLotTerrain, gSkirtTerrain;
void *gLotTable[17], *gSkirtTable[17];

void *gShapeList[2];
struct ShapeRange {
    void **first, **current, **end;
};
ShapeRange gDecoy;
uint32_t gDecoyState[2] = {0xffffffffu, 0xffffffffu};

void Swap(int slot)
{
    if (gW.swapSlot != slot || Get(0x128) != P(&gViewers[0])) return;
    Put(0x128, P(&gViewers[1]));
    Ev(0x7a5400ffu), gReached.swapped += gCounting;
}

void Note(const HandViewer *v, uint32_t slot) { Ev(evViewer | slot), Ev(v->index); }
uint32_t __fastcall VAddRef(HandViewer *v, void *) { return Note(v, 1), uint32_t(++v->refs); }
uint32_t __fastcall VRelease(HandViewer *v, void *) { return Note(v, 2), uint32_t(--v->refs); }
void __fastcall V66(HandViewer *v, void *, uint32_t a) { Note(v, 66), Ev(a), Swap(66); }
void __fastcall V77(HandViewer *v, void *, const char *name) { Note(v, 77), Ev(Hash(name)), Swap(77); }
void __fastcall V80(HandViewer *v, void *, uint32_t a) { Note(v, 80), Ev(a), Swap(80); }
void __fastcall V97(HandViewer *v, void *, uint32_t a) { Note(v, 97), Ev(a), Swap(97); }
void __fastcall V101(HandViewer *v, void *, void *bound, const uint32_t *plane, uint32_t flags)
{
    Note(v, 101), Ev(Norm(P(bound)));
    for (int i = 0; i < 4; ++i) Ev(plane[i]);
    Ev(flags), Swap(101);
}
void __fastcall V103(HandViewer *v, void *, nGZSceneGraph::cIVisibilityQueryFilter *filter)
{
    Note(v, 103), Ev(filter != nullptr);
    if (filter) Ev(filter->AddRef()), gW.filter = filter;
    Swap(103);
}
void __fastcall V123(HandViewer *v, void *, uint32_t a) { Note(v, 123), Ev(a), Swap(123); }
void __fastcall V124(HandViewer *v, void *, uint32_t a, const char *name) { Note(v, 124), Ev(a), Ev(Hash(name)), Swap(124); }

float AsFloat(uint32_t w)
{
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}
void *__fastcall LotSeaObject(HandTerrain *t, void *) { return Ev(evLotSlot | 4), Ev(t->which), &F(kLotSea); }
float __fastcall TerrainHeight(HandTerrain *t, void *)
{
    Ev(evSkirtSlot | 16), Ev(t->which);
    return AsFloat(t->which ? gW.skirtHeight : gW.lotHeight);
}

// ---- fakes ----
uint32_t GetService(Obj *, uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    Obj *const given = a[0] == kSettingsId ? &F(kSettings) : a[0] == kSgId ? &F(kSg) : nullptr;
    if (given) ++given->refs, *out = given;
    return given != nullptr;
}
uint32_t GetPropertyValue(Obj *, uint32_t *a)
{
    difftest::NotCounted bookkeeping;
    const char *const name = reinterpret_cast<const GZServiceString *>(uintptr_t(a[0]))->c_str();
    auto *const value = reinterpret_cast<uint8_t *>(uintptr_t(a[1]));
    const unsigned which = Hash(name) == Hash("nhoodWaterReflection") ? 0 : 1;
    Ev(evSetting), Ev(Hash(name)), Ev(value[4]); // (the value's vtable is each side's own class)
    if (gW.settingWrite[which] > 0xff) return 0;
    value[4] = uint8_t(gW.settingWrite[which]);
    return 1;
}
uint32_t SeaTest(Obj *, uint32_t *)
{
    if (gW.flipSea) gSkirt[0x135] ^= 1;
    return gW.lotSea;
}
uint32_t CreateViewer(Obj *, uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    ++gViewers[0].refs;
    *out = &gViewers[0];
    return 1;
}
uint32_t GetShapes(Obj *, uint32_t *a)
{
    auto *const range = reinterpret_cast<ShapeRange *>(uintptr_t(a[0]));
    range->first = &gShapeList[gW.firstShape];
    range->current = &gShapeList[1];
    range->end = &gShapeList[2];
    if (gW.moveInShapes) Put(0x130, P(&F(kBuilder2))), Put(0xe8, P(&F(kGroup2)));
    return gW.decoyRange ? P(&gDecoy) : a[0];
}
uint32_t BitOfName(Obj *, uint32_t *a)
{
    const char *const name = reinterpret_cast<const char *>(uintptr_t(a[0]));
    Ev(evRegistry), Ev(Hash(name));
    return gW.bits[Hash(name) == Hash("Props") ? 1 : 0];
}
unsigned NodeOf(Obj *self) { return unsigned(self - &F(kNode0)); }
uint32_t NodeQuery(Obj *self, uint32_t *a)
{
    const unsigned n = NodeOf(self);
    if (gW.nodeWrites[n]) {
        ++F(kRef).refs;
        *reinterpret_cast<void **>(uintptr_t(a[1])) = &F(kRef);
        F(kRef).value[0] = n;
    }
    return gW.nodeAnswer[n];
}
uint32_t NodeFlags(Obj *self, uint32_t *) { return gW.flags[NodeOf(self)]; }
uint32_t LayerState(Obj *self, uint32_t *a)
{
    auto *const out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    out[0] = gW.state[self->value[0]][0];
    out[1] = gW.state[self->value[0]][1];
    return P(gDecoyState);
}

nGZSceneGraph::cIRenderGroupRegistry *StandRegistry()
{
    return reinterpret_cast<nGZSceneGraph::cIRenderGroupRegistry *>(&F(kRegistry));
}
uint32_t Removed(Obj *, uint32_t *)
{
    gReached.removed += gCounting;
    return 0;
}
void __cdecl StandBind(const char *name, cIGZUnknown *builder, cIGZUnknown *part)
{
    Ev(evBind), Ev(Hash(name)), Ev(Norm(P(builder))), Ev(Norm(P(part)));
    if (gCounting) ++(Hash(name) == Hash("lotSkirtSea") ? gReached.seaBind : gReached.plainBind);
}
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void OnDirector()
{
    Ev(evDirector);
    if (gW.swapSlot == -1 && Get(0x128) == 0) Put(0x128, P(&gViewers[1])), Ev(0x7a5400feu), gReached.swapped += gCounting;
}

void Begin()
{
    ResetAll();
    gEv.reserve(1 << 12);
    gRanges.clear();
    AddRange(gSkirt, sizeof gSkirt, 0x51000000u);
    AddRange(&gViewers[0], sizeof(HandViewer), 0x52000000u);
    AddRange(&gViewers[1], sizeof(HandViewer), 0x53000000u);
    AddRange(&gLotTerrain, sizeof(HandTerrain), 0x54000000u);
    AddRange(&gSkirtTerrain, sizeof(HandTerrain), 0x55000000u);
    AddRange(gShapeList, sizeof gShapeList, 0x56000000u);
    AddRange(&gDecoy, sizeof gDecoy, 0x57000000u);
    AddRange(gDecoyState, sizeof gDecoyState, 0x58000000u);
    gW.filter = nullptr;
    for (uint32_t i = 0; i < 2; ++i) gViewers[i] = {gViewerTable, i, 5};
    gLotTerrain = {gLotTable, 0};
    gSkirtTerrain = {gSkirtTable, 1};
    gShapeList[0] = &F(kShapeA), gShapeList[1] = &F(kShapeB);
    gDecoy = {&gShapeList[1], &gShapeList[1], &gShapeList[2]};
    gFrameworkIndex = kCom;
    gOnDirectorFramework = &OnDirector;

    F(kFw).Set(5, "ddp", 0u, &GetService);
    F(kSettings).Set(9, "xx", 0u, &GetPropertyValue); // the key's text and the value's default, logged
    F(kSg).Set(36, "", &F(kPool));
    F(kPool).Set(9, "", gW.pool);
    F(kCom).Set(3, "ddp", 0u, &CreateViewer);
    F(kLotSea).Set(24, "d", 0u, &SeaTest);
    F(kShapes).Set(93, "p", 0u, &GetShapes);
    F(kGroup).Set(45, "p", 0u);
    F(kGroup).Set(46, "p", 0u, &Removed);
    F(kGroup2).Set(45, "p", 0u);
    F(kGroup2).Set(46, "p", 0u, &Removed);
    F(kRegistry).Set(3, "x", 0u, &BitOfName); // the name's text, logged
    for (unsigned n = 0; n < 3; ++n) {
        F(kNode0 + n).Set(0, "dp", 0u, &NodeQuery);
        F(kNode0 + n).Set(49, "", 0u, &NodeFlags);
    }
    F(kRef).Set(86, "p", 0u, &LayerState);
    F(kRef).Values("d");
}

void Tables()
{
    gViewerTable[1] = reinterpret_cast<void *>(&VAddRef);
    gViewerTable[2] = reinterpret_cast<void *>(&VRelease);
    gViewerTable[66] = reinterpret_cast<void *>(&V66);
    gViewerTable[77] = reinterpret_cast<void *>(&V77);
    gViewerTable[80] = reinterpret_cast<void *>(&V80);
    gViewerTable[97] = reinterpret_cast<void *>(&V97);
    gViewerTable[101] = reinterpret_cast<void *>(&V101);
    gViewerTable[103] = reinterpret_cast<void *>(&V103);
    gViewerTable[123] = reinterpret_cast<void *>(&V123);
    gViewerTable[124] = reinterpret_cast<void *>(&V124);
    gLotTable[4] = reinterpret_cast<void *>(&LotSeaObject);
    gLotTable[16] = reinterpret_cast<void *>(&TerrainHeight);
    gSkirtTable[16] = reinterpret_cast<void *>(&TerrainHeight);
}

uint32_t DrawHeight(std::mt19937 &gen)
{
    const uint32_t d = gen() % 8;
    if (d < 3) return kSpecial[gen() % std::size(kSpecial)];
    if (d < 7) return Word(float(int32_t(gen() % 129) - 64) / 8.0f);
    return uint32_t(gen());
}
uint32_t DrawByteWord(std::mt19937 &gen)
{
    const uint32_t low[] = {0, 1, 0x80, 2};
    return (uint32_t(gen()) & ~0xffu) | low[gen() % 4];
}
uint32_t DrawFlagWord(std::mt19937 &gen) { return gen() % 4 ? (gen() % 2 ? 1u : 0u) : DrawByteWord(gen); }

// The filter's own calls, after the function: what each answers, what it wrote and its count.
void ExerciseFilter(shape::DeleteRecorder &deletes)
{
    nGZSceneGraph::cIVisibilityQueryFilter *const face = gW.filter;
    if (!face) return;
    uint8_t *const base = reinterpret_cast<uint8_t *>(face) - 8;
    const auto count = [&] {
        uint32_t c;
        std::memcpy(&c, base + 4, 4);
        return c;
    };
    Ev(evFilter), Ev(count());
    gReached.made += gCounting;
    uint32_t words[2];
    std::memcpy(words, base + 0xc, 8);
    Ev(words[0]), Ev(words[1]);
    static void *sentinel = nullptr;
    const uint32_t iids[] = {kFilterIid, 1u, gW.otherIid};
    for (uint32_t iid : iids) {
        void *out = &sentinel;
        const bool r = face->QueryInterface(iid, &out);
        Ev(evFilter | 0x10), Ev(r), Ev(out == face ? 1 : out == base ? 2 : out == &sentinel ? 3 : 4), Ev(count());
        if (out != &sentinel) Ev(static_cast<cIGZUnknown *>(out)->Release());
    }
    for (unsigned n = 0; n < 3; ++n) {
        const bool drawn = face->Accept(reinterpret_cast<nGZSceneGraph::cIBoundedNode *>(&F(kNode0 + n)), nullptr);
        Ev(evFilter | 0x20), Ev(drawn);
        if (gCounting && drawn) ++gReached.nodesDrawn, gReached.flaggedDrawn += !(gW.state[n][0] & words[0]);
    }
    // The cRZUnknown face's RemoveRef / RefCount (slots 4 / 5), after an extra AddRef.
    auto *const unknown = reinterpret_cast<cIGZUnknown *>(base);
    Ev(unknown->AddRef());
    Ev(VirtualCall<uint32_t(__thiscall *)(void *), 4>(base));
    Ev(VirtualCall<uint32_t(__thiscall *)(void *), 5>(base));
    deletes.Begin();
    const uint32_t last = face->Release();
    deletes.End();
    Ev(evFilter | 0x30), Ev(last), Ev(uint32_t(deletes.Count())), Ev(deletes.Is(0, base, 0x14));
    deletes.Release();
}

using Fn = void(__thiscall *)(void *);

DIFF_TEST(LotSkirt_ConfigureOceanReflection, 0x2f7740)
{
    Globals globals;
    AllocatorScope allocator;
    shape::StandIn registry{0xaeb370u, &nGZSceneGraph::RenderGroupRegistry, &StandRegistry};
    shape::StandIn bind{0xaed340u, &nGZSceneGraph::BindNamedBuilderItems, &StandBind};
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::DeleteRecorder deletes;
    Tables();
    gReached = {};
    globals.Set(0x10c9378, &F(kFw));
    globals.SetWord(0x10cc458, 0);
    for (uint32_t i = 0; i < 3; ++i) globals.SetWord(0xffebc8 + 4 * i, 0);
    const Fn original = ctx.Original<Fn>(0x2f7740);
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2f7740u);
        // Mostly both on (the set-up then runs whenever +0x134 was off), the rest each way.
        for (uint32_t &w : gW.settingWrite) w = gen() % 4 == 0 ? 0x100 : gen() % 3 ? 1u : uint32_t(DrawByteWord(gen) & 0xff);
        gW.sgCached = gen() % 2;
        gW.pool = gen() % 5 ? 1u | (uint32_t(gen()) & ~0xffu) : DrawByteWord(gen);
        gW.lotSea = gen() % 5 ? 1u | (uint32_t(gen()) & ~0xffu) : DrawByteWord(gen);
        gW.flipSea = gen() % 8 == 0;
        gW.skirtHeight = DrawHeight(gen), gW.lotHeight = DrawHeight(gen);
        if (gen() % 4 == 0) gW.lotHeight = gW.skirtHeight;
        // 0xffebc8 is a verified read-only constant (0, 0, 1) in the image (never written anywhere).
        gW.normal[0] = 0u;
        gW.normal[1] = 0u;
        gW.normal[2] = 0x3f800000u;
        for (uint32_t &b : gW.bits) b = gen() % 3 ? gen() % 32 : uint32_t(gen()) % 4 ? 32 + gen() % 64 : uint32_t(gen());
        const int swaps[] = {0, 0, 0, -1, 66, 77, 80, 97, 101, 103, 123, 124};
        gW.swapSlot = swaps[gen() % std::size(swaps)];
        gW.moveInShapes = gen() % 6 == 0;
        // Real cIShapeRefNode::GetShapes returns cShapeRange by value (hidden out pointer in eax); a C++ by-value
        // return cannot hand back a different address in eax.
        gW.decoyRange = false;
        gW.firstShape = gen() % 2;
        for (unsigned n = 0; n < 3; ++n) {
            gW.nodeAnswer[n] = DrawFlagWord(gen);
            // A node that answers yes always writes (the original reads the reference unchecked).
            gW.nodeWrites[n] = (gW.nodeAnswer[n] & 0xff) || gen() % 2;
            const uint32_t pick[] = {0u, 1u << gW.bits[0], 1u << gW.bits[1], uint32_t(gen())};
            gW.state[n][0] = pick[gen() % 4] | (gen() % 3 ? 0u : pick[gen() % 4]);
            gW.state[n][1] = uint32_t(gen());
            gW.flags[n] = gen() % 2 ? 4u | uint32_t(gen()) : uint32_t(gen()) & ~4u;
        }
        gW.otherIid = gen() % 2 ? 0x1c585e30u : uint32_t(gen());

        for (uint32_t i = 0; i < 0x13c; i += 4) Put(i, uint32_t(gen()));
        std::memset(gSkirt + 0x13c, 0x5e, 0x10);
        Put(0xe4, P(&gLotTerrain));
        Put(0xe8, gen() % 6 ? P(&F(kGroup)) : 0);
        Put(0xf0, P(&gSkirtTerrain));
        const uint32_t viewers[] = {0, 0, P(&gViewers[0]), P(&gViewers[1])};
        Put(0x128, viewers[gen() % 4]);
        Put(0x12c, P(&F(kShapes)));
        Put(0x130, P(&F(kBuilder)));
        const uint8_t states[] = {0, 1, 2, 0xff};
        gSkirt[0x134] = states[gen() % 4];
        gSkirt[0x135] = gen() % 4 ? 1 : uint8_t(gen());
        const std::vector<uint8_t> before(gSkirt, gSkirt + sizeof gSkirt);

        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            Begin();
            *GameAddress<uint32_t>(0x10cc458) = gW.sgCached ? P(&F(kSg)) : 0;
            for (uint32_t i = 0; i < 3; ++i) *GameAddress<uint32_t>(0xffebc8 + 4 * i) = gW.normal[i];
            ctx.Mark(side ? "ours" : "original");
            gCounting = side == 0;
            if (side == 0) original(gSkirt);
            else reinterpret_cast<cLotSkirt *>(gSkirt)->ConfigureOceanReflection();
            Ev(0xeeee);
            ExerciseFilter(deletes);
            Blob &b = outcome[side];
            b = gEv;
            b.push_back(0xefef);
            CaptureFakes(b);
            for (const HandViewer &v : gViewers) b.push_back(uint32_t(v.refs));
            b.push_back(Norm(*GameAddress<uint32_t>(0x10cc458)));
            for (uint32_t i = 0; i < sizeof gSkirt; i += 4) {
                const bool pointer = i == 0xe4 || i == 0xe8 || i == 0xf0 || i == 0x128 || i == 0x12c || i == 0x130;
                b.push_back(pointer ? Norm(Get(i)) : Get(i));
            }
        }
        gOnDirectorFramework = nullptr;
        if (!Same(ctx, outcome[0], outcome[1], "ocean reflection", seed)) return;
    }
    const Reached &r = gReached;
    std::fprintf(stderr, "reached: made %u, plain bind %u, sea bind %u, removed %u, swapped %u, drawn %u, flagged %u\n",
                 r.made, r.plainBind, r.seaBind, r.removed, r.swapped, r.nodesDrawn, r.flaggedDrawn);
    for (unsigned n : {r.made, r.plainBind, r.seaBind, r.removed, r.swapped, r.nodesDrawn, r.flaggedDrawn})
        if (n < 40) return ctx.Fail("a path was reached only %u times (see the counts above)", n);
}

} // namespace lotskirtgroups_test
