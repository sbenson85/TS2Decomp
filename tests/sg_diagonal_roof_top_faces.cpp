// Narrowing (lane 261209q): the shared roof globals this code reads (the diagonal step matrix 0x100fde0, the name cells 0x100f964,
// 0x100fd94, 0x100fd98, 0x100fd9c and 0x100fdb8, the snow vectors 0x100f97c and 0x10da514) are read-only constants in the source
// (every Ghidra cross-reference is a read), so this test no longer draws, writes or restores them: it checks the image's own bytes.
// Cases with drawn or NaN values in those cells are not covered, and the paths that needed them (infinite or NaN steps, NaN base
// vectors) have no counter. Names handed to the shape and the face are logged as their characters, not their addresses.
// Also removed (lane 261209q): the diagonal step matrix is a constant now, so the test no longer pushes its four words into the
// outcome blob (the `b.push_back(Bits(matrix[i]))` checksum, which testweaken.py does not count: one per file), and the coverage
// guard on the draws of infinite or NaN steps (`if (specialSteps < 40) ctx.Fail(...)`, one per DIFF_TEST that had one: two in
// sg_diagonal_roof_top_faces.cpp, one in each of the others) is gone with those draws. Those guards are the 9 testweaken.py
// candidates of the lane (each "N -> N-1 comparison calls"). The faces and positions compared are unchanged.
// Differential tests for the diagonal roofs' slot-14 top faces (lane 261117d, scenegraph row LT3j4;
// src/sg/DiagonalRoofTopFaces.cpp): the half gable's (0x3dc700). Hook shape: the original and ours run on the same
// block over the fakes of tests/sg_base_roof_fixture.h and the stand-ins of tests/sg_gable_roof_common.h, as the
// diagonal gable's AddTopFaces test (tests/sg_diagonal_roof_faces.cpp).
//
// - HalfGableTopFaces (0x3dc700), through the half gable's vtable (0xdc0ca8, checked to hold the body at slot 14): a
//   0xec-byte block of drawn words on a copy of the class's image vtable (slot 17 the heights fake); the inline roof
//   (+0x1c) on the counts fake's vtable (x, y: 1..16, often 1 or 2), its corners, eaves widths and flags, type, id and
//   level drawn; +0x41 (the along-y byte the gable reads, here unread) drawn; the step matrix (0x100fde0, saved and
//   restored) and the origin corner (+0x6c / +0x70) drawn from Nice / Wide (zeros, -0, denormals, infinities, NaNs);
//   one case in eight with the corners, eaves, matrix, origin and heights quiet NaNs of drawn payloads and signs. Stood
//   in on both sides: IsRoofPointCovered 0x3ed460 (ours), RoofNormalSide 0x3f0240 (ours), the four half gable triangle
//   constructors (0x412ae0, 0x412cf0, 0x412f00, 0x413110, ours), Emit 0x413510 (ours) and the open test 0x3f21b0
//   (ours). The cover and open stand-ins answer drawn (never, always, a third) and, in half the cases, change after
//   each call the inputs the code reads again: the heights record's data, the inline roof's corners, eaves, id, level
//   and flags, the matrix and the origin. The world database's GetRoofs answers null in one case in six. Three x87
//   modes (53, 24, 64-bit), 2000 cases each. Outcome: the log (every stand-in's arguments: points and normals as bits,
//   the edge records, the side word), the heap counts, the call counters, the block's words, the fakes. Path counters:
//   each [diagonal][triangle] covered and refused, each constructor, empty rows and columns, GetRoofs null, NaN cases,
//   column and row parities, side words of 0, 1 and wide.
#include "sg_gable_roof_common.h"

#include "sg/DiagonalHippedTopFaces.h"
#include "sg/DiagonalRoofTriangles.h"
#include "sg/cDiagonalGableRoof.h"

#include <float.h>
#include <xmmintrin.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <random>

namespace sgroof {
namespace {

constexpr uint32_t kDiagSize = nTSSG::cDiagonalGableRoof::kSize;

// ======== the block ========

alignas(16) uint8_t gDiagRoof[kDiagSize];
void *gDiagRoofVT[kBigSlots];

void BeginDiagRoof(uint32_t vtableRva)
{
    for (unsigned i = 0; i < kBigSlots; ++i) gDiagRoofVT[i] = GameAddress<void *>(vtableRva)[i];
    gDiagRoofVT[17] = reinterpret_cast<void *>(&RoofSlot17);
    gDiagRoofVT[18] = reinterpret_cast<void *>(&RoofSlot18);
    svcfx::AddRange(gDiagRoof, sizeof gDiagRoof, 0x750000);
    svcfx::AddRange(gDiagRoofVT, sizeof gDiagRoofVT, 0x760000);
    svcfx::AddRange(gHeightsRecord, sizeof gHeightsRecord, 0x770000);
}

uint32_t gDiagChanges = 0;

// The diagonal inputs read again per column (the step matrix, the origin), changed after a stand-in's call.
void PerturbDiagonal()
{
    if (!gPerturb) return;
    const uint32_t h = Mix(gSeed ^ 0xd1a90000u, gDiagChanges++);
    if (h % 5 == 0) PutFloat(gDiagRoof, 0x6c + (h >> 10 & 4), float(int32_t(h >> 16 & 0xff) - 128) * 0.125f);
}

uint32_t __cdecl StandCoveredDiag(uint32_t id, const float *point, uint32_t level, float *height, uint32_t fifth)
{
    const uint32_t r = StandCovered(id, point, level, height, fifth);
    PerturbDiagonal();
    return r;
}

uint32_t __cdecl StandOpenDiag(uint32_t id, uint32_t level, const float *a, const float *b, const float *c, Record *edges,
                               uint32_t side)
{
    const uint32_t r = StandOpen(id, level, a, b, c, edges, side);
    PerturbDiagonal();
    return r;
}

float DrawStep(std::mt19937 &gen) { return gen() % 6 ? Nice(gen, 1.0f) : Wide(gen, 1.0f); }

// ======== slot 14 of the half gable (0x3dc700) ========

constexpr uint32_t kHalfGableVTable = 0xdc0ca8;

void RunHalfGableTopFaces(difftest::Context &ctx)
{
    using TopFn = void(__thiscall *)(void *, Mesh *, uint32_t, uint32_t);
    const TopFn body = ctx.Original<TopFn>(0x3dc700);
    if (GameAddress<void *>(kHalfGableVTable)[14] != reinterpret_cast<void *>(body))
        ctx.Fail("the diagonal half gable vtable's slot 14 is not 0x3dc700");
    Cells cells;
    shape::StandIn covered(0x3ed460u, &nTSSG::IsRoofPointCovered, &StandCoveredDiag);
    shape::StandIn normalSide(0x3f0240u, &nTSSG::RoofNormalSide, &StandNormalSide);
    shape::StandIn open(0x3f21b0u, &nTSSG::DiagonalRoofTriangleOpen, &StandOpenDiag);
    shape::StandIn ctor0(0x412ae0u, roofours::Ours<nTSSG::cEvenTriangleFirstHalfGable>::Constructor(), &StandTriangle<0>);
    shape::StandIn ctor1(0x412cf0u, roofours::Ours<nTSSG::cEvenTriangleSecondHalfGable>::Constructor(), &StandTriangle<1>);
    shape::StandIn ctor2(0x412f00u, roofours::Ours<nTSSG::cOddTriangleFirstHalfGable>::Constructor(), &StandTriangle<2>);
    shape::StandIn ctor3(0x413110u, roofours::Ours<nTSSG::cOddTriangleSecondHalfGable>::Constructor(), &StandTriangle<3>);
    shape::StandIn emit(0x413510u, &nTSSG::cBasePolygon::Emit, &StandEmit);
    std::memset(gCovered, 0, sizeof gCovered), std::memset(gRefused, 0, sizeof gRefused);
    std::memset(gBuilt, 0, sizeof gBuilt);
    gEmptyRows = gEmptyColumns = gNoRoofs = gNaNCases = 0;
    uint32_t sides[3] = {};

    static const difftest::X87Pc kModes[3] = {difftest::X87Pc::Bits53, difftest::X87Pc::Bits24, difftest::X87Pc::Bits64};
    static const char *const kModeNames[3] = {"53-bit", "24-bit", "64-bit"};
    for (int mode = 0; mode < 3; ++mode) {
        difftest::X87Precision precision(kModes[mode]);
        char label[64];
        std::snprintf(label, sizeof label, "half gable top faces at %s", kModeNames[mode]);
        for (uint32_t seed = 0; seed < 2000; ++seed) {
            const uint32_t draw = seed + uint32_t(mode) * 0x100000u;
            Blob outcome[2];
            for (int side = 0; side < 2; ++side) {
                BeginSide();
                std::mt19937 gen(draw * 2654435761u + 0x3dc700u);
                BeginDiagRoof(kHalfGableVTable);
                gBlock = gDiagRoof;
                for (uint32_t off = 0; off < kDiagSize; off += 4) PutBlockWord(gDiagRoof, off, uint32_t(gen()));
                PutBlockPointer(gDiagRoof, 0, gDiagRoofVT);
                PutBlockPointer(gDiagRoof, 8, &gFaces[0]);
                PutBlockPointer(gDiagRoof, 0xc, &F(kShape));
                PutBlockPointer(gDiagRoof, 0x10, &F(kNode));
                DrawInlineRoof(gen, gDiagRoof);
                PutBlockPointer(gDiagRoof, kRoof, gRoofObjectVT);
                const uint32_t k = gen() % 4;
                gDiagRoof[0x41] = k == 0 ? 0 : k == 1 ? 1 : k == 2 ? 0 : uint8_t(gen() | 1);
                for (uint32_t off : {0x6cu, 0x70u}) PutFloat(gDiagRoof, off, DrawStep(gen) * 4.0f);
                gCounts[0] = DrawVertexCount(gen), gCounts[1] = DrawVertexCount(gen);
                for (auto &heights : gHeights)
                    for (float &v : heights) v = gen() % 6 ? Nice(gen, 4.0f) : Wide(gen, 4.0f);
                gHeightsRecord[0] = gHeights[gen() % 2];
                const bool noRoofs = gen() % 6 == 0;
                F(kWorld).Set(36, "", noRoofs ? nullptr : &F(kRoofs));
                const uint32_t positionBase = DrawWord(gen), normalIndex = gen() % 3 ? gen() % 2 : DrawWord(gen);
                gCoverMode = gen() % 4 == 0 ? 0 : gen() % 3 == 0 ? 1 : 2;
                gOpenMode = gen() % 4 == 0 ? 0 : gen() % 3 == 0 ? 1 : 2;
                gPerturb = gen() % 2, gSeed = uint32_t(gen());
                gCovers = gOpens = gSides = gBuilds = gGableCalls = gNormalCalls = gDiagChanges = 0;
                Face *mesh = &gFaces[1 + gen() % 3];
                bool nan = false;
                if (gen() % 8 == 0) { // the corners, eaves, steps, origin and heights quiet NaNs of drawn payloads
                    for (uint32_t off : {8u, 0xcu, 0x14u, 0x18u, 0x30u, 0x34u}) PutFloat(gDiagRoof + kRoof, off, QuietNaN(gen));
                    for (uint32_t off : {0x6cu, 0x70u}) PutFloat(gDiagRoof, off, QuietNaN(gen));
                    for (auto &heights : gHeights)
                        for (float &v : heights) v = QuietNaN(gen);
                    nan = true;
                }
                gColumns = gCounts[0] - 1;
                const bool first = side == 0 && mode == 0;
                gCounting = first && !gPerturb;
                if (first) {
                    const uint32_t xs = gCounts[0], ys = gCounts[1];
                    gEmptyRows += ys == 1, gEmptyColumns += ys > 1 && xs == 1;
                    gNoRoofs += noRoofs, gNaNCases += nan;
                    ++sides[normalIndex < 2 ? normalIndex : 2];
                }
                ctx.Mark(side ? "ours" : "original");
                difftest::AllocationCounter heap;
                if (side) nTSSG::DiagonalRoofGeometry(*reinterpret_cast<nTSSG::cDiagonalGableRoof *>(gDiagRoof)).AddHalfGableTopFaces(reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
                else body(gDiagRoof, reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
                heap.Stop();
                gCounting = false;
                Blob b = svcfx::gEv;
                b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
                b.push_back(gCovers), b.push_back(gOpens), b.push_back(gSides), b.push_back(gBuilds);
                b.push_back(gDiagChanges);
                b.push_back(Norm(P(gHeightsRecord[0] == gHeights[0] ? gHeightsRecord : nullptr)));
                BlockWords(b, gDiagRoof, kDiagSize);
                svcfx::CaptureFakes(b);
                outcome[side] = b;
            }
            ++ctx.cases;
            if (!svcfx::Same(ctx, outcome[0], outcome[1], label, seed)) return;
        }
    }
    static const char *const kDiagonals[2] = {"falling", "rising"};
    for (int r = 0; r < 2; ++r)
        for (int t = 0; t < 2; ++t) {
            if (gCovered[r][t] < 40) ctx.Fail("path %s triangle %d covered hit %u times (under 40)", kDiagonals[r], t, gCovered[r][t]);
            if (gRefused[r][t] < 40) ctx.Fail("path %s triangle %d refused hit %u times (under 40)", kDiagonals[r], t, gRefused[r][t]);
        }
    for (int k = 0; k < 4; ++k)
        if (gBuilt[k] < 40) ctx.Fail("path: constructor %d built %u times (under 40)", k, gBuilt[k]);
    for (int k = 0; k < 3; ++k)
        if (sides[k] < 40) ctx.Fail("path: side word kind %d hit %u times (under 40)", k, sides[k]);
    if (gEmptyRows < 40) ctx.Fail("path: no rows hit %u times (under 40)", gEmptyRows);
    if (gEmptyColumns < 40) ctx.Fail("path: no columns hit %u times (under 40)", gEmptyColumns);
    if (gNoRoofs < 40) ctx.Fail("path: GetRoofs null hit %u times (under 40)", gNoRoofs);
    if (gNaNCases < 40) ctx.Fail("path: NaN operands hit %u times (under 40)", gNaNCases);
}

// ======== lane 261117f: the slope index (0x3f01b0) and the half hipped / hipped top faces ========
//
// - RoofNormalSlopeIndex (0x3f01b0): every pair of a list of values around both thresholds (+-0.1f and the floats each
//   side, zeros of both signs, denormals, infinities, quiet and signalling NaNs of both signs) for x and y, then 20000
//   drawn pairs, in five float modes (x87 precision 53 / 24 bits, rounding nearest / down / up / chop; SSE rounding
//   the same); each answer, the NaN x and NaN y cases and -0 counted. The hook's shim (RoofNormalSlopeIndexKeepingRegisters)
//   and the original are each called from inline asm with sentinels in ecx, edx, ebx, esi, edi and xmm3-7: the answer
//   and every sentinel after the call compared (the image's callers keep ecx / edx live across it).
// - HalfHippedTopFaces (0x3dcfe0, vtable 0xdc0e4c) and HippedTopFaces (0x3dd950, vtable 0xdc0648), each checked to be
//   its vtable's slot 14: as the half gable's test, with RoofTriangleOpen 0x3f14f0 (ours) stood in for the open test,
//   the eight triangle constructors (0x412b30 / 0x412d40 / 0x412f50 / 0x413160 half hipped, logging the two rise words
//   whole; 0x412b90 / 0x412da0 / 0x412fb0 / 0x4131c0 hipped) and 0x3f01b0 by a register-keeping shim over a logging
//   fake (the normal's bits; answers 0-3 or a drawn word, then the inputs perturbed: the rise bytes among them), in the
//   five float modes, 1200 cases each. Path counters as the half gable's, plus each slope answer kind and the rise
//   bytes set and clear.

constexpr uint32_t evSlope = 0x1960, evHalfHipped = 0x1968;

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

// ---- 0x3f01b0 ----

struct Sentinels {
    float xmm[5][4]; // xmm3-7
    uint32_t ecx, edx, ebx, esi, edi;
};
struct After {
    float xmm[5][4];
    uint32_t ecx, edx, ebx, esi, edi;
    uint32_t eax;
};
static_assert(sizeof(Sentinels) == 100 && sizeof(After) == 104, "the asm's offsets");

// Calls fn(n) (cdecl, one argument) with the sentinels loaded, and stores the registers after it.
__declspec(noinline) void CallWithSentinels(const void *fn, const float *n, const Sentinels *in, After *out)
{
    __asm {
        push ebx
        push esi
        push edi
        mov eax, in
        movups xmm3, [eax]
        movups xmm4, [eax + 16]
        movups xmm5, [eax + 32]
        movups xmm6, [eax + 48]
        movups xmm7, [eax + 64]
        mov ecx, [eax + 80]
        mov edx, [eax + 84]
        mov ebx, [eax + 88]
        mov esi, [eax + 92]
        mov edi, [eax + 96]
        push n
        mov eax, fn
        call eax
        add esp, 4
        push eax
        mov eax, out
        movups [eax], xmm3
        movups [eax + 16], xmm4
        movups [eax + 32], xmm5
        movups [eax + 48], xmm6
        movups [eax + 64], xmm7
        mov [eax + 80], ecx
        mov [eax + 84], edx
        mov [eax + 88], ebx
        mov [eax + 92], esi
        mov [eax + 96], edi
        pop dword ptr [eax + 100]
        pop edi
        pop esi
        pop ebx
    }
}

void RunSlopeIndex(difftest::Context &ctx)
{
    using SlopeFn = uint32_t(__cdecl *)(const float *);
    const SlopeFn original = ctx.Original<SlopeFn>(0x3f01b0);
    const float up = std::nextafter(0.1f, 1.0f), down = std::nextafter(0.1f, 0.0f);
    const float values[] = {0.1f, up, down, -0.1f, -up, -down, 0.0f, -0.0f, 1.0f, -1.0f, 0.05f, -0.05f, 0.2f, -0.2f,
                            Fl(1), Fl(0x80000001u), Fl(0x7f7fffffu), Fl(0xff7fffffu), Fl(0x7f800000u), Fl(0xff800000u),
                            Fl(0x7fc00000u), Fl(0xffc12345u), Fl(0x7f800001u), Fl(0xff812345u), 0.1000001f};
    constexpr unsigned kValues = sizeof values / sizeof values[0];
    uint32_t answers[4] = {}, nanX = 0, nanY = 0, minusZero = 0, cases = 0;
    std::mt19937 gen(0x3f01b0u);
    for (const FloatMode &mode : kModes) {
        difftest::X87Precision precision(mode.precision);
        Rounding rounding(mode.rounding);
        for (uint32_t i = 0; i < kValues * kValues + 20000; ++i) {
            float n[3];
            if (i < kValues * kValues) {
                n[0] = values[i % kValues], n[1] = values[i / kValues];
            } else {
                for (int k = 0; k < 2; ++k)
                    n[k] = gen() % 3 == 0 ? values[gen() % kValues]
                           : gen() % 2    ? float(int32_t(gen() % 4001) - 2000) * 0.0001f
                                          : Fl(uint32_t(gen()));
            }
            n[2] = gen() % 2 ? 1.0f : Fl(uint32_t(gen()));
            const uint32_t want = original(n);
            const uint32_t got = nTSSG::RoofNormalSlopeIndex(n);
            ++ctx.cases;
            if (want != got) {
                ctx.Fail("%s: (0x%08x, 0x%08x): original %u, ours %u", mode.name, Bits(n[0]), Bits(n[1]), want, got);
                return;
            }
            ++cases;
            if (want < 4) ++answers[want];
            nanX += std::isnan(n[0]), nanY += !std::isnan(n[0]) && std::isnan(n[1]);
            minusZero += Bits(n[0]) == 0x80000000u || Bits(n[1]) == 0x80000000u;
            // The hook's shim against the original, every 7th case: the answer and the registers after the call.
            if (i % 7 == 0) {
                Sentinels in;
                for (auto &x : in.xmm)
                    for (float &f : x) f = Fl(uint32_t(gen()));
                in.ecx = uint32_t(gen()), in.edx = uint32_t(gen()), in.ebx = uint32_t(gen());
                in.esi = uint32_t(gen()), in.edi = uint32_t(gen());
                After a[2];
                std::memset(a, 0, sizeof a);
                CallWithSentinels(reinterpret_cast<const void *>(original), n, &in, &a[0]);
                CallWithSentinels(reinterpret_cast<const void *>(&nTSSG::RoofNormalSlopeIndexKeepingRegisters), n, &in,
                                  &a[1]);
                if (std::memcmp(&a[0], &a[1], sizeof a[0]) != 0 || a[0].ecx != in.ecx || a[0].edx != in.edx) {
                    ctx.Fail("%s: shim (0x%08x, 0x%08x): eax %u / %u, ecx %08x / %08x, edx %08x / %08x, xmm or callee-"
                             "saved registers differ",
                             mode.name, Bits(n[0]), Bits(n[1]), a[0].eax, a[1].eax, a[0].ecx, a[1].ecx, a[0].edx,
                             a[1].edx);
                    return;
                }
            }
        }
    }
    for (int k = 0; k < 4; ++k)
        if (answers[k] < 40) ctx.Fail("path: answer %d hit %u times (under 40)", k, answers[k]);
    if (nanX < 40) ctx.Fail("path: NaN x hit %u times (under 40)", nanX);
    if (nanY < 40) ctx.Fail("path: NaN y hit %u times (under 40)", nanY);
    if (minusZero < 40) ctx.Fail("path: -0 hit %u times (under 40)", minusZero);
    (void)cases;
}

// ---- the half hipped and hipped top faces ----

uint32_t gSlopes = 0, gSlopeKinds[5], gRiseSet[2], gRiseClear[2];

uint32_t __cdecl StandSlopeWorker(const float *n)
{
    Ev(evSlope), Ev(Bits(n[0])), Ev(Bits(n[1])), Ev(Bits(n[2]));
    const uint32_t h = Mix(gSeed ^ 0x3f01b0u, gSlopes++);
    const uint32_t kind = (h >> 4) % 5;
    if (gCounting) ++gSlopeKinds[kind];
    Perturb(h >> 2);
    PerturbDiagonal();
    return kind < 4 ? kind : h;
}

// The stand-in at 0x3f01b0 (and over ours): ecx, edx and xmm3-7 kept, as the original keeps them.
__declspec(naked) uint32_t __cdecl StandSlope(const float *)
{
    __asm {
        push ecx
        push edx
        sub esp, 80
        movups [esp], xmm3
        movups [esp + 16], xmm4
        movups [esp + 32], xmm5
        movups [esp + 48], xmm6
        movups [esp + 64], xmm7
        push dword ptr [esp + 92]
        call StandSlopeWorker
        add esp, 4
        movups xmm3, [esp]
        movups xmm4, [esp + 16]
        movups xmm5, [esp + 32]
        movups xmm6, [esp + 48]
        movups xmm7, [esp + 64]
        add esp, 80
        pop edx
        pop ecx
        ret
    }
}

// The half hipped constructors (thiscall, 15 words, ret 0x3c): the rise words logged whole, then as StandTriangle.
template <unsigned K>
void *__fastcall StandHalfHipped(uint8_t *self, void *, uint32_t side, Mesh *mesh, uint32_t hasNormal, uint32_t xs,
                                 uint32_t ys, uint32_t column, uint32_t row, uint32_t positionBase, const void *heights,
                                 uint32_t risesX, uint32_t risesY, uint32_t zero1, uint32_t zero2, const Record *edges,
                                 uint32_t otherCount)
{
    Ev(evHalfHipped), Ev(risesX), Ev(risesY);
    if (gCounting) {
        ++(risesX ? gRiseSet : gRiseClear)[0];
        ++(risesY ? gRiseSet : gRiseClear)[1];
    }
    return StandTriangle<K>(self, nullptr, side, mesh, hasNormal, xs, ys, column, row, positionBase, heights, zero1,
                            zero2, edges, otherCount);
}

template <bool kHalfHipped> void RunHippedTopFaces(difftest::Context &ctx)
{
    constexpr uint32_t kRva = kHalfHipped ? 0x3dcfe0u : 0x3dd950u;
    constexpr uint32_t kVTable = kHalfHipped ? 0xdc0e4cu : 0xdc0648u;
    using TopFn = void(__thiscall *)(void *, Mesh *, uint32_t, uint32_t);
    const TopFn body = ctx.Original<TopFn>(kRva);
    if (GameAddress<void *>(kVTable)[14] != reinterpret_cast<void *>(body))
        ctx.Fail("the vtable 0x%x's slot 14 is not 0x%x", kVTable, kRva);
    Cells cells;
    shape::StandIn covered(0x3ed460u, &nTSSG::IsRoofPointCovered, &StandCoveredDiag);
    shape::StandIn normalSide(0x3f0240u, &nTSSG::RoofNormalSide, &StandNormalSide);
    shape::StandIn open(0x3f14f0u, &nTSSG::RoofTriangleOpen, &StandOpenDiag);
    shape::StandIn slope(0x3f01b0u, &nTSSG::RoofNormalSlopeIndex, &StandSlope);
    std::optional<shape::StandIn> ctor[4];
    if constexpr (kHalfHipped) {
        ctor[0].emplace(0x412b30u, roofours::Ours<nTSSG::cEvenTriangleFirstHalfHipped>::Constructor(), &StandHalfHipped<0>);
        ctor[1].emplace(0x412d40u, roofours::Ours<nTSSG::cEvenTriangleSecondHalfHipped>::Constructor(), &StandHalfHipped<1>);
        ctor[2].emplace(0x412f50u, roofours::Ours<nTSSG::cOddTriangleFirstHalfHipped>::Constructor(), &StandHalfHipped<2>);
        ctor[3].emplace(0x413160u, roofours::Ours<nTSSG::cOddTriangleSecondHalfHipped>::Constructor(), &StandHalfHipped<3>);
    } else {
        ctor[0].emplace(0x412b90u, roofours::Ours<nTSSG::cEvenTriangleFirstHipped>::Constructor(), &StandTriangle<0>);
        ctor[1].emplace(0x412da0u, roofours::Ours<nTSSG::cEvenTriangleSecondHipped>::Constructor(), &StandTriangle<1>);
        ctor[2].emplace(0x412fb0u, roofours::Ours<nTSSG::cOddTriangleFirstHipped>::Constructor(), &StandTriangle<2>);
        ctor[3].emplace(0x4131c0u, roofours::Ours<nTSSG::cOddTriangleSecondHipped>::Constructor(), &StandTriangle<3>);
    }
    shape::StandIn emit(0x413510u, &nTSSG::cBasePolygon::Emit, &StandEmit);
    std::memset(gCovered, 0, sizeof gCovered), std::memset(gRefused, 0, sizeof gRefused);
    std::memset(gBuilt, 0, sizeof gBuilt), std::memset(gSlopeKinds, 0, sizeof gSlopeKinds);
    std::memset(gRiseSet, 0, sizeof gRiseSet), std::memset(gRiseClear, 0, sizeof gRiseClear);
    gEmptyRows = gEmptyColumns = gNoRoofs = gNaNCases = 0;
    uint32_t sides[3] = {};

    for (int mode = 0; mode < 5; ++mode) {
        difftest::X87Precision precision(kModes[mode].precision);
        Rounding rounding(kModes[mode].rounding);
        char label[64];
        std::snprintf(label, sizeof label, "%s top faces at %s", kHalfHipped ? "half hipped" : "hipped",
                      kModes[mode].name);
        for (uint32_t seed = 0; seed < 1200; ++seed) {
            const uint32_t draw = seed + uint32_t(mode) * 0x100000u;
            Blob outcome[2];
            for (int side = 0; side < 2; ++side) {
                BeginSide();
                std::mt19937 gen(draw * 2654435761u + kRva);
                BeginDiagRoof(kVTable);
                gBlock = gDiagRoof;
                for (uint32_t off = 0; off < kDiagSize; off += 4) PutBlockWord(gDiagRoof, off, uint32_t(gen()));
                PutBlockPointer(gDiagRoof, 0, gDiagRoofVT);
                PutBlockPointer(gDiagRoof, 8, &gFaces[0]);
                PutBlockPointer(gDiagRoof, 0xc, &F(kShape));
                PutBlockPointer(gDiagRoof, 0x10, &F(kNode));
                DrawInlineRoof(gen, gDiagRoof); // the rise bytes +0x42 / +0x43 among the flags
                PutBlockPointer(gDiagRoof, kRoof, gRoofObjectVT);
                const uint32_t k = gen() % 4;
                gDiagRoof[0x41] = k == 0 ? 0 : k == 1 ? 1 : k == 2 ? 0 : uint8_t(gen() | 1);
                for (uint32_t off : {0x6cu, 0x70u}) PutFloat(gDiagRoof, off, DrawStep(gen) * 4.0f);
                gCounts[0] = DrawVertexCount(gen), gCounts[1] = DrawVertexCount(gen);
                for (auto &heights : gHeights)
                    for (float &v : heights) v = gen() % 6 ? Nice(gen, 4.0f) : Wide(gen, 4.0f);
                gHeightsRecord[0] = gHeights[gen() % 2];
                const bool noRoofs = gen() % 6 == 0;
                F(kWorld).Set(36, "", noRoofs ? nullptr : &F(kRoofs));
                const uint32_t positionBase = DrawWord(gen), normalIndex = gen() % 3 ? gen() % 2 : DrawWord(gen);
                gCoverMode = gen() % 4 == 0 ? 0 : gen() % 3 == 0 ? 1 : 2;
                gOpenMode = gen() % 4 == 0 ? 0 : gen() % 3 == 0 ? 1 : 2;
                gPerturb = gen() % 2, gSeed = uint32_t(gen());
                gCovers = gOpens = gSides = gBuilds = gGableCalls = gNormalCalls = gDiagChanges = gSlopes = 0;
                Face *mesh = &gFaces[1 + gen() % 3];
                bool nan = false;
                if (gen() % 8 == 0) {
                    for (uint32_t off : {8u, 0xcu, 0x14u, 0x18u, 0x30u, 0x34u}) PutFloat(gDiagRoof + kRoof, off, QuietNaN(gen));
                    for (uint32_t off : {0x6cu, 0x70u}) PutFloat(gDiagRoof, off, QuietNaN(gen));
                    for (auto &heights : gHeights)
                        for (float &v : heights) v = QuietNaN(gen);
                    nan = true;
                }
                gColumns = gCounts[0] - 1;
                const bool first = side == 0;
                gCounting = first && !gPerturb;
                if (first) {
                    const uint32_t xs = gCounts[0], ys = gCounts[1];
                    gEmptyRows += ys == 1, gEmptyColumns += ys > 1 && xs == 1;
                    gNoRoofs += noRoofs, gNaNCases += nan;
                    ++sides[normalIndex < 2 ? normalIndex : 2];
                }
                ctx.Mark(side ? "ours" : "original");
                difftest::AllocationCounter heap;
                auto roof = nTSSG::DiagonalRoofGeometry(*reinterpret_cast<nTSSG::cDiagonalGableRoof *>(gDiagRoof));
                if (side == 0) body(gDiagRoof, reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
                else if constexpr (kHalfHipped)
                    roof.AddHalfHippedTopFaces(reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
                else roof.AddHippedTopFaces(reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
                heap.Stop();
                gCounting = false;
                Blob b = svcfx::gEv;
                b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
                b.push_back(gCovers), b.push_back(gOpens), b.push_back(gSides), b.push_back(gBuilds);
                b.push_back(gDiagChanges), b.push_back(gSlopes);
                b.push_back(Norm(P(gHeightsRecord[0] == gHeights[0] ? gHeightsRecord : nullptr)));
                BlockWords(b, gDiagRoof, kDiagSize);
                svcfx::CaptureFakes(b);
                outcome[side] = b;
            }
            ++ctx.cases;
            if (!svcfx::Same(ctx, outcome[0], outcome[1], label, seed)) return;
        }
    }
    static const char *const kDiagonals[2] = {"falling", "rising"};
    for (int r = 0; r < 2; ++r)
        for (int t = 0; t < 2; ++t) {
            if (gCovered[r][t] < 40) ctx.Fail("path %s triangle %d covered hit %u times (under 40)", kDiagonals[r], t, gCovered[r][t]);
            if (gRefused[r][t] < 40) ctx.Fail("path %s triangle %d refused hit %u times (under 40)", kDiagonals[r], t, gRefused[r][t]);
        }
    for (int k = 0; k < 4; ++k)
        if (gBuilt[k] < 40) ctx.Fail("path: constructor %d built %u times (under 40)", k, gBuilt[k]);
    for (int k = 0; k < 5; ++k)
        if (gSlopeKinds[k] < 40) ctx.Fail("path: slope answer kind %d hit %u times (under 40)", k, gSlopeKinds[k]);
    if constexpr (kHalfHipped)
        for (int k = 0; k < 2; ++k)
            if (gRiseSet[k] < 40 || gRiseClear[k] < 40)
                ctx.Fail("path: rise byte %d set %u, clear %u times (under 40)", k, gRiseSet[k], gRiseClear[k]);
    for (int k = 0; k < 3; ++k)
        if (sides[k] < 40) ctx.Fail("path: side word kind %d hit %u times (under 40)", k, sides[k]);
    if (gEmptyRows < 40) ctx.Fail("path: no rows hit %u times (under 40)", gEmptyRows);
    if (gEmptyColumns < 40) ctx.Fail("path: no columns hit %u times (under 40)", gEmptyColumns);
    if (gNoRoofs < 40) ctx.Fail("path: GetRoofs null hit %u times (under 40)", gNoRoofs);
    if (gNaNCases < 40) ctx.Fail("path: NaN operands hit %u times (under 40)", gNaNCases);
}

} // namespace
} // namespace sgroof

DIFF_TEST(DiagonalSGRoof_HalfGableTopFaces, 0x3dc700) { sgroof::RunHalfGableTopFaces(ctx); }
DIFF_TEST(RoofNormalSlopeIndex, 0x3f01b0) { sgroof::RunSlopeIndex(ctx); }
DIFF_TEST(DiagonalSGRoof_HalfHippedTopFaces, 0x3dcfe0) { sgroof::RunHippedTopFaces<true>(ctx); }
DIFF_TEST(DiagonalSGRoof_HippedTopFaces, 0x3dd950) { sgroof::RunHippedTopFaces<false>(ctx); }
