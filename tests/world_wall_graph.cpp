// nTSWorld::cWallGraph (lane 261207e, WL-2a) against the original, through the lotfx fixture (tests/lotfx.h) and the
// room manager it keeps faces with (both real: the original manager with the original graph, ours with ours).
//
// World_WallGraph: per seed, a planted world (our cWorldDB over a random lot), a room manager (Init over the lot with a
// border of one, a random partition kind) and a graph from the original factory 0x806a30 or ours (a quarter of the seeds:
// the hooked constructor 0x805650 on memory of our own), Init over the lot (origin 0 or the lot's corner less one) and,
// for three seeds in four, attached to the manager. Then the same random operations through the vtables: AddWall (unit
// walls along the axes and diagonals, a few at other angles, often from a vertex the graph has), RemoveWall,
// FindVertex, FindWall, CheckRooms (both ways), ClearFlags, ShiftLevels, Reset (then Init again or not),
// SetRoomManager, AnyWallCrosses, AnyWallNear, WallInRect, VisibleWalls, Validate, QueryInterface, AddRef / Release, and
// Write followed by Read into a new graph (the stream's version 1, 2 or 3 as written, or a rejected one). After each:
// the answer and outputs, every member of the graph (counts, ids, origins, name, the grid's bits, every vertex's id,
// position and edge count, every face's id, every wall's four edges as labels: origin vertex or face, Onext as wall and
// edge, flag) and of the manager, and the call log (the stand-ins, the world). The final Release's freed block sizes too.
//
// Stand-ins (both sides call the same): 0x7f2340 (the room behind a wall: the manager's RoomAt at the segment's left
// quarter) and 0x7e2db0 (the wall at a point: a unit wall at the point's tile, or none), the world-lot functions WL has not
// replaced; and the CRT's rand (0x83c90a, library code), as the room-manager test.
//
// Narrowing (docs/verification.md): what the game keeps true and neither side checks.
//  - The room manager's own narrowings (tests/world_room_manager.cpp): every wall's quarters lie on the lot, on one of
//    the manager's levels; walls end on the lot's inner corners, so each side's quarter is a lot tile.
//  - Lots are planted at ground level (the fixture's Plant does not take a lot over level 0); the graph's own origin
//    may start a level up.
//  - A wall is not added twice (either way round), nor across another wall (a proper crossing, or a collinear overlap
//    past a shared end): the game's wall code adds a wall where there is none, split at every wall it meets.
//  - Reset also Inits the manager again in most cases (seven in eight), as the game's lot reload does both: a manager
//    left with rooms the graph no longer has a face for sends CheckRooms through a null face in both.
//  - The run ends at a dangling link (a wall end on no vertex or a deleted one, or an Onext to a deleted wall's
//    edge): both sides reach it alike by removing a wall of a closed triangle, and later steps would read freed memory.
//  - FindVertex probes a few ulps off a vertex both ways: a nudge up lands the sorted search past it in both, so it
//    misses; nothing is skipped for that.
//  - The name SetRoomManager builds is appended to (ORIGINAL-BUG in cWallGraph.cpp); compared as the original does.
//  - Walls lie on levels both grids have; ShiftLevels runs on a graph without walls (its walls' levels move with the
//    world's level change elsewhere) and moves fewer levels than the grid has.
//  - Validate runs on a graph without vertices (ORIGINAL-BUG in cWallGraph.cpp: the original walks faces by the vertex
//    count from a face's first edge, which no face has; with any vertex it reads a null edge).
//  - VisibleWalls runs on one of the grid's levels. On a grid at x = y = 0 the lights and target are anywhere; with a
//    non-zero origin (1 here) they keep a tile inside the box whose absolute index x * sizeY + y stays on the visited
//    vector (ORIGINAL-BUG in cWallGraph.cpp: the original indexes the tiles without the origin and writes past the
//    vector otherwise). Tiles past sizeY in y still alias onto the next column, as in the original, and are compared.
//  - Read runs on a new graph with a grid (Init), as the game's load does: the ORIGINAL-BUG leak of vertices and sections
//    already in the graph never arises, and version 2 keeps the grid's own sizes. Versions 1 and 2 (no origin, or no
//    sizes, in the stream) are read only into a graph over the writer's own box; a different box is version 3.
//  - After any step leaves a wall side on no face (CheckRooms(true) with a room the graph has no face for), the run
//    ends: CheckRooms, MergeFaces and Write read the face unchecked in both.
//  - Write and VisibleWalls run with a grid; the partition kind is 0..2 (SetRoomManager names it from a table of four).
//  - IsOutsideOrientation's ORIGINAL-BUG branch (a quarter no wall gives) is unreachable; nothing is skipped for it.
//  - The general crossing's normal z is compared as a value: the original's turned normal has -0.0 there, ours 0.0,
//    and no caller tests the sign of a zero (everything else is compared bit for bit).
#include "lotfx.h"
#include "world_grid_fx.h"

#include "code_patch.h"
#include "free_recorder.h"
#include "world/WorldTileRects.h"
#include "world/WorldWallSnap.h"
#include "world/cRoomManager.h"
#include "world/cWallGraph.h"
#include "world/WorldStructureQueries.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <utility>
#include <vector>

namespace {

using nTSWorld::cIWallEdge;
using nTSWorld::cIWallSection;
using nTSWorld::cIWallVertex;
using nTSWorld::cRoomManager;
using nTSWorld::cWallGraph;
using nTSWorld::RoomIDGrid;
using nTSWorld::TileQuadrant;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::P;
using Graph = cWallGraph;
using Manager = cRoomManager;

enum : unsigned { kPersist = lotfx::kFirstFree };
static_assert(uint32_t(kPersist) < uint32_t(svcfx::kFakes), "fits");
constexpr uint32_t kGraphTag = 0x67000000, kManagerTag = 0x6d000000, kReadTag = 0x68000000;
constexpr uint32_t kPersistCell = 0x10faf6c;
constexpr uint32_t evStep = 0x81, evRoomBehind = 0x82, evWallAt = 0x83, evWrite = 0x84, evRead = 0x85;

void *gManagerFace = nullptr; // the side's manager, for the stand-ins
int32_t gStandLevel = 0;      // the level the wall-at-point stand-in answers on

template <class T> uint32_t Bits(T v)
{
    static_assert(sizeof(T) == 4);
    uint32_t u;
    std::memcpy(&u, &v, 4);
    return u;
}

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

int __cdecl StandRand() { return std::rand(); }

// 0x7f2340 (__cdecl): the room on the left of the segment: the manager's room at the segment's quarter.
uint32_t __cdecl StandRoomBehindWall(const float *segment, int32_t kind)
{
    Ev(evRoomBehind);
    for (int i = 0; i < 6; ++i) Ev(Bits(segment[i]));
    Ev(uint32_t(kind));
    TileQuadrant q{};
    worldrect::SegmentToQuadrants(&q, segment);
    return uint16_t(Slot<int16_t>(gManagerFace, 14, static_cast<const TileQuadrant *>(&q), false));
}

// 0x7e2db0 (__cdecl): the wall through a point: a unit wall along x at the point's tile (on gStandLevel), or none.
bool __cdecl StandWallAtPoint(const float *point, float *out)
{
    Ev(evWallAt);
    for (int i = 0; i < 3; ++i) Ev(Bits(point[i]));
    const uint32_t h = Bits(point[0]) * 2654435761u ^ Bits(point[1]) * 40503u;
    if (h % 4 == 0) return false;
    const float x = std::floor(point[0]), y = std::floor(point[1]);
    const bool flip = (h >> 8) % 2 != 0;
    out[0] = flip ? x + 1.0f : x;
    out[1] = y;
    std::memcpy(&out[2], &gStandLevel, 4);
    out[3] = flip ? x : x + 1.0f;
    out[4] = y;
    std::memcpy(&out[5], &gStandLevel, 4);
    return true;
}

lotfx::Lot BuildSide(uint32_t seed, svcfx::Globals &cells)
{
    std::srand(seed);
    lotfx::Build();
    lotfx::World::Wire();
    cells.Set(kPersistCell, &lotfx::F(kPersist));
    for (uint32_t id : Manager::kRoomMessage) svcfx::DeclareMessage(id, "d---");
    svcfx::DeclareMessage(0, "d---");
    lotfx::Lot lot;
    lot.minX = 1 + int32_t(seed % 2);
    lot.minY = 1 + int32_t(seed / 2 % 2);
    lot.maxX = lot.minX + 2 + int32_t(seed / 4 % 3);
    lot.maxY = lot.minY + 2 + int32_t(seed / 12 % 3);
    lot.minLevel = 0; // the fixture plants ground-level lots
    lot.maxLevel = int32_t(seed / 36 % 3);
    return lot;
}

void Quadrant(Blob &b, const TileQuadrant &q)
{
    b.push_back(uint32_t(q.x));
    b.push_back(uint32_t(q.y));
    b.push_back(uint32_t(q.level));
    b.push_back(q.quadrant);
}

void DumpManager(Blob &b, const Manager *m)
{
    b.push_back(m->mRefCount);
    const RoomIDGrid *grid = m->mGrid.Get();
    b.push_back(grid != nullptr);
    if (grid)
        for (const auto &tile : grid->mData)
            for (int16_t id : tile.segment) b.push_back(uint16_t(id));
    b.push_back(uint32_t(m->mPending.size()));
    std::vector<std::pair<int16_t, const std::vector<TileQuadrant> *>> rooms;
    for (const auto &[id, tiles] : m->mQuadrants) rooms.emplace_back(id, &tiles);
    std::sort(rooms.begin(), rooms.end(), [](const auto &x, const auto &y) { return x.first < y.first; });
    b.push_back(uint32_t(rooms.size()));
    for (const auto &[id, tiles] : rooms) {
        b.push_back(uint16_t(id));
        b.push_back(uint32_t(tiles->size()));
        for (const TileQuadrant &q : *tiles) Quadrant(b, q);
    }
    b.push_back(uint32_t(m->mDirty.size()));
    for (int16_t id : m->mDirty) b.push_back(uint16_t(id));
}

// A vertex or face as a label: which list holds it and its id.
uint32_t VertexLabel(const Graph *g, cIWallVertex *v)
{
    if (!v) return 0;
    if (std::find(g->mVertices.begin(), g->mVertices.end(), v) != g->mVertices.end()) return 0x10000u | uint16_t(v->Id());
    if (std::find(g->mFaces.begin(), g->mFaces.end(), v) != g->mFaces.end()) return 0x20000u | uint16_t(v->Id());
    return 0xbad0000u;
}
// An edge as a label: its wall's id and its index in the wall.
uint32_t EdgeLabel(const Graph *g, cIWallEdge *e)
{
    if (!e) return 0;
    // Found among the live walls' edges, so a deleted one is never read.
    for (cIWallSection *section : g->mSections)
        for (uint32_t i = 0; i < 4; ++i)
            if (section->EdgeAt(i) == e) return 0x30000u | uint32_t(section->Id()) << 2 | i;
    return 0xbad0000u;
}

void DumpGraph(Blob &b, Graph *g)
{
    void *const face = static_cast<nTSWorld::cIWallGraph *>(g);
    b.push_back(g->mRefCount);
    b.push_back(Slot<uint32_t>(face, 15));
    b.push_back(Slot<uint32_t>(face, 16));
    b.push_back(Slot<uint32_t>(face, 18));
    b.push_back(uint32_t(g->mNextVertexId));
    b.push_back(uint32_t(g->mNextSectionId));
    b.push_back(gridfx::Hash(g->mName.mString));
    b.push_back(uint32_t(g->mOriginX));
    b.push_back(uint32_t(g->mOriginY));
    b.push_back(uint32_t(g->mOriginZ));
    const nTSWorld::WallTileGrid *grid = g->mGrid.Get();
    b.push_back(grid != nullptr);
    if (grid) {
        b.push_back(grid->mRefCount);
        b.push_back(uint32_t(grid->mSizeX));
        b.push_back(uint32_t(grid->mSizeY));
        b.push_back(uint32_t(grid->mSizeZ));
        b.push_back(uint32_t(grid->mData.size()));
        for (const auto &tile : grid->mData) b.push_back(tile.bits);
    }
    for (cIWallVertex *v : g->mVertices) {
        b.push_back(uint32_t(v->Id()));
        const float *p = v->Position();
        for (int i = 0; i < 3; ++i) b.push_back(Bits(p[i]));
        b.push_back(uint32_t(v->EdgeCount()));
        b.push_back(EdgeLabel(g, v->FirstEdge()));
    }
    for (cIWallVertex *f : g->mFaces) {
        b.push_back(uint32_t(f->Id()));
        b.push_back(uint32_t(f->EdgeCount()));
    }
    for (cIWallSection *s : g->mSections) {
        b.push_back(uint32_t(s->Id()));
        for (uint32_t i = 0; i < 4; ++i) {
            cIWallEdge *e = s->EdgeAt(i);
            b.push_back(VertexLabel(g, e->Vertex()));
            b.push_back(EdgeLabel(g, e->Onext()));
            b.push_back(e->Flag());
        }
    }
}

// A wall side with no face (CheckRooms(true) with a room the graph has no face for).
bool HasNullFace(const Graph *g)
{
    for (cIWallSection *s : g->mSections)
        if (!s->EdgeAt(1)->Vertex() || !s->EdgeAt(3)->Vertex()) return true;
    return false;
}

// A wall end on no vertex or on one the graph has deleted, or an edge whose Onext is a deleted wall's. Both sides
// reach it alike by removing a wall of a closed triangle; later steps would read freed memory.
bool HasDanglingLink(const Graph *g)
{
    for (cIWallSection *s : g->mSections)
        for (uint32_t i = 0; i < 4; ++i) {
            const uint32_t v = VertexLabel(g, s->EdgeAt(i)->Vertex());
            if (v == 0xbad0000u || (v == 0 && i % 2 == 0)) return true;
            if (EdgeLabel(g, s->EdgeAt(i)->Onext()) == 0xbad0000u) return true;
        }
    return false;
}

struct Wall {
    int32_t x0, y0, x1, y1, level;
    bool Same(const Wall &o) const
    {
        return level == o.level && ((x0 == o.x0 && y0 == o.y0 && x1 == o.x1 && y1 == o.y1) ||
                                     (x0 == o.x1 && y0 == o.y1 && x1 == o.x0 && y1 == o.y0));
    }
    // The walls cross other than at a shared end (the two diagonals of a tile, or an angled wall over another).
    bool Crosses(const Wall &o) const
    {
        if (level != o.level) return false;
        auto side = [](int32_t ax, int32_t ay, int32_t bx, int32_t by, int32_t px, int32_t py) {
            const int64_t c = int64_t(bx - ax) * (py - ay) - int64_t(by - ay) * (px - ax);
            return (c > 0) - (c < 0);
        };
        const int d0 = side(x0, y0, x1, y1, o.x0, o.y0), d1 = side(x0, y0, x1, y1, o.x1, o.y1);
        const int d2 = side(o.x0, o.y0, o.x1, o.y1, x0, y0), d3 = side(o.x0, o.y0, o.x1, o.y1, x1, y1);
        if (d0 * d1 < 0 && d2 * d3 < 0) return true; // a proper crossing
        if (d0 == 0 && d1 == 0) { // on one line: overlapping beyond a shared end
            auto along = [&](int32_t px, int32_t py) { return int64_t(px - x0) * (x1 - x0) + int64_t(py - y0) * (y1 - y0); };
            const int64_t len = along(x1, y1), a = along(o.x0, o.y0), c = along(o.x1, o.y1);
            return (std::max)(a, c) > 0 && (std::min)(a, c) < len;
        }
        return false;
    }
};
void SegmentOf(const Wall &w, float *s, bool reversed = false)
{
    s[0] = float(reversed ? w.x1 : w.x0);
    s[1] = float(reversed ? w.y1 : w.y0);
    std::memcpy(&s[2], &w.level, 4);
    s[3] = float(reversed ? w.x0 : w.x1);
    s[4] = float(reversed ? w.y0 : w.y1);
    std::memcpy(&s[5], &w.level, 4);
}

// The crossing slots' outputs (segment, hit, normal), bit for bit but for the normal's z, compared as a value: the
// original's turned normal carries -0.0 there, ours +0.0 (no caller tests its sign; narrowing noted in the header).
void Outputs(Blob &b, const float (&out)[3][8])
{
    for (const auto &o : out)
        for (float f : o) b.push_back(Bits(f));
    if (out[2][2] == 0.0f) b[b.size() - 8 + 2] = 0;
}

struct Counts {
    unsigned added = 0, angled = 0, removed = 0, missing = 0, splits = 0, merges = 0, checked = 0, fixed = 0,
             nullEnd = 0, danglingEnd = 0, shifted = 0, reset = 0, crossHits = 0, generalHits = 0, nearHits = 0, rectHits = 0,
             visibleHits = 0, visibleOffset = 0, validated = 0, written = 0, read[5] = {}, rejected = 0, found = 0, freedAll = 0;
};

Graph *NewGraph(difftest::Context &ctx, bool original, bool adapter)
{
    if (adapter) {
        void *const memory = ::operator new(Graph::kSize);
        std::memset(memory, 0xcd, Graph::kSize);
        using Construct = Graph *(__fastcall *)(void *, void *);
        const Construct construct =
            original ? ctx.Original<Construct>(0x805650) : &nTSWorld::cWallGraphAdapters::Construct;
        return construct(memory, nullptr);
    }
    return original ? ctx.Original<Graph *(__cdecl *)()>(0x806a30)() : Graph::Create();
}

Blob RunSide(difftest::Context &ctx, uint32_t seed, bool original, Counts &counts)
{
    std::mt19937 rng(seed * 7 + 3);
    svcfx::Globals cells;
    const lotfx::Lot lot = BuildSide(seed, cells);
    lotfx::World world;
    Blob b;
    b.push_back(world.Plant(lot));
    gStandLevel = lot.minLevel;

    // The room manager, over the lot with a border of one.
    Manager *m = original ? ctx.Original<Manager *(__cdecl *)()>(0x80b820)() : Manager::Create();
    void *const mface = m;
    gManagerFace = mface;
    svcfx::AddRange(m, Manager::kSize, kManagerTag);
    Slot<uint32_t>(mface, 1);
    Slot<void>(mface, 6, int32_t(rng() % 3));
    Slot<void>(mface, 7, lot.minX - 1, lot.minY - 1, lot.minLevel, lot.maxX + 1, lot.maxY + 1, lot.maxLevel);

    const bool adapter = seed % 4 == 1;
    Graph *g = NewGraph(ctx, original, adapter);
    b.push_back(g != nullptr);
    svcfx::AddRange(g, Graph::kSize, kGraphTag);
    void *const face = static_cast<nTSWorld::cIWallGraph *>(g);
    b.push_back(Slot<uint32_t>(face, 1));
    const bool atZero = seed / 144 % 2 == 0;
    const int32_t x0 = atZero ? 0 : lot.minX - 1, y0 = atZero ? 0 : lot.minY - 1;
    const int32_t z0 = lot.maxLevel > 0 && seed / 108 % 2 ? 1 : 0; // the graph may start above the ground
    auto init = [&] { Slot<void>(face, 5, x0, y0, z0, lot.maxX + 1, lot.maxY + 1, lot.maxLevel); };
    init();
    if (rng() % 4) Slot<void>(face, 4, static_cast<nTSWorld::cIRoomManager *>(m));
    DumpGraph(b, g);

    std::vector<Wall> walls; // the test's own list of the graph's walls
    // The levels a wall may lie on: the manager's and, with a grid, the graph's.
    auto levels = [&](int32_t &lo, int32_t &hi) {
        lo = lot.minLevel;
        hi = lot.maxLevel;
        if (g->mGrid) {
            lo = (std::max)(lo, g->mOriginZ);
            hi = (std::min)(hi, g->mOriginZ + g->mGrid->mSizeZ - 1);
        }
        return lo <= hi;
    };
    auto randomPoint = [&](float *p, int32_t level) {
        const bool half = rng() % 2 != 0;
        for (int i = 0; i < 2; ++i) {
            const int32_t lo = (i ? lot.minY : lot.minX) - 1, hi = (i ? lot.maxY : lot.maxX) + 2;
            p[i] = half ? float(lo) + float(rng() % uint32_t(2 * (hi - lo) + 1)) * 0.5f
                        : float(lo) + float(rng() % 100000) * float(hi - lo) / 100000.0f;
        }
        std::memcpy(&p[2], &level, 4);
    };
    auto someLevel = [&] {
        int32_t lo, hi;
        if (!levels(lo, hi) || rng() % 8 == 0) return lot.minLevel - 1 + int32_t(rng() % 4);
        return lo + int32_t(rng() % uint32_t(hi - lo + 1));
    };

    for (unsigned step = 0, steps = 10 + rng() % 50; step < steps; ++step) {
        Ev(evStep);
        Ev(step);
        uint32_t r = 0;
        const uint32_t facesBefore = uint32_t(g->mFaces.size());
        bool stop = false;
        const uint32_t op = rng() % 26;
        char mark[64];
        std::snprintf(mark, sizeof mark, "seed %u %s step %u op %u", seed, original ? "original" : "ours", step, op);
        ctx.Mark(mark);
        b.push_back(0x5e000000u | step << 8 | op); // the step and operation, to place a difference
        switch (op) {
        case 0: { // QueryInterface
            static constexpr uint32_t kIids[] = {1, nTSWorld::cIWallGraph::kIid, Graph::kSerializableIid, Graph::kClassId, 0};
            void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
            r = uint8_t(Slot<bool>(face, 0, kIids[rng() % 5], &out));
            b.push_back(r ? svcfx::Norm(P(out)) : P(out));
            if (r) b.push_back(Slot<uint32_t>(out, 2));
            break;
        }
        case 1: case 2: case 3: case 4: case 5: case 6: case 7: { // AddWall
            int32_t lo, hi;
            if (!levels(lo, hi)) break;
            static constexpr int32_t kDirections[10][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1},
                                                           {1, -1}, {-1, 1}, {-1, -1}, {2, 1}, {-1, 2}};
            Wall w{};
            bool ok = false;
            for (int tries = 0; tries < 20 && !ok; ++tries) {
                if (!walls.empty() && rng() % 3) { // from an end of a wall the graph has
                    const Wall &from = walls[rng() % walls.size()];
                    const bool second = rng() % 2 != 0;
                    w.x0 = second ? from.x1 : from.x0;
                    w.y0 = second ? from.y1 : from.y0;
                    w.level = from.level;
                } else {
                    w.x0 = lot.minX + 1 + int32_t(rng() % uint32_t(lot.maxX - lot.minX));
                    w.y0 = lot.minY + 1 + int32_t(rng() % uint32_t(lot.maxY - lot.minY));
                    w.level = lo + int32_t(rng() % uint32_t(hi - lo + 1));
                }
                if (w.level < lo || w.level > hi) continue;
                const auto &d = kDirections[rng() % 10 < 9 ? rng() % 8 : 8 + rng() % 2];
                w.x1 = w.x0 + d[0];
                w.y1 = w.y0 + d[1];
                if (w.x1 <= lot.minX || w.x1 > lot.maxX || w.y1 <= lot.minY || w.y1 > lot.maxY) continue;
                ok = std::none_of(walls.begin(), walls.end(), [&](const Wall &o) { return o.Same(w) || o.Crosses(w); });
            }
            if (!ok) break;
            float s[6];
            SegmentOf(w, s);
            walls.push_back(w);
            if (!original) {
                ++counts.added;
                if (std::abs(w.x1 - w.x0) + std::abs(w.y1 - w.y0) == 3) ++counts.angled;
            }
            Slot<void>(face, 7, static_cast<const float *>(s));
            if (!original && g->mFaces.size() > facesBefore) ++counts.splits;
            break;
        }
        case 8: case 9: case 10: { // RemoveWall: one the graph has (either way round), or one it has not
            float s[6];
            const bool have = !walls.empty() && rng() % 5 != 0;
            if (have) {
                const size_t i = rng() % walls.size();
                SegmentOf(walls[i], s, rng() % 2 != 0);
                walls.erase(walls.begin() + ptrdiff_t(i));
            } else {
                const Wall w{lot.minX + 1, lot.minY + 1, lot.minX + 1 + int32_t(rng() % 2), lot.minY + 2,
                             lot.minLevel + int32_t(rng() % 2)};
                if (std::any_of(walls.begin(), walls.end(), [&](const Wall &o) { return o.Same(w); })) break;
                SegmentOf(w, s);
            }
            if (!original) ++(have ? counts.removed : counts.missing);
            Slot<void>(face, 8, static_cast<const float *>(s));
            if (!original && g->mFaces.size() < facesBefore) ++counts.merges;
            break;
        }
        case 11: { // FindVertex
            float p[3];
            if (!walls.empty() && rng() % 2) {
                float s[6];
                SegmentOf(walls[rng() % walls.size()], s, rng() % 2 != 0);
                std::memcpy(p, s, sizeof p);
                // A few ulps off: a nudge down still lands the search on the vertex, one up lands past it.
                if (rng() % 3 == 0) p[0] = std::nextafter(p[0], rng() % 2 ? 100.0f : -100.0f);
            } else {
                randomPoint(p, someLevel());
            }
            cIWallVertex *v = Slot<cIWallVertex *>(face, 10, static_cast<const float *>(p));
            r = VertexLabel(g, v);
            if (!original && v) ++counts.found;
            break;
        }
        case 12: { // FindWall
            float s[6];
            if (!walls.empty() && rng() % 3) {
                SegmentOf(walls[rng() % walls.size()], s, rng() % 2 != 0);
                if (rng() % 4 == 0) { // its first end with another wall's far end
                    float t[6];
                    SegmentOf(walls[rng() % walls.size()], t, rng() % 2 != 0);
                    std::memcpy(&s[3], &t[3], 12);
                }
            } else {
                randomPoint(s, someLevel());
                randomPoint(s + 3, someLevel());
            }
            auto *section = Slot<cIWallSection *>(face, 12, static_cast<const float *>(s));
            r = section ? 0x30000u | uint32_t(section->Id()) : 0;
            break;
        }
        case 13: { // CheckRooms
            const bool fix = rng() % 2 != 0;
            r = uint8_t(Slot<bool>(face, 13, fix));
            if (!original) {
                ++counts.checked;
                if (fix && !r) ++counts.fixed;
            }
            break;
        }
        case 14: { // ClearFlags, over random flags
            for (cIWallSection *s : g->mSections)
                for (uint32_t i = 0; i < 4; ++i) s->EdgeAt(i)->SetFlag(rng() % 2);
            Slot<void>(face, 14);
            break;
        }
        case 15: { // ShiftLevels, on a graph without walls
            // No grid (after Reset): only no shift at all, which returns before the grid (no rng, as before).
            if (!g->mGrid && g->mSections.empty()) Slot<void>(face, 6, 0, false);
            if (!g->mGrid || !g->mSections.empty()) break;
            // A graph without walls has no bits: plant a pattern (no rng) so the levels' moves show.
            for (int32_t z = 0; z < g->mGrid->mSizeZ; ++z)
                for (int32_t x = 0; x < g->mGrid->mSizeX; ++x)
                    for (int32_t y = 0; y < g->mGrid->mSizeY; ++y)
                        g->mGrid->At(x, y, z) = nTSWorld::WallTile{uint8_t((x * 7 + y * 3 + z * 5 + 1) & 0xf)};
            const int32_t size = g->mGrid->mSizeZ;
            const int32_t delta = int32_t(rng() % uint32_t(size + 2)) - (size - 1);
            if (!original) ++counts.shifted;
            Slot<void>(face, 6, delta, rng() % 2 != 0);
            break;
        }
        case 16: // Reset, then Init again (mostly)
            if (rng() % 3) break;
            if (!original) ++counts.reset;
            Slot<void>(face, 3);
            walls.clear();
            // The rooms go with the walls (a lot's rebuild resets both); a manager keeping rooms the graph has no
            // face for gives a wall side no face, which ends the run below.
            if (rng() % 8) Slot<void>(mface, 7, lot.minX - 1, lot.minY - 1, lot.minLevel, lot.maxX + 1, lot.maxY + 1, lot.maxLevel);
            if (rng() % 4) init();
            break;
        case 17: { // SetRoomManager: the manager again, or none
            const bool none = rng() % 3 == 0;
            Slot<void>(face, 4, none ? static_cast<nTSWorld::cIRoomManager *>(nullptr) : static_cast<nTSWorld::cIRoomManager *>(m));
            break;
        }
        case 18: case 19: { // AnyWallCrosses
            float a[3], c[3];
            const int32_t level = someLevel();
            if (!walls.empty() && rng() % 2) { // across a wall the graph has
                const Wall &w = walls[rng() % walls.size()];
                const float mx = (float(w.x0) + float(w.x1)) * 0.5f, my = (float(w.y0) + float(w.y1)) * 0.5f;
                const float ox = float(int32_t(rng() % 5) - 2) * 0.37f, oy = float(int32_t(rng() % 5) - 2) * 0.41f;
                a[0] = mx + ox;
                a[1] = my + oy;
                c[0] = mx - ox + float(int32_t(rng() % 3) - 1) * 0.25f;
                c[1] = my - oy;
                std::memcpy(&a[2], &w.level, 4);
                std::memcpy(&c[2], &w.level, 4);
            } else {
                randomPoint(a, level);
                randomPoint(c, level);
            }
            float out[3][8];
            for (auto &o : out) std::fill(std::begin(o), std::end(o), -7.0f);
            float *outs[3] = {out[0], out[1], out[2]};
            for (auto &o : outs)
                if (rng() % 5 == 0) o = nullptr;
            r = uint8_t(Slot<bool>(face, 19, static_cast<const float *>(a), static_cast<const float *>(c), outs[0], outs[1], outs[2]));
            Outputs(b, out);
            if (!original && r) {
                ++counts.crossHits;
                for (const Wall &w : walls)
                    if (std::abs(w.x1 - w.x0) + std::abs(w.y1 - w.y0) == 3) {
                        ++counts.generalHits;
                        break;
                    }
            }
            // Then, without the rng, segments through the first off-angle wall's low-x end (along y) and its low-y end
            // (along x): each crosses the wall there, its box touching the wall's at one coordinate (the general
            // test's ties).
            for (const Wall &w : walls) {
                if (std::abs(w.x1 - w.x0) + std::abs(w.y1 - w.y0) != 3) continue;
                const bool lowX = w.x0 < w.x1, lowY = w.y0 < w.y1;
                const float ends[2][2] = {{float(lowX ? w.x0 : w.x1), float(lowX ? w.y0 : w.y1)},
                                          {float(lowY ? w.x0 : w.x1), float(lowY ? w.y0 : w.y1)}};
                for (int k = 0; k < 2; ++k) {
                    float from[3] = {ends[k][0] - (k ? 0.5f : 0.0f), ends[k][1] - (k ? 0.0f : 0.5f), 0};
                    float to[3] = {ends[k][0] + (k ? 0.5f : 0.0f), ends[k][1] + (k ? 0.0f : 0.5f), 0};
                    std::memcpy(&from[2], &w.level, 4);
                    std::memcpy(&to[2], &w.level, 4);
                    float touch[3][8];
                    for (auto &o : touch) std::fill(std::begin(o), std::end(o), -7.0f);
                    b.push_back(uint32_t(Slot<bool>(face, 19, static_cast<const float *>(from),
                                                    static_cast<const float *>(to), touch[0], touch[1], touch[2])));
                    Outputs(b, touch);
                }
                break;
            }
            break;
        }
        case 20: { // AnyWallNear
            float p[3];
            if (!walls.empty() && rng() % 2) {
                const Wall &w = walls[rng() % walls.size()];
                p[0] = float(w.x0) + float(w.x1 - w.x0) * float(rng() % 9) / 8.0f + float(int32_t(rng() % 5) - 2) * 0.13f;
                p[1] = float(w.y0) + float(w.y1 - w.y0) * float(rng() % 9) / 8.0f + float(int32_t(rng() % 5) - 2) * 0.17f;
                std::memcpy(&p[2], &w.level, 4);
            } else {
                randomPoint(p, someLevel());
            }
            const float radius = float(1 + rng() % 12) * 0.125f;
            float out[3][8];
            for (auto &o : out) std::fill(std::begin(o), std::end(o), -7.0f);
            float *outs[3] = {out[0], out[1], out[2]};
            for (auto &o : outs)
                if (rng() % 5 == 0) o = nullptr;
            r = uint8_t(Slot<bool>(face, 21, static_cast<const float *>(p), radius, outs[0], outs[1], outs[2]));
            Outputs(b, out);
            if (!original && r) ++counts.nearHits;
            break;
        }
        case 21: case 22: { // WallInRect
            float p[3], q[3];
            randomPoint(p, 0);
            randomPoint(q, 0);
            float rect[4] = {(std::min)(p[0], q[0]), (std::min)(p[1], q[1]), (std::max)(p[0], q[0]), (std::max)(p[1], q[1])};
            if (rng() % 8 == 0) std::swap(rect[0], rect[2]);
            float out[8];
            std::fill(std::begin(out), std::end(out), -7.0f);
            r = uint8_t(Slot<bool>(face, 20, static_cast<const float *>(rect), someLevel(), rng() % 5 ? out : nullptr));
            for (float f : out) b.push_back(Bits(f));
            if (!original && r) ++counts.rectHits;
            break;
        }
        case 23: { // VisibleWalls, on one of the grid's levels
            if (!g->mGrid) break;
            const int32_t level = g->mOriginZ + int32_t(rng() % uint32_t(g->mGrid->mSizeZ));
            const int32_t ox = g->mOriginX, oy = g->mOriginY;
            const int32_t sizeX = g->mGrid->mSizeX, sizeY = g->mGrid->mSizeY;
            // With a non-zero origin, points inside the box where the original's absolute index stays on its vector,
            // with a tile of margin at the high sides (the walk steps one past; a tile below the origin stops it before
            // it marks).
            const bool atOrigin0 = ox == 0 && oy == 0;
            const int32_t loX = ox, hiX = (std::min)(ox + sizeX, sizeX) - (oy != 0 ? 3 : 2);
            const int32_t loY = oy, hiY = oy + sizeY - 2;
            if (!atOrigin0 && (loX > hiX || loY > hiY)) break;
            auto point = [&](float *p) {
                if (atOrigin0) return randomPoint(p, 0);
                p[0] = float(loX) + float(rng() % 1000) * float(hiX + 1 - loX) / 1000.0f;
                p[1] = float(loY) + float(rng() % 1000) * float(hiY + 1 - loY) / 1000.0f;
                p[2] = 0.0f;
            };
            nTSWorld::LightSet lights;
            for (unsigned i = 0, n = rng() % 4; i < n; ++i) {
                float p[3];
                point(p);
                lights.insert({p[0], p[1], float(int32_t(rng() % 13) - 3) * 0.5f});
            }
            float target[3];
            point(target);
            target[2] = float(int32_t(rng() % 13) - 3) * 0.5f;
            nTSWorld::WallSegmentSet out;
            if (rng() % 3 == 0) out.insert(nTSWorld::WallSegment{{9.0f, 9.0f, 0}, {9.0f, 10.0f, 0}});
            r = uint8_t(Slot<bool>(face, 22, static_cast<const nTSWorld::LightSet *>(&lights),
                                   static_cast<const float *>(target), level, &out));
            b.push_back(uint32_t(out.size()));
            for (const auto &s : out) {
                const float *f = &s.from.x;
                for (int i = 0; i < 6; ++i) b.push_back(Bits(f[i]));
            }
            if (!original && r) ++(atOrigin0 ? counts.visibleHits : counts.visibleOffset);
            break;
        }
        case 24: // Validate, on a graph without vertices
            if (!g->mVertices.empty()) break;
            if (!original) ++counts.validated;
            Slot<void>(face, 23);
            break;
        case 25: { // Write, then Read into a new graph
            if (!g->mGrid) break;
            void *ser = nullptr;
            Slot<bool>(face, 0, Graph::kSerializableIid, &ser);
            gridfx::Begin({}, -1);
            r = uint8_t(Slot<bool>(ser, 3, gridfx::OutStream()));
            Slot<uint32_t>(ser, 2);
            Ev(evWrite);
            b.insert(b.end(), gridfx::gLog.begin(), gridfx::gLog.end());
            std::vector<gridfx::Item> script;
            for (size_t i = 0; i + 2 < gridfx::gLog.size(); i += 3)
                script.push_back(gridfx::gLog[i] == gridfx::evSetStr ? gridfx::S("cWallGraph") : gridfx::U(gridfx::gLog[i + 2]));
            Graph *h = NewGraph(ctx, original, false);
            svcfx::AddRange(h, Graph::kSize, kReadTag);
            void *const hface = static_cast<nTSWorld::cIWallGraph *>(h);
            Slot<uint32_t>(hface, 1);
            Slot<void>(hface, 5, x0, y0, z0, lot.maxX + 1, lot.maxY + 1, lot.maxLevel);
            // The version: as written (3), 2 (the grid's own sizes), 1 (no origin or sizes), or one Read rejects.
            // Versions 1 and 2 keep the reader's own box, so they read only a writer whose box is the same (a
            // ShiftLevels moves it): the game's old saves were written over the lot's own box.
            const bool sameBox = g->mOriginX == h->mOriginX && g->mOriginY == h->mOriginY &&
                                 g->mOriginZ == h->mOriginZ && g->mGrid->mSizeX == h->mGrid->mSizeX &&
                                 g->mGrid->mSizeY == h->mGrid->mSizeY && g->mGrid->mSizeZ == h->mGrid->mSizeZ;
            const uint32_t pick = rng() % 10;
            uint32_t version = 3;
            if (pick < 2 && sameBox) version = 2;
            else if (pick >= 2 && pick < 4 && sameBox) version = 1;
            else if (pick == 4) version = rng() % 2 ? 0 : 4;
            if (pick == 5 && rng() % 2) script[0] = gridfx::U(0x1234);
            script[1] = gridfx::U(version);
            if (version == 1) script.erase(script.begin() + 3, script.begin() + 9);
            if (!original) ++(version - 1 < 3 && (pick != 5 || script[0].bits == Graph::kClassId) ? counts.read[version] : counts.rejected);
            if (!original) ++counts.written;
            void *hser = nullptr;
            Slot<bool>(hface, 0, Graph::kSerializableIid, &hser);
            gridfx::Begin(script, -1);
            b.push_back(uint8_t(Slot<bool>(hser, 4, gridfx::InStream())));
            Slot<uint32_t>(hser, 2);
            Ev(evRead);
            b.insert(b.end(), gridfx::gLog.begin(), gridfx::gLog.end());
            DumpGraph(b, h);
            Slot<uint32_t>(hface, 2);
            break;
        }
        default: // AddRef and Release, keeping a count
            b.push_back(Slot<uint32_t>(face, 1));
            b.push_back(Slot<uint32_t>(face, 2));
            break;
        }
        b.push_back(r);
        DumpGraph(b, g);
        DumpManager(b, m);
        // A wall side on a face the graph has not (CheckRooms(true), or rooms the manager kept): CheckRooms,
        // MergeFaces and Write read it unchecked in both, so the run ends here.
        // A wall end or Onext on something deleted (both sides alike): the run ends here too.
        if (HasDanglingLink(g)) {
            if (!original) ++counts.danglingEnd;
            stop = true;
        }
        if (HasNullFace(g)) {
            if (!original) ++counts.nullEnd;
            stop = true;
        }
        if (stop) break;
    }
    {
        svcfx::gEv.reserve(svcfx::gEv.size() + 4096);
        difftest::FreeRecorder freed;
        b.push_back(Slot<uint32_t>(face, 2)); // the last count: the deleting destructor
        freed.Stop();
        const bool gone = freed.Freed(g);
        b.push_back(gone);
        if (!original && gone) ++counts.freedAll;
        size_t sizes[4096];
        const size_t n = freed.SortedSizes(sizes, 4096);
        b.push_back(uint32_t(n));
        for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
    }
    DumpManager(b, m);
    b.push_back(Slot<uint32_t>(mface, 2));
    gManagerFace = nullptr;
    world.Drop();
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

} // namespace

DIFF_TEST(World_WallGraph, 0x806a30)
{
    // Also reached: the constructor 0x805650, the destructors 0x805750 / 0x805980, QueryInterface 0x806c70, Release
    // 0x807240, GetGZCLSID 0x806a90, the slots Reset 0x806ad0, SetRoomManager 0x807610, Init 0x8074d0, ShiftLevels
    // 0x805f20, AddWall 0x8066a0, RemoveWall 0x806b50, FindVertex 0x808bf0, FindWall 0x808130, CheckRooms 0x8063d0,
    // ClearFlags 0x8065a0, AnyWallCrosses 0x806c00, WallInRect 0x8059a0, AnyWallNear 0x809e60, VisibleWalls 0x808f30,
    // Validate 0x806780, Write 0x809aa0, Read 0x806df0, and the helpers: c3DArray<cWallTile>::ShiftLevels 0x805d30,
    // QueueFaceSegment 0x805f50, MarkTile 0x805f80, SectionTile 0x805fd0, SegmentTile 0x806070, LinkSection 0x806180,
    // AssignFaceSides 0x806250, AddFace 0x8065f0, UnlinkSection 0x806910, SetDefaultName 0x806ab0, WallFrame RotateBack
    // 0x806ae0 / ToWorld 0x806b10, ToggleTile 0x807260, FaceById 0x807340, Rotate2D 0x807390, SplitFaces 0x807660,
    // MergeFaces 0x8078a0, Clear 0x807bd0, Splice 0x807ca0, QuadrantSegment 0x807d20, TileHasBits 0x807eb0,
    // IsOutsideOrientation 0x807ef0, SegmentHitsSection 0x8081a0, SectionCrossesSegment 0x8084d0 / General 0x8087d0,
    // FindOrAddVertex 0x808d40, VertexById 0x808ee0, SegmentCrossesAxis 0x809d40.
    lotfx::Scope scope;
    svcfx::Globals cells;
    cells.SetWord(kPersistCell, 0);
    shape::CodePatch rand{0x83c90au, shape::CodeOf(&StandRand)};
    shape::StandIn roomBehind{0x7f2340u, &worldstructure::RoomBehindWall, &StandRoomBehindWall};
    shape::StandIn wallAt{0x7e2db0u, &worldwalls::NearestWallSegmentOnGround, &StandWallAtPoint};
    Counts counts;
    constexpr uint32_t kSeeds = 1500;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "seed %u original", seed);
        ctx.Mark(mark);
        const Blob a = RunSide(ctx, seed, true, counts);
        std::snprintf(mark, sizeof mark, "seed %u ours", seed);
        ctx.Mark(mark);
        const Blob b = RunSide(ctx, seed, false, counts);
        if (!svcfx::Same(ctx, a, b, "wall graph", seed)) {
            // Place the difference: the last step marker before it, and the words from there.
            size_t at = 0, from = 0;
            while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
            for (size_t i = 0; i < at; ++i)
                if ((a[i] & 0xff000000u) == 0x5e000000u) from = i;
            ctx.Fail("first difference at word %zu: step %u op %u, %zu words after its marker", at,
                     (a[from] >> 8) & 0xffffu, a[from] & 0xffu, at - from);
            for (size_t i = at > 12 ? at - 12 : 0; i < at + 4 && i < a.size() && i < b.size(); ++i)
                std::fprintf(stderr, "WG %zu %08x %08x\n", i - from, a[i], b[i]);
            break;
        }
    }
    if (counts.added < 10000 || counts.angled < 300 || counts.removed < 2000 || counts.missing < 300 ||
        counts.splits < 1000 || counts.merges < 300 || counts.checked < 1000 || counts.fixed < 5 ||
        counts.shifted < 100 || counts.reset < 300 || counts.crossHits < 500 || counts.generalHits < 50 ||
        counts.nearHits < 500 || counts.rectHits < 500 || counts.visibleHits < 100 || counts.visibleOffset < 50 || counts.validated < 100 ||
        counts.read[1] < 50 || counts.read[2] < 50 || counts.read[3] < 200 || counts.rejected < 30 ||
        counts.found < 300 || counts.freedAll < kSeeds)
        ctx.Fail("coverage: added %u angled %u removed %u missing %u splits %u merges %u checked %u fixed %u nullEnd %u dangling %u "
                 "shifted %u reset %u cross %u general %u near %u rect %u visible %u/%u validated %u read %u/%u/%u "
                 "rejected %u found %u freed %u",
                 counts.added, counts.angled, counts.removed, counts.missing, counts.splits, counts.merges,
                 counts.checked, counts.fixed, counts.nullEnd, counts.danglingEnd, counts.shifted, counts.reset, counts.crossHits,
                 counts.generalHits, counts.nearHits, counts.rectHits, counts.visibleHits, counts.visibleOffset, counts.validated,
                 counts.read[1], counts.read[2], counts.read[3], counts.rejected, counts.found, counts.freedAll);
}

// 261210c: 0x805550 is the sorted wall-vertex lower_bound, in effect through cWallGraph's callers; the tests above exercise it through those callers.
