// Differential tests for the path planner's A* graph and quad tree cells (lane 261211u, row WL-P1b):
// nPathPlanner::cAStarGraphNode, cAStarStartNode, cAStarGoalNode, cAStarPortalNode, cQuadTreeCell and cAStarSearch.
//
// Constructors and destructors are compared byte for byte on drawn memory (tables through the vtable pairs below, on
// the construct and the destroy path), and by the frees they make. The rest runs in two "worlds" built from the same
// draws: one made by the image's constructors (its objects carry the game's tables, so every virtual call reaches the
// original slot bodies and they call the original callees), one by ours. A script of drawn calls runs on each; the
// non-virtual functions are called at their RVA on the original side. Every result, out value and callback call is
// logged, then every object's fields are compared with pointers mapped to arena offsets (both worlds allocate their
// objects from an arena in the same order, so the offsets agree, and so does the order of the start-node set Begin
// walks). The search loop that pops the open list (0x20b3e0, WL-P1c) is stood in for by the test: it pops the first
// open node, puts it on the closed list and calls its Expand.
//
// Bodies reached only through table slots or callers (the worlds call them through the image's tables on the original
// side and ours on our side; build/m261211u_final.log kills each one's mutants or lists them as equivalent):
// - PathPlanner_AStarGraph: cAStarGraphNode QueryInterface 0x20d990, AddRef 0x20d640, AddNeighbor 0x20d5c0,
//   CostTo 0x20d6e0, UnlinkAll 0x20d7c0, RemoveNeighbor 0x20d9e0, Expand 0x20d950, StepCost 0x20d650,
//   ResetSearch 0x20dab0; cAStarStartNode QueryInterface 0x20c690; cAStarPortalNode AddNeighbor 0x20ca20,
//   StepCost 0x20ca30, CostTo 0x20cbf0, UnlinkAll 0x20cd40, PruneLinks 0x20cd60, Expand 0x20d030,
//   QueryInterface 0x20d140, RemoveNeighbor 0x20d170; cAStarGoalNode StepCost 0x20d2a0, QueryInterface 0x20d320,
//   ResetSearch 0x20d350; IsOffGrid 0x20cff0 (folded within the node family); cQuadTreeCell StepCost 0x205a40,
//   CostScale 0x206250, ResetSearch 0x206d20; cPortal SetClosed 0x204da0 and IsBlocked 0x204e80.
// - PathPlanner_PortalIsClosed: cPortal::IsClosed 0x204e70.
// - PathPlanner_AStarNodeRelease: the deleting destructors through Release, graph 0x20d5a0, start 0x20c650,
//   portal 0x20ca00 and goal 0x20d280.
// - PathPlanner_AStarSearchLifetime: cAStarSearch's deleting destructor 0x20ac60 (slot 0).
//
// Narrowings (docs/verification.md):
// - The search's constructor (0x20aaf0) writes neither +0x04, +0x08..+0x13 (mGoal: Begin 0x20c4b0 writes it before
//   any reader) nor +0x2c..+0x37 (no reader); ours zero them. Those bytes are not compared, and the worlds' searches
//   are built on zeroed memory.
// - The cell's constructor (0x205200) keeps the bits of mFlags under 0xfffe0000 that the block held (Init 0x206760
//   masks with 0xffff1100 and ORs 0x11100); ours start from zero. Nothing reads mFlags above kLevelMask (0x1f000), so
//   the constructor test compares mFlags & 0x1ffff.
// - Padding bytes (+0x2a, +0x2b, +0x2d, +0x31..+0x33 of every node, and the derived classes' tails) are not state and
//   are not compared after construction.
// - A quad tree cell has all four children or none (the cell factory 0x207d80 sets them together; 0x2064d0 and
//   0x2063b0 do not null-check), so the script only ever swaps a child for a leaf.
// - The script resets a node's search state (slot 19) only while it is not threaded on the current open list, as the
//   search does (0x20ac80 resets a node only when its generation is stale).
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "path_planner_pool.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "rz/RZFixedAllocator.h"
#include "world/PathHeuristics.h"
#include "world/PathPlannerAStar.h"
#include "world/PathPlannerPath.h"
#include "world/PathPlannerQuadTree.h"
#include "world/PathPlannerSearch.h"

#include <windows.h>

#include <algorithm>
#include <bit>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <optional>
#include <random>
#include <set>
#include <type_traits>
#include <vector>

using namespace nPathPlanner;

#pragma comment(linker, "/alternatename:_ts2_PP_cAStarSearch_vftable=??_7cAStarSearch@nPathPlanner@@6B@")
#pragma comment(linker, "/alternatename:_ts2_PP_cAStarGraphNode_vftable=??_7cAStarGraphNode@nPathPlanner@@6B@")
#pragma comment(linker, "/alternatename:_ts2_PP_cAStarStartNode_vftable=??_7cAStarStartNode@nPathPlanner@@6B@")
#pragma comment(linker, "/alternatename:_ts2_PP_cAStarGoalNode_vftable=??_7cAStarGoalNode@nPathPlanner@@6B@")
#pragma comment(linker, "/alternatename:_ts2_PP_cAStarPortalNode_vftable=??_7cAStarPortalNode@nPathPlanner@@6B@")
#pragma comment(linker, "/alternatename:_ts2_PP_cQuadTreeCell_vftable=??_7cQuadTreeCell@nPathPlanner@@6B@")
extern "C" const void *const ts2_PP_cAStarSearch_vftable[];
extern "C" const void *const ts2_PP_cAStarGraphNode_vftable[];
extern "C" const void *const ts2_PP_cAStarStartNode_vftable[];
extern "C" const void *const ts2_PP_cAStarGoalNode_vftable[];
extern "C" const void *const ts2_PP_cAStarPortalNode_vftable[];
extern "C" const void *const ts2_PP_cQuadTreeCell_vftable[];

namespace {

constexpr uint32_t kSearchTable = 0xda76e4;
constexpr uint32_t kGraphTable = 0xda7884;
constexpr uint32_t kStartTable = 0xda770c;
constexpr uint32_t kGoalTable = 0xda77f4;
constexpr uint32_t kPortalNodeTable = 0xda777c;
constexpr uint32_t kCellTable = 0xda7600;

const vtpair::Entry kAStarPairs[] = {
    {"nPathPlanner::cAStarSearch", kSearchTable, [] { return static_cast<const void *>(ts2_PP_cAStarSearch_vftable); }},
    {"nPathPlanner::cAStarGraphNode", kGraphTable,
     [] { return static_cast<const void *>(ts2_PP_cAStarGraphNode_vftable); }},
    {"nPathPlanner::cAStarStartNode", kStartTable,
     [] { return static_cast<const void *>(ts2_PP_cAStarStartNode_vftable); }},
    {"nPathPlanner::cAStarGoalNode", kGoalTable, [] { return static_cast<const void *>(ts2_PP_cAStarGoalNode_vftable); }},
    {"nPathPlanner::cAStarPortalNode", kPortalNodeTable,
     [] { return static_cast<const void *>(ts2_PP_cAStarPortalNode_vftable); }},
    {"nPathPlanner::cQuadTreeCell", kCellTable, [] { return static_cast<const void *>(ts2_PP_cQuadTreeCell_vftable); }},
};
REGISTER_VT_PAIRS(kAStarPairs);

const uint32_t kTables[] = {kSearchTable, kGraphTable, kStartTable, kGoalTable, kPortalNodeTable, kCellTable};

using SearchCtorFn = void *(__thiscall *)(void *);
using DtorFn = void(__thiscall *)(void *);
using StartCtorFn = void *(__thiscall *)(void *, float, float, int32_t);
using GoalCtorFn = void *(__thiscall *)(void *, float, float, int32_t, uint32_t, float);
using PortalNodeCtorFn = void *(__thiscall *)(void *, float, float, int32_t, cPortal *, bool);
using CellCtorFn = void *(__thiscall *)(void *, int32_t, int32_t, int32_t, int32_t, float);
using CellNewFn = void *(__cdecl *)(size_t);
using CellDeleteFn = void(__cdecl *)(void *);

uint32_t P(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }
uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }

// The search's generator is constructed with -1 (a clock seed): the original's constructor would reach the CRT's time
// functions, which the harness stops, so it is stood in for (seeded 1), and ours gets the same clock reading.
cRZRandom *__fastcall RandomStub(cRZRandom *self, void *, uint32_t seed)
{
    return self->Construct(seed == UINT32_MAX ? 1 : seed);
}
uint32_t RandomClock(int, uint32_t) { return 1; }
struct RandomScope {
    shape::CodePatch patch{0x1b8bc8u, reinterpret_cast<const void *>(&RandomStub)};
    uint32_t (*saved)(int, uint32_t) = gRZRandomClockSeedOverride;
    RandomScope() { gRZRandomClockSeedOverride = &RandomClock; }
    ~RandomScope() { gRZRandomClockSeedOverride = saved; }
};

void Draw(std::mt19937 &rng, uint8_t *at, size_t bytes)
{
    for (size_t i = 0; i < bytes; i += 4) {
        const uint32_t w = rng();
        std::memcpy(at + i, &w, std::min<size_t>(4, bytes - i));
    }
}

// Bytes [from, to) are not compared: copied from the original's object into ours.
void Unchecked(const uint8_t *orig, uint8_t *ours, size_t from, size_t to) { std::memcpy(ours + from, orig + from, to - from); }

void CompareBytes(difftest::Context &ctx, const char *what, int c, const uint8_t *orig, const uint8_t *ours, size_t n)
{
    ++ctx.cases;
    const size_t at = vtpair::FirstDiffBytes(orig, ours, n);
    if (at != n) {
        uint32_t a, b;
        std::memcpy(&a, orig + (at & ~size_t(3)), 4);
        std::memcpy(&b, ours + (at & ~size_t(3)), 4);
        ctx.Fail("%s case %d: byte +0x%zx differs (original word %08x, ours %08x)", what, c, at, a, b);
    }
}

void CompareTables(difftest::Context &ctx, const char *what, int c, const void *orig, const void *ours, uint32_t rva)
{
    ++ctx.cases;
    const uint32_t a = vtpair::WordAt(orig), b = vtpair::WordAt(ours);
    if (!vtpair::IsTableOf(a, vtpair::Side::Original, rva) || !vtpair::IsTableOf(b, vtpair::Side::Ours, rva))
        ctx.Fail("%s case %d: tables %08x / %08x, not the 0x%x pair", what, c, a, b, rva);
}

std::vector<size_t> Frees(const difftest::FreeRecorder &rec)
{
    std::vector<size_t> sizes(256);
    sizes.resize(rec.SortedSizes(sizes.data(), sizes.size()));
    return sizes;
}

void CompareFrees(difftest::Context &ctx, const char *what, int c, const std::vector<size_t> &a,
                  const std::vector<size_t> &b)
{
    ++ctx.cases;
    if (a != b)
        ctx.Fail("%s case %d: frees differ (%zu original, %zu ours; first sizes %zu / %zu)", what, c, a.size(), b.size(),
                 a.empty() ? size_t(0) : a[0], b.empty() ? size_t(0) : b[0]);
}

// ---- the two worlds ------------------------------------------------------------------------------------------------

// Zeroed memory handed out in order; both worlds' objects sit at the same offsets.
struct Arena {
    static constexpr size_t kBytes = 0x80000; // room for the scripted chain of over 4000 nodes
    uint8_t *base = static_cast<uint8_t *>(VirtualAlloc(nullptr, kBytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    size_t used = 0;
    Arena() = default;
    Arena(const Arena &) = delete;
    ~Arena() { VirtualFree(base, 0, MEM_RELEASE); }
    void *Take(size_t n)
    {
        void *p = base + used;
        used += (n + 15) & ~size_t(15);
        return p;
    }
    bool Holds(const void *p) const
    {
        const auto *b = static_cast<const uint8_t *>(p);
        return b >= base && b < base + kBytes;
    }
};

cDistancePathHeuristic gHeuristic;

struct World {
    vtpair::Side side;
    difftest::Context &ctx;
    Arena arena;
    int32_t depth = 0; // the cells' depth in the tree: only stored
    std::vector<cQuadTreeCell *> cells; // the tree's, then the spares
    std::vector<uint32_t> parents;      // cells with children
    std::vector<uint32_t> spares;       // leaves outside the tree
    std::vector<cCellEdge *> edges;
    std::vector<cPortal *> portals;
    std::vector<cAStarGraphNode *> markers;
    std::vector<uint32_t> starts, goals, portalNodes, scripted; // indexes into markers
    cAStarSearch *search = nullptr;
    std::vector<uint32_t> log;

    World(vtpair::Side s, difftest::Context &c) : side(s), ctx(c) {}
    bool Ours() const { return side == vtpair::Side::Ours; }
    uint32_t Norm(const void *p) const
    {
        if (!p) return 0;
        if (arena.Holds(p)) return 0x80000000u + (P(p) - P(arena.base));
        return P(p);
    }
    void Note(uint32_t w) { log.push_back(w); }
    void NoteF(float f) { log.push_back(Bits(f)); }
    size_t NodeCount() const { return cells.size() + markers.size(); }
    cAStarGraphNode *Node(size_t i) const { return i < cells.size() ? cells[i] : markers[i - cells.size()]; }
    uint32_t TableId(const void *object) const
    {
        for (uint32_t i = 0; i < std::size(kTables); ++i)
            if (vtpair::IsTableOf(vtpair::WordAt(object), side, kTables[i])) return i + 1;
        return 0xff;
    }
};
World *gWorld = nullptr;

// A non-virtual function: ours, or the image's at its RVA.
template <class C, class R, class... A>
R Call(World &w, uint32_t rva, R (C::*ours)(A...), C *self, std::type_identity_t<A>... args)
{
    if (w.Ours()) return (self->*ours)(args...);
    return w.ctx.Original<R(__thiscall *)(C *, A...)>(rva)(self, args...);
}

// The searching objects' ids (what cSearchParams::mObjectId points to).
const int16_t kObjectIds[] = {1, 2, 3, 4, 5};

// The callbacks log their calls in the world that runs.
void EdgeCallback(uint32_t *level, float *cost, cIGZUnknown *data, const int16_t *searcherId)
{
    const uint32_t context = uint16_t(*searcherId);
    World &w = *gWorld;
    w.Note(0xec000000u);
    w.Note(w.Norm(data));
    w.Note(*level);
    w.NoteF(*cost);
    w.Note(context);
    *level = (*level + context * 3) % 7;
    *cost = *cost * 0.5f + float(context & 3);
}

void BlockedCallback(bool *blocked, float *width, uint32_t nearFirst, uint32_t nearSecond, uint32_t farFirst,
                     uint32_t farSecond, const int16_t *searcherId)
{
    const uint32_t context = uint16_t(*searcherId);
    World &w = *gWorld;
    w.Note(0xbc000000u);
    w.Note(*blocked);
    w.NoteF(*width);
    w.Note(nearFirst);
    w.Note(nearSecond);
    w.Note(farFirst);
    w.Note(farSecond);
    w.Note(context);
    *blocked = ((nearFirst + context) & 3) == 0;
    *width += 0.25f;
}

struct Draws {
    std::mt19937 rng;
    explicit Draws(uint32_t seed) : rng(seed) {}
    uint32_t Pick(uint32_t n) { return rng() % n; }
    bool Chance(uint32_t n) { return rng() % n == 0; }
    float Coord() { return float(int(rng() % 3401) - 100) / 200.0f; } // [-0.5, 16.5]
    float GridCoord() { return Chance(6) ? 4.0f * float(Pick(5)) : Coord(); } // often on a cell border
    cSearchParams Params()
    {
        cSearchParams p;
        p.mObjectId = Chance(3) ? nullptr : &kObjectIds[Pick(5)];
        p.mPlanner = reinterpret_cast<cPathPlanner *>(uintptr_t(rng())); // never read by the nodes or the search
        p.mHeuristic = &gHeuristic;
        p.mLevelLimit = Pick(20);
        if (Chance(2)) p.mFlags |= rng() & 0x43f;
        if (Chance(3)) p.mFlags |= 0x40;
        if (Chance(4)) p.mFlags |= 0x80;
        if (Chance(4)) p.mFlags |= 0x100;
        if (Chance(3)) p.mFlags |= cSearchParams::kBlockedPortalsCost;
        return p;
    }
};

cQuadTreeCell *MakeCell(World &w, int32_t column, int32_t row, int32_t level, float size)
{
    void *memory = w.arena.Take(cQuadTreeCell::kSize);
    cQuadTreeCell *cell = w.Ours()
                              ? cQuadTreeCellAdapters::Construct(memory, nullptr, w.depth, column, row, level, size)
                              : static_cast<cQuadTreeCell *>(
                                    w.ctx.Original<CellCtorFn>(0x205200)(memory, w.depth, column, row, level, size));
    cell->AddRef(); // the test's own reference: no release reaches a count of one
    w.cells.push_back(cell);
    return cell;
}

cAStarGraphNode *AddMarker(World &w, cAStarGraphNode *node, std::vector<uint32_t> &kind)
{
    node->AddRef();
    kind.push_back(uint32_t(w.markers.size()));
    w.markers.push_back(node);
    return node;
}

void Link(cAStarGraphNode *a, cAStarGraphNode *b)
{
    a->AddNeighbor(b);
    b->AddNeighbor(a);
}

bool Touch(const cQuadTreeCell *a, const cQuadTreeCell *b)
{
    const float ax0 = float(a->mColumn) * a->mSize, ax1 = ax0 + a->mSize, ay0 = float(a->mRow) * a->mSize, ay1 = ay0 + a->mSize;
    const float bx0 = float(b->mColumn) * b->mSize, bx1 = bx0 + b->mSize, by0 = float(b->mRow) * b->mSize, by1 = by0 + b->mSize;
    const bool xs = ax1 >= bx0 && bx1 >= ax0, ys = ay1 >= by0 && by1 >= ay0;
    return xs && ys && !(ax1 > bx0 && bx1 > ax0 && ay1 > by0 && by1 > ay0);
}

void Build(World &w, uint32_t seed)
{
    Draws d(seed);
    w.depth = int32_t(seed % 7);

    for (uint32_t i = 0; i < 3; ++i) {
        const float x0 = d.Coord(), y0 = d.Coord();
        const float x1 = x0 + float(int(d.Pick(9)) - 4) * 0.5f, y1 = y0 + float(int(d.Pick(9)) - 4) * 0.5f;
        const int32_t level = int32_t(d.Pick(3));
        const cPortalSideWords words0{d.rng(), d.rng()}, words1{d.rng(), d.rng()};
        const uint32_t objectId = d.rng() & 0x200, extra0 = d.rng(), extra1 = d.rng();
        const float width = 1.0f + float(d.Pick(8)) * 0.5f;
        const bool blocked = d.Chance(2), marked = d.Chance(2);
        cPortalBlockedCallback callback = d.Chance(4) ? nullptr : &BlockedCallback;
        auto *portal = ::new (w.arena.Take(sizeof(cPortal))) cPortal(objectId, i, x0, y0, level, 0.5f, extra0, words0, x1, y1,
                                                                      level, 1.5f, extra1, words1, width, blocked, marked,
                                                                      callback, nullptr);
        portal->AddRef();
        w.portals.push_back(portal);
    }

    // The tree: a root, its four children, one child's four children; then the spares.
    MakeCell(w, 0, 0, int32_t(d.Pick(3)), 16.0f);
    w.parents.push_back(0);
    for (int32_t i = 0; i < 4; ++i) {
        cQuadTreeCell *child = MakeCell(w, i & 1, i >> 1, int32_t(d.Pick(3)), 8.0f);
        Call(w, 0x206d30, &cQuadTreeCell::SetChild, w.cells[0], i, child);
    }
    const uint32_t split = 1 + d.Pick(4);
    w.parents.push_back(split);
    const int32_t sc = w.cells[split]->mColumn, sr = w.cells[split]->mRow;
    for (int32_t j = 0; j < 4; ++j) {
        cQuadTreeCell *child = MakeCell(w, 2 * sc + (j & 1), 2 * sr + (j >> 1), int32_t(d.Pick(3)), 4.0f);
        Call(w, 0x206d30, &cQuadTreeCell::SetChild, w.cells[split], j, child);
    }
    for (int32_t s = 0; s < 3; ++s) {
        w.spares.push_back(uint32_t(w.cells.size()));
        MakeCell(w, int32_t(d.Pick(4)), int32_t(d.Pick(4)), int32_t(d.Pick(3)), 4.0f);
    }

    static const float kCosts[] = {1.0f, 0.5f, 1.5f, 2.0f, 4.0f, 2.0e38f, 1.25f, 1.005f};
    // One world in three has leaves that are nearly alike (plain edges of one level, costs close to one shared cost),
    // so Uniform (0x2064d0) gets past its edge and level tests and compares the children's levels and costs.
    const bool alike = d.Chance(3);
    static const float kAlikeCosts[] = {1.0f, 1.005f, 1.5f};
    const float alikeCost = kAlikeCosts[d.Pick(3)];
    for (uint32_t c = 0; c < w.cells.size(); ++c) {
        cQuadTreeCell *cell = w.cells[c];
        if (!cell->HasChildren()) {
            const uint32_t n = alike ? 1 + d.Pick(2) : d.Pick(5);
            for (uint32_t k = 0; k < n; ++k) {
                auto *edge = ::new (w.arena.Take(sizeof(cCellEdge))) cCellEdge;
                for (float &bound : edge->mBounds) bound = std::bit_cast<float>(uint32_t(d.rng()));
                edge->mUnidentified10 = d.rng();
                edge->mCost = kCosts[d.Pick(8)];
                edge->mLevel = d.Chance(2) ? d.Pick(2) : d.Pick(18);
                edge->mSide = uint16_t(d.Pick(3));
                edge->mFlags = uint16_t(d.Pick(2));
                edge->mFlags |= uint16_t((d.rng() & 0xff) << 8);
                edge->mId = d.rng();
                edge->mCallback = d.Chance(3) ? &EdgeCallback : nullptr;
                const uint32_t data = d.Pick(6);
                edge->mData = data < 3 ? static_cast<cIGZUnknown *>(w.portals[data])
                                       : data == 3 ? static_cast<cIGZUnknown *>(w.cells[0]) : nullptr;
                edge->mEvaluated = d.Chance(4);
                edge->mEvaluatedCost = kCosts[d.Pick(8)];
                edge->mEvaluatedLevel = d.Pick(4);
                if (alike) {
                    edge->mSide = 2;
                    edge->mCallback = nullptr;
                    edge->mFlags = cCellEdge::kSetsLevel;
                    edge->mLevel = 1;
                    edge->mCost = d.Chance(6) ? 1.25f : alikeCost;
                }
                cell->mEdges.push_back(edge);
                w.edges.push_back(edge);
            }
        }
        cell->mFlags |= cQuadTreeCell::kCallbackEdgesDirty | cQuadTreeCell::kSide1EdgesDirty |
                        cQuadTreeCell::kSide0EdgesDirty | cQuadTreeCell::kCostDirty | cQuadTreeCell::kUniformDirty;
    }

    std::vector<uint32_t> leaves;
    for (uint32_t c = 0; c < w.cells.size(); ++c)
        if (!w.cells[c]->HasChildren()) leaves.push_back(c);
    auto leaf = [&] { return w.cells[leaves[d.Pick(uint32_t(leaves.size()))]]; };

    for (int i = 0; i < 2; ++i) {
        const float x = d.Coord(), y = d.Coord();
        const int32_t level = int32_t(d.Pick(3));
        void *memory = w.arena.Take(cAStarStartNode::kSize);
        auto *node = w.Ours() ? cAStarNodeAdapters::ConstructStart(memory, nullptr, x, y, level)
                              : static_cast<cAStarStartNode *>(w.ctx.Original<StartCtorFn>(0x20c5e0)(memory, x, y, level));
        node->mCell = leaf();
        AddMarker(w, node, w.starts);
        Link(node, node->mCell);
    }
    for (int i = 0; i < 2; ++i) {
        const float x = d.Coord(), y = d.Coord(), f44 = d.Coord();
        const int32_t level = int32_t(d.Pick(3));
        const uint32_t u48 = d.rng() & 1; // an entry of the goal lists the searches pass (two or three long)
        void *memory = w.arena.Take(cAStarGoalNode::kSize);
        auto *node = w.Ours()
                         ? cAStarNodeAdapters::ConstructGoal(memory, nullptr, x, y, level, u48, f44)
                         : static_cast<cAStarGoalNode *>(w.ctx.Original<GoalCtorFn>(0x20d220)(memory, x, y, level, u48, f44));
        node->mCell = d.Chance(3) ? nullptr : leaf();
        AddMarker(w, node, w.goals);
        if (node->mCell) Link(node, node->mCell);
    }
    for (uint32_t i = 0; i < 7; ++i) {
        cPortal *portal = i < 6 ? w.portals[i / 2] : nullptr;
        const float x = portal ? portal->mSides[i & 1].x : d.Coord(), y = portal ? portal->mSides[i & 1].y : d.Coord();
        const int32_t level = int32_t(d.Pick(3));
        const bool u40 = d.Chance(2);
        void *memory = w.arena.Take(cAStarPortalNode::kSize);
        auto *node = w.Ours() ? cAStarNodeAdapters::ConstructPortal(memory, nullptr, x, y, level, portal, u40)
                              : static_cast<cAStarPortalNode *>(
                                    w.ctx.Original<PortalNodeCtorFn>(0x20c920)(memory, x, y, level, portal, u40));
        AddMarker(w, node, w.portalNodes);
        if (portal) portal->mNodes[i & 1].Assign(node);
        Link(node, leaf());
        if (i & 1) Link(w.markers[w.portalNodes[i - 1]], node);
    }

    // The leaves that touch link both ways; a few more links, duplicates among them.
    for (uint32_t a = 0; a < leaves.size(); ++a)
        for (uint32_t b = a + 1; b < leaves.size(); ++b)
            if (Touch(w.cells[leaves[a]], w.cells[leaves[b]])) Link(w.cells[leaves[a]], w.cells[leaves[b]]);
    for (int i = 0; i < 6; ++i) {
        const size_t a = d.Pick(uint32_t(w.NodeCount())), b = d.Pick(uint32_t(w.NodeCount()));
        w.Node(a)->AddNeighbor(w.Node(b));
    }

    void *memory = w.arena.Take(cAStarSearch::kSize);
    RandomScope random;
    w.search = w.Ours() ? ::new (memory) cAStarSearch
                        : static_cast<cAStarSearch *>(w.ctx.Original<SearchCtorFn>(0x20aaf0)(memory));
}

bool Threaded(cAStarGraphNode *node)
{
    return node->mState == cAStarGraphNode::eSearchState::kOpen && node->mGeneration == cAStarSearch::Generation();
}

void NoteCrossed(World &w, cPortal *crossed, uint16_t side)
{
    w.Note(w.Norm(crossed));
    w.Note(side);
    if (crossed) crossed->Release();
}

void DumpNode(const World &w, cAStarGraphNode *n, std::vector<uint32_t> &out);

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// One drawn call. The draws never depend on results, so both worlds make the same calls.
void Step(World &w, Draws &d, uint32_t step, uint32_t ops)
{
    const uint32_t op = d.Pick(ops);
    w.Note(0x0f000000u | (step << 8) | op);
    cSearchParams params = d.Params();
    cSearchParams *pp = d.Chance(8) ? nullptr : &params;
    cQuadTreeCell *cell = w.cells[d.Pick(uint32_t(w.cells.size()))];
    cAStarGraphNode *node = w.Node(d.Pick(uint32_t(w.NodeCount())));
    cAStarGraphNode *other = w.Node(d.Pick(uint32_t(w.NodeCount())));
    const float fx = d.GridCoord(), fy = d.GridCoord(); // steps start on a cell border, as they do between cells
    // Walks along an axis (one coordinate shared) are common between aligned cells.
    const float tx = d.Chance(4) ? fx : d.Coord(), ty = d.Chance(4) ? fy : d.Coord();
    const float goal[3] = {d.Coord(), d.Coord(), d.Coord()};
    const bool wantCrossed = !d.Chance(4), wantSide = !d.Chance(4), wantCost = !d.Chance(4);
    const uint32_t which = d.rng();

    switch (op) {
    case 0:
        Call(w, 0x206d90, &cQuadTreeCell::Recompute, cell, pp);
        break;
    case 1:
        w.Note(Call(w, 0x2064d0, &cQuadTreeCell::Uniform, cell));
        break;
    case 2:
        w.NoteF(cell->CostScale(pp));
        break;
    case 3:
        if (which % 3 == 0) w.Note(Call(w, 0x206480, &cQuadTreeCell::HasCallbackEdge, cell));
        else if (which % 3 == 1) w.Note(Call(w, 0x2063e0, &cQuadTreeCell::HasSide1Edge, cell));
        else w.Note(Call(w, 0x206430, &cQuadTreeCell::HasSide0Edge, cell));
        break;
    case 4: {
        cPortal *portal = nullptr;
        cCellEdge *edge = nullptr;
        w.Note(Call(w, 0x206070, &cQuadTreeCell::FindPortalEdge, cell, &portal, wantSide ? &edge : nullptr));
        w.Note(w.Norm(edge));
        NoteCrossed(w, portal, 0);
        // The planner's check on the same cell: its own portal crossed (0x206b80, children not looked at).
        float cost = -1.0f;
        cPortal *crossed = nullptr;
        uint16_t side = 7;
        w.Note(Call(w, 0x206b80, &cQuadTreeCell::CrossesPortal, cell, pp, fx, fy, tx, ty, wantCost ? &cost : nullptr,
                    wantCrossed ? &crossed : nullptr, wantSide ? &side : nullptr));
        w.NoteF(cost);
        NoteCrossed(w, crossed, side);
        break;
    }
    case 5: {
        cCellEdge *edge = which % 5 ? w.edges.empty() ? nullptr : w.edges[which % w.edges.size()] : nullptr;
        cPortal *portal = which % 7 ? w.portals[which % 3] : nullptr;
        float cost = -1.0f;
        cPortal *crossed = nullptr;
        uint16_t side = 7;
        w.Note(Call(w, 0x206a90, &cQuadTreeCell::CrossPortal, cell, pp, edge, portal, fx, fy, tx, ty,
                    wantCost ? &cost : nullptr, wantCrossed ? &crossed : nullptr, wantSide ? &side : nullptr));
        w.NoteF(cost);
        NoteCrossed(w, crossed, side);
        break;
    }
    case 6: {
        cPortal *crossed = nullptr;
        uint16_t side = 7;
        w.NoteF(Call(w, 0x205570, &cQuadTreeCell::PathCost, cell, pp, fx, fy, tx, ty, wantCrossed ? &crossed : nullptr,
                     wantSide ? &side : nullptr));
        NoteCrossed(w, crossed, side);
        break;
    }
    case 7: {
        cPortal *crossed = nullptr;
        uint16_t side = 7;
        cQuadTreeCell *via = which % 3 ? w.cells[which % w.cells.size()] : cell; // a step within the cell too
        // Often from one of via's own borders, which counts as inside it (0x205730 compares strictly).
        const float lo = float(via->mColumn) * via->mSize, hi = float(via->mColumn + 1) * via->mSize;
        const float bottom = float(via->mRow) * via->mSize, top = float(via->mRow + 1) * via->mSize;
        const uint32_t onX = (which >> 12) % 4, onY = (which >> 14) % 4;
        const float sx = onX == 1 ? lo : onX == 2 ? hi : fx, sy = onY == 1 ? bottom : onY == 2 ? top : fy;
        // Without params the cells' scales are their raw costs, which differ more often than the level-ruled ones.
        cSearchParams *const viaParams = (which >> 16) % 2 ? nullptr : pp;
        w.NoteF(Call(w, 0x205730, &cQuadTreeCell::PathCostVia, cell, viaParams, sx, sy, tx, ty, via,
                     wantCrossed ? &crossed : nullptr, wantSide ? &side : nullptr));
        NoteCrossed(w, crossed, side);
        break;
    }
    case 8:
    case 9: {
        cAStarGraphNode *target = op == 8 ? static_cast<cAStarGraphNode *>(cell) : node;
        float x = -7.0f, y = -7.0f;
        cPortal *crossed = nullptr;
        uint16_t side = 2;
        w.NoteF(target->StepCost(pp, which % 6 ? other : nullptr, goal, fx, fy, &x, &y, &crossed, &side, which & 0x40));
        w.NoteF(x);
        w.NoteF(y);
        NoteCrossed(w, crossed, side);
        break;
    }
    case 10:
        w.NoteF(Call(w, 0x2063b0, &cQuadTreeCell::FirstLeafCostScale, cell));
        break;
    case 11:
        if (!Threaded(node)) node->ResetSearch();
        break;
    case 12: {
        if (w.spares.empty()) break;
        const uint32_t parent = w.parents[which % w.parents.size()];
        const uint32_t slot = (which >> 8) & 3;
        const uint32_t spareAt = (which >> 12) % w.spares.size();
        const uint32_t spare = w.spares[spareAt];
        cQuadTreeCell *old = w.cells[parent]->mChildren[slot].Get();
        Call(w, 0x206d30, &cQuadTreeCell::SetChild, w.cells[parent], int32_t(slot), w.cells[spare]);
        w.spares.erase(w.spares.begin() + spareAt);
        if (!old->HasChildren()) w.spares.push_back(uint32_t(std::find(w.cells.begin(), w.cells.end(), old) - w.cells.begin()));
        break;
    }
    case 13: {
        if (w.spares.empty()) break;
        // The tree's cell factory 0x207d80 reinitialises cells from its free list, which may still name a parent and
        // hold children: a spare is given either before Init.
        cQuadTreeCell *spare = w.cells[w.spares[which % w.spares.size()]];
        if (which & 0x10000) spare->mParentCell = w.cells[(which >> 17) % w.cells.size()];
        cQuadTreeCell *child = w.cells[w.spares[(which >> 24) % w.spares.size()]];
        if ((which & 0x20000000) && child != spare)
            Call(w, 0x206d30, &cQuadTreeCell::SetChild, spare, int32_t(which >> 22 & 3), child);
        Call(w, 0x206760, &cQuadTreeCell::Init, spare, w.depth, int32_t(which >> 8 & 3), int32_t(which >> 10 & 3),
             int32_t(which >> 12 & 3), 4.0f);
        break;
    }
    case 14:
        cell->mFlags |= which & 0x265;
        // A cached answer may be stale under its dirty bit (an edge went away since it was computed).
        if (which & cQuadTreeCell::kCallbackEdgesDirty) cell->mFlags |= which & cQuadTreeCell::kHasCallbackEdge;
        if (which & cQuadTreeCell::kSide1EdgesDirty) cell->mFlags |= which & cQuadTreeCell::kHasSide1Edge;
        if (which & cQuadTreeCell::kSide0EdgesDirty) cell->mFlags |= which & cQuadTreeCell::kHasSide0Edge;
        if ((which & 0x300) == cQuadTreeCell::kUniformDirty) cell->mFlags &= ~cQuadTreeCell::kUniform;
        // So may its level from an earlier recompute (a parent that was uniform then).
        if (which & 0x80)
            cell->mFlags = (cell->mFlags & ~cQuadTreeCell::kLevelMask) | (which >> 25) % 18 << cQuadTreeCell::kLevelShift;
        if (!w.edges.empty()) w.edges[(which >> 12) % w.edges.size()]->mEvaluated = false;
        w.portals[(which >> 16) % 3]->mStale[(which >> 20) & 1] = true;
        // The planner reopens a side between searches (0x1fec70 calls SetClosed with false at 0x1feccc).
        Call(w, 0x204da0, &cPortal::SetClosed, w.portals[(which >> 21) % 3], uint16_t((which >> 23) & 1), false);
        w.portals[(which >> 24) % 3]->mChanged = false; // so the next unlink or prune shows its flag
        break;
    case 15:
        w.NoteF(node->CostTo(pp, other));
        break;
    case 16:
        // The planner reads and clears a portal's mChanged; clearing them here shows which link change sets it.
        if (which >> 31)
            for (cPortal *portal : w.portals) portal->mChanged = false;
        switch (which % 5) {
        case 0: node->AddNeighbor(other); break;
        case 1: node->RemoveNeighbor(other); break;
        case 2:
            if ((which >> 4) % 8 == 0) node->UnlinkAll();
            else if ((which >> 4) % 8 == 1) w.markers[w.portalNodes[(which >> 8) % w.portalNodes.size()]]->UnlinkAll();
            break;
        case 3: {
            auto *pn = static_cast<cAStarPortalNode *>(w.markers[w.portalNodes[(which >> 4) % w.portalNodes.size()]]);
            if ((which >> 8) % 2 == 0) pn->PruneLinks();
            else w.Note(Call(w, 0x20d000, &cAStarPortalNode::IsBlockedFromHere, pn, pp));
            break;
        }
        default: Link(node, other); break;
        }
        break;
    case 17:
        w.Note(uint32_t(node->IsPortal()) | node->IsGoal() << 1 | node->IsStart() << 2 | node->IsMarker() << 3 |
               node->IsDetached() << 4 | node->IsOffGrid() << 5);
        w.Note(w.Norm(node->TargetCell()));
        w.Note(w.Norm(node->Cell()));
        w.Note(uint32_t(node->Level()));
        {
            // SideOf on the line halfway between the portal's sides counts as side 0.
            cPortal *portal = w.portals[which % 3];
            const cPortalSide &a = portal->mSides[0], &b = portal->mSides[1];
            const bool middle = (which & 0x300) == 0;
            w.Note(Call(w, 0x204db0, &cPortal::SideOf, portal, middle ? (a.x + b.x) * 0.5f : fx,
                        middle ? (a.y + b.y) * 0.5f : fy));
        }
        w.NoteF(node->CostScale(pp));
        if (which % 4 == 0) node->SetLevel(int32_t(which >> 8 & 15));
        if (w.TableId(node) == 4) {
            auto *g = static_cast<cAStarGoalNode *>(node);
            w.NoteF(g->Priority());
            w.Note(g->GoalIndex());
        }
        break;
    case 18: {
        static const uint32_t kIids[] = {cAStarGraphNode::kIidUnknown, cAStarGraphNode::kIid, cAStarStartNode::kIid,
                                         cAStarGoalNode::kIid, cAStarPortalNode::kIid, cPortal::kIid, 0x12345678};
        void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
        const bool found = node->QueryInterface(kIids[which % 7], &out);
        w.Note(found);
        w.Note(w.Norm(out));
        if (found) w.Note(node->Release());
        w.Note(node->AddRef());
        w.Note(node->Release());
        break;
    }
    case 19: {
        std::set<cAStarGraphNode *> starts;
        for (uint32_t s : w.starts)
            if (which & (1u << s)) starts.insert(w.markers[s]);
        if (which & 0x100) starts.insert(cell);
        if (which & 0x200) starts.insert(w.markers[w.goals[0]]);
        params.mHeuristic = &gHeuristic;
        Call(w, 0x20c4b0, &cAStarSearch::Begin, w.search, &params, starts, goal);
        break;
    }
    case 20:
    case 21:
        Call(w, 0x20ac80, &cAStarSearch::Consider, w.search, &params, node, which % 5 ? other : nullptr);
        break;
    case 22: {
        // The search loop's part (0x20b3e0, not under test): the first open node closed and expanded.
        const uint32_t count = 1 + which % 4;
        for (uint32_t k = 0; k < count; ++k) {
            cAStarOpenList &open = *w.search->mOpen;
            cAStarGraphNode *first = open.mFirst;
            w.Note(w.Norm(first));
            if (!first) break;
            open.mFirst = first->mNext;
            if (open.mFirst) open.mFirst->mPrev = nullptr;
            else open.mLast = nullptr;
            first->mPrev = nullptr;
            first->mNext = nullptr;
            first->mState = cAStarGraphNode::eSearchState::kClosed; // as 0x20b3e0 does
            w.search->mClosed->push_back(fx::CountedRef<cAStarGraphNode>(first));
            first->Expand(&params, w.search);
        }
        break;
    }
    case 24: case 25: case 26: case 27: case 28: case 29: {
        // The whole search (0x20b3e0; only PathPlanner_AStarSearch draws these ops): drawn starts, two or three goals
        // to reach (a third is never reached, so the open list runs dry), then the path it leaves in the closed list.
        std::set<cAStarGraphNode *> starts;
        for (uint32_t s : w.starts)
            if (which & (1u << s)) starts.insert(w.markers[s]);
        if (which & 0x100) starts.insert(cell);
        if (which & 0x200) starts.insert(node);
        std::vector<RouteGoal> goals(2 + (which >> 10) % 2);
        params.mHeuristic = &gHeuristic;
        w.Note(Call(w, 0x20b3e0, &cAStarSearch::Search, w.search, &params, starts, goal, goals));
        w.Note(w.search->mGoalIndex);
        for (const auto &closed : *w.search->mClosed) DumpNode(w, closed.Get(), w.log);
        if ((which >> 11) % 4 == 0) Call(w, 0x20b220, &cAStarSearch::BuildPath, w.search, node); // straight onto it
        break;
    }
    default:
        if (which % 3 == 0) Call(w, 0x20b210, &cAStarSearch::Reset, w.search);
        else if (which % 3 == 1) Call(w, 0x20c520, &cAStarSearch::ClearOpen, w.search);
        else Call(w, 0x20c530, &cAStarSearch::ClearClosed, w.search);
        break;
    }
    if (pp) w.Note(params.mLevelLimit);
}

void DumpNode(const World &w, cAStarGraphNode *n, std::vector<uint32_t> &out)
{
    const uint32_t table = w.TableId(n);
    out.insert(out.end(), {0xd0000000u, w.Norm(n), table, Bits(n->mCost), Bits(n->mEstimate), Bits(n->mX), Bits(n->mY),
                           uint32_t(n->mLevel), w.Norm(n->mParent.Get()), uint32_t(n->mNeighbors.size())});
    for (const auto &link : n->mNeighbors) out.push_back(w.Norm(link.Get()));
    out.insert(out.end(), {n->mGeneration, uint32_t(n->mState), n->mRefCount, n->mFixedPosition, w.Norm(n->mPrev),
                           w.Norm(n->mNext)});
    if (table == 3) {
        const auto *s = static_cast<const cAStarStartNode *>(n);
        out.insert(out.end(), {w.Norm(s->mCell), Bits(s->mAngle), Bits(s->mWeight)});
    } else if (table == 4) {
        const auto *g = static_cast<const cAStarGoalNode *>(n);
        out.insert(out.end(), {w.Norm(g->mCell), g->mFirstGeneration, Bits(g->mPriority), g->mGoalIndex,
                               g->mReached, g->mStale});
    } else if (table == 5) {
        const auto *p = static_cast<const cAStarPortalNode *>(n);
        out.insert(out.end(), {w.Norm(p->mPortal.Get()), p->mSide});
    } else if (table == 6) {
        const auto *c = static_cast<const cQuadTreeCell *>(n);
        for (const auto &child : c->mChildren) out.push_back(w.Norm(child.Get()));
        out.insert(out.end(), {w.Norm(c->mParentCell), uint32_t(c->mColumn), uint32_t(c->mRow), Bits(c->mSize),
                               uint32_t(c->mDepth), Bits(c->mCostScale), c->mFlags, uint32_t(c->mEdges.size())});
        for (const cCellEdge *e : c->mEdges) out.push_back(w.Norm(e));
    }
}

std::vector<uint32_t> Dump(const World &w)
{
    std::vector<uint32_t> out;
    for (size_t i = 0; i < w.NodeCount(); ++i) DumpNode(w, w.Node(i), out);
    for (const cCellEdge *e : w.edges)
        out.insert(out.end(), {0xe0000000u, w.Norm(e), Bits(e->mCost), e->mLevel, e->mSide, e->mFlags, P(e->mCallback),
                               w.Norm(e->mData), e->mEvaluated, Bits(e->mEvaluatedCost), e->mEvaluatedLevel});
    for (const cPortal *p : w.portals)
        out.insert(out.end(), {0xf0000000u, w.Norm(p), w.Norm(p->mNodes[0].Get()), w.Norm(p->mNodes[1].Get()),
                               Bits(p->mWidth), p->mBlocked[0], p->mBlocked[1], p->mStale[0], p->mStale[1], p->mChanged,
                               p->mClosed[0], p->mClosed[1], p->mRefCount});
    const cAStarSearch *s = w.search;
    uint32_t random[3];
    std::memcpy(random, &s->mRandom, sizeof(random));
    out.insert(out.end(), {0xa0000000u, w.TableId(s), Bits(s->mGoal[0]), Bits(s->mGoal[1]), Bits(s->mGoal[2]),
                           w.Norm(s->mOpen->mFirst), w.Norm(s->mOpen->mLast), w.Norm(s->mOpen->mEnd), s->mGoalIndex,
                           random[0], random[1], random[2], uint32_t(s->mClosed->size())});
    for (const auto &closed : *s->mClosed) out.push_back(w.Norm(closed.Get()));
    out.push_back(cAStarSearch::Generation());
    return out;
}

// Every reference between the objects dropped, then each destroyed in place (its table's destructor, flag 0).
void TearDown(World &w)
{
    w.search->~cAStarSearch();
    for (size_t i = 0; i < w.NodeCount(); ++i) {
        cAStarGraphNode *n = w.Node(i);
        n->mNeighbors.clear();
        n->mParent.Reset();
    }
    for (cQuadTreeCell *c : w.cells)
        for (auto &child : c->mChildren) child.Reset();
    for (uint32_t i : w.portalNodes) static_cast<cAStarPortalNode *>(w.markers[i])->mPortal.Reset();
    for (cPortal *p : w.portals) {
        p->mNodes[0].Reset();
        p->mNodes[1].Reset();
    }
    for (size_t i = 0; i < w.NodeCount(); ++i) w.Node(i)->~cAStarGraphNode();
    for (cPortal *p : w.portals) p->~cPortal();
}

void RunWorld(World &w, uint32_t seed, uint32_t steps, uint32_t ops = 24)
{
    gWorld = &w;
    cAStarSearch::Generation() = uint16_t(0xfff0 + seed % 32); // wraps within some runs
    Build(w, seed);
    Draws d(seed * 7919u + 1);
    for (uint32_t s = 0; s < steps; ++s) Step(w, d, s, ops);
    gWorld = nullptr;
}

// A start node, a goal node and the search, each made by the image's constructor on the original side.
cAStarStartNode *MakeStart(World &w, float x, float y)
{
    void *memory = w.arena.Take(cAStarStartNode::kSize);
    auto *node = w.Ours() ? cAStarNodeAdapters::ConstructStart(memory, nullptr, x, y, 0)
                          : static_cast<cAStarStartNode *>(w.ctx.Original<StartCtorFn>(0x20c5e0)(memory, x, y, 0));
    AddMarker(w, node, w.starts);
    return node;
}

cAStarGoalNode *MakeGoal(World &w, float x, float y, uint32_t index, float priority)
{
    void *memory = w.arena.Take(cAStarGoalNode::kSize);
    auto *node = w.Ours() ? cAStarNodeAdapters::ConstructGoal(memory, nullptr, x, y, 0, index, priority)
                          : static_cast<cAStarGoalNode *>(
                                w.ctx.Original<GoalCtorFn>(0x20d220)(memory, x, y, 0, index, priority));
    AddMarker(w, node, w.goals);
    return node;
}

void MakeSearch(World &w)
{
    void *memory = w.arena.Take(cAStarSearch::kSize);
    RandomScope random;
    w.search = w.Ours() ? ::new (memory) cAStarSearch
                        : static_cast<cAStarSearch *>(w.ctx.Original<SearchCtorFn>(0x20aaf0)(memory));
}

// A lot of 8x8 leaves of side 2 with no tree above them: every touching pair linked (corners too), some longer links
// (up to three cells apart, one way or both), drawn costs and levels, starts near one corner and goals near the
// opposite one. Searches across it find long, crooked paths, so the straightening's detours and skips get taken.
void BuildGrid(World &w, uint32_t seed)
{
    Draws d(seed);
    w.depth = int32_t(seed % 7);
    constexpr int32_t kSide = 8;
    static const float kCosts[] = {1.0f, 0.5f, 1.5f, 2.0f, 4.0f, 1.25f, 3.0f, 8.0f};
    for (int32_t row = 0; row < kSide; ++row) {
        for (int32_t column = 0; column < kSide; ++column) {
            cQuadTreeCell *cell = MakeCell(w, column, row, int32_t(d.Pick(2)), 2.0f);
            const uint32_t n = 1 + d.Pick(2);
            for (uint32_t k = 0; k < n; ++k) {
                auto *edge = ::new (w.arena.Take(sizeof(cCellEdge))) cCellEdge;
                edge->mCost = kCosts[d.Pick(8)];
                edge->mLevel = d.Chance(4) ? d.Pick(4) : 0;
                edge->mSide = 2;
                edge->mFlags = uint16_t(d.Pick(2));
                cell->mEdges.push_back(edge);
                w.edges.push_back(edge);
            }
            cell->mFlags |= cQuadTreeCell::kCallbackEdgesDirty | cQuadTreeCell::kSide1EdgesDirty |
                            cQuadTreeCell::kSide0EdgesDirty | cQuadTreeCell::kCostDirty | cQuadTreeCell::kUniformDirty;
        }
    }
    auto at = [&](int32_t column, int32_t row) { return w.cells[size_t(row * kSide + column)]; };
    for (size_t a = 0; a < w.cells.size(); ++a)
        for (size_t b = a + 1; b < w.cells.size(); ++b)
            if (Touch(w.cells[a], w.cells[b])) Link(w.cells[a], w.cells[b]);
    const int links = 8 + int(d.Pick(120));
    for (int i = 0; i < links; ++i) {
        const int32_t c0 = int32_t(d.Pick(kSide)), r0 = int32_t(d.Pick(kSide));
        const int32_t c1 = std::clamp(c0 + int32_t(d.Pick(7)) - 3, 0, kSide - 1);
        const int32_t r1 = std::clamp(r0 + int32_t(d.Pick(7)) - 3, 0, kSide - 1);
        // Mostly one way: a link back towards the starts is no step for the search but is one for the skips.
        if (d.Chance(4)) Link(at(c0, r0), at(c1, r1));
        else at(c0, r0)->AddNeighbor(at(c1, r1));
    }

    for (int i = 0; i < 2; ++i) {
        const int32_t column = int32_t(d.Pick(2)), row = int32_t(d.Pick(2));
        const float x = 2.0f * float(column) + float(d.Pick(9)) * 0.25f, y = 2.0f * float(row) + float(d.Pick(9)) * 0.25f;
        cAStarStartNode *node = MakeStart(w, x, y);
        node->mCell = at(column, row);
        Link(node, node->mCell);
    }
    for (int i = 0; i < 2; ++i) {
        const int32_t column = kSide - 1 - int32_t(d.Pick(3)), row = kSide - 1 - int32_t(d.Pick(3));
        const float x = 2.0f * float(column) + float(d.Pick(9)) * 0.25f, y = 2.0f * float(row) + float(d.Pick(9)) * 0.25f;
        cAStarGoalNode *node = MakeGoal(w, x, y, uint32_t(i), float(d.Pick(2)));
        node->mCell = at(column, row);
        Link(node, node->mCell);
    }
    MakeSearch(w);
}

// Searches across a grid world, costs redrawn between them; each logs its result and the path in the closed list.
void RunGrid(World &w, uint32_t seed, uint32_t searches)
{
    gWorld = &w;
    cAStarSearch::Generation() = uint16_t(0xfff0 + seed % 32);
    BuildGrid(w, seed);
    Draws d(seed * 104729u + 3);
    for (uint32_t s = 0; s < searches; ++s) {
        cSearchParams params;
        params.mObjectId = nullptr;
        params.mPlanner = reinterpret_cast<cPathPlanner *>(uintptr_t(d.rng())); // likewise
        params.mHeuristic = &gHeuristic;
        params.mLevelLimit = d.Chance(3) ? d.Pick(4) : 19;
        if (d.Chance(4)) params.mFlags |= d.rng() & 0x43f;
        std::set<cAStarGraphNode *> starts;
        const uint32_t which = d.rng();
        for (uint32_t k : w.starts)
            if (which & (1u << k) || starts.empty()) starts.insert(w.markers[k]);
        const float goal[3] = {d.Coord(), d.Coord(), d.Coord()};
        std::vector<RouteGoal> goals(2 + (which >> 8) % 2);
        for (uint32_t k : w.goals) { // the planner makes its goal nodes afresh for each search
            auto *goalNode = static_cast<cAStarGoalNode *>(w.markers[k]);
            goalNode->mReached = false;
            goalNode->mStale = false;
        }
        w.Note(0x5e000000u | s);
        w.Note(Call(w, 0x20b3e0, &cAStarSearch::Search, w.search, &params, starts, goal, goals));
        w.Note(w.search->mGoalIndex);
        for (const auto &closed : *w.search->mClosed) DumpNode(w, closed.Get(), w.log);
        for (int k = 0; k < 6; ++k) {
            cCellEdge *edge = w.edges[d.Pick(uint32_t(w.edges.size()))];
            edge->mCost = float(1 + d.Pick(12)) * 0.5f;
        }
        for (cQuadTreeCell *cell : w.cells) cell->mFlags |= cQuadTreeCell::kCostDirty;
    }
    gWorld = nullptr;
}

template <class V> void CompareRun(difftest::Context &ctx, const char *what, uint32_t seed, const V &a, const V &b)
{
    ++ctx.cases;
    const size_t at = vtpair::FirstDiff(a, b);
    if (at == a.size() && a.size() == b.size()) return;
    const uint32_t x = at < a.size() ? a[at] : 0xffffffffu, y = at < b.size() ? b[at] : 0xffffffffu;
    // The last step marker before the difference, to find the call.
    uint32_t marker = 0;
    for (size_t i = 0; i < at && i < a.size(); ++i)
        if ((a[i] & 0xff000000u) == 0x0f000000u || (a[i] & 0xf0000000u) == 0xd0000000u) marker = a[i];
    ctx.Fail("%s seed %u: word %zu differs (original %08x, ours %08x; after %08x; sizes %zu / %zu)", what, seed, at, x,
             y, marker, a.size(), b.size());
}

// ---- scripted worlds: the straightening's thresholds ---------------------------------------------------------------

// A plain graph node whose step costs the test sets, to put the straightening (inlined in 0x20b3e0) exactly on its
// thresholds: the search's own steps (they ask for the portal crossed) cost mSearchStep; the straightening's step from
// mScriptedFrom costs mScriptedCost and ends half a unit to the right of the node; any other of its steps costs nothing
// and ends on the node. Every other slot is ours on both sides, so only the search differs between the worlds.
class cScriptedNode : public cAStarGraphNode {
public:
    using cAStarGraphNode::cAStarGraphNode;
    float StepCost(cSearchParams *, cAStarGraphNode *from, const float *, float, float, float *outX, float *outY,
                   cPortal **crossed, uint16_t *, bool) override
    {
        *outX = mX;
        *outY = mY;
        if (crossed) return mSearchStep;
        if (from != mScriptedFrom) return 0.0f;
        *outX = mX + 0.5f;
        return mScriptedCost;
    }

    float mSearchStep = 0.0f;
    cAStarGraphNode *mScriptedFrom = nullptr;
    float mScriptedCost = 0.0f;
};

cScriptedNode *AddScripted(World &w, float x, float y)
{
    auto *node = ::new (w.arena.Take(sizeof(cScriptedNode))) cScriptedNode(x, y, 0);
    AddMarker(w, node, w.scripted);
    return node;
}

// A start, `count` scripted nodes and a goal along the x axis, each linked one way to the next; the nodes returned.
std::vector<cScriptedNode *> BuildChain(World &w, size_t count)
{
    cAStarStartNode *start = MakeStart(w, 0.0f, 0.0f);
    std::vector<cScriptedNode *> chain;
    cAStarGraphNode *last = start;
    for (size_t i = 0; i < count; ++i) {
        chain.push_back(AddScripted(w, float(i + 1), 0.0f));
        last->AddNeighbor(chain.back());
        last = chain.back();
    }
    last->AddNeighbor(MakeGoal(w, float(count + 1), 0.0f, 0, 0.0f));
    MakeSearch(w);
    return chain;
}

// One search from the start to the goal node, the goal list `goalSlots` long (more slots than goal nodes: the search
// runs until the open list is dry). The search's generator is put on its fixed point (0x80000000 times any odd number
// is itself, and RandomDoubleUniform 0x1b8c78 then returns exactly 0), so no step gains jitter and every cost is exact.
void RunScripted(World &w, size_t goalSlots)
{
    cSearchParams params;
    params.mObjectId = nullptr;
    params.mHeuristic = &gHeuristic;
    params.mLevelLimit = 19;
    auto *goalNode = static_cast<cAStarGoalNode *>(w.markers[w.goals[0]]);
    goalNode->mReached = false;
    goalNode->mStale = false;
    w.search->mRandom.mRealSeed = INT32_MIN;
    const std::set<cAStarGraphNode *> starts{w.markers[w.starts[0]]};
    const float goal[3] = {goalNode->mX, goalNode->mY, 0.0f};
    const std::vector<RouteGoal> goals(goalSlots);
    w.Note(Call(w, 0x20b3e0, &cAStarSearch::Search, w.search, &params, starts, goal, goals));
    w.Note(w.search->mGoalIndex);
    for (const auto &closed : *w.search->mClosed) DumpNode(w, closed.Get(), w.log);
}

// The four changes, each set up so that its saving is exactly `saving` on the first step of the first pass (mid is the
// goal's parent M, behind its parent B; the search's costs make ahead's and the far node's costs equal, so the saving is
// the scripted step alone).
enum class eChange { kSlide, kSkipOne, kSkipTwo, kReroute };

void BuildChange(World &w, eChange change, float saving)
{
    switch (change) {
    case eChange::kSlide: { // S-B-M-G: M slid from B
        const auto chain = BuildChain(w, 2);
        chain[0]->mSearchStep = 1.0f;
        chain[1]->mScriptedFrom = chain[0];
        chain[1]->mScriptedCost = saving;
        break;
    }
    case eChange::kSkipOne: { // S-N-B-M-G, M linked to N: M past B
        const auto chain = BuildChain(w, 3);
        chain[0]->mSearchStep = 1.0f;
        chain[2]->AddNeighbor(chain[0]);
        chain[2]->mScriptedFrom = chain[0];
        chain[2]->mScriptedCost = saving;
        break;
    }
    case eChange::kSkipTwo: { // S-Y-F-B-M-G, M linked to Y: M past B and F
        const auto chain = BuildChain(w, 4);
        chain[0]->mSearchStep = 1.0f;
        chain[3]->AddNeighbor(chain[0]);
        chain[3]->mScriptedFrom = chain[0];
        chain[3]->mScriptedCost = saving;
        break;
    }
    case eChange::kReroute: { // S-B-M-G, M linked to V and V to B: M through V (left open: its search step is dear)
        const auto chain = BuildChain(w, 2);
        cScriptedNode *via = AddScripted(w, 2.0f, 1.0f);
        chain[0]->mSearchStep = 1.0f;
        via->mSearchStep = 100.0f;
        chain[1]->AddNeighbor(via);
        via->AddNeighbor(chain[0]);
        chain[1]->mScriptedFrom = via;
        chain[1]->mScriptedCost = saving;
        break;
    }
    }
}

// Runs one scripted world on both sides and compares the logs and objects.
template <class BuildFn> void CompareScripted(difftest::Context &ctx, const char *what, uint32_t c, BuildFn build)
{
    World a(vtpair::Side::Original, ctx), b(vtpair::Side::Ours, ctx);
    for (World *w : {&a, &b}) {
        gWorld = w;
        cAStarSearch::Generation() = uint16_t(0xfff8 + c % 16); // wraps in some cases
        build(*w);
        gWorld = nullptr;
    }
    CompareRun(ctx, what, c, a.log, b.log);
    CompareRun(ctx, what, c, Dump(a), Dump(b));
    TearDown(a);
    TearDown(b);
}

} // namespace

// The graph and the search, both worlds, every drawn call.
DIFF_TEST(PathPlanner_AStarGraph, 0x20ac80)
{
    const uint16_t savedGeneration = cAStarSearch::Generation();
    for (uint32_t seed = 1; seed <= 120; ++seed) {
        World a(vtpair::Side::Original, ctx), b(vtpair::Side::Ours, ctx);
        RunWorld(a, seed, 400);
        RunWorld(b, seed, 400);
        CompareRun(ctx, "log", seed, a.log, b.log);
        CompareRun(ctx, "objects", seed, Dump(a), Dump(b));
        TearDown(a);
        TearDown(b);
    }
    cAStarSearch::Generation() = savedGeneration;
}

// The same worlds and script with whole searches drawn one step in five: the loop, the goal choice, the straightening
// and the path left in the closed list (each search logs every node on it), between the graph changes of the other ops.
DIFF_TEST(PathPlanner_AStarSearch, 0x20b3e0)
{
    // The original's path set takes its nodes from the game's allocator service (0x204140) and its goal table and
    // closed-list growth from the game's new and delete, here ours.
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    const uint16_t savedGeneration = cAStarSearch::Generation();
    for (uint32_t seed = 1; seed <= 150; ++seed) {
        World a(vtpair::Side::Original, ctx), b(vtpair::Side::Ours, ctx);
        RunWorld(a, seed, 160, 30);
        RunWorld(b, seed, 160, 30);
        CompareRun(ctx, "log", seed, a.log, b.log);
        CompareRun(ctx, "objects", seed, Dump(a), Dump(b));
        TearDown(a);
        TearDown(b);
    }
    cAStarSearch::Generation() = savedGeneration;
}

// Whole searches across 8x8 grids from corner to corner: long paths, so the straightening's reroutes and skips (one
// node and two) are taken and change the path left in the closed list.
DIFF_TEST(PathPlanner_AStarSearchGrid, 0x20b3e0)
{
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    const uint16_t savedGeneration = cAStarSearch::Generation();
    for (uint32_t seed = 1; seed <= 150; ++seed) {
        World a(vtpair::Side::Original, ctx), b(vtpair::Side::Ours, ctx);
        RunGrid(a, seed, 16);
        RunGrid(b, seed, 16);
        CompareRun(ctx, "grid log", seed, a.log, b.log);
        CompareRun(ctx, "grid objects", seed, Dump(a), Dump(b));
        TearDown(a);
        TearDown(b);
    }
    cAStarSearch::Generation() = savedGeneration;
}

// The straightening on its thresholds, in scripted worlds with exact costs: each change at a saving of exactly
// -1e-05f (refused: the original takes a change only below it, 0x20c36d comiss + jbe), one float either side, and well
// below; the 4000-step cap on a pass (0x20b734, a chain of more nodes than that with the only worthwhile slide on step
// 4000); and a detour's via whose search state is stale (left from an earlier search) being reset before use.
DIFF_TEST(PathPlanner_AStarStraightenEdges, 0x20b3e0)
{
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    const uint16_t savedGeneration = cAStarSearch::Generation();
    constexpr float kTie = -1e-05f;
    const float savings[] = {kTie, std::nextafter(kTie, -1.0f), std::nextafter(kTie, 0.0f), -0.5f};
    uint32_t c = 0;
    for (eChange change : {eChange::kSlide, eChange::kSkipOne, eChange::kSkipTwo, eChange::kReroute}) {
        for (float saving : savings) {
            CompareScripted(ctx, "threshold", ++c, [&](World &w) {
                BuildChange(w, change, saving);
                RunScripted(w, 1);
            });
        }
    }

    // A pass looks at no more than 4000 nodes: the chain's fifth node (step 4000 from the goal) slides only past it.
    for (size_t extra : {0u, 1u, 2u}) {
        CompareScripted(ctx, "step cap", ++c, [&](World &w) {
            const auto chain = BuildChain(w, 4005 + extra);
            cScriptedNode *capped = chain[chain.size() - 1 - 4000];
            capped->mScriptedFrom = chain[chain.size() - 2 - 4000];
            capped->mScriptedCost = -1.0f;
            RunScripted(w, 1);
        });
    }

    // S-B-M-G with M linked to V, V to B and to W. The first search runs until the open list is dry (two goal slots,
    // one goal node), so V is expanded and W gets V's search state; the second stops at the goal with V still open, the
    // reroute through V puts it on the path, and the next step tries W as a detour from V: W's state, from the first
    // search, is reset first (slot 19, as the generation is stale).
    for (float wSearchStep : {0.0f, 2.0f}) {
        CompareScripted(ctx, "stale via", ++c, [&](World &w) {
            BuildChange(w, eChange::kReroute, -1.0f);
            cScriptedNode *via = static_cast<cScriptedNode *>(w.markers[w.scripted[2]]);
            cScriptedNode *stale = AddScripted(w, 1.0f, 1.0f);
            stale->mSearchStep = wSearchStep;
            via->AddNeighbor(stale);
            RunScripted(w, 2);
            RunScripted(w, 1);
        });
    }
    cAStarSearch::Generation() = savedGeneration;
}

// PathCostVia (0x205730) on its own, many calls per world: steps that start on via's borders (inside it: the
// comparisons are strict), steps within one cell (the weights then share one scale, so only rounding shows), and raw
// and level-ruled scales.
DIFF_TEST(PathPlanner_QuadTreePathCostVia, 0x205730)
{
    const uint16_t savedGeneration = cAStarSearch::Generation();
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        World a(vtpair::Side::Original, ctx), b(vtpair::Side::Ours, ctx);
        for (World *w : {&a, &b}) {
            gWorld = w;
            cAStarSearch::Generation() = uint16_t(0xfff0 + seed % 32);
            Build(*w, seed);
            Draws d(seed * 31u + 7);
            for (uint32_t k = 0; k < 200; ++k) {
                cQuadTreeCell *cell = w->cells[d.Pick(uint32_t(w->cells.size()))];
                cQuadTreeCell *via = d.Chance(3) ? cell : w->cells[d.Pick(uint32_t(w->cells.size()))];
                cSearchParams params = d.Params();
                cSearchParams *pp = d.Chance(2) ? nullptr : &params;
                const float lo = float(via->mColumn) * via->mSize, hi = float(via->mColumn + 1) * via->mSize;
                const float bottom = float(via->mRow) * via->mSize, top = float(via->mRow + 1) * via->mSize;
                const uint32_t onX = d.Pick(4), onY = d.Pick(4);
                const float fx = onX == 1 ? lo : onX == 2 ? hi : d.Coord();
                const float fy = onY == 1 ? bottom : onY == 2 ? top : d.Coord();
                const float tx = d.Chance(4) ? fx : d.Coord(), ty = d.Chance(4) ? fy : d.Coord();
                const bool wantCrossed = !d.Chance(4), wantSide = !d.Chance(4);
                cPortal *crossed = nullptr;
                uint16_t side = 7;
                w->NoteF(Call(*w, 0x205730, &cQuadTreeCell::PathCostVia, cell, pp, fx, fy, tx, ty, via,
                              wantCrossed ? &crossed : nullptr, wantSide ? &side : nullptr));
                NoteCrossed(*w, crossed, side);
            }
            gWorld = nullptr;
        }
        CompareRun(ctx, "log", seed, a.log, b.log);
        CompareRun(ctx, "objects", seed, Dump(a), Dump(b));
        TearDown(a);
        TearDown(b);
    }
    cAStarSearch::Generation() = savedGeneration;
}

// Consider's improvement re-sort among open nodes estimated the same: the improved node moves up past the nodes
// estimated strictly above it (0x20ac80). The open estimates are small whole numbers, so ties are common, and the new
// estimate is exact: the node lies on the goal (heuristic 0) and the step to it is a 3-4-5 triangle.
DIFF_TEST(PathPlanner_AStarConsiderTies, 0x20ac80)
{
    using ConsiderFn = void(__thiscall *)(cAStarSearch *, cSearchParams *, cAStarGraphNode *, cAStarGraphNode *);
    std::mt19937 rng(0x71e5);
    for (int c = 0; c < 400; ++c) {
        const uint32_t seed = rng();
        std::vector<uint32_t> out[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 d(seed);
            std::optional<cAStarSearch> search;
            {
                RandomScope random;
                search.emplace();
            }
            const float gx = float(d() % 8), gy = float(d() % 8);
            search->mGoal[0] = gx;
            search->mGoal[1] = gy;
            search->mGoal[2] = 0.0f;
            cSearchParams params;
            params.mHeuristic = &gHeuristic;

            // nodes[0] is the neighbour the new path comes from; nodes[1] the improved node; the rest open.
            const uint32_t count = 2 + d() % 7;
            std::vector<std::unique_ptr<cAStarStartNode>> nodes;
            for (uint32_t k = 0; k < count; ++k) {
                nodes.push_back(std::make_unique<cAStarStartNode>(k == 1 ? gx : gx + 3.0f, k == 1 ? gy : gy + 4.0f, 0));
                nodes.back()->AddRef();
            }
            cAStarGraphNode *from = nodes[0].get();
            cAStarGraphNode *node = nodes[1].get();
            from->mCost = float(d() % 3);
            std::vector<cAStarGraphNode *> open;
            for (uint32_t k = 1; k < count; ++k) {
                cAStarGraphNode *n = nodes[k].get();
                n->mGeneration = cAStarSearch::Generation();
                n->mState = cAStarGraphNode::eSearchState::kOpen;
                n->mEstimate = k == 1 ? float(5 + d() % 6) : float(d() % 11);
                n->mCost = n->mEstimate;
                open.push_back(n);
            }
            std::stable_sort(open.begin(), open.end(),
                             [](cAStarGraphNode *a, cAStarGraphNode *b) { return a->mEstimate < b->mEstimate; });
            cAStarOpenList &list = *search->mOpen;
            for (size_t k = 0; k < open.size(); ++k) {
                open[k]->mPrev = k ? open[k - 1] : list.mEnd;
                open[k]->mNext = k + 1 < open.size() ? open[k + 1] : list.mEnd;
            }
            list.mFirst = open.front();
            list.mLast = open.back();

            if (side == 0) ctx.Original<ConsiderFn>(0x20ac80)(&*search, &params, node, from);
            else search->Consider(&params, node, from);

            auto index = [&](const cAStarGraphNode *n) -> uint32_t {
                for (uint32_t k = 0; k < count; ++k)
                    if (nodes[k].get() == n) return k;
                return n ? 0xeeeeeeeeu : 0xffffffffu;
            };
            std::vector<uint32_t> &o = out[side];
            for (const cAStarGraphNode *n = list.mFirst; n && o.size() < 64; n = n->mNext)
                o.insert(o.end(), {index(n), index(n->mPrev), Bits(n->mEstimate)});
            o.insert(o.end(), {index(list.mFirst), index(list.mLast), Bits(node->mCost), Bits(node->mX), Bits(node->mY),
                               index(node->mParent.Get()), uint32_t(node->mState)});

            list.mFirst = list.mLast = nullptr;
            for (auto &n : nodes) n->mPrev = n->mNext = nullptr;
            nodes[1].reset(); // its parent first
            search.reset();
        }
        CompareRun(ctx, "consider ties", seed, out[0], out[1]);
    }
}

// The marker nodes' constructors and complete destructors, on drawn memory.
DIFF_TEST(PathPlanner_AStarNodeLifetime, 0x20c5e0)
{
    std::mt19937 rng(0x261211u);
    alignas(16) uint8_t a[0x50], b[0x50];
    for (int c = 0; c < 300; ++c) {
        const uint32_t kind = c % 3;
        const uint32_t seed = rng();
        std::mt19937 da(seed), db(seed);
        Draw(da, a, sizeof(a));
        Draw(db, b, sizeof(b));
        const float x = float(int(rng() % 2001) - 1000) / 8.0f, y = float(int(rng() % 2001) - 1000) / 8.0f;
        const int32_t level = int32_t(rng() % 8) - 2;
        const uint32_t u48 = rng();
        const float f44 = float(int(rng() % 200)) / 4.0f;
        const bool u40 = rng() & 1;
        cPortalSideWords words{};
        cPortal pa(0, 1, 0, 0, 0, 0, 0, words, 1, 1, 0, 0, 0, words, 2, false, false, nullptr, 0);
        cPortal pb(0, 1, 0, 0, 0, 0, 0, words, 1, 1, 0, 0, 0, words, 2, false, false, nullptr, 0);
        pa.AddRef();
        pb.AddRef();
        const bool withPortal = rng() % 4 != 0;
        size_t size = 0;
        uint32_t table = 0;
        uint32_t dtor = 0;
        if (kind == 0) {
            ctx.Original<StartCtorFn>(0x20c5e0)(a, x, y, level);
            cAStarNodeAdapters::ConstructStart(b, nullptr, x, y, level);
            size = cAStarStartNode::kSize;
            table = kStartTable;
            dtor = 0x20c640;
        } else if (kind == 1) {
            ctx.Original<GoalCtorFn>(0x20d220)(a, x, y, level, u48, f44);
            cAStarNodeAdapters::ConstructGoal(b, nullptr, x, y, level, u48, f44);
            size = cAStarGoalNode::kSize;
            table = kGoalTable;
            dtor = 0x20d540; // no destructor of its own
        } else {
            ctx.Original<PortalNodeCtorFn>(0x20c920)(a, x, y, level, withPortal ? &pa : nullptr, u40);
            cAStarNodeAdapters::ConstructPortal(b, nullptr, x, y, level, withPortal ? &pb : nullptr, u40);
            size = cAStarPortalNode::kSize;
            table = kPortalNodeTable;
            dtor = 0x20c9b0;
            ++ctx.cases;
            if (reinterpret_cast<cAStarPortalNode *>(a)->mPortal.Get() != (withPortal ? &pa : nullptr) ||
                reinterpret_cast<cAStarPortalNode *>(b)->mPortal.Get() != (withPortal ? &pb : nullptr) ||
                pa.mRefCount != pb.mRefCount)
                ctx.Fail("portal node case %d: the portal held differently (counts %u / %u)", c, pa.mRefCount, pb.mRefCount);
        }
        CompareTables(ctx, "node constructor", c, a, b, table);
        uint8_t ca[0x50], cb[0x50];
        std::memcpy(ca, a, size);
        std::memcpy(cb, b, size);
        std::memset(ca, 0, 4);
        std::memset(cb, 0, 4);
        if (kind == 2) {
            std::memset(ca + 0x3c, 0, 4);
            std::memset(cb + 0x3c, 0, 4);
        }
        Unchecked(ca, cb, 0x2a, 0x2c);
        Unchecked(ca, cb, 0x2d, 0x2e);
        Unchecked(ca, cb, 0x31, 0x34);
        if (kind == 1) {
            Unchecked(ca, cb, 0x42, 0x44);
            Unchecked(ca, cb, 0x4e, 0x50);
        }
        if (kind == 2) Unchecked(ca, cb, 0x41, 0x44);
        CompareBytes(ctx, "node constructor", c, ca, cb, size);

        // Destroyed with links both ways to a start node each side holds.
        auto *na = reinterpret_cast<cAStarGraphNode *>(a);
        auto *nb = reinterpret_cast<cAStarGraphNode *>(b);
        cAStarStartNode sa(0, 0, 0), sb(0, 0, 0);
        sa.AddRef();
        sb.AddRef();
        na->AddRef(); // the owner's reference: unlinking never releases it to the end
        nb->AddRef();
        const uint32_t links = rng() % 4;
        for (uint32_t k = 0; k < links; ++k) {
            na->AddNeighbor(&sa);
            sa.AddNeighbor(na);
            nb->AddNeighbor(&sb);
            sb.AddNeighbor(nb);
        }
        if (rng() & 1) {
            na->mParent.Assign(&sa);
            nb->mParent.Assign(&sb);
        }
        std::vector<size_t> fa, fb;
        {
            difftest::FreeRecorder rec;
            ctx.Original<DtorFn>(dtor)(a);
            fa = Frees(rec);
        }
        {
            difftest::FreeRecorder rec;
            if (kind == 0) reinterpret_cast<cAStarStartNode *>(b)->cAStarStartNode::~cAStarStartNode();
            else if (kind == 1) nb->cAStarGraphNode::~cAStarGraphNode();
            else reinterpret_cast<cAStarPortalNode *>(b)->cAStarPortalNode::~cAStarPortalNode();
            fb = Frees(rec);
        }
        CompareFrees(ctx, "node destructor", c, fa, fb);
        CompareTables(ctx, "node destructor", c, a, b, kGraphTable);
        ++ctx.cases;
        if (sa.mRefCount != sb.mRefCount || sa.mNeighbors.size() != sb.mNeighbors.size() || pa.mRefCount != pb.mRefCount)
            ctx.Fail("node destructor case %d: neighbour count %u / %u, links %zu / %zu, portal count %u / %u", c,
                     sa.mRefCount, sb.mRefCount, sa.mNeighbors.size(), sb.mNeighbors.size(), pa.mRefCount, pb.mRefCount);
        std::memcpy(ca, a, size);
        std::memcpy(cb, b, size);
        std::memset(ca, 0, 4);
        std::memset(cb, 0, 4);
        if (kind == 2) {
            std::memset(ca + 0x3c, 0, 4);
            std::memset(cb + 0x3c, 0, 4);
        }
        Unchecked(ca, cb, 0x2a, 0x2c);
        Unchecked(ca, cb, 0x2d, 0x2e);
        Unchecked(ca, cb, 0x31, 0x34);
        if (kind == 1) {
            Unchecked(ca, cb, 0x42, 0x44);
            Unchecked(ca, cb, 0x4e, 0x50);
        }
        if (kind == 2) Unchecked(ca, cb, 0x41, 0x44);
        // The vector's words after its destruction are the library's (STL, not under test).
        Unchecked(ca, cb, 0x1c, 0x28);
        CompareBytes(ctx, "node destructor", c, ca, cb, size);
    }
}

// Release to the end: the deleting destructors (sized frees) through the tables.
DIFF_TEST(PathPlanner_AStarNodeRelease, 0x20d9c0)
{
    std::mt19937 rng(0x5eed);
    for (int c = 0; c < 200; ++c) {
        const uint32_t kind = c % 3;
        const uint32_t links = rng() % 3;
        const uint32_t refs = rng() % 3;
        std::vector<uint32_t> results[2];
        std::vector<size_t> frees[2];
        uint32_t neighbour[2][2];
        for (int side = 0; side < 2; ++side) {
            const size_t size = kind == 0 ? cAStarStartNode::kSize : kind == 1 ? cAStarGoalNode::kSize : cAStarPortalNode::kSize;
            void *memory = ::operator new(size);
            cAStarGraphNode *n;
            if (side == 0) {
                n = static_cast<cAStarGraphNode *>(
                    kind == 0   ? ctx.Original<StartCtorFn>(0x20c5e0)(memory, 1.0f, 2.0f, 1)
                    : kind == 1 ? ctx.Original<GoalCtorFn>(0x20d220)(memory, 1.0f, 2.0f, 1, 5, 0.5f)
                                : ctx.Original<PortalNodeCtorFn>(0x20c920)(memory, 1.0f, 2.0f, 1, nullptr, true));
            } else {
                n = kind == 0   ? static_cast<cAStarGraphNode *>(cAStarNodeAdapters::ConstructStart(memory, nullptr, 1.0f, 2.0f, 1))
                    : kind == 1 ? static_cast<cAStarGraphNode *>(
                                      cAStarNodeAdapters::ConstructGoal(memory, nullptr, 1.0f, 2.0f, 1, 5, 0.5f))
                                : static_cast<cAStarGraphNode *>(
                                      cAStarNodeAdapters::ConstructPortal(memory, nullptr, 1.0f, 2.0f, 1, nullptr, true));
            }
            cAStarStartNode s(0, 0, 0);
            s.AddRef();
            // Its own links only: a node released to the end is no one's neighbour (0x20d9c0 deletes at a count of
            // one or less, so the last reference goes with the delete).
            for (uint32_t k = 0; k < links; ++k) n->AddNeighbor(&s);
            for (uint32_t k = 0; k < refs; ++k) results[side].push_back(n->AddRef());
            difftest::FreeRecorder rec;
            for (uint32_t k = 0; k < std::max<uint32_t>(refs, 1); ++k) results[side].push_back(n->Release());
            rec.Stop();
            frees[side] = Frees(rec);
            neighbour[side][0] = s.mRefCount;
            neighbour[side][1] = uint32_t(s.mNeighbors.size());
        }
        ++ctx.cases;
        if (results[0] != results[1] || neighbour[0][0] != neighbour[1][0] || neighbour[0][1] != neighbour[1][1])
            ctx.Fail("release case %d: results or the neighbour differ (count %u / %u)", c, neighbour[0][0], neighbour[1][0]);
        CompareFrees(ctx, "release", c, frees[0], frees[1]);
    }
}

// The search's constructor, destructors and deleting destructor.
DIFF_TEST(PathPlanner_AStarSearchLifetime, 0x20aaf0)
{
    std::mt19937 rng(0xa57a);
    alignas(16) uint8_t a[cAStarSearch::kSize], b[cAStarSearch::kSize];
    for (int c = 0; c < 100; ++c) {
        const uint32_t seed = rng();
        std::mt19937 da(seed), db(seed);
        Draw(da, a, sizeof(a));
        Draw(db, b, sizeof(b));
        {
            RandomScope random;
            ctx.Original<SearchCtorFn>(0x20aaf0)(a);
            ::new (b) cAStarSearch;
        }
        auto *sa = reinterpret_cast<cAStarSearch *>(a);
        auto *sb = reinterpret_cast<cAStarSearch *>(b);
        CompareTables(ctx, "search constructor", c, a, b, kSearchTable);
        ++ctx.cases;
        if (sa->mOpen->mFirst || sa->mOpen->mLast || sa->mOpen->mEnd || sb->mOpen->mFirst || sb->mOpen->mLast ||
            sb->mOpen->mEnd || !sa->mClosed->empty() || !sb->mClosed->empty() || sa->mClosed->capacity() != sb->mClosed->capacity())
            ctx.Fail("search constructor case %d: the lists differ", c);
        uint8_t ca[cAStarSearch::kSize], cb[cAStarSearch::kSize];
        std::memcpy(ca, a, sizeof(ca));
        std::memcpy(cb, b, sizeof(cb));
        std::memset(ca, 0, 4);
        std::memset(cb, 0, 4);
        Unchecked(ca, cb, 0x04, 0x1c); // +0x04 and mGoal unwritten (narrowing above); the two list pointers checked above
        Unchecked(ca, cb, 0x2c, 0x38);
        CompareBytes(ctx, "search constructor", c, ca, cb, sizeof(ca));

        // Some closed nodes and an open one, then the complete destructor.
        cAStarStartNode na(0, 0, 0), nb(0, 0, 0);
        na.AddRef();
        nb.AddRef();
        const uint32_t closed = rng() % 5;
        for (uint32_t k = 0; k < closed; ++k) {
            sa->mClosed->push_back(fx::CountedRef<cAStarGraphNode>(&na));
            sb->mClosed->push_back(fx::CountedRef<cAStarGraphNode>(&nb));
        }
        if (rng() & 1) {
            sa->mOpen->mFirst = sa->mOpen->mLast = &na;
            sb->mOpen->mFirst = sb->mOpen->mLast = &nb;
        }
        std::vector<size_t> fa, fb;
        const bool deleting = rng() & 1;
        if (!deleting) {
            {
                difftest::FreeRecorder rec;
                ctx.Original<DtorFn>(0x20ab60)(a);
                fa = Frees(rec);
            }
            {
                difftest::FreeRecorder rec;
                sb->cAStarSearch::~cAStarSearch();
                fb = Frees(rec);
            }
            CompareTables(ctx, "search destructor", c, a, b, kSearchTable);
            ++ctx.cases;
            if (P(sa->mOpen) != P(sb->mOpen) || P(sa->mClosed) != P(sb->mClosed))
                ctx.Fail("search destructor case %d: list words %08x %08x / %08x %08x", c, P(sa->mOpen), P(sa->mClosed),
                         P(sb->mOpen), P(sb->mClosed));
        } else {
            // Moved to the heap for the deleting destructor (slot 0, flag 1).
            void *ha = ::operator new(cAStarSearch::kSize);
            void *hb = ::operator new(cAStarSearch::kSize);
            std::memcpy(ha, a, cAStarSearch::kSize);
            std::memcpy(hb, b, cAStarSearch::kSize);
            {
                difftest::FreeRecorder rec;
                delete static_cast<cAStarSearch *>(ha);
                fa = Frees(rec);
            }
            {
                difftest::FreeRecorder rec;
                delete static_cast<cAStarSearch *>(hb);
                fb = Frees(rec);
            }
        }
        CompareFrees(ctx, "search destructor", c, fa, fb);
        ++ctx.cases;
        if (na.mRefCount != nb.mRefCount) ctx.Fail("search destructor case %d: node counts %u / %u", c, na.mRefCount, nb.mRefCount);
    }
}

// The cell's constructor and complete destructor on drawn memory.
DIFF_TEST(PathPlanner_QuadTreeCellLifetime, 0x205200)
{
    std::mt19937 rng(0xce11);
    alignas(16) uint8_t a[cQuadTreeCell::kSize], b[cQuadTreeCell::kSize];
    const int32_t depth = 5;
    for (int c = 0; c < 200; ++c) {
        const uint32_t seed = rng();
        std::mt19937 da(seed), db(seed);
        Draw(da, a, sizeof(a));
        Draw(db, b, sizeof(b));
        const int32_t column = int32_t(rng() % 40) - 4, row = int32_t(rng() % 40) - 4, level = int32_t(rng() % 20);
        const float size = float(1 + rng() % 16) * 0.5f;
        ctx.Original<CellCtorFn>(0x205200)(a, depth, column, row, level, size);
        cQuadTreeCellAdapters::Construct(b, nullptr, depth, column, row, level, size);
        CompareTables(ctx, "cell constructor", c, a, b, kCellTable);
        auto *ca = reinterpret_cast<cQuadTreeCell *>(a);
        auto *cb = reinterpret_cast<cQuadTreeCell *>(b);
        uint8_t xa[cQuadTreeCell::kSize], xb[cQuadTreeCell::kSize];
        std::memcpy(xa, a, sizeof(xa));
        std::memcpy(xb, b, sizeof(xb));
        std::memset(xa, 0, 4);
        std::memset(xb, 0, 4);
        Unchecked(xa, xb, 0x2a, 0x2c);
        Unchecked(xa, xb, 0x2d, 0x2e);
        Unchecked(xa, xb, 0x31, 0x34);
        const uint32_t flagsA = ca->mFlags & 0x1ffff, flagsB = cb->mFlags & 0x1ffff;
        std::memcpy(xa + 0x70, &flagsA, 4);
        std::memcpy(xb + 0x70, &flagsB, 4);
        CompareBytes(ctx, "cell constructor", c, xa, xb, sizeof(xa));

        // Edges and links, then the complete destructor.
        cAStarStartNode sa(0, 0, 0), sb(0, 0, 0);
        sa.AddRef();
        sb.AddRef();
        ca->AddRef(); // the owner's reference: unlinking never releases it to the end
        cb->AddRef();
        cCellEdge edge;
        const uint32_t edges = rng() % 5, links = rng() % 3;
        for (uint32_t k = 0; k < edges; ++k) {
            ca->mEdges.push_back(&edge);
            cb->mEdges.push_back(&edge);
        }
        for (uint32_t k = 0; k < links; ++k) {
            Link(ca, &sa);
            Link(cb, &sb);
        }
        std::vector<size_t> fa, fb;
        {
            difftest::FreeRecorder rec;
            ctx.Original<DtorFn>(0x205300)(a);
            fa = Frees(rec);
        }
        {
            difftest::FreeRecorder rec;
            cb->cQuadTreeCell::~cQuadTreeCell();
            fb = Frees(rec);
        }
        CompareFrees(ctx, "cell destructor", c, fa, fb);
        CompareTables(ctx, "cell destructor", c, a, b, kGraphTable);
        ++ctx.cases;
        if (sa.mRefCount != sb.mRefCount || sa.mNeighbors.size() != sb.mNeighbors.size())
            ctx.Fail("cell destructor case %d: neighbour count %u / %u", c, sa.mRefCount, sb.mRefCount);
    }
}

// The cells' operator new and delete (the pool at 0x10cc1e8), Release to the deleting destructor (0x205460), and a
// parent's destruction releasing its children back to the pool.
DIFF_TEST(PathPlanner_QuadTreeCellPool, 0x2053b0)
{
    PoolScope pool;
    std::mt19937 rng(0x9001);
    const int32_t depth = 5;
    for (int c = 0; c < 80; ++c) {
        const uint32_t seed = rng();
        std::vector<uint32_t> state[2];
        for (int side = 0; side < 2; ++side) {
            pool.Reset();
            std::mt19937 d(seed);
            std::vector<cQuadTreeCell *> cells;
            const uint32_t count = 1 + d() % 9;
            for (uint32_t k = 0; k < count; ++k) {
                const int32_t column = int32_t(d() % 4), row = int32_t(d() % 4);
                cQuadTreeCell *cell;
                if (side == 0) {
                    void *block = ctx.Original<CellNewFn>(0x2053b0)(cQuadTreeCell::kSize);
                    cell = static_cast<cQuadTreeCell *>(
                        ctx.Original<CellCtorFn>(0x205200)(block, depth, column, row, 0, 2.0f));
                } else {
                    cell = new cQuadTreeCell(depth, column, row, 0, 2.0f);
                }
                cell->AddRef();
                state[side].push_back(PoolNorm(cell));
                cells.push_back(cell);
            }
            // A parent of four: the children's own references go, the parent's keep them.
            std::vector<cQuadTreeCell *> held = cells;
            if (count >= 5 && d() % 2) {
                for (int32_t i = 0; i < 4; ++i) {
                    if (side == 0)
                        ctx.Original<void(__thiscall *)(cQuadTreeCell *, int32_t, cQuadTreeCell *)>(0x206d30)(
                            cells[0], i, cells[1 + i]);
                    else cells[0]->SetChild(i, cells[1 + i]);
                    state[side].push_back(cells[1 + i]->Release());
                }
                held.erase(held.begin() + 1, held.begin() + 5);
            }
            // Released in a drawn order; every release reaches the deleting destructor.
            while (!held.empty()) {
                const size_t at = d() % held.size();
                state[side].push_back(held[at]->Release());
                held.erase(held.begin() + ptrdiff_t(at));
                const auto s = pool.State();
                state[side].insert(state[side].end(), s.begin(), s.end());
            }
            if (side == 0) ctx.Original<CellDeleteFn>(0x2053e0)(nullptr);
            else cQuadTreeCell::operator delete(nullptr);
            const auto s = pool.State();
            state[side].insert(state[side].end(), s.begin(), s.end());
        }
        CompareRun(ctx, "cell pool", uint32_t(c), state[0], state[1]);
    }
}

// Each side's closed flag, asked for with junk in the upper half of the side's argument word.
DIFF_TEST(PathPlanner_PortalIsClosed, 0x204e70)
{
    const auto original = ctx.Original<bool(__thiscall *)(cPortal *, uint32_t side)>(0x204e70);
    using IsClosedFn = bool(__thiscall *)(cPortal *, uint32_t side);
    const auto ours = reinterpret_cast<IsClosedFn>(shape::CodeOf(&cPortal::IsClosed));
    for (uint32_t state = 0; state < 4; ++state) {
        cPortal portal(1, 2, 0.0f, 0.0f, 0, 0.0f, 0, {}, 1.0f, 0.0f, 0, 0.0f, 0, {}, 1.0f, false, false, nullptr, nullptr);
        for (uint32_t side = 0; side < 2; ++side) portal.mClosed[side] = (state >> side) & 1;
        portal.mChanged = !portal.mClosed[0]; // the neighbouring flag differs
        for (uint32_t side : {0u, 1u, 0xabcd0000u, 0xffff0001u}) {
            ++ctx.cases;
            const bool a = original(&portal, side), b = ours(&portal, side);
            if (a != b || a != portal.mClosed[side & 1])
                ctx.Fail("closed %u side %08x: original %d ours %d", state, side, a, b);
        }
    }
}
