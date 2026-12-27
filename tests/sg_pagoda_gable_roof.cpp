// Differential tests for the pagoda gable scene roof (lane 261116k, scenegraph row LT3f; src/sg/cPagodaGableRoof.cpp and
// slot 14 in src/sg/cGableRoof.cpp): nTSSG::cPagodaGableRoof. Hook shape, on the gable tests' fixtures and runners
// (tests/sg_gable_roof_common.h; what they draw and compare is in tests/sg_gable_roof.cpp's header):
// - AddTopFaces (slot 14, 0x3e59f0), at both x87 precisions, through the pagoda gable's vtable: the gable's draws and
//   stand-ins (its triangle constructors), with 0x3ed7e0 for the cover test, 0x7fe920 (the gable heights into the local
//   vector) and the triangles' slot 3 (0x414870, 0x414890) stood in on both sides (tests/sg_gable_roof_common.h).
// - The destructor (0x3d3dc0) and deleting destructor (slot 3, 0x3d4790): the gable's runner.
// 0x3ed7e0 itself is tested in tests/sg_roof_cover.cpp.
#include "sg_gable_roof_common.h"

#include "sg/cPagodaGableRoof.h"

namespace sgroof {
namespace {

using nTSSG::cPagodaGableRoof;

const TopFacesCase kPagodaTopFaces = {
    "pagoda top faces", 0x3e59f0, 1, {cPagodaGableRoof::kVTable, 0, 0}, {"pagoda gable", nullptr, nullptr},
    true, true, {0x412a20, 0x412c30, 0x412e40, 0x413050}, &OurTopFaces<cPagodaGableRoof>,
};

const DestructorCase kDestructor = {
    "pagoda gable", cPagodaGableRoof::kVTable, 0x3d3dc0, 0x3d4790, cPagodaGableRoof::kSize, false,
    &OurDestruct<cPagodaGableRoof>, &OurDeleting<sgcode_cPagodaGableRoofDelete>,
};

} // namespace
} // namespace sgroof

DIFF_TEST(PagodaGableRoof_AddTopFaces, 0x3e59f0)
{
    sgroof::RunAddTopFaces<nTSSG::cEvenTriangleFirstGable, nTSSG::cEvenTriangleSecondGable, nTSSG::cOddTriangleFirstGable,
                           nTSSG::cOddTriangleSecondGable>(ctx, sgroof::kPagodaTopFaces);
}
DIFF_TEST(PagodaGableRoof_Destruct, 0x3d3dc0) { sgroof::RunDestructors(ctx, sgroof::kDestructor, false); }
DIFF_TEST(PagodaGableRoof_DeletingDestructor, 0x3d4790) { sgroof::RunDestructors(ctx, sgroof::kDestructor, true); }
