// Differential tests for cTSDelauneyMesh's construction, triangulation and output (src/sg/cTSDelauneyMesh.h, lane
// 261129n, scout lane B): the constructor 0xb544f0, destructor 0xb545f0 and deleting destructor 0xb54680, AddPoint
// 0xb546a0, Circumcircle 0xb55000, SuperTriangle 0xb55250, Insert 0xb54870, Triangulate 0xb54d10, ResetUvSets
// 0xb554b0, SetUv 0xb55530 and Emit 0xb55570.
//
// Each side builds its own mesh with its own functions (the original's on a mesh its constructor made, ours on one
// our adapter made) and the two are compared word for word after every step (the vertex array with its capacity, the
// point set in order, the triangle list, the flag, the bounds and the uv sets; the vtable word normalised). Point sets:
// grids with many duplicates, points on one line (any slope, one x, one y), clusters closer than the collinear limit,
// terrain-sized coordinates, 0-4 points; after a triangulation more points (new and repeated) and a second one. Emit
// writes to a recording builder (every call, its values, where its pointers point) with every kinds / flip
// combination, before and after triangulating; uv sets with NaN payloads and vertices poked to NaN (NaNs folded to one
// there, see Bits). The scalar parts are also called alone: Circumcircle on chosen triangles (near the 0.0001 limit both ways,
// ties for leftmost and rightmost, the -1 index, NaN), SuperTriangle on any bounds, Insert on part-built meshes.
// The original's allocations (operator new 0x824632) and ours share the heap in the harness, so a mesh built by one
// side is freed by the other; the destructors are compared by the blocks left.
#include "difftest.h"
#include "free_recorder.h"
#include "sg/cTSDelauneyMesh.h"

#include "hook/hooks.h"

#include <algorithm>
#include <bit>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <limits>
#include <new>
#include <random>
#include <vector>

namespace {

using Mesh = cTSDelauneyMesh;
using A = cTSDelauneyMeshAdapters;
using Vertex = Mesh::Vertex;
using Triangle = Mesh::Triangle;
using Log = std::vector<uint32_t>;

using CtorFn = Mesh *(__thiscall *)(void *);
using DtorFn = void(__thiscall *)(Mesh *);
using DeleteFn = Mesh *(__thiscall *)(Mesh *, uint32_t);
using AddPointFn = void(__thiscall *)(Mesh *, const Vertex *);
using VoidFn = void(__thiscall *)(Mesh *);
using SetUvFn = void(__thiscall *)(Mesh *, int32_t, const float *, const float *);
using EmitFn = uint32_t(__thiscall *)(Mesh *, void *, const char *, uint32_t, uint32_t);
using CircleFn = bool(__thiscall *)(const Mesh *, Triangle *);
using InsertFn = uint32_t(__thiscall *)(Mesh *, int32_t);

struct Side {
    CtorFn ctor;
    DtorFn dtor;
    AddPointFn addPoint;
    VoidFn triangulate;
    SetUvFn setUv;
    EmitFn emit;
};

Side Original(difftest::Context &ctx)
{
    return {ctx.Original<CtorFn>(0xb544f0),   ctx.Original<DtorFn>(0xb545f0),  ctx.Original<AddPointFn>(0xb546a0),
            ctx.Original<VoidFn>(0xb54d10),   ctx.Original<SetUvFn>(0xb55530), ctx.Original<EmitFn>(0xb55570)};
}

Side Ours()
{
    return {reinterpret_cast<CtorFn>(&A::Construct),
            reinterpret_cast<DtorFn>(&A::Destruct),
            reinterpret_cast<AddPointFn>(MemberAddress(&Mesh::AddPoint)),
            reinterpret_cast<VoidFn>(MemberAddress(&Mesh::Triangulate)),
            reinterpret_cast<SetUvFn>(MemberAddress(&Mesh::SetUv)),
            reinterpret_cast<EmitFn>(MemberAddress(&Mesh::Emit))};
}

// Narrowing (floats.md, "Which float modes count"; decision 2026-11-21): which NaN or which NaN bits survive is not
// compared where the tests fold NaNs. The mesh's vertices, circles and uvs only reach the imposter's vertex buffer, so
// no caller can tell one NaN from another (MSVC also commutes the products and sums the original computes in a fixed
// order). A NaN still has to be a NaN on both sides: every NaN folds to 0x7fc00000.
bool gFoldNaNs = false;
struct FoldNaNs {
    FoldNaNs() { gFoldNaNs = true; }
    ~FoldNaNs() { gFoldNaNs = false; }
};

uint32_t Bits(float f)
{
    const uint32_t w = std::bit_cast<uint32_t>(f);
    return gFoldNaNs && (w & 0x7fffffffu) > 0x7f800000u ? 0x7fc00000u : w;
}
float FromBits(uint32_t w) { return std::bit_cast<float>(w); }

// ---- the mesh's state, word for word (the vtable word left out) ----
void Dump(const Mesh &m, Log &log)
{
    log.push_back(0xd0);
    log.push_back(uint32_t(m.mVertices.size())), log.push_back(uint32_t(m.mVertices.capacity()));
    for (const Vertex &v : m.mVertices) log.push_back(Bits(v.x)), log.push_back(Bits(v.y)), log.push_back(Bits(v.z));
    log.push_back(0xd1), log.push_back(uint32_t(m.mPoints.size()));
    for (const Vertex &v : m.mPoints) log.push_back(Bits(v.x)), log.push_back(Bits(v.y)), log.push_back(Bits(v.z));
    log.push_back(0xd2), log.push_back(uint32_t(m.mTriangles.size()));
    for (const Triangle &t : m.mTriangles) {
        uint32_t w[3];
        std::memcpy(w, &t, sizeof(w));
        log.insert(log.end(), w, w + 3);
        log.push_back(Bits(t.mCentreX)), log.push_back(Bits(t.mCentreY)), log.push_back(Bits(t.mRadiusSquared));
    }
    uint8_t tail[Mesh::kSize - 0x20];
    std::memcpy(tail, reinterpret_cast<const uint8_t *>(&m) + 0x20, sizeof(tail));
    log.push_back(0xd3), log.push_back(tail[0]); // the flag's padding bytes are never written: left out
    for (size_t k = 4; k < sizeof(tail); k += 4) {
        uint32_t w;
        std::memcpy(&w, tail + k, 4);
        log.push_back(w);
    }
}

// ---- the recording builder (nGZSceneGraph::cIIndexedMeshBuilder's slots Emit calls) ----
struct Builder {
    void **vtable;
};
void *gBuilderVT[40];
Builder gBuilder{gBuilderVT};
Log *gLog;
const Mesh *gMesh;       // the mesh being emitted (pointers into its vertex array logged as offsets)
const char *gName;       // the name Emit was given
const float *gLastUv;    // the point's previous uv buffer
void L(uint32_t w) { gLog->push_back(w); }
uint32_t Where(const void *p)
{
    const uint8_t *data = reinterpret_cast<const uint8_t *>(gMesh->mVertices.data());
    const uint8_t *q = static_cast<const uint8_t *>(p);
    if (data && q >= data && q < data + gMesh->mVertices.size() * sizeof(Vertex)) return 0x10000 + uint32_t(q - data);
    uint8_t probe;
    const uint8_t *stack = &probe;
    return q > stack && q < stack + 0x10000 ? 0x57ac : 0xbad;
}
uint32_t __fastcall BReset(Builder *, void *, uint32_t keep) { return L(0xb0), L(keep & 0xff), 0x5a5a5a5a; }
uint32_t __fastcall BFinish(Builder *, void *) { return L(0xb1), 0x5a5a5a5a; }
uint32_t __fastcall BPosition(Builder *, void *, const float *p)
{
    gLastUv = nullptr;
    L(0xb9), L(Where(p)), L(Bits(p[0])), L(Bits(p[1])), L(Bits(p[2]));
    return 0x5a5a5a5a;
}
const float *gNormal;
uint32_t __fastcall BNormal(Builder *, void *, const float *p)
{
    L(0xba), L(Where(p)), L(Bits(p[0])), L(Bits(p[1])), L(Bits(p[2]));
    if (!gNormal) gNormal = p;
    L(p == gNormal); // one buffer for every vertex
    return 0x5a5a5a5a;
}
uint32_t __fastcall BUv(Builder *, void *, const float *uv, uint32_t set)
{
    L(0xbb), L(Where(uv)), L(Bits(uv[0])), L(Bits(uv[1])), L(set);
    L(gLastUv ? uv == gLastUv : 2);
    gLastUv = uv;
    return 0x5a5a5a5a;
}
uint32_t __fastcall BName(Builder *, void *, const char *name) { return L(0xbe), L(name == gName), 0x5a5a5a5a; }
uint32_t __fastcall BMark(Builder *, void *) { return L(0xbc), 0x5a5a5a5a; }
uint32_t __fastcall BCommit(Builder *, void *) { return L(0xbd), 0x5a5a5a5a; }
uint32_t __fastcall BIndices(Builder *, void *, uint32_t kinds, uint32_t count, const int32_t *indices, int32_t offset)
{
    // The slot takes a byte (the original pushes the whole kinds word): only the low byte is the argument.
    L(0xbf), L(kinds & 0xff), L(count), L(uint32_t(offset));
    for (uint32_t k = 0; k < count && k < 3; ++k) L(uint32_t(indices[k]));
    return 0x5a5a5a5a;
}
uint32_t __fastcall BBad(Builder *, void *) { return L(0xbad0), 0; }

void SetupBuilder()
{
    for (void *&s : gBuilderVT) s = reinterpret_cast<void *>(&BBad);
    gBuilderVT[0] = reinterpret_cast<void *>(&BReset);
    gBuilderVT[1] = reinterpret_cast<void *>(&BFinish);
    gBuilderVT[9] = reinterpret_cast<void *>(&BPosition);
    gBuilderVT[10] = reinterpret_cast<void *>(&BNormal);
    gBuilderVT[11] = reinterpret_cast<void *>(&BUv);
    gBuilderVT[27] = reinterpret_cast<void *>(&BName);
    gBuilderVT[28] = reinterpret_cast<void *>(&BMark);
    gBuilderVT[29] = reinterpret_cast<void *>(&BCommit);
    gBuilderVT[34] = reinterpret_cast<void *>(&BIndices);
}

// ---- inputs ----
const uint32_t kKinds[] = {0, 1, 2, 3, 4, 8, 0x10, 0x20, 0x3c, 0x3e, 0x3f, 0x22, 0x14, 0x40, 0xff, 0x100, 0xffffffff,
                           0xfffffffe, 0x80000006};

float AnyCoord(std::mt19937 &r)
{
    static const float kSome[] = {0.0f, -0.0f, 1.0f, -1.0f, 0.5f, 1e-5f, -1e-5f, 3.0f, 1e4f, -1e4f};
    switch (r() % 4) {
    case 0: return kSome[r() % std::size(kSome)];
    case 1: return std::uniform_real_distribution<float>(-100.0f, 100.0f)(r);
    default: return float(int32_t(r() % 41) - 20);
    }
}

// A uv pair, sometimes NaN with a payload (the operand order decides which NaN survives).
float UvValue(std::mt19937 &r)
{
    switch (r() % 6) {
    case 0: return FromBits(0x7fc00000u | (r() & 0x3fffff));
    case 1: return FromBits(0xffc00000u | (r() & 0x3fffff));
    default: return AnyCoord(r);
    }
}

// The points of one case: no NaN in x or y (the point set needs a strict weak order).
std::vector<Vertex> Points(std::mt19937 &r, uint32_t kind)
{
    std::vector<Vertex> out;
    const auto z = [&] { return r() % 4 ? float(r() % 9) : AnyCoord(r); };
    switch (kind % 8) {
    case 0: { // a small grid: duplicates (same x and y, other z) common
        const int spread = 2 + int(r() % 6);
        for (unsigned n = r() % 40; n; --n)
            out.push_back({float(int(r() % spread)) * 0.5f, float(int(r() % spread)) * 0.5f, z()});
        break;
    }
    case 1: { // one line: slope, vertical or horizontal
        const float a = float(int(r() % 7) - 3) * 0.5f, b = AnyCoord(r);
        const int mode = int(r() % 3);
        for (unsigned n = 1 + r() % 12; n; --n) {
            const float t = float(int(r() % 21) - 10);
            if (mode == 0) out.push_back({t, a * t + b, z()});
            else if (mode == 1) out.push_back({b, t, z()});
            else out.push_back({t, b, z()});
        }
        if (r() % 3 == 0) out.push_back({AnyCoord(r), AnyCoord(r), z()}); // and one off it
        break;
    }
    case 2: { // a cluster closer than the collinear limit
        const float cx = AnyCoord(r), cy = AnyCoord(r);
        const float step = r() % 2 ? 1e-3f : 4e-3f;
        for (unsigned n = r() % 10; n; --n)
            out.push_back({cx + step * float(int(r() % 5) - 2), cy + step * float(int(r() % 5) - 2), z()});
        if (r() % 2) out.push_back({cx + 5.0f, cy - 3.0f, z()});
        break;
    }
    case 3: { // terrain-sized: tile corners of a lot, some centres
        const float tile = r() % 2 ? 10.0f : 1.6f;
        const int x0 = int(r() % 400), y0 = int(r() % 400), w = 1 + int(r() % 5), h = 1 + int(r() % 5);
        for (int y = 0; y <= h; ++y)
            for (int x = 0; x <= w; ++x)
                if (r() % 5) out.push_back({float(x0 + x) * tile, float(y0 + y) * tile, z()});
        for (unsigned n = r() % 6; n; --n)
            out.push_back({(float(x0) + float(r() % (w * 4)) * 0.25f) * tile,
                           (float(y0) + float(r() % (h * 4)) * 0.25f) * tile, z()});
        break;
    }
    case 4: // 0-4 points
        for (unsigned n = r() % 5; n; --n) out.push_back({AnyCoord(r), AnyCoord(r), z()});
        break;
    case 5: // a regular polygon and its centre (many points on one circle)
    {
        const unsigned n = 3 + r() % 9;
        const float radius = 1.0f + float(r() % 20);
        for (unsigned k = 0; k < n; ++k) {
            const double angle = 6.283185307179586 * k / n;
            out.push_back({float(radius * std::cos(angle)), float(radius * std::sin(angle)), z()});
        }
        if (r() % 2) out.push_back({0.0f, 0.0f, z()});
        break;
    }
    default: // anywhere
        for (unsigned n = r() % 50; n; --n) out.push_back({AnyCoord(r), AnyCoord(r), z()});
        break;
    }
    std::shuffle(out.begin(), out.end(), r);
    return out;
}

alignas(16) uint8_t gMemory[2][Mesh::kSize + 16];

// One case on one side: build, triangulate, emit, add more points, triangulate again, emit; the state after each.
void RunCase(const Side &s, uint32_t seed, Log &log, long long &blocks)
{
    std::mt19937 r(seed);
    const std::vector<Vertex> first = Points(r, seed);
    const std::vector<Vertex> more = r() % 2 ? Points(r, r()) : std::vector<Vertex>{};
    const bool earlyEmit = r() % 3 == 0, twice = r() % 4 == 0, again = r() % 2 == 0;
    uint32_t kinds[2] = {kKinds[r() % std::size(kKinds)], r() % 4 ? kKinds[r() % std::size(kKinds)] : r()};
    uint32_t options[2] = {r() % 4, r()};
    struct Uv {
        int32_t set;
        float scale[2], offset[2];
    };
    std::vector<Uv> uvs;
    for (unsigned n = r() % 6; n; --n) {
        static const int32_t kSets[] = {0, 1, 2, 3, 3, 2, -1, 4, 7, INT32_MIN, INT32_MAX};
        uvs.push_back({kSets[r() % std::size(kSets)], {UvValue(r), UvValue(r)}, {UvValue(r), UvValue(r)}});
    }
    static const char kName[] = "terrain";
    gName = kName;

    gLog = &log;
    difftest::AllocationCounter counter;
    Mesh *m = s.ctor(gMemory[0]);
    gMesh = m;
    L(m == reinterpret_cast<Mesh *>(gMemory[0]));
    Dump(*m, log);
    for (const Uv &uv : uvs) s.setUv(m, uv.set, uv.scale, uv.offset);
    Dump(*m, log);
    if (earlyEmit) L(0xe0), L(s.emit(m, &gBuilder, kName, kinds[0], options[0]) & 0xff);
    for (const Vertex &p : first) s.addPoint(m, &p);
    Dump(*m, log);
    if (earlyEmit) L(0xe1), L(s.emit(m, &gBuilder, kName, kinds[0], options[0]) & 0xff);
    s.triangulate(m);
    Dump(*m, log);
    if (twice) s.triangulate(m), Dump(*m, log);
    gNormal = nullptr;
    L(0xe2), L(s.emit(m, &gBuilder, kName, kinds[0], options[0]) & 0xff);
    if (again) {
        for (const Vertex &p : more) s.addPoint(m, &p);
        if (!first.empty() && r() % 2) s.addPoint(m, &first[r() % first.size()]); // a repeat
        Dump(*m, log);
        s.triangulate(m);
        Dump(*m, log);
        gNormal = nullptr;
        L(0xe3), L(s.emit(m, &gBuilder, kName, kinds[1], options[1]) & 0xff);
    }
    s.dtor(m);
    blocks = counter.Blocks();
}

bool Compare(difftest::Context &ctx, const char *what, uint32_t seed, const Log (&logs)[2])
{
    if (logs[0] == logs[1]) return true;
    size_t k = 0;
    while (k < logs[0].size() && k < logs[1].size() && logs[0][k] == logs[1][k]) ++k;
    ctx.Fail("%s seed %u: logs differ at word %zu of %zu / %zu (%08x vs %08x)", what, seed, k, logs[0].size(),
             logs[1].size(), k < logs[0].size() ? logs[0][k] : 0u, k < logs[1].size() ? logs[1][k] : 0u);
    return false;
}

// A triangulated mesh built by our side for the scalar tests (freed by the caller).
void Build(Mesh &m, std::mt19937 &r, uint32_t kind)
{
    for (const Vertex &p : Points(r, kind)) m.AddPoint(p);
    m.Triangulate();
}

} // namespace

DIFF_TEST(DelauneyMesh_Whole, 0xb54d10)
{
    SetupBuilder();
    const Side sides[2] = {Original(ctx), Ours()};
    int triangulated = 0, emptyish = 0, redone = 0;
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        Log logs[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            logs[side].reserve(1 << 14);
            RunCase(sides[side], seed * 2654435761u + 0x4d10, logs[side], blocks[side]);
        }
        ++ctx.cases;
        if (!Compare(ctx, "whole", seed, logs) && ctx.failures.size() >= 8) break;
        if (blocks[0] != 0 || blocks[1] != 0) ctx.Fail("seed %u: blocks left %lld vs %lld", seed, blocks[0], blocks[1]);
        // Coverage, from the original's log: emits that wrote triangles, ones that wrote none.
        size_t tris = 0;
        for (size_t k = 0; k < logs[0].size(); ++k) tris += logs[0][k] == 0xbf;
        (tris ? triangulated : emptyish)++;
        if (std::count(logs[0].begin(), logs[0].end(), 0xe3u)) ++redone;
    }
    if (triangulated < 1500 || emptyish < 300 || redone < 1500)
        ctx.Fail("coverage: triangulated %d, none %d, re-triangulated %d", triangulated, emptyish, redone);
}

// Emit on a triangulated mesh whose vertices and uv sets hold NaNs with payloads (each side its own copy).
DIFF_TEST(DelauneyMesh_EmitNaN, 0xb55570)
{
    const FoldNaNs fold; // which NaN survives is not compared (see Bits)
    SetupBuilder();
    const EmitFn emits[2] = {ctx.Original<EmitFn>(0xb55570), reinterpret_cast<EmitFn>(MemberAddress(&Mesh::Emit))};
    static const char kName[] = "x";
    gName = kName;
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 r(seed + 0x5570);
        Mesh base;
        Build(base, r, seed % 2 ? 3 : 7);
        for (Vertex &v : base.mVertices) {
            if (r() % 3 == 0) v.y = UvValue(r);
            if (r() % 4 == 0) v.x = UvValue(r);
            if (r() % 5 == 0) v.z = UvValue(r);
        }
        for (int set = 0; set < Mesh::kUvSets; ++set)
            for (int k = 0; k < 2; ++k) base.mUvScale[set][k] = UvValue(r), base.mUvOffset[set][k] = UvValue(r);
        const uint32_t kinds = r() % 3 ? 0x3c | (r() % 4) : r(), options = r() % 3;
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            Mesh m = base;
            gMesh = &m;
            gLog = &logs[side];
            gNormal = nullptr;
            L(emits[side](&m, &gBuilder, kName, kinds, options) & 0xff);
            Dump(m, logs[side]);
        }
        ++ctx.cases;
        if (!Compare(ctx, "emit", seed, logs) && ctx.failures.size() >= 8) break;
    }
}

DIFF_TEST(DelauneyMesh_Circumcircle, 0xb55000)
{
    const CircleFn orig = ctx.Original<CircleFn>(0xb55000);
    const CircleFn ours = reinterpret_cast<CircleFn>(MemberAddress(&Mesh::Circumcircle));
    Mesh m;
    std::mt19937 r(0x5000);
    int degenerate = 0, normal = 0;
    for (int i = 0; i < 60000; ++i) {
        m.mVertices.clear();
        const Vertex a{AnyCoord(r), AnyCoord(r), 0.0f};
        Vertex b{AnyCoord(r), AnyCoord(r), 0.0f}, c{AnyCoord(r), AnyCoord(r), 0.0f};
        switch (r() % 8) {
        case 0: { // collinear, or nearly: |4 * cross| about 0.0001
            const float t = AnyCoord(r), e = std::ldexp(float(int(r() % 9) - 4), -int(r() % 24));
            b = {a.x + 1.0f, a.y + 2.0f, 0.0f};
            c = {a.x + t, a.y + 2.0f * t + e, 0.0f};
            break;
        }
        case 1: // ties for leftmost / rightmost
            b.x = a.x;
            if (r() % 2) c.x = a.x;
            break;
        case 2: // the same point twice
            c = r() % 2 ? a : b;
            break;
        case 3: // NaN or infinity somewhere
            (r() % 2 ? b.x : c.y) = r() % 2 ? std::numeric_limits<float>::quiet_NaN()
                                                     : std::numeric_limits<float>::infinity();
            break;
        case 4: { // the cross product exactly at the limit's neighbours: 4 * 2^-15 = 0.000122, 2^-17 * 4 = 0.00003
            b = {a.x + 1.0f, a.y, 0.0f};
            c = {a.x, a.y + std::ldexp(1.0f, -int(14 + r() % 6)), 0.0f};
            break;
        }
        default: break;
        }
        m.mVertices.push_back(a), m.mVertices.push_back(b), m.mVertices.push_back(c);
        int32_t idx[3] = {0, 1, 2};
        std::shuffle(idx, idx + 3, r);
        Triangle t[2] = {{idx[0], idx[1], idx[2]}, {idx[0], idx[1], idx[2]}};
        if (r() % 50 == 0) t[0].mVertex[0] = t[1].mVertex[0] = -1;
        const float junk = FromBits(r());
        t[0].mCentreX = t[1].mCentreX = junk, t[0].mCentreY = t[1].mCentreY = junk, t[0].mRadiusSquared = t[1].mRadiusSquared = junk;
        const unsigned ro = orig(&m, &t[0]) ? 1u : 0u;
        const unsigned rs = ours(&m, &t[1]) ? 1u : 0u;
        ++ctx.cases;
        if (ro != rs || std::memcmp(&t[0], &t[1], sizeof(Triangle)) != 0) {
            ctx.Fail("(%08x %08x) (%08x %08x) (%08x %08x) [%d %d %d]: %u [%d %d %d] (%08x %08x %08x) vs %u [%d %d %d] "
                     "(%08x %08x %08x)",
                     Bits(a.x), Bits(a.y), Bits(b.x), Bits(b.y), Bits(c.x), Bits(c.y), idx[0], idx[1], idx[2], ro,
                     t[0].mVertex[0], t[0].mVertex[1], t[0].mVertex[2], Bits(t[0].mCentreX), Bits(t[0].mCentreY),
                     Bits(t[0].mRadiusSquared), rs, t[1].mVertex[0], t[1].mVertex[1], t[1].mVertex[2],
                     Bits(t[1].mCentreX), Bits(t[1].mCentreY), Bits(t[1].mRadiusSquared));
            if (ctx.failures.size() >= 10) break;
        }
        if (t[0].mVertex[0] == -1) continue;
        const float det = ((c.y - a.y) * (b.x - a.x) - (c.x - a.x) * (b.y - a.y)) * 4.0f;
        (std::fabs(det) < 0.0001f ? degenerate : normal)++;
    }
    if (degenerate < 5000 || normal < 20000) ctx.Fail("coverage: degenerate %d, normal %d", degenerate, normal);
}

DIFF_TEST(DelauneyMesh_SuperTriangle, 0xb55250)
{
    const VoidFn orig = ctx.Original<VoidFn>(0xb55250);
    const VoidFn ours = reinterpret_cast<VoidFn>(MemberAddress(&Mesh::SuperTriangle));
    const FoldNaNs fold; // which NaN survives is not compared (see Bits)
    std::mt19937 r(0x5250);
    for (int i = 0; i < 3000; ++i) {
        Mesh base;
        if (r() % 8) {
            for (unsigned n = r() % 6; n; --n) base.AddPoint({AnyCoord(r), AnyCoord(r), AnyCoord(r)});
        }
        // Narrowing: the points are always in the vertex array. Triangulate, the only caller, moves them there first;
        // with the array empty and points left in the set, the count is the set's and both sides would read the super
        // vertices from past the array's end (heap the original doesn't determine).
        base.mVertices.assign(base.mPoints.begin(), base.mPoints.end());
        if (r() % 2) base.mPoints.clear();
        if (r() % 10 == 0) base.mBounds.max.x = std::numeric_limits<float>::quiet_NaN();
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            Mesh m = base;
            (side ? ours : orig)(&m);
            Dump(m, logs[side]);
        }
        ++ctx.cases;
        if (!Compare(ctx, "super", uint32_t(i), logs) && ctx.failures.size() >= 8) break;
    }
}

// Insert on part-built meshes: a mesh's points moved to the array, the super triangle added and the first k points
// inserted (by our side), then point k inserted by each side on its own copy.
DIFF_TEST(DelauneyMesh_Insert, 0xb54870)
{
    const InsertFn orig = ctx.Original<InsertFn>(0xb54870);
    const InsertFn ours = reinterpret_cast<InsertFn>(MemberAddress(&Mesh::Insert));
    int big = 0;
    for (uint32_t seed = 0; seed < 2500; ++seed) {
        std::mt19937 r(seed + 0x4870);
        Mesh base;
        for (const Vertex &p : Points(r, seed)) base.AddPoint(p);
        if (base.mPoints.empty()) continue;
        base.mVertices.assign(base.mPoints.begin(), base.mPoints.end());
        base.mPoints.clear();
        const int32_t count = int32_t(base.mVertices.size());
        base.SuperTriangle();
        const int32_t k = int32_t(r() % uint32_t(count));
        for (int32_t i = 0; i < k; ++i) base.Insert(i);
        if (base.mTriangles.size() > 20) ++big;
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            Mesh m = base;
            logs[side].push_back((side ? ours : orig)(&m, k) & 0xff);
            Dump(m, logs[side]);
        }
        ++ctx.cases;
        if (!Compare(ctx, "insert", seed, logs) && ctx.failures.size() >= 8) break;
    }
    if (big < 300) ctx.Fail("coverage: %d inserts into more than 20 triangles", big);
}

DIFF_TEST(DelauneyMesh_SetUv, 0xb55530)
{
    const SetUvFn orig = ctx.Original<SetUvFn>(0xb55530);
    const SetUvFn ours = reinterpret_cast<SetUvFn>(MemberAddress(&Mesh::SetUv));
    const VoidFn origReset = ctx.Original<VoidFn>(0xb554b0);
    const VoidFn oursReset = reinterpret_cast<VoidFn>(MemberAddress(&Mesh::ResetUvSets));
    std::mt19937 r(0x5530);
    static const int32_t kSets[] = {-1, 0, 1, 2, 3, 4, 5, INT32_MIN, INT32_MAX, -4};
    for (int i = 0; i < 4000; ++i) {
        uint8_t bytes[2][Mesh::kSize];
        for (size_t k = 0; k < Mesh::kSize; ++k) bytes[0][k] = bytes[1][k] = uint8_t(r());
        const int32_t set = kSets[r() % std::size(kSets)];
        const float scale[2] = {UvValue(r), UvValue(r)}, offset[2] = {UvValue(r), UvValue(r)};
        const bool reset = r() % 5 == 0;
        for (int side = 0; side < 2; ++side) {
            Mesh *m = reinterpret_cast<Mesh *>(bytes[side]);
            if (reset) (side ? oursReset : origReset)(m);
            else (side ? ours : orig)(m, set, scale, offset);
        }
        ++ctx.cases;
        if (std::memcmp(bytes[0], bytes[1], Mesh::kSize) != 0) {
            ctx.Fail("case %d: set %d reset %d: the objects differ", i, set, int(reset));
            if (ctx.failures.size() >= 8) break;
        }
    }
}

// The constructor, destructor and deleting destructor: a fresh object compared byte for byte (the vtable word
// normalised: each side's own), the destructors on built meshes by the blocks they leave.
DIFF_TEST(DelauneyMesh_Lifetime, 0xb544f0)
{
    const Side sides[2] = {Original(ctx), Ours()};
    const DeleteFn deletes[2] = {ctx.Original<DeleteFn>(0xb54680), reinterpret_cast<DeleteFn>(&A::DeletingDestructor)};
    {
        alignas(16) uint8_t bytes[2][Mesh::kSize];
        std::memset(bytes, 0xcd, sizeof(bytes));
        Mesh *made[2];
        for (int side = 0; side < 2; ++side) made[side] = sides[side].ctor(bytes[side]);
        if (made[0] != reinterpret_cast<Mesh *>(bytes[0]) || made[1] != reinterpret_cast<Mesh *>(bytes[1]))
            ctx.Fail("the constructor's return");
        // The containers' heads are heap blocks (compared by Dump); from the flag on, every byte.
        if (std::memcmp(bytes[0] + 0x20, bytes[1] + 0x20, Mesh::kSize - 0x20) != 0)
            ctx.Fail("the constructed objects differ from +0x20");
        Log logs[2];
        Dump(*made[0], logs[0]), Dump(*made[1], logs[1]);
        Compare(ctx, "constructed", 0, logs);
        uint32_t vt;
        std::memcpy(&vt, bytes[0], 4);
        if (vt != uint32_t(uintptr_t(ctx.Original<void *>(0xe86084)))) ctx.Fail("the original's vtable %08x", vt);
        for (int side = 0; side < 2; ++side) sides[side].dtor(made[side]);
    }
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 r(seed + 0x44f0);
        const std::vector<Vertex> pts = Points(r, seed);
        const int how = int(r() % 4); // 0 destructor, 1 deleting with 0, 2 deleting with 1, 3 deleting with junk bits
        const uint32_t flags = how == 1 ? 0 : how == 2 ? 1 : (r() & ~1u) | (r() & 1);
        const bool tri = r() % 2 != 0;
        long long blocks[2];
        uint32_t returned[2] = {};
        for (int side = 0; side < 2; ++side) {
            difftest::AllocationCounter counter;
            // The deleting destructors free with operator delete: the object comes from the game's operator new.
            void *memory = how == 0 || !(flags & 1) ? static_cast<void *>(gMemory[side])
                                                     : ctx.Original<void *(__cdecl *)(size_t)>(0x824632)(Mesh::kSize);
            Mesh *m = sides[0].ctor(memory); // the original's constructor on both sides: the game's vtable
            for (const Vertex &p : pts) sides[side].addPoint(m, &p);
            if (tri) sides[side].triangulate(m);
            if (how == 0) sides[side].dtor(m);
            else returned[side] = uint32_t(deletes[side](m, flags) == m);
            blocks[side] = counter.Blocks();
        }
        ++ctx.cases;
        if (blocks[0] != blocks[1] || returned[0] != returned[1])
            ctx.Fail("seed %u (how %d, flags %08x): blocks left %lld vs %lld, returned this %u vs %u", seed, how, flags,
                     blocks[0], blocks[1], returned[0], returned[1]);
    }
}
