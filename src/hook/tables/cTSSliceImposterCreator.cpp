#include "hook/hooks.h"
#include "sg/cTSSliceImposterCreator.h"

namespace {

using C = cTSSliceImposterCreator;
using A = cTSSliceImposterCreatorAdapters;

const HookSpec kHooks[] = {
    {"cTSSliceImposterCreator_SliceHeight_Construct", 0xb510d0, 32, 0x476c049b, reinterpret_cast<void *>(&C::SliceHeight::Construct)},
    {"cTSSliceImposterCreator_SliceHeight_Less", 0xb513e0, 32, 0x7980ac85, MemberAddress(&C::SliceHeight::operator<)},
    {"cTSSliceImposterCreator_HeightArray_AssignCounted", 0xb50a70, 32, 0x45d23589, MemberAddress(&C::HeightArray::AssignCounted)},
    {"cTSSliceImposterCreator_LevelRecord_Construct", 0xb51240, 32, 0xe84812b8, reinterpret_cast<void *>(&C::LevelRecord::Construct)},
    {"cTSSliceImposterCreator_LevelArray_ResizeReallocate", 0xb50df0, 32, 0xb9c0f6eb, MemberAddress(&C::LevelArray::ResizeReallocate)},
    {"cTSSliceImposterCreator_DestroyRange", 0xb50c10, 32, 0x31debf1e, reinterpret_cast<void *>(&C::DestroyRange)},
    {"cTSSliceImposterCreator_ValueConstructN", 0xb51070, 32, 0xf6c536fa, reinterpret_cast<void *>(&C::ValueConstructN)},
    {"cTSSliceImposterCreator_Construct", 0xb51100, 32, 0xe03ea8e1, reinterpret_cast<void *>(&A::Construct)},
    {"cTSSliceImposterCreator_Destruct", 0xb51300, 32, 0x691b8466, reinterpret_cast<void *>(&A::Destruct)},
    {"cTSSliceImposterCreator_vf0", 0xb51410, 32, 0x6cad191e, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSSliceImposterCreator_Release", 0xb518a0, 32, 0xf15a5620, MemberAddress(&C::Release)},
    {"cTSSliceImposterCreator_ClearSliceHeights", 0xb518d0, 19, 0xa1cfd07a, MemberAddress(&C::ClearSliceHeights)},
    {"cTSSliceImposterCreator_AddSliceHeight", 0xb51440, 32, 0x3b1d6807, MemberAddress(&C::AddSliceHeight)},
    {"cTSSliceImposterCreator_AddSliceHeightRange", 0xb51550, 32, 0x52fe729f, MemberAddress(&C::AddSliceHeightRange)},
    {"cTSSliceImposterCreator_HeightsInSync", 0xb52b10, 16, 0xd3a0b2b9, MemberAddress(&C::HeightsInSync)},
    {"cTSSliceImposterCreator_SyncHeights", 0xb518f0, 32, 0x69d15e25, MemberAddress(&C::SyncHeights)},
    {"cTSSliceImposterCreator_PrepareLevels", 0xb517a0, 26, 0x31c6b077, MemberAddress(&C::PrepareLevels)},
    {"cTSSliceImposterCreator_GetSliceHeight", 0xb52a80, 13, 0xea58d962, MemberAddress(&C::GetSliceHeight)},
    {"cTSSliceImposterCreator_SliceBottom", 0xb52a10, 32, 0x2b14b80c, MemberAddress(&C::SliceBottom)},
    {"cTSSliceImposterCreator_SliceTop", 0xb52a90, 32, 0xa76cf796, MemberAddress(&C::SliceTop)},
    {"cTSSliceImposterCreator_SetName", 0xb52d20, 9, 0x16901338, MemberAddress(&C::SetName)},
    {"cTSSliceImposterCreator_SetOrigin", 0xb52d00, 18, 0x4c4d0632, MemberAddress(&C::SetOrigin)},
    {"cTSSliceImposterCreator_SetExtent", 0xb52ce0, 18, 0xba1660ba, MemberAddress(&C::SetExtent)},
    {"cTSSliceImposterCreator_Image", 0xb52950, 32, 0xe0b22d43, MemberAddress(&C::Image)},
    {"cTSSliceImposterCreator_FindOccupiedTiles", 0xb52810, 32, 0xbee018e2, reinterpret_cast<void *>(&C::FindOccupiedTiles)},
    {"cTSSliceImposterCreator_DestroyAtlasRange", 0x3621a0, 32, 0xc26e413d, reinterpret_cast<void *>(&C::DestroyAtlasRange)},
    {"cTSSliceImposterCreator_ValueConstructAtlasN", 0x362840, 32, 0x435b73c0, reinterpret_cast<void *>(&C::ValueConstructAtlasN)},
    {"cTSSliceImposterCreator_AtlasArray_ResizeReallocate", 0x3625f0, 32, 0x904273d4, MemberAddress(&C::AtlasArray::ResizeReallocate)},
    {"cTSSliceImposterCreator_PagePool_Place", 0xb515f0, 32, 0x130ea513, MemberAddress(&C::PagePool::Place)},
    {"cTSSliceImposterCreator_Compose", 0xb51970, 32, 0x13b4aead, reinterpret_cast<void *>(&C::Compose)},
    {"cTSSliceImposterCreator_ConvertImage", 0xb52d30, 32, 0x60ed86d7, reinterpret_cast<void *>(&C::ConvertImage)},
    {"cTSSliceImposterCreator_SurfaceToImage", 0xb52f40, 32, 0xdc51756c, reinterpret_cast<void *>(&C::SurfaceToImage)},
    {"cTSSliceImposterCreator_LoadTextureImage", 0xb52e30, 32, 0x92a5b473, reinterpret_cast<void *>(&C::LoadTextureImage)},
    {"cTSSliceImposterCreator_SetSize", 0xb52300, 32, 0x0a1d8395, MemberAddress(&C::SetSize)},
    {"cTSSliceImposterCreator_SetTarget", 0xb51ed0, 32, 0x3018d1a0, MemberAddress(&C::SetTarget)},
    {"cTSSliceImposterCreator_RenderLevel", 0xb517c0, 32, 0x0400e5f5, MemberAddress(&C::RenderLevel)},
    {"cTSSliceImposterCreator_AddMaterials", 0xb51c40, 32, 0xca70d85a, MemberAddress(&C::AddMaterials)},
    {"cTSSliceImposterCreator_AssignMaterials", 0xb52b20, 32, 0x763a3da3, MemberAddress(&C::AssignMaterials)},
};
REGISTER_HOOKS(kHooks);

} // namespace
