#include "hook/hooks.h"
#include "sg/RoofTriangles.h"

namespace {

using namespace nTSSG;

// Lanes 261116g, 261126ad, 261210b (row LT3i): the roof triangles' constructors, Emit with its two owner helpers, the
// corner mirror, and the slots original code outside this family still reaches. cBasePolygon's own constructor
// (0x4129e0) is called only by the four base constructors below, so it is replaced through them. The other slots are
// held only by this family's vtables, which only the constructors below store: they are replaced through those
// constructors (db/status/RoofTriangles.jsonl, "in_effect": "callers").
const HookSpec kHooks[] = {
    {"FUN_a04125a0", 0x4125a0, 32, 0xbabb0ec7,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cBaseEvenTriangleFirst>::Construct)},
    {"FUN_a04126b0", 0x4126b0, 32, 0x6e1d8935,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cBaseEvenTriangleSecond>::Construct)},
    {"FUN_a04127c0", 0x4127c0, 32, 0x94af09a4,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cBaseOddTriangleFirst>::Construct)},
    {"FUN_a04128d0", 0x4128d0, 32, 0xa96a2b63,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cBaseOddTriangleSecond>::Construct)},
    {"FUN_a0413260", 0x413260, 32, 0xf60e2452,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cSnowEvenTriangleFirst>::Construct)},
    {"FUN_a04132a0", 0x4132a0, 32, 0xf60e2452,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cSnowEvenTriangleSecond>::Construct)},
    {"FUN_a04132e0", 0x4132e0, 32, 0xf60e2452,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cSnowOddTriangleFirst>::Construct)},
    {"FUN_a0413320", 0x413320, 32, 0xf60e2452,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cSnowOddTriangleSecond>::Construct)},
    {"FUN_a0412a20", 0x412a20, 32, 0xda89dea6,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cEvenTriangleFirstGable>::ConstructGable)},
    {"FUN_a0412c30", 0x412c30, 32, 0xda89dea6,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cEvenTriangleSecondGable>::ConstructGable)},
    {"FUN_a0412e40", 0x412e40, 32, 0xda89dea6,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cOddTriangleFirstGable>::ConstructGable)},
    {"FUN_a0413050", 0x413050, 32, 0xda89dea6,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cOddTriangleSecondGable>::ConstructGable)},
    {"FUN_a0412ae0", 0x412ae0, 32, 0x860efea6,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cEvenTriangleFirstHalfGable>::ConstructGable)},
    {"FUN_a0412cf0", 0x412cf0, 32, 0x860efea6,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cEvenTriangleSecondHalfGable>::ConstructGable)},
    {"FUN_a0412f00", 0x412f00, 32, 0x860efea6,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cOddTriangleFirstHalfGable>::ConstructGable)},
    {"FUN_a0413110", 0x413110, 32, 0x860efea6,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cOddTriangleSecondHalfGable>::ConstructGable)},
    {"FUN_a0412b90", 0x412b90, 32, 0x860efea6,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cEvenTriangleFirstHipped>::ConstructGable)},
    {"FUN_a0412da0", 0x412da0, 32, 0x860efea6,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cEvenTriangleSecondHipped>::ConstructGable)},
    {"FUN_a0412fb0", 0x412fb0, 32, 0x860efea6,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cOddTriangleFirstHipped>::ConstructGable)},
    {"FUN_a04131c0", 0x4131c0, 32, 0x860efea6,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cOddTriangleSecondHipped>::ConstructGable)},
    {"FUN_a0412b30", 0x412b30, 32, 0xa201c351,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cEvenTriangleFirstHalfHipped>::ConstructHalfHipped)},
    {"FUN_a0412d40", 0x412d40, 32, 0xa201c351,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cEvenTriangleSecondHalfHipped>::ConstructHalfHipped)},
    {"FUN_a0412f50", 0x412f50, 32, 0xa201c351,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cOddTriangleFirstHalfHipped>::ConstructHalfHipped)},
    {"FUN_a0413160", 0x413160, 32, 0xa201c351,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cOddTriangleSecondHalfHipped>::ConstructHalfHipped)},
    {"FUN_a0412be0", 0x412be0, 32, 0x860efea6,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cEvenTriangleFirstMansard>::ConstructGable)},
    {"FUN_a0412df0", 0x412df0, 32, 0x860efea6,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cEvenTriangleSecondMansard>::ConstructGable)},
    {"FUN_a0413000", 0x413000, 32, 0x860efea6,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cOddTriangleFirstMansard>::ConstructGable)},
    {"FUN_a0413210", 0x413210, 32, 0x860efea6,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cOddTriangleSecondMansard>::ConstructGable)},
    {"RoofTriangle_Emit", 0x413510, 32, 0x2d9d98dd, MemberAddress(&cBasePolygon::Emit)},
    {"FUN_a0413e20", 0x413e20, 13, 0xc3239d0f, MemberAddress(&cBasePolygon::BeginGroup)},
    {"FUN_a04145e0", 0x4145e0, 13, 0xa74f580b, MemberAddress(&cBasePolygon::EndGroup)},
    {"FUN_a04147b0", 0x4147b0, 32, 0x22b13067, MemberAddress(&cRoofTriangle::MirrorCorner)},
};

// Slots original code still reaches: slot 0 from the polygon at 0x7a2bd5, slot 1 of the "first" base triangles from
// the global-namespace roof triangles' vtables (0xdfe83c and 0xdfe8ac and their subclasses'), and slot 3 from the
// pagoda roofs (0x3e7d8b, and three sites for the shared body).
const HookSpec kSlotHooks[] = {
    {"nTSSG_cBasePolygon_vf0", 0x413360, 32, 0xb3e50f2d, 
     reinterpret_cast<void *>(&RoofTriangleAdapters<cBasePolygon>::AddNormalIndices)},
    {"shared_vf_413540", 0x413540, 32, 0xaa4a450d,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cBaseEvenTriangleFirst>::AddPositionIndices)},
    {"shared_vf_4136a0", 0x4136a0, 32, 0x5ad7ffbb,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cBaseOddTriangleFirst>::AddPositionIndices)},
    {"nTSSG_cEvenTriangleFirstGable_vf3", 0x414870, 21, 0xcf9ffc7c,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cEvenTriangleFirstGable>::SetNormalCopy)},
    {"shared_vf_414890", 0x414890, 21, 0xea8a8ce2,
     reinterpret_cast<void *>(&RoofTriangleAdapters<cEvenTriangleSecondGable>::SetNormalCopy)},
};

REGISTER_HOOKS(kHooks);
REGISTER_HOOKS(kSlotHooks);

} // namespace
