#include "hook/hooks.h"
#include "sg/cObjectSkins.h"

namespace {

using nTSSG::cObjectSkinBodies;

template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }

// nTSSG::cObject's skin, cutout and camera bodies behind its cIObject face, and its own overrides of the bounded
// node's Clone, IsKindOf and Accept slots (lane 261126r; src/sg/cObjectSkins.h). The derived classes' vtordisp thunks
// reach the same bodies; the thunks themselves are not hooked.
const HookSpec kHooks[] = {
    {"nTSSG_MakeCutoutMaterial", 0x25b150, 32, 0xe44d5e05, Fn(&nTSSG::MakeCutoutMaterial)},
    // helper (`this` = the object)
    {"nTSSG_cObject_HasLightRefNamed", 0x25d260, 32, 0x698386b0, Fn(&cObjectSkinBodies::HasLightRefNamed)},
    // cIObject slots
    {"nTSSG_cObject_AddSkinTextureKeys", 0x2629b0, 32, 0xaf9ad1f4, Fn(&cObjectSkinBodies::AddSkinTextureKeys)},
    {"nTSSG_cObject_ApplySkinMaterial", 0x261c30, 32, 0x0510137c, Fn(&cObjectSkinBodies::ApplySkinMaterial)},
    {"nTSSG_cObject_SubsetMaterialName", 0x25c920, 32, 0x5edaff44, Fn(&cObjectSkinBodies::SubsetMaterialName)},
    {"nTSSG_cObject_ApplySubsetCutout", 0x2588f0, 32, 0x9568aa41, Fn(&cObjectSkinBodies::ApplySubsetCutout)},
    {"nTSSG_cObject_FollowWithCamera", 0x259c70, 32, 0x4aa5b008, Fn(&cObjectSkinBodies::FollowWithCamera)},
    {"nTSSG_cObject_SetTreeHidden", 0x25d7d0, 32, 0x417c4b0c, Fn(&cObjectSkinBodies::SetTreeHidden)},
    {"nTSSG_cObject_NearestPart", 0x25a2a0, 32, 0x4dfb9268, Fn(&cObjectSkinBodies::NearestPart)},
    {"nTSSG_cObject_FindResourceNode", 0x25c730, 32, 0xf9696065, Fn(&cObjectSkinBodies::FindResourceNode)},
    // cObject's own bounded-node overrides
    {"nTSSG_cObject_Clone", 0x25a180, 32, 0xd3c3916a, Fn(&cObjectSkinBodies::Clone)},
    {"nTSSG_cObject_IsKindOf", 0x2673d0, 32, 0xe0ed8491, Fn(&cObjectSkinBodies::IsKindOf)},
    {"nTSSG_cObject_Accept", 0x267800, 32, 0xf43304de, Fn(&cObjectSkinBodies::Accept)},
    {"nTSSG_cObject_AcceptReadOnly", 0x2678d0, 32, 0xf43304de, Fn(&cObjectSkinBodies::AcceptReadOnly)},
};
REGISTER_HOOKS(kHooks);

} // namespace
