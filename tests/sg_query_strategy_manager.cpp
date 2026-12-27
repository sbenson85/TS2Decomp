// Differential test of nTSSG::cQueryStrategyManager and its strategies as whole classes (src/sg/cQueryStrategyManager.cpp,
// lane 261123o): the factory 0x2c1010, the constructor 0x2c0300, every slot of the manager's vtable 0xdb56d0 (0 QI 0x2c10f0,
// 1 AddRef 0x148fb0, 2 Release 0x2c1190, 3-20 the getters, 21 the deleting destructor 0x2c0c00 over 0x2c0a10), and of the
// strategies' vtables: cRayQueryNearerStrategy 0xdb5654 (0 QI 0x2c1090, 1 0x148fb0, 2 Release 0x2c1150, 3 Visit
// 0x2c0dc0, 4 0x2c0c20 over 0x2c0ba0; constructor 0x2c0980), cRayQueryWallOrRoofOrVisibleFloorStrategy 0xdb566c (3 Visit
// 0x2c0e20; constructor 0x2c09b0), cGroundOrHiddenFloorObjectQueryStrategy 0xdb5684 (3 Visit 0x2c0c60, 4 0x2c0bc0 over
// 0x2c09f0; constructor 0x2c02b0), cShadowViewerFilter 0xdb56b8 (0 QI 0x2c1120, 3 Accept 0x2c12f0, 4 0x2c0c40 over
// 0x2c0bb0; constructor 0x2c09e0).
//
// Each case builds one object per side, the original's (its constructor on a fresh block, or the factory) and ours
// (placement new, or Create), and calls it through its own vtable: the image's on the original's side, our compiler's on
// ours, so the strategies the manager made (and the virtual Release / deleting destructor they reach) stay on their side.
//
// The world (svcfx fakes, tests/ts_services_fixture.h); each fake's behaviour is read from the producer named:
//   - F(0..7) scene nodes (cBoundedNode and the composition tree, src/sg/SGNodeInterfaces.h): GetParent 34 returns value[0]
//     (a later node or none: no cycles); TestFlag 48 the bit of the flags word value[1] and GetFlags 49 the word, as
//     cCompositionTreeNode's (a bool in al: the upper bytes are garbage here, which the consumer must ignore);
//     FirstHitLinear 75 logs *t, hits by the bits of value[2] in turn (value[6] counts) and writes *t = value[3] on a hit
//     (or always, if value[5]: a node's line test may move *t without a hit, as cBoundedNode's does through its bound);
//     QI 0 hands out, for the portal face iid 0xfa1c39ed, the node's portal face when value[4] is set (AddRef'd).
//   - Portal faces (cPortalNode's cIPortalNode, a virtually derived interface: the face's vbptr at +4, its cIGZUnknown base
//     at the offset in the vbtable's second entry, here the node itself) answer GetOwner 120 with an owner (or null);
//     owners (cTSObject) answer slot 138 with a bit (0x5312a0 tests a flag word: a bool in al, garbage above).
//   - F(8) the line (cLinear3): PointAt 33 returns, through the hidden return pointer, the point (x + t, y + 2t, z) of its
//     value floats.
//   - F(9) the world database (cWorldDB, cell 0x10cc45c): HasFloor 50 logs the tile, mask and flag, answers by its bits.
//   - F(10) the framework (cell 0x10c9378, RZFramework 0x1427b5): slot 5 GetSystemService hands out F(9) AddRef'd
//     when value[0] (cGZFramework's queries the service), else nothing.
//   - F(12), F(13) stand for strategies the test puts in the manager's members (lifecycle test).
// Patched on both sides (shape::CodePatch on the image; ours call the image's): 0x7e2cc0 (the tile value of a point, which
// reads the world's level data: logged, a count returned) and 0x7e0470 (whether a tile is sunken, i.e. the level below is
// a deck's foundation, via 0x7e0430 / 0x7e0380: logged, a bit returned). operator new (the image's 0x824632, ours) is
// malloc with the block filled 0xcd; operator delete is shape::DeleteRecorder's, its calls logged in order among the
// fakes' calls.
//
// Narrowings (docs/lane/test.md): after a destructor with flags 0 (slot 21 / slot 4 without delete), the object's words
// are not compared (the game only destroys these through Release, slot 4 / 21 with 1: demand beyond the game; the
// original's non-deleting destructor leaves its vtable at the nearer strategy's even in a wall strategy, ours at its own).
//
// Compared: results (al for the bools, pointers normalised), every word of the manager and of each strategy it holds (vtables
// as an index into each side's own five), every fake's reference count and value words, the world cell, every logged call
// in order, and the deletes (blocks normalised, sizes, in order among the calls).
#include "world/WorldHeights.h"
#include "code_patch.h"
#include "difftest.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "sg/cQueryStrategyManager.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>

namespace {

using namespace svcfx;
using nTSSG::cQueryStrategyManager;
using nTSSG::cQueryStrategyManagerAdapters;

constexpr uint32_t kManagerSize = 0x50;
constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kWorldCell = 0x10cc45c;
constexpr uint32_t kIidPortalNode = 0xfa1c39ed;

enum : uint32_t {
    evDelete = 0x90,
    evStep,
    evOwner,
    evHidden,
    evTileValue,
    evCut,
    evFloor,
    evHit,
};
enum : unsigned {
    fNode0 = 0,
    kNodes = 8,
    fLinear = 8,
    fWorld,
    fFramework,
    fViewer,
    fMember0,
};

// The five vtables: the manager, nearer, wall-or-roof, ground-or-hidden, the filter; and each kind's size.
constexpr uint32_t kGameVT[5] = {0xdb56d0, 0xdb5654, 0xdb566c, 0xdb5684, 0xdb56b8};
constexpr uint32_t kSizes[5] = {kManagerSize, 0x14, 0x14, 0x10, 8};
void *gOurVT[5];

uint32_t VtKind(uint32_t vt, int side)
{
    for (uint32_t i = 0; i < 5; ++i)
        if (vt == (side ? P(gOurVT[i]) : P(GameAddress<void>(kGameVT[i])))) return i;
    return 0xbad;
}

// The composition flags the strategies test (and bits 8, 15 TestFlag reads).
constexpr uint32_t kFlagPool[] = {0x1,      0x4,      0x8,       0x100,     0x400,     0x8000,
                                  0x20000,  0x40000,  0x80000,   0x100000,  0x200000,  0x400000,
                                  0x800000, 0x1000000, 0x2000000, 0x4000000, 0x10000000, 0x20000000};

uint32_t PickFlags(std::mt19937 &g, uint32_t percent)
{
    uint32_t m = 0;
    for (uint32_t bit : kFlagPool)
        if (g() % 100 < percent) m |= bit;
    return m;
}

// ---- fakes ----------------------------------------------------------------------------------------------------------

struct Face {
    void **vt;
    const int32_t *vbptr;
    void *owner;
    uint32_t id;
    int32_t vbtable[2];
};
struct Owner {
    void **vt;
    uint32_t id;
    uint32_t hidden;
};
Face gFaces[kNodes];
Owner gOwners[3];
void *gFaceVT[121];
void *gOwnerVT[139];

uint32_t gCutBits, gCutCount, gTileValues;

void *__fastcall FaceOwner(Face *self, void *)
{
    Ev(evOwner), Ev(Norm(P(self)));
    return self->owner;
}

uint32_t __fastcall OwnerHidden(Owner *self, void *)
{
    Ev(evHidden), Ev(Norm(P(self)));
    return 0x5a5a5a00u | self->hidden;
}

uint32_t GetParentFn(Obj *self, uint32_t *) { return self->value[0]; }
uint32_t TestFlagFn(Obj *self, uint32_t *a) { return 0x5a5a5a00u | (self->value[1] >> (a[0] & 31) & 1); }
uint32_t GetFlagsFn(Obj *self, uint32_t *) { return self->value[1]; }

uint32_t HitFn(Obj *self, uint32_t *a)
{
    auto *t = reinterpret_cast<float *>(uintptr_t(a[0]));
    uint32_t bits;
    std::memcpy(&bits, t, 4);
    Ev(evHit), Ev(bits);
    const uint32_t hit = self->value[2] >> (self->value[6]++ & 31) & 1;
    if (hit || self->value[5]) std::memcpy(t, &self->value[3], 4);
    return 0x5a5a5a00u | hit;
}

uint32_t NodeQueryInterface(Obj *self, uint32_t *a)
{
    if (a[0] != kIidPortalNode || !self->value[4]) return 0;
    Face &face = gFaces[self->id - 200 - fNode0];
    face.vt = gFaceVT;
    face.vbptr = face.vbtable;
    face.owner = self->value[4] <= 3 ? static_cast<void *>(&gOwners[self->value[4] - 1]) : nullptr;
    face.id = self->id;
    face.vbtable[0] = -4;
    face.vbtable[1] = int32_t(P(self) - (P(&face) + 4));
    ++self->refs;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = &face;
    return 1;
}

uint32_t PointAtFn(Obj *self, uint32_t *a)
{
    float t, v[3];
    std::memcpy(&t, &a[1], 4);
    std::memcpy(v, self->value, 12);
    const float out[3] = {v[0] + t, v[1] + 2.0f * t, v[2]};
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), out, 12);
    return a[0];
}

uint32_t HasFloorFn(Obj *self, uint32_t *a)
{
    const auto *tile = reinterpret_cast<const int32_t *>(uintptr_t(a[0]));
    Ev(evFloor), Ev(uint32_t(tile[0])), Ev(uint32_t(tile[1])), Ev(uint32_t(tile[2]));
    Ev(a[1]), Ev(a[2]);
    return 0x5a5a5a00u | (self->value[0] >> (self->value[1]++ & 31) & 1);
}

uint32_t SystemService(Obj *self, uint32_t *a)
{
    if (!self->value[0]) return 0;
    ++F(fWorld).refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &F(fWorld);
    return 1;
}

// ---- stand-ins (both sides) -----------------------------------------------------------------------------------------

int32_t __cdecl StandTileValue(const int32_t *in)
{
    Ev(evTileValue), Ev(uint32_t(in[0])), Ev(uint32_t(in[1])), Ev(uint32_t(in[2]));
    return int32_t(gTileValues++ % 5);
}

uint32_t __cdecl StandIsTileSunken(const int32_t *tile)
{
    Ev(evCut), Ev(uint32_t(tile[0])), Ev(uint32_t(tile[1])), Ev(uint32_t(tile[2]));
    return 0x5a5a5a00u | (gCutBits >> (gCutCount++ & 31) & 1);
}

void *__cdecl FilledNew(size_t size)
{
    void *p = std::malloc(size ? size : 1);
    if (!p) std::abort();
    std::memset(p, 0xcd, size);
    return p;
}

void LogDelete(void *block) { Ev(evDelete), Ev(Norm(P(block))); }

// ---- the objects ----------------------------------------------------------------------------------------------------

template <class R, class... A> R Call(void *object, unsigned slot, A... a)
{
    using Fn = R(__thiscall *)(void *, A...);
    return reinterpret_cast<Fn>((*static_cast<void ***>(object))[slot])(object, a...);
}

uint32_t Word(const void *m, uint32_t off)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const uint8_t *>(m) + off, 4);
    return w;
}

bool IsFake(uint32_t p)
{
    for (unsigned i = 0; i < kFakes; ++i)
        if (p == P(&F(i))) return true;
    return false;
}

// A strategy's words: its vtable's kind, then the rest as data (the reference count and the masks).
void CaptureStrategy(Blob &o, const void *s, int side)
{
    const uint32_t kind = VtKind(Word(s, 0), side);
    o.push_back(kind);
    if (kind >= 5) return;
    for (uint32_t off = 4; off < kSizes[kind]; off += 4) o.push_back(Word(s, off));
}

// The manager: its vtable's kind, the count, the 18 members (normalised), and each real strategy it holds.
void CaptureManager(Blob &o, const uint8_t *m, int side)
{
    o.push_back(0xcafe);
    o.push_back(VtKind(Word(m, 0), side));
    o.push_back(Word(m, 4));
    for (uint32_t off = 8; off < kManagerSize; off += 4) o.push_back(Norm(Word(m, off)));
    for (uint32_t off = 8; off < kManagerSize; off += 4) {
        const uint32_t member = Word(m, off);
        if (member && !IsFake(member)) CaptureStrategy(o, reinterpret_cast<const void *>(uintptr_t(member)), side);
    }
    CaptureFakes(o);
}

void LogDeletes(Blob &o, shape::DeleteRecorder &deletes)
{
    o.push_back(evDelete);
    o.push_back(uint32_t(deletes.Count()));
    for (int d = 0; d < deletes.Count(); ++d) {
        o.push_back(Norm(P(deletes.At(d).block)));
        o.push_back(deletes.At(d).size);
    }
}

struct Fixture {
    Globals globals;
    shape::StandIn tileValue{0x7e2cc0u, &worldheights::NearestGroundLevel, &StandTileValue};
    shape::StandIn tileSunken{0x7e0470u, &worldheights::IsSunkenTile, &StandIsTileSunken};
    shape::CodePatch imageNew{0x824632u, reinterpret_cast<const void *>(&FilledNew)};
    shape::CodePatch ourNew{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                            reinterpret_cast<const void *>(&FilledNew)};
    shape::DeleteRecorder deletes;
    Fixture()
    {
        globals.Set(kFrameworkCell, &F(fFramework));
        globals.SetWord(kWorldCell, 0);
        gEv.reserve(1 << 18); // (the log never grows inside a delete window)
        deletes.Hook(&LogDelete);
        // Our five vtables, from objects of each class.
        const uint32_t zero = 0;
        nTSSG::cRayQueryNearerStrategy nearer(zero, zero, zero);
        nTSSG::cRayQueryWallOrRoofOrVisibleFloorStrategy wall(zero, zero, zero);
        nTSSG::cGroundOrHiddenFloorObjectQueryStrategy ground(zero, zero);
        nTSSG::cShadowViewerFilter filter;
        gOurVT[1] = *reinterpret_cast<void **>(&nearer);
        gOurVT[2] = *reinterpret_cast<void **>(&wall);
        gOurVT[3] = *reinterpret_cast<void **>(&ground);
        gOurVT[4] = *reinterpret_cast<void **>(&filter);
        for (void *&slot : gFaceVT) slot = nullptr;
        for (void *&slot : gOwnerVT) slot = nullptr;
        gFaceVT[120] = reinterpret_cast<void *>(&FaceOwner);
        gOwnerVT[138] = reinterpret_cast<void *>(&OwnerHidden);
    }
    ~Fixture() { deletes.Hook(nullptr); }
};

// The scene a seed draws: the nodes' parents, flags and line tests, the owners, the world.
struct Scene {
    uint32_t parents[kNodes], flags[kNodes], hits[kNodes], newT[kNodes], face[kNodes], always[kNodes];
    uint32_t hidden[3];
    uint32_t point[3];
    uint32_t floors, cut;
    unsigned world; // 0 the cell holds the world, 1 the framework hands it out, 2 none
    explicit Scene(uint32_t seed)
    {
        std::mt19937 g(seed * 31u + 7u);
        for (unsigned i = 0; i < kNodes; ++i) {
            parents[i] = i + 1 + g() % (kNodes + 1 - i); // a later node, or kNodes: none
            flags[i] = PickFlags(g, 25) | (g() % 4 ? 0x400u : 0u);
            hits[i] = g() % 4 == 0 ? 0xffffffffu : g();
            const float t = float(g() % 64) * 0.25f;
            std::memcpy(&newT[i], &t, 4);
            face[i] = g() % 3 ? g() % 5 : 0; // 0 none, 1-3 an owner, 4 a face without one
            always[i] = g() % 4 == 0;
        }
        for (uint32_t &h : hidden) h = g() % 2;
        for (uint32_t &p : point) {
            const float v = float(int32_t(g() % 400) - 50) * 0.5f;
            std::memcpy(&p, &v, 4);
        }
        floors = g() % 4 == 0 ? 0xffffffffu : g();
        cut = g() % 4 == 0 ? 0 : g();
        world = g() % 4 == 0 ? 2 : g() % 3 == 0 ? 1 : 0;
    }
};

// Every fake and the stand-ins' counters, as each side starts.
void World(const Scene &scene)
{
    ResetAll();
    gCutBits = scene.cut, gCutCount = 0, gTileValues = 0;
    for (unsigned i = 0; i < kNodes; ++i) {
        Obj &node = F(fNode0 + i);
        node.Set(0, "dp", 0, &NodeQueryInterface);
        node.Set(34, "", 0, &GetParentFn);
        node.Set(48, "d", 0, &TestFlagFn);
        node.Set(49, "", 0, &GetFlagsFn);
        node.Set(75, "pp", 0, &HitFn);
        node.Values("pdddddd");
        node.value[0] = scene.parents[i] < kNodes ? P(&F(fNode0 + scene.parents[i])) : 0;
        node.value[1] = scene.flags[i];
        node.value[2] = scene.hits[i];
        node.value[3] = scene.newT[i];
        node.value[4] = scene.face[i];
        node.value[5] = scene.always[i];
        std::memset(&gFaces[i], 0, sizeof(Face));
    }
    for (unsigned i = 0; i < 3; ++i) gOwners[i] = {gOwnerVT, 300 + i, scene.hidden[i]};
    F(fLinear).Set(33, "pd", 0, &PointAtFn);
    F(fLinear).Values("ddd");
    std::memcpy(F(fLinear).value, scene.point, 12);
    F(fWorld).Set(50, "xxx", 0, &HasFloorFn);
    F(fWorld).Values("dd");
    F(fWorld).value[0] = scene.floors;
    F(fFramework).Set(5, "ddp", 0, &SystemService);
    F(fFramework).Values("d");
    F(fFramework).value[0] = scene.world == 1;
    *GameAddress<uint32_t>(kWorldCell) = scene.world == 0 ? P(&F(fWorld)) : 0;
    AddRange(gFaces, sizeof(gFaces), 0x7b000000);
    AddRange(gOwners, sizeof(gOwners), 0x7c000000);
}

// The harness's mark for a step (the side and the step's operation), kept for the run.
const char *StepLabel(int side, uint32_t op)
{
    static char labels[2][32][24];
    char *label = labels[side][op];
    if (!*label) std::snprintf(label, sizeof(labels[0][0]), "%s step %u", side ? "ours" : "original", op);
    return label;
}

uint8_t *NewManager(difftest::Context &ctx, int side, bool factory)
{
    auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x2c0300);
    auto create = ctx.Original<void *(__cdecl *)()>(0x2c1010);
    if (factory) return static_cast<uint8_t *>(side ? static_cast<void *>(cQueryStrategyManager::Create()) : create());
    auto *m = static_cast<uint8_t *>(::operator new(kManagerSize));
    if (side) cQueryStrategyManagerAdapters::Construct(m, nullptr);
    else construct(m);
    return m;
}

// The manager's end: Release to zero (when it holds a count), or slot 21 with or without delete. Logs the result(s), the
// calls and deletes; frees the block after a non-deleting destructor.
void EndManager(Blob &o, shape::DeleteRecorder &deletes, uint8_t *m, uint32_t how)
{
    const bool release = how == 1 && Word(m, 4) >= 1;
    const uint32_t flags = how == 2 ? 0 : 1;
    gEv.clear();
    deletes.Begin();
    if (release) {
        for (int n = 0; n < 64; ++n) {
            const uint32_t r = Call<uint32_t>(m, 2);
            Ev(r);
            if (!r) break;
        }
    } else {
        Ev(Norm(P(Call<void *>(m, 21, flags))));
    }
    deletes.End();
    o.insert(o.end(), gEv.begin(), gEv.end());
    LogDeletes(o, deletes);
    CaptureFakes(o);
    deletes.Release();
    if (!release && !flags) ::operator delete(m);
}

} // namespace

// 0x2c1010 / 0x2c0300 and every slot of the manager, and the strategies' QI / AddRef / Release / destructors: up to 30
// random steps per case.
DIFF_TEST(sg_query_strategy_manager_lifecycle, 0x2c0300)
{
    Fixture fixture;
    static const uint32_t kIids[] = {1, 0x6988a371, 0x4988a36a, 0xca674e91, 0x8a67504e, 0};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        const Scene scene(seed);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            World(scene);
            F(fMember0).Set(0, "dp");
            F(fMember0 + 1).Set(0, "dp");
            std::mt19937 gen(seed * 7919u + 0x2c0300u);
            ctx.Mark(side ? "ours" : "original");
            uint8_t *m = NewManager(ctx, side, seed % 4 == 0);
            ctx.Mark(StepLabel(side, 30));
            if (side) gOurVT[0] = *reinterpret_cast<void **>(m);
            AddRange(m, kManagerSize, 0x7a000000);
            Blob &o = outcome[side];
            CaptureManager(o, m, side);
            const unsigned steps = 1 + gen() % 30;
            for (unsigned i = 0; i < steps; ++i) {
                const uint32_t op = gen() % 10;
                uint32_t result = 0x5e5e5e5e;
                gEv.clear();
                ctx.Mark(StepLabel(side, op));
                const uint32_t memberOff = 8 + 4 * (gen() % 18);
                const uint32_t member = Word(m, memberOff);
                void *strategy = member && !IsFake(member) ? reinterpret_cast<void *>(uintptr_t(member)) : nullptr;
                switch (op) {
                case 0:
                case 1: result = Norm(Call<uint32_t>(m, 3 + gen() % 18)); break;
                case 2: {
                    const uint32_t iid = kIids[gen() % 6];
                    const bool nullOut = gen() % 4 == 0;
                    uint32_t cell = 0x5e5e5e5e;
                    result = Call<bool>(m, 0, iid, nullOut ? nullptr : &cell) ? 1 : 0;
                    o.push_back(NormOut(cell));
                    break;
                }
                case 3: result = Call<uint32_t>(m, 1); break;
                case 4:
                    if (Word(m, 4) >= 2) result = Call<uint32_t>(m, 2); // (the last reference is the end's)
                    break;
                case 5: {
                    if (!strategy) break;
                    const uint32_t iid = kIids[gen() % 6];
                    const bool nullOut = gen() % 4 == 0;
                    uint32_t cell = 0x5e5e5e5e;
                    result = Call<bool>(strategy, 0, iid, nullOut ? nullptr : &cell) ? 1 : 0;
                    o.push_back(NormOut(cell));
                    break;
                }
                case 6:
                    if (strategy) result = Call<uint32_t>(strategy, 1);
                    break;
                case 7:
                    if (strategy && Word(strategy, 4) >= 2) result = Call<uint32_t>(strategy, 2);
                    break;
                default: {
                    // A member replaced: null, or a stand-in strategy the test counts in; the old one released (a real
                    // strategy through its own Release, deleting it at zero).
                    const unsigned which = gen() % 3;
                    Obj *fresh = which == 0 ? nullptr : &F(fMember0 + which - 1);
                    if (fresh) ++fresh->refs;
                    if (strategy) {
                        fixture.deletes.Begin();
                        result = Call<uint32_t>(strategy, 2);
                        fixture.deletes.End();
                        LogDeletes(o, fixture.deletes);
                        fixture.deletes.Release();
                    } else if (member) {
                        --reinterpret_cast<Obj *>(uintptr_t(member))->refs;
                    }
                    const uint32_t word = P(fresh);
                    std::memcpy(m + memberOff, &word, 4);
                    break;
                }
                }
                o.push_back(0x100 + op);
                o.push_back(result);
                o.insert(o.end(), gEv.begin(), gEv.end());
                CaptureManager(o, m, side);
            }
            ctx.Mark(StepLabel(side, 31));
            EndManager(o, fixture.deletes, m, seed % 5 == 4 ? 2 : seed % 5 == 1 || seed % 5 == 2 ? 1 : 0);
        }
        Same(ctx, outcome[0], outcome[1], "lifecycle", seed);
    }
}

// The strategies' Visit and the filter's Accept (0x2c0dc0, 0x2c0e20, 0x2c0c60, 0x2c12f0), on the manager's strategies and
// on strategies built alone with random masks (their constructors 0x2c0980, 0x2c09b0, 0x2c02b0, 0x2c09e0, their
// destructors through slot 4): up to 40 random queries per case.
DIFF_TEST(sg_query_strategy_manager_queries, 0x2c0dc0)
{
    Fixture fixture;
    using Ctor3 = void *(__thiscall *)(void *, const uint32_t *, const uint32_t *, const uint32_t *);
    auto nearerCtor = ctx.Original<Ctor3>(0x2c0980);
    auto wallCtor = ctx.Original<Ctor3>(0x2c09b0);
    auto groundCtor = ctx.Original<void *(__thiscall *)(void *, const uint32_t *, const uint32_t *)>(0x2c02b0);
    auto filterCtor = ctx.Original<void *(__thiscall *)(void *)>(0x2c09e0);
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        const Scene scene(seed);
        // The lone strategies' masks: [kind][exclude, required, any-of].
        uint32_t masks[3][3];
        {
            std::mt19937 g(seed * 131u + 3u);
            for (auto &k : masks) {
                k[0] = g() % 3 == 0 ? 0 : PickFlags(g, 8);
                k[1] = g() % 2 == 0 ? 0 : PickFlags(g, 6) | (g() % 2 ? 0x400u : 0u);
                k[2] = g() % 6 == 0 ? 0 : PickFlags(g, 35) | (g() % 2 ? 0x400u : 0u);
            }
        }
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            World(scene);
            std::mt19937 gen(seed * 7919u + 0x2c0dc0u);
            ctx.Mark(side ? "ours" : "original");
            uint8_t *m = NewManager(ctx, side, seed % 4 == 0);
            if (side) gOurVT[0] = *reinterpret_cast<void **>(m);
            AddRange(m, kManagerSize, 0x7a000000);
            // The lone strategies: nearer, wall-or-roof, ground-or-hidden, filter.
            void *lone[4];
            for (int k = 0; k < 4; ++k) lone[k] = ::operator new(kSizes[k + 1]);
            ctx.Mark(StepLabel(side, 29));
            if (side) {
                new (lone[0]) nTSSG::cRayQueryNearerStrategy(masks[0][0], masks[0][1], masks[0][2]);
                new (lone[1]) nTSSG::cRayQueryWallOrRoofOrVisibleFloorStrategy(masks[1][0], masks[1][1], masks[1][2]);
                new (lone[2]) nTSSG::cGroundOrHiddenFloorObjectQueryStrategy(masks[2][0], masks[2][1]);
                new (lone[3]) nTSSG::cShadowViewerFilter;
            } else {
                nearerCtor(lone[0], &masks[0][0], &masks[0][1], &masks[0][2]);
                wallCtor(lone[1], &masks[1][0], &masks[1][1], &masks[1][2]);
                groundCtor(lone[2], &masks[2][0], &masks[2][1]);
                filterCtor(lone[3]);
            }
            for (int k = 0; k < 4; ++k) AddRange(lone[k], kSizes[k + 1], 0x7d000000 + (k << 16));
            Blob &o = outcome[side];
            for (void *s : lone) CaptureStrategy(o, s, side);
            CaptureManager(o, m, side);
            const unsigned steps = 1 + gen() % 40;
            for (unsigned i = 0; i < steps; ++i) {
                // The strategy: a getter's (slots 3-20) or a lone one.
                const uint32_t pick = gen() % 22;
                gEv.clear();
                ctx.Mark(StepLabel(side, pick));
                void *strategy;
                bool filter;
                if (pick < 18) {
                    strategy = Call<void *>(m, 3 + pick);
                    filter = pick == 17;
                } else {
                    strategy = lone[pick - 18];
                    filter = pick == 21;
                }
                Obj *node = &F(fNode0 + gen() % kNodes);
                uint32_t result;
                if (filter) {
                    result = Call<bool>(strategy, 3, static_cast<void *>(node), static_cast<void *>(&F(fViewer))) ? 1 : 0;
                } else {
                    float t = float(gen() % 80) * 0.25f;
                    uint32_t cell = 0x5e5e5e5e;
                    result = Call<bool>(strategy, 3, static_cast<void *>(&cell), &t, static_cast<void *>(node),
                                        static_cast<void *>(&F(fLinear)))
                                 ? 1
                                 : 0;
                    uint32_t bits;
                    std::memcpy(&bits, &t, 4);
                    o.push_back(NormOut(cell));
                    o.push_back(bits);
                }
                o.push_back(0x100 + pick);
                o.push_back(result);
                o.insert(o.end(), gEv.begin(), gEv.end());
                o.push_back(Norm(*GameAddress<uint32_t>(kWorldCell)));
                CaptureFakes(o);
            }
            for (void *s : lone) CaptureStrategy(o, s, side);
            CaptureManager(o, m, side);
            // The lone strategies' destructors (slot 4), with delete or not; then the manager's end.
            ctx.Mark(StepLabel(side, 31));
            for (int k = 0; k < 4; ++k) {
                const uint32_t flags = (seed >> k) % 3 == 0 ? 0 : 1;
                gEv.clear();
                fixture.deletes.Begin();
                Ev(Norm(P(Call<void *>(lone[k], 4, flags))));
                fixture.deletes.End();
                o.insert(o.end(), gEv.begin(), gEv.end());
                LogDeletes(o, fixture.deletes);
                fixture.deletes.Release();
                if (!flags) ::operator delete(lone[k]);
            }
            EndManager(o, fixture.deletes, m, seed % 3);
        }
        Same(ctx, outcome[0], outcome[1], "queries", seed);
    }
}
