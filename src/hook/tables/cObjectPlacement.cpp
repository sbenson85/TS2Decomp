#include "hook/hooks.h"
#include "sg/cObjectPlacement.h"

namespace {

using nTSSG::cObjectPlacementBodies;

template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }

// nTSSG::cObject's load, show / hide and room bodies (lane 261125n; src/sg/cObjectPlacement.h). The derived classes'
// vtordisp thunks reach the same bodies.
const HookSpec kHooks[] = {
    // helpers (`this` = the object)
    {"nTSSG_cObject_HeldObjectCount", 0x25c900, 21, 0x0f72c252, Fn(&cObjectPlacementBodies::HeldObjectCount)},
    {"nTSSG_cObject_HeldObjectAt", 0x25c850, 32, 0x9e83055d, Fn(&cObjectPlacementBodies::HeldObjectAt)},
    {"nTSSG_cObject_LoadOnce", 0x25f700, 32, 0x0c01dfbe, Fn(&cObjectPlacementBodies::LoadOnce)},
    {"nTSSG_cObject_CreateShadow", 0x25b360, 32, 0x50f6181e, Fn(&cObjectPlacementBodies::CreateShadow)},
    {"nTSSG_cObject_ShadowMode", 0x25cb50, 32, 0x6eef413c, Fn(&cObjectPlacementBodies::ShadowMode)},
    {"nTSSG_cObject_PassObjectIdToHeld", 0x25d6a0, 32, 0x6e28a227, Fn(&cObjectPlacementBodies::PassObjectIdToHeld)},
    {"nTSSG_cObject_UpdateTransform", 0x26a350, 32, 0x518cf2a8, Fn(&cObjectPlacementBodies::UpdateTransform)},
    {"nTSSG_cObject_UpdateShadowMode", 0x26a550, 32, 0x51739a2c, Fn(&cObjectPlacementBodies::UpdateShadowMode)},
    {"nTSSG_cObject_PlacedShadowMode", 0x25cab0, 32, 0x476422d2, Fn(&cObjectPlacementBodies::PlacedShadowMode)},
    {"nTSSG_HasShadowSubset", 0x3accf0, 32, 0xb30a765c, Fn(&nTSSG::HasShadowSubset)},
    // the cutout and the slot node (lane 261126m)
    {"nTSSG_DataListFirstItemName", 0x25b810, 32, 0x4e9bf4de, Fn(&nTSSG::DataListFirstItemName)},
    {"nTSSG_CutoutSubsetName", 0x25f210, 20, 0x93fcead3, Fn(&nTSSG::CutoutSubsetName)},
    {"nTSSG_ApplyCutout", 0x259dc0, 32, 0xe6286ce4, Fn(&nTSSG::ApplyCutout)},
    {"nTSSG_IsTreeBoundObject", 0x25dd20, 32, 0x862f43fe, Fn(&nTSSG::IsTreeBoundObject)},
    {"nTSSG_cObject_CutoutName", 0x25f230, 32, 0xafa74b11, Fn(&cObjectPlacementBodies::CutoutName)},
    {"nTSSG_cObject_AttachCutout", 0x258250, 28, 0x692eddf2, Fn(&cObjectPlacementBodies::AttachCutout)},
    {"nTSSG_cObject_DetachCutout", 0x264330, 32, 0x7547b45b, Fn(&cObjectPlacementBodies::DetachCutout)},
    {"nTSSG_cObject_PlacePostTransform", 0x263bb0, 32, 0xdefb27b0, Fn(&cObjectPlacementBodies::PlacePostTransform)},
    {"nTSSG_cObject_MovePostTransform", 0x263c70, 32, 0x55867df7, Fn(&cObjectPlacementBodies::MovePostTransform)},
    {"nTSSG_cObject_HangUnderSlotNode", 0x262580, 32, 0xfb4064da, Fn(&cObjectPlacementBodies::HangUnderSlotNode)},
    // cIObject slots
    {"nTSSG_cObject_SyncPlacement", 0x25bed0, 32, 0x06235624, Fn(&cObjectPlacementBodies::SyncPlacement)},
    {"nTSSG_cObject_ResetRootTransform", 0x264860, 32, 0xd6a63a2e, Fn(&cObjectPlacementBodies::ResetRootTransform)},
    {"nTSSG_cObject_Update", 0x261af0, 32, 0x47bc4b5d, Fn(&cObjectPlacementBodies::Update)},
    {"nTSSG_cObject_FindNamedNode", 0x267070, 32, 0x3f39ecb7, Fn(&cObjectPlacementBodies::FindNamedNode)},
    {"nTSSG_cObject_ForEachSkinExtension", 0x261b80, 32, 0x5e835fdc, Fn(&cObjectPlacementBodies::ForEachSkinExtension)},
    {"nTSSG_cObject_UpdateRoom", 0x26a0e0, 32, 0xd35ddc93, Fn(&cObjectPlacementBodies::UpdateRoom)},
    {"nTSSG_cObject_Show", 0x25f290, 32, 0x0242c31e, Fn(&cObjectPlacementBodies::Show)},
    {"nTSSG_cObject_Hide", 0x25f3e0, 32, 0xfc3af6d2, Fn(&cObjectPlacementBodies::Hide)},
    // cIPlaceable slots (lane 261125q)
    {"nTSSG_cObject_SetFacing", 0x25fa20, 32, 0x1790ef8e, Fn(&cObjectPlacementBodies::SetFacing)},
    {"nTSSG_cObject_MoveTo", 0x261070, 32, 0x7d7beeae, Fn(&cObjectPlacementBodies::MoveTo)},
    {"nTSSG_cObject_PutInContainerSlot", 0x25fc20, 32, 0x3b8e7fad, Fn(&cObjectPlacementBodies::PutInContainerSlot)},
    {"nTSSG_cObject_Unplace", 0x260bc0, 32, 0xadd5dfdb, Fn(&cObjectPlacementBodies::Unplace)},
    // aggregate slots
    {"nTSSG_cObject_SetEdithObject", 0x265730, 32, 0xbd815c40, Fn(&cObjectPlacementBodies::SetEdithObject)},
    {"nTSSG_cObject_QueryEdithObject", 0x25cb30, 21, 0x3fa29a80, Fn(&cObjectPlacementBodies::QueryEdithObject)},
    {"nTSSG_cObject_PlaceAndApply", 0x260f20, 30, 0xa15df052, Fn(&cObjectPlacementBodies::PlaceAndApply)},
    {"nTSSG_cObject_EnsureLoaded", 0x2601b0, 21, 0xe565d643, Fn(&cObjectPlacementBodies::EnsureLoaded)},
    {"nTSSG_cObject_Activate", 0x25fef0, 32, 0x0e46594d, Fn(&cObjectPlacementBodies::Activate)},
    // lane 261125s: aggregate slots 5, 18, 19
    {"nTSSG_cObject_SetOwnerFlags", 0x25f530, 32, 0x132e1273, Fn(&cObjectPlacementBodies::SetOwnerFlags)},
    {"nTSSG_cObject_LoadFromFileRef", 0x25f600, 32, 0x5cbbd6a8, Fn(&cObjectPlacementBodies::LoadFromFileRef)},
    {"nTSSG_cObject_SaveToFileRef", 0x260f50, 32, 0x8758f5bf, Fn(&cObjectPlacementBodies::SaveToFileRef)},
    // lane 261126a: aggregate slots 11 and 6, and ModelName
    {"nTSSG_ModelName", 0x25a3d0, 32, 0xe51bde15, Fn(&nTSSG::ModelName)},
    {"nTSSG_cObject_LoadOrQueueModel", 0x25ffa0, 32, 0x4aaab5b2, Fn(&cObjectPlacementBodies::LoadOrQueueModel)},
    {"nTSSG_cObject_Detach", 0x261480, 32, 0x2b6c7a3b, Fn(&cObjectPlacementBodies::Detach)},
    {"nTSSG_cObject_SettleOnGround", 0x263d10, 32, 0xcc31ab22, Fn(&cObjectPlacementBodies::SettleOnGround)},
    {"nTSSG_cObject_RaiseToTerrain", 0x263e20, 32, 0xcf9840d4, Fn(&cObjectPlacementBodies::RaiseToTerrain)},
};
REGISTER_HOOKS(kHooks);

} // namespace
