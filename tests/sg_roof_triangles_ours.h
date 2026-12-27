// Our side of the roof triangles (src/sg/RoofTriangles.h) for the tests: each class's compiler table and its
// constructor's code (the C names are /alternatename lines: the tables' in tests/sg_roof_triangles_vt.cpp, the
// constructors' in src/sg/RoofTriangles.slots.cpp).
#pragma once

#include "code_patch.h"
#include "shape.h"
#include "sg/RoofTriangles.h"

#include <cstdint>

extern "C" const uint8_t ts2_nTSSG_cBaseEvenTriangleFirst_vftable;
extern "C" const uint8_t ts2_nTSSG_cBaseEvenTriangleSecond_vftable;
extern "C" const uint8_t ts2_nTSSG_cBaseOddTriangleFirst_vftable;
extern "C" const uint8_t ts2_nTSSG_cBaseOddTriangleSecond_vftable;
extern "C" const uint8_t ts2_nTSSG_cSnowEvenTriangleFirst_vftable;
extern "C" const uint8_t ts2_nTSSG_cSnowEvenTriangleSecond_vftable;
extern "C" const uint8_t ts2_nTSSG_cSnowOddTriangleFirst_vftable;
extern "C" const uint8_t ts2_nTSSG_cSnowOddTriangleSecond_vftable;
extern "C" const uint8_t ts2_nTSSG_cEvenTriangleFirstGable_vftable;
extern "C" const uint8_t ts2_nTSSG_cEvenTriangleSecondGable_vftable;
extern "C" const uint8_t ts2_nTSSG_cOddTriangleFirstGable_vftable;
extern "C" const uint8_t ts2_nTSSG_cOddTriangleSecondGable_vftable;
extern "C" const uint8_t ts2_nTSSG_cEvenTriangleFirstHalfGable_vftable;
extern "C" const uint8_t ts2_nTSSG_cEvenTriangleSecondHalfGable_vftable;
extern "C" const uint8_t ts2_nTSSG_cOddTriangleFirstHalfGable_vftable;
extern "C" const uint8_t ts2_nTSSG_cOddTriangleSecondHalfGable_vftable;
extern "C" const uint8_t ts2_nTSSG_cEvenTriangleFirstHipped_vftable;
extern "C" const uint8_t ts2_nTSSG_cEvenTriangleSecondHipped_vftable;
extern "C" const uint8_t ts2_nTSSG_cOddTriangleFirstHipped_vftable;
extern "C" const uint8_t ts2_nTSSG_cOddTriangleSecondHipped_vftable;
extern "C" const uint8_t ts2_nTSSG_cEvenTriangleFirstHalfHipped_vftable;
extern "C" const uint8_t ts2_nTSSG_cEvenTriangleSecondHalfHipped_vftable;
extern "C" const uint8_t ts2_nTSSG_cOddTriangleFirstHalfHipped_vftable;
extern "C" const uint8_t ts2_nTSSG_cOddTriangleSecondHalfHipped_vftable;
extern "C" const uint8_t ts2_nTSSG_cEvenTriangleFirstMansard_vftable;
extern "C" const uint8_t ts2_nTSSG_cEvenTriangleSecondMansard_vftable;
extern "C" const uint8_t ts2_nTSSG_cOddTriangleFirstMansard_vftable;
extern "C" const uint8_t ts2_nTSSG_cOddTriangleSecondMansard_vftable;

namespace roofours {

// Ours<T>::Constructor(): our constructor's code (a stand-in target); Ours<T>::VTable(): our compiler table.
template <class T> struct Ours;

#define ROOF_TRIANGLE_OURS(A)                                                                                          \
    template <> struct Ours<nTSSG::A> {                                                                                \
        static const void *Constructor() { return &nTSSG_##A##_Constructor; }                                          \
        static void *const *VTable()                                                                                   \
        {                                                                                                              \
            return static_cast<void *const *>(static_cast<const void *>(&ts2_nTSSG_##A##_vftable));                    \
        }                                                                                                              \
    };
ROOF_TRIANGLE_OURS(cBaseEvenTriangleFirst)
ROOF_TRIANGLE_OURS(cBaseEvenTriangleSecond)
ROOF_TRIANGLE_OURS(cBaseOddTriangleFirst)
ROOF_TRIANGLE_OURS(cBaseOddTriangleSecond)
ROOF_TRIANGLE_OURS(cSnowEvenTriangleFirst)
ROOF_TRIANGLE_OURS(cSnowEvenTriangleSecond)
ROOF_TRIANGLE_OURS(cSnowOddTriangleFirst)
ROOF_TRIANGLE_OURS(cSnowOddTriangleSecond)
ROOF_TRIANGLE_OURS(cEvenTriangleFirstGable)
ROOF_TRIANGLE_OURS(cEvenTriangleSecondGable)
ROOF_TRIANGLE_OURS(cOddTriangleFirstGable)
ROOF_TRIANGLE_OURS(cOddTriangleSecondGable)
ROOF_TRIANGLE_OURS(cEvenTriangleFirstHalfGable)
ROOF_TRIANGLE_OURS(cEvenTriangleSecondHalfGable)
ROOF_TRIANGLE_OURS(cOddTriangleFirstHalfGable)
ROOF_TRIANGLE_OURS(cOddTriangleSecondHalfGable)
ROOF_TRIANGLE_OURS(cEvenTriangleFirstHipped)
ROOF_TRIANGLE_OURS(cEvenTriangleSecondHipped)
ROOF_TRIANGLE_OURS(cOddTriangleFirstHipped)
ROOF_TRIANGLE_OURS(cOddTriangleSecondHipped)
ROOF_TRIANGLE_OURS(cEvenTriangleFirstHalfHipped)
ROOF_TRIANGLE_OURS(cEvenTriangleSecondHalfHipped)
ROOF_TRIANGLE_OURS(cOddTriangleFirstHalfHipped)
ROOF_TRIANGLE_OURS(cOddTriangleSecondHalfHipped)
ROOF_TRIANGLE_OURS(cEvenTriangleFirstMansard)
ROOF_TRIANGLE_OURS(cEvenTriangleSecondMansard)
ROOF_TRIANGLE_OURS(cOddTriangleFirstMansard)
ROOF_TRIANGLE_OURS(cOddTriangleSecondMansard)
#undef ROOF_TRIANGLE_OURS

// Our body behind a virtual member of T (read from T's own table, so not T's derived classes' overrides).
template <class T, class M> void *Body(M member) { return shape::VirtualMemberCode(member, Ours<T>::VTable()); }

// The gable triangles' slot 3 (SetNormalCopy) stood in on both sides: the game's 0x414870 (the even first's) and
// 0x414890 (shared by the other three), ours each instantiation's body (the consumers call it on a concrete local).
struct SetNormalStandIns {
    template <class First, class Others>
    SetNormalStandIns(First first, Others others)
        : evenFirst(0x414870u, Body<nTSSG::cEvenTriangleFirstGable>(&nTSSG::cEvenTriangleFirstGable::SetNormalCopy), first),
          evenSecond(0x414890u, Body<nTSSG::cEvenTriangleSecondGable>(&nTSSG::cEvenTriangleSecondGable::SetNormalCopy),
                     others),
          oddFirst(0x414890u, Body<nTSSG::cOddTriangleFirstGable>(&nTSSG::cOddTriangleFirstGable::SetNormalCopy), others),
          oddSecond(0x414890u, Body<nTSSG::cOddTriangleSecondGable>(&nTSSG::cOddTriangleSecondGable::SetNormalCopy),
                    others)
    {
    }
    shape::StandIn evenFirst, evenSecond, oddFirst, oddSecond;
};

} // namespace roofours
