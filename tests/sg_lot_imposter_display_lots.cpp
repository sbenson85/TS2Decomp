// Differential tests for row LT2c4 of nTSSG::cLotImposterDisplay (lane 261112k, src/sg/cLotImposterDisplayLots.cpp); each
// original at its RVA against ours on recording fakes (tests/ts_services_fixture.h, helpers shared in
// tests/sg_lot_imposter_display_fakes.h).
//
// LotImposterDisplay_BuildLotTerrain 0x2b2da0: m5c's slot 20 is logged with the place's four words and fills the name
// vector through its out (nothing; 0-130 names in a buffer of capacity n, n + 1 or 127-130 elements: the 0x1000-byte
// aligned block on either side of its boundary), each name a 0x20-byte element on its own vtable (slot 5 its text,
// logged; slot 33 its destruction, logged with its flag). Stood in on both sides: BuildTerrainShape 0x2aff70 (logs the
// entry and the count, answers from a list with junk upper bytes), NameImposter 0x2af160 (logs the name's text, writes a
// short text into the out string), cRZString::Sprintf 0x1ad6f7 (the image's formatting reaches CRT state the harness has
// not set up), MarkTiles 0x2b1040 (logs the display, the lot, the value and the flag; the rectangle is not read with the
// flag clear), PlaceOnGrid 0x2b1c70 (logs the display and the lot's ref). PlaceShadow 0x2b34c0 runs for real (refs[1]'s
// slot 53 writes three floats, refs[2]'s slot 63 logs what it is given). The shadow's slot 93 writes the shape list
// through its hidden out (first entry the shape, the rest junk); the shape's slot 34 logs both texts. The image's sized
// delete and ours are recorded (shape::DeleteRecorder): compared as (the first element / the raw block, the size).
// Compared: the call log in order, the entry's 16 words, every fake's count, the deletes.
//
// LotImposterDisplay_PlaceLot 0x2b27e0: the entry (refs[0] the lot or null, refs[1] the node or null, refs[2] the shadow
// or null; m18 / m1c around the grid's edges and the top bit, m20 / m21 / m28 bytes zero, one or 0x80, m24 any word)
// and the display (m3d, m40 a float, m44 any word, the grid's bounds, mNode, mGrid or null). The lot's slot 4 gives
// the part (slot 10 its turn, slot 5 writes its size), its slot 16 answers a double in st0 (values a float cannot
// hold, NaN, the infinities, -0, past the float range). The game's axis 0xffae28 and the imposter offset 0xffae00 are
// set per case (zero axis, NaN, infinities, -0, a signalling NaN offset). The shadow's slot 98 (past the fixture's
// table: a 160-entry vtable copy) counts its shapes, slot 34 gives its parent (mNode, another or none). mGrid's slot
// 12 is logged with the place and writes two floats; the state service (cell 0x10cc458) gives a mapper or none (slot
// 37), the mapper's slot 14 is logged and rewrites the corner. BuildLotTerrain 0x2b2da0 stood in on both sides (logs
// the entry and the place). InGrid 0x2b1a70 runs for real. Compared: the call log in order (the rotation's and the
// position's float bits), the entry's 16 words, every fake's count.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "sg_lot_imposter_display_fakes.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "rz/cRZString.h"
#include "sg/cLotImposterDisplay.h"

#include <bit>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <random>

namespace lotimplots_test {

using namespace svcfx;
using namespace lotimpdisp_test;
using nTSSG::cLotImposterDisplay;
using nTSSG::LotEntry;
using Disp = cLotImposterDisplay;

constexpr uint32_t kSgCell = 0x10cc458;
enum : uint32_t {
    evPlace = 0x6100, evName, evDestroy, evBuildShape, evNameImposter, evSprintf, evMark, evPlaceOnGrid, evShapeSet,
    evShadowAt, evHeight, evCount, evRotation, evPosition, evGridHeight, evMapper, evTerrain, evDelete,
};

// ---- shared stand-ins ----
cRZString *__cdecl StandSprintf(cRZString *self, const char *fmt, ...)
{
    char text[64];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    Ev(evSprintf), Ev(Hash(fmt)), Ev(Hash(text));
    self->mString = text;
    return self;
}

// ---- BuildLotTerrain ----
enum : unsigned { tM5c = 0, tLot, tNode, tShadow, tShape, tR3, tR4, tR5 };
static_assert(tR5 < kFakes);

struct Element {
    void **vt;
    uint32_t index;
    uint32_t rest[6];
};
static_assert(sizeof(Element) == 0x20);

const char *const kNames[] = {"grass", "terrain_road", "", "x", "sand01", "Water_a"};
constexpr unsigned kNameCount = sizeof(kNames) / sizeof(kNames[0]);

struct TerrainWorld {
    bool none = false;       // slot 20 writes nothing
    unsigned n = 0, cap = 0; // names, capacity
    uint32_t nameBase = 0;   // name i is kNames[(nameBase + i) % kNameCount]
    uint32_t shapeAnswer = 0;
    bool node = true, shadow = true;
    bool held[3] = {};       // refs[3..5]
    int32_t place[4] = {};
    uint32_t nodeAt[3] = {}; // refs[1]'s slot 53
};
TerrainWorld gTw;
void *gElementVT[40];
Element *gFirst = nullptr;
void *gRaw = nullptr; // the block operator new gave (the first element itself below 0x1000 bytes)
uint32_t gShapeList[3];

const char *__fastcall ElementText(Element *self, void *)
{
    Ev(evName), Ev(self->index);
    return kNames[(gTw.nameBase + self->index) % kNameCount];
}
void *__fastcall ElementDestroy(Element *self, void *, uint32_t flag)
{
    Ev(evDestroy), Ev(uint32_t(self - gFirst)), Ev(self->index), Ev(flag);
    return self;
}
uint32_t M5cNames(Obj *, uint32_t *a) // slot 20 (place, &list)
{
    const auto *place = reinterpret_cast<const int32_t *>(uintptr_t(a[0]));
    for (int i = 0; i < 4; ++i) Ev(evPlace), Ev(uint32_t(place[i]));
    if (gTw.none) return 0;
    auto *list = reinterpret_cast<Element **>(uintptr_t(a[1]));
    {
        difftest::NotCounted alloc; // the callee's allocation (freed by the code under test: recorded)
        gFirst = std::allocator<Element>().allocate(gTw.cap);
    }
    gRaw = gTw.cap * sizeof(Element) >= 0x1000 ? reinterpret_cast<void **>(gFirst)[-1] : gFirst;
    for (unsigned i = 0; i < gTw.n; ++i) {
        gFirst[i].vt = gElementVT;
        gFirst[i].index = i;
        for (uint32_t &w : gFirst[i].rest) w = 0xe1e1e1e1u;
    }
    list[0] = gFirst, list[1] = gFirst + gTw.n, list[2] = gFirst + gTw.cap;
    return 0x5a5a5a5au;
}
uint32_t ShadowShapes(Obj *, uint32_t *a) // slot 93 (hidden out)
{
    auto *range = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    range[0] = P(&gShapeList[0]);
    range[1] = 0x13579bdfu;
    range[2] = 0x2468ace0u;
    return a[0];
}
uint32_t ShapeSet(Obj *, uint32_t *a) // slot 34 (material, subset)
{
    Ev(evShapeSet), Ev(Hash(Text(a[0]))), Ev(Hash(Text(a[1])));
    return 0;
}
uint32_t NodeAt(Obj *, uint32_t *a) // refs[1]'s slot 53 (out)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gTw.nodeAt, 12);
    return a[0];
}
uint32_t ShadowAt(Obj *, uint32_t *a) // refs[2]'s slot 63 (position)
{
    const auto *w = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(evShadowAt), Ev(w[0]), Ev(w[1]), Ev(w[2]);
    return 0;
}
uint32_t __stdcall StandBuildShape(void *entry, uint32_t count) // 0x2aff70
{
    Ev(evBuildShape), Ev(Norm(P(entry))), Ev(count);
    return gTw.shapeAnswer;
}
void __cdecl StandNameImposter(const char *name, cIGZString *out) // 0x2af160
{
    Ev(evNameImposter), Ev(Hash(name));
    char text[16];
    std::snprintf(text, sizeof(text), "m%u", unsigned(Hash(name) % 1000));
    reinterpret_cast<cRZString *>(out)->mString = text;
}
void __fastcall StandMark(void *self, void *, void *lot, uint32_t value, const void *, uint32_t useRect) // 0x2b1040
{
    Ev(evMark), Ev(Norm(P(self))), Ev(Norm(P(lot))), Ev(value), Ev(useRect & 0xff);
}
uint32_t __fastcall StandPlaceOnGrid(void *self, void *, void *lotRef) // 0x2b1c70
{
    Ev(evPlaceOnGrid), Ev(Norm(P(self))), Ev(Norm(P(lotRef)));
    return 0xabcdef01u;
}

TerrainWorld DrawTerrain(std::mt19937 &gen)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    static const unsigned kCounts[] = {0, 1, 2, 3, 5, 127, 128, 130};
    static const uint32_t kAnswers[] = {0, 1, 0x100, 0xffffff01u, 0x5a5a5a00u};
    static const int32_t kPlace[] = {0, 1, -1, 0x7fffffff, int32_t(0x80000000u), 63, 64};
    TerrainWorld w;
    w.none = draw(8) == 0;
    w.n = kCounts[draw(8)];
    const unsigned capPick = draw(4);
    w.cap = capPick == 0 ? w.n + 1 : capPick == 1 && w.n < 127 ? 127 + draw(4) : w.n;
    if (w.cap == 0) w.cap = 1 + draw(3); // an empty vector with a buffer
    w.nameBase = draw(kNameCount);
    w.shapeAnswer = kAnswers[draw(5)];
    w.node = draw(4) != 0;
    // A true answer only after the shadow node got its shape (the real BuildTerrainShape adds it to refs[2]).
    w.shadow = (w.shapeAnswer & 0xff) || draw(3) != 0;
    for (bool &h : w.held) h = draw(2) != 0;
    for (int32_t &p : w.place) p = kPlace[draw(7)];
    for (uint32_t &f : w.nodeAt) f = draw(5) == 0 ? 0x7fc00000u : uint32_t(gen());
    return w;
}

void BeginTerrain(const TerrainWorld &w, uint8_t *display, uint32_t *entry)
{
    ResetAll();
    gEv.reserve(1 << 14);
    gTw = w;
    gFirst = nullptr, gRaw = nullptr;
    for (void *&s : gElementVT) s = nullptr;
    gElementVT[5] = reinterpret_cast<void *>(&ElementText);
    gElementVT[33] = reinterpret_cast<void *>(&ElementDestroy);
    gShapeList[0] = P(&F(tShape)), gShapeList[1] = 0x11111111u, gShapeList[2] = 0x22222222u;
    F(tM5c).Set(20, "px", 0u, &M5cNames);
    F(tShadow).Set(93, "p", 0u, &ShadowShapes);
    F(tShadow).Set(63, "x", 0u, &ShadowAt);
    F(tShape).Set(34, "xx", 0u, &ShapeSet);
    F(tNode).Set(53, "p", 0u, &NodeAt);
    std::memset(display, 0x5e, Disp::kSize);
    *reinterpret_cast<uint32_t *>(display + 0x5c) = P(&F(tM5c));
    AddRange(display, Disp::kSize, 0xd1000000u);
    AddRange(entry, 0x40, 0xe1000000u);
    const bool held[6] = {true, w.node, w.shadow, w.held[0], w.held[1], w.held[2]};
    const unsigned fake[6] = {tLot, tNode, tShadow, tR3, tR4, tR5};
    for (unsigned i = 0; i < 6; ++i) {
        entry[i] = held[i] ? P(&F(fake[i])) : 0u;
        if (held[i]) ++F(fake[i]).refs;
    }
    for (unsigned i = 6; i < 16; ++i) entry[i] = 0x5e5e5e5eu;
}

} // namespace lotimplots_test

using namespace lotimplots_test;

DIFF_TEST(LotImposterDisplay_BuildLotTerrain, 0x2b2da0)
{
    using Fn = void(__thiscall *)(void *, void *, const int32_t *);
    const auto original = ctx.Original<Fn>(0x2b2da0);
    AllocatorScope allocator;
    Globals globals;
    shape::StandIn buildShape(0x2aff70, &Disp::BuildTerrainShape, &StandBuildShape);
    shape::StandIn name(0x2af160, &Disp::NameImposter, &StandNameImposter);
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    shape::StandIn mark(0x2b1040, &Disp::MarkTiles, &StandMark);
    shape::StandIn placeOnGrid(0x2b1c70, &Disp::PlaceOnGrid, &StandPlaceOnGrid);
    shape::DeleteRecorder deletes;
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2b2da0u);
        const TerrainWorld w = DrawTerrain(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            alignas(8) uint8_t display[Disp::kSize];
            alignas(8) uint32_t entry[16];
            BeginTerrain(w, display, entry);
            int32_t place[4];
            std::memcpy(place, w.place, sizeof(place));
            AddRange(place, sizeof(place), 0xc1000000u);
            ctx.Mark(side ? "ours" : "original");
            deletes.Begin();
            if (side == 0) original(display, entry, place);
            else reinterpret_cast<Disp *>(display)->BuildLotTerrain(reinterpret_cast<LotEntry *>(entry), place);
            deletes.End();
            if (deletes.Overflowed()) return ctx.Fail("seed %u: more than %d deletes", seed, shape::DeleteRecorder::kMax);
            Blob b = Take(0);
            for (int i = 0; i < deletes.Count(); ++i) {
                const void *block = deletes.At(i).block;
                b.push_back(evDelete);
                b.push_back(block == gFirst ? 1u : block == gRaw ? 2u : 3u);
                b.push_back(deletes.At(i).size);
            }
            DumpWords(b, entry, sizeof(entry), "ppppppdddddddddd");
            CaptureFakes(b);
            outcome[side] = b;
            deletes.Release();
        }
        ++ctx.cases;
        if (!Same(ctx, outcome[0], outcome[1], "terrain", seed)) return;
    }
}

// ---- PlaceLot ----
namespace lotimplots_test {

enum : unsigned { pLot = 0, pNode, pShadow, pPart, pMNode, pGrid, pState, pMapper, pOther, pR3 };
static_assert(pR3 < kFakes);

struct PlaceWorld {
    bool lot = true, node = true, shadow = true, grid = true, mapper = true;
    uint8_t m20 = 0, m21 = 0, m28 = 0, m3d = 1;
    int32_t m18 = 0, m1c = 0, m24 = 0, m44 = 0, maxX = 0, maxY = 0;
    uint32_t m40 = 0; // float bits
    uint32_t partTurn = 0;
    int32_t size[2] = {};
    double height = 0;
    uint32_t zoff = 0;
    uint32_t axis[3] = {};
    uint32_t shadowCount = 0;
    unsigned parent = 0; // 0 mNode, 1 another, 2 none
    uint32_t gridOut[2] = {};
    int32_t mapped[2] = {};
};
PlaceWorld gPw;
void *gShadowVT[160];

double __fastcall LotHeight(Obj *, void *) // the lot's slot 16 (st0)
{
    Ev(evHeight);
    return gPw.height;
}
uint32_t __fastcall ShadowCount(Obj *, void *) // the shadow's slot 98
{
    Ev(evCount);
    return gPw.shadowCount;
}
uint32_t PartSize(Obj *, uint32_t *a) // the part's slot 5 (&x, &y)
{
    *reinterpret_cast<int32_t *>(uintptr_t(a[0])) = gPw.size[0];
    *reinterpret_cast<int32_t *>(uintptr_t(a[1])) = gPw.size[1];
    return 0;
}
uint32_t NodeRotation(Obj *, uint32_t *a) // slot 65 (quaternion)
{
    const auto *w = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(evRotation), Ev(w[0]), Ev(w[1]), Ev(w[2]), Ev(w[3]);
    return 0;
}
uint32_t NodePosition(Obj *, uint32_t *a) // slot 64 (position)
{
    const auto *w = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(evPosition), Ev(w[0]), Ev(w[1]), Ev(w[2]);
    return 0;
}
uint32_t GridHeight(Obj *, uint32_t *a) // mGrid's slot 12 (place, &a, &b)
{
    const auto *place = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(evGridHeight), Ev(place[0]), Ev(place[1]), Ev(place[2]), Ev(place[3]);
    *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = gPw.gridOut[0];
    *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = gPw.gridOut[1];
    return 0;
}
uint32_t MapperMap(Obj *, uint32_t *a) // the mapper's slot 14 (x, y, &x, &y)
{
    *reinterpret_cast<int32_t *>(uintptr_t(a[2])) = gPw.mapped[0];
    *reinterpret_cast<int32_t *>(uintptr_t(a[3])) = gPw.mapped[1];
    return 0;
}
void __fastcall StandLotTerrain(void *self, void *, void *entry, const int32_t *place) // 0x2b2da0
{
    Ev(evTerrain), Ev(Norm(P(self))), Ev(Norm(P(entry)));
    for (int i = 0; i < 4; ++i) Ev(uint32_t(place[i]));
}

uint32_t FloatBits(std::mt19937 &gen)
{
    static const uint32_t kFloats[] = {0, 0x80000000u, 0x3f800000u, 0xbf800000u, 0x7f800000u, 0xff800000u, 0x7fc00000u,
                                       0xffc00001u, 0x7f800001u, 0x7fa00000u, 0x00000001u, 0x7f7fffffu, 0x40490fdbu,
                                       0x3dcccccdu};
    return gen() % 3 == 0 ? uint32_t(gen()) : kFloats[gen() % 14];
}

PlaceWorld DrawPlace(std::mt19937 &gen)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    static const uint8_t kBytes[] = {0, 1, 0x80};
    static const int32_t kWords[] = {0, 1, 2, 3, 4, 5, -1, -4, 0x7fffffff, int32_t(0x80000000u), 0x7ffffffe};
    static const double kHeights[] = {0.0, -0.0, 1.0 / 3.0, -2.5, 1e300, -1e300, 3.4028235677973366e38, 1e-310,
                                      std::numeric_limits<double>::infinity(),
                                      -std::numeric_limits<double>::infinity(),
                                      std::numeric_limits<double>::quiet_NaN(), -std::numeric_limits<double>::quiet_NaN(),
                                      std::bit_cast<double>(0x7ff8000000012345ull), 12.345678901234567};
    static const uint32_t kAxes[][3] = {{0, 0, 0x3f800000u}, {0, 0, 0xbf800000u}, {0x3f800000u, 0x40000000u, 0x40400000u},
                                        {0, 0, 0}, {0x80000000u, 0, 0x3f800000u}, {0x7fc00000u, 0, 0x3f800000u},
                                        {0x7f800000u, 0, 0}, {0x3f3504f3u, 0x3f3504f3u, 0},
                                        {0x40400000u, 0x40a00000u, 0x40e00000u}, {0x3dcccccdu, 0x3e99999au, 0x3f333333u}};
    PlaceWorld w;
    w.lot = draw(12) != 0;
    w.node = draw(12) != 0;
    w.shadow = draw(4) != 0;
    w.grid = draw(5) != 0;
    w.mapper = draw(4) != 0;
    w.m20 = kBytes[draw(3)];
    w.m21 = draw(8) == 0 ? kBytes[1 + draw(2)] : 0;
    w.m28 = kBytes[draw(3)];
    w.m3d = draw(2) ? kBytes[1 + draw(2)] : 0;
    w.maxX = draw(6) == 0 ? kWords[draw(11)] : int32_t(draw(70));
    w.maxY = draw(6) == 0 ? kWords[draw(11)] : int32_t(draw(70));
    const int32_t edgeX[] = {w.maxX, w.maxX - 1, w.maxX + 1, -1, 0, int32_t(draw(64))};
    const int32_t edgeY[] = {w.maxY, w.maxY - 1, w.maxY + 1, -1, 0, int32_t(draw(64))};
    w.m18 = draw(6) == 0 ? kWords[draw(11)] : edgeX[draw(6)];
    w.m1c = draw(6) == 0 ? kWords[draw(11)] : edgeY[draw(6)];
    w.m24 = draw(3) == 0 ? kWords[draw(11)] : int32_t(draw(8));
    w.m44 = draw(3) == 0 ? kWords[draw(11)] : int32_t(draw(5));
    w.partTurn = draw(3) == 0 ? uint32_t(kWords[draw(11)]) : draw(8);
    for (int32_t &s : w.size) s = draw(4) == 0 ? kWords[draw(11)] : int32_t(draw(9));
    w.m40 = FloatBits(gen);
    w.height = draw(4) == 0 ? double(std::bit_cast<float>(uint32_t(gen()))) : kHeights[draw(14)];
    w.zoff = FloatBits(gen);
    const auto &axis = kAxes[draw(5) == 0 ? draw(10) : draw(3)];
    for (int i = 0; i < 3; ++i) w.axis[i] = axis[i];
    if (draw(4) == 0) // an axis of ordinary floats, so each product rounds
        for (uint32_t &a : w.axis) a = std::bit_cast<uint32_t>(float(int32_t(draw(2001)) - 1000) / 97.0f);
    static const uint32_t kCounts[] = {0, 1, 0x80000000u, 0x100u};
    w.shadowCount = kCounts[draw(4)];
    w.parent = draw(3);
    for (uint32_t &g : w.gridOut) g = FloatBits(gen);
    for (int32_t &m : w.mapped) m = draw(4) == 0 ? kWords[draw(11)] : int32_t(draw(200)) - 20;
    if (draw(6) == 0) { // two quiet NaNs with their own payloads: which one an addition keeps shows its operand order
        w.zoff = 0x7fc00123u | (draw(2) << 31);
        w.gridOut[1] = 0x7fc00456u | (draw(2) << 31);
        w.m40 = 0x7fc00789u | (draw(2) << 31);
        w.height = std::bit_cast<double>(0x7ff80000000abcd0ull | (uint64_t(draw(2)) << 63));
    }
    return w;
}

void BeginPlace(Globals &globals, const PlaceWorld &w, uint8_t *display, uint32_t *entry)
{
    ResetAll();
    gEv.reserve(1 << 10);
    gPw = w;
    F(pLot).Set(4, "", &F(pPart));
    F(pLot).table[16] = reinterpret_cast<void *>(&LotHeight);
    F(pPart).Set(10, "", w.partTurn);
    F(pPart).Set(5, "pp", 0u, &PartSize);
    F(pNode).Set(64, "x", 0u, &NodePosition);
    F(pNode).Set(65, "x", 0u, &NodeRotation);
    F(pMNode).Set(45, "p");
    F(pMNode).Set(46, "p");
    F(pShadow).Set(34, "", w.parent == 0 ? P(&F(pMNode)) : w.parent == 1 ? P(&F(pOther)) : 0u);
    for (unsigned i = 0; i < 160; ++i) gShadowVT[i] = i < kSlots ? F(pShadow).table[i] : nullptr;
    gShadowVT[98] = reinterpret_cast<void *>(&ShadowCount);
    F(pShadow).vt = gShadowVT;
    F(pGrid).Set(12, "ppp", 0u, &GridHeight);
    F(pState).Set(37, "", w.mapper ? P(&F(pMapper)) : 0u);
    F(pMapper).Set(14, "ddpp", 0u, &MapperMap);
    globals.Set(kSgCell, &F(pState));
    globals.SetWord(0xffae28, w.axis[0]);
    globals.SetWord(0xffae2c, w.axis[1]);
    globals.SetWord(0xffae30, w.axis[2]);
    globals.SetWord(0xffae00, w.zoff);

    std::memset(display, 0x5e, Disp::kSize);
    auto word = [&](uint32_t off, uint32_t v) { std::memcpy(display + off, &v, 4); };
    word(0x30, uint32_t(w.maxX));
    word(0x34, uint32_t(w.maxY));
    display[0x3d] = w.m3d;
    word(0x40, w.m40);
    word(0x44, uint32_t(w.m44));
    word(0x50, P(&F(pMNode)));
    word(0x58, w.grid ? P(&F(pGrid)) : 0u);
    AddRange(display, Disp::kSize, 0xd1000000u);
    AddRange(entry, 0x40, 0xe1000000u);
    const bool held[3] = {w.lot, w.node, w.shadow};
    const unsigned fake[3] = {pLot, pNode, pShadow};
    for (unsigned i = 0; i < 6; ++i) {
        entry[i] = i < 3 && held[i] ? P(&F(fake[i])) : 0u;
        if (entry[i]) ++F(fake[i]).refs;
    }
    for (unsigned i = 6; i < 16; ++i) entry[i] = 0x5e5e5e5eu;
    entry[6] = uint32_t(w.m18);
    entry[7] = uint32_t(w.m1c);
    auto *bytes = reinterpret_cast<uint8_t *>(entry);
    bytes[0x20] = w.m20;
    bytes[0x21] = w.m21;
    entry[9] = uint32_t(w.m24);
    bytes[0x28] = w.m28;
}

} // namespace lotimplots_test

DIFF_TEST(LotImposterDisplay_PlaceLot, 0x2b27e0)
{
    using Fn = void(__thiscall *)(void *, void *);
    const auto original = ctx.Original<Fn>(0x2b27e0);
    AllocatorScope allocator;
    Globals globals;
    shape::StandIn terrain(0x2b2da0, &Disp::BuildLotTerrain, &StandLotTerrain);
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2b27e0u);
        const PlaceWorld w = DrawPlace(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            alignas(8) uint8_t display[Disp::kSize];
            alignas(8) uint32_t entry[16];
            BeginPlace(globals, w, display, entry);
            ctx.Mark(side ? "ours" : "original");
            if (side == 0) original(display, entry);
            else reinterpret_cast<Disp *>(display)->PlaceLot(reinterpret_cast<LotEntry *>(entry));
            Blob b = Take(0);
            DumpWords(b, entry, sizeof(entry), "ppppppdddddddddd");
            DumpWords(b, display, Disp::kSize, "dddddddddddddddddddd pdpd");
            CaptureFakes(b);
            outcome[side] = b;
        }
        ++ctx.cases;
        if (!Same(ctx, outcome[0], outcome[1], "place", seed)) return;
    }
}

// ---- MoveLot 0x2b1ec0, TurnLot 0x2b2700, RemoveLot 0x2b25a0 ----

namespace lotimplots_test {

enum : uint32_t {
    evOpsPlace = 0x6180, evOpsDrop, evOpsShadow, evOpsMark, evOpsRefresh, evLoadClear, evLoadAdd, evLoadDrawn, evLoadApp,
    evLoadRect, evLoadArea, evLoad3D, evLoad2D,
};

// The ops tests' fakes: refs fakes 0..5, mNeighborhood, mNode.
enum : unsigned { oRef0 = 0, oM54 = 6, oNode = 7 };
constexpr unsigned kOpRefs = 6;
// The display's words: vtables / init (data), map A (head, size), map B, mShown, the ids set (head, size), the rest data,
// the five counted references.
constexpr const char *kDispKinds = "ddddd pdpd d pd ddddddd ppppp";

uint32_t EntryKey(const void *entry) { return *reinterpret_cast<const uint32_t *>(static_cast<const uint8_t *>(entry) - 4); }
void EvLotEntry(const void *entry)
{
    Ev(EntryKey(entry));
    const auto *w = static_cast<const uint32_t *>(entry);
    for (unsigned i = 0; i < 6; ++i) Ev(Norm(w[i]));
    for (unsigned i = 6; i < 16; ++i) Ev(w[i]);
}
void __fastcall OpsPlace(void *self, void *, void *entry) { Ev(evOpsPlace), Ev(Norm(P(self))), EvLotEntry(entry); } // 0x2b27e0
void __stdcall OpsDrop(void *entry) { Ev(evOpsDrop), EvLotEntry(entry); }                                          // 0x2b26d0
void __stdcall OpsShadow(void *entry) { Ev(evOpsShadow), EvLotEntry(entry); }                                      // 0x2b34c0
void __fastcall OpsMark(void *self, void *, void *lot, uint32_t value, const int32_t *rect, uint32_t useRect) // 0x2b1040
{
    Ev(evOpsMark), Ev(Norm(P(self))), Ev(Norm(P(lot))), Ev(value), Ev(useRect & 0xff);
    if (useRect & 0xff)
        for (unsigned i = 0; i < 4; ++i) Ev(uint32_t(rect[i])); // with the flag clear the rectangle is not read
}
void __fastcall OpsRefresh(void *self, void *, void *entry) { Ev(evOpsRefresh), Ev(Norm(P(self))), EvLotEntry(entry); } // 0x2aeb80

// Map A: its size, the head's links (first, last, root) as keys, then each node in order: key, colour, its links as keys
// (0xbead the head), the entry's 16 words. Map B's size.
void DumpMaps(Blob &b, uint8_t *o)
{
    auto &lots = *reinterpret_cast<nTSSG::LotEntryMap *>(o + 0x14);
    const auto head = lots.end()._Ptr; // the head (MSVC's tree: first, last and root are its links, leaves end at it)
    auto keyOf = [&](decltype(head) n) { return n == head ? 0xbeadu : uint32_t(n->_Myval.first); };
    b.push_back(0xc1c1), b.push_back(uint32_t(lots.size()));
    b.push_back(keyOf(head->_Left)), b.push_back(keyOf(head->_Right)), b.push_back(keyOf(head->_Parent));
    b.push_back(head->_Color), b.push_back(head->_Isnil);
    for (auto it = lots.begin(); it != lots.end(); ++it) {
        const auto n = it._Ptr;
        b.push_back(uint32_t(n->_Myval.first)), b.push_back(n->_Color), b.push_back(n->_Isnil);
        b.push_back(keyOf(n->_Left)), b.push_back(keyOf(n->_Right)), b.push_back(keyOf(n->_Parent));
        DumpWords(b, &n->_Myval.second, 0x40, "ppppppdddddddddd");
    }
    b.push_back(uint32_t(reinterpret_cast<nTSSG::LotEntryMap *>(o + 0x1c)->size()));
}

const int32_t kOpsKeys[] = {INT32_MIN, -7, -1, 0, 1, 2, 5, 100, INT32_MAX};
const int32_t kCoords[] = {0, 1, -1, 5, INT32_MIN, INT32_MAX};
const uint8_t kFlagBytes[] = {0, 1, 0x80};

struct OpsLot {
    int32_t key;
    uint8_t refs, first; // bit i: refs[i] holds fake (first + i) % 6
    uint8_t bytes[0x28]; // +0x18 .. +0x3f
};
enum OpsKind : unsigned { opsMove, opsTurn, opsRemove };
struct OpsStep {
    int32_t key;
    uint32_t mode, a, b, c;
};
struct OpsWorld {
    std::vector<OpsLot> lots;
    bool mNeighborhood, node;
    uint8_t m3d;
    std::vector<OpsStep> steps;
};

OpsWorld DrawOps(std::mt19937 &gen)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    OpsWorld w;
    w.lots.resize(draw(7));
    for (OpsLot &lot : w.lots) {
        lot.key = kOpsKeys[draw(9)];
        lot.refs = uint8_t(draw(4) ? gen() : gen() | 0xf);
        lot.first = uint8_t(draw(kOpRefs));
        for (uint8_t &by : lot.bytes) by = uint8_t(gen());
        auto word = [&](uint32_t off, int32_t v) { std::memcpy(lot.bytes + off - 0x18, &v, 4); };
        word(0x18, kCoords[draw(6)]);
        word(0x1c, kCoords[draw(6)]);
        word(0x24, kCoords[draw(6)]);
        lot.bytes[0x20 - 0x18] = kFlagBytes[draw(3)];
        lot.bytes[0x28 - 0x18] = kFlagBytes[draw(3)];
        lot.bytes[0x3c - 0x18] = kFlagBytes[draw(3)];
        lot.bytes[0x3d - 0x18] = kFlagBytes[draw(3)];
    }
    w.mNeighborhood = draw(8) != 0;
    w.node = draw(4) != 0;
    w.m3d = kFlagBytes[draw(3)];
    w.steps.resize(2 + draw(3));
    for (OpsStep &s : w.steps) {
        s.key = !w.lots.empty() && draw(4) ? w.lots[draw(uint32_t(w.lots.size()))].key : kOpsKeys[draw(9)];
        s.mode = draw(3) == 0 ? 7 : draw(8);
        s.a = gen(), s.b = gen(), s.c = gen();
    }
    return w;
}

void BeginOps(const OpsWorld &w)
{
    ResetAll();
    gEv.reserve(1 << 12);
    for (unsigned i = 0; i < kOpRefs; ++i) F(oRef0 + i).Set(46, "p");
    F(oNode).Set(46, "p");
}

uint8_t *MakeOpsDisplay(const OpsWorld &w)
{
    uint8_t *o = static_cast<uint8_t *>(::operator new(Disp::kSize));
    std::memset(o, 0xc5, Disp::kSize);
    new (o) Disp();
    auto &lots = *reinterpret_cast<nTSSG::LotEntryMap *>(o + 0x14);
    for (const OpsLot &lot : w.lots) {
        auto [it, added] = lots.try_emplace(lot.key);
        if (!added) continue;
        auto *e = reinterpret_cast<uint8_t *>(&it->second);
        for (uint32_t i = 0; i < 6; ++i) {
            void *ref = lot.refs >> i & 1 ? &F(oRef0 + (lot.first + i) % kOpRefs) : nullptr;
            std::memcpy(e + 4 * i, &ref, 4);
        }
        std::memcpy(e + 0x18, lot.bytes, sizeof(lot.bytes));
    }
    void *mNeighborhood = w.mNeighborhood ? &F(oM54) : nullptr, *node = w.node ? &F(oNode) : nullptr;
    std::memcpy(o + 0x54, &mNeighborhood, 4);
    std::memcpy(o + 0x50, &node, 4);
    o[0x3d] = w.m3d;
    AddRange(o, Disp::kSize, 0xd1000000u);
    return o;
}

void DestroyDisplay(uint8_t *o)
{
    o[0x10] = 0; // not initialised: the destructor's Shutdown does nothing
    reinterpret_cast<Disp *>(o)->~Disp();
    ::operator delete(o);
}

using MoveFn = uint32_t(__thiscall *)(void *, int32_t, int32_t, int32_t, uint32_t);
using TurnFn = uint32_t(__thiscall *)(void *, int32_t, int32_t, uint32_t);
using RemoveFn = uint32_t(__thiscall *)(void *, int32_t);

// One op test: `kind`'s op 2-4 times on one display; after each, the result's low byte, the display's words, map A
// node by node and every fake.
void RunOps(difftest::Context &ctx, OpsKind kind, uint32_t rva, uint32_t seeds)
{
    const auto moveO = ctx.Original<MoveFn>(0x2b1ec0);
    const auto turnO = ctx.Original<TurnFn>(0x2b2700);
    const auto removeO = ctx.Original<RemoveFn>(0x2b25a0);
    const auto moveU = reinterpret_cast<MoveFn>(shape::MemberCode(&Disp::MoveLot));
    const auto turnU = reinterpret_cast<TurnFn>(shape::MemberCode(&Disp::TurnLot));
    const auto removeU = reinterpret_cast<RemoveFn>(shape::MemberCode(&Disp::RemoveLot));
    AllocatorScope allocator;
    Globals globals;
    shape::StandIn place(0x2b27e0, &Disp::PlaceLot, &OpsPlace);
    shape::StandIn drop(0x2b26d0, &Disp::DropPart, &OpsDrop);
    shape::StandIn shadow(0x2b34c0, &Disp::PlaceShadow, &OpsShadow);
    shape::StandIn mark(0x2b1040, &Disp::MarkTiles, &OpsMark);
    shape::StandIn refresh(0x2aeb80, &Disp::RefreshLot, &OpsRefresh);
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 gen(seed * 2654435761u + rva);
        const OpsWorld w = DrawOps(gen);
        std::vector<Blob> outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginOps(w);
            ctx.Mark(side ? "ours" : "original");
            uint8_t *o = MakeOpsDisplay(w);
            auto &lots = *reinterpret_cast<nTSSG::LotEntryMap *>(o + 0x14);
            for (const OpsStep &s : w.steps) {
                // Arguments equal to the entry's live values (mode bits) or drawn; `shown` with junk upper bytes at times.
                const auto live = lots.find(s.key);
                const uint8_t *e = live != lots.end() ? reinterpret_cast<const uint8_t *>(&live->second) : nullptr;
                auto liveWord = [&](uint32_t off) { int32_t v; std::memcpy(&v, e + off, 4); return v; };
                uint32_t shown = s.mode & 4 && e ? e[0x20] : kFlagBytes[s.c % 3];
                if ((s.c >> 8 & 3) == 0) shown |= s.c & 0xffffff00u;
                uint32_t result = 0;
                switch (kind) {
                case opsMove: {
                    const int32_t x = s.mode & 1 && e ? liveWord(0x18) : kCoords[s.a % 6];
                    const int32_t y = s.mode & 2 && e ? liveWord(0x1c) : kCoords[s.b % 6];
                    result = (side ? moveU : moveO)(o, s.key, x, y, shown);
                    break;
                }
                case opsTurn: {
                    const int32_t turn = s.mode & 1 && e ? liveWord(0x24) : kCoords[s.a % 6];
                    result = (side ? turnU : turnO)(o, s.key, turn, shown);
                    break;
                }
                case opsRemove: result = (side ? removeU : removeO)(o, s.key); break;
                }
                Blob b = Take(result & 0xff);
                DumpWords(b, o, Disp::kSize, kDispKinds);
                DumpMaps(b, o);
                CaptureFakes(b);
                outcome[side].push_back(b);
            }
            DestroyDisplay(o);
        }
        ++ctx.cases;
        for (size_t i = 0; i < outcome[0].size(); ++i)
            if (!Same(ctx, outcome[0][i], outcome[1][i], "ops", seed)) return;
    }
}

} // namespace lotimplots_test

// MoveLot 0x2b1ec0, TurnLot 0x2b2700, RemoveLot 0x2b25a0: a display (map A of 0-6 lots, keys from INT_MIN, -7, -1, 0, 1,
// 2, 5, 100, INT_MAX; refs any of six fakes or null; m18 / m1c / m24 0, 1, -1, 5 or the top-bit values; m20, m28, mRectKept and
// the tiles flag 0, 1 or 0x80; the other bytes random; mNeighborhood and mNode a fake or null, m3d 0, 1 or 0x80) given 2-4 calls
// of one op, each on a lot of the map (3 in 4) or any key; MoveLot's / TurnLot's arguments the entry's live values (each
// alone or all three) or drawn, `shown` 0, 1, 0x80 with junk upper bytes at times. Stood in on both sides: PlaceLot
// 0x2b27e0, DropPart 0x2b26d0, PlaceShadow 0x2b34c0 (each logs the entry's key and its 16 words), MarkTiles 0x2b1040 (logs
// the lot, the value, the flag and, with the flag, the rectangle), RefreshLot 0x2aeb80 (logs the display and the
// entry). The refs' and mNode's slot 46 log their argument; the entry's destruction releases its refs (logged
// in order). Compared after each call: the result's low byte, the call log, the display's 24 words, map A node by node
// (key, colour, links, 16 words), map B's size, every fake.
DIFF_TEST(LotImposterDisplay_MoveLot, 0x2b1ec0) { RunOps(ctx, opsMove, 0x2b1ec0, 4000); }
DIFF_TEST(LotImposterDisplay_TurnLot, 0x2b2700) { RunOps(ctx, opsTurn, 0x2b2700, 3000); }
DIFF_TEST(LotImposterDisplay_RemoveLot, 0x2b25a0) { RunOps(ctx, opsRemove, 0x2b25a0, 4000); }

// ---- Load3D 0x2af430, Load2D 0x2af250, Reload2D 0x2b3520, the face's slots 5 (0x2b2010) and 6 (0x2b2000) ----

namespace lotimplots_test {

enum : unsigned { lApp = 0, lM54, lM54b, lState, lMapper, lView, lLot0 };
constexpr unsigned kLoadLots = 6;
static_assert(lLot0 + kLoadLots <= kFakes);
constexpr uint32_t kAppCell = 0x10cc288, kViewCell = 0x10cc2a8;

struct LoadWorld {
    unsigned held;       // mNeighborhood before: 0 none, 1 lM54, 2 lM54b
    unsigned given;      // the app's slot 6: the same three
    unsigned count;      // lots mNeighborhood lists
    unsigned list[8];    // which lot fakes, in order
    int32_t ids[kLoadLots];
    int32_t rects[kLoadLots][4];
    int32_t lotId;
    int found;           // slot 57: -1 none, else the lot fake
    uint32_t drawn;      // IsDrawnKind's eax
    uint64_t height;     // the found lot's slot 16 (st0)
    uint32_t turn;       // its slot 23 (eax, only al meant)
    bool mapper;
    int32_t area[4];
    uint8_t m3d;
    uint32_t m40, m44;
    // Reload2D
    uint8_t shown;
    uint32_t kind;
    bool viewLot;
    uint32_t arg; // Load3D's unused argument, the face's second
};
LoadWorld gLw;
uint8_t *gLoadDisplay = nullptr;
unsigned gListPos = 0;

uint32_t AppGive(Obj *, uint32_t *) // the app's slot 6: mNeighborhood (the display's 3D flag, height and turn logged at the call)
{
    uint32_t w[2];
    std::memcpy(w, gLoadDisplay + 0x40, 8);
    Ev(evLoadApp), Ev(gLoadDisplay[0x3d]), Ev(w[0]), Ev(w[1]);
    return gLw.given ? P(&F(gLw.given == 1 ? lM54 : lM54b)) : 0u;
}
uint32_t ListFirst(Obj *, uint32_t *)
{
    gListPos = 0;
    return gListPos < gLw.count ? P(&F(lLot0 + gLw.list[gListPos++])) : 0u;
}
uint32_t ListNext(Obj *, uint32_t *) { return gListPos < gLw.count ? P(&F(lLot0 + gLw.list[gListPos++])) : 0u; }
uint32_t LotRect(Obj *self, uint32_t *a) // a lot's slot 12 (&rect): all four words
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), self->value, 16);
    return 0;
}
uint32_t MapperArea(Obj *, uint32_t *a) // the mapper's slot 13 (&area)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gLw.area, 16);
    return 0;
}
double __fastcall LoadHeight(Obj *, void *) { return std::bit_cast<double>(gLw.height); } // the lot's slot 16 (st0)
uint32_t __fastcall StandDrawn(void *self, void *, void *object) // 0x2b2be0 (face slot 12)
{
    Ev(evLoadDrawn), Ev(Norm(P(self))), Ev(Norm(P(object)));
    return gLw.drawn;
}
uint32_t __fastcall StandAddLot(void *self, void *, void *lot) // 0x2ae460
{
    Ev(evLoadAdd), Ev(Norm(P(self))), Ev(Norm(P(lot)));
    return 0x5a5a5a01u;
}
void __fastcall StandClear(void *self, void *) { Ev(evLoadClear), Ev(Norm(P(self))); } // 0x2b24c0
void __fastcall StandLoad3D(void *self, void *, uint32_t arg) { Ev(evLoad3D), Ev(Norm(P(self))), Ev(arg); } // 0x2af430
void __fastcall StandLoad2D(void *self, void *, int32_t id) { Ev(evLoad2D), Ev(Norm(P(self))), Ev(uint32_t(id)); } // 0x2af250

LoadWorld DrawLoad(std::mt19937 &gen)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    static const int32_t kIdsBase[] = {0, -1, 5, INT32_MIN, INT32_MAX, 7};
    static const int32_t kEdge[] = {INT32_MIN, INT32_MAX, INT32_MIN + 1, INT32_MAX - 1};
    static const uint32_t kDrawn[] = {0, 1, 0xffffff00u, 0x5a5a5a01u};
    static const uint64_t kHeights[] = {0x7ff8000000000000ull, 0x7ff0000000000000ull, 0xfff0000000000000ull,
                                        0x8000000000000000ull, 0x47efffffe0000000ull, 0x3ff0000000000001ull};
    LoadWorld w{};
    w.held = draw(3), w.given = draw(4) == 0 ? 0 : draw(3);
    w.lotId = kIdsBase[draw(6)];
    w.found = draw(4) ? int(draw(kLoadLots)) : -1;
    w.drawn = kDrawn[draw(4)];
    w.height = draw(3) ? kHeights[draw(6)] : (uint64_t(gen()) << 32 | gen());
    w.turn = draw(2) ? draw(4) : gen();
    w.mapper = draw(5) != 0;
    // The area and the rectangles: small values around each other, the edges at times (the area's +-1 wraps).
    auto coord = [&] { return draw(6) == 0 ? kEdge[draw(4)] : int32_t(draw(9)) - 4; };
    for (int32_t &a : w.area) a = coord();
    if (draw(3) == 0) w.area[0] = -3, w.area[1] = -3, w.area[2] = 3, w.area[3] = 3;
    w.count = draw(9);
    for (unsigned i = 0; i < w.count; ++i) w.list[i] = draw(kLoadLots);
    for (unsigned i = 0; i < kLoadLots; ++i) {
        w.ids[i] = draw(3) == 0 ? w.lotId : kIdsBase[draw(6)];
        for (int32_t &r : w.rects[i]) r = coord();
        if (draw(2)) { // often inside the shrunk area, on its edge, or one past it (wrapping as the original's words do)
            auto by = [&](int32_t edge, int32_t sign) { return int32_t(uint32_t(edge) + uint32_t(sign * int32_t(draw(3)))); };
            w.rects[i][0] = by(w.area[0], 1), w.rects[i][1] = by(w.area[1], 1);
            w.rects[i][2] = by(w.area[2], -1), w.rects[i][3] = by(w.area[3], -1);
        }
        if (!w.mapper) w.ids[i] = w.lotId; // ORIGINAL-BUG: with no mapper the original's area is its stack garbage
    }
    w.m3d = kFlagBytes[draw(3)];
    w.m40 = gen(), w.m44 = gen();
    w.shown = kFlagBytes[draw(3)];
    w.kind = draw(3) ? 0xbea28c2u : draw(2) ? 0xbea28c3u : 0;
    w.viewLot = draw(4) != 0;
    w.arg = gen();
    return w;
}

uint8_t *BeginLoad(Globals &globals, const LoadWorld &w)
{
    ResetAll();
    gEv.reserve(1 << 12);
    gLw = w;
    gListPos = 0x7777;
    F(lApp).Set(6, "", 0u, &AppGive);
    for (unsigned m : {lM54, lM54b}) {
        F(m).Set(54, "", 0u, &ListFirst);
        F(m).Set(55, "", 0u, &ListNext);
        F(m).Set(57, "d", w.found < 0 ? 0u : P(&F(lLot0 + unsigned(w.found))));
    }
    F(lState).Set(37, "", w.mapper ? P(&F(lMapper)) : 0u);
    F(lMapper).Set(13, "x", 0u, &MapperArea);
    F(lView).Set(5, "", w.kind);
    F(lView).Set(9, "", w.viewLot ? P(&F(lLot0 + (w.lotId & 3))) : 0u);
    for (unsigned i = 0; i < kLoadLots; ++i) {
        Obj &lot = F(lLot0 + i);
        lot.Set(18, "", uint32_t(w.ids[i]));
        lot.Set(12, "x", 0u, &LotRect);
        std::memcpy(lot.value, w.rects[i], 16);
        lot.Values("dddd");
        lot.table[16] = reinterpret_cast<void *>(&LoadHeight);
        lot.Set(23, "", w.turn);
    }
    globals.Set(kAppCell, &F(lApp));
    globals.Set(kSgCell, &F(lState));
    globals.Set(kViewCell, &F(lView));

    uint8_t *o = static_cast<uint8_t *>(::operator new(Disp::kSize));
    std::memset(o, 0xc5, Disp::kSize);
    new (o) Disp();
    void *held = w.held ? &F(w.held == 1 ? lM54 : lM54b) : nullptr;
    std::memcpy(o + 0x54, &held, 4);
    o[0x3d] = w.m3d;
    o[0x24] = w.shown;
    std::memcpy(o + 0x40, &w.m40, 4);
    std::memcpy(o + 0x44, &w.m44, 4);
    AddRange(o, Disp::kSize, 0xd1000000u);
    gLoadDisplay = o;
    return o;
}

Blob EndLoad(uint8_t *o)
{
    Blob b = Take(0);
    DumpWords(b, o, Disp::kSize, kDispKinds);
    CaptureFakes(b);
    DestroyDisplay(o);
    return b;
}

enum LoadKind : unsigned { ldLoad3D, ldLoad2D, ldReload, ldFace5, ldFace6 };

// One load test: the call on a fresh display, then the call log, its words and every fake.
void RunLoad(difftest::Context &ctx, LoadKind kind, uint32_t rva, uint32_t seeds)
{
    using Arg1 = void(__thiscall *)(void *, uint32_t);
    using Arg0 = void(__thiscall *)(void *);
    using Arg2 = void(__thiscall *)(void *, uint32_t, uint32_t);
    AllocatorScope allocator;
    Globals globals;
    void *const *faceVt = nullptr;
    {
        Disp probe;
        std::memcpy(&faceVt, &probe.mFace, sizeof(faceVt));
    }
    shape::StandIn clear(0x2b24c0, &Disp::Clear, &StandClear);
    shape::StandIn addLot(0x2ae460, &Disp::AddLot, &StandAddLot);
    shape::StandIn drawn(0x2b2be0, shape::VirtualMemberCode(&Disp::Face::IsDrawnKind, faceVt), &StandDrawn);
    // The callers' tests stand in their callee on both sides.
    std::unique_ptr<shape::StandIn> load3D, load2D;
    if (kind == ldFace5) load3D = std::make_unique<shape::StandIn>(0x2af430, &Disp::Load3D, &StandLoad3D);
    if (kind == ldFace6 || kind == ldReload) load2D = std::make_unique<shape::StandIn>(0x2af250, &Disp::Load2D, &StandLoad2D);
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 gen(seed * 2654435761u + rva);
        const LoadWorld w = DrawLoad(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            uint8_t *o = BeginLoad(globals, w);
            ctx.Mark(side ? "ours" : "original");
            const uint32_t id = uint32_t(w.lotId);
            switch (kind) {
            case ldLoad3D:
                if (side == 0) ctx.Original<Arg1>(0x2af430)(o, w.arg);
                else reinterpret_cast<Disp *>(o)->Load3D(w.arg);
                break;
            case ldLoad2D:
                if (side == 0) ctx.Original<Arg1>(0x2af250)(o, id);
                else reinterpret_cast<Disp *>(o)->Load2D(w.lotId);
                break;
            case ldReload:
                if (side == 0) ctx.Original<Arg0>(0x2b3520)(o);
                else reinterpret_cast<Disp *>(o)->Reload2D();
                break;
            case ldFace5:
                if (side == 0) ctx.Original<Arg2>(0x2b2010)(o + 8, w.arg, ~w.arg);
                else reinterpret_cast<Arg2>(shape::VirtualMemberCode(&Disp::Face::Load3D, faceVt))(o + 8, w.arg, ~w.arg);
                break;
            case ldFace6:
                if (side == 0) ctx.Original<Arg1>(0x2b2000)(o + 8, id);
                else reinterpret_cast<Arg1>(shape::VirtualMemberCode(&Disp::Face::Load2D, faceVt))(o + 8, id);
                break;
            }
            outcome[side] = EndLoad(o);
        }
        ++ctx.cases;
        if (!Same(ctx, outcome[0], outcome[1], "load", seed)) return;
    }
}

} // namespace lotimplots_test

// Load3D 0x2af430, Load2D 0x2af250, Reload2D 0x2b3520 and the face's slots 5 / 6 (0x2b2010, the thunk 0x2b2000) on a
// fresh display (mNeighborhood none or one of two fakes, m3d 0 / 1 / 0x80, m40 / m44 random words, mShown 0 / 1 / 0x80). The app
// (cell 0x10cc288) gives mNeighborhood through slot 6 (none, the held one or the other; it logs the display's m3d, m40 and m44 at
// the call: their order against the assignment). mNeighborhood lists 0-8 lots (slots 54 / 55, repeats allowed); its slot 57 logs
// the id and gives one lot or none; IsDrawnKind 0x2b2be0 patched (logs, eax 0, 1 or with junk upper bytes); the lot's
// slot 16 a double in st0 (NaN, infinities, -0, past float range, near 1), slot 23 the turn (junk upper bytes at times),
// slot 18 its id (often the asked one), slot 12 writes its rectangle (around the area, its edges, the int32 edges). The
// state service (cell 0x10cc458) gives the mapper or none (slot 37); the mapper's slot 13 writes the area (the int32
// edges at times, so that its one-tile shrink wraps). With no mapper every listed lot has the asked id (the original's
// area is then uninitialised). Clear 0x2b24c0 and AddLot 0x2ae460 stood in on both sides (log; AddLot's eax
// carries junk upper bytes). Reload2D: the view (cell 0x10cc2a8) of kind 0xbea28c2 or others (slot 5) gives a lot or none
// (slot 9), Load2D stood in on both sides (logs the id); the face's slots: their callee stood in on both sides. Compared:
// the call log in order, the display's 24 words, every fake.
DIFF_TEST(LotImposterDisplay_Load3D, 0x2af430) { RunLoad(ctx, ldLoad3D, 0x2af430, 2000); }
DIFF_TEST(LotImposterDisplay_Load2D, 0x2af250) { RunLoad(ctx, ldLoad2D, 0x2af250, 8000); }
DIFF_TEST(LotImposterDisplay_Reload2D, 0x2b3520) { RunLoad(ctx, ldReload, 0x2b3520, 1500); }
DIFF_TEST(LotImposterDisplay_FaceLoad3D, 0x2b2010) { RunLoad(ctx, ldFace5, 0x2b2010, 300); }
DIFF_TEST(LotImposterDisplay_FaceLoad2D, 0x2b2000) { RunLoad(ctx, ldFace6, 0x2b2000, 300); }
