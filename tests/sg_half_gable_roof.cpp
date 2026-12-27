// Narrowing (lane 261210g): BuildMesh's four group names (cells 0x100f964, 0x100fd94, 0x100fd98, 0x100fd9c) are
// read-only constants in src/sg/RoofGlobals.h; FaceGroupName (tests/sg_base_roof_fixture.h) compares their text.
//
// Differential tests for the half gable scene roofs (lane 261116k, scenegraph row LT3f; src/sg/cHalfGableRoof.cpp and
// slot 14 in src/sg/cGableRoof.cpp): nTSSG::cHalfGableRoof and cPagodaHalfGableRoof. Hook shape, on the gable tests'
// fixtures and runners (tests/sg_gable_roof_common.h; what they draw and compare is in tests/sg_gable_roof.cpp's header):
// - AddTopFaces (slot 14, 0x3e1f50), at both x87 precisions, through the half gable's vtable: the gable's draws and
//   stand-ins with the half gable triangle constructors (0x412ae0, 0x412cf0, 0x412f00, 0x413110) stood in; GetRoofs is
//   never asked (its fake logs).
// - The pagoda half gable's AddTopFaces (slot 14, 0x3e6ce0), the same through its vtable, with the pagoda gable's
//   stand-ins (0x3ed7e0, the triangles' slot 3) and 0x7fea40 (the half gable heights) for the local vector.
// - BuildMesh (0x3eb440, from slot 19 only), at both precisions, through both classes' vtables: the base elevation (NaN,
//   infinities, -0, denormals), the roof object's +0x25, +0x26 and +0x27 (0, 1, junk) and the counts drawn; the roof's
//   slots 9, 11, 12, 14 and the mesh's 0, 1, 10, 27 log. Path counters: each of the four normal pairs.
// - Rebuild (slot 19, 0x3ef570, both classes'): the gable's Rebuild runner with 0x3eb440 stood in.
// - The destructors (0x3d3780, 0x3d3e60) and deleting destructors (slot 3: 0x3d4650, 0x3d47d0): the gable's runner.
#include "sg_gable_roof_common.h"

#include "sg/cHalfGableRoof.h"

#include <cstdint>
#include <random>

namespace sgroof {
namespace {

using nTSSG::cHalfGableRoof;
using nTSSG::cPagodaHalfGableRoof;

const TopFacesCase kHalfTopFaces = {
    "half gable top faces", 0x3e1f50, 1, {cHalfGableRoof::kVTable, 0, 0}, {"half gable", nullptr, nullptr},
    false, false, {0x412ae0, 0x412cf0, 0x412f00, 0x413110}, &OurTopFaces<cHalfGableRoof>,
};

const TopFacesCase kPagodaTopFaces = {
    "pagoda half gable top faces", 0x3e6ce0, 1, {cPagodaHalfGableRoof::kVTable, 0, 0}, {"pagoda half gable", nullptr, nullptr},
    false, true, {0x412ae0, 0x412cf0, 0x412f00, 0x413110}, &OurTopFaces<cPagodaHalfGableRoof>, true,
};

constexpr uint32_t kVTables[2] = {cHalfGableRoof::kVTable, cPagodaHalfGableRoof::kVTable};
static const char *const kClassNames[2] = {"half gable", "pagoda half gable"};

// ======== 0x3eb440: BuildMesh ========

void RunBuildMesh(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *, Mesh *)>(0x3eb440);
    Cells cells;
    uint32_t pairs[2][2] = {}, nanCases = 0;
    SidesAtBothPrecisions(ctx, "half gable mesh", 600, true, [&](uint32_t draw, int side) {
        BeginSide();
        std::mt19937 gen(draw * 2654435761u + 0x3eb440u);
        BeginBigRoof(kVTables[draw % 2]);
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
        gCounts[0] = gen() % 8 ? DrawVertexCount(gen) : uint32_t(gen()), gCounts[1] = gen() % 8 ? DrawVertexCount(gen) : uint32_t(gen());
        const bool nan = gen() % 8 == 0;
        PutFloat(gBigRoof, 0x60, nan ? QuietNaN(gen) : gen() % 3 ? Nice(gen, 2.0f) : Wide(gen, 2.0f));
        if (side == 0 && draw < 0x100000) {
            const bool alongY = gRoofObject[0x25] != 0;
            ++pairs[alongY][(alongY ? gRoofObject[0x27] : gRoofObject[0x26]) != 0];
            nanCases += nan;
        }
        Face *mesh = &gFaces[1 + gen() % 3];
        ctx.Mark(side ? "ours" : "original");
        difftest::AllocationCounter heap;
        if (side) reinterpret_cast<cHalfGableRoof *>(gBigRoof)->BuildMesh(reinterpret_cast<Mesh *>(mesh));
        else original(gBigRoof, reinterpret_cast<Mesh *>(mesh));
        heap.Stop();
        Blob b = svcfx::gEv;
        b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
        BlockWords(b, gBigRoof, cHalfGableRoof::kSize);
        svcfx::CaptureFakes(b);
        return b;
    });
    for (int a = 0; a < 2; ++a)
        for (int r = 0; r < 2; ++r)
            if (pairs[a][r] < 40) ctx.Fail("path: along %c, rises %d hit %u times (under 40)", a ? 'y' : 'x', r, pairs[a][r]);
    if (nanCases < 40) ctx.Fail("path: NaN base elevation hit %u times (under 40)", nanCases);
}

const DestructorCase kDestructors[2] = {
    {"half gable", cHalfGableRoof::kVTable, 0x3d3780, 0x3d4650, cHalfGableRoof::kSize, false,
     &OurDestruct<cHalfGableRoof>, &OurDeleting<sgcode_cHalfGableRoofDelete>},
    {"pagoda half gable", cPagodaHalfGableRoof::kVTable, 0x3d3e60, 0x3d47d0, cPagodaHalfGableRoof::kSize, false,
     &OurDestruct<cPagodaHalfGableRoof>, &OurDeleting<sgcode_cPagodaHalfGableRoofDelete>},
};

} // namespace
} // namespace sgroof

DIFF_TEST(HalfGableRoof_AddTopFaces, 0x3e1f50)
{
    sgroof::RunAddTopFaces<nTSSG::cEvenTriangleFirstHalfGable, nTSSG::cEvenTriangleSecondHalfGable,
                           nTSSG::cOddTriangleFirstHalfGable, nTSSG::cOddTriangleSecondHalfGable>(ctx, sgroof::kHalfTopFaces);
}
DIFF_TEST(HalfGableRoof_PagodaAddTopFaces, 0x3e6ce0)
{
    sgroof::RunAddTopFaces<nTSSG::cEvenTriangleFirstHalfGable, nTSSG::cEvenTriangleSecondHalfGable,
                           nTSSG::cOddTriangleFirstHalfGable, nTSSG::cOddTriangleSecondHalfGable>(ctx, sgroof::kPagodaTopFaces);
}
DIFF_TEST(HalfGableRoof_BuildMesh, 0x3eb440) { sgroof::RunBuildMesh(ctx); }
DIFF_TEST(HalfGableRoof_Rebuild, 0x3ef570)
{
    sgroof::RunRebuildOf(ctx, "half gable", sgroof::kVTables[0], 0x3ef570, 0x3eb440, &nTSSG::cHalfGableRoof::BuildMesh,
                         &sgroof::OurRebuild<nTSSG::cHalfGableRoof>);
}
DIFF_TEST(HalfGableRoof_PagodaRebuild, 0x3ef570)
{
    sgroof::RunRebuildOf(ctx, "pagoda half gable", sgroof::kVTables[1], 0x3ef570, 0x3eb440,
                         &nTSSG::cHalfGableRoof::BuildMesh, &sgroof::OurRebuild<nTSSG::cHalfGableRoof>);
}
DIFF_TEST(HalfGableRoof_Destruct, 0x3d3780) { sgroof::RunDestructors(ctx, sgroof::kDestructors[0], false); }
DIFF_TEST(HalfGableRoof_DeletingDestructor, 0x3d4650) { sgroof::RunDestructors(ctx, sgroof::kDestructors[0], true); }
DIFF_TEST(HalfGableRoof_PagodaDestruct, 0x3d3e60) { sgroof::RunDestructors(ctx, sgroof::kDestructors[1], false); }
DIFF_TEST(HalfGableRoof_PagodaDeletingDestructor, 0x3d47d0) { sgroof::RunDestructors(ctx, sgroof::kDestructors[1], true); }
