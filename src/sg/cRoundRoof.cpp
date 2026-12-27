// The scene graph's plain round roofs (src/sg/cRoundRoof.h; lane 261212r, row WL-RF2 of docs/subsystems/world-lot.md):
// the conical (type 7), the dome (8) and the octagonal (9, and 22 the pagoda octagonal). Slot 19 measures the roof
// object's footprint (src/sg/RoundRoofMath.h) and hands it to the class's mesh writer, then attaches the shape
// (cBaseSGRoof::AttachRoundSubsets, src/sg/cGableRoof.cpp).
//
// The writers lay rings of vertices up the roof's surface (a cone, a half sphere, an octagonal pyramid), each vertex
// with four texture coordinates (a tile's corners, its rows stepping through thirds of the tile), then the quads
// joining each ring to the next: the first two bands the trim and edge strips (the two rings below the first sit lower,
// 0.25 and 0.0875, so the edge hangs over the eaves), the rest the top, a new "subset%d" group every fifteen bands, and
// a fan under the eaves. The octagonal roof adds strips down its eight hips.
//
// Built for speed (/O2), as the originals; the SSE floats in the image's operand order (world/RoofMath.h), cos, sin,
// sqrt and floor the CRT's on doubles.
#include "sg/cRoundRoof.h"

#include "sg/RoofGlobals.h"

#include "game/vtable.h"
#include "ifaces/cIIndexedMeshBuilder.h"
#include "misc/ClassesRound3.h"
#include "rz/cRZString.h"
#include "world/RoofMath.h"
#include "world/cBaseRoofType.h"

#include <cmath>
#include <cstdint>
#include <new>

namespace nTSSG {

static_assert(sizeof(cConicalRoof) == 0x64 && sizeof(cConicalRoof) == cConicalRoof::kSize);
static_assert(sizeof(cDomeRoof) == 0x64 && sizeof(cDomeRoof) == cDomeRoof::kSize);
static_assert(sizeof(cOctogonalRoof) == 0x64 && sizeof(cOctogonalRoof) == cOctogonalRoof::kSize);

namespace {

using nGZSceneGraph::cIIndexedMeshBuilder;
using nTSWorld::tRoofObject;
using nTSWorld::roof::FromUnsigned;
using nTSWorld::roof::SubS;
using nTSWorld::roof::UlpsClose;

using namespace roundroof; // the shared constants and arithmetic (src/sg/RoundRoofMath.h)

constexpr float kTileTexels = 102.4f;        // 0xdc1f50: floored on the x87
constexpr float kTexelScale = 0.0019569471f; // 0xdc1f24 (about 1 / 511)
constexpr float kTileRows = 4.0f;            // 0xda03e4: the rows start four tiles in
constexpr float kBottomDrop = 0.25f;         // the centre under the eaves
constexpr float kHipInset = 0.1f;            // the hip strips' inset from each edge
constexpr float kHipGap = 0.25f;             // and from the apex
constexpr uint32_t kBandsPerSubset = 15;
constexpr int32_t kPagodaOctagonType = 22;   // 0x16
constexpr int32_t kOctagonType = 9;

ifaces::cIIndexedMeshBuilder *Builder(cIIndexedMeshBuilder *mesh) { return As<ifaces::cIIndexedMeshBuilder>(mesh); }

// The tile's texture coordinates: its width t0, and the rows' v as thirds of it (the first two rings the full tile
// down to two thirds, then two thirds to one third, one third to none, repeating).
struct TileRows {
    float t0;
    float steps[6];
    float base;

    TileRows()
    {
        t0 = MulS(static_cast<float>(std::floor(static_cast<double>(kTileTexels))), kTexelScale);
        const float twoThirds = AddS(t0, t0) / kThird;
        const float third = t0 / kThird;
        steps[0] = t0;
        steps[1] = twoThirds;
        steps[2] = twoThirds;
        steps[3] = third;
        steps[4] = third;
        steps[5] = 0.0f;
        base = MulS(t0, kTileRows);
    }

    // Ring i's row: its lower and upper v.
    void Row(uint32_t i, float &lo, float &hi) const
    {
        const uint32_t row = i < 2 ? 0 : i % 3;
        lo = AddS(base, steps[2 * row]);
        hi = AddS(base, steps[2 * row + 1]);
    }
};

void AddPoint(cIIndexedMeshBuilder *mesh, float x, float y, float z)
{
    float position[3] = {x, y, z};
    Builder(mesh)->AddPosition(position);
}

void AddTex(cIIndexedMeshBuilder *mesh, float u, float v)
{
    float coord[2] = {u, v};
    Builder(mesh)->AddTexCoord(coord, 0u);
}

// One vertex's four texture coordinates: the tile from u to nextU across, lo to hi up.
void AddTileCorners(cIIndexedMeshBuilder *mesh, float u, float nextU, float lo, float hi)
{
    AddTex(mesh, u, lo);
    AddTex(mesh, nextU, lo);
    AddTex(mesh, nextU, hi);
    AddTex(mesh, u, hi);
}

// The u across one ring of the cone or dome: from 0 in steps of uStep (a tile per unit of the ring's length), back to
// 0 when the last step reached 1 less a step, and never past 1.
struct RingU {
    float step;
    float lastStart; // 1 less a step
    float u = 0.0f;
    float next;

    explicit RingU(float uStep) : step(uStep), lastStart(SubS(kOne, uStep)), next(uStep) {}

    void Advance()
    {
        u = UlpsClose(u, lastStart) ? 0.0f : AddS(u, step);
        if (AddS(u, step) > kOne) u = lastStart;
        next = AddS(u, step);
    }
};

// The group name of band b: the trim strip, the upper strip, then a new top subset every fifteen bands.
void NameBand(cIIndexedMeshBuilder *mesh, uint32_t band, uint32_t &subset)
{
    if (band == 0) {
        Builder(mesh)->SetGroupName(roofdata::kRoofStripSubset);
    } else if (band == 1) {
        Builder(mesh)->SetGroupName(roofdata::kRoofUpperStripSubset);
    } else if ((band - 2) % kBandsPerSubset == 0) {
        cRZString name;
        name.Sprintf("subset%d", subset++);
        Builder(mesh)->SetGroupName(name.ToChar());
    }
}

// One quad: four positions, four normals and four texture coordinate indices (set 0).
void AddQuad(cIIndexedMeshBuilder *mesh, const uint32_t (&position)[4], const uint32_t (&normal)[4],
             const uint32_t (&tex)[4])
{
    Builder(mesh)->MarkUnknown();
    for (uint32_t p : position) Builder(mesh)->AddPositionIndex(p);
    for (uint32_t n : normal) Builder(mesh)->AddNormalIndex(n);
    for (uint32_t t : tex) Builder(mesh)->AddTexCoordIndex(t, 0u);
    Builder(mesh)->CommitGroup();
}

void AddTriangle(cIIndexedMeshBuilder *mesh, const uint32_t (&position)[3], uint32_t normal, uint32_t tex)
{
    Builder(mesh)->MarkUnknown();
    for (uint32_t p : position) Builder(mesh)->AddPositionIndex(p);
    for (int k = 0; k < 3; ++k) Builder(mesh)->AddNormalIndex(normal);
    for (int k = 0; k < 3; ++k) Builder(mesh)->AddTexCoordIndex(tex, 0u);
    Builder(mesh)->CommitGroup();
}

// The centre under the eaves the cone and dome close on: its position, a normal straight down, a texture coordinate.
void AddBottom(cIIndexedMeshBuilder *mesh, RoundRoofCentre centre)
{
    AddPoint(mesh, centre.x, centre.y, SubS(centre.z, kBottomDrop));
    const float down[3] = {0.0f, 0.0f, -1.0f};
    Builder(mesh)->AddNormal(down);
    AddTex(mesh, 0.0f, 0.0f);
}

// The cone's and dome's faces: bandCount bands of count quads round, each closing on its first column (one normal per
// vertex, four texture coordinates per vertex), then the fan under the eaves.
void AddRoundFaces(cIIndexedMeshBuilder *mesh, uint32_t bandCount, uint32_t count)
{
    uint32_t subset = 0;
    for (uint32_t band = 0; band < bandCount; ++band) {
        NameBand(mesh, band, subset);
        const uint32_t start = band * count;
        for (uint32_t j = 0; j < count; ++j) {
            const uint32_t q = start + 1 + j;
            const bool last = j == count - 1;
            const uint32_t corner[4] = {q - 1, last ? q - count : q, last ? q : q + count, q + count - 1};
            const uint32_t t = start * 4 + 2 + 4 * j;
            const uint32_t tex[4] = {t - 2, t - 1, t, t + 1};
            AddQuad(mesh, corner, corner, tex);
        }
    }
    Builder(mesh)->SetGroupName(roofdata::kLowerSubset);
    // ORIGINAL-BUG: 0x3d6591 (cone) / 0x3d74a2 (dome): the fan's centre is taken as bandCount * count, the first vertex
    // of the last ring, not the centre written after it ((bandCount + 1) * count).
    const uint32_t middle = bandCount * count;
    for (uint32_t k = 0; k < count; ++k) {
        const uint32_t corner[3] = {middle, (k + 1) % count, k};
        AddTriangle(mesh, corner, middle, middle * 4);
    }
    Builder(mesh)->Finish();
}

// The head of every slot 19: the parts cleared, the builders added, then the roof object.
const tRoofObject &BeginRebuild(cBaseSGRoof &roof)
{
    roof.ClearParts();
    roof.AddBuilders();
    return *roof.GetRoofObject();
}

struct Point3 {
    float x, y, z;
};

} // namespace

// --- cConicalRoof ---

cConicalRoof::cConicalRoof(uint32_t id, const nTSWorld::tRoofCorner &first, const nTSWorld::tRoofCorner &second,
                           uint8_t hasEaves)
    : cRoundRoof(id, first, second)
{
    InitializeRoof(*this, id, hasEaves);
    ResizeHeights();
}

cConicalRoof::~cConicalRoof() { ClearParts(); }

void cConicalRoof::Rebuild()
{
    const tRoofObject &object = BeginRebuild(*this);
    const float r = MulS(Diagonal(object).r0, kHalf);
    const float rise = MulS(r, mPitch);
    const RoundRoofCentre centre = Centre(object);
    const uint32_t count = SegmentCount(r);
    BuildMesh(r, rise, mMeshBuilder, centre, count);
    AttachRoundSubsets(object, false);
}

void cConicalRoof::BuildMesh(float r, float rise, cIIndexedMeshBuilder *mesh, RoundRoofCentre centre, uint32_t count)
{
    const TileRows tile;
    Builder(mesh)->Reset(false);
    const uint32_t rings = BiasRound(rise / kRingStep);
    const float segments = FromUnsigned(count);
    float h = 0.0f;
    for (uint32_t i = 0; i < rings + 3; ++i) {
        float lo, hi;
        tile.Row(i, lo, hi);
        float z = AddS(centre.z, h);
        if (i < 2) z = AddS(z, kSkirt[i]);
        const float radius = SubS(rise, h) / mPitch; // this + 0x44, read again for every ring
        RingU u(MulS(radius, kTurn) / segments);
        if (count) {
            const float slope = r / rise;
            const float slope2 = MulS(slope, slope);
            const float angleStep = kTurn / segments;
            float angle = 0.0f;
            for (uint32_t j = 0; j < count; ++j) {
                const float c = Cos(angle), s = Sin(angle);
                AddPoint(mesh, AddS(MulS(c, radius), centre.x), AddS(MulS(s, radius), centre.y), z);
                const float inv = kOne / Sqrt(AddS(AddS(MulS(s, s), MulS(c, c)), slope2));
                const float normal[3] = {MulS(c, inv), MulS(s, inv), MulS(inv, slope)};
                Builder(mesh)->AddNormal(normal);
                AddTileCorners(mesh, MulS(u.u, tile.t0), MulS(u.next, tile.t0), lo, hi);
                u.Advance();
                angle = AddS(angleStep, angle);
            }
        }
        if (i > 1) h = Min(rise, Max0(AddS(h, kRingStep)));
    }
    AddBottom(mesh, centre);
    AddRoundFaces(mesh, rings + 2, count);
}

// --- cDomeRoof ---

cDomeRoof::cDomeRoof(uint32_t id, const nTSWorld::tRoofCorner &first, const nTSWorld::tRoofCorner &second,
                     uint8_t hasEaves)
    : cRoundRoof(id, first, second)
{
    InitializeRoof(*this, id, hasEaves);
    ResizeHeights();
}

cDomeRoof::~cDomeRoof() { ClearParts(); }

void cDomeRoof::Rebuild()
{
    const tRoofObject &object = BeginRebuild(*this);
    const float r = MulS(Diagonal(object).r0, kHalf);
    const RoundRoofCentre centre = Centre(object);
    const uint32_t count = SegmentCount(r);
    BuildMesh(r, mMeshBuilder, centre, count);
    AttachRoundSubsets(object, false);
}

void cDomeRoof::BuildMesh(float r, cIIndexedMeshBuilder *mesh, RoundRoofCentre centre, uint32_t count)
{
    const TileRows tile;
    Builder(mesh)->Reset(false);
    const uint32_t rings = BiasRound(r / kRingStep);
    const float thetaStep = kQuarterTurn / FromUnsigned(rings);
    const float girth = MulS(r, kTurn);
    const float segments = FromUnsigned(count);
    float theta = kQuarterTurn; // from the eaves (the first rings at a quarter turn) up to the top
    // ORIGINAL-BUG: 0x3d71c5: i <= rings + 2, unsigned: no end when rings is 0xfffffffd (a radius of -0.6; with no
    // segments nothing in the loop calls out).
    for (uint32_t i = 0; i <= rings + 2; ++i) {
        float lo, hi;
        tile.Row(i, lo, hi);
        const float ct = Cos(theta);
        float z = AddS(MulS(ct, r), centre.z);
        if (i < 2) z = AddS(z, kSkirt[i]);
        const float st = Sin(theta);
        RingU u(MulS(st, girth) / segments);
        if (count) {
            const float phiStep = kTurn / segments;
            const float ct2 = MulS(ct, ct);
            float phi = 0.0f;
            for (uint32_t j = 0; j < count; ++j) {
                const float cp = Cos(phi);
                const float x = AddS(MulS(MulS(cp, r), st), centre.x);
                const float sp = Sin(phi);
                const float y = AddS(MulS(MulS(sp, r), st), centre.y);
                AddPoint(mesh, x, y, z);
                const float a = MulS(sp, st), b = MulS(cp, st);
                const float inv = kOne / Sqrt(AddS(AddS(MulS(a, a), MulS(b, b)), ct2));
                const float normal[3] = {MulS(b, inv), MulS(a, inv), MulS(ct, inv)};
                Builder(mesh)->AddNormal(normal);
                AddTileCorners(mesh, MulS(u.u, tile.t0), MulS(u.next, tile.t0), lo, hi);
                u.Advance();
                phi = AddS(phi, phiStep);
            }
        }
        if (i > 1) theta = SubS(theta, thetaStep);
    }
    AddBottom(mesh, centre);
    AddRoundFaces(mesh, rings + 2, count);
}

// --- cOctogonalRoof ---

cOctogonalRoof::cOctogonalRoof(uint32_t id, const nTSWorld::tRoofCorner &first, const nTSWorld::tRoofCorner &second,
                               uint8_t hasEaves, int32_t type)
    : cRoundRoof(id, first, second, 0, type)
{
    InitializeRoof(*this, id, hasEaves);
    ResizeHeights();
}

cOctogonalRoof::~cOctogonalRoof() { ClearParts(); }

void cOctogonalRoof::Rebuild()
{
    const tRoofObject &object = BeginRebuild(*this);
    const Radius radius = Diagonal(object);
    const float rise = MulS(MulS(radius.r0, kHalf), mPitch);
    const RoundRoofCentre centre = Centre(object);
    BuildMesh(rise, SubS(radius.dx, kOne), mMeshBuilder, centre);
    AttachRoundSubsets(object, true); // the corner strips bound for either type (9 or 22)
}

void cOctogonalRoof::BuildMesh(float rise, float spanLess, cIIndexedMeshBuilder *mesh, RoundRoofCentre centre)
{
    const TileRows tile;
    const uint32_t rings = BiasRound(rise / kRingStep);
    // The octagon in the span's square: corners cut by a third of the span (floored), pushed out half a unit (a unit
    // and a half for the pagoda's wider eaves).
    const float cut = static_cast<float>(std::floor(static_cast<double>(spanLess / kThird)));
    const float a = MulS(spanLess, kHalf);
    const float b = MulS(SubS(spanLess, AddS(cut, cut)), kHalf);
    const float reach = Sqrt(AddS(MulS(a, a), MulS(b, b)));
    const float eaves = mType == kPagodaOctagonType ? 1.5f : 0.5f; // 0xda2f80 / 0xda1870 (doubles)
    const float grow = AddS(eaves, reach) / reach;
    const float ax = MulS(grow, a), bx = MulS(grow, b);
    const float corners[8][2] = {{bx, Negate(ax)},         {ax, Negate(bx)},         {ax, bx},
                                 {bx, ax},                 {Negate(bx), ax},         {Negate(ax), bx},
                                 {Negate(ax), Negate(bx)}, {Negate(bx), Negate(ax)}};
    // The vertices along the even (cut, diagonal) edges and the odd (straight) ones: each length rounded, plus one.
    uint32_t along[2];
    along[0] = BiasRound(Sqrt(AddS(Square(SubS(Negate(bx), Negate(ax))), Square(SubS(ax, bx))))) + 1;
    along[1] = BiasRound(Sqrt(AddS(Square(SubS(bx, Negate(bx))), Square(SubS(ax, ax))))) + 1;
    const uint32_t perRing = (along[0] + along[1]) * 4;

    Builder(mesh)->Reset(false);
    // The eight sides' normals: the cross product of the side and the slope up to the apex.
    const float down = Negate(rise);
    for (uint32_t e = 0; e < 8; ++e) {
        const float *p = corners[e], *q = corners[(e + 1) & 7];
        const float nx = SubS(MulS(p[1], down), MulS(q[1], down));
        const float ny = SubS(MulS(q[0], down), MulS(p[0], down));
        const float nz = SubS(MulS(p[0], q[1]), MulS(p[1], q[0]));
        const float inv = kOne / Sqrt(AddS(AddS(MulS(ny, ny), MulS(nx, nx)), MulS(nz, nz)));
        const float normal[3] = {MulS(nx, inv), MulS(ny, inv), MulS(nz, inv)};
        Builder(mesh)->AddNormal(normal);
    }

    // The pagoda's curved sides: a height per ring. The second curve (four tenths of the rings, half the reach across,
    // a tenth of the rise up) is made and freed unread.
    const uint32_t sideSamples = static_cast<uint32_t>(static_cast<int64_t>(static_cast<double>(rings) * 0.4)); // 0xdc1f40
    float *heights = nullptr;
    float *unusedCurve = nullptr;
    if (mType == kPagodaOctagonType) {
        heights = nTSWorld::PagodaCurve(rings + 1, SubS(rise, kRingStep), SubS(rise, kRingStep), 1);
        unusedCurve = nTSWorld::PagodaCurve(sideSamples, static_cast<float>(static_cast<double>(ax) * 0.5),
                                            static_cast<float>(static_cast<double>(rise) * 0.1), 1); // 0xda2978
    }

    float h = 0.0f;
    for (uint32_t i = 0;; ++i) {
        float z = AddS(centre.z, h);
        if (i < 2) z = AddS(z, kSkirt[i]);
        if (mType == kPagodaOctagonType && heights) z = AddS(centre.z, heights[i]);
        float lo, hi;
        tile.Row(i, lo, hi);
        const float scale = i <= 1 ? kOne : SubS(kOne, FromUnsigned(i - 2) / FromUnsigned(rings - 1));
        for (uint32_t e = 0; e < 8; ++e) {
            const float p0[2] = {MulS(scale, corners[e][0]), MulS(scale, corners[e][1])};
            const float p1[2] = {MulS(scale, corners[(e + 1) & 7][0]), MulS(scale, corners[(e + 1) & 7][1])};
            const float length = Sqrt(AddS(Square(SubS(p1[0], p0[0])), Square(SubS(p1[1], p0[1]))));
            const float step = Min(kOne, length);
            const uint32_t n = along[e & 1];
            if (!n) continue;
            const float uRight = MulS(step, tile.t0);
            const float uLeft = MulS(tile.t0, 0.0f);
            float left = length;
            for (uint32_t k = 0; k < n; ++k) {
                const float w = SubS(kOne, left / length);
                const float w0 = SubS(kOne, w);
                AddPoint(mesh, AddS(centre.x, AddS(MulS(p1[0], w), MulS(p0[0], w0))),
                         AddS(centre.y, AddS(MulS(p1[1], w), MulS(p0[1], w0))), z);
                AddTileCorners(mesh, uLeft, uRight, lo, hi);
                left = Max0(SubS(left, kOne));
            }
        }
        if (i > 1) h = Min(rise, Max0(AddS(h, kRingStep)));
        // ORIGINAL-BUG: 0x3d84ec: i <= rings, unsigned: no end when rings is 0xffffffff (a rise of -0.2).
        if (i == rings) break;
    }
    AddPoint(mesh, centre.x, centre.y, AddS(centre.z, rise)); // the apex
    AddBottom(mesh, centre);

    // The hip strips: down each corner from the apex, two runs of steps + 1 position pairs, inset a tenth from the
    // side's ends, stopping a quarter short of the apex.
    const Point3 top = {centre.x, centre.y, AddS(centre.z, h)};
    uint32_t stripCounts[8][2];
    for (uint32_t e = 0; e < 8; ++e) {
        const float *c0 = corners[e], *c1 = corners[(e + 1) & 7];
        const Point3 p0 = {AddS(centre.x, c0[0]), AddS(centre.y, c0[1]), centre.z};
        const Point3 p1 = {AddS(centre.x, c1[0]), AddS(centre.y, c1[1]), centre.z};
        // The side's z is kept as the difference of the two equal heights, not a literal 0: it is NaN for a NaN or
        // infinite centre z (and -0 when rounding down), which carries into the strips as in the original.
        const Point3 side = {SubS(p1.x, p0.x), SubS(p1.y, p0.y), SubS(centre.z, centre.z)};
        const Point3 up0 = {SubS(top.x, p0.x), SubS(top.y, p0.y), SubS(top.z, p0.z)};
        const Point3 up1 = {SubS(top.x, p1.x), SubS(top.y, p1.y), SubS(top.z, p1.z)};
        const float upLength = Sqrt(AddS(AddS(Square(up1.y), Square(up1.x)), Square(up1.z)));
        const float sideLength = Sqrt(AddS(AddS(Square(side.y), Square(side.x)), Square(side.z)));
        const Point3 inset = {MulS(side.x, kHipInset) / sideLength, MulS(side.y, kHipInset) / sideLength,
                              MulS(side.z, kHipInset) / sideLength};
        const Point3 q0 = {AddS(inset.x, p0.x), AddS(inset.y, p0.y), AddS(inset.z, centre.z)};
        const Point3 apexInset = {SubS(top.x, MulS(up1.x, kHipInset) / upLength),
                                  SubS(top.y, MulS(up1.y, kHipInset) / upLength),
                                  SubS(top.z, MulS(up1.z, kHipInset) / upLength)};
        const float reachUp = Sqrt(AddS(AddS(Square(SubS(apexInset.y, q0.y)), Square(SubS(apexInset.x, q0.x))),
                                        Square(SubS(apexInset.z, q0.z))));
        const float limit = SubS(reachUp, kHipGap) / upLength;
        const uint32_t steps = BiasRound(MulS(rise, mPitch));
        const float stepsF = FromUnsigned(steps);

        Point3 outer = p0, inner = q0;
        uint32_t k = 0;
        do {
            AddPoint(mesh, outer.x, outer.y, outer.z);
            AddPoint(mesh, inner.x, inner.y, inner.z);
            ++k;
            const float t = Min(limit, FromUnsigned(k) / stepsF);
            outer = {AddS(MulS(up0.x, t), p0.x), AddS(p0.y, MulS(up0.y, t)), AddS(centre.z, MulS(up0.z, t))};
            inner = {AddS(q0.x, MulS(up0.x, t)), AddS(q0.y, MulS(up0.y, t)), AddS(q0.z, MulS(up0.z, t))};
        } while (k <= steps);

        const Point3 r0 = {SubS(p1.x, inset.x), SubS(p1.y, inset.y), SubS(centre.z, inset.z)};
        Point3 near1 = r0, far1 = p1;
        k = 0;
        do {
            AddPoint(mesh, near1.x, near1.y, near1.z);
            AddPoint(mesh, far1.x, far1.y, far1.z);
            ++k;
            const float t = Min(limit, FromUnsigned(k) / stepsF);
            far1 = {AddS(MulS(up1.x, t), p1.x), AddS(p1.y, MulS(up1.y, t)), AddS(centre.z, MulS(up1.z, t))};
            near1 = {AddS(r0.x, MulS(up1.x, t)), AddS(r0.y, MulS(up1.y, t)), AddS(r0.z, MulS(up1.z, t))};
        } while (k <= steps);
        stripCounts[e][0] = stripCounts[e][1] = steps * 2 + 2;
    }
    AddTex(mesh, 0.0f, tile.t0);
    AddTex(mesh, MulS(tile.t0, kHalf), tile.t0);
    AddTex(mesh, MulS(tile.t0, 1.5f), 0.0f);
    AddTex(mesh, tile.t0, 0.0f);

    // The bands between the rings (the last ring to the apex), one normal per side.
    uint32_t subset = 0;
    const uint32_t apex = (rings + 1) * perRing;
    for (uint32_t ring = 0;; ++ring) {
        NameBand(mesh, ring, subset);
        const uint32_t ringStart = ring * perRing;
        uint32_t edgeStart = 0;
        for (uint32_t e = 0; e < 8; ++e) {
            const uint32_t n = along[e & 1];
            // along[] is BiasRound(...) + 1, so n wraps to 0 only for huge edge lengths (0 - 1 wraps unsigned).
            for (uint32_t k = 0; k < n - 1; ++k) {
                const uint32_t q = ringStart + edgeStart + 1 + k;
                const uint32_t t = (ringStart + edgeStart) * 4 + 2 + 4 * k;
                const uint32_t upper = ring == rings ? apex : perRing + q;
                const uint32_t corner[4] = {q - 1, q, upper, ring == rings ? upper : upper - 1};
                const uint32_t normal[4] = {e, e, e, e};
                const uint32_t tex[4] = {t - 2, t - 1, t, t + 1};
                AddQuad(mesh, corner, normal, tex);
            }
            edgeStart += n;
        }
        if (ring == rings) break;
    }

    // The fan under the eaves: a triangle per side from the centre, the down normal (index 8).
    Builder(mesh)->SetGroupName(roofdata::kLowerSubset);
    const uint32_t middle = apex + 1;
    uint32_t v = 0;
    for (uint32_t e = 0; e < 8; ++e) {
        const uint32_t first = v;
        v += along[e & 1];
        const uint32_t corner[3] = {middle, first, v - 1};
        AddTriangle(mesh, corner, 8, middle * 4);
    }

    // The octagonal roof's hip strips (not the pagoda's): quads up each run, the side's normal.
    if (mType == kOctagonType) {
        Builder(mesh)->SetGroupName(roofdata::kDiagonalStripSubset);
        uint32_t strip = middle + 1;
        for (uint32_t e = 0; e < 8; ++e) {
            uint32_t texTop = apex * 4 + 4;
            for (uint32_t side = 0; side < 2; ++side) {
                const uint32_t count = stripCounts[e][side];
                if (count != 2) {
                    const uint32_t texLow = apex * 4 + 1 + side;
                    const uint32_t texHigh = apex * 4 + 3 + side;
                    uint32_t at = strip + 3;
                    for (uint32_t pass = ((count - 3) >> 1) + 1; pass != 0; --pass, at += 2) {
                        const uint32_t corner[4] = {at - 3, at - 2, at, at - 1};
                        const uint32_t normal[4] = {e, e, e, e};
                        const uint32_t tex[4] = {texLow, texTop - 2, texHigh, texTop};
                        AddQuad(mesh, corner, normal, tex);
                    }
                }
                strip += count;
                texTop -= 1;
            }
        }
    }
    Builder(mesh)->Finish();
    if (heights) ::operator delete[](heights);
    if (unusedCurve) ::operator delete[](unusedCurve);
}

} // namespace nTSSG
