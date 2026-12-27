// Narrowing (lane 261210g): the conical's and dome's group name ("subset0") is a constant literal in src/sg/RoofGlobals.h
// (roofdata::kFirstSubset), so SetGroupName logs the string characters rather than comparing pointer identity against the
// image's .rdata string 0xdb30fc.
//
// The round snow roofs' mesh writers (scenegraph row LT3g4; src/sg/RoundSnowMesh.cpp): cConicalRoofSnow 0x3d6680,
// cDomeRoofSnow 0x3d7590 and cOctogonalRoofSnow 0x3d9320, called directly (thiscall, the centre by value) on the
// fixture's roof block (tests/sg_base_roof_fixture.h), the original against ours. Their RebuildSnow callers reach ours
// through tests/sg_snow_roof_top_faces3.cpp (the writers stood in for there, both sides).
//
// fakes: cIIndexedMeshBuilder, cIPerlinNoise, cRoofManager, cTSSGSystem, cIGZCOM
//
// Every mesh slot the writers call (0 Reset, 1 Finish, 9 AddPosition, 10 AddNormal, 11 AddTexCoord, 27 SetGroupName,
// 28 MarkUnknown, 29 CommitGroup, 35 / 36 / 37 the indices) and the noise's slot 13 log into one ordered log (floats as
// bits; the group name's text); any call may throw (a drawn call
// number), and a run that reaches the call cap throws too (the writers' loops have no end for some inputs: the
// octagonal's ring count 0xffffffff, NaN ring counts). After a call, the roof's pitch (this + 0x44, which the conical
// reads again for every ring) may change. The radius, rise, span and centre are drawn nice, wide, tiny, zero, negative,
// NaN (pairs of different payloads) and infinite; the segment counts 0, 1, 2, 47, 48, 49 and large; at the five x87
// modes. operator new (the image's and ours) is counted and may fail: none of the writers allocates (the octagonal's
// cRZString "subset" holds its text in place), so the failures are never reached (a counter says so).
#include "difftest.h"
#include "code_patch.h"
#include "free_recorder.h"
#include "sg_base_roof_fixture.h"

#include "sg/SquareSnowRoofTypes.h"

#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <windows.h>
#include <xmmintrin.h>

namespace sgroof {
namespace {

using Mesh = nGZSceneGraph::cIIndexedMeshBuilder;

constexpr uint32_t evMesh = 0x1b00, evNoise = 0x1b40, evNew = 0x1b41, evThrow = 0x1b42;
constexpr uint32_t kCallCap = 20000;

// ======== the float modes ========

struct Rounding {
    unsigned savedX87 = 0, savedSse = 0;
    unsigned mxcsr = 0;
    explicit Rounding(unsigned rc)
    {
        mxcsr = _mm_getcsr();
        __control87_2(0, 0, &savedX87, &savedSse);
        unsigned x87, sse;
        __control87_2(rc, _MCW_RC, &x87, &sse);
    }
    ~Rounding()
    {
        unsigned x87;
        __control87_2(savedX87, _MCW_RC, &x87, nullptr);
        _mm_setcsr(mxcsr);
    }
    Rounding(const Rounding &) = delete;
    Rounding &operator=(const Rounding &) = delete;
};

struct FloatMode {
    difftest::X87Pc precision;
    unsigned rounding;
    const char *name;
};
constexpr FloatMode kModes[5] = {
    {difftest::X87Pc::Bits53, _RC_NEAR, "53-bit nearest"}, {difftest::X87Pc::Bits24, _RC_NEAR, "24-bit nearest"},
    {difftest::X87Pc::Bits53, _RC_DOWN, "53-bit down"},    {difftest::X87Pc::Bits53, _RC_UP, "53-bit up"},
    {difftest::X87Pc::Bits53, _RC_CHOP, "53-bit chop"},
};

// ======== the fakes ========

struct NoiseObject {
    void **vt;
    uint32_t words[3];
};
NoiseObject gNoise;
void *gNoiseVT[16];

uint32_t gSeed = 0, gCalls = 0, gNoiseCalls = 0, gThrowAt = 0, gChanges = 0, gNews = 0, gFailAt = 0;
uint32_t gPitchChanges = 0, gNames = 0, gFinishes = 0;
bool gChangePitch = false, gArmed = false;
DWORD gThread = 0;

float FloatOf(uint32_t b)
{
    float f;
    std::memcpy(&f, &b, 4);
    return f;
}

// A pitch a call may leave (the conical reads it again for the next ring): NaN payloads, zeros, infinities, negative,
// nice.
float PitchAnswer(uint32_t h)
{
    switch (h % 10) {
    case 0: return FloatOf(0x7fc00000u | (h >> 9 & 0x3fffffu) | (h << 23 & 0x80000000u));
    case 1: return h >> 8 & 1 ? 0.0f : -0.0f;
    case 2: return h >> 8 & 1 ? INFINITY : -INFINITY;
    case 3: return -float(h >> 8 & 0xff) * 0.0625f;
    default: return float(1 + (h >> 8 & 0xff)) * 0.0625f;
    }
}

// A call counted: the drawn one throws, the cap throws; then the pitch may change.
void Tick(uint32_t what)
{
    ++gCalls;
    if (gCalls == gThrowAt) {
        Ev(evThrow), Ev(what);
        throw int(0x5eed0000 + what);
    }
    if (gCalls >= kCallCap) throw int(0xcafe);
    if (!gChangePitch) return;
    const uint32_t h = Mix(gSeed ^ 0x44u ^ what, gChanges++);
    if (h % 5 == 0) PutFloat(gBigRoof, 0x44, PitchAnswer(h >> 4)), ++gPitchChanges;
}

void __fastcall MeshReset(Face *self, void *, uint32_t v)
{
    Ev(evMesh + 0), Ev(Norm(P(self))), Ev(v);
    Tick(0);
}
template <unsigned Slot> void __fastcall MeshPlain(Face *self, void *)
{
    Ev(evMesh + Slot), Ev(Norm(P(self)));
    if (Slot == 1) ++gFinishes;
    Tick(Slot);
}
template <unsigned Slot> void __fastcall MeshVector(Face *self, void *, const float *p)
{
    Ev(evMesh + Slot), Ev(Norm(P(self))), Ev(Bits(p[0])), Ev(Bits(p[1])), Ev(Bits(p[2]));
    Tick(Slot);
}
void __fastcall MeshTexCoord(Face *self, void *, const float *p, uint32_t set)
{
    Ev(evMesh + 11), Ev(Norm(P(self))), Ev(Bits(p[0])), Ev(Bits(p[1])), Ev(set);
    Tick(11);
}
// The name's text (to 16 characters; ours is a literal in the source, the original's a string in the image).
void __fastcall MeshGroupName(Face *self, void *, const char *name)
{
    Ev(evMesh + 27), Ev(Norm(P(self)));
    uint32_t n = 0;
    while (n < 16 && name[n]) Ev(uint32_t(uint8_t(name[n++])));
    Ev(n);
    ++gNames;
    Tick(27);
}
template <unsigned Slot> void __fastcall MeshIndex(Face *self, void *, uint32_t v)
{
    Ev(evMesh + Slot), Ev(Norm(P(self))), Ev(v);
    Tick(Slot);
}
void __fastcall MeshTexIndex(Face *self, void *, uint32_t v, uint32_t set)
{
    Ev(evMesh + 37), Ev(Norm(P(self))), Ev(v), Ev(set);
    Tick(37);
}

float NoiseAnswer(uint32_t h)
{
    switch (h % 16) {
    case 0: return FloatOf(0x7fc00000u | (h >> 9 & 0x3fffffu) | (h << 23 & 0x80000000u)); // a quiet NaN's payload
    case 1: return -0.0f;
    case 2: return 0.0f;
    case 3:
    case 4: return -1.0f;
    case 5: return h >> 8 & 1 ? INFINITY : -INFINITY;
    case 6: return FloatOf((h >> 4 & 0x7fffffu) | (h << 24 & 0x80000000u)); // denormal
    case 7: return FloatOf((h >> 4 & 0x7fffffu) | ((100u + (h >> 27)) << 23));
    default: return float(int32_t(h >> 8 & 0xffff) - 0x8000) / 32768.0f;
    }
}

// The noise's slot 13 (thiscall, six arguments, the float in st0).
float __fastcall StandFractal3(void *self, void *, float x, float y, float z, float amplitude, float gain, int32_t octaves)
{
    Ev(evNoise), Ev(Norm(P(self))), Ev(Bits(x)), Ev(Bits(y)), Ev(Bits(z)), Ev(Bits(amplitude)), Ev(Bits(gain));
    Ev(uint32_t(octaves));
    const float n = NoiseAnswer(Mix(gSeed ^ 0x98d260u, gNoiseCalls++));
    Tick(0x40 + 13);
    return n;
}

// The roof manager's slot 11: the noise object.
uint32_t NoiseLookup(svcfx::Obj *, uint32_t *) { return P(&gNoise); }

// operator new (the image's and ours): logs each size, fails allocation gFailAt.
void *__cdecl NewStub(size_t n)
{
    if (gArmed && GetCurrentThreadId() == gThread && !difftest::InsideNotCounted()) {
        ++gNews;
        Ev(evNew), Ev(uint32_t(n));
        if (gNews == gFailAt) throw std::bad_alloc();
    }
    void *p = std::malloc(n ? n : 1);
    if (!p) throw std::bad_alloc();
    return p;
}

// ======== the draws ========

enum Kind : unsigned { kNice, kWide, kTiny, kZero, kNegative, kNaN, kInfinite, kKinds };
const char *const kKindNames[kKinds] = {"nice", "wide", "tiny", "zero", "negative", "NaN", "infinite"};

float QuietOrSignallingNaN(std::mt19937 &g)
{
    const uint32_t w = g() % 4 ? (uint32_t(g()) & 0x803fffffu) | 0x7fc00000u : (uint32_t(g()) & 0x803fffffu) | 0x7f800001u;
    return FloatOf(w);
}

// A value of a kind: nice (a fifth-unit grid, or its ulp neighbours, to `nice`), wide, tiny (denormal), zero (either
// sign), negative, NaN, infinite.
float Draw(std::mt19937 &g, Kind k, float nice)
{
    switch (k) {
    case kNice: {
        const float v = float(g() % uint32_t(nice * 5.0f + 1.0f)) * 0.2f;
        if (g() % 3) return v;
        return FloatOf(Bits(v) + uint32_t(g() % 5) - 2u * (Bits(v) > 2u));
    }
    case kWide: return FloatOf((g() & 0x007fffffu) | (uint32_t(127 - 40 + g() % 80) << 23));
    case kTiny: return FloatOf((g() & 0x80000000u) | (1 + g() % 0x7fffffu));
    case kZero: return g() % 2 ? 0.0f : -0.0f;
    case kNegative: return -float(1 + g() % 40) * (g() % 2 ? 0.2f : 0.0371f);
    case kNaN: return QuietOrSignallingNaN(g);
    default: return g() % 2 ? INFINITY : -INFINITY;
    }
}

// A segment count: 0, 1, 2, 47, 48, 49 or large (to 2^32 - 1).
constexpr unsigned kCountClasses = 7;
const char *const kCountNames[kCountClasses] = {"0", "1", "2", "47", "48", "49", "large"};
uint32_t DrawCount(std::mt19937 &g, unsigned c)
{
    static const uint32_t kCounts[6] = {0, 1, 2, 47, 48, 49};
    if (c < 6) return kCounts[c];
    switch (g() % 4) {
    case 0: return 0xffffffffu;
    case 1: return 0x80000000u + g() % 3;
    default: return 50 + g() % 2000;
    }
}

// ======== the run ========

enum Writer : unsigned { kConical, kDome, kOctogonal };

struct Centre {
    float x, y, z;
};
using ConicalFn = void(__thiscall *)(void *, float, float, Mesh *, Centre, uint32_t);
using DomeFn = void(__thiscall *)(void *, float, Mesh *, Centre, uint32_t);
using OctogonalFn = void(__thiscall *)(void *, float, float, Mesh *, Centre);

struct WriterCase {
    const char *name;
    uint32_t rva, vtable;
    Writer writer;
};

void SetFaceSlots()
{
    gFaceVT[0] = reinterpret_cast<void *>(&MeshReset);
    gFaceVT[1] = reinterpret_cast<void *>(&MeshPlain<1>);
    gFaceVT[9] = reinterpret_cast<void *>(&MeshVector<9>);
    gFaceVT[10] = reinterpret_cast<void *>(&MeshVector<10>);
    gFaceVT[11] = reinterpret_cast<void *>(&MeshTexCoord);
    gFaceVT[27] = reinterpret_cast<void *>(&MeshGroupName);
    gFaceVT[28] = reinterpret_cast<void *>(&MeshPlain<28>);
    gFaceVT[29] = reinterpret_cast<void *>(&MeshPlain<29>);
    gFaceVT[35] = reinterpret_cast<void *>(&MeshIndex<35>);
    gFaceVT[36] = reinterpret_cast<void *>(&MeshIndex<36>);
    gFaceVT[37] = reinterpret_cast<void *>(&MeshTexIndex);
}

void RunWriter(difftest::Context &ctx, const WriterCase &c)
{
    Cells cells;
    svcfx::gEv.reserve(1 << 19);
    shape::CodePatch imageNew(0x824632u, reinterpret_cast<const void *>(&NewStub));
    shape::CodePatch ourNew(reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                            reinterpret_cast<const void *>(&NewStub));
    gThread = GetCurrentThreadId();
    uint32_t kinds[2][kKinds] = {}, counts[kCountClasses] = {}, centreKinds[kKinds] = {}, nanPairs = 0, finished = 0,
             capped = 0, thrownAt = 0, unthrown = 0, cached[2] = {}, pitchChanged = 0, named = 0, endless = 0,
             flatRings = 0, failsArmed = 0, news = 0, perturbedFinished = 0;
    for (int mode = 0; mode < 5; ++mode) {
        difftest::X87Precision precision(kModes[mode].precision);
        Rounding rounding(kModes[mode].rounding);
        char label[96];
        std::snprintf(label, sizeof label, "%s at %s", c.name, kModes[mode].name);
        for (uint32_t seed = 0; seed < 400; ++seed) {
            const uint32_t draw = seed + uint32_t(mode) * 0x100000u;
            Blob outcome[2];
            for (int side = 0; side < 2; ++side) {
                BeginSide();
                SetFaceSlots();
                BeginBigRoof(c.vtable);
                gNoise.vt = gNoiseVT;
                gNoiseVT[13] = reinterpret_cast<void *>(&StandFractal3);
                svcfx::AddRange(&gNoise, sizeof gNoise, 0x900000);
                F(kMgr).Set(11, "", 0, &NoiseLookup);
                std::mt19937 g(draw * 2654435761u + c.rva);
                for (uint32_t off = 4; off < sizeof gBigRoof; off += 4) {
                    const uint32_t w = uint32_t(g());
                    std::memcpy(gBigRoof + off, &w, 4);
                }
                const uint32_t vt = P(gBigRoofVT);
                std::memcpy(gBigRoof, &vt, 4);
                PutFloat(gBigRoof, 0x44, g() % 4 ? Draw(g, kNice, 2.0f) : Draw(g, Kind(g() % kKinds), 2.0f));
                // The two main inputs (radius and rise; the dome's radius and the centre's z; the octagonal's rise
                // and span) and the count.
                const unsigned countClass = g() % kCountClasses;
                const uint32_t count = c.writer == kOctogonal ? 0u : DrawCount(g, countClass);
                Kind k0 = Kind(g() % kKinds), k1 = Kind(g() % kKinds);
                // Mostly a few rings, so the runs reach the bands.
                float a = g() % 3 ? Draw(g, kNice, 1.2f) : Draw(g, k0, 4.0f);
                float b = g() % 3 ? Draw(g, kNice, c.writer == kOctogonal ? 16.0f : 1.2f) : Draw(g, k1, 4.0f);
                const bool pair = g() % 8 == 0;
                if (pair) {
                    a = QuietOrSignallingNaN(g), b = QuietOrSignallingNaN(g);
                    k0 = k1 = kNaN;
                }
                Centre centre = {Draw(g, g() % 3 ? kNice : Kind(g() % kKinds), 20.0f),
                                 Draw(g, g() % 3 ? kNice : Kind(g() % kKinds), 20.0f),
                                 Draw(g, g() % 3 ? kNice : Kind(g() % kKinds), 4.0f)};
                const unsigned centreKind = g() % kKinds;
                if (g() % 2) (&centre.x)[g() % 3] = Draw(g, Kind(centreKind), 8.0f);
                // The ring count's input when no ring makes a call (no segments): a few rings only.
                const bool flat = c.writer != kOctogonal && count == 0;
                if (flat) (c.writer == kConical ? b : a) = float(int32_t(g() % 60) - 3) * 0.2f;
                // The octagonal's endless ring count (rise -0.2: the count 0xffffffff).
                const bool endlessRise = c.writer == kOctogonal && g() % 12 == 0;
                if (endlessRise) a = -0.2f;
                Face *mesh = &gFaces[1 + g() % 3];
                const bool viaCell = g() % 2;
                *GameAddress<void *>(kSgCell) = viaCell ? &F(kSys) : nullptr;
                gChangePitch = g() % 2, gSeed = uint32_t(g());
                gThrowAt = g() % 3 == 0 ? 1 + (g() % 4 ? g() % 400 : g() % 15000) : 0;
                gFailAt = g() % 4 == 0 ? 1 + g() % 3 : 0;
                gCalls = gNoiseCalls = gChanges = gNews = gPitchChanges = gNames = gFinishes = 0;
                ctx.Mark(side ? "ours" : "original");
                uint32_t thrown = 0;
                difftest::AllocationCounter heap;
                gArmed = true;
                try {
                    if (side == 0) {
                        if (c.writer == kConical) ctx.Original<ConicalFn>(c.rva)(gBigRoof, a, b, reinterpret_cast<Mesh *>(mesh), centre, count);
                        else if (c.writer == kDome) ctx.Original<DomeFn>(c.rva)(gBigRoof, a, reinterpret_cast<Mesh *>(mesh), centre, count);
                        else ctx.Original<OctogonalFn>(c.rva)(gBigRoof, a, b, reinterpret_cast<Mesh *>(mesh), centre);
                    } else {
                        const nTSSG::RoundSnowCentre ours = {centre.x, centre.y, centre.z};
                        if (c.writer == kConical)
                            reinterpret_cast<nTSSG::cConicalRoofSnow *>(gBigRoof)->WriteConeSnowMesh(a, b, reinterpret_cast<Mesh *>(mesh), ours, count);
                        else if (c.writer == kDome)
                            reinterpret_cast<nTSSG::cDomeRoofSnow *>(gBigRoof)->WriteDomeSnowMesh(a, reinterpret_cast<Mesh *>(mesh), ours, count);
                        else
                            reinterpret_cast<nTSSG::cOctogonalRoofSnow *>(gBigRoof)->WriteOctagonSnowMesh(a, b, reinterpret_cast<Mesh *>(mesh), ours);
                    }
                } catch (int e) {
                    thrown = uint32_t(e);
                } catch (const std::bad_alloc &) {
                    thrown = 0xba0;
                }
                gArmed = false;
                heap.Stop();
                if (side == 0) {
                    const bool done = gFinishes != 0;
                    ++kinds[0][k0], ++kinds[1][k1], ++centreKinds[centreKind];
                    if (c.writer != kOctogonal) ++counts[countClass];
                    nanPairs += pair && Bits(a) != Bits(b);
                    finished += done, capped += thrown == 0xcafe;
                    if (gThrowAt) ++(thrown && thrown != 0xcafe ? thrownAt : unthrown);
                    ++cached[viaCell];
                    pitchChanged += gPitchChanges != 0;
                    perturbedFinished += gPitchChanges != 0 && done;
                    named += gNames != 0, endless += endlessRise, flatRings += flat && done;
                    failsArmed += gFailAt != 0, news += gNews;
                }
                Blob out = svcfx::gEv;
                out.push_back(0xeeee), out.push_back(thrown), out.push_back(gCalls), out.push_back(gNoiseCalls);
                out.push_back(gNews), out.push_back(uint32_t(heap.Blocks())), out.push_back(uint32_t(heap.Allocations()));
                for (uint32_t off = 4; off < sizeof gBigRoof; off += 4) { // drawn data (the vtable word aside)
                    uint32_t w;
                    std::memcpy(&w, gBigRoof + off, 4);
                    out.push_back(w);
                }
                svcfx::CaptureFakes(out);
                outcome[side] = out;
            }
            ++ctx.cases;
            if (!svcfx::Same(ctx, outcome[0], outcome[1], label, seed)) return;
        }
    }
    const char *const inputNames[3][2] = {{"radius", "rise"}, {"radius", "span"}, {"rise", "span"}};
    for (int i = 0; i < 2; ++i) {
        if (c.writer == kDome && i == 1) continue; // the dome has one
        for (unsigned k = 0; k < kKinds; ++k)
            if (kinds[i][k] < 40)
                ctx.Fail("path: %s %s hit %u times (under 40)", inputNames[c.writer][i], kKindNames[k], kinds[i][k]);
    }
    for (unsigned k = 0; k < kKinds; ++k)
        if (centreKinds[k] < 40) ctx.Fail("path: a centre word %s hit %u times (under 40)", kKindNames[k], centreKinds[k]);
    if (c.writer != kOctogonal)
        for (unsigned k = 0; k < kCountClasses; ++k)
            if (counts[k] < 40) ctx.Fail("path: segment count %s hit %u times (under 40)", kCountNames[k], counts[k]);
    if (c.writer != kDome && nanPairs < 40) ctx.Fail("path: two different NaN inputs hit %u times (under 40)", nanPairs);
    if (finished < 40) ctx.Fail("path: runs to Finish %u (under 40)", finished);
    if (capped < 40) ctx.Fail("path: runs to the call cap %u (under 40)", capped);
    if (thrownAt < 40) ctx.Fail("path: a drawn throw reached %u times (under 40)", thrownAt);
    if (unthrown < 40) ctx.Fail("path: a drawn throw not reached %u times (under 40)", unthrown);
    for (int k = 0; k < 2; ++k)
        if (cached[k] < 40) ctx.Fail("path: the system cell %s hit %u times (under 40)", k ? "set" : "empty", cached[k]);
    if (pitchChanged < 40) ctx.Fail("path: a pitch changed by a call %u times (under 40)", pitchChanged);
    if (c.writer == kConical && perturbedFinished < 40)
        ctx.Fail("path: a run to Finish with the pitch changed %u times (under 40)", perturbedFinished);
    if (named < 40) ctx.Fail("path: runs reaching the group name %u (under 40)", named);
    if (c.writer == kOctogonal && endless < 40) ctx.Fail("path: the endless ring count hit %u times (under 40)", endless);
    if (c.writer != kOctogonal && flatRings < 40)
        ctx.Fail("path: no segments, run to Finish %u times (under 40)", flatRings);
    if (failsArmed < 40) ctx.Fail("path: an allocation failure armed %u times (under 40)", failsArmed);
    // No writer allocates: the armed failures are never reached (the octagonal's name is held in place).
    if (news) ctx.Fail("path: %u allocations seen (thought none)", news);
}

} // namespace
} // namespace sgroof

DIFF_TEST(ConicalRoofSnow_WriteConeSnowMesh, 0x3d6680)
{
    static const sgroof::WriterCase kCase = {"conical snow mesh", 0x3d6680, 0xdc1318, sgroof::kConical};
    sgroof::RunWriter(ctx, kCase);
}

DIFF_TEST(DomeRoofSnow_WriteDomeSnowMesh, 0x3d7590)
{
    static const sgroof::WriterCase kCase = {"dome snow mesh", 0x3d7590, 0xdc13e0, sgroof::kDome};
    sgroof::RunWriter(ctx, kCase);
}

DIFF_TEST(OctogonalRoofSnow_WriteOctagonSnowMesh, 0x3d9320)
{
    static const sgroof::WriterCase kCase = {"octagonal snow mesh", 0x3d9320, 0xdc1570, sgroof::kOctogonal};
    sgroof::RunWriter(ctx, kCase);
}
