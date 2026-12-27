#include "hook/hooks.h"
#include "sg/cObjectFaces.h"

namespace {

using nTSSG::object_faces::cObjectFaceAdapters;

template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }

// nTSSG::cObject's side faces (lane 261125k, cObject G2; src/sg/cObjectFaces.h): the bodies reached from cObject's
// cIPlaceable, cISpatialDataSource, cIIlluminationDataSource and aggregate vtables (and the same faces of cAnimatable,
// cLocomotable and cPerson); spatial 6 by lane 261125r, its cell helpers by lane 261125u. Left out: the shared bodies (placeable 7, spatial 8, aggregate 7, 10, 13, 14, 17).
const HookSpec kHooks[] = {
    // cIIlluminationDataSource
    {"cObject_GetLuminance", 0x25d600, 32, 0x83715e56, Fn(&cObjectFaceAdapters::GetLuminance)},
    {"cObject_GetSampleLuminance", 0x259a70, 32, 0x06f43c70, Fn(&cObjectFaceAdapters::GetSampleLuminance)},
    // cISpatialDataSource
    {"cObject_GetFacing", 0x25b700, 32, 0x24855bde, Fn(&cObjectFaceAdapters::GetFacing)},
    {"cObject_GetNodePosition", 0x267200, 32, 0xc563d7f6, Fn(&cObjectFaceAdapters::GetNodePosition)},
    {"cObject_GetNodeFacing", 0x267130, 32, 0x69b8f04e, Fn(&cObjectFaceAdapters::GetNodeFacing)},
    {"cObject_HasPostTransform", 0x259350, 32, 0xef3fc799, Fn(&cObjectFaceAdapters::HasPostTransform)},
    {"cObject_GetFootprint", 0x25b950, 32, 0x337ca67e, Fn(&cObjectFaceAdapters::GetFootprint)},
    // GetFootprint's cell helpers (lane 261125u)
    {"object_faces_AddCellRects", 0x257fb0, 32, 0x14df2fb8, Fn(&nTSSG::object_faces::AddCellRects)},
    {"object_faces_DownsampleCellBitmap", 0x25cdf0, 32, 0x292bb52d, Fn(&nTSSG::object_faces::DownsampleCellBitmap)},
};
REGISTER_HOOKS(kHooks);

} // namespace
