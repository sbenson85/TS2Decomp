// nTSSG::cWallGeometryNode's piece builders (lane 261212a, WL-W1d) against the original: TopHeight 0x33fcd0,
// cWallPiece::BuildFrame 0x33a850 and BuildOutline 0x33bbc0, the slot-3 geometry builders cWallSide::BuildGeometry
// 0x33d660 and cWallTop::BuildGeometry 0x33db50, and the whole builds cWallSegmentPiece::Build 0x339d90 (a side or a
// top) and cWallVertexPiece::Build 0x339e80. Each side runs pure (the original's builders call the original's
// helpers, ours ours) against the same fakes; the results (the piece's vertices, records, indices, flag and light-map
// words, or the frame / outline written over a common fill) and the calls made are compared.
//
// The world: a random wall graph of unit and diagonal walls on a 3 x 3 grid at two levels (each section two typed fake
// edges, a typed fake vertex at each end with its edges in counter-clockwise order: OnextC the next, RotOnextRotC the
// previous; positions sometimes one ulp off the grid), the graph's FindVertex / FindWall answering from it (FindWall
// either way round). The ground (worldheights::GroundHeightAt 0x7e4680, worldmath::WithGroundHeight 0x7dddc0) is stood
// in on both sides with a drawn height per grid point; the light map's GetWallUV (system slot 48, manager slot 20) and
// the roof layer's CeilingHeightAt (world DB slot 36, roof slot 22) answer drawn values. Every call is logged.
//
// Narrowings (as the game's callers keep them):
// - segments only of walls in the graph (BuildFrame reads FindWall's answer unchecked: `call [eax+0x30]` then
//   `call [edx+8]` on it at 0x33a894), and never of zero length (the wall manager adds none);
// - TopHeight kind 2 only with the world's roof layer present (the layer is read unchecked, 0x33fd58);
// - a piece built fresh (AddSide, AddTop and AddVertexPiece build only pieces they have just made); BuildGeometry
//   direct appends to a piece that may already hold contents (both sides push_back).
#include "difftest.h"
#include "code_patch.h"
#include "worldfx.h"

#include "game/game.h"
#include "sg/cWallGeometryNode.h"
#include "world/WorldHeights.h"
#include "world/WorldTileMath.h"
#include "world/cWallEdge.h"
#include "world/cWallSection.h"
#include "world/cWallVertex.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <random>
#include <vector>

namespace {

using worldfx::Fake;
using worldfx::gLog;
using Node = nTSSG::cWallGeometryNode;
using Piece = Node::cWallPiece;
using Frame = Piece::Frame;
using Outline = Piece::Outline;
using nTSSG::WallPieceRecord;
using nTSSG::WallVertex;
using nTSWorld::cIWallEdge;
using nTSWorld::cIWallSection;
using nTSWorld::cIWallVertex;
using nTSWorld::LayerVertex;
using nTSWorld::WorldPoint;
using worldstructure::WallSegment;

constexpr uint32_t kSystemCell = 0x10cc458; // the scene-graph system (GetCachedStateService's cell)
constexpr uint32_t kSideTable = 0xdb94f8, kTopTable = 0xdb950c, kVertexPieceTable = 0xdb94e8;
constexpr uint32_t kEdgeTag = 0xed6e0000, kVertexTag = 0x7e470000, kSectionTag = 0x5ec70000;
constexpr uint32_t kGroundTag = 0x7e4680, kWithGroundTag = 0x7dddc0;

uint32_t gSalt = 0; // the drawn world's heights and light map, set alike on each side
uint32_t Mix(uint32_t a, uint32_t b) { return (a * 2654435761u) ^ (b * 40503u + (a >> 7)); }
uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }
uint32_t Word(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }
void Note(uint32_t tag, uint32_t id, uint32_t slot) { gLog.insert(gLog.end(), {tag | id, slot}); }

// ---- the graph: typed fakes for its sections, edges and vertices ----
struct FakeVertex;
struct Section;

#define NO_CALL(sig) \
    sig override { std::abort(); }

struct Edge final : cIWallEdge {
    uint32_t id = 0;
    Edge *sym = nullptr, *onext = this, *oprev = this;
    FakeVertex *origin = nullptr;
    Section *owner = nullptr;

    NO_CALL(cIWallSection *SetOwner(cIWallSection *))
    NO_CALL(int32_t SetIndex(int32_t))
    NO_CALL(cIWallVertex *SetVertex(cIWallVertex *))
    NO_CALL(cIWallVertex *SetDestVertex(cIWallVertex *))
    NO_CALL(cIWallEdge *SetOnext(cIWallEdge *))
    NO_CALL(void SetFlag(uint32_t))
    NO_CALL(cIWallEdge *Rot())
    NO_CALL(cIWallEdge *RotC() const)
    NO_CALL(cIWallEdge *InvRot())
    NO_CALL(cIWallEdge *InvRotC() const)
    NO_CALL(cIWallEdge *Sym())
    cIWallEdge *SymC() const override { return Noted(11, sym); }
    NO_CALL(cIWallEdge *Onext())
    cIWallEdge *OnextC() const override { return Noted(13, onext); }
    NO_CALL(cIWallEdge *RotOnextRot())
    cIWallEdge *RotOnextRotC() const override { return Noted(15, oprev); }
    NO_CALL(cIWallEdge *SymOnextSym())
    NO_CALL(cIWallEdge *SymOnextSymC() const)
    NO_CALL(cIWallEdge *InvRotOnextInvRot())
    NO_CALL(cIWallEdge *InvRotOnextInvRotC() const)
    NO_CALL(cIWallEdge *InvRotOnextRot())
    NO_CALL(cIWallEdge *InvRotOnextRotC() const)
    NO_CALL(cIWallEdge *OnextSym())
    NO_CALL(cIWallEdge *OnextSymC() const)
    NO_CALL(cIWallEdge *RotOnextInvRot())
    NO_CALL(cIWallEdge *RotOnextInvRotC() const)
    NO_CALL(cIWallEdge *SymOnext())
    NO_CALL(cIWallEdge *SymOnextC() const)
    cIWallSection *Owner() override;
    NO_CALL(int32_t Index())
    NO_CALL(float Angle())
    NO_CALL(float ReverseAngle())
    NO_CALL(int32_t AngleDegrees())
    NO_CALL(int32_t ReverseAngleDegrees())
    NO_CALL(uint8_t Flag())
    cIWallVertex *Vertex() override;
    cIWallVertex *DestVertex() override;

    cIWallEdge *Noted(uint32_t slot, Edge *answer) const
    {
        Note(kEdgeTag, id, slot);
        return answer;
    }
};

struct FakeVertex final : cIWallVertex {
    uint32_t id = 0;
    float pos[3] = {};
    std::vector<Edge *> edges; // leaving it, counter-clockwise
    Edge *first = nullptr;

    NO_CALL(int32_t SetId(int32_t))
    NO_CALL(uint32_t SetPosition(const void *))
    NO_CALL(void AddEdge(cIWallEdge *))
    NO_CALL(void RemoveEdge(cIWallEdge *))
    NO_CALL(int32_t Id())
    float *Position() override
    {
        Note(kVertexTag, id, 5);
        return pos;
    }
    int32_t EdgeCount() override
    {
        Note(kVertexTag, id, 6);
        return int32_t(edges.size());
    }
    cIWallEdge *FirstEdge() override
    {
        Note(kVertexTag, id, 7);
        return first;
    }
    NO_CALL(cIWallEdge *EdgeForAngle(float))
};

struct Section final : cIWallSection {
    uint32_t id = 0;
    Edge *edge0 = nullptr;
    int a = 0, b = 0; // its ends' vertex indices

    NO_CALL(void SetId(int32_t))
    NO_CALL(cIWallEdge *EdgeAt(uint32_t))
    cIWallEdge *EdgeAtC(uint32_t index) override
    {
        Note(kSectionTag, id, 2);
        gLog.push_back(index);
        if (index != 0) std::abort(); // the builders ask edge 0 only
        return edge0;
    }
    NO_CALL(int32_t Id())
};
#undef NO_CALL

cIWallSection *Edge::Owner()
{
    Note(kEdgeTag, id, 28);
    return owner;
}
cIWallVertex *Edge::Vertex()
{
    Note(kEdgeTag, id, 35);
    return origin;
}
cIWallVertex *Edge::DestVertex()
{
    Note(kEdgeTag, id, 36);
    return sym->origin;
}

// The grid's points: x, y in 0..2 at levels 0 and 1.
constexpr int kPoints = 18;
int PointX(int p) { return p % 3; }
int PointY(int p) { return (p / 3) % 3; }
int PointLevel(int p) { return p / 9; }

struct World {
    FakeVertex vertices[kPoints];
    std::deque<Edge> edges;
    std::deque<Section> sections;
    std::vector<WallSegment> walls; // each section's segment, as it runs (edge 0's way)

    void Build(std::mt19937 &rng)
    {
        for (int p = 0; p < kPoints; ++p) {
            FakeVertex &v = vertices[p];
            v.id = uint32_t(p);
            v.pos[0] = float(PointX(p));
            v.pos[1] = float(PointY(p));
            v.pos[2] = std::bit_cast<float>(PointLevel(p));
            // Now and then a vertex a ulp off its grid point (FindVertex and BuildFrame compare nearly).
            if (rng() % 8 == 0) {
                const unsigned k = rng() % 2;
                v.pos[k] = std::nextafter(v.pos[k], rng() % 2 ? 9.0f : -9.0f);
            }
        }
        const unsigned density = 3 + rng() % 6;
        for (int p = 0; p < kPoints; ++p) {
            static constexpr int kSteps[4][2] = {{1, 0}, {0, 1}, {1, 1}, {-1, 1}};
            for (const auto &step : kSteps) {
                const int x = PointX(p) + step[0], y = PointY(p) + step[1];
                if (x < 0 || x > 2 || y < 0 || y > 2 || rng() % 10 >= density) continue;
                const int q = PointLevel(p) * 9 + y * 3 + x;
                const bool flip = rng() % 2 != 0;
                AddWall(flip ? q : p, flip ? p : q, rng);
            }
        }
        for (FakeVertex &v : vertices) {
            std::sort(v.edges.begin(), v.edges.end(), [](const Edge *l, const Edge *r) { return Angle(l) < Angle(r); });
            const size_t n = v.edges.size();
            for (size_t i = 0; i < n; ++i) {
                v.edges[i]->onext = v.edges[(i + 1) % n];
                v.edges[i]->oprev = v.edges[(i + n - 1) % n];
            }
            v.first = n ? v.edges[rng() % n] : nullptr;
        }
    }

    void AddWall(int a, int b, std::mt19937 &)
    {
        if (a == b) return;
        Edge &e0 = edges.emplace_back();
        Edge &e2 = edges.emplace_back();
        Section &s = sections.emplace_back();
        s.id = uint32_t(sections.size() - 1);
        e0.id = s.id * 4;
        e2.id = s.id * 4 + 2;
        e0.sym = &e2;
        e2.sym = &e0;
        e0.origin = &vertices[a];
        e2.origin = &vertices[b];
        e0.owner = e2.owner = &s;
        s.edge0 = &e0;
        s.a = a;
        s.b = b;
        vertices[a].edges.push_back(&e0);
        vertices[b].edges.push_back(&e2);
        walls.push_back({Grid(a), Grid(b)});
    }

    static double Angle(const Edge *e)
    {
        const float *const from = e->origin->pos;
        const float *const to = e->sym->origin->pos;
        return std::atan2(double(to[1] - from[1]), double(to[0] - from[0]));
    }
    static LayerVertex Grid(int p) { return {float(PointX(p)), float(PointY(p)), PointLevel(p)}; }

    static int PointAt(const float *at) // x, y, level bits; -1 off the grid
    {
        const float x = std::round(at[0]), y = std::round(at[1]);
        const int32_t level = std::bit_cast<int32_t>(at[2]);
        if (std::fabs(at[0] - x) > 1e-3f || std::fabs(at[1] - y) > 1e-3f) return -1;
        if (x < 0 || x > 2 || y < 0 || y > 2 || level < 0 || level > 1) return -1;
        return level * 9 + int(y) * 3 + int(x);
    }
    FakeVertex *FindVertex(const float *at)
    {
        const int p = PointAt(at);
        return p < 0 ? nullptr : &vertices[p];
    }
    Section *FindWall(const float *segment)
    {
        const int a = PointAt(segment), b = PointAt(segment + 3);
        if (a < 0 || b < 0) return nullptr;
        for (Section &s : sections)
            if ((s.a == a && s.b == b) || (s.a == b && s.b == a)) return &s;
        return nullptr;
    }
};

World *gWorld = nullptr;
Fake gGraph, gSystem, gLightMaps, gRoof;

// The fake's log holds a call's argument words; those that point into a side's stack frame are blanked (what they
// point at is logged instead), a bool argument cut to its byte.
void Scrub(unsigned count, unsigned pointers, unsigned bools = 0)
{
    if (!worldfx::gLogging) return;
    uint32_t *const args = gLog.data() + gLog.size() - count;
    for (unsigned i = 0; i < count; ++i) {
        if (pointers >> i & 1) args[i] = 0;
        if (bools >> i & 1) args[i] &= 0xff;
    }
}

uint32_t FindVertexSlot(Fake *, const uint32_t *args)
{
    Scrub(1, 1);
    const float *const at = reinterpret_cast<const float *>(uintptr_t(args[0]));
    gLog.insert(gLog.end(), {Bits(at[0]), Bits(at[1]), Bits(at[2])});
    return Word(gWorld->FindVertex(at));
}
uint32_t FindWallSlot(Fake *, const uint32_t *args)
{
    Scrub(1, 1);
    const float *const at = reinterpret_cast<const float *>(uintptr_t(args[0]));
    for (int i = 0; i < 6; ++i) gLog.push_back(Bits(at[i]));
    Section *const s = gWorld->FindWall(at);
    return Word(s ? static_cast<cIWallSection *>(s) : nullptr);
}

// The ground: a drawn height per grid point and level (x, y read rounded, the level from its word).
float GroundAt(float x, float y, int32_t level)
{
    const uint32_t h = Mix(Mix(gSalt, Bits(std::round(x * 2.0f))), Mix(Bits(std::round(y * 2.0f)), uint32_t(level)));
    return float(level) * 3.0f + float(int(h % 33) - 16) / 32.0f;
}
double __cdecl StandGround(const WorldPoint *point)
{
    gLog.insert(gLog.end(), {kGroundTag, Bits(point->x), Bits(point->y), uint32_t(point->level)});
    return double(GroundAt(point->x, point->y, point->level)) + 1.0 / 1024.0;
}
float *__cdecl StandWithGround(float *out, const float *in)
{
    gLog.insert(gLog.end(), {kWithGroundTag, Bits(in[0]), Bits(in[1]), Bits(in[2])});
    out[0] = in[0];
    out[1] = in[1];
    out[2] = GroundAt(in[0], in[1], std::bit_cast<int32_t>(in[2]));
    return out;
}

// The light map's wall coordinates: drawn from the key.
uint32_t GetWallUVSlot(Fake *, const uint32_t *args)
{
    Scrub(4, 0xf);
    const uint32_t *const key = reinterpret_cast<const uint32_t *>(uintptr_t(args[0]));
    for (int i = 0; i < 6; ++i) gLog.push_back(key[i]);
    uint32_t h = gSalt;
    for (int i = 0; i < 6; ++i) h = Mix(h, key[i]);
    float *const uv0 = reinterpret_cast<float *>(uintptr_t(args[1]));
    float *const uv1 = reinterpret_cast<float *>(uintptr_t(args[2]));
    uv0[0] = float(h % 64) / 128.0f;
    uv0[1] = float((h >> 6) % 64) / 128.0f;
    uv1[0] = uv0[0] + float((h >> 12) % 64) / 128.0f;
    uv1[1] = uv0[1] + float((h >> 18) % 64) / 256.0f;
    return 1;
}

// The roof layer's ceiling: around a level up, sometimes under the ground.
float CeilingSlot(Fake *, const uint32_t *args)
{
    Scrub(2, 1, 2);
    const WorldPoint *const p = reinterpret_cast<const WorldPoint *>(uintptr_t(args[0]));
    gLog.insert(gLog.end(), {Bits(p->x), Bits(p->y), uint32_t(p->level), args[1] & 0xff});
    const uint32_t h = Mix(Mix(gSalt ^ 0x5151u, Bits(p->x)), Mix(Bits(p->y), uint32_t(p->level)));
    return float(p->level) * 3.0f + 2.5f + float(int(h % 65) - 48) / 8.0f;
}

struct Fixture {
    shape::StandIn ground{0x7e4680u, &worldheights::GroundHeightAt, &StandGround};
    shape::StandIn withGround{0x7dddc0u, &worldmath::WithGroundHeight, &StandWithGround};
    worldfx::Scope cells;

    Fixture()
    {
        gGraph.Reset(40);
        gGraph.Set(10, 1, 0, &FindVertexSlot);
        gGraph.Set(12, 1, 0, &FindWallSlot);
        gSystem.Reset(41);
        gSystem.Set(48, 0, Word(&gLightMaps));
        gLightMaps.Reset(42);
        gLightMaps.Set(20, 4, 0, &GetWallUVSlot);
        worldfx::gWorldDb.Reset(43);
        worldfx::gWorldDb.Set(36, 0, Word(&gRoof));
        gRoof.Reset(44);
        gRoof.Set(1, 0, 2);
        gRoof.Set(2, 0, 1);
        gRoof.SetFloatFn(22, 2, &CeilingSlot);
        cells.Set(kSystemCell, &gSystem);
        cells.Set(worldfx::kWorldDbCell, &worldfx::gWorldDb);
        worldfx::gLogging = true;
    }
};

nTSWorld::cWallGraph *Graph() { return reinterpret_cast<nTSWorld::cWallGraph *>(&gGraph); }

// A piece of our class with the original's table on the original's side (its virtual BuildGeometry the original's),
// on the graph without a count (the graph fake is not counted); Drop restores ours and deletes it.
template <class P> P *MakePiece(bool original, uint32_t gameTable)
{
    P *const piece = new P();
    if (original) {
        void *const table = GameAddress<void>(gameTable);
        std::memcpy(static_cast<void *>(piece), &table, sizeof(table));
    }
    piece->mGraph.mPtr = Graph();
    return piece;
}
template <class P> void Drop(P *piece)
{
    static const P kOurs{};
    std::memcpy(static_cast<void *>(piece), static_cast<const void *>(&kOurs), sizeof(void *));
    piece->mGraph.mPtr = nullptr;
    delete piece;
}

// The piece's contents as words: its vertices, records, indices and the words around them.
std::vector<uint32_t> Contents(const Piece *p)
{
    std::vector<uint32_t> words{p->mFlag, uint32_t(p->mId), uint32_t(p->mValue), uint32_t(p->mVertices.size()),
                                uint32_t(p->mRecords.size()), uint32_t(p->mIndices.size())};
    auto add = [&](const void *data, size_t bytes) {
        const size_t at = words.size();
        words.resize(at + bytes / 4);
        if (bytes) std::memcpy(&words[at], data, bytes);
    };
    add(p->mVertices.data(), p->mVertices.size() * sizeof(WallVertex));
    add(p->mRecords.data(), p->mRecords.size() * sizeof(WallPieceRecord));
    for (uint16_t i : p->mIndices) words.push_back(i);
    return words;
}
std::vector<uint32_t> SegmentContents(const Node::cWallSegmentPiece *p)
{
    std::vector<uint32_t> words = Contents(p);
    words.insert(words.end(), {Bits(p->mLightMapV), Bits(p->mLightMapVSpan)});
    return words;
}

// The parameters the node hands its builders (SetPieceParamA..D, the flag), as the game sets them.
struct Params {
    int32_t flag;
    bool fullHeight;
    float thickness, lift, lowHeight;
    int32_t heightKind;
};
int32_t DrawKind(std::mt19937 &rng)
{
    static constexpr int32_t kKinds[] = {0, 1, 2, 4, 5};
    if (rng() % 16 == 0) return int32_t(rng() % 8) - 1; // a kind the node never uses (TopHeight's default)
    return kKinds[rng() % 5];
}
Params DrawParams(std::mt19937 &rng)
{
    Params p;
    p.flag = rng() % 4 == 0 ? int32_t(rng()) : int32_t(rng() % 2);
    p.fullHeight = rng() % 4 != 0;
    p.thickness = float(1 + rng() % 8) / 32.0f;
    p.lift = rng() % 3 ? 0.0f : float(int(rng() % 9) - 4) / 64.0f;
    p.lowHeight = float(1 + rng() % 16) / 8.0f;
    p.heightKind = DrawKind(rng);
    return p;
}

// A segment of a wall in the graph, either way round.
WallSegment DrawWall(const World &world, std::mt19937 &rng)
{
    WallSegment s = world.walls[rng() % world.walls.size()];
    if (rng() % 2) std::swap(s.from, s.to);
    return s;
}
// The wall the build leaves out: none, a wall of the graph (either way round) or a segment of none.
const WallSegment *DrawIgnored(const World &world, std::mt19937 &rng, WallSegment &storage)
{
    switch (rng() % 4) {
    case 0: return nullptr;
    case 1: storage = {{9.0f, 9.0f, 0}, {8.0f, 9.0f, 0}}; return &storage;
    default: storage = DrawWall(world, rng); return &storage;
    }
}

// One case's world, drawn alike for each side.
struct Case {
    World world;
    explicit Case(std::mt19937 &rng)
    {
        world.Build(rng);
        gWorld = &world;
    }
    ~Case() { gWorld = nullptr; }
};

// The first word two runs' words differ at, with the words around it.
void ReportDiff(difftest::Context &ctx, const char *what, const std::vector<uint32_t> &a, const std::vector<uint32_t> &b)
{
    size_t at = 0;
    while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
    if (at == a.size() && at == b.size()) return;
    auto word = [](const std::vector<uint32_t> &v, size_t i) { return i < v.size() ? v[i] : 0xdeadbeefu; };
    const size_t from = at >= 3 ? at - 3 : 0;
    ctx.Fail(" %s @%zu: %08x %08x %08x [%08x] %08x", what, at, word(a, from), word(a, from + 1), word(a, from + 2),
             word(a, at), word(a, at + 1));
    ctx.Fail(" %s @%zu: %08x %08x %08x [%08x] %08x", what, at, word(b, from), word(b, from + 1), word(b, from + 2),
             word(b, at), word(b, at + 1));
}

} // namespace

DIFF_TEST(SG_Wall_TopHeight, 0x33fcd0)
{
    Fixture fixture;
    using Fn = float(__cdecl *)(const WorldPoint *, int32_t);
    const Fn original = ctx.Original<Fn>(0x33fcd0);
    std::mt19937 rng(0x33fcd0);
    for (int i = 0; i < 4000; ++i) {
        gSalt = rng();
        const WorldPoint point{float(rng() % 5) * 0.5f, float(rng() % 5) * 0.5f, int32_t(rng() % 3)};
        const int32_t kind = rng() % 8 == 0 ? int32_t(rng()) : DrawKind(rng);
        gLog.clear();
        const uint32_t a = Bits(original(&point, kind));
        const std::vector<uint32_t> la = gLog;
        gLog.clear();
        const uint32_t b = Bits(Piece::TopHeight(&point, kind));
        ++ctx.cases;
        if (a != b || la != gLog)
            ctx.Fail("TopHeight case %d kind %d: %08x / %08x, log %zu / %zu words", i, kind, a, b, la.size(), gLog.size());
    }
}

DIFF_TEST(SG_Wall_BuildFrame, 0x33a850)
{
    Fixture fixture;
    using Fn = void(__fastcall *)(Piece *, void *, const WallSegment *, const WallSegment *, Frame *);
    const Fn original = ctx.Original<Fn>(0x33a850);
    std::mt19937 rng(0x33a850);
    for (int i = 0; i < 3000; ++i) {
        gSalt = rng();
        Case c(rng);
        if (c.world.walls.empty()) continue;
        const WallSegment segment = DrawWall(c.world, rng);
        WallSegment ignoredStorage;
        const WallSegment *const ignored = DrawIgnored(c.world, rng, ignoredStorage);
        const Params params = DrawParams(rng);
        const uint8_t fill = uint8_t(rng());
        Frame frames[2];
        std::vector<uint32_t> logs[2];
        for (int side = 0; side < 2; ++side) {
            std::memset(static_cast<void *>(&frames[side]), fill, sizeof(Frame));
            frames[side].thickness = params.thickness;
            frames[side].heightKind = params.heightKind;
            Node::cWallSide *const piece = MakePiece<Node::cWallSide>(side == 0, kSideTable);
            gLog.clear();
            if (side == 0) original(piece, nullptr, &segment, ignored, &frames[0]);
            else piece->BuildFrame(&segment, ignored, &frames[1]);
            logs[side] = gLog;
            Drop(piece);
        }
        ++ctx.cases;
        if (std::memcmp(&frames[0], &frames[1], sizeof(Frame)) != 0 || logs[0] != logs[1]) {
            size_t at = 0;
            while (at < sizeof(Frame) && reinterpret_cast<uint8_t *>(&frames[0])[at] == reinterpret_cast<uint8_t *>(&frames[1])[at]) ++at;
            ctx.Fail("BuildFrame case %d: frame byte +0x%zx, log %zu / %zu words", i, at, logs[0].size(), logs[1].size());
            ReportDiff(ctx, "log", logs[0], logs[1]);
        }
    }
}

DIFF_TEST(SG_Wall_BuildOutline, 0x33bbc0)
{
    Fixture fixture;
    using Fn = void(__fastcall *)(Piece *, void *, const WallSegment *, const Frame *, int32_t, Outline *);
    const Fn original = ctx.Original<Fn>(0x33bbc0);
    std::mt19937 rng(0x33bbc0);
    for (int i = 0; i < 3000; ++i) {
        gSalt = rng();
        Case c(rng);
        if (c.world.walls.empty()) continue;
        const WallSegment segment = DrawWall(c.world, rng);
        const Params params = DrawParams(rng);
        // The frame as BuildFrame leaves it (ours), its parameters drawn.
        Frame frame;
        std::memset(static_cast<void *>(&frame), 0, sizeof frame);
        frame.fullHeight = params.fullHeight;
        frame.thickness = params.thickness;
        frame.lift = params.lift;
        frame.lowHeight = params.lowHeight;
        frame.heightKind = params.heightKind;
        {
            Node::cWallSide *const piece = MakePiece<Node::cWallSide>(false, kSideTable);
            WallSegment ignoredStorage;
            piece->BuildFrame(&segment, DrawIgnored(c.world, rng, ignoredStorage), &frame);
            Drop(piece);
        }
        // The kind argument is the frame's in the game (both callers); now and then another, to tell them apart.
        const int32_t kind = rng() % 4 == 0 ? DrawKind(rng) : params.heightKind;
        const uint8_t flag = uint8_t(params.flag);
        const uint8_t fill = uint8_t(rng());
        Outline outlines[2];
        std::vector<uint32_t> logs[2];
        for (int side = 0; side < 2; ++side) {
            std::memset(static_cast<void *>(&outlines[side]), fill, sizeof(Outline));
            Node::cWallSide *const piece = MakePiece<Node::cWallSide>(side == 0, kSideTable);
            piece->mFlag = flag;
            gLog.clear();
            if (side == 0) original(piece, nullptr, &segment, &frame, kind, &outlines[0]);
            else piece->BuildOutline(&segment, &frame, kind, &outlines[1]);
            logs[side] = gLog;
            Drop(piece);
        }
        ++ctx.cases;
        if (std::memcmp(&outlines[0], &outlines[1], sizeof(Outline)) != 0 || logs[0] != logs[1]) {
            size_t at = 0;
            while (at < sizeof(Outline) && reinterpret_cast<uint8_t *>(&outlines[0])[at] == reinterpret_cast<uint8_t *>(&outlines[1])[at]) ++at;
            ctx.Fail("BuildOutline case %d kind %d/%d flag %u: outline byte +0x%zx, log %zu / %zu", i, params.heightKind, kind,
                     flag, at, logs[0].size(), logs[1].size());
            ReportDiff(ctx, "log", logs[0], logs[1]);
        }
    }
}

// Slot 3 of the side and the top (0x33d660, 0x33db50) on a drawn frame and outline, appended to a piece that may hold
// contents already.
DIFF_TEST(SG_Wall_PieceGeometry, 0x33d660)
{
    using Fn = void(__fastcall *)(Node::cWallSegmentPiece *, void *, Frame *, Outline *);
    const Fn originals[2] = {ctx.Original<Fn>(0x33d660), ctx.Original<Fn>(0x33db50)};
    std::mt19937 rng(0x33d660);
    for (int i = 0; i < 3000; ++i) {
        const bool top = rng() % 2 != 0;
        Frame frame;
        Outline outline;
        uint32_t *const fw = reinterpret_cast<uint32_t *>(&frame);
        uint32_t *const ow = reinterpret_cast<uint32_t *>(&outline);
        auto drawn = [&] { return Bits(float(int(rng() % 257) - 128) / 16.0f); };
        for (size_t k = 0; k < sizeof(Frame) / 4; ++k) fw[k] = drawn();
        for (size_t k = 0; k < sizeof(Outline) / 4; ++k) ow[k] = drawn();
        for (auto &a : outline.anchors) a = {float(rng() % 3), float(rng() % 3), int32_t(rng() % 2)};
        frame.capFrom = rng() % 2 != 0;
        if (rng() % 8 == 0) std::fill_n(frame.along, 3, 0.0f); // a cap facing no way
        const size_t preset = rng() % 4 == 0 ? 1 + rng() % 3 : 0;
        std::vector<uint32_t> results[2];
        for (int side = 0; side < 2; ++side) {
            Node::cWallSegmentPiece *const piece =
                top ? static_cast<Node::cWallSegmentPiece *>(MakePiece<Node::cWallTop>(side == 0, kTopTable))
                    : MakePiece<Node::cWallSide>(side == 0, kSideTable);
            std::mt19937 filler{uint32_t(i)};
            for (size_t k = 0; k < preset; ++k) {
                piece->mVertices.push_back({{float(filler() % 7)}, {}, {}, {}, {}});
                piece->mRecords.push_back({{float(filler() % 5), 0.0f, 1}, 2u, 3.0f, 4u, 5u});
                piece->mIndices.push_back(uint16_t(filler() % 9));
            }
            piece->mLightMapV = 7.0f;
            piece->mLightMapVSpan = -7.0f;
            if (side == 0) originals[top](piece, nullptr, &frame, &outline);
            else piece->BuildGeometry(&frame, &outline);
            results[side] = SegmentContents(piece);
            if (top) Drop(static_cast<Node::cWallTop *>(piece));
            else Drop(static_cast<Node::cWallSide *>(piece));
        }
        ++ctx.cases;
        if (results[0] != results[1]) {
            ctx.Fail("%s case %d cap %d: contents %zu / %zu words", top ? "top" : "side", i, frame.capFrom,
                     results[0].size(), results[1].size());
            ReportDiff(ctx, "contents", results[0], results[1]);
        }
    }
}

DIFF_TEST(SG_Wall_SegmentBuild, 0x339d90)
{
    Fixture fixture;
    using Fn = void(__fastcall *)(Node::cWallSegmentPiece *, void *, const WallSegment *, int32_t, bool, float, float,
                                  float, int32_t);
    const Fn original = ctx.Original<Fn>(0x339d90);
    std::mt19937 rng(0x339d90);
    for (int i = 0; i < 3000; ++i) {
        gSalt = rng();
        Case c(rng);
        if (c.world.walls.empty()) continue;
        const bool top = rng() % 2 != 0;
        const WallSegment segment = DrawWall(c.world, rng);
        WallSegment ignoredStorage;
        const WallSegment *const ignored = DrawIgnored(c.world, rng, ignoredStorage);
        const Params p = DrawParams(rng);
        std::vector<uint32_t> results[2], logs[2];
        for (int side = 0; side < 2; ++side) {
            Node::cWallSegmentPiece *const piece =
                top ? static_cast<Node::cWallSegmentPiece *>(MakePiece<Node::cWallTop>(side == 0, kTopTable))
                    : MakePiece<Node::cWallSide>(side == 0, kSideTable);
            piece->mSegment = segment;
            gLog.clear();
            if (side == 0)
                original(piece, nullptr, ignored, p.flag, p.fullHeight, p.thickness, p.lift, p.lowHeight, p.heightKind);
            else piece->Build(ignored, p.flag, p.fullHeight, p.thickness, p.lift, p.lowHeight, p.heightKind);
            logs[side] = gLog;
            results[side] = SegmentContents(piece);
            if (top) Drop(static_cast<Node::cWallTop *>(piece));
            else Drop(static_cast<Node::cWallSide *>(piece));
        }
        ++ctx.cases;
        if (results[0] != results[1] || logs[0] != logs[1]) {
            ctx.Fail("%s case %d kind %d: contents %zu / %zu, log %zu / %zu", top ? "top" : "side", i, p.heightKind,
                     results[0].size(), results[1].size(), logs[0].size(), logs[1].size());
            ReportDiff(ctx, "contents", results[0], results[1]);
            ReportDiff(ctx, "log", logs[0], logs[1]);
        }
    }
}

DIFF_TEST(SG_Wall_VertexBuild, 0x339e80)
{
    Fixture fixture;
    using Fn = void(__fastcall *)(Node::cWallVertexPiece *, void *, const WallSegment *, int32_t, bool, float, float,
                                  float, int32_t);
    const Fn original = ctx.Original<Fn>(0x339e80);
    std::mt19937 rng(0x339e80);
    unsigned fans = 0;
    for (int i = 0; i < 3000; ++i) {
        gSalt = rng();
        Case c(rng);
        // The vertex: a grid point (most with walls), now and then one off the grid.
        LayerVertex vertex = World::Grid(int(rng() % kPoints));
        if (rng() % 16 == 0) vertex.x += 5.0f;
        WallSegment ignoredStorage;
        const WallSegment *const ignored =
            c.world.walls.empty() ? nullptr : DrawIgnored(c.world, rng, ignoredStorage);
        const Params p = DrawParams(rng);
        std::vector<uint32_t> results[2], logs[2];
        for (int side = 0; side < 2; ++side) {
            Node::cWallVertexPiece *const piece = MakePiece<Node::cWallVertexPiece>(side == 0, kVertexPieceTable);
            piece->mVertex = vertex;
            gLog.clear();
            if (side == 0)
                original(piece, nullptr, ignored, p.flag, p.fullHeight, p.thickness, p.lift, p.lowHeight, p.heightKind);
            else piece->Build(ignored, p.flag, p.fullHeight, p.thickness, p.lift, p.lowHeight, p.heightKind);
            logs[side] = gLog;
            results[side] = Contents(piece);
            Drop(piece);
        }
        ++ctx.cases;
        fans += results[0].size() > 6;
        if (results[0] != results[1] || logs[0] != logs[1]) {
            ctx.Fail("vertex case %d kind %d: contents %zu / %zu, log %zu / %zu", i, p.heightKind, results[0].size(),
                     results[1].size(), logs[0].size(), logs[1].size());
            ReportDiff(ctx, "contents", results[0], results[1]);
            ReportDiff(ctx, "log", logs[0], logs[1]);
        }
    }
    if (fans < 300) ctx.Fail("only %u vertex cases built a fan", fans);
}
