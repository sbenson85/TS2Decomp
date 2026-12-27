// Narrowing (lane 261209q): the shared roof globals this code reads (the diagonal step matrix 0x100fde0, the name cells 0x100f964,
// 0x100fd94, 0x100fd98, 0x100fd9c and 0x100fdb8, the snow vectors 0x100f97c and 0x10da514) are read-only constants in the source
// (every Ghidra cross-reference is a read), so this test no longer draws, writes or restores them: it checks the image's own bytes.
// Cases with drawn or NaN values in those cells are not covered, and the paths that needed them (infinite or NaN steps, NaN base
// vectors) have no counter. Names handed to the shape and the face are logged as their characters, not their addresses.
// Differential tests for the diagonal scene roofs' mesh builders and slot 19 bodies (lane 261117b, scenegraph row
// LT3j2; src/sg/DiagonalRoofMesh.cpp). Hook shape: the original and ours run on the same 0xec-byte block over the fakes
// of tests/sg_base_roof_fixture.h and tests/sg_gable_roof_common.h.
//
// - BuildMesh (0x3ea450) and BuildSnowMesh (0x3ea750): the block's words drawn, on a copy of a drawn diagonal class's
//   image vtable with slots 10, 11, 13 and 14 logging fakes (slot 10: the type pointer, the mesh, the three floats' bits;
//   slot 13: its three words, the origin pointer and the two floats it points at); the mesh one of the fixture's faces
//   (Reset, Finish, AddNormal, SetGroupName logged); the inline roof object (+0x1c) on the counts fakes (counts small, or
//   a drawn word one time in six so the product wraps). The base elevation (+0x60) from Nice / Wide, one case in eight a
//   NaN of a drawn payload (quiet or signalling), one in ten one of the three offsets (so the difference is a zero, its
//   sign the rounding's) or an ulp off one. In half the cases every fake (the mesh's Reset, the counts, the roof slots)
//   then changes the inputs read once (+0x60, the along-y byte +0x41, +0x42, +0x43, the origin +0x6c / +0x70), so the
//   reads' order against the calls shows. Five modes: x87 53 and 24-bit at nearest, 53-bit at down, up and chop (x87 and
//   SSE rounding both set), 500 cases each. Outcome: the log, the heap counts, the block's words, the fakes.
// - The class mesh builders (lane 261117d): the half gable's (0x3ea7c0), half hipped's (0x3eaa90) and hipped's
//   (0x3eadb0), the same way, with slot 12 a logging fake too (its three words); the half gable's four slope normal
//   pairs (the along-y byte, then the rise-y or rise-x byte) each counted 40 times.
// - HalfHipEdges (0x3ec6a0): RoofHalfHipEdges (0x7ffc60, ours) stood in (logs its six words, answers a drawn word) on the
//   counts fakes, which change +0x42 / +0x43 in half the cases; then the real callee on both sides. The answer's low
//   byte (the function's byte) compared.
// - Rebuilds (0x3ee830, 0x3eec30, 0x3eeac0, 0x3ee710), each on every diagonal class whose image vtable holds it at slot
//   19: slots 8 and 7 logging fakes, the class's mesh builder stood in on both sides (0x3ea7c0, 0x3eadb0, 0x3eaa90,
//   0x3ea750, all ours), then the subsets' attach: the cached state cell empty or set, slot 52's state word
//   set or clear (from the caller's copy or its own block), the node and mesh builder null or set. Outcome as for 0x3ee5a0
//   (tests/sg_diagonal_roof_faces.cpp).
#include "sg_gable_roof_common.h"

#include "sg/cDiagonalGableRoof.h"
#include "world/cBaseDiagonalRoof.h"

#include <cfloat>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <random>
#include <xmmintrin.h>

namespace sgroof {
namespace {

using nTSSG::DiagonalRoofGeometry;

constexpr uint32_t kDiagSize = nTSSG::cDiagonalGableRoof::kSize;
constexpr uint32_t evMesh = 0x2b00, evSlot10 = 0x2b10, evSlot12 = 0x2b12, evSlot13 = 0x2b13, evHalfHip = 0x2b20;

// The 14 diagonal classes' main vtables (src/sg/cDiagonalGableRoof.cpp's kTables).
struct DiagClass {
    const char *name;
    uint32_t vtable;
};
constexpr DiagClass kClasses[14] = {
    {"diagonal gable", 0xdc0244},           {"diagonal gable snow", 0xdc0174},
    {"diagonal half gable", 0xdc0ca8},      {"diagonal half gable snow", 0xdc0bd4},
    {"diagonal half hipped", 0xdc0e4c},     {"diagonal half hipped snow", 0xdc0d78},
    {"diagonal hipped", 0xdc0648},          {"diagonal hipped snow", 0xdc0574},
    {"diagonal tall gable", 0xdc1180},      {"diagonal tall gable snow", 0xdc10b0},
    {"diagonal pagoda gable", 0xdc1d64},    {"diagonal pagoda half gable", 0xdc1e34},
    {"diagonal pagoda hipped", 0xdc1bc0},   {"diagonal pagoda hipped snow", 0xdc1c90},
};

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

// ======== the float modes ========

// The x87 and SSE rounding for a scope (the precision is difftest::X87Precision's).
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

// ======== the changes after each call ========

bool gMeshPerturb = false;
uint32_t gMeshSeed = 0, gMeshChanges = 0;

void Perturb()
{
    if (!gMeshPerturb) return;
    const uint32_t h = Mix(gMeshSeed, gMeshChanges++);
    if (h % 3 == 0) PutFloat(gDiagRoof, 0x60, float(int32_t(h >> 8 & 0xff) - 128) * 0.0625f);
    if (h % 5 == 0) gDiagRoof[0x41] = gDiagRoof[0x41] ? 0 : uint8_t(h >> 16 | 1);
    if (h % 7 == 0) gDiagRoof[0x42] = gDiagRoof[0x42] ? 0 : uint8_t(h >> 20 | 1);
    if (h % 11 == 0) gDiagRoof[0x43] = gDiagRoof[0x43] ? 0 : uint8_t(h >> 12 | 1);
    if (h % 13 == 0) PutFloat(gDiagRoof, 0x6c + (h >> 10 & 4), float(int32_t(h >> 18 & 0xff) - 128) * 0.125f);
}

void __fastcall ResetPerturb(Face *self, void *, uint32_t v)
{
    FaceReset(self, nullptr, v);
    Perturb();
}
uint32_t __fastcall CountXPerturb(void *self, void *)
{
    const uint32_t r = CountX(self, nullptr);
    Perturb();
    return r;
}
uint32_t __fastcall CountYPerturb(void *self, void *)
{
    const uint32_t r = CountY(self, nullptr);
    Perturb();
    return r;
}

// ======== the roof's own slots ========

void __fastcall Slot10(void *self, void *, void *type, Mesh *mesh, float x, float y, float z)
{
    Ev(evSlot10), Ev(Norm(P(self))), Ev(Norm(P(type))), Ev(Norm(P(mesh))), Ev(Bits(x)), Ev(Bits(y)), Ev(Bits(z));
    Perturb();
}
void __fastcall Slot11(void *self, void *, Mesh *mesh)
{
    RoofSlotMesh<11>(self, nullptr, mesh);
    Perturb();
}
void __fastcall Slot12(void *self, void *, Mesh *mesh, uint32_t a, uint32_t b, uint32_t c)
{
    Ev(evSlot12), Ev(Norm(P(self))), Ev(Norm(P(mesh))), Ev(a), Ev(b), Ev(c);
    Perturb();
}
void __fastcall Slot13(void *self, void *, Mesh *mesh, uint32_t a, uint32_t b, uint32_t c, const float *origin)
{
    Ev(evSlot13), Ev(Norm(P(self))), Ev(Norm(P(mesh))), Ev(a), Ev(b), Ev(c), Ev(Norm(P(origin)));
    Ev(Bits(origin[0])), Ev(Bits(origin[1]));
    Perturb();
}
void __fastcall Slot14(void *self, void *, Mesh *mesh, uint32_t a, uint32_t b)
{
    RoofSlot14(self, nullptr, mesh, a, b);
    Perturb();
}

// ======== the mesh builders: BuildMesh (0x3ea450), BuildSnowMesh (0x3ea750) ========

float DrawBase(std::mt19937 &gen, bool &nan, bool &offset)
{
    nan = offset = false;
    if (gen() % 8 == 0) {
        nan = true;
        return NaN(gen);
    }
    if (gen() % 10 == 0) {
        offset = true;
        static const float kOffsets[3] = {0.42f, 0.5075f, 0.669999957f};
        const float f = kOffsets[gen() % 3];
        uint32_t bits = Bits(f);
        const uint32_t k = gen() % 4;
        bits = k == 0 ? bits + 1 : k == 1 ? bits - 1 : bits;
        float out;
        std::memcpy(&out, &bits, 4);
        return out;
    }
    return gen() % 3 ? Nice(gen, 2.0f) : Wide(gen, 2.0f);
}

// The mesh builders under test: BuildMesh, BuildSnowMesh, then lane 261117d's three class builders.
struct MeshBuilder {
    const char *name;
    uint32_t rva;
    void (DiagonalRoofGeometry::*ours)(nGZSceneGraph::cIIndexedMeshBuilder *);
};
const MeshBuilder kMeshBuilders[5] = {
    {"mesh", 0x3ea450, &DiagonalRoofGeometry::BuildMesh},
    {"snow mesh", 0x3ea750, &DiagonalRoofGeometry::BuildSnowMesh},
    {"half gable mesh", 0x3ea7c0, &DiagonalRoofGeometry::BuildHalfGableMesh},
    {"half hipped mesh", 0x3eaa90, &DiagonalRoofGeometry::BuildHalfHippedMesh},
    {"hipped mesh", 0x3eadb0, &DiagonalRoofGeometry::BuildHippedMesh},
};

void RunMesh(difftest::Context &ctx, unsigned kind)
{
    using MeshFn = void(__thiscall *)(void *, Mesh *);
    const MeshBuilder &builder = kMeshBuilders[kind];
    const MeshFn original = ctx.Original<MeshFn>(builder.rva);
    Cells cells;
    // slopes: the half gable's four normal pairs (along y and rise y, along y, rise x, neither), from the bytes the
    // original read before its reset.
    uint32_t alongY[2] = {}, nanBase = 0, offsetBase = 0, perturbed = 0, hugeCounts = 0, slopes[4] = {};
    for (const FloatMode &m : kModes) {
        difftest::X87Precision precision(m.precision);
        Rounding rounding(m.rounding);
        char label[64];
        std::snprintf(label, sizeof label, "%s at %s", builder.name, m.name);
        for (uint32_t seed = 0; seed < 500; ++seed) {
            Blob outcome[2];
            bool nan = false, offset = false, huge = false;
            for (int side = 0; side < 2; ++side) {
                BeginSide();
                std::mt19937 gen(seed * 2654435761u + builder.rva + uint32_t(m.rounding) * 7u +
                                 uint32_t(m.precision) * 131u);
                BeginDiagRoof(kClasses[gen() % 14].vtable);
                gDiagRoofVT[10] = reinterpret_cast<void *>(&Slot10);
                gDiagRoofVT[11] = reinterpret_cast<void *>(&Slot11);
                gDiagRoofVT[12] = reinterpret_cast<void *>(&Slot12);
                gDiagRoofVT[13] = reinterpret_cast<void *>(&Slot13);
                gDiagRoofVT[14] = reinterpret_cast<void *>(&Slot14);
                gFaceVT[0] = reinterpret_cast<void *>(&ResetPerturb);
                gRoofObjectVT[0] = reinterpret_cast<void *>(&CountXPerturb);
                gRoofObjectVT[1] = reinterpret_cast<void *>(&CountYPerturb);
                for (uint32_t off = 0; off < kDiagSize; off += 4) PutBlockWord(gDiagRoof, off, uint32_t(gen()));
                PutBlockPointer(gDiagRoof, 0, gDiagRoofVT);
                PutBlockPointer(gDiagRoof, 8, &gFaces[0]);
                PutBlockPointer(gDiagRoof, 0xc, &F(kShape));
                PutBlockPointer(gDiagRoof, 0x10, &F(kNode));
                PutBlockPointer(gDiagRoof, kRoof, gRoofObjectVT);
                for (uint32_t off : {0x41u, 0x42u, 0x43u}) {
                    const uint32_t k = gen() % 4;
                    gDiagRoof[off] = k == 0 ? 0 : k == 1 ? 1 : k == 2 ? 0 : uint8_t(gen() | 1);
                }
                PutFloat(gDiagRoof, 0x60, DrawBase(gen, nan, offset));
                for (uint32_t off : {0x6cu, 0x70u}) PutFloat(gDiagRoof, off, gen() % 4 ? Nice(gen, 8.0f) : Wide(gen, 8.0f));
                for (uint32_t &count : gCounts) {
                    const bool wide = gen() % 6 == 0;
                    huge = huge || wide;
                    count = wide ? uint32_t(gen()) : DrawVertexCount(gen);
                }
                gMeshPerturb = gen() % 2, gMeshSeed = uint32_t(gen()), gMeshChanges = 0;
                Face *mesh = &gFaces[1 + gen() % 3];
                if (side == 0) {
                    ++alongY[gDiagRoof[0x41] != 0];
                    ++slopes[gDiagRoof[0x41] ? (gDiagRoof[0x43] ? 0 : 1) : (gDiagRoof[0x42] ? 2 : 3)];
                    nanBase += nan, offsetBase += offset, perturbed += gMeshPerturb, hugeCounts += huge;
                }
                ctx.Mark(side ? "ours" : "original");
                difftest::AllocationCounter heap;
                if (side) {
                    auto roof = nTSSG::DiagonalRoofGeometry(*reinterpret_cast<nTSSG::cDiagonalGableRoof *>(gDiagRoof));
                    (roof.*builder.ours)(reinterpret_cast<Mesh *>(mesh));
                } else {
                    original(gDiagRoof, reinterpret_cast<Mesh *>(mesh));
                }
                heap.Stop();
                Blob b = svcfx::gEv;
                b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
                b.push_back(gMeshChanges);
                BlockWords(b, gDiagRoof, kDiagSize);
                svcfx::CaptureFakes(b);
                outcome[side] = b;
            }
            ++ctx.cases;
            if (!svcfx::Same(ctx, outcome[0], outcome[1], label, seed)) return;
        }
    }
    if (alongY[0] < 40) ctx.Fail("path: along x hit %u times (under 40)", alongY[0]);
    if (alongY[1] < 40) ctx.Fail("path: along y hit %u times (under 40)", alongY[1]);
    if (nanBase < 40) ctx.Fail("path: NaN base hit %u times (under 40)", nanBase);
    if (offsetBase < 40) ctx.Fail("path: base at an offset hit %u times (under 40)", offsetBase);
    if (perturbed < 40) ctx.Fail("path: perturbed hit %u times (under 40)", perturbed);
    if (hugeCounts < 40) ctx.Fail("path: drawn counts hit %u times (under 40)", hugeCounts);
    for (int k = 0; k < 4; ++k)
        if (slopes[k] < 40) ctx.Fail("path: slope bytes %d hit %u times (under 40)", k, slopes[k]);
}

// ======== HalfHipEdges (0x3ec6a0) ========

uint32_t gHalfHipAnswer = 0;

uint32_t __cdecl StandHalfHip(uint32_t i, uint32_t j, uint32_t xs, uint32_t ys, uint32_t risesX, uint32_t risesY)
{
    Ev(evHalfHip), Ev(i), Ev(j), Ev(xs), Ev(ys), Ev(risesX), Ev(risesY);
    return gHalfHipAnswer;
}

void RunHalfHipEdges(difftest::Context &ctx)
{
    using HalfHipFn = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
    const HalfHipFn original = ctx.Original<HalfHipFn>(0x3ec6a0);
    Cells cells;
    uint32_t rises[2][2] = {}, perturbed = 0, narrower[2] = {}, answers[2] = {};
    for (int phase = 0; phase < 2; ++phase) {
        std::optional<shape::StandIn> stand;
        if (phase == 0) stand.emplace(0x7ffc60u, &nTSWorld::RoofHalfHipEdges, &StandHalfHip);
        for (uint32_t seed = 0; seed < 1000; ++seed) {
            Blob outcome[2];
            for (int side = 0; side < 2; ++side) {
                BeginSide();
                std::mt19937 gen(seed * 2654435761u + 0x3ec6a0u + uint32_t(phase) * 0x9e3779b9u);
                BeginDiagRoof(kClasses[gen() % 14].vtable);
                gRoofObjectVT[0] = reinterpret_cast<void *>(&CountXPerturb);
                gRoofObjectVT[1] = reinterpret_cast<void *>(&CountYPerturb);
                for (uint32_t off = 0; off < kDiagSize; off += 4) PutBlockWord(gDiagRoof, off, uint32_t(gen()));
                PutBlockPointer(gDiagRoof, 0, gDiagRoofVT);
                PutBlockPointer(gDiagRoof, 8, &gFaces[0]);
                PutBlockPointer(gDiagRoof, 0xc, &F(kShape));
                PutBlockPointer(gDiagRoof, 0x10, &F(kNode));
                PutBlockPointer(gDiagRoof, kRoof, gRoofObjectVT);
                for (uint32_t off : {0x42u, 0x43u}) {
                    const uint32_t k = gen() % 4;
                    gDiagRoof[off] = k == 0 ? 0 : k == 1 ? 1 : k == 2 ? 0 : uint8_t(gen() | 1);
                }
                gCounts[0] = 1 + gen() % 12, gCounts[1] = 1 + gen() % 12;
                if (phase == 0 && gen() % 6 == 0) gCounts[gen() % 2] = uint32_t(gen());
                const uint32_t i = gen() % 5 ? gen() % (2 * gCounts[0] + 2) : uint32_t(gen());
                const uint32_t j = gen() % 5 ? gen() % (2 * gCounts[1] + 2) : uint32_t(gen());
                gHalfHipAnswer = gen() % 3 ? uint32_t(gen()) : gen() % 2;
                gMeshPerturb = gen() % 2, gMeshSeed = uint32_t(gen()), gMeshChanges = 0;
                if (side == 0) {
                    ++rises[gDiagRoof[0x42] != 0][gDiagRoof[0x43] != 0];
                    perturbed += gMeshPerturb;
                    if (phase == 1) ++narrower[gCounts[0] < gCounts[1]];
                }
                ctx.Mark(side ? "ours" : "original");
                difftest::AllocationCounter heap;
                const uint32_t r = side ? nTSSG::DiagonalRoofGeometry(*reinterpret_cast<nTSSG::cDiagonalGableRoof *>(gDiagRoof)).HalfHipEdges(i, j)
                                        : original(gDiagRoof, i, j);
                heap.Stop();
                if (side == 0 && phase == 1) ++answers[(r & 0xff) != 0];
                Blob b = svcfx::gEv;
                b.push_back(0xeeee), b.push_back(r & 0xff);
                b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
                b.push_back(gMeshChanges);
                BlockWords(b, gDiagRoof, kDiagSize);
                svcfx::CaptureFakes(b);
                outcome[side] = b;
            }
            ++ctx.cases;
            if (!svcfx::Same(ctx, outcome[0], outcome[1], phase ? "half hip edges (callee)" : "half hip edges", seed))
                return;
        }
    }
    for (int x = 0; x < 2; ++x)
        for (int y = 0; y < 2; ++y)
            if (rises[x][y] < 40) ctx.Fail("path: rises x %d y %d hit %u times (under 40)", x, y, rises[x][y]);
    if (perturbed < 40) ctx.Fail("path: perturbed hit %u times (under 40)", perturbed);
    for (int k = 0; k < 2; ++k) {
        if (narrower[k] < 40) ctx.Fail("path: x narrower %d hit %u times (under 40)", k, narrower[k]);
        if (answers[k] < 40) ctx.Fail("path: callee answer %d hit %u times (under 40)", k, answers[k]);
    }
}

// ======== slot 19: the Rebuilds (0x3ee830, 0x3eec30, 0x3eeac0, 0x3ee710) ========

void __fastcall StandDiagMesh(void *self, void *, Mesh *mesh) { Ev(evMesh), Ev(Norm(P(self))), Ev(Norm(P(mesh))); }

void __fastcall StandOurMesh(nTSSG::DiagonalRoofGeometry *geometry, void *, Mesh *mesh)
{
    StandDiagMesh(&geometry->scene, nullptr, mesh);
}

void RunRebuild(difftest::Context &ctx, uint32_t rva, uint32_t meshRva, void (DiagonalRoofGeometry::*ours)())
{
    using RebuildFn = void(__thiscall *)(void *);
    const RebuildFn original = ctx.Original<RebuildFn>(rva);
    const DiagClass *classes[14];
    unsigned classCount = 0;
    for (const DiagClass &c : kClasses)
        if (GameAddress<void *>(c.vtable)[19] == reinterpret_cast<void *>(original)) classes[classCount++] = &c;
    if (classCount == 0) {
        ctx.Fail("no diagonal class holds 0x%x at slot 19", rva);
        return;
    }
    Cells cells;
    // The class's mesh builder stood in on both sides (all four ours).
    void (DiagonalRoofGeometry::*meshOurs)(nGZSceneGraph::cIIndexedMeshBuilder *) = nullptr;
    for (const MeshBuilder &b : kMeshBuilders)
        if (b.rva == meshRva) meshOurs = b.ours;
    if (!meshOurs) {
        ctx.Fail("no mesh builder 0x%x", meshRva);
        return;
    }
    shape::CodePatch imageMesh(meshRva, shape::CodeOf(&StandDiagMesh));
    shape::CodePatch ourMesh(shape::MemberCode(meshOurs), shape::CodeOf(&StandOurMesh));
    uint32_t paths[2][2] = {}, members[4] = {}, perClass[14] = {};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        const bool cached = seed % 2, stateSet = seed / 2 % 2;
        const unsigned cls = seed / 4 % classCount;
        uint32_t memberKind = 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            BeginDiagRoof(classes[cls]->vtable);
            gDiagRoofVT[7] = reinterpret_cast<void *>(&RoofSlotPlain<7>);
            gDiagRoofVT[8] = reinterpret_cast<void *>(&RoofSlotPlain<8>);
            svcfx::AddRange(gShapeState, sizeof gShapeState, 0x7a0000);
            std::mt19937 g(seed * 2654435761u + rva);
            for (uint32_t off = 0; off < kDiagSize; off += 4) PutBlockWord(gDiagRoof, off, uint32_t(g()));
            PutBlockPointer(gDiagRoof, 0, gDiagRoofVT);
            const bool hasMesh = g() % 4 != 0, hasNode = g() % 4 != 0;
            memberKind = uint32_t(hasMesh) | uint32_t(hasNode) << 1;
            PutBlockPointer(gDiagRoof, 8, hasMesh ? &gFaces[0] : nullptr);
            PutBlockPointer(gDiagRoof, 0xc, &F(kShape));
            PutBlockPointer(gDiagRoof, 0x10, hasNode ? &F(kNode) : nullptr);
            DrawRoofObject(g);
            F(kMgr).Set(9, "d", &F(kLevel));
            F(kLevel).Set(94, "p");
            F(kShape).Set(52, "p", 0u, &ShapeState);
            F(kShape).Set(42, "d");
            F(kShape).Set(41, "pd");
            F(kShape).Set(34, "xx", 0u, &LogBindNames);
            gStateWord = stateSet ? (g() % 2 ? 1u : uint32_t(g()) | 0x100u) : 0u;
            gStateOwn = g() % 3 == 0;
            *GameAddress<void *>(kSgCell) = cached ? &F(kSys) : nullptr;
            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter heap;
            if (side) (nTSSG::DiagonalRoofGeometry(*reinterpret_cast<nTSSG::cDiagonalGableRoof *>(gDiagRoof)).*ours)();
            else original(gDiagRoof);
            heap.Stop();
            Blob b = svcfx::gEv;
            b.push_back(0xeeee), b.push_back(Norm(*GameAddress<uint32_t>(kSgCell)));
            b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
            BlockWords(b, gDiagRoof, kDiagSize);
            svcfx::CaptureFakes(b);
            outcome[side] = b;
        }
        ++paths[cached][stateSet], ++members[memberKind], ++perClass[cls];
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], classes[cls]->name, seed)) return;
    }
    for (int c = 0; c < 2; ++c)
        for (int s = 0; s < 2; ++s)
            if (paths[c][s] < 40) ctx.Fail("path: cell %d state word %d hit %u times (under 40)", c, s, paths[c][s]);
    for (int k = 0; k < 4; ++k)
        if (members[k] < 15) ctx.Fail("path: members %d hit %u times (under 15)", k, members[k]);
    for (unsigned k = 0; k < classCount; ++k)
        if (perClass[k] < 40) ctx.Fail("path: the %s hit %u times (under 40)", classes[k]->name, perClass[k]);
}

} // namespace
} // namespace sgroof

DIFF_TEST(DiagonalSGRoof_BuildMesh, 0x3ea450) { sgroof::RunMesh(ctx, 0); }
DIFF_TEST(DiagonalSGRoof_BuildSnowMesh, 0x3ea750) { sgroof::RunMesh(ctx, 1); }
DIFF_TEST(DiagonalSGRoof_BuildHalfGableMesh, 0x3ea7c0) { sgroof::RunMesh(ctx, 2); }
DIFF_TEST(DiagonalSGRoof_BuildHalfHippedMesh, 0x3eaa90) { sgroof::RunMesh(ctx, 3); }
DIFF_TEST(DiagonalSGRoof_BuildHippedMesh, 0x3eadb0) { sgroof::RunMesh(ctx, 4); }
DIFF_TEST(DiagonalSGRoof_HalfHipEdges, 0x3ec6a0) { sgroof::RunHalfHipEdges(ctx); }
DIFF_TEST(DiagonalSGRoof_RebuildHalfGable, 0x3ee830)
{
    sgroof::RunRebuild(ctx, 0x3ee830, 0x3ea7c0, &nTSSG::DiagonalRoofGeometry::RebuildHalfGable);
}
DIFF_TEST(DiagonalSGRoof_RebuildHipped, 0x3eec30)
{
    sgroof::RunRebuild(ctx, 0x3eec30, 0x3eadb0, &nTSSG::DiagonalRoofGeometry::RebuildHipped);
}
DIFF_TEST(DiagonalSGRoof_RebuildHalfHipped, 0x3eeac0)
{
    sgroof::RunRebuild(ctx, 0x3eeac0, 0x3eaa90, &nTSSG::DiagonalRoofGeometry::RebuildHalfHipped);
}
DIFF_TEST(DiagonalSGRoof_RebuildGableSnow, 0x3ee710)
{
    sgroof::RunRebuild(ctx, 0x3ee710, 0x3ea750, &nTSSG::DiagonalRoofGeometry::RebuildGableSnow);
}
