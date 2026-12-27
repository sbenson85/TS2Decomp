// Differential tests for the path planner, nPathPlanner::cPathPlanner (lane 261213k, row WL-P1f1).
//
// Two planners a case: one made by the image's factory (0x1fed50; its table 0xda7464 reaches every original slot body,
// and those call the original callees), one by ours. The same drawn script of slot calls runs on each through the
// interface, so the original side runs the image's planner, trees, cells, portals and search, and ours runs our classes
// (the path each search builds included). Every result, out value and callback call is logged; after the script, and
// between some steps, the planner's state is dumped field by field (trees, edges, cells, portals, links, link ends) with
// pointers numbered in the order the dump meets them (the cells by their place in the pool, which both sides fill
// alike). Release then destroys the planner and the frees it makes are compared.
//
// Bodies reached only through table slots or from the planner (callers-only, trapped by the factory hook; mutants in
// build/m261213k_final.log):
// - Slots: QueryInterface 0x203420, AddRef 0x1fd780, Release 0x203450, Init 0x1ff810, Shutdown 0x1fd840, Clear
//   0x1fd850, SetLevelRange 0x2036f0, ResizeLevels 0x203ac0, AddObstacle 0x1fd6f0, RemoveObstacle 0x2036a0,
//   HasObstacle 0x1fef90, AddPortal 0x1fd250, AddPortalEdge 0x1fd450, RemovePortal 0x203470, AddLink 0x1fd590,
//   RemoveLink 0x203660, Commit 0x203a10, Relink 0x203a50, SetSummaryMode 0x203920, TreeForLevel 0x203350, Tree
//   0x1fef80, IsLevelValid 0x1ffc40, SegmentBlocked 0x1ffc60 and FindPath 0x201b40.
// - Helpers: AddPortalSideEdge 0x1fd110, StartIndex 0x1fd790, EndSearch 0x1fd990, LinkEnds 0x1fedc0, FlushPending
//   0x1ff870, LinkAllTrees 0x1ffb30, InvalidateAllCallbackEdges 0x200bf0, InvalidateAllPortalCells 0x200c30,
//   StampTrees 0x2038d0, OrderRect 0x2041e0, cPortal::DetachNodes 0x204fa0 and cAStarPortalNode::Detach 0x20d190.
// - Link and portal helpers (lane 261213s, row WL-P1f2a; also called directly by PathPlanner_Helpers and
//   PathPlanner_PortalHelpers below; mutants in build/m261213s_final.log): BuildObstacles 0x1fde50, ConnectLink
//   0x200700, DisconnectLink 0x1ff900, PrepareSearch 0x1fec70, RefreshPortalNodes 0x200b00, RelinkPortals 0x1ffb70,
//   LinkPortalCells 0x203ea0, StepAlongPortal 0x203970, cPortal::ClosedSides 0x204e20, MarkStale 0x204f30,
//   MoveNodesToPoints 0x204ff0 and cAStarPortalNode::SideWords 0x20cfd0 (callers-only since lane 261213zh: only our
//   BuildPath calls it).
// - The path builder and its passes (lane 261213zh, row WL-P1f2b; also called directly by PathPlanner_BuildPath at the
//   end; mutants in build/m261213zh_final.log): BuildPath 0x1fe2a0, SubdivideBlocked 0x1feff0, DropCheapDetours
//   0x1fd9e0, CutCorners 0x202a80, Relax 0x1ffcc0, RelaxByFacing 0x2001c0, BendToFacings 0x200c70,
//   cAStarPortalNode::PortalAngle 0x20cc70, cPath::AddPoint 0x2048e0, cPath::Clear 0x204950, the cPathPoint
//   constructor 0x1fc9e0 and the folded getter 0x20c680 (the start node's angle; never hooked).
//
// Narrowings (docs/verification.md):
// - Tree levels are always in range: in the image AddObstacle, the portal edges, FindPath's starts and goals and
//   SegmentBlocked dereference TreeForLevel's null for a level outside it (ours adds nothing, finds no cell or is not
//   blocked). A goal may lie outside every cell (0x201b40 then leaves its node unlinked), drawn at x = -3 or width + 3,
//   or 0.01 off a sixteenth (inside the goal band around a border). Both come from a stream of their own.
// - Coordinates are finite (as the game's are): the goal-nudge and OrderRect comparisons are written as the image's
//   branches take them (a NaN or a tie goes the same way), but no NaN or signed-zero tie is drawn.
// - ResizeLevels never drops more trees than there are (the image pops an empty deque; ours stops), and drops trees
//   only while no portal, link or link end holds the trees' cells; SetLevelRange runs only while no portal or link
//   does (both release the trees under them; SetLevelRange unlinks the link ends itself).
// - mBusy is set by the test around a block of calls to model a search running on another stack (the game's searches
//   call back into the planner only through the callbacks), half the time with the trees locked as the search holds
//   them; the next FindPath applies the queued link changes, and the next lock the trees' queued edges.
// - The trees' pointer-keyed sets are compared by their sorted members' numbers; mPrev/mNext of nodes (the search's
//   open list, left pointing at freed nodes after a search) are not compared. A node's neighbours are compared sorted
//   (the linking code fills them from address-ordered sets).
// - Clear and Shutdown are followed by SetLevelRange (every later call wants trees). A search's context word is 0 or
//   the address of an object id, as the game's searches pass (the callbacks read it as one).
// - Of an edge's mFlags only kSetsLevel is compared: the image's AddEdge stores AddObstacle's bool argument word whole,
//   so the other bits are whatever the caller's register held (here the test's call site; nothing reads them).
// - The bits of a cell's mFlags above the level (0xfffe0000) are not compared (the image's cell constructor keeps the
//   block's bits; see tests/path_planner_astar.cpp).
#include "code_patch.h"
#include "difftest.h"
#include "path_planner_pool.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "rz/cRZRandom.h"
#include "rz/cRZStopwatch.h"
#include "world/PathHeuristics.h"
#include "world/PathPlanner.h"
#include "world/PathPlannerAStar.h"
#include "world/PathPlannerPath.h"
#include "world/PathPlannerQuadTree.h"
#include "world/PathPlannerSearch.h"
#include "world/PathPlannerTree.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <random>
#include <vector>

using namespace nPathPlanner;

#pragma comment(linker, "/alternatename:_ts2_PP_cPathPlanner_vftable=??_7cPathPlanner@nPathPlanner@@6B@")
extern "C" const void *const ts2_PP_cPathPlanner_vftable[];

namespace {

constexpr uint32_t kPlannerTable = 0xda7464;
constexpr uint32_t kFactory = 0x1fed50;
constexpr uint32_t kIatQpc = 0xd9a24c;

const vtpair::Entry kPlannerPairs[] = {
    {"nPathPlanner::cPathPlanner", kPlannerTable,
     [] { return static_cast<const void *>(ts2_PP_cPathPlanner_vftable); }},
};
REGISTER_VT_PAIRS(kPlannerPairs);

using FactoryFn = cIPathPlanner *(__cdecl *)();
using TreeFn = void(__thiscall *)(cQuadTree *);
constexpr uint32_t kTreeLock = 0x209280;   // cQuadTree::Lock
constexpr uint32_t kTreeUnlock = 0x207e90; // cQuadTree::Unlock

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }

// The object a search is for: FindPath's first word points at its id (the filters' SetObject reads it), and the
// callbacks get the same word; one id for both sides, so the word agrees.
const int16_t kObjectId = 0x2a;
uint32_t Word(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }

// ---- clocks ----------------------------------------------------------------------------------------------------------

// The planner's generator and the search's are seeded from the clock (-1): the original's constructor is stood in for
// (seeded 1) and ours reads the same clock.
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

// FindPath resets and starts its stopwatch: the image's QueryPerformanceCounter import and ours read one counter.
uint64_t gNow = 0;
BOOL WINAPI FakeQpc(LARGE_INTEGER *out)
{
    out->QuadPart = static_cast<int64_t>(gNow += 7);
    return TRUE;
}
void FakeCounter(uint64_t *out) { *out = (gNow += 7); }
struct ClockScope {
    difftest::Context &ctx;
    void *saved;
    explicit ClockScope(difftest::Context &c) : ctx(c)
    {
        void **slot = ctx.image.At<void *>(kIatQpc);
        saved = *slot;
        *slot = reinterpret_cast<void *>(&FakeQpc);
        cRZStopwatch::sPerformanceCounterOverride = &FakeCounter;
    }
    ~ClockScope()
    {
        *ctx.image.At<void *>(kIatQpc) = saved;
        cRZStopwatch::sPerformanceCounterOverride = nullptr;
    }
};

// ---- one side's world --------------------------------------------------------------------------------------------------

// Edge data: counts its references and never goes away.
struct Counter : cIGZUnknown {
    uint32_t count = 1;
    uint32_t releases = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++count; }
    uint32_t Release() override
    {
        ++releases;
        return --count;
    }
};

struct Side;
Side *gSide = nullptr;

struct Side {
    bool ours;
    difftest::Context &ctx;
    cIPathPlanner *face = nullptr;
    Counter counters[3];
    std::vector<uint32_t> log;
    std::map<const void *, uint32_t> ids; // pointers in the order the dumps and callbacks meet them
    uint32_t restrictedCalls = 0;

    Side(bool o, difftest::Context &c) : ours(o), ctx(c) {}
    cPathPlanner *Planner() const { return static_cast<cPathPlanner *>(face); }
    void Note(uint32_t w) { log.push_back(w); }
    uint32_t Norm(const void *p)
    {
        if (!p) return 0;
        if (p == face) return 1;
        for (uint32_t i = 0; i < 3; ++i)
            if (p == &counters[i]) return 2 + i;
        const uint32_t pool = PoolNorm(p);
        if (pool != 0xeeeeeeeeu) return pool;
        auto [it, added] = ids.emplace(p, uint32_t(0x100 + ids.size()));
        return it->second;
    }
    // A pointer the dump has already met, else a constant (for the pointer-keyed sets, whose order is the heap's).
    uint32_t Known(const void *p)
    {
        if (!p) return 0;
        const uint32_t pool = PoolNorm(p);
        if (pool != 0xeeeeeeeeu) return pool;
        auto it = ids.find(p);
        return it == ids.end() ? 0xeeeeeeeeu : it->second;
    }
};

// ---- the game's callbacks and filters (one set, logging to the running side) -------------------------------------------

void EdgeCallback(uint32_t *level, float *cost, cIGZUnknown *data, const int16_t *searcherId)
{
    Side &s = *gSide;
    const uint32_t id = s.Norm(data);
    s.log.insert(s.log.end(), {0xec000000u, *level, Bits(*cost), id, Word(searcherId)});
    *level = (id + uint16_t(*searcherId)) % 4;
    *cost = *cost * 0.5f + static_cast<float>(id);
}

void PortalBlocked(bool *blocked, float *width, uint32_t nearFirst, uint32_t nearSecond, uint32_t farFirst,
                   uint32_t farSecond, const int16_t *searcherId)
{
    Side &s = *gSide;
    s.log.insert(s.log.end(), {0xbc000000u, uint32_t(*blocked), Bits(*width), nearFirst, nearSecond, farFirst,
                               farSecond, Word(searcherId)});
    if (nearFirst & 1) *blocked = !*blocked;
    if (farSecond & 2) *width *= 1.5f;
}

void PortalClosed(uint32_t *closedSides, uint32_t side0First, uint32_t side0Second, uint32_t side1First,
                  uint32_t side1Second, const int16_t *searcherId)
{
    Side &s = *gSide;
    s.log.insert(s.log.end(), {0xcc000000u, *closedSides, side0First, side0Second, side1First, side1Second, Word(searcherId)});
    *closedSides = (side0First + side1Second) % 4;
}

struct FakePathFilter final : cPathFilter {
    float clearance = 0.0f;
    void SetObject(const int16_t *objectId) override
    {
        gSide->log.insert(gSide->log.end(), {0xf1000000u, objectId ? uint32_t(uint16_t(*objectId)) : 0xffffffffu});
    }
    float Clearance() override
    {
        gSide->Note(0xf1000001u);
        return clearance;
    }
    bool IsRestricted() override
    {
        gSide->Note(0xf1000002u);
        return (gSide->restrictedCalls++ % 3) == 1;
    }
    float SnapAngle(float angle, int32_t mode) override
    {
        gSide->log.insert(gSide->log.end(), {0xf1000003u, Bits(angle), uint32_t(mode)});
        return angle;
    }
};

struct FakePortalFilter final : cPortalPointFilter {
    void SetObject(const int16_t *objectId) override
    {
        gSide->log.insert(gSide->log.end(), {0xf2000000u, objectId ? uint32_t(uint16_t(*objectId)) : 0xffffffffu});
    }
    void AdjustPoint(float *x, float *y, float angle, const cPortalSideWords *words) override
    {
        gSide->log.insert(gSide->log.end(),
                          {0xf2000001u, Bits(*x), Bits(*y), Bits(angle), words->mFirst, words->mSecond});
        if (words->mSecond & 1) *x += 0.015625f;
    }
};

// ---- GZCOM: the path and obstacle objects FindPath asks for (ours on both sides) ---------------------------------------

struct FakeCOM {
    void **vt;
    static bool __fastcall QI(FakeCOM *, void *, uint32_t, void **) { return false; }
    static uint32_t __fastcall AddRef(FakeCOM *) { return 1; }
    static uint32_t __fastcall Release(FakeCOM *) { return 1; }
    // As the director does: the factory's object, asked for the interface (which takes the caller's reference).
    static bool __fastcall GetClassObject(FakeCOM *, void *, uint32_t clsid, uint32_t iid, void **out)
    {
        gSide->log.insert(gSide->log.end(), {0xc0000000u, clsid, iid});
        cIGZUnknown *made = nullptr;
        if (clsid == cPath::kClassId) made = cPath::Create();
        else if (clsid == cPathObstacleInfo::kClassId) made = cPathObstacleInfo::Create();
        *out = nullptr;
        return made && made->QueryInterface(iid, out);
    }
    FakeCOM()
    {
        static void *kTable[4] = {
            reinterpret_cast<void *>(&QI),
            reinterpret_cast<void *>(&AddRef),
            reinterpret_cast<void *>(&Release),
            reinterpret_cast<void *>(&GetClassObject),
        };
        vt = kTable;
    }
} gCom;

cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&gCom); }

// ---- the dump --------------------------------------------------------------------------------------------------------

// A node's neighbours, by number and sorted: the linking code fills them from sets ordered by address (the order differs
// run to run in the game too). The portal and link-end nodes are numbered before the trees are dumped (NumberNodes).
void DumpNeighbors(Side &s, const std::vector<fx::CountedRef<cAStarGraphNode>> &neighbors, std::vector<uint32_t> &out)
{
    std::vector<uint32_t> ids;
    for (auto &neighbor : neighbors) ids.push_back(s.Known(neighbor.Get()));
    std::sort(ids.begin(), ids.end());
    out.insert(out.end(), ids.begin(), ids.end());
}

void DumpNode(Side &s, cAStarGraphNode *n, std::vector<uint32_t> &out)
{
    out.insert(out.end(), {0x40de0000u, s.Norm(n)});
    if (!n) return;
    out.insert(out.end(), {Bits(n->mCost), Bits(n->mEstimate), Bits(n->mX), Bits(n->mY), uint32_t(n->mLevel),
                           s.Norm(n->mParent.Get()), n->mGeneration, uint32_t(n->mState), n->mRefCount,
                           uint32_t(n->mFixedPosition), uint32_t(n->IsPortal()), uint32_t(n->IsGoal()),
                           uint32_t(n->IsStart()), uint32_t(n->mNeighbors.size())});
    DumpNeighbors(s, n->mNeighbors, out);
    if (n->IsPortal()) {
        auto *p = static_cast<cAStarPortalNode *>(n);
        out.insert(out.end(), {s.Norm(p->mPortal.Get()), uint32_t(p->mSide)});
    }
}

void DumpPortal(Side &s, cPortal *p, std::vector<uint32_t> &out)
{
    out.insert(out.end(), {0x9047a100u, s.Norm(p)});
    if (!p) return;
    out.insert(out.end(), {p->mObjectId, p->mId});
    for (const cPortalSide &side : p->mSides)
        out.insert(out.end(), {Bits(side.x), Bits(side.y), uint32_t(side.mLevel), Bits(side.mAngle)});
    out.insert(out.end(), {Bits(p->mWidth), uint32_t(p->mBlocked[0]), uint32_t(p->mBlocked[1]), uint32_t(p->mStale[0]),
                           uint32_t(p->mStale[1]), uint32_t(p->mChanged), uint32_t(p->mClosed[0]),
                           uint32_t(p->mClosed[1]), p->mLinkEnds[0], p->mLinkEnds[1], Word(p->mBlockedCallback),
                           Word(p->mClosedCallback), p->mSideWords[0].mFirst, p->mSideWords[0].mSecond,
                           p->mSideWords[1].mFirst, p->mSideWords[1].mSecond, uint32_t(p->mDefaultBlocked),
                           uint32_t(p->mOneWay), p->mRefCount});
    for (auto &node : p->mNodes) DumpNode(s, node.Get(), out);
}

void DumpEdge(Side &s, const cCellEdge *e, std::vector<uint32_t> &out)
{
    out.push_back(s.Norm(e));
    for (float f : e->mBounds) out.push_back(Bits(f));
    out.insert(out.end(), {e->mUnidentified10, Bits(e->mCost), e->mLevel, e->mSide,
                           uint32_t(e->mFlags & cCellEdge::kSetsLevel), e->mId,
                           Word(e->mCallback), s.Norm(e->mData), uint32_t(e->mEvaluated)});
    if (e->mEvaluated) out.insert(out.end(), {Bits(e->mEvaluatedCost), e->mEvaluatedLevel});
}

void DumpEdgeMap(Side &s, const cTreeEdges &map, std::vector<uint32_t> &out)
{
    out.push_back(uint32_t(map.size()));
    for (auto &[key, edge] : map) {
        out.insert(out.end(), {key.mSide, key.mId, edge ? 1u : 0u});
        if (edge) DumpEdge(s, edge, out);
    }
}

void DumpCell(Side &s, cQuadTreeCell *c, std::vector<uint32_t> &out)
{
    out.insert(out.end(), {s.Norm(c), c->mRefCount, c->mFlags & 0x1ffffu, uint32_t(c->mColumn), uint32_t(c->mRow),
                           Bits(c->mSize), uint32_t(c->mDepth), Bits(c->mCostScale), s.Norm(c->mParentCell),
                           Bits(c->mCost), Bits(c->mEstimate), Bits(c->mX), Bits(c->mY), uint32_t(c->mLevel),
                           s.Norm(c->mParent.Get()), c->mGeneration, uint32_t(c->mState),
                           uint32_t(c->mFixedPosition), uint32_t(c->mEdges.size()), uint32_t(c->mNeighbors.size())});
    for (auto &child : c->mChildren) out.push_back(s.Norm(child.Get()));
    for (cCellEdge *edge : c->mEdges) out.push_back(s.Known(edge));
    DumpNeighbors(s, c->mNeighbors, out);
}

void TreeCells(cQuadTreeCell *cell, std::vector<cQuadTreeCell *> &out)
{
    if (!cell) return;
    out.push_back(cell);
    for (auto &child : cell->mChildren) TreeCells(child.Get(), out);
}

void DumpTree(Side &s, cQuadTree *t, std::vector<uint32_t> &out)
{
    out.insert(out.end(), {0x7ee00000u, s.Norm(t)});
    if (!t) return;
    out.insert(out.end(), {t->mRefCount, s.Norm(t->mRoot.Get())});
    for (float f : t->mBounds) out.push_back(Bits(f));
    out.insert(out.end(), {Bits(t->mCellSize), uint32_t(t->mMaxDepth), Bits(t->mUnidentified38), uint32_t(t->mLevel),
                           uint32_t(t->mLockDepth)});
    DumpEdgeMap(s, t->mEdges, out);
    DumpEdgeMap(s, t->mQueuedEdges, out);
    DumpEdgeMap(s, t->mQueuedRemovals, out);
    out.insert(out.end(), {uint32_t(t->mSummarize), uint32_t(t->mLeavesOnly), uint32_t(t->mSummaries.size())});
    for (auto &[cell, summary] : t->mSummaries) {
        out.push_back(s.Norm(cell));
        for (float f : summary->mBounds) out.push_back(Bits(f));
        out.insert(out.end(), {Bits(summary->mCostScale), summary->mLevel, uint32_t(summary->mHasCallbackEdge),
                               uint32_t(summary->mUnidentified19)});
    }
    out.insert(out.end(), {t->mSearchGeneration, uint32_t(t->mFreeCells.size()), uint32_t(t->mEdgesChanged),
                           s.Norm(t->mUnidentified7c.Get())});
    std::vector<cQuadTreeCell *> cells;
    TreeCells(t->mRoot.Get(), cells);
    out.push_back(uint32_t(cells.size()));
    for (cQuadTreeCell *cell : cells) DumpCell(s, cell, out);
    for (auto &cell : t->mFreeCells) out.push_back(s.Norm(cell.Get()));
    // The sets, by their members' numbers (cells by pool place; edges as met above).
    for (const auto *set : {&t->mCallbackCells, &t->mPortalCells}) {
        std::vector<uint32_t> members;
        for (cQuadTreeCell *cell : *set) members.push_back(s.Known(cell));
        std::sort(members.begin(), members.end());
        out.push_back(uint32_t(members.size()));
        out.insert(out.end(), members.begin(), members.end());
    }
    std::vector<uint32_t> edges;
    for (cCellEdge *edge : t->mCallbackEdges) edges.push_back(s.Known(edge));
    std::sort(edges.begin(), edges.end());
    out.push_back(uint32_t(edges.size()));
    out.insert(out.end(), edges.begin(), edges.end());
}

// Numbers for the nodes the planner holds, in the planner's own order (portal ids, links, link-end keys).
void NumberNodes(Side &s, cPathPlanner &p)
{
    for (auto &[id, portal] : p.mPortals)
        if (portal.Get())
            for (auto &node : portal->mNodes) s.Norm(node.Get());
    for (const auto *links : {&p.mLinks, &p.mPendingLinks})
        for (auto &link : *links)
            if (link.Get())
                for (auto &node : link->mNodes) s.Norm(node.Get());
    for (auto &[key, node] : p.mLinkEndNodes) s.Norm(node.Get());
}

void Dump(Side &s, std::vector<uint32_t> &out)
{
    cPathPlanner &p = *s.Planner();
    s.ids.clear(); // numbers are per dump: a freed node's address comes back as a new node's
    NumberNodes(s, p);
    out.insert(out.end(), {0xd0d0d0d0u, p.mRefCount, Bits(p.mX), Bits(p.mY), Bits(p.mWidth), Bits(p.mHeight),
                           Bits(p.mCellSize), Bits(p.mUnidentified68), uint32_t(p.mBusy), uint32_t(p.mFirstLevel),
                           uint32_t(p.mNextPortalId), uint32_t(p.mSearch != nullptr), uint32_t(p.mTrees.size())});
    for (auto &tree : p.mTrees) DumpTree(s, tree.Get(), out);
    out.push_back(uint32_t(p.mPortals.size()));
    for (auto &[id, portal] : p.mPortals) {
        out.push_back(uint32_t(id));
        DumpPortal(s, portal.Get(), out);
    }
    for (const auto *links : {&p.mLinks, &p.mPendingLinks}) {
        out.push_back(uint32_t(links->size()));
        for (auto &link : *links) DumpPortal(s, link.Get(), out);
    }
    out.push_back(uint32_t(p.mPendingLinkRemovals.size()));
    out.insert(out.end(), p.mPendingLinkRemovals.begin(), p.mPendingLinkRemovals.end());
    out.push_back(uint32_t(p.mLinkEndNodes.size()));
    for (auto &[key, node] : p.mLinkEndNodes) {
        out.push_back(key);
        DumpNode(s, node.Get(), out);
    }
    for (const Counter &counter : s.counters) out.insert(out.end(), {counter.count, counter.releases});
}

// ---- the script ------------------------------------------------------------------------------------------------------

struct Script {
    std::mt19937 rng;
    // Goal placement off the grid draws from its own stream, so the rest of a script stays the same.
    std::mt19937 goalRng;
    explicit Script(uint32_t seed) : rng(seed), goalRng(seed ^ 0x60a1u) {}
    uint32_t Below(uint32_t n) { return rng() % n; }
    bool Chance(uint32_t percent) { return Below(100) < percent; }
    bool GoalChance(uint32_t percent) { return goalRng() % 100 < percent; }
    // A coordinate on the planner's rectangle, on a sixteenth (so the cells' borders are hit now and then).
    float Coord(float extent) { return static_cast<float>(1 + Below(uint32_t(extent * 16.0f) - 1)) / 16.0f; }
    // A side word: an obstacle key in the high half (BuildObstacles reports it sign-extended), flags in the low half.
    uint32_t SideWord()
    {
        static const uint32_t kKeys[] = {0x0000u, 0x0001u, 0x0042u, 0x7fffu, 0x8000u, 0xfffeu, 0xffffu};
        const uint32_t key = Chance(50) ? 0u : kKeys[Below(7)];
        return key << 16 | Below(4);
    }
};

struct Shape {
    float width = 8.0f;
    int32_t first = 0;
    int32_t count = 1;
    std::vector<uint32_t> portalIds;
    std::vector<uint32_t> objects; // objects with portals or links
    struct Spot {
        float x, y;
        int32_t level;
    };
    std::vector<Spot> obstacleSpots; // the centres of the obstacles added (starts are sometimes put there)
};

void LogPath(Side &s, cIPath *path)
{
    s.Note(0xa7000000u | uint32_t(path != nullptr));
    if (!path) return;
    const uint32_t count = path->PointCount();
    s.Note(count);
    for (uint32_t i = 0; i < count; ++i) {
        const cPathPoint *point = path->PointAt(i);
        const auto *words = reinterpret_cast<const uint32_t *>(point);
        s.log.insert(s.log.end(), words, words + sizeof(cPathPoint) / 4);
    }
    if (count) s.Note(Bits(path->Length(0, count - 1)));
    s.Note(path->Release());
}

void LogObstacles(Side &s, cIPathObstacleInfo *info)
{
    s.Note(0x0b000000u | uint32_t(info != nullptr));
    if (!info) return;
    const uint32_t count = info->ObstacleCount();
    s.Note(count);
    for (uint32_t i = 0; i < count; ++i) s.log.insert(s.log.end(), {info->FirstAt(i), info->SecondAt(i)});
    s.Note(info->Release());
}

RouteGoal DrawGoal(Script &r, const Shape &shape, bool start, bool atSpot = false)
{
    RouteGoal g{};
    g.x = r.Coord(shape.width);
    g.y = r.Coord(shape.width);
    g.level = shape.first + int32_t(r.Below(uint32_t(shape.count)));
    g.angle = r.Chance(50) ? -999.0f : static_cast<float>(r.Below(8)) * 0.785398f;
    g.startWeight = r.Chance(70) ? 1.0f : 0.5f;
    g.linkEnd = r.Chance(80) ? 0u : 1u + r.Below(3);
    g.priority = start ? 0.0f : static_cast<float>(r.Below(4));
    // A start inside an obstacle (in a blocking cell, the search first walks out); the levels and the planner may have
    // changed since, so only a spot still inside it is taken. One start a search at most: two starts at one point tie,
    // and the search breaks ties between starts by their nodes' addresses.
    if (atSpot && !shape.obstacleSpots.empty() && r.Chance(40)) {
        const Shape::Spot &spot = shape.obstacleSpots[r.Below(uint32_t(shape.obstacleSpots.size()))];
        if (spot.level >= shape.first && spot.level < shape.first + shape.count && spot.x <= shape.width &&
            spot.y <= shape.width) {
            g.x = spot.x;
            g.y = spot.y;
            g.level = spot.level;
            g.linkEnd = 0;
        }
    }
    if (!start && !g.linkEnd) {
        // A goal outside every cell (left unlinked by FindPath).
        if (r.GoalChance(10)) g.x = r.GoalChance(50) ? -3.0f : shape.width + 3.0f;
        // A goal just off a sixteenth, inside the band around a cell's border, so a blocked goal cell is left on
        // the side of the nearer border.
        else if (r.GoalChance(30)) g.x += r.GoalChance(50) ? -0.01f : 0.01f;
    }
    return g;
}

void FindPathStep(Side &s, Script &r, const Shape &shape, FakePathFilter &pathFilter, FakePortalFilter &portalFilter)
{
    std::vector<RouteGoal> starts, goals;
    const uint32_t startCount = 1 + r.Below(3), goalCount = 1 + r.Below(3);
    for (uint32_t i = 0; i < startCount; ++i) {
        RouteGoal start = DrawGoal(r, shape, true, i == 0);
        // Two floor starts drawn at one point would tie, and the search breaks that tie by the nodes' heap addresses
        // (on both sides): such a start moves a thirty-second along x (no draw, so later draws are unchanged).
        for (const RouteGoal &earlier : starts) {
            if (!start.linkEnd && !earlier.linkEnd && start.x == earlier.x && start.y == earlier.y &&
                start.level == earlier.level) {
                start.x += 1.0f / 32.0f;
            }
        }
        starts.push_back(start);
    }
    for (uint32_t i = 0; i < goalCount; ++i) goals.push_back(DrawGoal(r, shape, false));
    if (r.Chance(5)) starts.clear();
    const float goal[3] = {goals[0].x, goals[0].y, static_cast<float>(goals[0].level)};
    static const uint32_t kFlags[] = {0, 1, 2, 4, 0x10, 0x20, 0x13};
    const uint32_t flags = kFlags[r.Below(7)];
    const int16_t *const context = r.Chance(50) ? nullptr : &kObjectId;
    const uint32_t want = r.Below(8); // 0: neither, 1..4: path, 5..6: obstacles, 7: both
    pathFilter.clearance = r.Chance(70) ? 0.0f : 0.25f;
    const bool usePortalFilter = r.Chance(70);

    cIPath *path = nullptr;
    cIPathObstacleInfo *obstacles = nullptr;
    int32_t startIndex = -77;
    uint32_t goalIndex = 0x7777;
    const bool wantPath = want >= 1 && want <= 4 || want == 7;
    const bool wantObstacles = want >= 5;
    const bool ok = s.face->FindPath(context, &pathFilter, usePortalFilter ? &portalFilter : nullptr, &starts, goal,
                                     &goals, wantPath ? &path : nullptr, r.Chance(80) ? &startIndex : nullptr,
                                     r.Chance(80) ? &goalIndex : nullptr, flags,
                                     wantObstacles ? &obstacles : nullptr);
    s.log.insert(s.log.end(), {0xf9000000u, uint32_t(ok), uint32_t(startIndex), goalIndex});
    LogPath(s, path);
    LogObstacles(s, obstacles);
}

bool GraphHeld(const cPathPlanner &p)
{
    return !p.mPortals.empty() || !p.mLinks.empty() || !p.mPendingLinks.empty() || !p.mLinkEndNodes.empty();
}

void RunScript(Side &s, uint32_t seed, std::vector<uint32_t> &out)
{
    Script r(seed);
    Shape shape;
    FakePathFilter pathFilter;
    FakePortalFilter portalFilter;

    s.face = s.ours ? cPathPlanner::Create() : s.ctx.Original<FactoryFn>(kFactory)();
    s.Note(s.face->AddRef());
    cPathPlanner &planner = *s.Planner();

    static const float kWidths[] = {4.0f, 8.0f, 16.0f};
    static const float kCellSizes[] = {0.5f, 1.0f, 2.0f};
    // The points are drawn in [0, width]; a planner twice as tall still holds them all.
    const auto init = [&] {
        shape.width = kWidths[r.Below(3)];
        shape.first = int32_t(r.Below(2));
        shape.count = 1 + int32_t(r.Below(3));
        const float height = r.Chance(50) ? shape.width : 2.0f * shape.width;
        s.face->Init(0.0f, 0.0f, shape.width, height, shape.first, shape.count, kCellSizes[r.Below(3)],
                     r.Chance(70) ? 1.0f : 0.5f);
    };
    init();

    const auto treeLevel = [&] { return shape.first + int32_t(r.Below(uint32_t(shape.count))); };
    const auto rect = [&](float *b) {
        for (int i = 0; i < 4; ++i) b[i] = r.Coord(shape.width);
    };
    const auto knownPortal = [&]() -> int32_t {
        if (shape.portalIds.empty() || r.Chance(10)) return r.Chance(50) ? 0 : 99;
        return int32_t(shape.portalIds[r.Below(uint32_t(shape.portalIds.size()))]);
    };
    const auto object = [&]() -> uint32_t {
        if (shape.objects.empty() || r.Chance(25)) return 0x100 + r.Below(6);
        return shape.objects[r.Below(uint32_t(shape.objects.size()))];
    };
    const auto addPortal = [&](bool busy) {
        const uint32_t obj = object();
        const cPortalSideWords w0{r.SideWord(), r.SideWord()}, w1{r.SideWord(), r.SideWord()};
        const uint32_t id = s.face->AddPortal(obj, r.Coord(shape.width), r.Coord(shape.width), &w0,
                                              r.Coord(shape.width), r.Coord(shape.width), &w1,
                                              0.25f + static_cast<float>(r.Below(4)) * 0.25f, r.Chance(20),
                                              r.Chance(50) ? &PortalBlocked : nullptr,
                                              r.Chance(50) ? &PortalClosed : nullptr, treeLevel());
        s.log.insert(s.log.end(), {0x11000000u, id});
        if (id) shape.portalIds.push_back(id);
        if (!busy) shape.objects.push_back(obj);
    };
    const auto portalEdge = [&] {
        float b[4];
        rect(b);
        const int32_t id = knownPortal();
        const float cost = r.Chance(50) ? 1.0f : 3.0f;
        const int32_t level = int32_t(r.Below(4));
        const bool ok = r.Chance(50) ? s.face->AddPortalEdge(id, b[0], b[1], b[2], b[3], treeLevel(), cost, level)
                                     : s.face->AddPortalSideEdge(id, b[0], b[1], b[2], b[3], treeLevel(), cost, level);
        s.log.insert(s.log.end(), {0x12000000u, uint32_t(ok)});
    };
    // The obstacles' sides: the portal sides 0 and 1, and the route manager's layers (terrain 2, objects 0x65, slots
    // 0x67), whose edges give their level whatever it is.
    const auto obstacleSide = [&] {
        static const uint32_t kSides[] = {0, 1, 2, 0x65, 0x67};
        return kSides[r.Below(5)];
    };
    const auto addObstacle = [&] {
        float b[4];
        rect(b);
        static const float kCosts[] = {0.0f, 1.0f, 2.5f, 1000.0f};
        const int32_t obstacleLevel = treeLevel();
        const bool ok = s.face->AddObstacle(1 + r.Below(5), b[0], b[1], b[2], b[3], obstacleLevel, kCosts[r.Below(4)],
                                            int32_t(r.Below(4)), obstacleSide(), r.Chance(30) ? &EdgeCallback : nullptr,
                                            r.Chance(50) ? &s.counters[r.Below(3)] : nullptr, r.Chance(50));
        s.log.insert(s.log.end(), {0x08000000u, uint32_t(ok)});
        if (ok) shape.obstacleSpots.push_back({(b[0] + b[2]) * 0.5f, (b[1] + b[3]) * 0.5f, obstacleLevel});
    };
    const auto addLink = [&] {
        const uint32_t obj = object();
        const cPortalSideWords w0{r.SideWord(), r.SideWord()}, w1{r.SideWord(), r.SideWord()};
        const int32_t level0 = treeLevel(), level1 = treeLevel();
        const bool ok = s.face->AddLink(obj, r.Coord(shape.width), r.Coord(shape.width), level0,
                                        static_cast<float>(r.Below(8)) * 0.785398f, r.Below(4), &w0,
                                        r.Coord(shape.width), r.Coord(shape.width), level1,
                                        static_cast<float>(r.Below(8)) * 0.785398f, r.Below(4), &w1,
                                        0.5f + static_cast<float>(r.Below(3)) * 0.5f, r.Chance(20), r.Chance(50),
                                        r.Chance(50) ? &PortalBlocked : nullptr);
        s.log.insert(s.log.end(), {0x15000000u, uint32_t(ok)});
        shape.objects.push_back(obj);
    };

    const int steps = 30 + int(r.Below(20));
    for (int step = 0; step < steps; ++step) {
        const uint32_t op = r.Below(100);
        s.Note(0x5e000000u | op);
        static char mark[64];
        std::snprintf(mark, sizeof mark, "%s step %d op %u levels %d+%d", s.ours ? "ours" : "original", step, op,
                      shape.first, shape.count);
        s.ctx.Mark(mark);
        if (op < 18) {
            addObstacle();
        } else if (op < 22) {
            s.Note(uint32_t(s.face->RemoveObstacle(obstacleSide(), 1 + r.Below(5))));
        } else if (op < 25) {
            s.Note(uint32_t(s.face->HasObstacle(obstacleSide(), 1 + r.Below(5))));
        } else if (op < 33) {
            addPortal(false);
        } else if (op < 41) {
            portalEdge();
        } else if (op < 44) {
            s.Note(uint32_t(s.face->RemovePortal(object())));
        } else if (op < 51) {
            addLink();
        } else if (op < 54) {
            s.Note(uint32_t(s.face->RemoveLink(object())));
        } else if (op < 59) {
            s.face->Commit();
        } else if (op < 73) {
            FindPathStep(s, r, shape, pathFilter, portalFilter);
        } else if (op < 76) {
            // The levels moved: growing any time, shrinking only while nothing holds the trees' cells.
            const int32_t oldLast = shape.first + shape.count - 1;
            const bool shrink = !GraphHeld(planner) && r.Chance(50);
            int32_t first = shrink ? shape.first + int32_t(r.Below(uint32_t(shape.count)))
                                   : shape.first - int32_t(r.Below(2));
            int32_t last = shrink ? first + int32_t(r.Below(uint32_t(oldLast - first + 1)))
                                  : oldLast + int32_t(r.Below(2));
            if (first < 0) first = 0;
            s.face->ResizeLevels(first, last - first + 1);
            // The trees' labels after a grow at the back follow the old range (ORIGINAL-BUG there; the range is kept
            // overlapping, so they agree with their places here).
            shape.first = first;
            shape.count = last - first + 1;
        } else if (op < 78) {
            // SetLevelRange unlinks and drops the link ends itself; only portals and links hold it back. The dump
            // renumbers the pointers (the new trees may take freed addresses).
            if (planner.mPortals.empty() && planner.mLinks.empty() && planner.mPendingLinks.empty()) {
                shape.first = int32_t(r.Below(2));
                shape.count = 1 + int32_t(r.Below(3));
                s.face->SetLevelRange(shape.first, shape.count);
                Dump(s, out);
            }
        } else if (op < 80) {
            const uint32_t how = r.Below(3);
            shape.portalIds.clear();
            shape.objects.clear();
            // The blocks the clearing frees (the trees, and the portals and links whose nodes it detaches).
            const auto logFrees = [&](difftest::FreeRecorder &rec) {
                rec.Stop();
                std::vector<size_t> freed(4096);
                freed.resize(rec.SortedSizes(freed.data(), freed.size()));
                s.log.insert(s.log.end(), {0x4f000000u, uint32_t(rec.Overflowed()), uint32_t(freed.size())});
                for (size_t size : freed) s.log.push_back(uint32_t(size));
            };
            if (how == 2) {
                // Init again on a planner that may hold obstacles, portals and links: it clears them first. The
                // dump renumbers the pointers (the new trees may take freed addresses).
                difftest::FreeRecorder rec;
                init();
                logFrees(rec);
                Dump(s, out);
            } else {
                difftest::FreeRecorder rec;
                if (how == 0) s.face->Clear();
                else s.face->Shutdown();
                logFrees(rec);
                // No trees are left: the empty planner is dumped, then given a new range (every later step wants
                // trees).
                Dump(s, out);
                shape.first = int32_t(r.Below(2));
                shape.count = 1 + int32_t(r.Below(3));
                s.face->SetLevelRange(shape.first, shape.count);
            }
        } else if (op < 82) {
            planner.SetSummaryMode(r.Chance(50), r.Chance(50));
        } else if (op < 85) {
            const cLinkEndList ends = planner.LinkEnds();
            s.Note(uint32_t(ends.size()));
            for (const cLinkEnd &end : ends)
                s.log.insert(s.log.end(), {Bits(end.x), Bits(end.y), Bits(end.level), uint32_t(end.kind)});
        } else if (op < 88) {
            for (int32_t level = -1; level <= 5; ++level)
                s.log.insert(s.log.end(), {s.Norm(planner.Tree(level)), s.Norm(planner.TreeForLevel(level)),
                                           uint32_t(planner.IsLevelValid(level))});
        } else if (op < 91) {
            cSearchParams params;
            params.mObjectId = r.Chance(50) ? nullptr : &kObjectId;
            params.mPlanner = &planner;
            const float level = std::bit_cast<float>(treeLevel());
            const float from[3] = {r.Coord(shape.width), r.Coord(shape.width), level};
            const float to[3] = {r.Coord(shape.width), r.Coord(shape.width), level};
            s.Note(uint32_t(planner.SegmentBlocked(&params, from, to, r.Chance(50) ? 0.0f : 0.125f)));
        } else if (op < 93) {
            static const uint32_t kIids[] = {1, cIPathPlanner::kIid, cQuadTree::kIidQuadTree2, cIPathPlanner::kClassId,
                                             0x12345678};
            void *out = &planner; // left alone on a refusal
            const bool ok = s.face->QueryInterface(kIids[r.Below(5)], &out);
            s.log.insert(s.log.end(), {uint32_t(ok), s.Norm(out)});
            if (ok) s.Note(s.face->Release());
        } else if (op < 95) {
            s.Note(s.face->AddRef());
            s.Note(s.face->Release());
        } else if (op < 97) {
            planner.Relink();
        } else {
            // A search running elsewhere: the calls that wait for it, and those refused while it runs. Half the time
            // the trees are locked too, as the search holds them (0x200ac0): edges added or removed then wait in the
            // trees' queues, and the search's end leaves them there for the next lock (Relink, FindPath or an edit).
            planner.mBusy = 1;
            const bool locked = r.Chance(50);
            if (locked) {
                for (auto &tree : planner.mTrees) {
                    if (s.ours) tree->Lock();
                    else s.ctx.Original<TreeFn>(kTreeLock)(tree.Get());
                }
            }
            const uint32_t n = 1 + r.Below(4);
            for (uint32_t i = 0; i < n; ++i) {
                switch (r.Below(7)) {
                case 0: addPortal(true); break;
                case 1: portalEdge(); break;
                case 2: s.Note(uint32_t(s.face->RemovePortal(object()))); break;
                case 3: addLink(); break;
                case 4: s.Note(uint32_t(s.face->RemoveLink(object()))); break;
                case 5: addObstacle(); break;
                default: s.Note(uint32_t(s.face->RemoveObstacle(obstacleSide(), 1 + r.Below(5)))); break;
                }
            }
            if (locked) {
                for (auto &tree : planner.mTrees) {
                    if (s.ours) tree->Unlock();
                    else s.ctx.Original<TreeFn>(kTreeUnlock)(tree.Get());
                }
            }
            planner.mBusy = 0;
        }
        if (r.Chance(10)) Dump(s, out);
    }

    Dump(s, out);
    out.insert(out.end(), s.log.begin(), s.log.end());

    // Released to the end: the destructor (0x1fd0e0 / 0x1fce40) clears and frees the trees, timers and search.
    std::vector<size_t> sizes(1 << 16);
    bool overflowed = false;
    {
        difftest::FreeRecorder rec;
        while (planner.mRefCount > 1) s.face->Release();
        out.push_back(s.face->Release());
        sizes.resize(rec.SortedSizes(sizes.data(), sizes.size()));
        overflowed = rec.Overflowed();
    }
    out.insert(out.end(), {uint32_t(overflowed), uint32_t(sizes.size())});
    for (size_t size : sizes) out.push_back(uint32_t(size));
    for (const Counter &counter : s.counters) out.insert(out.end(), {counter.count, counter.releases});
}

void Compare(difftest::Context &ctx, const char *what, int c, const std::vector<uint32_t> &a,
             const std::vector<uint32_t> &b)
{
    ++ctx.cases;
    size_t at = 0;
    while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
    if (at != a.size() || at != b.size())
        ctx.Fail("%s case %d: word %zu of %zu/%zu differs (original %08x, ours %08x)", what, c, at, a.size(), b.size(),
                 at < a.size() ? a[at] : 0u, at < b.size() ? b[at] : 0u);
    if (at != a.size() || at != b.size()) {
        // The words around the difference (which dump field or call it is in).
        char text[512] = {};
        size_t used = 0;
        for (size_t i = at >= 12 ? at - 12 : 0; i < at + 12 && i < a.size() && used + 10 < sizeof text; ++i)
            used += size_t(std::snprintf(text + used, sizeof text - used, i == at ? "[%08x] " : "%08x ", a[i]));
        ctx.Fail("    around it (original): %s", text);
    }
}

// The constructed planner: its table pair, every field (the generator's state, the stopwatches by presence).
void DumpConstructed(Side &s, std::vector<uint32_t> &out)
{
    cPathPlanner &p = *s.Planner();
    out.push_back(uint32_t(vtpair::IsTableOf(vtpair::WordAt(&p), s.ours ? vtpair::Side::Ours : vtpair::Side::Original,
                                             kPlannerTable)));
    out.insert(out.end(), {uint32_t(p.mTrees.size()), uint32_t(p.mLinks.size()), uint32_t(p.mPendingLinks.size()),
                           uint32_t(p.mPendingLinkRemovals.size()), uint32_t(p.mPortals.size()),
                           uint32_t(p.mNextPortalId), uint32_t(p.mLinkEndNodes.size()), p.mRefCount, Bits(p.mX),
                           Bits(p.mY), Bits(p.mWidth), Bits(p.mHeight), Bits(p.mCellSize), Bits(p.mUnidentified68),
                           uint32_t(p.mBusy), uint32_t(p.mFirstLevel), uint32_t(p.mSearch != nullptr),
                           uint32_t(p.mSearchTimer != nullptr), uint32_t(p.mUnidentified94 != nullptr)});
    const auto *random = reinterpret_cast<const uint32_t *>(&p.mRandom);
    out.insert(out.end(), random, random + sizeof(cRZRandom) / 4);
}

} // namespace

// The factory and constructor (0x1fed50, 0x1fca70) and Release to the destructor on a fresh planner.
DIFF_TEST(PathPlanner_Lifetime, kFactory)
{
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    RandomScope random;
    ClockScope clock(ctx);
    std::vector<uint32_t> out[2];
    for (int side = 0; side < 2; ++side) {
        Side s(side == 1, ctx);
        gSide = &s;
        s.face = s.ours ? cPathPlanner::Create() : ctx.Original<FactoryFn>(kFactory)();
        DumpConstructed(s, out[side]);
        out[side].push_back(s.face->AddRef());
        std::vector<size_t> sizes(64);
        {
            difftest::FreeRecorder rec;
            out[side].push_back(s.face->Release());
            sizes.resize(rec.SortedSizes(sizes.data(), sizes.size()));
        }
        for (size_t size : sizes) out[side].push_back(uint32_t(size));
        gSide = nullptr;
    }
    Compare(ctx, "planner lifetime", 0, out[0], out[1]);
}

// Scripts over one planner a side: every slot through the table, the searches with their callbacks and filters, the
// queued link changes, and Release to the destructor.
DIFF_TEST(PathPlanner_Script, 0x201b40)
{
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    PoolScope pool;
    RandomScope random;
    ClockScope clock(ctx);
    shape::StandIn comStand{0x1ae18d, &::GZCOM, &StandGZCOM};
    const uint16_t savedGeneration = cAStarSearch::Generation();
    std::mt19937 rng(0x9a7491);
    for (int c = 0; c < 120; ++c) {
        const uint32_t seed = rng();
        const uint16_t generation = uint16_t(0xfff0 + seed % 32);
        std::vector<uint32_t> out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            pool.Reset();
            gNow = 1000;
            cAStarSearch::Generation() = generation;
            Side s(side == 1, ctx);
            gSide = &s;
            RunScript(s, seed, out[side]);
            const auto state = pool.State();
            out[side].insert(out[side].end(), state.begin(), state.end());
            out[side].push_back(cAStarSearch::Generation());
            gSide = nullptr;
        }
        Compare(ctx, "planner script", c, out[0], out[1]);
    }
    cAStarSearch::Generation() = savedGeneration;
}

namespace {

// ---- cQuadTreeCell::ReportObstacles (0x206160) --------------------------------------------------------------------
// Only the image's obstacle builder (0x1fde50, still WL-P1f2's) calls it, so the planner script never reaches ours:
// here both sides build the same small cell trees (our cells, edges and obstacle info) and ask either body.

std::vector<uint32_t> *gEdgeLog = nullptr;

void EdgeAsked(uint32_t *level, float *cost, cIGZUnknown *data, const int16_t *searcherId)
{
    gEdgeLog->insert(gEdgeLog->end(), {0xed000000u, *level, std::bit_cast<uint32_t>(*cost), Word(data), Word(searcherId)});
    *level = (*level * 3 + uint32_t(gEdgeLog->size())) % 5;
    *cost += 0.5f;
}

struct ReportTree {
    std::mt19937 &d;
    cCellEdge (&edges)[8];
    std::vector<cQuadTreeCell *> cells;

    void AddDrawnEdges(cQuadTreeCell *cell)
    {
        for (cCellEdge &edge : edges)
            if (d() % 3 == 0) cell->AddEdge(&edge);
    }
    cQuadTreeCell *Build(int32_t level)
    {
        auto *cell = new cQuadTreeCell(5, int32_t(d() % 4), int32_t(d() % 4), level, 2.0f);
        cell->AddRef();
        cells.push_back(cell);
        if (level < 3 && d() % 2) {
            const bool shared = d() % 2; // the split's way: every child lists the parent's edges
            if (shared) AddDrawnEdges(cell);
            // Twins: leaves holding one of edges 6 and 7, which often differ only in id, so the cell can be uniform
            // while its children report different obstacles.
            const bool twins = !shared && d() % 4 == 0;
            for (int32_t i = 0; i < 4; ++i) {
                cQuadTreeCell *child = twins ? TwinLeaf(level + 1)
                                       : shared && d() % 4 ? Leaf(level + 1)
                                                           : Build(level + 1);
                cell->SetChild(i, child);
                child->Release();
            }
            if (shared) cell->GiveEdgesToChildren();
            cell->mFlags |= cQuadTreeCell::kShapeChanged; // as the tree marks every cell it splits
        } else {
            AddDrawnEdges(cell);
        }
        return cell;
    }
    cQuadTreeCell *TwinLeaf(int32_t level)
    {
        cQuadTreeCell *cell = Leaf(level);
        cell->AddEdge(&edges[6 + d() % 2]);
        return cell;
    }
    cQuadTreeCell *Leaf(int32_t level)
    {
        auto *cell = new cQuadTreeCell(5, int32_t(d() % 4), int32_t(d() % 4), level, 2.0f);
        cell->AddRef();
        cells.push_back(cell);
        return cell;
    }
};

} // namespace

// Cell trees (split or not, the children sharing the parent's edges or not, portals among the edges), edges with and
// without callbacks (some already asked this search), and searches with no parameters, no context or an object id's
// address. Compared: the obstacles reported, the callbacks' calls, every edge's answer and every cell's flags.
DIFF_TEST(PathPlanner_QuadTreeCellReportObstacles, 0x206160)
{
    PoolScope pool;
    using ReportFn = void(__thiscall *)(cQuadTreeCell *, cSearchParams *, cPathObstacleInfo *);
    static const uint32_t kLevels[] = {0, 1, 2, 3, 0x80000000u};
    static const int16_t objectId = 0x1234;
    std::mt19937 rng(0x206160);
    for (int c = 0; c < 400; ++c) {
        const uint32_t seed = rng();
        std::vector<uint32_t> out[2];
        for (int side = 0; side < 2; ++side) {
            pool.Reset();
            std::mt19937 d(seed);
            gEdgeLog = &out[side];
            cCellEdge edges[8];
            for (uint32_t k = 0; k < 8; ++k) {
                cCellEdge &e = edges[k];
                e.mLevel = kLevels[d() % 5];
                e.mCost = float(1 + d() % 4);
                e.mSide = uint16_t(d() % 8 == 0 ? 0 : 1 + d() % 2);
                e.mId = 0x100 + k;
                if (d() % 2) e.mCallback = &EdgeAsked;
                if (d() % 4 == 0) {
                    e.mEvaluated = true;
                    e.mEvaluatedLevel = kLevels[d() % 5];
                    e.mEvaluatedCost = 7.0f;
                }
            }
            if (d() % 2) { // edge 7 a copy of edge 6 under its own id
                edges[7] = edges[6];
                edges[7].mId = 0x107;
            }
            ReportTree tree{d, edges, {}};
            cQuadTreeCell *root = tree.Build(0);
            cQuadTreeCell *asked = d() % 4 ? root : tree.cells[d() % tree.cells.size()];
            cSearchParams params;
            params.mObjectId = d() % 2 ? &objectId : nullptr;
            cSearchParams *passed = d() % 5 ? &params : nullptr;
            {
                cPathObstacleInfo info;
                if (side == 0) ctx.Original<ReportFn>(0x206160)(asked, passed, &info);
                else asked->ReportObstacles(passed, &info);
                out[side].push_back(uint32_t(info.mObstacles.size()));
                for (const cPathObstacle &o : info.mObstacles) out[side].insert(out[side].end(), {o.mFirst, o.mSecond});
            }
            for (const cCellEdge &e : edges)
                out[side].insert(out[side].end(),
                                 {uint32_t(e.mEvaluated), e.mEvaluatedLevel, std::bit_cast<uint32_t>(e.mEvaluatedCost)});
            for (cQuadTreeCell *cell : tree.cells) out[side].push_back(cell->mFlags);
            root->Release();
            gEdgeLog = nullptr;
        }
        Compare(ctx, "report obstacles", c, out[0], out[1]);
    }
}

// ---- the link and portal helpers (row WL-P1f2a) ---------------------------------------------------------------------

namespace nPathPlanner {
// The private helpers, called directly on our planner (the original side calls the image's bodies by RVA).
struct cPathPlannerTestAccess {
    static void StepAlongPortal(cPathPlanner &p, cPortal *link, float *dx, float *dy) { p.StepAlongPortal(link, dx, dy); }
    static void DisconnectLink(cPathPlanner &p, uint32_t objectId) { p.DisconnectLink(objectId); }
    static void PrepareSearch(cPathPlanner &p, cSearchParams *params) { p.PrepareSearch(params); }
    static void RefreshPortalNodes(cPathPlanner &p) { p.RefreshPortalNodes(); }
    static void LinkPortalCells(cPathPlanner &p, cSearchParams *params) { p.LinkPortalCells(params); }
    static void RelinkPortals(cPathPlanner &p) { p.RelinkPortals(); }
    static void BuildObstacles(cPathPlanner &p, cSearchParams *params, cPathObstacleInfo *info)
    {
        p.BuildObstacles(params, info);
    }
    // Row WL-P1f2b: the path builder and its smoothing passes.
    static void BuildPath(cPathPlanner &p, cSearchParams *params, cPath *path) { p.BuildPath(params, path); }
    static void SubdivideBlocked(cPathPlanner &p, cSearchParams *params, cPath *path)
    {
        p.SubdivideBlocked(params, path);
    }
    static void DropCheapDetours(cPathPlanner &p, cSearchParams *params, cPath *path)
    {
        p.DropCheapDetours(params, path);
    }
    static void CutCorners(cPathPlanner &p, cSearchParams *params, cPath *path, bool cut, bool subdivide)
    {
        p.CutCorners(params, path, cut, subdivide);
    }
    static void Relax(cPathPlanner &p, cSearchParams *params, cPath *path, float factor, bool checkBlocked)
    {
        p.Relax(params, path, factor, checkBlocked);
    }
    static void RelaxByFacing(cPathPlanner &p, cSearchParams *params, cPath *path, float factor, bool checkBlocked)
    {
        p.RelaxByFacing(params, path, factor, checkBlocked);
    }
    static void BendToFacings(cPathPlanner &p, cSearchParams *params, cPath *path) { p.BendToFacings(params, path); }
};
} // namespace nPathPlanner

namespace {

using Access = cPathPlannerTestAccess;

// A side word as the game's carry them: an obstacle key in the high half (sometimes negative as an int16), small flags
// in the low half (the fake callbacks and filter branch on bits 0 and 1).
uint32_t DrawSideWord(std::mt19937 &d)
{
    static const uint32_t kKeys[] = {0x0000u, 0x0001u, 0x0042u, 0x7fffu, 0x8000u, 0xfffeu, 0xffffu};
    return kKeys[d() % 7] << 16 | d() % 4;
}

// The order of each node's neighbours, by the numbers the last dump gave (the dump itself compares them sorted).
void DumpNeighborOrder(Side &s, std::vector<uint32_t> &out)
{
    cPathPlanner &p = *s.Planner();
    const auto node = [&](cAStarGraphNode *n) {
        out.push_back(0x0dde0000u | s.Known(n));
        if (!n) return;
        out.push_back(uint32_t(n->mNeighbors.size()));
        for (auto &neighbor : n->mNeighbors) out.push_back(s.Known(neighbor.Get()));
    };
    for (auto &link : p.mLinks)
        for (auto &n : link->mNodes) node(n.Get());
    for (auto &[id, portal] : p.mPortals)
        for (auto &n : portal->mNodes) node(n.Get());
    for (auto &[key, end] : p.mLinkEndNodes) node(end.Get());
}

// A planner a side with portals, links (some sharing link ends, some one-way) and obstacles, then the helpers called
// directly in a drawn order on it: each side runs its own planner's bodies (the image's by RVA on the image's planner).
void RunHelperScript(Side &s, uint32_t seed, std::vector<uint32_t> &out)
{
    using StepFn = void(__thiscall *)(cPathPlanner *, cPortal *, float *, float *);
    using ObjectFn = void(__thiscall *)(cPathPlanner *, uint32_t);
    using ParamsFn = void(__thiscall *)(cPathPlanner *, cSearchParams *);
    using PlainFn = void(__thiscall *)(cPathPlanner *);
    using ObstaclesFn = void(__thiscall *)(cPathPlanner *, cSearchParams *, cPathObstacleInfo *);

    std::mt19937 d(seed);
    const auto below = [&](uint32_t n) { return uint32_t(d() % n); };
    FakePathFilter pathFilter;
    FakePortalFilter portalFilter;
    s.face = s.ours ? cPathPlanner::Create() : s.ctx.Original<FactoryFn>(kFactory)();
    cPathPlanner &planner = *s.Planner();
    static const float kCellSizes[] = {0.5f, 1.0f, 2.0f};
    const float width = 8.0f;
    const int32_t first = int32_t(below(2)), count = 1 + int32_t(below(2));
    s.face->Init(0.0f, 0.0f, width, width, first, count, kCellSizes[below(3)], 1.0f);
    const auto level = [&] { return first + int32_t(below(uint32_t(count))); };
    const auto coord = [&] { return static_cast<float>(1 + below(127)) / 16.0f; };

    std::vector<uint32_t> objects;
    const auto addLink = [&] {
        const uint32_t obj = 0x100 + below(5);
        const cPortalSideWords w0{DrawSideWord(d), DrawSideWord(d)}, w1{DrawSideWord(d), DrawSideWord(d)};
        // A link end is shared by the links naming it (0: the side stands on its tree).
        const uint32_t end0 = below(3) ? 0 : 1 + below(3), end1 = below(3) ? 0 : 1 + below(3);
        const int32_t level0 = level(), level1 = level();
        s.Note(uint32_t(s.face->AddLink(obj, coord(), coord(), level0, float(below(8)) * 0.785398f, end0, &w0, coord(),
                                        coord(), level1, float(below(8)) * 0.785398f, end1, &w1,
                                        0.5f + float(below(3)) * 0.5f, below(5) == 0, below(2) == 0,
                                        below(2) ? &PortalBlocked : nullptr)));
        objects.push_back(obj);
    };
    const auto addPortal = [&] {
        const cPortalSideWords w0{DrawSideWord(d), DrawSideWord(d)}, w1{DrawSideWord(d), DrawSideWord(d)};
        const float x0 = coord(), y0 = coord(), x1 = coord(), y1 = coord();
        const int32_t portalLevel = level();
        const uint32_t id = s.face->AddPortal(0x200 + below(3), x0, y0, &w0, x1, y1, &w1,
                                              0.25f + float(below(4)) * 0.25f, below(5) == 0,
                                              below(2) ? &PortalBlocked : nullptr, below(4) ? &PortalClosed : nullptr,
                                              portalLevel);
        s.Note(id);
        float b[4] = {coord(), coord(), coord(), coord()};
        int32_t edgeLevel = level();
        if (const uint32_t door = below(3)) {
            // A doorway on the portal's level: the edge spans its two points (walks across it cross it inside its
            // cells), or only side 0's end, short of the midpoint (walks cross it on the way out of its cells).
            const float reach = door == 1 ? 1.0f : 0.375f;
            const float far0 = x0 + (x1 - x0) * reach, far1 = y0 + (y1 - y0) * reach;
            const float pad = door == 1 ? 0.5f : 0.0625f;
            b[0] = (std::min)(x0, far0) - pad;
            b[1] = (std::min)(y0, far1) - pad;
            b[2] = (std::max)(x0, far0) + pad;
            b[3] = (std::max)(y0, far1) + pad;
            edgeLevel = portalLevel;
        }
        s.Note(uint32_t(s.face->AddPortalEdge(int32_t(id), b[0], b[1], b[2], b[3], edgeLevel, 1.0f, int32_t(below(4)))));
    };
    const auto addObstacle = [&] {
        float b[4] = {coord(), coord(), coord(), coord()};
        s.Note(uint32_t(s.face->AddObstacle(1 + below(5), b[0], b[1], b[2], b[3], level(), below(2) ? 1.0f : 1000.0f,
                                            int32_t(below(4)), below(3) ? 2u : 0x65u, nullptr, nullptr, below(2))));
    };
    const auto params = [&](cSearchParams &p) -> cSearchParams * {
        p.mObjectId = below(3) ? &kObjectId : nullptr;
        p.mPlanner = &planner;
        p.mPortalFilter = below(3) ? &portalFilter : nullptr;
        return below(8) ? &p : nullptr;
    };

    for (uint32_t i = 0, n = 2 + below(6); i < n; ++i) addLink();
    for (uint32_t i = 0, n = below(4); i < n; ++i) addPortal();
    for (uint32_t i = 0, n = below(6); i < n; ++i) addObstacle();
    // Link ends and portal nodes held in place (ConnectLink and MoveNodesToPoints leave a fixed node where it is).
    for (auto &[key, end] : planner.mLinkEndNodes)
        if (below(3) == 0) end->mFixedPosition = true;
    for (auto &link : planner.mLinks)
        for (auto &node : link->mNodes)
            if (below(5) == 0) node->mFixedPosition = true;
    // More links on the same link ends (an existing end moves to the new side's point, unless fixed).
    for (uint32_t i = 0, n = below(4); i < n; ++i) addLink();
    s.face->Commit();
    Dump(s, out);
    DumpNeighborOrder(s, out);

    for (uint32_t step = 0, steps = 6 + below(10); step < steps; ++step) {
        const uint32_t op = below(9);
        s.Note(0x5e000000u | op);
        cSearchParams p;
        switch (op) {
        case 0: { // StepAlongPortal on a link or portal, or on a free-standing portal with odd points
            float dx = -7.0f, dy = -7.0f;
            cPortal *target = nullptr;
            fx::CountedRef<cPortal> loose;
            if (!planner.mLinks.empty() && below(2)) {
                target = planner.mLinks[below(uint32_t(planner.mLinks.size()))].Get();
            } else {
                static const float kOdd[] = {0.0f, -0.0f, 1.0f, -1.0f, 2.5f, NAN, INFINITY, -INFINITY};
                const cPortalSideWords w{};
                loose.Assign(new cPortal(1, 1, kOdd[below(8)], kOdd[below(8)], level(), 0.0f, 0, w, kOdd[below(8)],
                                         kOdd[below(8)], level(), 0.0f, 0, w, 1.0f, false, false, nullptr, nullptr));
                if (below(2)) loose->mSides[1] = loose->mSides[0]; // a tie on both axes
                target = loose.Get();
            }
            if (s.ours) Access::StepAlongPortal(planner, target, &dx, &dy);
            else s.ctx.Original<StepFn>(0x203970)(&planner, target, &dx, &dy);
            s.log.insert(s.log.end(), {Bits(dx), Bits(dy)});
            break;
        }
        case 1: { // DisconnectLink directly (an object with several links, one with none)
            const uint32_t obj = objects.empty() || below(5) == 0 ? 0x1ff : objects[below(uint32_t(objects.size()))];
            if (s.ours) Access::DisconnectLink(planner, obj);
            else s.ctx.Original<ObjectFn>(0x1ff900)(&planner, obj);
            break;
        }
        case 2: {
            cSearchParams *passed = params(p);
            if (s.ours) Access::PrepareSearch(planner, passed);
            else s.ctx.Original<ParamsFn>(0x1fec70)(&planner, passed);
            break;
        }
        case 3:
            for (auto &link : planner.mLinks) link->mStale[0] = link->mStale[1] = false;
            for (auto &[id, portal] : planner.mPortals) portal->mStale[0] = portal->mStale[1] = false;
            if (s.ours) Access::RefreshPortalNodes(planner);
            else s.ctx.Original<PlainFn>(0x200b00)(&planner);
            break;
        case 4: {
            // The links' points moved (as a link's object does), so the nodes stray from them.
            for (auto &link : planner.mLinks) {
                if (!below(2)) continue;
                cPortalSide &moved = link->mSides[below(2)];
                (below(2) ? moved.x : moved.y) += below(2) ? 0.5f : 0.0005f;
            }
            cSearchParams *passed = params(p);
            if (s.ours) Access::LinkPortalCells(planner, passed);
            else s.ctx.Original<ParamsFn>(0x203ea0)(&planner, passed);
            break;
        }
        case 5:
            for (auto &link : planner.mLinks)
                if (below(2)) link->mChanged = true;
            if (s.ours) Access::RelinkPortals(planner);
            else s.ctx.Original<PlainFn>(0x1ffb70)(&planner);
            break;
        case 6:
            addLink();
            break;
        case 7: { // a search for its path, then the obstacles along it built directly
            std::vector<RouteGoal> starts(1), goals(1);
            for (RouteGoal *g : {&starts[0], &goals[0]}) {
                g->x = coord();
                g->y = coord();
                g->level = level();
                g->angle = -999.0f;
                g->startWeight = 1.0f;
                g->linkEnd = below(4) ? 0u : 1u + below(3);
            }
            // Mostly a walk through a doorway, from before one side of a portal or link to beyond the other (each end
            // on its side's level), with blocked portals priced so the path crosses it (closed to the walker before or
            // after the search most of the time): the obstacles built below then report the crossing, in the cells or
            // from one of a link's nodes to the other.
            const bool viaLink = !planner.mLinks.empty() && (planner.mPortals.empty() || below(2));
            const bool doorway = (viaLink || !planner.mPortals.empty()) && below(4) != 0;
            cPortal *lockLater = nullptr;
            if (doorway) {
                cPortal *picked;
                if (viaLink) {
                    picked = planner.mLinks[below(uint32_t(planner.mLinks.size()))].Get();
                } else {
                    auto it = planner.mPortals.begin();
                    std::advance(it, below(uint32_t(planner.mPortals.size())));
                    picked = it->second.Get();
                }
                cPortal &door = *picked;
                // Locked before the search, after it (the walk then crosses the open door, as the answer that
                // reports it comes later), or left as it is.
                switch (below(4)) {
                case 0: break;
                case 1: door.mBlocked[0] = door.mBlocked[1] = true; break;
                default: lockLater = &door; break;
                }
                const cPortalSide &a = door.mSides[0], &b = door.mSides[1];
                const float mx = (a.x + b.x) * 0.5f, my = (a.y + b.y) * 0.5f;
                const float reach = below(2) ? 0.75f : -0.75f; // which side the walk starts on
                const float ux = (b.x - a.x) * reach, uy = (b.y - a.y) * reach;
                const auto inside = [&](float v) { return (std::min)((std::max)(v, 0.0625f), width - 0.0625f); };
                starts[0].x = inside(mx - ux);
                starts[0].y = inside(my - uy);
                goals[0].x = inside(mx + ux);
                goals[0].y = inside(my + uy);
                starts[0].level = reach > 0.0f ? a.mLevel : b.mLevel;
                goals[0].level = reach > 0.0f ? b.mLevel : a.mLevel;
                starts[0].linkEnd = goals[0].linkEnd = 0;
            }
            const float goal[3] = {goals[0].x, goals[0].y, float(goals[0].level)};
            cIPath *path = nullptr;
            const int16_t *const context = below(4) ? &kObjectId : nullptr;
            const uint32_t drawnFlags = below(2) ? 0u : cSearchParams::kBlockedPortalsCost;
            const uint32_t flags = doorway ? cSearchParams::kBlockedPortalsCost : drawnFlags;
            const bool ok = s.face->FindPath(context, &pathFilter, below(2) ? &portalFilter : nullptr, &starts, goal,
                                             &goals, &path, nullptr, nullptr, flags, nullptr);
            s.Note(0xf9000000u | uint32_t(ok));
            LogPath(s, path);
            if (lockLater) lockLater->mBlocked[0] = lockLater->mBlocked[1] = true;
            cSearchParams passed;
            passed.mObjectId = context;
            passed.mPlanner = &planner;
            // As FindPath does: the search may cross blocked portals at a cost, the obstacles are built without it
            // (so a blocked crossing on the path is reported).
            passed.mFlags = below(4) ? 0u : flags;
            cPathObstacleInfo info;
            if (s.ours) Access::BuildObstacles(planner, &passed, &info);
            else s.ctx.Original<ObstaclesFn>(0x1fde50)(&planner, &passed, &info);
            s.Note(uint32_t(info.mObstacles.size()));
            for (const cPathObstacle &o : info.mObstacles) s.log.insert(s.log.end(), {o.mFirst, o.mSecond});
            break;
        }
        default:
            s.Note(uint32_t(s.face->RemoveLink(objects.empty() ? 0x1ff : objects[below(uint32_t(objects.size()))])));
            break;
        }
        Dump(s, out);
        DumpNeighborOrder(s, out);
    }
    out.insert(out.end(), s.log.begin(), s.log.end());
    std::vector<size_t> sizes(1 << 14);
    {
        difftest::FreeRecorder rec;
        while (planner.mRefCount > 1) s.face->Release();
        out.push_back(s.face->Release());
        sizes.resize(rec.SortedSizes(sizes.data(), sizes.size()));
        out.push_back(uint32_t(rec.Overflowed()));
    }
    for (size_t size : sizes) out.push_back(uint32_t(size));
}

// One doorway a planner (its edge over the whole door, or over side 0's end only, short of the midpoint), then walks
// through it and the obstacles along each path built directly. The door is open, locked before the search (crossed at
// the blocked portals' price) or locked after it (as an answer that changes before the obstacles are built), so each of
// the builder's crossings is reached: inside the edge's cells, and out of them across the midpoint.
void RunDoorwayScript(Side &s, uint32_t seed, std::vector<uint32_t> &out)
{
    using ObstaclesFn = void(__thiscall *)(cPathPlanner *, cSearchParams *, cPathObstacleInfo *);

    std::mt19937 d(seed);
    const auto below = [&](uint32_t n) { return uint32_t(d() % n); };
    const auto unit = [&] { return float(below(1025)) / 1024.0f; };
    FakePathFilter pathFilter;
    s.face = s.ours ? cPathPlanner::Create() : s.ctx.Original<FactoryFn>(kFactory)();
    cPathPlanner &planner = *s.Planner();
    static const float kCellSizes[] = {0.25f, 0.5f, 1.0f, 2.0f};
    const float width = 8.0f;
    s.face->Init(0.0f, 0.0f, width, width, 0, 1, kCellSizes[below(4)], 1.0f);

    // The door's two points at least two apart, inside the lot.
    float x0, y0, x1, y1;
    do {
        x0 = 1.0f + unit() * 6.0f;
        y0 = 1.0f + unit() * 6.0f;
        x1 = 1.0f + unit() * 6.0f;
        y1 = 1.0f + unit() * 6.0f;
    } while ((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0) < 4.0f);
    const cPortalSideWords w0{DrawSideWord(d), DrawSideWord(d)}, w1{DrawSideWord(d), DrawSideWord(d)};
    const uint32_t id = s.face->AddPortal(0x200, x0, y0, &w0, x1, y1, &w1, 0.25f + float(below(4)) * 0.25f, false,
                                          below(4) ? nullptr : &PortalBlocked, nullptr, 0);
    s.Note(id);
    static const float kReach[] = {1.0f, 0.25f, 0.375f, 0.45f};
    const float reach = kReach[below(4)], pad = below(2) ? 0.0625f : 0.25f;
    const float far0 = x0 + (x1 - x0) * reach, far1 = y0 + (y1 - y0) * reach;
    s.Note(uint32_t(s.face->AddPortalEdge(int32_t(id), (std::min)(x0, far0) - pad, (std::min)(y0, far1) - pad,
                                          (std::max)(x0, far0) + pad, (std::max)(y0, far1) + pad, 0, 1.0f,
                                          int32_t(below(4)))));
    s.face->Commit();
    cPortal &door = *planner.mPortals.begin()->second.Get();

    for (uint32_t walk = 0, walks = 4 + below(5); walk < walks; ++walk) {
        door.mBlocked[0] = door.mBlocked[1] = false;
        const uint32_t lock = below(3); // 0: open, 1: locked before the search, 2: locked after it
        if (lock == 1) door.mBlocked[0] = door.mBlocked[1] = true;
        // From before one end to beyond the other, a little off the door's line.
        const float from = -0.1f - unit() * 0.4f, to = 1.1f + unit() * 0.4f;
        const bool back = below(2) != 0;
        const float t0 = back ? to : from, t1 = back ? from : to;
        const float offX = (unit() - 0.5f) * 0.5f, offY = (unit() - 0.5f) * 0.5f;
        const auto inside = [&](float v) { return (std::min)((std::max)(v, 0.0625f), width - 0.0625f); };
        std::vector<RouteGoal> starts(1), goals(1);
        starts[0].x = inside(x0 + (x1 - x0) * t0 + offX);
        starts[0].y = inside(y0 + (y1 - y0) * t0 + offY);
        goals[0].x = inside(x0 + (x1 - x0) * t1 - offX);
        goals[0].y = inside(y0 + (y1 - y0) * t1 - offY);
        for (RouteGoal *g : {&starts[0], &goals[0]}) {
            g->level = 0;
            g->angle = -999.0f;
            g->startWeight = 1.0f;
            g->linkEnd = 0;
        }
        const float goal[3] = {goals[0].x, goals[0].y, 0.0f};
        const int16_t *const context = below(4) ? &kObjectId : nullptr;
        const uint32_t flags = lock == 1 || below(2) ? cSearchParams::kBlockedPortalsCost : 0u;
        cIPath *path = nullptr;
        const bool ok = s.face->FindPath(context, &pathFilter, nullptr, &starts, goal, &goals, &path, nullptr, nullptr,
                                         flags, nullptr);
        s.Note(0xf9000000u | uint32_t(ok));
        LogPath(s, path);
        if (lock == 2) door.mBlocked[0] = door.mBlocked[1] = true;
        if (below(3) == 0) door.mStale[0] = door.mStale[1] = true; // re-asked through the callback, if any
        cSearchParams passed;
        passed.mObjectId = context;
        passed.mPlanner = &planner;
        passed.mFlags = below(4) ? 0u : cSearchParams::kBlockedPortalsCost;
        cPathObstacleInfo info;
        if (s.ours) Access::BuildObstacles(planner, &passed, &info);
        else s.ctx.Original<ObstaclesFn>(0x1fde50)(&planner, &passed, &info);
        s.Note(uint32_t(info.mObstacles.size()));
        for (const cPathObstacle &o : info.mObstacles) s.log.insert(s.log.end(), {o.mFirst, o.mSecond});
        s.log.insert(s.log.end(), {uint32_t(door.mBlocked[0]), uint32_t(door.mBlocked[1]), uint32_t(door.mStale[0]),
                                   uint32_t(door.mStale[1])});
    }
    out.insert(out.end(), s.log.begin(), s.log.end());
    while (planner.mRefCount > 1) s.face->Release();
    out.push_back(s.face->Release());
}

} // namespace

// The obstacles along walks through a doorway (BuildObstacles 0x1fde50): the crossings found in the door's edge cells
// and on leaving them across the midpoint, with the door open, locked before the search or locked after it, and its
// blocked answer re-asked through the callback or not. Compared: the paths, the obstacles and the door's answers.
DIFF_TEST(PathPlanner_Doorways, 0x1fde50)
{
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    PoolScope pool;
    RandomScope random;
    ClockScope clock(ctx);
    shape::StandIn comStand{0x1ae18d, &::GZCOM, &StandGZCOM};
    const uint16_t savedGeneration = cAStarSearch::Generation();
    std::mt19937 rng(0x1fde50);
    for (int c = 0; c < 150; ++c) {
        const uint32_t seed = rng();
        std::vector<uint32_t> out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            pool.Reset();
            gNow = 1000;
            cAStarSearch::Generation() = uint16_t(0x100 + seed % 32);
            Side s(side == 1, ctx);
            gSide = &s;
            RunDoorwayScript(s, seed, out[side]);
            const auto state = pool.State();
            out[side].insert(out[side].end(), state.begin(), state.end());
            gSide = nullptr;
        }
        Compare(ctx, "doorway obstacles", c, out[0], out[1]);
    }
    cAStarSearch::Generation() = savedGeneration;
}

// The planner's link and portal helpers called directly on drawn planners: StepAlongPortal 0x203970 (also on points
// that tie, are signed zeros, NaN or infinite), ConnectLink 0x200700 (through AddLink, with shared, fixed and one-way
// link ends; each node's neighbours compared in order), DisconnectLink 0x1ff900, PrepareSearch 0x1fec70 (the closed
// callback's answers), RefreshPortalNodes 0x200b00, LinkPortalCells 0x203ea0 (with and without parameters, context and
// portal filter), RelinkPortals 0x1ffb70 and BuildObstacles 0x1fde50 (after a search, mostly a walk through a doorway or
// across a link, locked before or after it; side words with keys in the high half). Compared: every dump, the
// callbacks' and filters' calls, the obstacles, and the frees at the end.
DIFF_TEST(PathPlanner_Helpers, 0x200700)
{
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    PoolScope pool;
    RandomScope random;
    ClockScope clock(ctx);
    shape::StandIn comStand{0x1ae18d, &::GZCOM, &StandGZCOM};
    const uint16_t savedGeneration = cAStarSearch::Generation();
    std::mt19937 rng(0x200700);
    for (int c = 0; c < 200; ++c) {
        const uint32_t seed = rng();
        std::vector<uint32_t> out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            pool.Reset();
            gNow = 1000;
            cAStarSearch::Generation() = uint16_t(0x100 + seed % 32);
            Side s(side == 1, ctx);
            gSide = &s;
            RunHelperScript(s, seed, out[side]);
            const auto state = pool.State();
            out[side].insert(out[side].end(), state.begin(), state.end());
            gSide = nullptr;
        }
        Compare(ctx, "planner helpers", c, out[0], out[1]);
    }
    cAStarSearch::Generation() = savedGeneration;
}

namespace {

// ---- the portal's own helpers, on our portals and nodes (both bodies) ---------------------------------------------

struct PortalWorld {
    std::vector<uint32_t> &out;
    std::vector<fx::CountedRef<cAStarGraphNode>> extras; // plain neighbours (pruned away)
};
PortalWorld *gWorld = nullptr;

void ClosedAsked(uint32_t *closedSides, uint32_t side0First, uint32_t side0Second, uint32_t side1First,
                 uint32_t side1Second, const int16_t *searcherId)
{
    gWorld->out.insert(gWorld->out.end(), {0xcc000000u, *closedSides, side0First, side0Second, side1First, side1Second,
                                           Word(searcherId)});
    *closedSides = (side0First ^ side1Second) % 5;
}

struct PointFilter final : cPortalPointFilter {
    uint32_t calls = 0;
    void SetObject(const int16_t *) override { gWorld->out.push_back(0xf2000000u); }
    void AdjustPoint(float *x, float *y, float angle, const cPortalSideWords *words) override
    {
        gWorld->out.insert(gWorld->out.end(), {0xf2000001u, Bits(*x), Bits(*y), Bits(angle), words->mFirst,
                                               words->mSecond});
        switch ((words->mSecond + calls++) % 4) {
        case 0: break;
        case 1: *x += 0.25f; break;
        case 2: *y = NAN; break;
        default: *y -= 0.0005f; break; // inside the tolerance
        }
    }
};

} // namespace

// cPortal::ClosedSides 0x204e20, MarkStale 0x204f30, IsOneWay 0x204f20 (4 bytes, callers-only), MoveNodesToPoints
// 0x204ff0 and cAStarPortalNode::SideWords 0x20cfd0 on portals and nodes ours builds for both sides: no callback, no
// parameters or no context; points that move, stay within the tolerance, or are NaN; fixed nodes; with and without a
// portal point filter. Narrowing (docs/verification.md): a portal with side 1's node has side 0's too (the planner
// always gives both; the image then prunes through the missing node).
DIFF_TEST(PathPlanner_PortalHelpers, 0x204ff0)
{
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    using ClosedFn = uint32_t(__thiscall *)(cPortal *, cSearchParams *);
    using PlainFn = void(__thiscall *)(cPortal *);
    using OneWayFn = bool(__thiscall *)(cPortal *);
    using MoveFn = void(__thiscall *)(cPortal *, cSearchParams *);
    using WordsFn = const cPortalSideWords *(__thiscall *)(const cAStarPortalNode *);
    static const int16_t objectId = 0x77;
    static const float kPoints[] = {1.0f, 1.0005f, 1.25f, -0.0f, NAN, 3.0f};
    std::mt19937 rng(0x204ff0);
    for (int c = 0; c < 600; ++c) {
        const uint32_t seed = rng();
        std::vector<uint32_t> out[2];
        for (int side = 0; side < 2; ++side) {
            const bool ours = side == 1;
            std::mt19937 d(seed);
            PortalWorld world{out[side], {}};
            gWorld = &world;
            const cPortalSideWords w0{DrawSideWord(d), DrawSideWord(d)}, w1{DrawSideWord(d), DrawSideWord(d)};
            fx::CountedRef<cPortal> portal(new cPortal(
                7, 9, kPoints[d() % 6], kPoints[d() % 6], 0, 0.5f, 0, w0, kPoints[d() % 6], kPoints[d() % 6], 0, 1.5f,
                0, w1, 1.0f, false, d() % 2 == 0, nullptr, d() % 4 ? &ClosedAsked : nullptr));
            cSearchParams params;
            params.mObjectId = d() % 3 ? &objectId : nullptr;
            PointFilter filter;
            params.mPortalFilter = d() % 3 ? &filter : nullptr;
            cSearchParams *passed = d() % 6 ? &params : nullptr;

            // ClosedSides.
            out[side].push_back(ours ? portal->ClosedSides(passed) : ctx.Original<ClosedFn>(0x204e20)(portal.Get(), passed));

            // The nodes: at the side's point, near it, or away; some fixed; some with plain neighbours to prune.
            const uint32_t shape = d() % 4; // 0: none, 1: side 0 only, else both
            for (int k = 0; k < 2 && shape; ++k) {
                if (k == 1 && shape == 1) break;
                const cPortalSide &ps = portal->mSides[k];
                const uint32_t away = d() % 3; // 0: at the point, 1: off along x, 2: off along y
                auto *node = new cAStarPortalNode(ps.x + (away == 1 ? 0.5f : 0.0f), ps.y + (away == 2 ? 0.5f : 0.0f),
                                                  0, d() % 5 ? portal.Get() : nullptr, k == 1);
                node->mFixedPosition = d() % 4 == 0;
                portal->mNodes[k].Assign(node);
            }
            for (int k = 0; k < 2; ++k) {
                cAStarGraphNode *node = portal->mNodes[k].Get();
                if (!node) continue;
                for (uint32_t e = 0, n = d() % 3; e < n; ++e) {
                    world.extras.emplace_back(new cAStarStartNode(float(e), 0.0f, 0));
                    node->AddNeighbor(world.extras.back().Get());
                    world.extras.back()->AddNeighbor(node);
                }
                if (k == 1 && d() % 2) {
                    node->AddNeighbor(portal->mNodes[0].Get());
                    portal->mNodes[0]->AddNeighbor(node);
                }
            }
            portal->mChanged = false;

            // SideWords, as an offset into the portal (0xffffffff for null).
            for (auto &ref : portal->mNodes) {
                auto *node = static_cast<cAStarPortalNode *>(ref.Get());
                if (!node) continue;
                const cPortalSideWords *words = ours ? node->SideWords() : ctx.Original<WordsFn>(0x20cfd0)(node);
                out[side].push_back(words ? uint32_t(reinterpret_cast<const uint8_t *>(words) -
                                                     reinterpret_cast<const uint8_t *>(portal.Get()))
                                          : 0xffffffffu);
            }

            // MoveNodesToPoints.
            if (ours) portal->MoveNodesToPoints(passed);
            else ctx.Original<MoveFn>(0x204ff0)(portal.Get(), passed);
            out[side].push_back(uint32_t(portal->mChanged));
            for (auto &ref : portal->mNodes) {
                cAStarGraphNode *node = ref.Get();
                out[side].push_back(node ? 1u : 0u);
                if (!node) continue;
                out[side].insert(out[side].end(), {Bits(node->mX), Bits(node->mY), uint32_t(node->mNeighbors.size())});
                for (auto &neighbor : node->mNeighbors)
                    out[side].push_back(neighbor.Get() == portal->mNodes[0].Get()   ? 0x10u
                                        : neighbor.Get() == portal->mNodes[1].Get() ? 0x11u
                                                                                    : uint32_t(neighbor->mX));
            }

            // MarkStale and IsOneWay.
            portal->mStale[0] = d() % 2 == 0;
            portal->mStale[1] = d() % 2 == 0;
            if (ours) portal->MarkStale();
            else ctx.Original<PlainFn>(0x204f30)(portal.Get());
            out[side].insert(out[side].end(), {uint32_t(portal->mStale[0]), uint32_t(portal->mStale[1]),
                                               uint32_t(portal->mBlocked[0]), uint32_t(portal->mChanged)});
            out[side].push_back(uint32_t(ours ? portal->IsOneWay() : ctx.Original<OneWayFn>(0x204f20)(portal.Get())));

            for (auto &extra : world.extras) extra->UnlinkAll();
            portal->DetachNodes();
            gWorld = nullptr;
        }
        Compare(ctx, "portal helpers", c, out[0], out[1]);
    }
}

// ---- the path builder and its smoothing passes (row WL-P1f2b) --------------------------------------------------------

namespace {

// The path filter the smoothing passes ask: a drawn clearance (the facing pull's fade per unit), a drawn pattern of
// restricted answers, and a snap of the angle to a drawn step (or none).
struct SmoothFilter final : cPathFilter {
    float clearance = 0.35f;
    uint32_t restrictEvery = 3;
    float snapStep = 0.0f;
    uint32_t calls = 0;
    void SetObject(const int16_t *objectId) override
    {
        gSide->log.insert(gSide->log.end(), {0xf3000000u, objectId ? uint32_t(uint16_t(*objectId)) : 0xffffffffu});
    }
    float Clearance() override
    {
        gSide->Note(0xf3000001u);
        return clearance;
    }
    bool IsRestricted() override
    {
        gSide->Note(0xf3000002u);
        return restrictEvery != 0 && calls++ % restrictEvery == 0;
    }
    float SnapAngle(float angle, int32_t mode) override
    {
        gSide->log.insert(gSide->log.end(), {0xf3000003u, Bits(angle), uint32_t(mode)});
        return snapStep > 0.0f ? std::round(angle / snapStep) * snapStep + float(mode) * 0.0625f : angle;
    }
};

void LogPoints(Side &s, const cPath &path)
{
    s.Note(0xa8000000u | uint32_t(path.mPoints.size()));
    for (const cPathPoint &point : path.mPoints) {
        const auto *words = reinterpret_cast<const uint32_t *>(&point);
        s.log.insert(s.log.end(), words, words + sizeof(cPathPoint) / 4);
    }
}

// A drawn planner (links between levels, portals with doorway edges, obstacles), searches through it with BuildPath
// run directly on the search's closed nodes afterwards, and every smoothing pass run directly on drawn paths.
void RunSmoothScript(Side &s, uint32_t seed, std::vector<uint32_t> &out)
{
    using BuildFn = void(__thiscall *)(cPathPlanner *, cSearchParams *, cPath *);
    using CutFn = void(__thiscall *)(cPathPlanner *, cSearchParams *, cPath *, bool, bool);
    using RelaxFn = void(__thiscall *)(cPathPlanner *, cSearchParams *, cPath *, float, bool);

    std::mt19937 d(seed);
    const auto below = [&](uint32_t n) { return uint32_t(d() % n); };
    std::mt19937 beside(seed ^ 0xc0e2u);
    SmoothFilter filter;
    filter.clearance = std::array<float, 6>{0.0f, 0.35f, 0.5f, 0.9f, 1.0f, 0.75f}[below(6)];
    filter.restrictEvery = below(4);
    filter.snapStep = below(2) ? 0.0f : 0.785398f;
    FakePortalFilter portalFilter;
    s.face = s.ours ? cPathPlanner::Create() : s.ctx.Original<FactoryFn>(kFactory)();
    cPathPlanner &planner = *s.Planner();
    static const float kCellSizes[] = {0.25f, 0.5f, 1.0f, 2.0f};
    const float width = 8.0f;
    const int32_t first = int32_t(below(2)), count = 1 + int32_t(below(3));
    const float cellSize = kCellSizes[below(4)];
    s.face->Init(0.0f, 0.0f, width, width, first, count, cellSize, 1.0f);
    const auto level = [&] { return first + int32_t(below(uint32_t(count))); };
    const auto coord = [&] { return static_cast<float>(1 + below(127)) / 16.0f; };
    const auto angle = [&] { return below(2) ? -999.0f : float(int32_t(below(16)) - 8) * 0.392699f; };

    struct Door {
        float x0, y0, x1, y1;
        int32_t level;
    };
    std::vector<Door> doors;
    for (uint32_t i = 0, n = below(4); i < n; ++i) {
        const cPortalSideWords w0{DrawSideWord(d), DrawSideWord(d)}, w1{DrawSideWord(d), DrawSideWord(d)};
        const int32_t a = level(), b = level();
        const float x0 = coord(), y0 = coord(), x1 = coord(), y1 = coord();
        s.Note(uint32_t(s.face->AddLink(0x100 + i, x0, y0, a, angle(), 0, &w0, x1, y1, b, angle(), 0, &w1,
                                        0.5f + float(below(3)) * 0.5f, below(5) == 0, below(2) == 0,
                                        below(3) ? nullptr : &PortalBlocked)));
        doors.push_back({x0, y0, x1, y1, a * 16 + b}); // a link: its two levels packed (a walk's ends stand on them)
    }
    const size_t links = doors.size();
    for (uint32_t i = 0, n = below(4); i < n; ++i) {
        const cPortalSideWords w0{DrawSideWord(d), DrawSideWord(d)}, w1{DrawSideWord(d), DrawSideWord(d)};
        float x0, y0, x1, y1;
        do {
            x0 = coord(), y0 = coord(), x1 = coord(), y1 = coord();
        } while ((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0) < 1.0f);
        const int32_t portalLevel = level();
        const uint32_t id = s.face->AddPortal(0x200 + i, x0, y0, &w0, x1, y1, &w1, 0.25f + float(below(4)) * 0.25f,
                                              below(6) == 0, below(3) ? nullptr : &PortalBlocked,
                                              below(4) ? nullptr : &PortalClosed, portalLevel);
        s.Note(id);
        const float reach = below(2) ? 1.0f : 0.375f, pad = below(2) ? 0.0625f : 0.5f;
        const float far0 = x0 + (x1 - x0) * reach, far1 = y0 + (y1 - y0) * reach;
        s.Note(uint32_t(s.face->AddPortalEdge(int32_t(id), (std::min)(x0, far0) - pad, (std::min)(y0, far1) - pad,
                                              (std::max)(x0, far0) + pad, (std::max)(y0, far1) + pad, portalLevel,
                                              1.0f, int32_t(below(4)))));
        doors.push_back({x0, y0, x1, y1, portalLevel});
    }
    std::vector<std::array<float, 4>> boxes; // the obstacles' bounds (for the corner cuts beside them below)
    for (uint32_t i = 0, n = below(7); i < n; ++i) {
        const float b[4] = {coord(), coord(), coord(), coord()};
        boxes.push_back({b[0], b[1], b[2], b[3]});
        s.Note(uint32_t(s.face->AddObstacle(1 + below(5), b[0], b[1], b[2], b[3], level(),
                                            below(3) ? 1000.0f : 1.0f + float(below(4)), int32_t(below(4)),
                                            below(3) ? 2u : 0x65u, nullptr, nullptr, below(2))));
    }
    s.face->Commit();

    const auto drawParams = [&](cSearchParams &p) -> cSearchParams * {
        p.mObjectId = below(4) ? &kObjectId : nullptr;
        p.mPlanner = &planner;
        p.mPathFilter = below(4) ? &filter : nullptr;
        p.mPortalFilter = below(3) ? &portalFilter : nullptr;
        p.mFlags = below(3) ? 0u : cSearchParams::kBlockedPortalsCost;
        return below(8) ? &p : nullptr;
    };
    // A drawn path: kinds (mostly plain, often a start first and a goal last), levels in range (now and then changing
    // from point to point), points coincident with, close to, in line with or far from the last, facings or none,
    // weights and costs.
    const auto drawPath = [&](cPath &path) {
        path.Clear();
        const uint32_t n = below(4) == 0 ? below(3) : 3 + below(12);
        const bool framed = below(4) != 0;
        int32_t pointLevel = level();
        for (uint32_t i = 0; i < n; ++i) {
            cPathPoint p;
            const cPathPoint *prev = path.mPoints.empty() ? nullptr : &path.mPoints.back();
            const cPathPoint *prev2 = path.mPoints.size() < 2 ? nullptr : &path.mPoints[path.mPoints.size() - 2];
            const auto clamp = [&](float v) { return (std::min)((std::max)(v, 0.0625f), width - 0.0625f); };
            switch (prev ? below(8) : 7) {
            case 0: p.x = prev->x, p.y = prev->y; break;
            case 1: p.x = clamp(prev->x + float(below(5)) * 0.015625f), p.y = clamp(prev->y + 0.03125f); break;
            case 2:
                if (prev2) {
                    p.x = clamp(prev->x * 2.0f - prev2->x), p.y = clamp(prev->y * 2.0f - prev2->y);
                    break;
                }
                [[fallthrough]];
            default: p.x = coord(), p.y = coord(); break;
            }
            if (below(6) == 0) pointLevel = level();
            p.mLevel = pointLevel;
            static const cPathPoint::eKind kKinds[] = {cPathPoint::kPortalEntry, cPathPoint::kPortalExit,
                                                       cPathPoint::kEdgeCrossing, cPathPoint::kEdgeMidpoint,
                                                       cPathPoint::kStart, cPathPoint::kGoal};
            p.mKind = below(3) ? cPathPoint::kNormal : kKinds[below(6)];
            if (framed && i == 0) p.mKind = cPathPoint::kStart;
            if (framed && i == n - 1 && n > 1) p.mKind = cPathPoint::kGoal;
            p.mAngle = angle();
            static const float kWeights[] = {0.0f, 0.2f, 0.5f, 1.0f, 1.3f, 0.0005f};
            p.mWeight = kWeights[below(6)];
            p.mCost = prev && below(6) ? prev->mCost + float(below(64)) * 0.125f : float(below(16));
            p.mUnidentified18[0] = p.mUnidentified18[2] = coord();
            p.mUnidentified18[1] = p.mUnidentified18[3] = coord();
            p.mForwardX = coord(), p.mForwardY = coord(), p.mBackwardX = coord(), p.mBackwardY = coord();
            p.mForwardWeight = kWeights[below(6)];
            p.mBackwardWeight = kWeights[below(6)];
            p.mSideWords = {DrawSideWord(d), DrawSideWord(d)};
            path.AddPoint(p);
        }
    };

    for (uint32_t step = 0, steps = 6 + below(10); step < steps; ++step) {
        const uint32_t op = below(8);
        s.Note(0x5f000000u | op);
        cSearchParams p;
        cPath path;
        switch (op) {
        case 0: { // a search, then the path built again directly from its closed nodes
            std::vector<RouteGoal> starts(1), goals(1);
            for (RouteGoal *g : {&starts[0], &goals[0]}) {
                g->x = coord();
                g->y = coord();
                g->level = level();
                g->angle = angle();
                g->startWeight = std::array<float, 4>{1.0f, 0.5f, 0.0f, 0.25f}[below(4)];
                g->linkEnd = 0;
            }
            if (!doors.empty() && below(4)) {
                // Through a doorway or across a link: from before one end to beyond the other.
                const size_t which = below(uint32_t(doors.size()));
                const Door &door = doors[which];
                const float from = -0.1f - float(below(5)) * 0.1f, to = 1.1f + float(below(5)) * 0.1f;
                const bool back = below(2) != 0;
                const float t0 = back ? to : from, t1 = back ? from : to;
                const auto inside = [&](float v) { return (std::min)((std::max)(v, 0.0625f), width - 0.0625f); };
                starts[0].x = inside(door.x0 + (door.x1 - door.x0) * t0);
                starts[0].y = inside(door.y0 + (door.y1 - door.y0) * t0);
                goals[0].x = inside(door.x0 + (door.x1 - door.x0) * t1);
                goals[0].y = inside(door.y0 + (door.y1 - door.y0) * t1);
                if (which < links) {
                    const int32_t a = door.level / 16, b = door.level % 16;
                    starts[0].level = back ? b : a;
                    goals[0].level = back ? a : b;
                } else {
                    starts[0].level = goals[0].level = door.level;
                }
            }
            if (!doors.empty() && below(3) == 0) {
                // An end on a door's point, or a hair off it along one axis: the path builder's same-place tests
                // (within 0.0001 of the next or previous portal node) both ways.
                const size_t which = below(uint32_t(doors.size()));
                const Door &door = doors[which];
                const bool farEnd = below(2) != 0;
                RouteGoal &g = below(2) ? starts[0] : goals[0];
                g.x = farEnd ? door.x1 : door.x0;
                g.y = farEnd ? door.y1 : door.y0;
                static const float kHair[] = {0.0f, 0.00005f, -0.00005f, 0.25f};
                (below(2) ? g.x : g.y) += kHair[below(4)];
                g.level = which < links ? (farEnd ? door.level % 16 : door.level / 16) : door.level;
            }
            if (below(4) == 0) {
                // The goal on its cell's centre, where the cell node before it can stand.
                goals[0].x = (std::floor(goals[0].x / cellSize) + 0.5f) * cellSize;
                goals[0].y = (std::floor(goals[0].y / cellSize) + 0.5f) * cellSize;
            }
            const float goal[3] = {goals[0].x, goals[0].y, float(goals[0].level)};
            const int16_t *const context = below(4) ? &kObjectId : nullptr;
            const uint32_t flags = below(2) ? cSearchParams::kBlockedPortalsCost : 0u;
            cIPath *found = nullptr;
            const bool ok = s.face->FindPath(context, below(4) ? &filter : nullptr, below(3) ? &portalFilter : nullptr,
                                             &starts, goal, &goals, &found, nullptr, nullptr, flags, nullptr);
            s.Note(0xf9000000u | uint32_t(ok));
            LogPath(s, found);
            if (!planner.mSearch) break;
            for (uint32_t again = 0, n = 1 + below(3); again < n; ++again) {
                cSearchParams q;
                cSearchParams *passed = drawParams(q);
                if (below(3) == 0) drawPath(path); // a path with points already there (cleared first)
                if (s.ours) Access::BuildPath(planner, passed, &path);
                else s.ctx.Original<BuildFn>(0x1fe2a0)(&planner, passed, &path);
                LogPoints(s, path);
            }
            break;
        }
        case 1:
            drawPath(path);
            if (s.ours) Access::SubdivideBlocked(planner, drawParams(p), &path);
            else s.ctx.Original<BuildFn>(0x1feff0)(&planner, drawParams(p), &path);
            LogPoints(s, path);
            break;
        case 2:
            drawPath(path);
            if (s.ours) Access::DropCheapDetours(planner, drawParams(p), &path);
            else s.ctx.Original<BuildFn>(0x1fd9e0)(&planner, drawParams(p), &path);
            LogPoints(s, path);
            break;
        case 3: {
            drawPath(path);
            if (!boxes.empty() && path.mPoints.size() >= 3 && beside() % 3 == 0) {
                // A bend whose shortcut passes a hair (0.025) outside an obstacle's cells: blocked or not by the
                // margin the cut tests take round the segment. (Drawn from its own generator: the rest stay as they
                // were.)
                const std::array<float, 4> &box = boxes[beside() % boxes.size()];
                const float left = std::floor((std::min)(box[0], box[2]) / cellSize) * cellSize;
                const float low = (std::min)(box[1], box[3]), high = (std::max)(box[1], box[3]);
                const float y = low + (high - low) * float(beside() % 5) * 0.25f;
                const size_t at = 1 + beside() % (path.mPoints.size() - 2);
                const int32_t bendLevel = first + int32_t(beside() % uint32_t(count));
                const float xs[3] = {left - 0.025f, left - 0.025f - float(beside() % 4) * 0.015625f, left - 0.025f};
                for (size_t k = 0; k < 3 && left >= 0.125f; ++k) { // (none that would leave the lot)
                    cPathPoint &q = path.mPoints[at - 1 + k];
                    q.x = xs[k];
                    q.y = y + (float(k) - 1.0f) * 0.046875f;
                    q.mLevel = bendLevel;
                    if (k == 1) q.mKind = cPathPoint::kNormal;
                }
            }
            cSearchParams *passed = drawParams(p);
            const bool cut = below(4) != 0, subdivide = below(2) != 0;
            if (s.ours) Access::CutCorners(planner, passed, &path, cut, subdivide);
            else s.ctx.Original<CutFn>(0x202a80)(&planner, passed, &path, cut, subdivide);
            LogPoints(s, path);
            break;
        }
        case 4:
        case 5: {
            drawPath(path);
            cSearchParams *passed = drawParams(p);
            static const float kFactors[] = {0.45f, 0.325f, 1.0f, 0.0f, 0.75f};
            const float factor = kFactors[below(5)];
            const bool checkBlocked = below(2) != 0;
            if (op == 4) {
                if (s.ours) Access::Relax(planner, passed, &path, factor, checkBlocked);
                else s.ctx.Original<RelaxFn>(0x1ffcc0)(&planner, passed, &path, factor, checkBlocked);
            } else {
                if (s.ours) Access::RelaxByFacing(planner, passed, &path, factor, checkBlocked);
                else s.ctx.Original<RelaxFn>(0x2001c0)(&planner, passed, &path, factor, checkBlocked);
            }
            LogPoints(s, path);
            break;
        }
        default: // 6, 7: BendToFacings, the pass with the most branches
            drawPath(path);
            if (path.mPoints.size() >= 3 && beside() % 3 == 0) {
                // A start facing straight up or down the line x = 4 with plain points behind it on that line: the
                // facing's pull leaves their x as it was (cos(pi/2) * along vanishes against 4) and moves only their
                // y. (Its own generator, as above.)
                const bool up = beside() % 2 != 0;
                const float y0 = 2.0f + float(beside() % 4);
                cPathPoint &start = path.mPoints[0];
                start.x = 4.0f;
                start.y = y0;
                start.mKind = cPathPoint::kStart;
                start.mAngle = float(up ? 4 : -4) * 0.392699f;
                start.mWeight = 1.0f;
                for (size_t k = 1; k < path.mPoints.size() - 1 && k <= 3; ++k) {
                    cPathPoint &q = path.mPoints[k];
                    q.x = 4.0f;
                    q.y = y0 + (up ? -0.25f : 0.25f) * float(k);
                    q.mLevel = start.mLevel;
                    q.mKind = cPathPoint::kNormal;
                }
            }
            if (s.ours) Access::BendToFacings(planner, drawParams(p), &path);
            else s.ctx.Original<BuildFn>(0x200c70)(&planner, drawParams(p), &path);
            LogPoints(s, path);
            break;
        }
    }
    out.insert(out.end(), s.log.begin(), s.log.end());
    while (planner.mRefCount > 1) s.face->Release();
    out.push_back(s.face->Release());
}

} // namespace

// BuildPath 0x1fe2a0 (with cAStarPortalNode::PortalAngle 0x20cc70, the start node's folded angle and weight getters
// 0x20c680 and 0x1547a0, cPath::AddPoint 0x2048e0, cPath::Clear 0x204950 and the point constructor 0x1fc9e0) run
// directly on the closed nodes of drawn searches (through doorways, across links between levels, round obstacles;
// starts with and without a facing and weight), and its passes SubdivideBlocked 0x1feff0, DropCheapDetours 0x1fd9e0,
// CutCorners 0x202a80, Relax 0x1ffcc0, RelaxByFacing 0x2001c0 and BendToFacings 0x200c70 run directly on drawn paths
// (empty, one point, coincident, close, in line and far points, kinds, levels changing, facings or none, weights;
// with or without parameters and a path filter of drawn clearance, restriction and snapping). Compared: every point's
// words, the filter's calls, the searches' paths and the frees at the end. Narrowings (docs/verification.md): a drawn
// path's points lie on the planner's levels (each pass looks up the point's tree, and the image dereferences
// TreeForLevel's null for a level outside them), inside the lot and finite, as the paths BuildPath makes always are;
// the passes run on drawn paths whose kinds and costs no search would give too (a start mid-path, costs that fall).
DIFF_TEST(PathPlanner_BuildPath, 0x1fe2a0)
{
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    PoolScope pool;
    RandomScope random;
    ClockScope clock(ctx);
    shape::StandIn comStand{0x1ae18d, &::GZCOM, &StandGZCOM};
    const uint16_t savedGeneration = cAStarSearch::Generation();
    std::mt19937 rng(0x1fe2a0);
    for (int c = 0; c < 300; ++c) {
        const uint32_t seed = rng();
        std::vector<uint32_t> out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            pool.Reset();
            gNow = 1000;
            cAStarSearch::Generation() = uint16_t(0x100 + seed % 32);
            Side s(side == 1, ctx);
            gSide = &s;
            RunSmoothScript(s, seed, out[side]);
            const auto state = pool.State();
            out[side].insert(out[side].end(), state.begin(), state.end());
            gSide = nullptr;
        }
        Compare(ctx, "build path", c, out[0], out[1]);
    }
    cAStarSearch::Generation() = savedGeneration;
}
