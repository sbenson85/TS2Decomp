#include "game/vtable.h"
#include "hook/hooks.h"
#include "ts/ObjectQueries.h"
#include "ts/cTSInventoryManager.h"
#include "ui/ThumbnailImages.h"
#include "ui/cTSWinProcInventoryGrid.h"
#include "ui/cTSWinProcInventoryNew.h"
#include "ui/cTSWinProcObjectThumbnail2.h"
#include "ui/cTSWinProcShoppingCart.h"

#pragma comment(linker, "/include:??0cTSInventoryManager@@QAE@_N@Z")
#pragma comment(linker, "/include:??0cTSWinProcObjectThumbnail2@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcInventoryGrid@@QAE@_N@Z")
#pragma comment(linker, "/include:??0cTSWinProcInventoryNew@@QAE@PAVcITSWinProcPanelRewards@@@Z")
#pragma comment(linker, "/include:??0cTSWinProcShoppingCart@@QAE@PAVcITSWinProcPanelRewards@@@Z")

// The rewards panel's grids of a sim's inventory and shopping cart, with what they are made of: the manager of the objects
// behind an inventory's tokens, the thumbnails, and the grid of the callout for several items of a kind.
namespace {

const HookSpec kHooks[] = {
    {"cTSInventoryManager_ctor", 0x5b3970, 32, 0xda53ac3f, const_cast<uint8_t *>(&cTSInventoryManager_Constructor)},
    {"cTSInventoryManager_LoadObject", 0x5b3d40, 32, 0x22c16f40, MemberAddress<&cTSInventoryManager::LoadObject>()},
    {"cTSInventoryManager_StoreObject", 0x5b3f50, 32, 0x505e0d58,
     MemberAddress<&cTSInventoryManager::StoreObject>()},
    {"ObjectOf", 0x54aab0, 24, 0x17a390f1, reinterpret_cast<void *>(&ObjectOf)},
    {"GetObjectImage", 0x7d6200, 32, 0xc96bb5f9, reinterpret_cast<void *>(&GetObjectImage)},
    {"GetSelectorImage", 0x7d6319, 32, 0x88426e9f, reinterpret_cast<void *>(&GetSelectorImage)},
    {"cTSWinProcObjectThumbnail2_ctor", 0x781214, 32, 0xe9a5713e,
     const_cast<uint8_t *>(&cTSWinProcObjectThumbnail2_Constructor)},
    {"cTSWinProcObjectThumbnail2_SetObject", 0x78140c, 32, 0xef2d63b3,
     MemberAddress<&cTSWinProcObjectThumbnail2::SetObject>()},
    {"cTSWinProcObjectThumbnail2_SetPerson", 0x78142d, 32, 0x1a463d03,
     MemberAddress<&cTSWinProcObjectThumbnail2::SetPerson>()},
    {"cTSWinProcObjectThumbnail2_GetPictureSize", 0x78127d, 32, 0x0daeb44a,
     MemberAddress<&cTSWinProcObjectThumbnail2::GetPictureSize>()},
    {"cTSWinProcInventoryGrid_ctor", 0x7c7fe6, 32, 0xd1fa3a67,
     const_cast<uint8_t *>(&cTSWinProcInventoryGrid_Constructor)},
    {"cTSWinProcInventoryGrid_LoadInventory", 0x7c82da, 32, 0x02726567,
     MemberAddress<&cTSWinProcInventoryGrid::LoadInventory>()},
    {"cTSWinProcInventoryGrid_LoadPerson", 0x7c8380, 32, 0x2c3caea1,
     MemberAddress<&cTSWinProcInventoryGrid::LoadPerson>()},
    {"cTSWinProcInventoryGrid_AddObject", 0x7c810a, 32, 0xfbd35a6d,
     MemberAddress<&cTSWinProcInventoryGrid::AddObject>()},
    {"cTSWinProcInventoryGrid_RemoveSelected", 0x7c8262, 32, 0x22c0d789,
     reinterpret_cast<void *>(&cTSWinProcInventoryGridAdapters::RemoveSelected)},
    {"cTSWinProcInventoryGrid_GetSelectedObjectId", 0x7c81cf, 32, 0x22fe646d,
     MemberAddress<&cTSWinProcInventoryGrid::GetSelectedObjectId>()},
    {"cTSWinProcInventoryGrid_GetSelectedToken", 0x7c8207, 29, 0xedcfceb7,
     MemberAddress<&cTSWinProcInventoryGrid::GetSelectedToken>()},
    {"cTSWinProcInventoryNew_ctor", 0x66799a, 32, 0x54e63c68,
     const_cast<uint8_t *>(&cTSWinProcInventoryNew_Constructor)},
    {"cTSWinProcInventoryNew_SetOpen", 0x66d76a, 32, 0x24ffb133, MemberAddress<&cTSWinProcInventoryNew::SetOpen>()},
    {"cTSWinProcInventoryNew_PutObject", 0x6688b7, 32, 0x576dc282,
     MemberAddress<&cTSWinProcInventoryNew::PutObject>()},
    {"cTSWinProcShoppingCart_ctor", 0x667c4e, 32, 0x5e86cef7,
     const_cast<uint8_t *>(&cTSWinProcShoppingCart_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
