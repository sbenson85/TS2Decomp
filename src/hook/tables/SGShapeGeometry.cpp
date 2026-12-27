#include "hook/hooks.h"
#include "sg/SGShapeGeometry.h"
#include "sg/cGeometryNode.h"

namespace {

// Slot bodies of nGZSceneGraph::cGeometryNode and nGZSceneGraph::cShape (src/sg/SGShapeGeometry.h). The thunks
// and bodies are reached through the vtables; the 8-byte thunk 0xa431c0 is hooked as its own body.
const HookSpec kHooks[] = {
    {"SGShapeGeometry_cGeometryNode_vf8_6", 0xa431c0, 8, 0xe9935d27, MemberAddress(&nGZSceneGraph::cGeometryNodeSecondary8::VirtualBaseOfResource)},
    {"SGShapeGeometry_cGeometryNode_vf45", 0xa42980, 19, 0xdeb886c6, reinterpret_cast<void *>(&nGZSceneGraph::cGeometryNodeAdapters::GetElementName)},
    {"SGShapeGeometry_cGeometryNode_vf47", 0xa42800, 21, 0x8ef6ba52, reinterpret_cast<void *>(&nGZSceneGraph::cGeometryNodeAdapters::GetNameA)},
    {"SGShapeGeometry_cGeometryNode_vf48", 0xa427e0, 21, 0x85fc9ae3, reinterpret_cast<void *>(&nGZSceneGraph::cGeometryNodeAdapters::GetNameB)},
    {"SGShapeGeometry_cGeometryNode_vf46", 0xa429a0, 15, 0xfe3ee3b5, reinterpret_cast<void *>(&nGZSceneGraph::cGeometryNodeAdapters::GetElementNameHandle)},
    {"SGShapeGeometry_cGeometryNode_vf64_5", 0xa42970, 11, 0xdf633473, reinterpret_cast<void *>(&nGZSceneGraph::cGeometryNodeAdapters::GetDrawInfo)},
    {"SGShapeGeometry_cGeometryNode_vf31", 0xa43510, 29, 0x672348a8, reinterpret_cast<void *>(&nGZSceneGraph::cGeometryNodeAdapters::SetBuildFlags)},
    {"SGShapeGeometry_cGeometryNode_vf38", 0xa43530, 32, 0x5258c0b3, reinterpret_cast<void *>(&nGZSceneGraph::cGeometryNodeAdapters::SetContainer)},
    {"SGShapeGeometry_cGeometryNode_vf35", 0xa42ac0, 32, 0xb03ccfef, reinterpret_cast<void *>(&nGZSceneGraph::cGeometryNodeAdapters::FindPart)},
    {"SGShapeGeometry_cGeometryNode_vf64_7", 0xa423c0, 32, 0x4e883043, reinterpret_cast<void *>(&nGZSceneGraph::cGeometryNodeAdapters::Begin)},
    {"SGShapeGeometry_cShape_vf44_49", 0xa5d420, 15, 0xce2d2fbd, MemberAddress(&nGZSceneGraph::cShapeIShapeSubobject::FirstPartObject)},
    {"SGShapeGeometry_cShape_vf44_58", 0xa5e170, 32, 0x408dba79, MemberAddress(&nGZSceneGraph::cShapeIShapeSubobject::QueryPair)},
};
REGISTER_HOOKS(kHooks);

} // namespace
