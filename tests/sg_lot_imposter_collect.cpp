// Differential tests for the lot imposter manager's wall and roof slice collection (lane 261111v, scenegraph row LT2b2b;
// src/sg/cLotImposterManager.h): CollectRoofSlices 0x365990, CollectWallSlices 0x365d40 and BuildWallMesh 0x3661a0.
//
// The world database (+0x18) is a logging fake: slot 36 the walls object (AddRef / Release logged), slot 39 the
// partitions (slot 40 the levels of a kind, slot 50 a pair's id). The levels (slots 1, 2, 11, 14, 15), their cells
// (slot 2: a ring's first piece), the wall pieces (13 Next, 34 IsSkipped, 35 / 36 the vertices) and the vertices (slot
// 5: the position, sometimes nudging the other vertex's position after the call) are logging fakes over a structure
// drawn per seed: null walls / levels, counts -1..4, null cells and rings, rings closing on their first piece or
// ending in null. The record's members are stood in on both sides (Build 0x3f6730, Height 0x3f6a80, Split 0x3f6d00)
// as are PlaceSlice 0x3632b0, ClearAtlases 0x369430, and the id tests 0x7ef660 / 0x7ef7b0; their answers come from one
// generator per side, reseeded alike, so they agree while the calls do. Each stand-in logs where its record lives
// (the caller's stack, the split vector's k-th element), the record's twenty words and its arguments; booleans come
// back with junk in the high bytes, heights as doubles near the slice height (one ulp of float either side, NaN,
// infinities). The ClearAtlases stand-in logs m140's size; the levels' Prepare sometimes moves +0xa4 (the slice count
// was read before it). Compared: the log, m140's records and capacity, the manager's other words and the heap blocks left.
//
// ImposterCollect_WallMesh (0x3661a0): both collections stood in (each appends 0-3 records with NaN-dense corners and
// coordinates, textures repeating or not, negative levels), AddHeight 0x363250 stood in, m038's builder a logging fake
// (slots 0, 1, 9, 11, 27, 28, 29, 34) that sometimes changes the current record's coordinates during the first coordinate
// call (the original read them all before) and drops the last record during an end-of-primitive call (it reads the
// count again). Materials are logged by text; positions by where they live in m140.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"

#include "hook/hooks.h"
#include "sg/cImposterSliceRecord.h"
#include "sg/cLotImposterManager.h"
#include "world/WorldCatalog.h"

#include <Windows.h>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace lotimpcollect_test {

using nTSSG::cImposterSliceRecord;
using nTSSG::cLotImposterManager;
using Mgr = cLotImposterManager;
using Rec = cImposterSliceRecord;
using Recs = std::vector<Rec>;
using Log = std::vector<uint32_t>;

Log gLog;
void L(uint32_t v) { gLog.push_back(v); }
uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }
float Fb(uint32_t b) { return std::bit_cast<float>(b); }

const uint32_t kFloatBits[] = {
    0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x3f000000, 0xbf000000, 0x3dcccccd, 0x7f800000, 0xff800000,
    0x7fc00000, 0xffc00000, 0x7fc12345, 0x7f800001, 0x00000001, 0x807fffff, 0x40200000, 0x4b000001, 0x7f7fffff,
    0x3fc00000, 0x3e800000, 0x3f400000, 0x3eaaaaab, 0x40400000, 0x00800000,
};
constexpr unsigned kFloatCount = sizeof(kFloatBits) / 4;
float AnyFloat(std::mt19937 &r)
{
    return r() % 3 ? Fb(kFloatBits[r() % kFloatCount]) : float(int32_t(r() % 2001) - 1000) / 8.0f;
}

bool IsStack(const void *p)
{
    const auto *tib = reinterpret_cast<const NT_TIB *>(NtCurrentTeb());
    return p >= tib->StackLimit && p < tib->StackBase;
}

uint8_t *gMgr;
Recs &M140() { return *reinterpret_cast<Recs *>(gMgr + 0x140); }
const Recs *gSplit; // the split vector the last Split stand-in filled
uint32_t Where(const void *p)
{
    const auto *b = static_cast<const uint8_t *>(p);
    if (gMgr) {
        const Recs &m = M140();
        if (!m.empty() && b >= reinterpret_cast<const uint8_t *>(m.data()) &&
            b < reinterpret_cast<const uint8_t *>(m.data() + m.size()))
            return 0x14000000u | uint32_t(b - reinterpret_cast<const uint8_t *>(m.data()));
    }
    if (gSplit && !gSplit->empty() && b >= reinterpret_cast<const uint8_t *>(gSplit->data()) &&
        b < reinterpret_cast<const uint8_t *>(gSplit->data() + gSplit->size()))
        return 0x59000000u | uint32_t(b - reinterpret_cast<const uint8_t *>(gSplit->data()));
    if (IsStack(p)) return 0x57ac;
    return p ? 0xbad : 0;
}
void LogRecord(const void *p)
{
    uint32_t w[20];
    std::memcpy(w, p, sizeof(w));
    for (uint32_t v : w) L(v);
}

void __fastcall BadSlot(void *, void *)
{
    std::fprintf(stderr, "collect test: an unexpected slot\n");
    std::abort();
}

// ---- the fakes ----
struct Obj {
    void **vt;
    uint32_t id;
};
struct Vertex : Obj {
    nTSWorld::WorldPoint at;
};
struct Piece : Obj {
    Vertex *start, *end;
    Piece *next;
};
struct Cell : Obj {
    Piece *rings[2];
};

void *gWorldVT[100], *gCountedVT[8], *gPartVT[64], *gLevelsVT[20], *gCellVT[4], *gPieceVT[40], *gVertexVT[8];
Obj gWorld, gWalls, gParts, gLevels;
Cell gCells[5];
Piece gPieces[40];
Vertex gVertices[80];
std::mt19937 gR; // the stand-ins' answers, reseeded alike per side

struct Script {
    bool noWalls, noLevels;
    int32_t count;
    int32_t a4, border, tile; // +0xa4, +0x150, +0x14c: SliceCount / SliceCountF
    unsigned startRecs, startCap;
    bool prepareMoves; // the levels' Prepare changes +0xa4 (the original read the slice count before it)
} gS;

uint32_t Junk() { return (gR() % 3 == 0) ? (gR() & 0xffffff00u) : 0; }

void *__fastcall WorldWalls(Obj *self, void *)
{
    L(0x36), L(self->id);
    return gS.noWalls ? nullptr : &gWalls;
}
void *__fastcall WorldParts(Obj *self, void *)
{
    L(0x39), L(self->id);
    return &gParts;
}
uint32_t __fastcall CountedAddRef(Obj *self, void *)
{
    L(0xadd), L(self->id);
    return 2;
}
uint32_t __fastcall CountedRelease(Obj *self, void *)
{
    L(0x8e1), L(self->id);
    return 1;
}
void *__fastcall PartLevels(Obj *self, void *, int32_t kind)
{
    L(0x40), L(self->id), L(uint32_t(kind));
    return gS.noLevels ? nullptr : &gLevels;
}
uint32_t __fastcall PartId(Obj *self, void *, const nTSWorld::WorldPoint *pair)
{
    L(0x50), L(self->id), L(IsStack(pair) ? 0x57ac : 0xbad);
    uint32_t w[6];
    std::memcpy(w, pair, sizeof(w));
    for (uint32_t v : w) L(v);
    return gR();
}
uint32_t __fastcall LevelsPrepare(Obj *self, void *)
{
    L(0x14), L(self->id);
    if (gS.prepareMoves && gMgr) {
        const int32_t a4 = gS.a4 + 3 * gS.tile;
        std::memcpy(gMgr + 0xa4, &a4, 4);
    }
    return gR();
}
int32_t __fastcall LevelsCount(Obj *self, void *)
{
    L(0x15), L(self->id);
    return gS.count;
}
void *__fastcall LevelsCell(Obj *self, void *, int32_t i)
{
    L(0x11), L(self->id), L(uint32_t(i));
    if (i < 0 || i >= 5) {
        std::fprintf(stderr, "collect test: cell %d asked\n", i);
        std::abort();
    }
    return gCells[i].id ? &gCells[i] : nullptr;
}
void *__fastcall CellRing(Cell *self, void *, int32_t ring)
{
    L(0x2), L(self->id), L(uint32_t(ring));
    if (ring != 0 && ring != 2) {
        std::fprintf(stderr, "collect test: ring %d asked\n", ring);
        std::abort();
    }
    return self->rings[ring / 2];
}
void *__fastcall PieceNext(Piece *self, void *)
{
    L(0x13), L(self->id);
    return self->next;
}
uint32_t __fastcall PieceSkipped(Piece *self, void *)
{
    L(0x34), L(self->id);
    return (gR() % 4 == 0 ? 1u : 0u) | Junk();
}
void *__fastcall PieceStart(Piece *self, void *)
{
    L(0x35), L(self->id);
    return self->start;
}
void *__fastcall PieceEnd(Piece *self, void *)
{
    L(0x3e), L(self->id);
    return self->end;
}
Vertex *gLastVertex;
const nTSWorld::WorldPoint *__fastcall VertexAt(Vertex *self, void *)
{
    L(0x5), L(self->id);
    // Sometimes the vertex answered before moves now: the caller copies both positions after both calls.
    if (gLastVertex && gR() % 3 == 0) gLastVertex->at.x += 1.0f, gLastVertex->at.level += 1;
    gLastVertex = self;
    return &self->at;
}

void SetupFakes()
{
    for (void *&s : gPartVT) s = reinterpret_cast<void *>(&BadSlot);
    for (void *&s : gWorldVT) s = reinterpret_cast<void *>(&BadSlot);
    for (void *&s : gCountedVT) s = reinterpret_cast<void *>(&BadSlot);
    for (void *&s : gLevelsVT) s = reinterpret_cast<void *>(&BadSlot);
    for (void *&s : gCellVT) s = reinterpret_cast<void *>(&BadSlot);
    for (void *&s : gPieceVT) s = reinterpret_cast<void *>(&BadSlot);
    for (void *&s : gVertexVT) s = reinterpret_cast<void *>(&BadSlot);
    gWorldVT[36] = reinterpret_cast<void *>(&WorldWalls);
    gWorldVT[39] = reinterpret_cast<void *>(&WorldParts);
    gCountedVT[1] = reinterpret_cast<void *>(&CountedAddRef);
    gCountedVT[2] = reinterpret_cast<void *>(&CountedRelease);
    gPartVT[40] = reinterpret_cast<void *>(&PartLevels);
    gPartVT[50] = reinterpret_cast<void *>(&PartId);
    gLevelsVT[1] = reinterpret_cast<void *>(&CountedAddRef);
    gLevelsVT[2] = reinterpret_cast<void *>(&CountedRelease);
    gLevelsVT[11] = reinterpret_cast<void *>(&LevelsCell);
    gLevelsVT[14] = reinterpret_cast<void *>(&LevelsPrepare);
    gLevelsVT[15] = reinterpret_cast<void *>(&LevelsCount);
    gCellVT[2] = reinterpret_cast<void *>(&CellRing);
    gPieceVT[13] = reinterpret_cast<void *>(&PieceNext);
    gPieceVT[34] = reinterpret_cast<void *>(&PieceSkipped);
    gPieceVT[35] = reinterpret_cast<void *>(&PieceStart);
    gPieceVT[36] = reinterpret_cast<void *>(&PieceEnd);
    gVertexVT[5] = reinterpret_cast<void *>(&VertexAt);
    gWorld = {gWorldVT, 0x3001};
    gWalls = {gCountedVT, 0x3002};
    gParts = {gPartVT, 0x3003};
    gLevels = {gLevelsVT, 0x3004};
}

// The structure: up to five cells with two rings each of 1-4 pieces.
void BuildWorld(std::mt19937 &r)
{
    unsigned piece = 0, vertex = 0;
    for (unsigned i = 0; i < 5; ++i) {
        Cell &c = gCells[i];
        c.vt = gCellVT;
        c.id = r() % 5 == 0 ? 0 : 0x4000 + i; // 0: null
        for (Piece *&ring : c.rings) {
            ring = nullptr;
            if (r() % 4 == 0) continue;
            const unsigned n = 1 + r() % 4;
            Piece *first = &gPieces[piece];
            for (unsigned k = 0; k < n; ++k) {
                Piece &p = gPieces[piece++];
                p.vt = gPieceVT;
                p.id = 0x5000 + piece;
                for (Vertex **v : {&p.start, &p.end}) {
                    Vertex &x = gVertices[vertex++];
                    x.vt = gVertexVT;
                    x.id = 0x6000 + vertex;
                    x.at = {AnyFloat(r), AnyFloat(r), int32_t(r() % 5) - 1};
                    *v = &x;
                }
                p.next = k + 1 < n ? &gPieces[piece] : (r() % 4 == 0 ? nullptr : first);
                if (k + 1 < n && r() % 10 == 0) p.next = nullptr; // a ring broken in the middle
            }
            ring = first;
        }
    }
}

// ---- the stand-ins ----
const double kHeightOffsets[] = {0.0, 1e-9, -1e-9, 1e-7, -1e-7, 0.5, -0.5, 1.0, 3.0, -100.0};
uint32_t gBuilds, gPlaces, gSplits;
void __fastcall StandClear(void *self, void *)
{
    L(0xc1ea), L(self == gMgr), L(uint32_t(M140().size())); // m140 is cleared after it
}
uint32_t __fastcall StandBuild(void *self, void *, void *wall, void *walls, int32_t maxColumns)
{
    L(0x6730), L(Where(self)), L(static_cast<Obj *>(wall)->id), L(walls == &gWalls), L(uint32_t(maxColumns));
    LogRecord(self);
    ++gBuilds;
    const uint32_t answer = (gR() % 5 == 0 ? 0u : 1u) | Junk();
    // Build writes the corners, the columns, the angle and the level (Begin / Extend); the texture and its
    // coordinates stay as the constructor left them.
    auto *rec = static_cast<Rec *>(self);
    float *corners = &rec->mTopStart.x;
    for (int k = 0; k < 12; ++k) corners[k] = AnyFloat(gR);
    rec->mColumns = int32_t(gR() % 6);
    rec->mAngle = AnyFloat(gR);
    rec->mLevel = int32_t(gR() % 4) - 1;
    return answer;
}
float gMaxHeight;
double __fastcall StandHeight(const void *self, void *)
{
    L(0x6a80), L(Where(self));
    LogRecord(self);
    switch (gR() % 8) {
    case 0: return std::bit_cast<double>(0x7ff8000000000000ull | gR());
    case 1: return gR() % 2 ? HUGE_VAL : -HUGE_VAL;
    case 2: return double(std::nextafter(gMaxHeight, HUGE_VALF)); // one float ulp above
    case 3: return double(std::nextafter(gMaxHeight, -HUGE_VALF));
    default: return double(gMaxHeight) + kHeightOffsets[gR() % 10];
    }
}
void __fastcall StandSplit(const void *self, void *, float rowHeight, Recs *out)
{
    L(0x6d00), L(Where(self)), L(Bits(rowHeight)), L(IsStack(out) ? 0x57ac : 0xbad), L(out->empty()),
        L(out->capacity() == 0);
    LogRecord(self);
    ++gSplits;
    const unsigned n = gR() % 4;
    for (unsigned k = 0; k < n; ++k) {
        Rec piece = *static_cast<const Rec *>(self);
        piece.mBottomStart.height = float(k) * rowHeight;
        piece.mTopStart.height = float(k + 1) * rowHeight;
        out->push_back(piece);
    }
    gSplit = out;
}
const int32_t kTextures[] = {-1, 0, 1, 2, -2, 7, int32_t(0x80000000), 0};
void __fastcall StandPlace(void *self, void *, void *record)
{
    L(0x32b0), L(self == gMgr), L(Where(record));
    LogRecord(record);
    ++gPlaces;
    auto *rec = static_cast<Rec *>(record);
    rec->mTexture = kTextures[gR() % 8];
    if (rec->mTexture >= 0) rec->mU0 = AnyFloat(gR), rec->mV0 = AnyFloat(gR), rec->mU1 = AnyFloat(gR), rec->mV1 = AnyFloat(gR);
}
uint32_t __cdecl StandFlag(const uint32_t *id)
{
    L(0xf660), L(IsStack(id) ? 0x57ac : 0xbad), L(*id);
    return (gR() % 5 == 0 ? 1u : 0u) | Junk();
}
uint32_t __cdecl StandKind3(const uint32_t *id)
{
    L(0xf7b0), L(IsStack(id) ? 0x57ac : 0xbad), L(*id);
    return (gR() % 5 == 0 ? 1u : 0u) | Junk();
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

void FillRecord(Rec &rec, std::mt19937 &r)
{
    auto *w = reinterpret_cast<uint32_t *>(&rec);
    for (int k = 0; k < 20; ++k) w[k] = r() % 2 ? kFloatBits[r() % kFloatCount] : r();
}

uint8_t *BuildManager(std::mt19937 &r)
{
    auto *o = static_cast<uint8_t *>(::operator new(Mgr::kSize));
    std::memset(o, 0xc5, Mgr::kSize);
    auto *m = new (o + 0x140) Recs();
    m->reserve(gS.startCap);
    for (unsigned i = 0; i < gS.startRecs; ++i) FillRecord(m->emplace_back(), r);
    const void *world = &gWorld;
    std::memcpy(o + 0x18, &world, 4);
    std::memcpy(o + 0xa4, &gS.a4, 4);
    std::memcpy(o + 0x14c, &gS.tile, 4);
    std::memcpy(o + 0x150, &gS.border, 4);
    return o;
}
void DumpManager(const uint8_t *o)
{
    L(0xd0e);
    for (uint32_t k = 0; k < Mgr::kSize; k += 4) {
        if (k >= 0x140 && k < 0x14c) continue;
        uint32_t w;
        std::memcpy(&w, o + k, 4);
        L(w);
    }
    const Recs &m = *reinterpret_cast<const Recs *>(o + 0x140);
    L(uint32_t(m.size())), L(uint32_t(m.capacity()));
    for (const Rec &rec : m) LogRecord(&rec);
}
void FreeManager(uint8_t *o)
{
    std::destroy_at(reinterpret_cast<Recs *>(o + 0x140));
    ::operator delete(o);
}

bool Compare(difftest::Context &ctx, const char *what, uint32_t seed, const Log (&logs)[2])
{
    ++ctx.cases;
    if (logs[0] == logs[1]) return true;
    size_t k = 0;
    while (k < logs[0].size() && k < logs[1].size() && logs[0][k] == logs[1][k]) ++k;
    ctx.Fail("%s seed %u: the logs differ at word %zu of %zu / %zu (original %08x, ours %08x)", what, seed, k,
             logs[0].size(), logs[1].size(), k < logs[0].size() ? logs[0][k] : 0u, k < logs[1].size() ? logs[1][k] : 0u);
    // The words before and after, to place the difference in the log.
    for (int side = 0; side < 2; ++side) {
        std::fprintf(stderr, "  %s:", side ? "ours" : "orig");
        for (size_t j = k > 24 ? k - 24 : 0; j < k + 8 && j < logs[side].size(); ++j) std::fprintf(stderr, " %x", logs[side][j]);
        std::fprintf(stderr, "\n");
    }
    return false;
}

using Fn = void(__thiscall *)(void *);

// One collection test: kind 7 (0x365990) or 10 (0x365d40).
void RunCollect(difftest::Context &ctx, uint32_t rva, Fn ours)
{
    gLog.reserve(1u << 20);
    SetupFakes();
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn clear{0x369430u, &Mgr::ClearAtlases, &StandClear};
    shape::StandIn build{0x3f6730u, &Rec::Build, &StandBuild};
    shape::StandIn height{0x3f6a80u, &Rec::Height, &StandHeight};
    shape::StandIn split{0x3f6d00u, &Rec::Split, &StandSplit};
    shape::StandIn place{0x3632b0u, &Mgr::PlaceSlice, &StandPlace};
    shape::StandIn flag{0x7ef660u, &worldcatalog::DividesRoomKind1, &StandFlag};
    shape::StandIn kind3{0x7ef7b0u, &worldcatalog::IsKind3, &StandKind3};
    const Fn orig = ctx.Original<Fn>(rva);
    static const int32_t kCounts[] = {-1, 0, 1, 2, 3, 4, 5, 5, 4, 3};
    int kept = 0, splits = 0, none = 0;
    for (uint32_t seed = 0; seed < 2500; ++seed) {
        std::mt19937 r(seed * 2654435761u + rva);
        gS = {};
        gS.noWalls = r() % 10 == 0;
        gS.noLevels = r() % 10 == 0;
        gS.count = kCounts[r() % 10];
        gS.a4 = int32_t(8 + r() % 64);
        gS.border = int32_t(r() % 4);
        gS.tile = int32_t(1 + r() % 8);
        gS.startRecs = r() % 4;
        gS.startCap = gS.startRecs + r() % 3;
        gS.prepareMoves = r() % 3 == 0;
        gMaxHeight = float((gS.a4 - 2 * gS.border) / gS.tile);
        BuildWorld(r);
        Vertex vertices[80]; // VertexAt moves vertices: each side starts from the same world
        std::memcpy(vertices, gVertices, sizeof(vertices));
        const uint32_t answers = r(), fill = r();
        Log logs[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            gR.seed(answers);
            gBuilds = gPlaces = gSplits = 0;
            gSplit = nullptr;
            gLastVertex = nullptr;
            std::memcpy(gVertices, vertices, sizeof(vertices));
            std::mt19937 rf(fill);
            difftest::AllocationCounter counter;
            uint8_t *o = BuildManager(rf);
            gMgr = o;
            (side ? ours : orig)(o);
            {
                difftest::NotCounted bookkeeping;
                gSplit = nullptr;
                L(0xe0d), L(gBuilds), L(gPlaces), L(gSplits);
                DumpManager(o);
                logs[side] = gLog;
            }
            if (side == 0) {
                const size_t n = M140().size();
                (gSplits ? splits : n ? kept : none)++;
            }
            gMgr = nullptr;
            FreeManager(o);
            blocks[side] = counter.Blocks();
        }
        if (!Compare(ctx, "collect", seed, logs) && ctx.failures.size() >= 6) return;
        if (blocks[0] != blocks[1]) ctx.Fail("seed %u: heap blocks left %lld vs %lld", seed, blocks[0], blocks[1]);
    }
    if (kept < 150 || splits < 300 || none < 100) ctx.Fail("coverage: kept %d, split %d, none %d", kept, splits, none);
}

} // namespace lotimpcollect_test

using namespace lotimpcollect_test;

DIFF_TEST(ImposterCollect_Roofs, 0x365990)
{
    RunCollect(ctx, 0x365990, reinterpret_cast<Fn>(MemberAddress<&Mgr::CollectRoofSlices>()));
}

DIFF_TEST(ImposterCollect_Walls, 0x365d40)
{
    RunCollect(ctx, 0x365d40, reinterpret_cast<Fn>(MemberAddress<&Mgr::CollectWallSlices>()));
}

namespace lotimpcollect_test {

// ---- BuildWallMesh: the builder and the two collections ----
void *gBuilderVT[40];
Obj gBuilder;
struct MeshScript {
    int32_t changeUvAt;   // the AddUv call (counting from 0) during which the current record's coordinates change
    int32_t dropAt;       // the EndPrimitive call during which m140 loses its last record
    const Rec *current;   // the record of the last AddPosition call
} gM;
uint32_t gUvCalls, gEndCalls, gIndexCalls;
const int32_t *gFirstIndices;

void LogText(const char *s)
{
    const size_t n = std::strlen(s);
    L(uint32_t(n));
    for (size_t k = 0; k < n; ++k) L(uint8_t(s[k]));
}
uint32_t __fastcall BBegin(Obj *self, void *, int32_t stage)
{
    L(0xb0), L(self->id), L(uint32_t(stage));
    return 0x5a5a5a5a;
}
uint32_t __fastcall BEnd(Obj *self, void *)
{
    L(0xb1), L(self->id);
    return 0x5a5a5a5a;
}
uint32_t __fastcall BPosition(Obj *self, void *, const float *p)
{
    L(0xb9), L(self->id), L(Where(p));
    for (int k = 0; k < 3; ++k) L(Bits(p[k]));
    const uint32_t at = Where(p);
    if ((at >> 24) == 0x14) gM.current = &M140()[(at & 0xffffff) / sizeof(Rec)];
    return 0x5a5a5a5a;
}
uint32_t __fastcall BNormal(Obj *self, void *, const float *p)
{
    L(0xba), L(self->id), L(IsStack(p) ? 0x57ac : 0xbad);
    for (int k = 0; k < 3; ++k) L(Bits(p[k]));
    return 0x5a5a5a5a;
}
uint32_t __fastcall BUv(Obj *self, void *, const float *uv, int32_t set)
{
    L(0xbb), L(self->id), L(IsStack(uv) ? 0x57ac : 0xbad), L(Bits(uv[0])), L(Bits(uv[1])), L(uint32_t(set));
    if (int32_t(gUvCalls++) == gM.changeUvAt && gM.current) {
        Rec *rec = const_cast<Rec *>(gM.current);
        rec->mU0 = 101.0f, rec->mV0 = 102.0f, rec->mU1 = 103.0f, rec->mV1 = 104.0f;
    }
    return 0x5a5a5a5a;
}
uint32_t __fastcall BMaterial(Obj *self, void *, const char *name)
{
    L(0xbe), L(self->id), L(IsStack(name) ? 0x57ac : 0);
    LogText(name);
    return 0x5a5a5a5a;
}
uint32_t __fastcall BBeginPrim(Obj *self, void *)
{
    L(0xbc), L(self->id);
    return 0x5a5a5a5a;
}
uint32_t __fastcall BEndPrim(Obj *self, void *)
{
    L(0xbd), L(self->id);
    if (gMgr && int32_t(gEndCalls) == gM.dropAt && !M140().empty()) M140().pop_back();
    ++gEndCalls;
    return 0x5a5a5a5a;
}
uint32_t __fastcall BPrimitive(Obj *self, void *, uint32_t type, uint32_t count, const int32_t *indices, int32_t base)
{
    L(0xbf), L(self->id), L(type), L(count), L(IsStack(indices) ? 0x57ac : 0xbad);
    if (!gIndexCalls++) gFirstIndices = indices;
    L(indices == gFirstIndices);
    for (int k = 0; k < 4; ++k) L(uint32_t(indices[k]));
    L(uint32_t(base));
    return 0x5a5a5a5a;
}

const int32_t kMeshTextures[] = {0, 0, 1, 1, 2, -1, -5, int32_t(0x80000000), 0x7fffffff, 12345678, 3, 0};
const int32_t kLevels[] = {-1, 0, 1, -100, int32_t(0x80000000), 2};
std::mt19937 gFill;
unsigned gRoofsAdd, gWallsAdd;
void Append(unsigned n)
{
    for (unsigned k = 0; k < n; ++k) {
        Rec rec;
        FillRecord(rec, gFill);
        rec.mTexture = kMeshTextures[gFill() % 12];
        rec.mLevel = kLevels[gFill() % 6];
        for (float *f : {&rec.mU0, &rec.mV0, &rec.mU1, &rec.mV1}) *f = AnyFloat(gFill);
        M140().push_back(rec);
    }
}
void __fastcall StandRoofs(void *self, void *)
{
    L(0x5990), L(self == gMgr), L(uint32_t(M140().size()));
    M140().clear();
    Append(gRoofsAdd);
}
void __fastcall StandWalls(void *self, void *)
{
    L(0x5d40), L(self == gMgr), L(uint32_t(M140().size()));
    Append(gWallsAdd);
}
void __fastcall StandAddHeight(void *self, void *, const float *p, uint32_t given)
{
    L(0x3250), L(self == gMgr), L(Where(p)), L(given & 0xff);
    for (int k = 0; k < 3; ++k) L(Bits(p[k]));
}

} // namespace lotimpcollect_test

DIFF_TEST(ImposterCollect_WallMesh, 0x3661a0)
{
    gLog.reserve(1u << 20);
    for (void *&s : gBuilderVT) s = reinterpret_cast<void *>(&BadSlot);
    gBuilderVT[0] = reinterpret_cast<void *>(&BBegin);
    gBuilderVT[1] = reinterpret_cast<void *>(&BEnd);
    gBuilderVT[9] = reinterpret_cast<void *>(&BPosition);
    gBuilderVT[10] = reinterpret_cast<void *>(&BNormal);
    gBuilderVT[11] = reinterpret_cast<void *>(&BUv);
    gBuilderVT[27] = reinterpret_cast<void *>(&BMaterial);
    gBuilderVT[28] = reinterpret_cast<void *>(&BBeginPrim);
    gBuilderVT[29] = reinterpret_cast<void *>(&BEndPrim);
    gBuilderVT[34] = reinterpret_cast<void *>(&BPrimitive);
    gBuilder = {gBuilderVT, 0x7001};
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn roofs{0x365990u, &Mgr::CollectRoofSlices, &StandRoofs};
    shape::StandIn walls{0x365d40u, &Mgr::CollectWallSlices, &StandWalls};
    shape::StandIn heights{0x363250u, &Mgr::AddHeight, &StandAddHeight};
    const Fn orig = ctx.Original<Fn>(0x3661a0);
    const Fn ours = reinterpret_cast<Fn>(MemberAddress<&Mgr::BuildWallMesh>());
    int empty = 0, quads = 0, changed = 0, dropped = 0;
    for (uint32_t seed = 0; seed < 2500; ++seed) {
        std::mt19937 r(seed * 2246822519u + 0x3661a0u);
        gRoofsAdd = r() % 4;
        gWallsAdd = r() % 4;
        if (r() % 6 == 0) gRoofsAdd = gWallsAdd = 0;
        gM = {};
        gM.changeUvAt = r() % 3 == 0 ? int32_t(r() % 12) : -1;
        gM.dropAt = r() % 3 == 0 ? int32_t(r() % 4) : -1;
        const uint32_t fill = r();
        Log logs[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            gFill.seed(fill);
            gUvCalls = gEndCalls = gIndexCalls = 0;
            gFirstIndices = nullptr;
            gM.current = nullptr;
            difftest::AllocationCounter counter;
            auto *o = static_cast<uint8_t *>(::operator new(Mgr::kSize));
            std::memset(o, 0xc5, Mgr::kSize);
            new (o + 0x140) Recs();
            const void *builder = &gBuilder;
            std::memcpy(o + 0x38, &builder, 4);
            gMgr = o;
            (side ? ours : orig)(o);
            {
                difftest::NotCounted bookkeeping;
                L(0xe0d), L(gUvCalls), L(gEndCalls);
                DumpManager(o);
                logs[side] = gLog;
            }
            if (side == 0) {
                if (!gEndCalls) ++empty;
                else ++quads;
                if (gM.changeUvAt >= 0 && int32_t(gUvCalls) > gM.changeUvAt) ++changed;
                if (gM.dropAt >= 0 && int32_t(gEndCalls) > gM.dropAt) ++dropped;
            }
            gMgr = nullptr;
            FreeManager(o);
            blocks[side] = counter.Blocks();
        }
        if (!Compare(ctx, "wall mesh", seed, logs) && ctx.failures.size() >= 6) return;
        if (blocks[0] != blocks[1]) ctx.Fail("seed %u: heap blocks left %lld vs %lld", seed, blocks[0], blocks[1]);
    }
    if (empty < 200 || quads < 1000 || changed < 200 || dropped < 200)
        ctx.Fail("coverage: empty %d, quads %d, coordinates changed %d, dropped %d", empty, quads, changed, dropped);
}
