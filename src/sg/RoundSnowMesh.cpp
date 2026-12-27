// The round snow roofs' mesh writers (cConicalRoofSnow 0x3d6680, cDomeRoofSnow 0x3d7590, cOctogonalRoofSnow 0x3d9320;
// src/sg/SquareSnowRoofTypes.h; lane 261118h, scenegraph row LT3g4), called by their RebuildSnow
// (src/sg/RoundSnowFaces.cpp). Each writes rings of vertices up the roof's surface (a cone, a half sphere, an octagonal
// pyramid), every vertex lifted along its normal by the roof manager's noise (nothing on the first ring), with two
// texture coordinates; then the quads joining each ring to the next. The two rings below the first sit lower (0.25,
// 0.0875) so the snow's edge hangs over the eaves.
//
// Built for speed (/O2), as the originals; the SSE floats in the image's operand order (world/RoofMath.h), the noise's
// lift on the x87 at the thread's precision (misc/X87.h), cos, sin, sqrt and floor the CRT's on doubles.
#include "sg/SquareSnowRoofTypes.h"

#include "sg/RoofFaceHelpers.h"
#include "sg/RoofGlobals.h"
#include "sg/RoundRoofMath.h"
#include "sg/SgSystemService.h"

#include "game/vtable.h"
#include "ifaces/cIIndexedMeshBuilder.h"
#include "sg/cRoofManager.h"
#include "ifaces/cTSSGSystem.h"
#include "misc/ClassesRound3.h"
#include "misc/X87.h"
#include "numerics/PerlinNoise.h"
#include "world/RoofMath.h"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace nTSSG {

namespace {

using nGZNumerics::cIPerlinNoise;
using nGZSceneGraph::cIIndexedMeshBuilder;
using nTSWorld::roof::AddS;
using nTSWorld::roof::FromUnsigned;
using nTSWorld::roof::MulS;
using nTSWorld::roof::SubS;

using namespace roundroof; // the shared constants and arithmetic (src/sg/RoundRoofMath.h)

constexpr float kRingLift = 0.1125f;        // 0xdc1f28
constexpr float kRowScale = 5.0f;           // 0xda8654
constexpr double kNoiseScale = 0.25;        // 0xda03e0 (fmul / fadd dword: the float widened)
constexpr float kNoiseAmplitude = 1.0f, kNoiseGain = 0.5f;
constexpr int32_t kNoiseOctaves = 2;

ifaces::cIIndexedMeshBuilder *Builder(cIIndexedMeshBuilder *mesh) { return As<ifaces::cIIndexedMeshBuilder>(mesh); }

// The noise the roof manager holds (the SG system's slot 58, then its slot 11).
cIPerlinNoise *RoofNoise()
{
    void *manager = As<ifaces::cTSSGSystem>(GetCachedStateService())->GetRoofManager();
    return static_cast<cIRoofManager *>(manager)->GetNoise();
}

// The noise at (x, y, z) (asked on every ring), as the lift along the normal: n * 0.25 + 0.25 on the x87, none on the
// first ring.
float Lift(cIPerlinNoise *noise, uint32_t ring, float x, float y, float z)
{
    // receiver: cIPerlinNoise (the roof manager's): slot 13 Fractal3
    const float n = noise->Fractal3(x, y, z, kNoiseAmplitude, kNoiseGain, kNoiseOctaves);
    if (ring == 0) return 0.0f;
    return static_cast<float>(x87::Rounded(x87::Rounded(static_cast<double>(n) * kNoiseScale) + kNoiseScale));
}

// The next ring's height: one step up, not below zero, not above the top.
float NextHeight(float h, float top) { return Min(AddS(top, kRingLift), Max0(AddS(h, kRingStep))); }

// One vertex: its position, normal and two texture coordinate sets.
void EmitVertex(cIIndexedMeshBuilder *mesh, float (&position)[3], const float (&normal)[3], float s0, float t0,
                float s1, float t1)
{
    Builder(mesh)->AddPosition(position);
    Builder(mesh)->AddNormal(normal);
    float first[2] = {s0, t0}, second[2] = {s1, t1};
    Builder(mesh)->AddTexCoord(first, 0u);
    Builder(mesh)->AddTexCoord(second, 1u);
}

// One quad's group: the four corners as position, normal and both texture coordinate indices.
void EmitQuad(cIIndexedMeshBuilder *mesh, const uint32_t (&corner)[4])
{
    Builder(mesh)->MarkUnknown();
    for (uint32_t c : corner) Builder(mesh)->AddPositionIndex(c);
    for (uint32_t c : corner) Builder(mesh)->AddNormalIndex(c);
    for (uint32_t set = 0; set < 2; ++set)
        for (uint32_t c : corner) Builder(mesh)->AddTexCoordIndex(c, set);
    Builder(mesh)->CommitGroup();
}

// The conical's and dome's quads: `rings` bands of `count` around, each closing on its first column, each band under
// "subset0".
void EmitBands(cIIndexedMeshBuilder *mesh, uint32_t rings, uint32_t count)
{
    uint32_t base = 0;
    for (uint32_t band = 0; band < rings; ++band) {
        Builder(mesh)->SetGroupName(roofdata::kFirstSubset);
        for (uint32_t j = 0; j < count; ++j) {
            const bool last = j == count - 1;
            const uint32_t a = base + j, b = base + count + j;
            const uint32_t corner[4] = {a, last ? base : a + 1, last ? base + count : b + 1, b};
            EmitQuad(mesh, corner);
        }
        base += count;
    }
}

} // namespace

void cConicalRoofSnow::WriteConeSnowMesh(float r, float rise, cIIndexedMeshBuilder *mesh, RoundSnowCentre centre,
                                     uint32_t count)
{
    cIPerlinNoise *noise = RoofNoise();
    Builder(mesh)->Reset(false);
    const uint32_t rings = BiasRound(rise / kRingStep);
    const float segments = FromUnsigned(count);
    float h = kRingLift;
    for (uint32_t i = 0; i < rings + 3; ++i) {
        float z = AddS(centre.z, h);
        if (i < 2) z = AddS(z, kSkirt[i]);
        const float pitch = mPitch; // this + 0x44, read again for every ring
        const float radius = SubS(rise, h) / pitch;
        const float uStep = MulS(radius, kTurn) / segments;
        if (count) {
            const float v = MulS(h, kRowScale);
            const float slope = r / rise;
            const float angleStep = kTurn / segments;
            const float slope2 = MulS(slope, slope);
            float angle = 0.0f;
            for (uint32_t j = 0; j < count; ++j) {
                const float c = Cos(angle), s = Sin(angle);
                const float x = MulS(c, radius), y = MulS(s, radius);
                const float d = Lift(noise, i, x, y, z);
                const float inv = kOne / Sqrt(AddS(AddS(MulS(s, s), MulS(c, c)), slope2));
                const float normal[3] = {MulS(inv, c), MulS(inv, s), MulS(slope, inv)};
                float position[3] = {AddS(AddS(x, centre.x), MulS(normal[0], d)),
                                     AddS(AddS(y, centre.y), MulS(normal[1], d)), AddS(z, MulS(normal[2], d))};
                EmitVertex(mesh, position, normal, Negate(s), c, MulS(FromUnsigned(j), uStep), v);
                angle = AddS(angleStep, angle);
            }
        }
        if (i > 1) h = NextHeight(h, rise);
    }
    EmitBands(mesh, rings + 2, count);
    Builder(mesh)->Finish();
}

void cDomeRoofSnow::WriteDomeSnowMesh(float r, cIIndexedMeshBuilder *mesh, RoundSnowCentre centre, uint32_t count)
{
    cIPerlinNoise *noise = RoofNoise();
    Builder(mesh)->Reset(false);
    const uint32_t rings = BiasRound(r / kRingStep);
    const float thetaStep = kQuarterTurn / FromUnsigned(rings);
    const float girth = MulS(r, kTurn);
    const float segments = FromUnsigned(count);
    float theta = kQuarterTurn; // from the top (the first rings at the eaves, theta still a quarter turn)
    for (uint32_t i = 0; i < rings + 3; ++i) {
        const float ct = Cos(theta);
        float z = AddS(AddS(MulS(ct, r), centre.z), kRingLift);
        if (i < 2) z = AddS(z, kSkirt[i]);
        const float st = Sin(theta);
        const float uStep = MulS(girth, st) / segments;
        if (count) {
            const float ct2 = MulS(ct, ct);
            const float v = FromUnsigned(i);
            const float phiStep = kTurn / segments;
            float phi = 0.0f;
            for (uint32_t j = 0; j < count; ++j) {
                const float sp = Sin(phi);
                const float y = MulS(MulS(sp, r), st);
                const float cp = Cos(phi);
                const float x = MulS(MulS(cp, r), st);
                const float d = Lift(noise, i, x, y, z);
                const float a = MulS(cp, st), b = MulS(sp, st);
                const float inv = kOne / Sqrt(AddS(AddS(MulS(b, b), MulS(a, a)), ct2));
                const float normal[3] = {MulS(inv, a), MulS(inv, b), MulS(inv, ct)};
                float position[3] = {AddS(AddS(centre.x, x), MulS(normal[0], d)),
                                     AddS(AddS(centre.y, y), MulS(normal[1], d)), AddS(z, MulS(normal[2], d))};
                EmitVertex(mesh, position, normal, Negate(sp), cp, MulS(FromUnsigned(j), uStep), v);
                phi = AddS(phiStep, phi);
            }
        }
        if (i > 1) theta = SubS(theta, thetaStep);
    }
    EmitBands(mesh, rings + 2, count);
    Builder(mesh)->Finish();
}

void cOctogonalRoofSnow::WriteOctagonSnowMesh(float rise, float spanLess, cIIndexedMeshBuilder *mesh, RoundSnowCentre centre)
{
    const uint32_t rings = BiasRound(rise / kRingStep);
    // The octagon in the span's square: corners cut by a third of the span (floored), pushed out half a unit.
    const float cut = static_cast<float>(std::floor(static_cast<double>(spanLess / kThird)));
    const float a = MulS(spanLess, kHalf);
    const float b = MulS(SubS(spanLess, AddS(cut, cut)), kHalf);
    const float reach = Sqrt(AddS(MulS(a, a), MulS(b, b)));
    const float grow = AddS(reach, kHalf) / reach;
    const float ax = MulS(grow, a), bx = MulS(grow, b);
    const float corners[8][2] = {{bx, Negate(ax)},         {ax, Negate(bx)},         {ax, bx},
                                 {bx, ax},                 {Negate(bx), ax},         {Negate(ax), bx},
                                 {Negate(ax), Negate(bx)}, {Negate(bx), Negate(ax)}};
    // The vertices along the even (cut, diagonal) edges and the odd (straight) ones: each length rounded, plus one.
    uint32_t along[2];
    along[0] = BiasRound(Sqrt(AddS(Square(SubS(Negate(bx), Negate(ax))), Square(SubS(ax, bx))))) + 1;
    along[1] = BiasRound(Sqrt(AddS(Square(SubS(bx, Negate(bx))), Square(SubS(ax, ax))))) + 1;
    const uint32_t perRing = (along[0] + along[1]) * 4;

    cIPerlinNoise *noise = RoofNoise();
    Builder(mesh)->Reset(false);
    float h = kRingStep;
    for (uint32_t i = 0;; ++i) {
        float z = AddS(centre.z, h);
        if (i < 2) z = AddS(z, kSkirt[i]);
        const float scale = i <= 1 ? kOne : SubS(kOne, FromUnsigned(i - 2) / FromUnsigned(rings - 1));
        for (uint32_t e = 0; e < 8; ++e) {
            const float p0[2] = {MulS(scale, corners[e][0]), MulS(scale, corners[e][1])};
            const float p1[2] = {MulS(scale, corners[(e + 1) & 7][0]), MulS(scale, corners[(e + 1) & 7][1])};
            const uint32_t n = along[e & 1];
            const float length = Sqrt(AddS(Square(SubS(p1[1], p0[1])), Square(SubS(p1[0], p0[0]))));
            if (!n) continue;
            const float slope = spanLess / rise;
            const float slope2 = MulS(slope, slope);
            const float v = MulS(h, kRowScale);
            float left = length;
            for (uint32_t k = 0; k < n; ++k) {
                const float w = SubS(kOne, left / length);
                const float w0 = SubS(kOne, w);
                const float x = AddS(MulS(p0[0], w0), MulS(p1[0], w));
                const float y = AddS(MulS(p0[1], w0), MulS(p1[1], w));
                const float d = Lift(noise, i, x, y, z);
                const float inv = kOne / Sqrt(AddS(AddS(MulS(x, x), MulS(y, y)), slope2));
                const float normal[3] = {MulS(inv, x), MulS(inv, y), MulS(inv, slope)};
                float position[3] = {AddS(MulS(normal[0], d), AddS(centre.x, x)),
                                     AddS(MulS(normal[1], d), AddS(centre.y, y)), AddS(z, MulS(normal[2], d))};
                EmitVertex(mesh, position, normal, Negate(normal[1]), normal[0], left, v);
                left = Max0(SubS(left, kOne));
            }
        }
        if (i > 1) h = NextHeight(h, rise);
        // ORIGINAL-BUG: i <= rings, unsigned: no end when rings is 0xffffffff (a rise of -0.2).
        if (i == rings) break;
    }
    float apex[3] = {centre.x, centre.y, AddS(centre.z, rise)};
    Builder(mesh)->AddPosition(apex);

    Builder(mesh)->SetGroupName("subset");
    uint32_t ringBase = 0;
    for (uint32_t ring = 0;; ++ring) {
        uint32_t edgeBase = 0;
        for (uint32_t e = 0; e < 8; ++e) {
            const uint32_t n = along[e & 1];
            uint32_t q = ringBase + edgeBase + 1;
            // along[] is BiasRound(...) + 1, so n wraps to 0 only for huge edge lengths (0 - 1 wraps unsigned).
            for (uint32_t k = 0; k < n - 1; ++k, ++q) {
                // The ring above (the apex for the last ring); the upper corner before q on the same edge.
                const uint32_t upper = ring != rings ? perRing + q : (rings + 1) * perRing;
                const uint32_t corner[4] = {q - 1, q, upper, ring == rings ? upper : upper - 1};
                EmitQuad(mesh, corner);
            }
            edgeBase += n;
        }
        ringBase += perRing;
        if (ring == rings) break;
    }
    Builder(mesh)->Finish();
}

} // namespace nTSSG
