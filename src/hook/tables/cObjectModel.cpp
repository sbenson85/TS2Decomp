#include "hook/hooks.h"
#include "compgeom/VecStream.h"
#include "sg/cObjectModel.h"
#include "sg/cObjectStream.h"

namespace {

using nTSSG::cObjectModelBodies;

template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }

// nTSSG::cObject's model and look bodies (lane 261126q; src/sg/cObjectModel.h). The derived classes' vtordisp thunks
// reach the same bodies.
const HookSpec kHooks[] = {
    // the tree walks
    {"nTSSG_FindEffectsExtension", 0x267560, 32, 0x8941ebf2, Fn(&nTSSG::FindEffectsExtension)},
    {"nTSSG_ReplaceLayerBitsInTree", 0x267400, 32, 0xaaa23ca9, Fn(&nTSSG::ReplaceLayerBitsInTree)},
    {"nTSSG_SetColourInTree", 0x267490, 32, 0xbbd18612, Fn(&nTSSG::SetColourInTree)},
    // cIObject slots 78, 93, 94 (`this` = the object + 0x144)
    {"nTSSG_cObject_LoadModel", 0x258e10, 32, 0x081202bb, Fn(&cObjectModelBodies::LoadModel)},
    {"nTSSG_cObject_SetColor", 0x265a30, 32, 0x8298ff40, Fn(&cObjectModelBodies::SetColor)},
    {"nTSSG_cObject_SetDrawMode", 0x265ff0, 32, 0x42208e0a, Fn(&cObjectModelBodies::SetDrawMode)},
    // lane 261126t (src/sg/cObjectModelTree.cpp): cIObject slots 79-83 and Refresh's held-object walk
    {"nTSSG_cObject_AttachModelResource", 0x258cc0, 32, 0xe3bb7537, Fn(&cObjectModelBodies::AttachModelResource)},
    {"nTSSG_cObject_DetachModelResource", 0x25b3f0, 32, 0x729c2fb3, Fn(&cObjectModelBodies::DetachModelResource)},
    {"nTSSG_cObject_Unload", 0x260d70, 32, 0x79b95060, Fn(&cObjectModelBodies::Unload)},
    {"nTSSG_cObject_Refresh", 0x25f740, 32, 0x0df6632b, Fn(&cObjectModelBodies::Refresh)},
    {"nTSSG_RefreshHeldObjects", 0x25cff0, 32, 0xfa29e306, Fn(&nTSSG::RefreshHeldObjects)},
    {"nTSSG_cObject_UpdateLayerTags", 0x265d20, 32, 0x4391e0ac, Fn(&cObjectModelBodies::UpdateLayerTags)},
    // lane 261126t (src/compgeom/VecStream.cpp): the quaternion and rotation stream operators ReadFromStream uses
    {"nGZCompGeom_ReadQuaternion", 0x1a8220, 32, 0x0631294c, Fn(&nGZCompGeom::ReadQuaternion)},
    {"nGZCompGeom_WriteQuaternion", 0x1a82f0, 32, 0xa1035d46, Fn(&nGZCompGeom::WriteQuaternion)},
    {"nGZCompGeom_ReadRotation", 0x1a67f0, 32, 0xa45b0bb5, Fn(&nGZCompGeom::ReadRotation)},
    {"nGZCompGeom_WriteRotation", 0x1a6820, 21, 0xb72fa244, Fn(&nGZCompGeom::WriteRotation)},
    // lane 261126t (src/sg/cObjectStream.cpp): ReadFromStream (primary slot 3, `this` = the object) and its string
    // helpers
    {"nTSSG_cObject_ReadFromStream", 0x25dd70, 32, 0x09204798, Fn(&nTSSG::cObjectStreamAdapters::ReadFromStream)},
    {"nTSSG_ConstructRZStringFromStd", 0x2574c0, 32, 0x0d0d332b, Fn(&nTSSG::cObjectStreamAdapters::ConstructRZStringFromStd)},
    {"nTSSG_SplitCutoutName", 0x25d390, 32, 0x20ddc4ce, Fn(&nTSSG::SplitCutoutName)},
    // lane 261126ab (src/sg/cObjectStream.cpp): WriteToStream (primary slot 4 and, through thunk 0x263040, cIObject
    // slot 100; `this` = the object)
    {"nTSSG_cObject_WriteToStream", 0x264930, 32, 0x2565ad8e, Fn(&nTSSG::cObjectStreamAdapters::WriteToStream)},
};
REGISTER_HOOKS(kHooks);

} // namespace
