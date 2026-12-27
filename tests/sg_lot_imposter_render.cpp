// Differential tests for row LT2b2e of the lot imposter manager (lane 261112b, scenegraph; src/sg/cLotImposterManager.h):
// the generated shape's materials (0x3672e0, AssignMaterials).
//
// The manager is a junk-filled block (0xc5) with the members the body reads set by hand: the world (+0x18, slot 36 the
// current roofs fake of two), m03c[0] (a node fake: slot 34 logs), m03c[1] (one of two shape fakes: slot 41 logs its
// arguments, slot 34 logs both texts and the live heap blocks), m080 (a string with a test vtable whose every slot aborts)
// and mAtlases (+0x154 / +0x158 over a static buffer of 32-byte elements). The roofs fakes answer slot 21 with their own
// count, slot 28 with eight unique ids pushed into the caller's vector (its words logged first) and slot 25 with one of
// four roof records (+0x20 the kind, +0x2c the greenhouse kind). 0x7e1d90 (the kind test, ours now: a stand-in on both sides), 0x400fb0 (the greenhouse
// material name; texts up to 26 characters) and 0xb52b20 (the slice creator's materials) are patched on both sides: each
// logs its arguments and the live blocks; the kind test answers a scripted word whose low byte decides. Every fake and
// stand-in ticks a counter; at three scripted ticks a mutation changes what the body may re-read: m03c[0] or m03c[1]
// swapped, m080's text rewritten in place, mAtlases' end moved, the world's current roofs fake switched, a roofs fake's
// count changed (0-8), a roof's kind changed. Compared per seed: the ordered log, the manager's bytes (but the string),
// m080's text, the fakes' counts and words, the heap blocks left.
#include "sg/RoofFaces.h"
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "hook/hooks.h"
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"
#include "sg/cImposterSliceRecord.h"
#include "sg/cLotImposterManager.h"
#include "sg/cLotImposterRaster.h"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace lotimprender_test {

using namespace svcfx;
using nTSSG::cLotImposterManager;
using Mgr = cLotImposterManager;
using IdVector = std::vector<uint32_t, GZServiceAllocator<uint32_t>>;

enum : unsigned { fWorld = 0, fRoofsA, fRoofsB, fNode, fNode2, fShape, fShape2 };

const char *const kNames[] = {"", "Lot!", "N001_Lot7_", "0123456789abcdef_"};
const char *const kGreen[] = {"", "g", "greenhouse_preview_green", "greenhouse_preview_metal__"};
const int32_t kKinds[] = {15, 0, 14, 0x10f, -15};
const uint32_t kAnswers[] = {0, 1, 0x100, 0xffffff01};

uint32_t W(const void *o, uint32_t off)
{
    uint32_t v;
    std::memcpy(&v, static_cast<const uint8_t *>(o) + off, 4);
    return v;
}
void PutW(void *o, uint32_t off, uint32_t v) { std::memcpy(static_cast<uint8_t *>(o) + off, &v, 4); }

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct Mutation {
    unsigned kind; // 0 none, 1 m03c[1] swapped, 2 m080 rewritten, 3 atlases end, 4 current roofs switched,
                   // 5 a roofs fake's count, 6 a roof's kind, 7 m03c[0] swapped
    uint32_t at;
    uint32_t a, b;
};
struct Script {
    unsigned name;
    unsigned atlases;              // 0-8
    uint32_t countA, countB;       // the roofs fakes' slot 21 (0-8)
    bool startB;                   // the world's first roofs fake is B
    int32_t kind[4], green[4];     // the roof records
    uint32_t answer[4];            // the kind test's answer per record
    Mutation mut[3];
};
Script gS;
uint8_t *gMgr;
uint32_t gTick;
difftest::AllocationCounter *gCounter;
alignas(16) uint8_t gAtlases[8 * 32];
struct Roof {
    uint8_t bytes[0x30];
};
Roof gRoofData[4];
const void *gStringVT;
int gSide;
struct Coverage {
    int mutated, atlases, roofs, green, plain, refetch;
} gCov;

void Blocks()
{
    if (gCounter) Ev(0xb10c), Ev(uint32_t(gCounter->Blocks()));
}
void LogText(const char *text)
{
    const uint32_t size = uint32_t(std::strlen(text));
    Ev(size);
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < size; ++i) h = (h ^ uint8_t(text[i])) * 16777619u;
    Ev(h);
}

void SetRoof(unsigned r)
{
    std::memset(gRoofData[r].bytes, 0xa0 + r, sizeof(gRoofData[r].bytes));
    PutW(gRoofData[r].bytes, 0x20, uint32_t(gS.kind[r]));
    PutW(gRoofData[r].bytes, 0x2c, uint32_t(gS.green[r]));
}

void Mutate(const Mutation &m)
{
    if (gSide) ++gCov.mutated;
    Ev(0x3070), Ev(m.kind);
    switch (m.kind) {
    case 1: PutW(gMgr, 0x40, P(&F(m.a % 2 ? fShape2 : fShape))); break;
    case 2: {
        std::string &text = reinterpret_cast<cRZString *>(gMgr + 0x80)->mString;
        for (size_t i = 0; i < text.size(); ++i) text[i] = char('A' + (i + m.a) % 26);
        break;
    }
    case 3: PutW(gMgr, 0x158, P(gAtlases + 32 * (m.a % 7))); break;
    case 4: F(fWorld).value[0] = P(&F(m.a % 2 ? fRoofsB : fRoofsA)); break;
    case 5: F(m.a % 2 ? fRoofsB : fRoofsA).value[0] = m.b % 9; break;
    case 6: {
        const unsigned r = m.a % 4;
        gS.kind[r] = kKinds[m.b % 5];
        PutW(gRoofData[r].bytes, 0x20, uint32_t(gS.kind[r]));
        break;
    }
    case 7: PutW(gMgr, 0x3c, P(&F(m.a % 2 ? fNode2 : fNode))); break;
    default: break;
    }
}
void Tick()
{
    ++gTick;
    for (const Mutation &m : gS.mut)
        if (m.kind && m.at == gTick) Mutate(m);
}

// ---- the fakes' slots ----

uint32_t TickOnly(Obj *, uint32_t *)
{
    Tick();
    return 0x7a7a;
}
uint32_t CurrentRoofs(Obj *self, uint32_t *)
{
    Tick();
    return self->value[0];
}
uint32_t RoofCount(Obj *self, uint32_t *)
{
    Tick();
    if (gSide && self != &F(fRoofsA) && self->value[0]) ++gCov.refetch;
    return self->value[0];
}
uint32_t RoofIds(Obj *self, uint32_t *args)
{
    Tick();
    auto *ids = reinterpret_cast<IdVector *>(uintptr_t(args[0]));
    const auto *words = reinterpret_cast<const uint32_t *>(ids);
    Ev(Norm(args[0])), Ev(words[0]), Ev(words[1]), Ev(words[2]);
    for (uint32_t i = 0; i < 8; ++i) ids->push_back(0x1d00u + 0x10u * self->id + i * 3);
    Blocks();
    return 0x28;
}
uint32_t RoofAt(Obj *, uint32_t *args)
{
    Tick();
    return P(&gRoofData[(args[0] / 3) % 4]);
}
uint32_t SetGeometry(Obj *, uint32_t *)
{
    Tick();
    return 0x41;
}
uint32_t SetMaterial(Obj *, uint32_t *args)
{
    Tick();
    Ev(0x5e7a);
    if (gSide && reinterpret_cast<const char *>(uintptr_t(args[1]))[0] == 'w') ++gCov.atlases;
    LogText(reinterpret_cast<const char *>(uintptr_t(args[0])));
    LogText(reinterpret_cast<const char *>(uintptr_t(args[1])));
    Blocks();
    return 0x34;
}

// ---- the patched callees ----

uint32_t __cdecl StandKind(int32_t kind)
{
    Tick();
    Ev(0x7e1d), Ev(uint32_t(kind));
    Blocks();
    for (unsigned r = 0; r < 4; ++r)
        if (gS.kind[r] == kind) {
            if (gSide) ++((gS.answer[r] & 0xff) ? gCov.green : gCov.plain);
            return gS.answer[r];
        }
    return 0x7700;
}
const char *__cdecl StandGreen(int32_t kind)
{
    Tick();
    Ev(0x400f), Ev(uint32_t(kind));
    Blocks();
    return kGreen[uint32_t(kind) % 4];
}
void __fastcall StandSliceMaterials(void *self, void *, void *shape)
{
    Tick();
    Ev(0xb52b), Ev(P(self) - P(gMgr)), Ev(Norm(P(shape)));
    Blocks();
}

void BeginSide()
{
    ResetAll();
    gTick = 0;
    F(fWorld).Set(36, "", 0, &CurrentRoofs);
    F(fWorld).value[0] = P(&F(gS.startB ? fRoofsB : fRoofsA));
    F(fWorld).Values("p");
    for (unsigned f : {fRoofsA, fRoofsB}) {
        F(f).Set(21, "", 0, &RoofCount);
        F(f).Set(28, "x", 0, &RoofIds);
        F(f).Set(25, "d", 0, &RoofAt);
        F(f).Values("d");
    }
    F(fRoofsA).value[0] = gS.countA, F(fRoofsB).value[0] = gS.countB;
    for (unsigned f : {fNode, fNode2}) F(f).Set(34, "", 0, &TickOnly);
    for (unsigned f : {fShape, fShape2}) {
        F(f).Set(41, "pd", 0, &SetGeometry);
        F(f).Set(34, "xx", 0, &SetMaterial);
    }
    for (unsigned r = 0; r < 4; ++r) SetRoof(r);
}

// m080's test vtable: no slot is expected.
void *gNameVT[34];
void __fastcall NameBadSlot(void *, void *)
{
    std::fprintf(stderr, "render test: an unexpected string slot\n");
    std::abort();
}

uint8_t *BuildManager()
{
    auto *o = static_cast<uint8_t *>(::operator new(Mgr::kSize));
    std::memset(o, 0xc5, Mgr::kSize);
    auto *name = reinterpret_cast<cRZString *>(o + 0x80);
    name->mVTable = gNameVT;
    std::construct_at(&name->mString, kNames[gS.name]);
    name->mRefCount = 3;
    PutW(o, 0x18, P(&F(fWorld)));
    PutW(o, 0x3c, P(&F(fNode)));
    PutW(o, 0x40, P(&F(fShape)));
    PutW(o, 0x154, P(gAtlases)), PutW(o, 0x158, P(gAtlases + 32 * gS.atlases)), PutW(o, 0x15c, P(gAtlases + 32 * 8));
    return o;
}
void FreeManager(uint8_t *o)
{
    std::destroy_at(&reinterpret_cast<cRZString *>(o + 0x80)->mString);
    ::operator delete(o);
}
void CaptureManager(Blob &b, const uint8_t *o)
{
    for (uint32_t off = 0; off < Mgr::kSize; off += 4)
        if (off < 0x80 || off >= 0xa0) b.push_back(W(o, off));
    const auto *name = reinterpret_cast<const cRZString *>(o + 0x80);
    b.push_back(name->mVTable == gNameVT), b.push_back(name->mRefCount);
    b.push_back(uint32_t(name->mString.size()));
    for (char c : name->mString) b.push_back(uint8_t(c));
}

Script Draw(uint32_t seed, uint32_t salt)
{
    std::mt19937 gen(seed * 2246822519u + salt);
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    Script s{};
    s.name = draw(4);
    s.atlases = draw(4) ? draw(9) : 0;
    s.countA = draw(4) ? draw(9) : 0, s.countB = draw(9);
    s.startB = draw(4) == 0;
    for (unsigned r = 0; r < 4; ++r) {
        s.kind[r] = kKinds[draw(5)];
        s.green[r] = int32_t(draw(3) ? draw(4) : gen());
        s.answer[r] = s.kind[r] == 15 ? kAnswers[1 + draw(3)] : kAnswers[draw(4)];
    }
    for (Mutation &m : s.mut) {
        m.kind = draw(3) ? 1 + draw(7) : 0;
        m.at = 1 + draw(40);
        m.a = gen(), m.b = gen();
    }
    return s;
}

template <class Call> void RunSide(Blob &b, long long &blocks, Call &&call)
{
    BeginSide();
    uint8_t *o;
    {
        difftest::NotCounted bookkeeping;
        o = BuildManager();
        gMgr = o;
    }
    {
        difftest::AllocationCounter counter;
        gCounter = &counter;
        call(o);
        gCounter = nullptr;
        difftest::NotCounted bookkeeping;
        b = gEv;
        b.push_back(0xeeee), b.push_back(gTick);
        CaptureManager(b, o);
        CaptureFakes(b);
        for (const Roof &r : gRoofData) b.push_back(W(r.bytes, 0x20));
        blocks = counter.Blocks();
    }
    difftest::NotCounted bookkeeping;
    FreeManager(o);
}

struct Common {
    AllocatorScope allocator;
    Globals globals;
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    Common(difftest::Context &ctx)
    {
        gStringVT = ctx.image.At(0xd9b470);
        for (void *&s : gNameVT) s = reinterpret_cast<void *>(&NameBadSlot);
        gCov = {};
    }
};

} // namespace lotimprender_test

DIFF_TEST(LotImposterRender_Materials, 0x3672e0)
{
    using namespace lotimprender_test;
    Common common(ctx);
    shape::StandIn kind{0x7e1d90, &nTSSG::RoofKindIsGreenhouse, &StandKind};
    shape::StandIn green{0x400fb0, &nTSSG::GreenhousePreviewMaterialName, &StandGreen};
    shape::StandIn slices{0xb52b20, &::cTSSliceImposterCreator::AssignMaterials, &StandSliceMaterials};
    using Fn = void(__thiscall *)(void *);
    const Fn orig = ctx.Original<Fn>(0x3672e0), ours = reinterpret_cast<Fn>(MemberAddress<&Mgr::AssignMaterials>());
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        const Script script = Draw(seed, 0x3672e0);
        Blob outcome[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            gS = script, gSide = side;
            RunSide(outcome[side], blocks[side], [&](uint8_t *o) { (side ? ours : orig)(o); });
        }
        Same(ctx, outcome[0], outcome[1], "materials", seed);
        if (blocks[0] != blocks[1]) ctx.Fail("seed %u: heap blocks left %lld vs %lld", seed, blocks[0], blocks[1]);
        if (ctx.failures.size() >= 6) return;
    }
    if (gCov.mutated < 1500 || gCov.atlases < 1000 || gCov.green < 1000 || gCov.plain < 1000 || gCov.refetch < 300)
        ctx.Fail("coverage: mutated %d, atlases %d, green %d, plain %d, refetch %d", gCov.mutated, gCov.atlases,
                 gCov.green, gCov.plain, gCov.refetch);
}

// ---- 0x367c20 (RenderTextures) ----
//
// The manager is a static block filled with 0xc5 and the members the body reads set: the world (+0x18: slot 36 the roofs
// fake, whose slot 21 is the count; slots 83 / 84 the extent), m03c[4..7] (image fakes or null), m05c (a vector over a
// block made here, of image fakes or nulls, its size and capacity drawn), m0a0..m0ac, the slice creator's level size
// (+0xd4) and level count (+0x110), m140 (a static array of up to eight slice records: atlas -1..3, level, rectangle,
// edges, angle, columns), m150, mAtlases (+0x154 / +0x158 over a static buffer of 32-byte elements: only their count is
// read), m160 (four floats), m170[1], m188 and m198[2]. The texture manager global (0x10f8f94) is a fake (slot 25 Has,
// 17 FindOrLoad, 18 / 19 the id counted, 23 the texture, whose slot 0 hands out the render target fake: slot 6 ready,
// 8 the surface fake with slots 17 / 18 its size, 13 the clear). 0x20defb (the scene graph system) answers a system fake:
// slot 33 its scene manager (slot 17 the scene: 45 / 46 the viewer added and removed), slot 75 the copy (both rectangles,
// the surface's count and its implementation's bits, pitch, size and format logged). The director framework's slot 3
// makes the viewer (a static object with its own 140-slot table: every slot the body uses logs its arguments, the
// pointed records of 64 / 65 / 91, the name of 77, and 104 / 110 write scripted words; any other slot aborts) or the next
// of eight image fakes (slot 6 Init, 9 its data inside the fake, 27 its height, 28 its pitch, 33 the pixel format fake,
// whose slot 0 answers no DXT face). The floor colour (0x10d9ca4) and the two directions (0x100830c, 0x1008318) are drawn
// per seed. Patched on both sides (our replacements and the image's): FadeBorder, PaintFrame, ScaleImage and
// CopySliceBorders, 0x20defb, 0xb517a0 (the slice creator's PrepareLevels, ours since lane 261129n), 0xb52e30 (the
// texture image load, scripted) and 0xb517c0 (a level rendered: an image fake; both ours since lane 261130f). Every call ticks a counter; at
// four scripted ticks a mutation changes a member the body may read again (sizes, m150, m188, an m03c image, the atlas
// count shrunk, a record, the level count, m160, m170[1], m198[2], the viewer's target size, the roof count, the
// extent). The sizes include ones that pin integer and float operation order (m0a8 not a multiple of 64, odd target
// sizes, m0a0 and the roof count with the top bit set); the fade stand-in may swap the canvas m03c[5]; some slice
// records and m160 shifts are NaN with distinct payloads (a sum of two NaNs keeps its first operand's). Compared per
// seed: the ordered log, the manager's words (m05c as its block's identity, size, capacity and
// elements), the records, the fakes' counts and words, the viewer's count, the heap blocks left.
namespace lotimptex_test {

using namespace svcfx;
using lotimprender_test::PutW;
using lotimprender_test::W;
using Mgr = nTSSG::cLotImposterManager;
using Record = nTSSG::cImposterSliceRecord;

enum : unsigned {
    fWorld = 0, fRoofs, fTexMgr, fTexture, fTarget, fSurface, fSystem, fSceneMgr, fScene, fFramework, fFormat, fImg0,
};
constexpr unsigned kImages = 8;
constexpr uint32_t kTextureManagerCell = 0x10f8f94;
constexpr uint32_t kColourCell = 0x10d9ca4, kFromCell = 0x100830c, kUpCell = 0x1008318;

struct Mutation {
    unsigned kind; // 0 none; see Mutate
    uint32_t at;
    uint32_t a, b;
};
struct Script {
    uint32_t has, ready;              // the texture manager's Has, the target's ready (low byte decides)
    uint32_t texId;
    bool texNull, targetNull;
    uint32_t surfW, surfH;            // the target surface's size
    uint32_t m0a0, m0a4, m0a8, m0ac;
    int32_t viewW, viewH;             // the viewer's target size (slot 110)
    uint32_t clear[7];                // what slot 104 writes
    uint32_t m150, m160[4], m188;
    uint8_t m170, m198;
    bool fadeBump;                    // each fade stand-in raises m188
    bool fadeSwap;                    // each fade stand-in swaps the canvas m03c[5] (null <-> an image fake)
    int swapTo;
    bool createBump;                  // each image made changes m0a4, m0a8 and m0ac
    int images[4];                   // m03c[4..7]: an image fake or -1
    unsigned vecSize, vecCap;
    int vec[8];                       // m05c's elements
    unsigned atlases;                 // 0-6
    unsigned records;                 // 0-8
    Record rec[8];
    uint32_t levels;                  // the slice creator's level count
    uint32_t loads;                   // 0xb52e30's answer (low byte)
    uint32_t roofs;                   // the roof count
    int32_t maxX, maxY;
    uint32_t height[kImages], pitch[kImages];
    unsigned firstImage;
    float colour[4], from[3], up[3];
    Mutation mut[4];
};
Script gS;
alignas(16) uint8_t gMgr[Mgr::kSize];
alignas(16) uint8_t gAtlases[6 * 32];
alignas(16) Record gRecords[8];
void *gVecBlock;
uint32_t gTick;
unsigned gNextImage;
int gSide;
bool gInWalls;
struct Coverage {
    int mutated, early, walls, border, fades, frames, loadFail, roofs, levels, created, grown, shrunk;
    int swaps, oddTiles, bigSource, nanSlices, topRoofs;
} gCov;

void Count(int &c)
{
    if (gSide) ++c;
}
void LogText(const char *text)
{
    const uint32_t size = uint32_t(std::strlen(text));
    Ev(size);
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < size; ++i) h = (h ^ uint8_t(text[i])) * 16777619u;
    Ev(h);
}
void LogWords(uint32_t at, unsigned n)
{
    const auto *w = reinterpret_cast<const uint32_t *>(uintptr_t(at));
    for (unsigned i = 0; i < n; ++i) Ev(w[i]);
}
uint32_t Bits(float f)
{
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}
uint32_t ImageFake(int i) { return i < 0 ? 0 : P(&F(fImg0 + unsigned(i) % kImages)); }

void Mutate(const Mutation &m)
{
    Count(gCov.mutated);
    Ev(0x3070), Ev(m.kind);
    static const uint32_t kSources[] = {64, 128, 256, 512};
    static const uint32_t kAtlasSizes[] = {16, 32, 64, 128, 256};
    static const float kShifts[] = {0.0f, 0.5f, -0.5f, 1.0f, 2.25f};
    switch (m.kind) {
    case 1: PutW(gMgr, 0xa0, kSources[m.a % 4]); break;
    case 2: PutW(gMgr, 0xa4, kAtlasSizes[m.a % 5]); break;
    case 3: PutW(gMgr, 0xa8, kSources[m.a % 3]); break;
    case 4: PutW(gMgr, 0x188, uint32_t(int32_t(m.a % 5) - 1)); break;
    case 5: PutW(gMgr, 0x150, m.a % 3); break;
    case 6: PutW(gMgr, 0x4c + 4 * (m.a % 4), m.b % 3 ? ImageFake(int(m.b % 8)) : 0); break;
    case 7: { // the atlas count shrunk (m05c was sized to it)
        const uint32_t begin = W(gMgr, 0x154), end = W(gMgr, 0x158);
        const uint32_t to = begin + 32 * (m.a % 7);
        if (to < end) PutW(gMgr, 0x158, to);
        break;
    }
    case 8: {
        Record &r = gRecords[m.a % 8];
        if (m.b % 3 == 0) r.mTexture = int32_t(m.b % 5) - 1;
        else if (m.b % 3 == 1) r.mLevel = m.b & 8 ? -1 : 1;
        else r.mU0 += 0.0625f;
        break;
    }
    case 9: PutW(gMgr, 0x110, m.a % 4); break;
    case 10: PutW(gMgr, 0x160 + 4 * (m.a % 4), Bits(kShifts[m.b % 5])); break;
    case 11: gMgr[0x171] ^= 1; break;
    case 12: gMgr[0x19a] ^= 1; break;
    case 13: gS.viewW = int32_t(256u << (m.a % 3)), gS.viewH = int32_t(256u << (m.b % 3)); break;
    case 14: F(fRoofs).value[0] = m.a % 3; break;
    case 15: F(fWorld).value[1] = m.a % 9, F(fWorld).value[2] = m.b % 9; break;
    default: break;
    }
}
void Tick()
{
    ++gTick;
    for (const Mutation &m : gS.mut)
        if (m.kind && m.at == gTick) Mutate(m);
}

// ---- the viewer ----

struct Viewer {
    void **vt;
    int32_t refs;
} gViewer;
void *gViewerVT[140];

uint32_t ViewerCall(unsigned slot, const uint32_t *a)
{
    Tick();
    Ev(0x71e3), Ev(slot);
    switch (slot) {
    case 1: return uint32_t(++gViewer.refs);
    case 2: return uint32_t(--gViewer.refs);
    case 64: {
        Ev(Norm(a[0])), LogWords(a[0], 3);
        const auto *w = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
        if ((w[0] & 0x7fffffffu) > 0x7f800000u) Count(gCov.nanSlices);
        return 0;
    }
    case 65: Ev(Norm(a[0])), LogWords(a[0], 4); return 0;
    case 77: {
        const char *name = reinterpret_cast<const char *>(uintptr_t(a[0]));
        LogText(name);
        gInWalls = std::strcmp(name, "WallImposter") == 0 ? true : gInWalls;
        return 0;
    }
    case 80: Ev(a[0]), gInWalls = false; return 0;
    case 94:
    case 97:
    case 124: Ev(a[0]); return 0;
    case 91: Ev(Norm(a[0])), LogWords(a[0], 7); return 0;
    case 104: Ev(Norm(a[0])), std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gS.clear, sizeof(gS.clear)); return 0;
    case 110: {
        Ev(Norm(a[0]));
        auto *out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
        out[0] = uint32_t(gS.viewW), out[1] = uint32_t(gS.viewH), out[2] = Bits(0.75f);
        return a[0];
    }
    case 123:
        if (gInWalls) Count(gCov.walls);
        return 0;
    case 128: for (unsigned i = 0; i < 5; ++i) Ev(a[i]); return 0;
    case 130:
    case 131: Ev(a[0]), Ev(a[1]); return 0;
    case 136:
        for (unsigned i = 0; i < 7; ++i) Ev(a[i]);
        if (a[5] == Bits(4.5f) && a[1] != 0) Count(gCov.border);
        return 0;
    default:
        std::fprintf(stderr, "render textures test: unexpected viewer slot %u\n", slot);
        std::abort();
    }
}
constexpr unsigned ViewerArity(unsigned slot)
{
    switch (slot) {
    case 1:
    case 2:
    case 123: return 0;
    case 128: return 5;
    case 130:
    case 131: return 2;
    case 136: return 7;
    default: return 1;
    }
}
template <size_t> using Word = uint32_t;
template <unsigned Slot, class Seq> struct ViewerGen;
template <unsigned Slot, size_t... I> struct ViewerGen<Slot, std::index_sequence<I...>> {
    static uint32_t __fastcall Fn(Viewer *, void *, Word<I>... a)
    {
        const uint32_t args[] = {a..., 0u};
        return ViewerCall(Slot, args);
    }
};
template <size_t... S> void FillViewer(std::index_sequence<S...>)
{
    ((gViewerVT[S] = reinterpret_cast<void *>(
          &ViewerGen<unsigned(S), std::make_index_sequence<ViewerArity(unsigned(S))>>::Fn)),
     ...);
}

// ---- the fakes' slots ----

uint32_t Has(Obj *, uint32_t *args)
{
    Tick();
    LogText(reinterpret_cast<const char *>(uintptr_t(args[0])));
    if (!(gS.has & 0xff)) Count(gCov.early);
    return gS.has;
}
uint32_t FindOrLoad(Obj *, uint32_t *args)
{
    Tick();
    LogText(reinterpret_cast<const char *>(uintptr_t(args[0])));
    return gS.texId;
}
uint32_t TickReturn(Obj *self, uint32_t *)
{
    Tick();
    return self->value[7];
}
uint32_t TextureQuery(Obj *, uint32_t *args)
{
    Tick();
    Ev(args[0]), Ev(Norm(args[1]));
    if (gS.targetNull) {
        *reinterpret_cast<uint32_t *>(uintptr_t(args[1])) = 0;
        return 0;
    }
    ++F(fTarget).refs;
    *reinterpret_cast<uint32_t *>(uintptr_t(args[1])) = P(&F(fTarget));
    return 1;
}
uint32_t TargetClear(Obj *, uint32_t *args)
{
    Tick();
    Ev(Norm(args[1])), LogWords(args[1], 4);
    return 0;
}
uint32_t CopySurface(Obj *, uint32_t *args)
{
    Tick();
    LogWords(args[0], 4), LogWords(args[2], 4);
    if (reinterpret_cast<const int32_t *>(uintptr_t(args[0]))[2] < 0) Count(gCov.bigSource);
    const uint32_t surface = args[1];
    Ev(Norm(surface)), Ev(W(reinterpret_cast<void *>(uintptr_t(surface)), 4));
    const auto *impl = reinterpret_cast<const uint8_t *>(uintptr_t(W(reinterpret_cast<void *>(uintptr_t(surface)), 8)));
    Ev(Norm(W(impl, 0x14))), Ev(W(impl, 0x18)), Ev(W(impl, 0x1c)), Ev(W(impl, 0x20)), Ev(Norm(W(impl, 0x28)));
    return 0;
}
uint32_t Create(Obj *, uint32_t *args)
{
    Tick();
    Ev(args[0]), Ev(args[1]), Ev(Norm(args[2]));
    auto *out = reinterpret_cast<uint32_t *>(uintptr_t(args[2]));
    if (args[0] == 0xdca76dbbu) {
        *out = P(&gViewer);
    } else {
        Count(gCov.created);
        *out = ImageFake(int(gNextImage++));
        if (gS.createBump) { // pins the size and format read after the create
            PutW(gMgr, 0xa4, W(gMgr, 0xa4) == 64 ? 128 : 64), PutW(gMgr, 0xa8, W(gMgr, 0xa8) == 128 ? 256 : 128);
            PutW(gMgr, 0xac, W(gMgr, 0xac) + 1);
        }
    }
    return 1;
}
uint32_t ImageData(Obj *self, uint32_t *)
{
    Tick();
    return P(&self->value[4]);
}
uint32_t ImageFormat(Obj *, uint32_t *)
{
    Tick();
    return P(&F(fFormat));
}

// ---- the patched callees ----

void *__cdecl StandSystem()
{
    Tick();
    Ev(0x20de);
    return &F(fSystem);
}
bool __cdecl StandLoad(const char *name, void *image, uint32_t level)
{
    Tick();
    Ev(0xb52e), Ev(Norm(P(image))), Ev(level);
    LogText(name);
    if (!(gS.loads & 0xff)) Count(gCov.loadFail);
    return (gS.loads & 0xff) != 0;
}
void __fastcall StandPrepare(void *self, void *)
{
    Tick();
    Ev(0xb517), Ev(P(self) - P(gMgr)), Ev(W(gMgr, 0xd4));
}
void *__fastcall StandRenderLevel(void *self, void *, uint32_t index, void *camera, uint32_t height)
{
    Tick();
    Count(gCov.levels);
    Ev(0xb518), Ev(P(self) - P(gMgr)), Ev(index), Ev(Norm(P(camera))), Ev(height);
    return reinterpret_cast<void *>(uintptr_t(ImageFake(int(index * 3 + 1))));
}
void __cdecl StandFade(int32_t rings, void *image, int32_t width, int32_t height)
{
    Tick();
    Count(gCov.fades);
    if (W(gMgr, 0xa8) % 64) Count(gCov.oddTiles);
    Ev(0x3634), Ev(uint32_t(rings)), Ev(Norm(P(image))), Ev(uint32_t(width)), Ev(uint32_t(height));
    if (gS.fadeBump) PutW(gMgr, 0x188, W(gMgr, 0x188) + 1); // pins m188 read again at each fade
    if (gS.fadeSwap) { // pins the canvas read after the ground's fade
        Count(gCov.swaps);
        PutW(gMgr, 0x50, W(gMgr, 0x50) ? 0 : ImageFake(gS.swapTo));
    }
}
void __cdecl StandFrame(void *image, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t thickness,
                        const float *colour, uint32_t wrap)
{
    Tick();
    Count(gCov.frames);
    Ev(0x3636), Ev(Norm(P(image))), Ev(uint32_t(x0)), Ev(uint32_t(y0)), Ev(uint32_t(x1)), Ev(uint32_t(y1));
    Ev(uint32_t(thickness)), Ev(Norm(P(colour))), LogWords(P(colour), 4), Ev(wrap & 0xff);
}
void __cdecl StandScale(void *image, int32_t which)
{
    Tick();
    Ev(0x36c6), Ev(Norm(P(image))), Ev(uint32_t(which));
}
void __fastcall StandBorders(void *self, void *, int32_t index)
{
    Tick();
    Ev(0x366f), Ev(P(self) - P(gMgr)), Ev(uint32_t(index));
}

void BeginSide()
{
    ResetAll();
    gTick = 0, gNextImage = gS.firstImage, gInWalls = false;
    gViewer.vt = gViewerVT, gViewer.refs = 1;
    F(fWorld).Set(36, "", P(&F(fRoofs)));
    F(fWorld).Set(83, "", 0, [](Obj *self, uint32_t *) { return Tick(), self->value[1]; });
    F(fWorld).Set(84, "", 0, [](Obj *self, uint32_t *) { return Tick(), self->value[2]; });
    F(fWorld).value[1] = uint32_t(gS.maxX), F(fWorld).value[2] = uint32_t(gS.maxY);
    F(fWorld).Values("-dd");
    F(fRoofs).Set(21, "", 0, [](Obj *self, uint32_t *) {
        Tick();
        if (self->value[0]) Count(gCov.roofs);
        if (self->value[0] >> 31) Count(gCov.topRoofs);
        return self->value[0];
    });
    F(fRoofs).value[0] = gS.roofs;
    F(fRoofs).Values("d");
    F(fTexMgr).Set(25, "x", 0, &Has);
    F(fTexMgr).Set(17, "x", 0, &FindOrLoad);
    F(fTexMgr).Set(18, "d", 0, &TickReturn);
    F(fTexMgr).Set(19, "d", 0, &TickReturn);
    F(fTexMgr).Set(23, "d", 0, &TickReturn);
    F(fTexMgr).value[7] = gS.texNull ? 0 : P(&F(fTexture));
    F(fTexMgr).Values("-------p");
    F(fTexture).Set(0, "dx", 0, &TextureQuery);
    F(fTarget).Set(6, "", 0, &TickReturn);
    F(fTarget).value[7] = gS.ready;
    F(fTarget).Set(13, "dxdd", 0, &TargetClear);
    F(fTarget).Values("-------d");
    F(fTarget).Set(8, "d", 0, [](Obj *, uint32_t *) { return Tick(), P(&F(fSurface)); });
    F(fSurface).Set(17, "d", 0, [](Obj *self, uint32_t *) { return Tick(), self->value[0]; });
    F(fSurface).Set(18, "d", 0, [](Obj *self, uint32_t *) { return Tick(), self->value[1]; });
    F(fSurface).value[0] = gS.surfW, F(fSurface).value[1] = gS.surfH;
    F(fSurface).Values("dd");
    F(fSystem).Set(33, "", 0, [](Obj *, uint32_t *) { return Tick(), P(&F(fSceneMgr)); });
    F(fSystem).Set(75, "xxx", 0, &CopySurface);
    F(fSceneMgr).Set(17, "", 0, [](Obj *, uint32_t *) { return Tick(), P(&F(fScene)); });
    F(fScene).Set(45, "p", 0, [](Obj *, uint32_t *) { return Tick(), 0u; });
    F(fScene).Set(46, "p", 0, [](Obj *, uint32_t *) { return Tick(), 0u; });
    F(fFramework).Set(3, "ddx", 0, &Create);
    F(fFormat).Set(0, "dx", 0u);
    for (unsigned i = 0; i < kImages; ++i) {
        Obj &img = F(fImg0 + i);
        img.Set(6, "dddddd", 0, [](Obj *, uint32_t *) { return Tick(), 1u; });
        img.Set(9, "d", 0, &ImageData);
        img.Set(27, "d", 0, [](Obj *self, uint32_t *) { return Tick(), self->value[0]; });
        img.Set(28, "d", 0, [](Obj *self, uint32_t *) { return Tick(), self->value[1]; });
        img.Set(33, "", 0, &ImageFormat);
        img.value[0] = gS.height[i], img.value[1] = gS.pitch[i];
        img.Values("dd");
    }
    *GameAddress<void *>(kTextureManagerCell) = &F(fTexMgr);
    std::memcpy(GameAddress<float>(kColourCell), gS.colour, 16);
    std::memcpy(GameAddress<float>(kFromCell), gS.from, 12);
    std::memcpy(GameAddress<float>(kUpCell), gS.up, 12);
}

void BuildManager()
{
    std::memset(gMgr, 0xc5, sizeof(gMgr));
    PutW(gMgr, 0x18, P(&F(fWorld)));
    for (unsigned i = 0; i < 8; ++i) PutW(gMgr, 0x3c + 4 * i, i >= 4 ? ImageFake(gS.images[i - 4]) : 0);
    gVecBlock = gS.vecCap ? ::operator new(4 * gS.vecCap) : nullptr;
    if (gVecBlock) AddRange(gVecBlock, 4 * gS.vecCap, 0x00a00000); // m05c's first block: images made into it
    for (unsigned i = 0; i < gS.vecCap; ++i)
        static_cast<uint32_t *>(gVecBlock)[i] = i < gS.vecSize ? ImageFake(gS.vec[i]) : 0x5e5e5e5e;
    PutW(gMgr, 0x5c, P(gVecBlock)), PutW(gMgr, 0x60, P(gVecBlock) + 4 * gS.vecSize);
    PutW(gMgr, 0x64, P(gVecBlock) + 4 * gS.vecCap);
    PutW(gMgr, 0xa0, gS.m0a0), PutW(gMgr, 0xa4, gS.m0a4), PutW(gMgr, 0xa8, gS.m0a8), PutW(gMgr, 0xac, gS.m0ac);
    PutW(gMgr, 0x110, gS.levels);
    std::memcpy(gRecords, gS.rec, sizeof(gRecords));
    PutW(gMgr, 0x140, P(gRecords)), PutW(gMgr, 0x144, P(gRecords + gS.records)), PutW(gMgr, 0x148, P(gRecords + 8));
    PutW(gMgr, 0x150, gS.m150);
    PutW(gMgr, 0x154, P(gAtlases)), PutW(gMgr, 0x158, P(gAtlases + 32 * gS.atlases)), PutW(gMgr, 0x15c, P(gAtlases + 6 * 32));
    for (unsigned i = 0; i < 4; ++i) PutW(gMgr, 0x160 + 4 * i, gS.m160[i]);
    gMgr[0x171] = gS.m170;
    PutW(gMgr, 0x188, gS.m188);
    gMgr[0x19a] = gS.m198;
}
void CaptureManager(Blob &b)
{
    for (uint32_t off = 0; off < Mgr::kSize; off += 4)
        if (off < 0x5c || off >= 0x68) b.push_back(W(gMgr, off));
    const uint32_t begin = W(gMgr, 0x5c), end = W(gMgr, 0x60), cap = W(gMgr, 0x64);
    b.push_back(begin == P(gVecBlock) ? 1 : begin ? 2 : 0);
    b.push_back((end - begin) / 4), b.push_back((cap - begin) / 4);
    for (uint32_t at = begin; at < end; at += 4) b.push_back(*reinterpret_cast<const uint32_t *>(uintptr_t(at)));
    for (const Record &r : gRecords) b.push_back(uint32_t(r.mTexture)), b.push_back(uint32_t(r.mLevel)), b.push_back(Bits(r.mU0));
}

Script Draw(uint32_t seed)
{
    std::mt19937 gen(seed * 2654435761u + 0x367c20);
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    auto unit = [&] { return float(int32_t(draw(2001)) - 1000) / 1000.0f; };
    static const uint32_t kAnswers[] = {0, 1, 0x100, 0xffffff01};
    static const uint32_t kSources[] = {64, 128, 256, 512};
    static const uint32_t kAtlasSizes[] = {16, 32, 64, 128, 256};
    // Odd, non-power-of-two sizes too: their quotients round differently by the order they are formed in.
    static const uint32_t kSurfaces[] = {32, 512, 1024, 2048, 0x90000000u, 700, 999, 1531, 2047};
    static const uint32_t kOddSizes[] = {100, 200, 333, 127};
    static const float kAngles[] = {0.0f, 1.5707964f, 3.1415927f, 0.7f, -2.1f};
    static const float kShifts[] = {0.0f, 0.5f, -0.5f, 1.0f, 2.25f};
    Script s{};
    s.has = draw(12) ? kAnswers[1 + draw(3)] : kAnswers[draw(4)];
    s.ready = draw(12) ? kAnswers[1 + draw(3)] : kAnswers[draw(4)];
    s.texId = draw(6) ? 0x100 + draw(50) : 0xffffffffu;
    s.texNull = draw(25) == 0, s.targetNull = draw(25) == 0;
    s.surfW = draw(10) ? kSurfaces[1 + draw(8)] : kSurfaces[draw(9)];
    s.surfH = draw(10) ? kSurfaces[1 + draw(8)] : kSurfaces[draw(9)];
    // A source with the top bit set (a signed int to the body), the target then made at least as large mostly.
    s.m0a0 = draw(8) ? kSources[draw(4)] : 0x80000040u + 0x100u * draw(3);
    if (int32_t(s.m0a0) < 0 && draw(4)) s.surfW = 0x90000000u + draw(5), s.surfH = 0x90000000u + 0x40u * draw(5);
    s.m0a4 = kAtlasSizes[draw(5)];
    s.m0a8 = draw(2) ? kSources[draw(3)] : kOddSizes[draw(4)]; // not multiples of 64: m0a8 / 64 truncates
    s.m0ac = draw(4) ? 1 + draw(3) : gen();
    s.viewW = int32_t(256u << draw(3)), s.viewH = int32_t(256u << draw(3));
    for (uint32_t &w : s.clear) w = gen();
    s.m150 = draw(3);
    // NaN shifts (distinct payloads) now and then: with a NaN rectangle edge the sum's payload is its first operand's.
    for (uint32_t &w : s.m160) w = draw(6) ? Bits(kShifts[draw(5)]) : 0x7fc01000u + 0x10u * draw(16);
    s.m188 = draw(4) ? 1 + draw(4) : uint32_t(-int32_t(draw(2)));
    s.m170 = uint8_t(draw(2)), s.m198 = uint8_t(draw(3) ? 1 : 0);
    s.fadeBump = draw(2) == 0, s.createBump = draw(3) == 0;
    s.fadeSwap = draw(3) == 0, s.swapTo = int(draw(8));
    for (int &i : s.images) i = draw(3) ? int(draw(8)) : -1;
    s.vecSize = draw(5), s.vecCap = s.vecSize + draw(3);
    for (int &i : s.vec) i = draw(4) ? int(draw(8)) : -1;
    s.atlases = draw(5) ? draw(7) : 0;
    s.records = draw(9);
    for (Record &r : s.rec) {
        std::memset(&r, 0, sizeof(r));
        r.mTexture = int32_t(draw(5)) - 1;
        r.mLevel = draw(5) ? int32_t(draw(3)) : -1;
        r.mAngle = kAngles[draw(5)];
        r.mColumns = 1 + int32_t(draw(4));
        r.mBottomStart = {unit() * 30.0f, unit() * 30.0f, unit() * 3.0f};
        r.mBottomEnd = {r.mBottomStart.x + unit() * 8.0f, r.mBottomStart.y + unit() * 8.0f, r.mBottomStart.height + unit()};
        const float rows = float(1 + draw(3)) * 3.0f;
        r.mTopStart = {r.mBottomStart.x, r.mBottomStart.y, r.mBottomStart.height + rows};
        r.mTopEnd = {r.mBottomEnd.x, r.mBottomEnd.y, r.mBottomEnd.height + rows + unit()};
        r.mU0 = float(draw(50)) / 100.0f, r.mV0 = float(draw(50)) / 100.0f;
        r.mU1 = r.mU0 + float(5 + draw(40)) / 100.0f, r.mV1 = r.mV0 + float(5 + draw(40)) / 100.0f;
        if (draw(6) == 0) { // NaN-dense: each NaN its own payload, so a sum's operand order shows in the result
            auto nan = [&](uint32_t tag) { return std::bit_cast<float>(0x7fc00000u | tag << 12 | draw(256)); };
            r.mAngle = draw(2) ? std::numeric_limits<float>::infinity() : nan(1); // sin / cos: NaN
            r.mBottomStart.x = nan(2), r.mBottomStart.y = nan(3);
            r.mU0 = nan(4), r.mU1 = nan(5), r.mV0 = nan(6), r.mV1 = nan(7);
        }
    }
    s.levels = draw(4);
    s.loads = draw(3) ? kAnswers[1 + draw(3)] : kAnswers[draw(4)];
    s.roofs = draw(3) ? 0 : draw(4) ? 1 + draw(3) : 0x80000000u + draw(2); // a top-bit count: unsigned to the body
    s.maxX = int32_t(draw(9)), s.maxY = int32_t(draw(9));
    for (unsigned i = 0; i < kImages; ++i) s.height[i] = 64u << draw(3), s.pitch[i] = 4 * (64u << draw(3));
    s.firstImage = draw(8);
    for (float &c : s.colour) c = float(draw(256)) / 255.0f;
    // The directions: unit-ish vectors, never opposite.
    s.from[0] = unit(), s.from[1] = unit(), s.from[2] = 1.0f;
    s.up[0] = unit() * 0.5f, s.up[1] = unit() * 0.5f, s.up[2] = draw(2) ? 1.0f : 0.8f;
    for (Mutation &m : s.mut) {
        m.kind = draw(3) ? 1 + draw(15) : 0;
        m.at = 1 + draw(140);
        m.a = gen(), m.b = gen();
    }
    return s;
}

template <class Call> void RunSide(Blob &b, long long &blocks, Call &&call)
{
    BeginSide();
    {
        difftest::NotCounted bookkeeping;
        BuildManager();
    }
    {
        difftest::AllocationCounter counter;
        call(gMgr);
        difftest::NotCounted bookkeeping;
        b = gEv;
        b.push_back(0xeeee), b.push_back(gTick), b.push_back(uint32_t(gViewer.refs));
        CaptureManager(b);
        CaptureFakes(b);
        blocks = counter.Blocks();
        const uint32_t begin = W(gMgr, 0x5c);
        if (begin != P(gVecBlock)) Count(gCov.grown);
    }
    difftest::NotCounted bookkeeping;
    if (const uint32_t begin = W(gMgr, 0x5c)) ::operator delete(reinterpret_cast<void *>(uintptr_t(begin)));
}

} // namespace lotimptex_test

DIFF_TEST(LotImposterRender_Textures, 0x367c20)
{
    using namespace lotimptex_test;
    AllocatorScope allocator;
    Globals globals;
    globals.SetWord(kTextureManagerCell, *GameAddress<uint32_t>(kTextureManagerCell));
    for (uint32_t off = 0; off < 16; off += 4) globals.SetWord(kColourCell + off, *GameAddress<uint32_t>(kColourCell + off));
    for (uint32_t off = 0; off < 12; off += 4) {
        globals.SetWord(kFromCell + off, *GameAddress<uint32_t>(kFromCell + off));
        globals.SetWord(kUpCell + off, *GameAddress<uint32_t>(kUpCell + off));
    }
    gFrameworkIndex = fFramework;
    FillViewer(std::make_index_sequence<140>());
    gCov = {};
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&lotimprender_test::GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&lotimprender_test::GameDelete)};
    shape::StandIn system{0x20defb, &nTSSG::GetCachedSgSystem, shape::CodeOf(&StandSystem)};
    shape::StandIn load{0xb52e30, &::cTSSliceImposterCreator::LoadTextureImage, &StandLoad};
    shape::StandIn prepare{0xb517a0, &::cTSSliceImposterCreator::PrepareLevels, &StandPrepare};
    shape::StandIn level{0xb517c0, &::cTSSliceImposterCreator::RenderLevel, &StandRenderLevel};
    shape::StandIn fade{0x363490, &nTSSG::FadeBorder, &StandFade};
    shape::StandIn frame{0x363680, &nTSSG::PaintFrame, &StandFrame};
    shape::StandIn scale{0x36c690, &Mgr::ScaleImage, &StandScale};
    shape::StandIn borders{0x366fe0, &Mgr::CopySliceBorders, &StandBorders};
    using Fn = void(__thiscall *)(void *);
    const Fn orig = ctx.Original<Fn>(0x367c20), ours = reinterpret_cast<Fn>(MemberAddress<&Mgr::RenderTextures>());
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        const Script script = Draw(seed);
        Blob outcome[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            gS = script, gSide = side;
            RunSide(outcome[side], blocks[side], [&](uint8_t *o) { (side ? ours : orig)(o); });
        }
        Same(ctx, outcome[0], outcome[1], "textures", seed);
        if (blocks[0] != blocks[1]) ctx.Fail("seed %u: heap blocks left %lld vs %lld", seed, blocks[0], blocks[1]);
        if (ctx.failures.size() >= 6) return;
    }
    if (gCov.mutated < 1000 || gCov.early < 600 || gCov.walls < 700 || gCov.border < 250 || gCov.fades < 900 ||
        gCov.frames < 250 || gCov.loadFail < 200 || gCov.roofs < 200 || gCov.levels < 800 || gCov.created < 1200 ||
        gCov.grown < 200 || gCov.swaps < 300 || gCov.oddTiles < 300 || gCov.bigSource < 100 || gCov.nanSlices < 100 ||
        gCov.topRoofs < 50)
        ctx.Fail("coverage: mutated %d early %d walls %d border %d fades %d frames %d loadFail %d roofs %d levels %d "
                 "created %d grown %d swaps %d oddTiles %d bigSource %d nanSlices %d topRoofs %d",
                 gCov.mutated, gCov.early, gCov.walls, gCov.border, gCov.fades, gCov.frames, gCov.loadFail, gCov.roofs,
                 gCov.levels, gCov.created, gCov.grown, gCov.swaps, gCov.oddTiles, gCov.bigSource, gCov.nanSlices,
                 gCov.topRoofs);
}
