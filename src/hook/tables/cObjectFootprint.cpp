#include "hook/hooks.h"
#include "sg/cObjectFootprint.h"
#include "sg/cObjectShadowSetup.h"

namespace {

using nTSSG::cObjectFootprintBodies;
using nTSSG::cObjectShadowSetupBodies;

template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }

// nTSSG::cObject's footprint (primary slots 9 and 10), its shadow and layer setup (slot 5) and its room-level
// questions (slots 11 and 12), with their helpers (lane 261126s; src/sg/cObjectFootprint.h, cObjectShadowSetup.h).
const HookSpec kHooks[] = {
    {"nTSSG_cObject_BuildSegments", 0x25abc0, 32, 0x752c8d4e, Fn(&cObjectFootprintBodies::BuildSegments)},
    {"nTSSG_cObject_PlaceFootprint", 0x258300, 32, 0x27d346cb, Fn(&cObjectFootprintBodies::PlaceFootprint)},
    {"nTSSG_cObject_UnplaceFootprint", 0x264350, 32, 0x4d3b5c41, Fn(&cObjectFootprintBodies::UnplaceFootprint)},
    {"nTSSG_cObject_SetWallCutout", 0x266b50, 32, 0x025d58f2, Fn(&cObjectFootprintBodies::SetWallCutout)},
    {"nTSSG_cObject_RemoveFenceSegment", 0x25d4c0, 32, 0x1777c602, Fn(&cObjectFootprintBodies::RemoveFenceSegment)},
    {"nTSSG_cObject_RestoreFenceSegment", 0x266ed0, 32, 0xa433c055,
     Fn(&cObjectFootprintBodies::RestoreFenceSegment)},
    {"nTSSG_cObject_RemovePost", 0x25d530, 32, 0x5cd33ba2, Fn(&cObjectFootprintBodies::RemovePost)},
    {"nTSSG_cObject_RestorePost", 0x266fa0, 32, 0xa433c055, Fn(&cObjectFootprintBodies::RestorePost)},
    {"nTSSG_cObject_ConnectPoints", 0x269d90, 32, 0x3ab34717, Fn(&cObjectFootprintBodies::ConnectPoints)},
    // lane 261126ab: the segment names BuildSegments gives
    {"nTSSG_cObject_FormatSegmentName", 0x26b190, 32, 0x22fc313c,
     Fn(&cObjectFootprintBodies::FormatSegmentName)},
    {"nTSSG_IsNoCeilingDataId", 0x25dcf0, 24, 0xfbf428ed, Fn(&nTSSG::IsNoCeilingDataId)},
    {"QueryInterfaceRef", 0x1d4ab0, 32, 0x09fa296e, Fn(&nTSSG::QueryInterfaceRef)},
    {"nTSSG_SubtreeHasShapes", 0x259b00, 32, 0xa943eb67, Fn(&nTSSG::SubtreeHasShapes)},
    {"nTSSG_FindHostLevel", 0x25b560, 32, 0x777be01e, Fn(&nTSSG::FindHostLevel)},
    {"nTSSG_cObject_GetSkySampleKey", 0x264690, 32, 0xa86f9b92, Fn(&cObjectShadowSetupBodies::GetSkySampleKey)},
    {"nTSSG_cObject_HasCeilingAbove", 0x266cd0, 32, 0x372752c0, Fn(&cObjectShadowSetupBodies::HasCeilingAbove)},
    {"nTSSG_cObject_SetupShadowAndLayers", 0x263100, 32, 0xf4925cc5,
     Fn(&cObjectShadowSetupBodies::SetupShadowAndLayers)},
};
REGISTER_HOOKS(kHooks);

} // namespace
