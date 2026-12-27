#include "hook/hooks.h"
#include "simantics/PrimX.h"
#include "world/WorldStructureQueries.h"

namespace {

// SimAntics primitive handlers (called from cTSObject::vf332's switch), lane X.
const HookSpec kHooks[] = {
    {"Prim_73_Debug", 0x586560, 32, 0xe2ab48a6, MemberAddress(&PrimXObject::Prim73)},
    {"Prim_2E_Snap", 0x5a5210, 32, 0x5aa1e59b, MemberAddress(&PrimXObject::Prim2E)},
    {"Prim_2E_SnapTo", 0x5a6780, 32, 0xb45ffbb1, MemberAddress(&PrimXObject::SnapTo)},
    {"WallSegment_Unset", 0x350d80, 32, 0xf146aa14, MemberAddress(&worldstructure::WallSegment::Unset)},
};
REGISTER_HOOKS(kHooks);

} // namespace
