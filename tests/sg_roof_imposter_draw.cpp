// The lot imposter's roof drawing entry 0x400d60 DrawRoof (scenegraph row LT2a2d L6, src/sg/RoofImposterMeshDraw.cpp),
// the original against ours, called directly on the fixture's roof object (tests/sg_base_roof_fixture.h, gRoofObject),
// a mesh builder face and a group name.
//
// fakes: cIIndexedMeshBuilder, tRoofObject; the twenty shell writers (src/sg/RoofImposterMesh.h) and
// worldheights::GroundHeightAt 0x7e4680 stood in on both sides
//
// Each writer's stand-in logs its own id, the roof object and the face, so a kind reaching the wrong writer (or none)
// shows. The face's slots 0 Reset, 1 Finish, 2 SetTransform (the transform's thirteen words) and 27 SetGroupName log
// in the same ordered log; GroundHeightAt logs the point (it must be the roof's +8) and answers a drawn double (nice,
// where adding 0.275 rounds either way to a float, huge, tiny, NaN, infinite). The roof's kind (+0x20) is every value
// from -1 to 0x17 (0 / 1 and 0x16 / 0x17 the jump table's edges) or a wild word; its other words are drawn. Any call may
// throw (a drawn call number): DrawRoof has no unwind work, so a throw must leave the remaining calls unmade on both
// sides. At the game's float mode only (53-bit, round to nearest).
#include "code_patch.h"
#include "difftest.h"
#include "sg_base_roof_fixture.h"

#include "sg/RoofImposterMesh.h"
#include "world/WorldHeights.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <random>

namespace sgroofdraw {
namespace {

using namespace sgroof;
using Mesh = nGZSceneGraph::cIIndexedMeshBuilder;
using Roof = nTSWorld::tRoofObject;
using DrawFn = void(__cdecl *)(const void *, Mesh *, const char *);

constexpr uint32_t evSlot = 0x2d00, evWriter = 0x2e00, evGround = 0x2f00, evThrow = 0x2f42;
constexpr unsigned kWriters = 20;

uint32_t gCalls = 0, gThrowAt = 0, gWriterHits[kWriters] = {};
double gGround = 0.0;
char gName[16];

void Tick(uint32_t what)
{
    ++gCalls;
    if (gCalls == gThrowAt) {
        Ev(evThrow), Ev(what);
        throw int(0x5eed0000 + what);
    }
}

// ---- the face ----
void __fastcall SlotReset(Face *self, void *, uint32_t v)
{
    Ev(evSlot + 0), Ev(Norm(P(self))), Ev(v & 0xff);
    Tick(0);
}
void __fastcall SlotFinish(Face *self, void *)
{
    Ev(evSlot + 1), Ev(Norm(P(self)));
    Tick(1);
}
void __fastcall SlotTransform(Face *self, void *, const uint32_t *t)
{
    Ev(evSlot + 2), Ev(Norm(P(self)));
    for (unsigned i = 0; i < 13; ++i) Ev(t[i]);
    Tick(2);
}
void __fastcall SlotGroupName(Face *self, void *, const char *name)
{
    Ev(evSlot + 27), Ev(Norm(P(self))), Ev(Norm(P(name)));
    Tick(27);
}

// ---- the stand-ins ----
template <unsigned Id> void __cdecl StandWriter(const void *roof, Mesh *mesh)
{
    Ev(evWriter + Id), Ev(Norm(P(roof))), Ev(Norm(P(mesh)));
    ++gWriterHits[Id];
    Tick(0x100 + Id);
}

double __cdecl StandGround(const nTSWorld::WorldPoint *p)
{
    uint32_t w[3];
    std::memcpy(w, p, sizeof w);
    Ev(evGround), Ev(Norm(P(p))), Ev(w[0]), Ev(w[1]), Ev(w[2]);
    Tick(0x200);
    return gGround;
}

double DrawGround(std::mt19937 &g)
{
    switch (g() % 8) {
    case 0: return std::numeric_limits<double>::quiet_NaN();
    case 1: return (g() % 2 ? 1 : -1) * std::numeric_limits<double>::infinity();
    case 2: return std::ldexp(double(g()), int(g() % 200)); // huge (a float's overflow included)
    case 3: return std::ldexp(double(g()), -int(g() % 200)); // tiny
    case 4: { // a double whose sum with 0.275 lies near a float's halfway point: both roundings
        const float base = float(int32_t(g() % 4000) - 2000) * 0.125f;
        const float next = std::nextafter(base, 1e9f);
        return (double(base) + double(next)) / 2.0 - 0.275 + std::ldexp(double(int32_t(g() % 5) - 2), -40);
    }
    default: return double(int32_t(g() % 20000) - 10000) * 0.01;
    }
}

} // namespace
} // namespace sgroofdraw

DIFF_TEST(ImposterRoof_DrawRoof, 0x400d60)
{
    using namespace sgroofdraw;
    using namespace nTSSG::ImposterRoof;
    // Writer ids by the kind they serve (DrawRoof's switch): 0 half gable ... 19 the diagonal pagoda half gable.
    shape::StandIn w0(0x3fc930u, &DrawHalfGable, &StandWriter<0>);
    shape::StandIn w1(0x3fcda0u, &DrawHalfHipped, &StandWriter<1>);
    shape::StandIn w2(0x3fc400u, &DrawGable, &StandWriter<2>);
    shape::StandIn w3(0x3fe400u, &DrawHipped, &StandWriter<3>);
    shape::StandIn w4(0x3ff530u, &DrawMansard, &StandWriter<4>);
    shape::StandIn w5(0x3f8bd0u, &DrawConical, &StandWriter<5>);
    shape::StandIn w6(0x3fdfe0u, &DrawDome, &StandWriter<6>);
    shape::StandIn w7(0x3ff980u, &DrawOctogonal, &StandWriter<7>);
    shape::StandIn w8(0x3f8f50u, &DrawDiagonalGable, &StandWriter<8>);
    shape::StandIn w9(0x3faa20u, &DrawDiagonalHipped, &StandWriter<9>);
    shape::StandIn w10(0x3f94a0u, &DrawDiagonalHalfGable, &StandWriter<10>);
    shape::StandIn w11(0x3f98e0u, &DrawDiagonalHalfHipped, &StandWriter<11>);
    shape::StandIn w12(0x3fc8b0u, &DrawFlat, &StandWriter<12>);
    shape::StandIn w13(0x400880u, &DrawPagodaHipped, &StandWriter<13>);
    shape::StandIn w14(0x3ffe20u, &DrawPagodaGable, &StandWriter<14>);
    shape::StandIn w15(0x400350u, &DrawPagodaHalfGable, &StandWriter<15>);
    shape::StandIn w16(0x3fbeb0u, &DrawDiagPagodaHipped, &StandWriter<16>);
    shape::StandIn w17(0x3fb1b0u, &DrawDiagPagodaGable, &StandWriter<17>);
    shape::StandIn w18(0x3fb7f0u, &DrawDiagPagodaHalfGable, &StandWriter<18>);
    shape::StandIn ground(0x7e4680u, &worldheights::GroundHeightAt, &StandGround);
    // 0x3feac0 DrawFlatBox is DrawFlat's, never DrawRoof's: id 19 stays unused (a call to it would show).
    shape::StandIn w19(0x3feac0u, &DrawFlatBox, &StandWriter<19>);
    const DrawFn orig = ctx.Original<DrawFn>(0x400d60);
    uint32_t kinds[0x19] = {}, reached[kWriters] = {}, wild = 0, thrown = 0, completed = 0, groundKinds = 0;
    svcfx::gEv.reserve(1 << 12);
    for (uint32_t seed = 0; seed < 2400; ++seed) {
        svcfx::Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            gFaceVT[0] = reinterpret_cast<void *>(&SlotReset);
            gFaceVT[1] = reinterpret_cast<void *>(&SlotFinish);
            gFaceVT[2] = reinterpret_cast<void *>(&SlotTransform);
            gFaceVT[27] = reinterpret_cast<void *>(&SlotGroupName);
            svcfx::AddRange(gName, sizeof gName, 0x750000);
            std::mt19937 g(seed * 2654435761u + 0x400d60u);
            for (uint32_t off = 4; off < sizeof gRoofObject; off += 4) {
                const uint32_t w = uint32_t(g());
                std::memcpy(gRoofObject + off, &w, 4);
            }
            const uint32_t vt = P(gRoofObjectVT);
            std::memcpy(gRoofObject, &vt, 4);
            // The first corner: nice mostly, any word sometimes.
            if (g() % 4) {
                PutFloat(gRoofObject, 0x08, float(int32_t(g() % 128)) * 0.5f);
                PutFloat(gRoofObject, 0x0c, float(int32_t(g() % 128)) * 0.5f);
                const uint32_t level = g() % 6;
                std::memcpy(gRoofObject + 0x10, &level, 4);
            }
            const uint32_t kindClass = g() % 26;
            const int32_t kind = kindClass < 25 ? int32_t(kindClass) - 1 : int32_t(g() | 0x100);
            std::memcpy(gRoofObject + 0x20, &kind, 4);
            gGround = DrawGround(g);
            for (unsigned i = 0; i < sizeof gName; ++i) gName[i] = char('a' + g() % 26);
            gName[sizeof gName - 1] = 0;
            Face *mesh = &gFaces[g() % 4];
            gThrowAt = g() % 4 == 0 ? 1 + g() % 7 : 0;
            gCalls = 0;
            std::memset(gWriterHits, 0, sizeof gWriterHits);
            ctx.Mark(side ? "ours" : "original");
            uint32_t caught = 0;
            try {
                if (side == 0) orig(gRoofObject, reinterpret_cast<Mesh *>(mesh), gName);
                else DrawRoof(reinterpret_cast<const Roof *>(gRoofObject), reinterpret_cast<Mesh *>(mesh), gName);
            } catch (int e) {
                caught = uint32_t(e);
            }
            if (side == 0) {
                for (unsigned i = 0; i < kWriters; ++i) reached[i] += gWriterHits[i];
                if (kindClass < 25) ++kinds[kindClass];
                else ++wild;
                if (gThrowAt) ++(caught ? thrown : completed);
                groundKinds += std::isnan(gGround);
            }
            svcfx::Blob out = svcfx::gEv;
            out.push_back(0xeeee), out.push_back(caught), out.push_back(gCalls);
            for (uint32_t off = 4; off < sizeof gRoofObject; off += 4) { // the roof untouched
                uint32_t w;
                std::memcpy(&w, gRoofObject + off, 4);
                out.push_back(w);
            }
            for (unsigned i = 0; i < sizeof gName; ++i) out.push_back(uint8_t(gName[i]));
            svcfx::CaptureFakes(out);
            outcome[side] = out;
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "draw roof", seed)) return;
    }
    for (unsigned i = 0; i + 1 < kWriters; ++i)
        if (reached[i] < 40) ctx.Fail("path: writer %u reached %u times (under 40)", i, reached[i]);
    for (unsigned k = 0; k < 0x19; ++k)
        if (kinds[k] < 40) ctx.Fail("path: kind %d hit %u times (under 40)", int(k) - 1, kinds[k]);
    if (wild < 40) ctx.Fail("path: a wild kind hit %u times (under 40)", wild);
    if (thrown < 100 || completed < 20) ctx.Fail("path: throws taken %u, past the end %u", thrown, completed);
    if (groundKinds < 40) ctx.Fail("path: a NaN ground height %u times (under 40)", groundKinds);
}
