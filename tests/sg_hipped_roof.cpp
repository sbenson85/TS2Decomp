// Differential tests for the plain hipped scene roofs (lane 261212p, row WL-RF2a of docs/subsystems/world-lot.md;
// src/sg/cHippedRoof.cpp and slot 14 in src/sg/cGableRoof.cpp): nTSSG::cHippedRoof, cHalfHippedRoof, cMansardRoof and
// cPagodaHippedRoof. On the gable tests' fixtures and runners (tests/sg_gable_roof_common.h; what they draw and compare
// is in tests/sg_gable_roof.cpp's header):
// - AddTopFaces (slot 14), at both x87 precisions, through each class's vtable (checked to hold the body):
//   - the hipped's 0x3e3c20 and the mansard's 0x3e4b00 with their triangle constructors stood in (0x412b90, 0x412da0,
//     0x412fb0, 0x4131c0 hipped; 0x412be0, 0x412df0, 0x413000, 0x413210 mansard). The mansard's slope index (0x3f01f0)
//     runs whole on both sides: it is tested on its own below.
//   - the half hipped's 0x3e2cf0 with its constructors (0x412b30, 0x412d40, 0x412f50, 0x413160), which take the two
//     rise flags (logged whole and counted per pair); the roof object's corners are drawn equal, +-0 or NaN as well, so
//     each flag sees its "not greater" sides.
//   - the pagoda hipped's 0x3e7800 with the pagoda gable's stand-ins (0x3ed7e0, the triangles' slot 3), the hipped
//     constructors and 0x7f65b0 (the hip heights) for the local vector.
//   GetRoofs is never asked (its fake logs).
// - BuildMesh (0x3eb770 hipped / half hipped / pagoda; 0x3eba80 mansard; only called from Rebuild), at both precisions,
//   through each holder's vtable: the base elevation (NaN, infinities, -0, denormals) and the counts drawn; the roof's
//   slots 9, 11, 12, 14 and the mesh's log. Path counter: NaN base elevation, and each class.
// - Rebuild (slot 19: 0x3ef6e0 for the three, 0x3ef850 for the mansard): the gable's Rebuild runner with the BuildMesh
//   body stood in.
// - MansardNormalSlopeIndex (0x3f01f0, called directly): every pair of a value list around +-0.1f (the floats each side,
//   zeros of both signs, denormals, infinities, NaNs of both signs) for x and y, then 20000 drawn normals; each answer
//   and the NaN cases counted.
// - The destructors and deleting destructors are tested with the constructors in tests/sg_snow_roof_types.cpp.
#include "sg_gable_roof_common.h"

#include "sg/cHippedRoof.h"

#include <cmath>
#include <cstdint>
#include <random>

namespace sgroof {
namespace {

using nTSSG::cHalfHippedRoof;
using nTSSG::cHippedRoof;
using nTSSG::cMansardRoof;
using nTSSG::cPagodaHippedRoof;

// The half hipped's rise flags read the scene roof's own corners (inline roof +8 / +0x14 x, +0xc / +0x18 y; not slot
// 18's roof object): drawn equal, +-0 or NaN in some cases, so "not greater" is reached by more than the drawn order.
void DrawRiseCorners(std::mt19937 &gen)
{
    uint8_t *roof = gBlock + kRoof;
    for (uint32_t axis = 0; axis < 2; ++axis) {
        const uint32_t lo = 8 + 4 * axis, hi = 0x14 + 4 * axis;
        switch (gen() % 6) {
        case 0: PutBlockWord(roof, hi, BlockWord(roof, lo)); break;
        case 1: PutFloat(roof, lo, gen() % 2 ? 0.0f : -0.0f), PutFloat(roof, hi, gen() % 2 ? 0.0f : -0.0f); break;
        case 2: PutFloat(roof, gen() % 2 ? lo : hi, QuietNaN(gen)); break;
        default: PutFloat(roof, lo, Nice(gen, 8.0f)), PutFloat(roof, hi, Nice(gen, 8.0f)); break;
        }
    }
}

const TopFacesCase kHippedTopFaces = {
    "hipped top faces", 0x3e3c20, 1, {cHippedRoof::kVTable, 0, 0}, {"hipped", nullptr, nullptr},
    false, false, {0x412b90, 0x412da0, 0x412fb0, 0x4131c0}, &OurTopFaces<cHippedRoof>,
};

const TopFacesCase kHalfHippedTopFaces = {
    "half hipped top faces", 0x3e2cf0, 1, {cHalfHippedRoof::kVTable, 0, 0}, {"half hipped", nullptr, nullptr},
    false, false, {0x412b30, 0x412d40, 0x412f50, 0x413160}, &OurTopFaces<cHalfHippedRoof>,
    false, false, true, &DrawRiseCorners,
};

const TopFacesCase kMansardTopFaces = {
    "mansard top faces", 0x3e4b00, 1, {cMansardRoof::kVTable, 0, 0}, {"mansard", nullptr, nullptr},
    false, false, {0x412be0, 0x412df0, 0x413000, 0x413210}, &OurTopFaces<cMansardRoof>,
};

const TopFacesCase kPagodaTopFaces = {
    "pagoda hipped top faces", 0x3e7800, 1, {cPagodaHippedRoof::kVTable, 0, 0}, {"pagoda hipped", nullptr, nullptr},
    false, true, {0x412b90, 0x412da0, 0x412fb0, 0x4131c0}, &OurTopFaces<cPagodaHippedRoof>,
    false, true,
};

// ======== 0x3eb770 / 0x3eba80: BuildMesh ========

using OurMesh = void (*)(uint8_t *block, Mesh *mesh);
template <class Roof> void OurBuildMesh(uint8_t *block, Mesh *mesh)
{
    reinterpret_cast<Roof *>(block)->Roof::BuildMesh(reinterpret_cast<nGZSceneGraph::cIIndexedMeshBuilder *>(mesh));
}

void RunBuildMesh(difftest::Context &ctx, const char *what, uint32_t rva, unsigned classes, const uint32_t *vtables,
                  const OurMesh *ours)
{
    auto original = ctx.Original<void(__thiscall *)(void *, Mesh *)>(rva);
    Cells cells;
    uint32_t perClass[3] = {}, nanCases = 0;
    SidesAtBothPrecisions(ctx, what, 600, true, [&](uint32_t draw, int side) {
        BeginSide();
        std::mt19937 gen(draw * 2654435761u + rva);
        const unsigned cls = draw % classes;
        BeginBigRoof(vtables[cls]);
        gBigRoofVT[9] = reinterpret_cast<void *>(&RoofSlot9);
        gBigRoofVT[11] = reinterpret_cast<void *>(&RoofSlotMesh<11>);
        gBigRoofVT[12] = reinterpret_cast<void *>(&RoofSlot12);
        gBigRoofVT[14] = reinterpret_cast<void *>(&RoofSlot14);
        for (uint32_t off = 0; off < sizeof gBigRoof; off += 4) PutBlockWord(gBigRoof, off, uint32_t(gen()));
        PutBlockPointer(gBigRoof, 0, gBigRoofVT);
        PutBlockPointer(gBigRoof, 8, &gFaces[0]);
        PutBlockPointer(gBigRoof, 0xc, &F(kShape));
        PutBlockPointer(gBigRoof, 0x10, &F(kNode));
        DrawRoofObject(gen);
        gCounts[0] = gen() % 8 ? DrawVertexCount(gen) : uint32_t(gen());
        gCounts[1] = gen() % 8 ? DrawVertexCount(gen) : uint32_t(gen());
        const bool nan = gen() % 8 == 0;
        PutFloat(gBigRoof, 0x60, nan ? QuietNaN(gen) : gen() % 3 ? Nice(gen, 2.0f) : Wide(gen, 2.0f));
        if (side == 0 && draw < 0x100000) ++perClass[cls], nanCases += nan;
        Face *mesh = &gFaces[1 + gen() % 3];
        ctx.Mark(side ? "ours" : "original");
        difftest::AllocationCounter heap;
        if (side) ours[cls](gBigRoof, reinterpret_cast<Mesh *>(mesh));
        else original(gBigRoof, reinterpret_cast<Mesh *>(mesh));
        heap.Stop();
        Blob b = svcfx::gEv;
        b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
        BlockWords(b, gBigRoof, cHippedRoof::kSize);
        svcfx::CaptureFakes(b);
        return b;
    });
    for (unsigned k = 0; k < classes; ++k)
        if (perClass[k] < 40) ctx.Fail("path: class %u hit %u times (under 40)", k, perClass[k]);
    if (nanCases < 40) ctx.Fail("path: NaN base elevation hit %u times (under 40)", nanCases);
}

constexpr uint32_t kHippedMeshVTables[3] = {cHippedRoof::kVTable, cHalfHippedRoof::kVTable, cPagodaHippedRoof::kVTable};
constexpr OurMesh kHippedMeshOurs[3] = {&OurBuildMesh<cHippedRoof>, &OurBuildMesh<cHalfHippedRoof>,
                                       &OurBuildMesh<cPagodaHippedRoof>};
constexpr uint32_t kMansardMeshVTables[1] = {cMansardRoof::kVTable};
constexpr OurMesh kMansardMeshOurs[1] = {&OurBuildMesh<cMansardRoof>};

// ======== 0x3f01f0: MansardNormalSlopeIndex ========

float Fl(uint32_t bits)
{
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

void RunSlopeIndex(difftest::Context &ctx)
{
    auto original = ctx.Original<uint32_t(__cdecl *)(const float *)>(0x3f01f0);
    const float tenth = 0.1f;
    const float values[] = {
        tenth, -tenth, std::nextafter(tenth, 1.0f), std::nextafter(tenth, 0.0f), std::nextafter(-tenth, -1.0f),
        std::nextafter(-tenth, 0.0f), 0.0f, -0.0f, Fl(1), Fl(0x80000001u), 1.0f, -1.0f, 0.7071f, -0.7071f,
        INFINITY, -INFINITY, Fl(0x7fc00000u), Fl(0xffc00000u), Fl(0x7f800001u), Fl(0xff812345u), 0.5f, -0.05f};
    uint32_t answers[5] = {}, nanX = 0, nanY = 0;
    const auto check = [&](const float (&n)[3]) {
        const uint32_t want = original(n), got = nTSSG::MansardNormalSlopeIndex(n);
        ++ctx.cases;
        if (want != got) {
            ctx.Fail("(0x%08x, 0x%08x, 0x%08x): original %u, ours %u", Bits(n[0]), Bits(n[1]), Bits(n[2]), want, got);
            return false;
        }
        if (want < 5) ++answers[want];
        nanX += std::isnan(n[0]), nanY += std::isnan(n[1]);
        return true;
    };
    for (float x : values)
        for (float y : values) {
            const float n[3] = {x, y, 1.0f};
            if (!check(n)) return;
        }
    std::mt19937 gen(0x3f01f0u);
    for (uint32_t i = 0; i < 20000; ++i) {
        float n[3];
        for (float &v : n) {
            const uint32_t k = gen() % 4;
            v = k == 0 ? values[gen() % (sizeof values / sizeof values[0])]
                : k == 1 ? Fl(uint32_t(gen()))
                         : (float(int32_t(gen() % 4001)) - 2000.0f) / 10000.0f;
        }
        if (!check(n)) return;
    }
    for (uint32_t a = 0; a < 5; ++a)
        if (answers[a] < 40) ctx.Fail("path: answer %u hit %u times (under 40)", a, answers[a]);
    if (nanX < 40 || nanY < 40) ctx.Fail("path: NaN x %u / NaN y %u times (under 40)", nanX, nanY);
}

} // namespace
} // namespace sgroof

DIFF_TEST(HippedRoof_AddTopFaces, 0x3e3c20)
{
    sgroof::RunAddTopFaces<nTSSG::cEvenTriangleFirstHipped, nTSSG::cEvenTriangleSecondHipped,
                           nTSSG::cOddTriangleFirstHipped, nTSSG::cOddTriangleSecondHipped>(ctx, sgroof::kHippedTopFaces);
}
DIFF_TEST(HippedRoof_HalfHippedAddTopFaces, 0x3e2cf0)
{
    sgroof::RunAddTopFaces<nTSSG::cEvenTriangleFirstHalfHipped, nTSSG::cEvenTriangleSecondHalfHipped,
                           nTSSG::cOddTriangleFirstHalfHipped, nTSSG::cOddTriangleSecondHalfHipped>(
        ctx, sgroof::kHalfHippedTopFaces);
}
DIFF_TEST(HippedRoof_MansardAddTopFaces, 0x3e4b00)
{
    sgroof::RunAddTopFaces<nTSSG::cEvenTriangleFirstMansard, nTSSG::cEvenTriangleSecondMansard,
                           nTSSG::cOddTriangleFirstMansard, nTSSG::cOddTriangleSecondMansard>(ctx, sgroof::kMansardTopFaces);
}
DIFF_TEST(HippedRoof_PagodaAddTopFaces, 0x3e7800)
{
    sgroof::RunAddTopFaces<nTSSG::cEvenTriangleFirstHipped, nTSSG::cEvenTriangleSecondHipped,
                           nTSSG::cOddTriangleFirstHipped, nTSSG::cOddTriangleSecondHipped>(ctx, sgroof::kPagodaTopFaces);
}
DIFF_TEST(HippedRoof_BuildMesh, 0x3eb770)
{
    sgroof::RunBuildMesh(ctx, "hipped mesh", 0x3eb770, 3, sgroof::kHippedMeshVTables, sgroof::kHippedMeshOurs);
}
DIFF_TEST(HippedRoof_MansardBuildMesh, 0x3eba80)
{
    sgroof::RunBuildMesh(ctx, "mansard mesh", 0x3eba80, 1, sgroof::kMansardMeshVTables, sgroof::kMansardMeshOurs);
}
DIFF_TEST(HippedRoof_Rebuild, 0x3ef6e0)
{
    sgroof::RunRebuildOf(ctx, "hipped", nTSSG::cHippedRoof::kVTable, 0x3ef6e0, 0x3eb770, &nTSSG::cHippedRoof::BuildMesh,
                         &sgroof::OurRebuild<nTSSG::cHippedRoof>);
}
DIFF_TEST(HippedRoof_HalfHippedRebuild, 0x3ef6e0)
{
    sgroof::RunRebuildOf(ctx, "half hipped", nTSSG::cHalfHippedRoof::kVTable, 0x3ef6e0, 0x3eb770,
                         &nTSSG::cHalfHippedRoof::BuildMesh, &sgroof::OurRebuild<nTSSG::cHalfHippedRoof>);
}
DIFF_TEST(HippedRoof_PagodaRebuild, 0x3ef6e0)
{
    sgroof::RunRebuildOf(ctx, "pagoda hipped", nTSSG::cPagodaHippedRoof::kVTable, 0x3ef6e0, 0x3eb770,
                         &nTSSG::cHippedRoof::BuildMesh, &sgroof::OurRebuild<nTSSG::cHippedRoof>);
}
DIFF_TEST(HippedRoof_MansardRebuild, 0x3ef850)
{
    sgroof::RunRebuildOf(ctx, "mansard", nTSSG::cMansardRoof::kVTable, 0x3ef850, 0x3eba80, &nTSSG::cMansardRoof::BuildMesh,
                         &sgroof::OurRebuild<nTSSG::cMansardRoof>);
}
DIFF_TEST(HippedRoof_MansardNormalSlopeIndex, 0x3f01f0) { sgroof::RunSlopeIndex(ctx); }
