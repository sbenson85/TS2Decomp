#include "hook/hooks.h"
#include "ui/cTSWinProcLotCatalog.h"

namespace {

using Catalog = cTSWinProcLotCatalogAdapters;
using Description = cTSWinProcLotDescriptionAdapters;
using Thumbnail = cTSWinProcLotThumbnailAdapters;

// The neighbourhood view's lot catalogue, the popup that describes one of its lots, and a cell of its grid. The slots the
// game folds with other classes' bodies are overridden in our tables and not hooked.
const HookSpec kHooks[] = {
    {"cTSWinProcLotCatalog_Constructor", 0x5d90ca, 32, 0xaee9405a,
     const_cast<uint8_t *>(&cTSWinProcLotCatalog_Constructor)},
    {"cTSWinProcLotCatalog_Destructor", 0x5d926b, 32, 0xb8ba2b6d,
     const_cast<uint8_t *>(&cTSWinProcLotCatalog_Destructor)},
    {"cTSWinProcLotCatalog_DeletingDestructor", 0x5d9482, 32, 0x93934e66,
     reinterpret_cast<void *>(&Catalog::DeletingDestructor)},
    {"cTSWinProcLotCatalog_QueryInterface", 0x5da542, 32, 0xb39a0e56,
     reinterpret_cast<void *>(&Catalog::QueryInterface)},
    {"cTSWinProcLotCatalog_OnGenMessage5", 0x5db3a2, 32, 0x7a5216a4, reinterpret_cast<void *>(&Catalog::OnGenMessage5)},
    {"cTSWinProcLotCatalog_OnGenMessage6", 0x5dbcbc, 32, 0x86bc26af, reinterpret_cast<void *>(&Catalog::OnGenMessage6)},
    {"cTSWinProcLotCatalog_OnCommand", 0x5dbbe0, 32, 0xc0087d0c, reinterpret_cast<void *>(&Catalog::OnCommand)},
    {"cTSWinProcLotCatalog_OnTick", 0x5dbead, 32, 0xe7878e87, reinterpret_cast<void *>(&Catalog::OnTick)},
    {"cTSWinProcLotCatalog_PopulateCell", 0x5dafd9, 32, 0x63477c05, reinterpret_cast<void *>(&Catalog::PopulateCell)},
    {"cTSWinProcLotCatalog_CreateCell", 0x5d9d5c, 32, 0x4e7638ac, reinterpret_cast<void *>(&Catalog::CreateCell)},
    {"cTSWinProcLotCatalog_HideCell", 0x5da18b, 32, 0xe3e24d5b, reinterpret_cast<void *>(&Catalog::HideCell)},
    {"cTSWinProcLotCatalog_OnGridCommand", 0x5db836, 32, 0x51247dec, reinterpret_cast<void *>(&Catalog::OnGridCommand)},
    {"cTSWinProcLotCatalog_OnSizeChanged", 0x5dbddc, 32, 0x14315a1a, reinterpret_cast<void *>(&Catalog::OnSizeChanged)},
    {"cTSWinProcLotCatalog_ListLots", 0x5da200, 32, 0xdb633ec1, reinterpret_cast<void *>(&Catalog::ListLots)},
    {"cTSWinProcLotCatalog_HasLots", 0x5d9504, 32, 0xbf2fa00b, reinterpret_cast<void *>(&Catalog::HasLots)},
    {"cTSWinProcLotCatalog_DoMessage", 0x5d9e6a, 32, 0x7197c28d, reinterpret_cast<void *>(&Catalog::DoMessage)},
    {"cTSWinProcLotCatalog_ShowDescription", 0x5db0b9, 32, 0x2949d6a2,
     MemberAddress<&cTSWinProcLotCatalog::ShowDescription>()},
    {"cTSWinProcLotCatalog_SelectLot", 0x5daf4d, 32, 0xf396507c, MemberAddress<&cTSWinProcLotCatalog::SelectLot>()},
    {"cTSWinProcLotCatalog_ShowSelection", 0x5da942, 32, 0x5d573e27,
     MemberAddress<&cTSWinProcLotCatalog::ShowSelection>()},
    {"cTSWinProcLotDescription_Constructor", 0x5d915d, 32, 0x86ec2d0c,
     const_cast<uint8_t *>(&cTSWinProcLotDescription_Constructor)},
    {"cTSWinProcLotDescription_Destructor", 0x5d92e2, 32, 0xac6df9ed,
     const_cast<uint8_t *>(&cTSWinProcLotDescription_Destructor)},
    {"cTSWinProcLotDescription_DeletingDestructor", 0x5d94a4, 32, 0xa81dc679,
     reinterpret_cast<void *>(&Description::DeletingDestructor)},
    {"cTSWinProcLotDescription_QueryInterface", 0x5da5ba, 32, 0xc60ec5f9,
     reinterpret_cast<void *>(&Description::QueryInterface)},
    {"cTSWinProcLotDescription_OnGenMessage5", 0x5db431, 32, 0x1788752b,
     reinterpret_cast<void *>(&Description::OnGenMessage5)},
    {"cTSWinProcLotDescription_GetScriptInstance", 0x5da15b, 6, 0x6914be50,
     reinterpret_cast<void *>(&Description::GetScriptInstance)},
    {"cTSWinProcLotDescription_OnBeforeShow", 0x5da4d2, 32, 0x314e4200,
     reinterpret_cast<void *>(&Description::OnBeforeShow)},
    {"cTSWinProcLotDescription_ShowCommunityLot", 0x5d962c, 32, 0x1bda97da,
     MemberAddress<&cTSWinProcLotDescription::ShowCommunityLot>()},
    {"cTSWinProcLotDescription_ShowFamilyLot", 0x5d97dd, 32, 0x5b665792,
     MemberAddress<&cTSWinProcLotDescription::ShowFamilyLot>()},
    {"cTSWinProcLotDescription_ShowSocietyLot", 0x5d9aec, 32, 0x8a7eeae5,
     MemberAddress<&cTSWinProcLotDescription::ShowSocietyLot>()},
    {"cTSWinProcLotDescription_ShowHomeLot", 0x5d9bea, 32, 0x2c2b76df,
     MemberAddress<&cTSWinProcLotDescription::ShowHomeLot>()},
    {"cTSWinProcLotDescription_ShowSize", 0x5dabb8, 32, 0x2234cc0c,
     MemberAddress<&cTSWinProcLotDescription::ShowSize>()},
    {"cTSWinProcLotDescription_ShowPicture", 0x5dac93, 32, 0xf18abca7,
     MemberAddress<&cTSWinProcLotDescription::ShowPicture>()},
    {"cTSWinProcLotThumbnail_Constructor", 0x5d91b1, 32, 0x8942b765,
     const_cast<uint8_t *>(&cTSWinProcLotThumbnail_Constructor)},
    {"cTSWinProcLotThumbnail_Destructor", 0x5d9348, 32, 0x4d1b9c0f,
     const_cast<uint8_t *>(&cTSWinProcLotThumbnail_Destructor)},
    {"cTSWinProcLotThumbnail_DeletingDestructor", 0x5d94c6, 31, 0x98b0b236,
     reinterpret_cast<void *>(&Thumbnail::DeletingDestructor)},
    {"cTSWinProcLotThumbnail_OnGenMessage5", 0x5db4c2, 32, 0x60c53746,
     reinterpret_cast<void *>(&Thumbnail::OnGenMessage5)},
    {"cTSWinProcLotThumbnail_OnGenMessage6", 0x5dbd1c, 32, 0x45b030c8,
     reinterpret_cast<void *>(&Thumbnail::OnGenMessage6)},
    {"cTSWinProcLotThumbnail_OnCommand", 0x5dbc2c, 32, 0xb2cd3f9e, reinterpret_cast<void *>(&Thumbnail::OnCommand)},
    {"cTSWinProcLotThumbnail_SetSelected", 0x5daf2f, 30, 0x06714375, reinterpret_cast<void *>(&Thumbnail::SetSelected)},
    {"cTSWinProcLotThumbnail_Update", 0x5da671, 32, 0xb6711096, reinterpret_cast<void *>(&Thumbnail::Update)},
    {"cTSWinProcLotThumbnail_ShowBadges", 0x5db24d, 32, 0xd7a32581,
     MemberAddress<&cTSWinProcLotThumbnail::ShowBadges>()},
};
REGISTER_HOOKS(kHooks);

} // namespace
