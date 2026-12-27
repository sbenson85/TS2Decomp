// Differential tests for the lot imposter's awning parts (lane 261129m, scenegraph row LT2a2c; src/sg/cAwningImposter.h):
// LoadShapes 0x401590, PlacePosts 0x400fe0 and Place 0x401210.
//
// Every fake logs its calls (receiver, arguments as the values they show, out words as they find them) into one word log
// per side; the sides are compared word for word. Stood in on both sides (tests/code_patch.h): TSGlobals 0x20ddfb
// (the globals: slot 16 the catalog, whose slot 61 answers the awning or null), cRZString::Sprintf 0x1ad6f7 (vsnprintf; the
// text logged), GZCOM 0x1ae18d (slot 3 hands out shape-ref node fakes), FirstShapeOfSubtree 0x3bc4d0
// (a shape fake or null), TileCentreOnGround 0x7dd660 and WithGroundHeight 0x7dddc0 (scripted floats, NaN and infinities
// among them). Patched over (not ours yet, called through OriginalFunction by ours): 0x7f2b50 (the kind and turns: the
// kind and the turns written for every index, see the narrowing) and TileEdgeQuery 0x7f29a0
// (0-5 points in a block from the allocator service fake, cell 0x10c95d4, whose slots 3 / 4 log the size and which block
// is freed). The SG system (cell 0x10cc458) answers FindModel (slot 23) with a model fake or null; the cached world (cell
// 0x10cc45c) is a fake no slot of which is called. The image's operator new / delete (0x824632 / 0x824624) are ours, so
// the original's inline strings (longer than 15 characters too) are freed where ours made them; RZMemory::Free 0x1be3a1
// is stood in on both sides with the same free, since a string block either side made may reach it.
//
// Narrowing (an output the original does not determine): for an awning index of 40 or more 0x7f2b50 leaves the turns
// unwritten, and the original's turns are then whatever its stack held (ours: zero). The 0x7f2b50 fake writes the turns
// and the kind for every index, so what is compared is always determined (the original reads its stack's leftovers for
// either one left unwritten; ours starts them at -1 and zero).
// FindModel's sixth argument is not compared: FindModel does not read it, the original passes 0xc1ed45's answer there
// and ours passes zero (the call to 0xc1ed45 itself is compared).
//
// Demands beyond the game, not made: Place with a null node whose models load (both sides dereference the null scene;
// the stand-in for LoadShapes fails whenever the node is null).
//
// cAwningImposter_LoadShapes (0x401590): the awning found or not; model and pole names null, empty, short and long; the
// out words starting null or not (a null name leaves its word as it was, and the answer reads it); kinds over the range.
// cAwningImposter_PlacePosts (0x400fe0): 0-5 edge points; null or real post models and shapes; mNode a fake (null with
// no points).
// cAwningImposter_Place (0x401210): LoadShapes and PlacePosts stood in on both sides (logging, answering models or null and
// a result not tied to them); mNode before and the node argument drawn from null and two fakes (equal or not); kinds 5,
// 8, 9, 10 and others, a kind 9 tile with and without edge points; turns from negative to large (odd ones too).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"

#include "rz/Singleton_20ddfb.h"
#include "rz/GeneralAllocator.h"
#include "rz/RZMemory.h"
#include "world/WorldLotQueries.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/cAwningImposter.h"
#include "sg/cLotImposterDisplay.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

#include <Windows.h>
#include <bit>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace awningimp_test {

using nTSSG::cAwningImposter;
using nTSWorld::WorldPair;
using nTSWorld::WorldTile;
using Log = std::vector<uint32_t>;

Log gLog;
void L(uint32_t v) { gLog.push_back(v); }
uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }
float Fb(uint32_t b) { return std::bit_cast<float>(b); }

std::mt19937 gR; // the fakes' answers, reseeded alike per side

const uint32_t kFloatBits[] = {
    0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x3f000000, 0x7f800000, 0xff800000, 0x7fc00000,
    0xffc00000, 0x7fc12345, 0x00000001, 0x40200000, 0x4b000001, 0x7f7fffff, 0x3eaaaaab, 0x42c80000,
};
float AnyFloat()
{
    return gR() % 3 ? Fb(kFloatBits[gR() % std::size(kFloatBits)]) : float(int32_t(gR() % 2001) - 1000) / 8.0f;
}

bool IsStack(const void *p)
{
    const auto *tib = reinterpret_cast<const NT_TIB *>(NtCurrentTeb());
    return p >= tib->StackLimit && p < tib->StackBase;
}

void __fastcall BadSlot(void *, void *)
{
    std::fprintf(stderr, "awning test: an unexpected slot\n");
    std::abort();
}

void LogText(const char *s)
{
    const size_t n = std::strlen(s);
    L(uint32_t(n));
    for (size_t k = 0; k < n; ++k) L(uint8_t(s[k]));
}

struct Obj {
    void **vt;
    uint32_t id;
};
uint32_t Id(const void *p) { return p ? static_cast<const Obj *>(p)->id : 0; }
void Fill(void **vt, unsigned n)
{
    for (unsigned k = 0; k < n; ++k) vt[k] = reinterpret_cast<void *>(&BadSlot);
}

// ---- counted fakes: the scene nodes, the new shape-ref nodes, shapes, models ----
uint32_t __fastcall AddRef(Obj *self, void *) { return L(0xadd), L(self->id), 1; }
uint32_t __fastcall Release(Obj *self, void *) { return L(0x3e1), L(self->id), 0; }

void *gSceneVT[50];
Obj gScene[2];
uint32_t __fastcall AddChild(Obj *self, void *, Obj *child) { return L(0x45), L(self->id), L(Id(child)), 1; }

void *gNodeVT[100];
Obj gNode[4];
uint32_t gNodes;
uint32_t __fastcall AddShape(Obj *self, void *, Obj *shape) { return L(0x94), L(self->id), L(Id(shape)), 1; }
uint32_t __fastcall SetTransformParts(Obj *self, void *, const float *position, const float *rotation)
{
    L(0x62), L(self->id), L(IsStack(position) ? 0x57ac : 0xbad), L(IsStack(rotation) ? 0x57ac : 0xbad);
    for (int k = 0; k < 3; ++k) L(Bits(position[k]));
    for (int k = 0; k < 4; ++k) L(Bits(rotation[k]));
    return 1;
}

void *gPlainVT[4];
Obj gShape[3], gModel[3];

// ---- the framework (GZCOM) ----
void *gFrameworkVT[8];
Obj gFramework;
uint32_t __fastcall GetClassObject(Obj *self, void *, uint32_t cls, uint32_t iid, void **out)
{
    L(0xc1a), L(self->id), L(cls), L(iid), L(IsStack(out) ? 0x57ac : 0xbad), L(uint32_t(uintptr_t(*out)));
    *out = &gNode[gNodes++ % 4];
    return 1;
}
void *__cdecl StandFramework() { return L(0x18d), &gFramework; }

// ---- FirstShapeOfSubtree, the tile's centre and the ground height ----
bool __cdecl StandFirstShape(cIGZUnknown *model, cIGZUnknown **out)
{
    L(0x4d0), L(Id(model)), L(IsStack(out) ? 0x57ac : 0xbad), L(uint32_t(uintptr_t(*out)));
    *out = gR() % 5 ? reinterpret_cast<cIGZUnknown *>(&gShape[gR() % 3]) : nullptr;
    return *out != nullptr;
}
const WorldTile *gTile;
float *__cdecl StandCentre(float *out, const int32_t *tile)
{
    L(0x660), L(IsStack(out) ? 0x57ac : 0xbad), L(reinterpret_cast<const void *>(tile) == gTile);
    for (int k = 0; k < 3; ++k) out[k] = AnyFloat();
    return out;
}
float *__cdecl StandGround(float *out, const float *in)
{
    L(0xdc0), L(IsStack(out) ? 0x57ac : 0xbad);
    for (int k = 0; k < 3; ++k) L(Bits(in[k]));
    out[0] = in[0], out[1] = in[1], out[2] = AnyFloat();
    return out;
}

// ---- the allocator service (cell 0x10c95d4) and TileEdgeQuery ----
void *gServiceVT[8];
Obj gService;
void *gEdgeBlock;
int gLive;
void *__fastcall ServiceAllocate(Obj *, void *, uint32_t bytes)
{
    L(0xa11c), L(bytes);
    ++gLive;
    return std::malloc(bytes);
}
// The edge block's free, by either road: the service's slot 4 (the original's inline free) or RZMemory::Free (what the
// service's slot 4 forwards to; ServiceBlockVector::FreeBlock calls it straight). Other blocks go on to the allocator.
void FreeAny(void *block)
{
    if (block && block != gEdgeBlock) return RZMemory::GlobalAllocator()->Free(block);
    L(0xf4ee), L(block ? 1 : 0);
    if (block) --gLive, gEdgeBlock = nullptr;
    std::free(block);
}
void __fastcall ServiceFree(Obj *, void *, void *block) { FreeAny(block); }
void __cdecl StandRzFree(void *block) { FreeAny(block); }
struct Points {
    float *first, *last, *end;
};
Obj gWorld;
uint32_t gEdgeCount; // the next query's point count (scripted per case)
bool gEdgesAny;
bool __cdecl FakeEdgeQuery(const WorldTile *tile, void *world, Points *points)
{
    L(0x29a0), L(tile == gTile), L(world == &gWorld), L(IsStack(points) ? 0x57ac : 0xbad);
    L(uint32_t(uintptr_t(points->first))), L(uint32_t(uintptr_t(points->last))), L(uint32_t(uintptr_t(points->end)));
    const uint32_t n = gEdgeCount;
    if (n) {
        auto *const service = *GameAddress<Obj *>(0x10c95d4);
        auto *const block = static_cast<float *>(
            reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(service->vt[3])(service, n * 12));
        for (uint32_t k = 0; k < n * 3; ++k) block[k] = AnyFloat();
        gEdgeBlock = block;
        points->first = block, points->last = block + n * 3, points->end = block + n * 3 + 3 * (gR() % 2);
        gEdgesAny = true;
    }
    return gR() % 2 != 0;
}

// ---- 0x7f2b50: the kind and the turns ----
const int32_t kKinds[] = {5, 8, 9, 10, 0, 1, 4, 6, 7, 11, -1, 9, 9, 5, 8, 0x7fffffff};
const int32_t kTurns[] = {0, 1, 2, 3, 4, 5, 7, -1, -2, -3, -7, 8, 0x7fffffff, int32_t(0x80000000u), 6, 2};
void __cdecl FakeKindAndTurns(uint32_t index, int32_t *kind, int32_t *turns)
{
    L(0x2b50), L(index), L(IsStack(kind) ? 0x57ac : 0xbad), L(IsStack(turns) ? 0x57ac : 0xbad);
    *kind = kKinds[index % std::size(kKinds)];
    *turns = kTurns[gR() % std::size(kTurns)]; // (the narrowing: see the file comment)
}

// ---- the globals, the catalog and the awning ----
void *gGlobalsVT[20], *gCatalogVT[64], *gAwningVT[30], *gFaceVT[20];
Obj gGlobals, gCatalog;
struct FakeAwning {
    void **vt;
    const int32_t *vbptr; // +4: the product's virtual base table
    uint32_t id, pad;
    void **faceVt;        // +16: face 2 (vbtable entry 2 = 12, from +4)
    uint32_t faceId;
} gAwning;
const int32_t kAwningVbtable[3] = {-4, 0, 12};
bool gAwningFound;
void *__cdecl StandSingleton() { return L(0xddfb), &gGlobals; }
void *__fastcall GetCatalog(Obj *self, void *) { return L(0x16), L(self->id), &gCatalog; }
void *__fastcall FindAwning(Obj *self, void *, uint32_t key)
{
    L(0x61), L(self->id), L(key);
    gAwningFound = gR() % 6 != 0;
    return gAwningFound ? &gAwning : nullptr;
}
const char *const kNames[] = {"awn", "AwningHCap", nullptr, "", "a_quite_long_awning_model_name", "awnCorner"};
const char *__fastcall ModelName(FakeAwning *self, void *, int32_t kind)
{
    L(0x25), L(self->id), L(uint32_t(kind));
    return kNames[gR() % std::size(kNames)];
}
const char *__fastcall PoleName(FakeAwning *self, void *)
{
    L(0x26), L(self->id);
    return kNames[gR() % std::size(kNames)];
}
uint32_t __fastcall FaceWord(void *self, void *)
{
    L(0x18), L(self == &gAwning.faceVt);
    return gR();
}

// ---- the SG system (cell 0x10cc458): FindModel ----
void *gSystemVT[30];
Obj gSystem;
void **gModelOut, **gPoleOut;
uint32_t __fastcall FindModel(Obj *self, void *, const char *name, const uint32_t *group, const char *fallback, uint32_t iid,
                              void **out, uint32_t)
{
    L(0x23), L(self->id);
    LogText(name);
    L(uint32_t(uintptr_t(group))), L(uint32_t(uintptr_t(fallback))), L(iid);
    L(out == gModelOut ? 1 : out == gPoleOut ? 2 : 0xbad), L(uint32_t(uintptr_t(*out)));
    *out = gR() % 4 ? &gModel[gR() % 3] : nullptr;
    return 0x5a5a5a5a;
}

// ---- cRZString::Sprintf ----
cRZString *__cdecl StandSprintf(cRZString *self, const char *fmt, ...)
{
    char text[128];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    L(0x6f7), L(IsStack(self) ? 0x57ac : 0xbad);
    LogText(text);
    self->mString = text;
    return self;
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// The fakes, the cells and the stand-ins every test here uses.
struct Fixture {
    void **systemCell = GameAddress<void *>(0x10cc458), **worldCell = GameAddress<void *>(0x10cc45c);
    void **serviceCell = GameAddress<void *>(0x10c95d4);
    int32_t *serviceGuard = GameAddress<int32_t>(0x10c95d8);
    void *savedSystem = *systemCell, *savedWorld = *worldCell, *savedService = *serviceCell;
    int32_t savedGuard = *serviceGuard;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::StandIn singleton{0x20ddfbu, &TSGlobals, &StandSingleton};
    shape::StandIn sprintf{0x1ad6f7u, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf};
    shape::StandIn framework{0x1ae18du, &GZCOM, &StandFramework};
    shape::StandIn firstShape{0x3bc4d0u, &nTSSG::FirstShapeOfSubtree, &StandFirstShape};
    shape::StandIn centre{0x7dd660u, &worldmath::TileCentreOnGround, &StandCentre};
    shape::StandIn ground{0x7dddc0u, &worldmath::WithGroundHeight, &StandGround};
    shape::StandIn kindAndTurns{0x7f2b50u, &worldlot::AwningKindAndTurns, &FakeKindAndTurns};
    shape::StandIn edges{0x7f29a0u, &worldlot::TileEdgeQuery, &FakeEdgeQuery};
    shape::StandIn rzFree{0x1be3a1u, &RZMemory::Free, &StandRzFree};

    Fixture()
    {
        gLog.reserve(1u << 16);
        Fill(gSceneVT, 50), Fill(gNodeVT, 100), Fill(gPlainVT, 4), Fill(gFrameworkVT, 8), Fill(gServiceVT, 8);
        Fill(gGlobalsVT, 20), Fill(gCatalogVT, 64), Fill(gAwningVT, 30), Fill(gFaceVT, 20), Fill(gSystemVT, 30);
        for (void **vt : {gSceneVT, gNodeVT, gPlainVT}) {
            vt[1] = reinterpret_cast<void *>(&AddRef);
            vt[2] = reinterpret_cast<void *>(&Release);
        }
        gSceneVT[45] = reinterpret_cast<void *>(&AddChild);
        gNodeVT[94] = reinterpret_cast<void *>(&AddShape);
        gNodeVT[62] = reinterpret_cast<void *>(&SetTransformParts);
        gFrameworkVT[3] = reinterpret_cast<void *>(&GetClassObject);
        gServiceVT[3] = reinterpret_cast<void *>(&ServiceAllocate);
        gServiceVT[4] = reinterpret_cast<void *>(&ServiceFree);
        gGlobalsVT[16] = reinterpret_cast<void *>(&GetCatalog);
        gCatalogVT[61] = reinterpret_cast<void *>(&FindAwning);
        gAwningVT[25] = reinterpret_cast<void *>(&ModelName);
        gAwningVT[26] = reinterpret_cast<void *>(&PoleName);
        gFaceVT[18] = reinterpret_cast<void *>(&FaceWord);
        gSystemVT[23] = reinterpret_cast<void *>(&FindModel);
        for (uint32_t k = 0; k < 2; ++k) gScene[k] = {gSceneVT, 0x5c0 + k};
        for (uint32_t k = 0; k < 4; ++k) gNode[k] = {gNodeVT, 0x40de + k};
        for (uint32_t k = 0; k < 3; ++k) gShape[k] = {gPlainVT, 0x5ea0 + k}, gModel[k] = {gPlainVT, 0x30de + k};
        gFramework = {gFrameworkVT, 0xf3a};
        gService = {gServiceVT, 0xa1c};
        gWorld = {gPlainVT, 0x3041};
        gGlobals = {gGlobalsVT, 0x6106};
        gCatalog = {gCatalogVT, 0xca7};
        gAwning = {gAwningVT, kAwningVbtable, 0xa3a, 0, gFaceVT, 0xa3b};
        gSystem = {gSystemVT, 0x5957};
        *systemCell = &gSystem;
        *worldCell = &gWorld;
        *serviceCell = &gService;
        *serviceGuard = INT32_MIN;
    }
    ~Fixture()
    {
        *systemCell = savedSystem, *worldCell = savedWorld, *serviceCell = savedService, *serviceGuard = savedGuard;
    }
    Fixture(const Fixture &) = delete;
    Fixture &operator=(const Fixture &) = delete;
};

// Starts one side's run: the log cleared, the answers reseeded, the counters zero.
void Begin(uint32_t answers)
{
    gLog.clear();
    gR.seed(answers);
    gNodes = 0;
    gLive = 0;
    gEdgeBlock = nullptr;
}
// Ends it: the blocks the service still holds.
void End() { L(0xe0d), L(uint32_t(gLive)); }

bool Compare(difftest::Context &ctx, const char *what, uint32_t seed, const Log (&logs)[2])
{
    ++ctx.cases;
    if (logs[0] == logs[1]) return true;
    size_t k = 0;
    while (k < logs[0].size() && k < logs[1].size() && logs[0][k] == logs[1][k]) ++k;
    ctx.Fail("%s seed %u: the logs differ at word %zu of %zu / %zu (original %08x, ours %08x)", what, seed, k,
             logs[0].size(), logs[1].size(), k < logs[0].size() ? logs[0][k] : 0u, k < logs[1].size() ? logs[1][k] : 0u);
    return false;
}

// ---- Place's stand-ins for its two callees ----
bool gLoadAnswer;
bool __cdecl StandLoad(const WorldPair *pair, const int32_t *kind, cIGZUnknown **model, cIGZUnknown **pole)
{
    L(0x1590), L(IsStack(pair) ? 0x57ac : pair->first), L(uint32_t(*kind)), L(IsStack(kind) ? 0x57ac : 0xbad);
    L(IsStack(model) ? 0x57ac : 0xbad), L(uint32_t(uintptr_t(*model))), L(IsStack(pole) ? 0x57ac : 0xbad);
    L(uint32_t(uintptr_t(*pole)));
    if (gR() % 3) *model = reinterpret_cast<cIGZUnknown *>(&gModel[gR() % 3]);
    if (gR() % 3) *pole = reinterpret_cast<cIGZUnknown *>(&gModel[gR() % 3]);
    return gLoadAnswer;
}
cAwningImposter *gThis;
void __fastcall StandPosts(cAwningImposter *self, void *, const WorldTile *tile, const WorldPair *pair, cIGZUnknown *pole)
{
    L(0x0fe0), L(self == gThis), L(Id(self->mNode)), L(tile == gTile), L(IsStack(pair) ? 0x57ac : pair->first), L(Id(pole));
}

} // namespace awningimp_test

using namespace awningimp_test;

DIFF_TEST(cAwningImposter_LoadShapes, 0x401590)
{
    Fixture fixture;
    using Fn = bool(__cdecl *)(const WorldPair *, const int32_t *, cIGZUnknown **, cIGZUnknown **);
    const Fn orig = ctx.Original<Fn>(0x401590);
    const Fn ours = &cAwningImposter::LoadShapes;
    static const int32_t kKindArgs[] = {0, 5, 8, 9, 10, -1, 0x7fffffff, 3};
    int found = 0, missing = 0, loaded = 0, failed = 0;
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 r(seed * 2654435761u + 0x401590u);
        const WorldPair pair{r() % 4 ? r() % 64 : r(), r()};
        const int32_t kind = kKindArgs[r() % std::size(kKindArgs)];
        const bool junkModel = r() % 4 == 0, junkPole = r() % 4 == 0; // words a null name leaves as they were
        const uint32_t answers = r();
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            Begin(answers);
            cIGZUnknown *model = junkModel ? reinterpret_cast<cIGZUnknown *>(&gModel[2]) : nullptr;
            cIGZUnknown *pole = junkPole ? reinterpret_cast<cIGZUnknown *>(&gModel[1]) : nullptr;
            gModelOut = reinterpret_cast<void **>(&model), gPoleOut = reinterpret_cast<void **>(&pole);
            const bool got = (side ? ours : orig)(&pair, &kind, &model, &pole);
            L(0x7e5), L(got), L(Id(model)), L(Id(pole));
            End();
            logs[side] = gLog;
            if (side == 0) (gAwningFound ? found : missing)++, (got ? loaded : failed)++;
        }
        if (!Compare(ctx, "load shapes", seed, logs) && ctx.failures.size() >= 6) return;
    }
    if (found < 600 || missing < 100 || loaded < 200 || failed < 300)
        ctx.Fail("coverage: found %d, missing %d, loaded %d, failed %d", found, missing, loaded, failed);
}

DIFF_TEST(cAwningImposter_PlacePosts, 0x400fe0)
{
    Fixture fixture;
    using Fn = void(__thiscall *)(cAwningImposter *, const WorldTile *, const WorldPair *, cIGZUnknown *);
    const Fn orig = ctx.Original<Fn>(0x400fe0);
    const Fn ours = reinterpret_cast<Fn>(shape::MemberCode(&cAwningImposter::PlacePosts));
    int none = 0, some = 0;
    for (uint32_t seed = 0; seed < 1000; ++seed) {
        std::mt19937 r(seed * 2246822519u + 0x400fe0u);
        gEdgeCount = r() % 3 ? r() % 6 : 0;
        const bool scene = gEdgeCount || r() % 2;
        cIGZUnknown *const pole = r() % 5 ? reinterpret_cast<cIGZUnknown *>(&gModel[r() % 3]) : nullptr;
        const uint32_t answers = r();
        uint32_t tileWords[6];
        for (uint32_t &w : tileWords) w = r();
        const WorldPair pair{r(), r()};
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            Begin(answers);
            gTile = reinterpret_cast<const WorldTile *>(tileWords);
            cAwningImposter object{scene ? reinterpret_cast<cIGZUnknown *>(&gScene[0]) : nullptr};
            (side ? ours : orig)(&object, gTile, &pair, pole);
            L(0x7e5), L(Id(object.mNode)), L(gNodes);
            End();
            logs[side] = gLog;
        }
        (gEdgeCount ? some : none)++;
        if (!Compare(ctx, "place posts", seed, logs) && ctx.failures.size() >= 6) return;
    }
    if (none < 200 || some < 500) ctx.Fail("coverage: no points %d, points %d", none, some);
}

DIFF_TEST(cAwningImposter_Place, 0x401210)
{
    Fixture fixture;
    shape::StandIn load{0x401590u, &cAwningImposter::LoadShapes, &StandLoad};
    shape::StandIn posts{0x400fe0u, &cAwningImposter::PlacePosts, &StandPosts};
    using Fn = bool(__thiscall *)(cAwningImposter *, const WorldTile *, const WorldPair *, cIGZUnknown *);
    const Fn orig = ctx.Original<Fn>(0x401210);
    const Fn ours = reinterpret_cast<Fn>(shape::MemberCode(&cAwningImposter::Place));
    int placed = 0, unloaded = 0, edged = 0, edgedWithPoints = 0, posted = 0, farIndex = 0, same = 0;
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 r(seed * 2654435761u + 0x401210u);
        Obj *const choices[3] = {nullptr, &gScene[0], &gScene[1]};
        Obj *const before = choices[r() % 3];
        Obj *const node = r() % 4 == 0 ? before : choices[r() % 3];
        // The index: under 40 mostly (kinds 9 and the post kinds often), 40 and up sometimes.
        const uint32_t index = r() % 6 == 0 ? (r() % 2 ? 40 + r() % 3 : r()) : r() % 2 ? r() % 40 : (r() % 2 ? 2 : 0);
        gEdgeCount = r() % 2 ? 0 : 1 + r() % 4;
        gLoadAnswer = node && r() % 4 != 0;
        const uint32_t answers = r();
        uint32_t tileWords[6];
        for (uint32_t &w : tileWords) w = r();
        const WorldPair pair{r() % 64, index};
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            Begin(answers);
            gEdgesAny = false;
            gTile = reinterpret_cast<const WorldTile *>(tileWords);
            cAwningImposter object{reinterpret_cast<cIGZUnknown *>(before)};
            gThis = &object;
            const bool got = (side ? ours : orig)(&object, gTile, &pair, reinterpret_cast<cIGZUnknown *>(node));
            L(0x7e5), L(got), L(Id(object.mNode)), L(gNodes);
            End();
            logs[side] = gLog;
            if (side == 0) {
                (got ? placed : unloaded)++;
                const int32_t kind = index < 40 ? kKinds[index % std::size(kKinds)] : 0;
                if (index < 40 && kind == 9) (gEdgesAny ? edgedWithPoints : edged)++;
                if (got && index < 40 && (kind == 5 || kind == 8 || (kind == 9 && !gEdgesAny))) ++posted;
                if (index >= 40) ++farIndex;
                if (node == before) ++same;
            }
        }
        if (!Compare(ctx, "place", seed, logs) && ctx.failures.size() >= 6) return;
    }
    if (placed < 600 || unloaded < 600 || edged < 60 || edgedWithPoints < 60 || posted < 150 || farIndex < 150 || same < 400)
        ctx.Fail("coverage: placed %d, unloaded %d, kind 9 without / with points %d / %d, posts %d, index 40 and up %d, "
                 "same node %d",
                 placed, unloaded, edged, edgedWithPoints, posted, farIndex, same);
}
