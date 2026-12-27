#include "hook/hooks.h"
#include "ifaces/cIGZWin.h"
#include "ui/cTSWinProcFamilyCatalog.h"
#include "ui/cTSWinProcFamilyDescription.h"
#include "ui/cTSWinProcFamilyThumbnail.h"

#pragma comment(linker, "/include:??0cTSWinProcFamilyCatalog@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcFamilyDescription@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcFamilyThumbnail@@QAE@XZ")

// The family catalog of the neighbourhood view, its thumbnails and the popup that describes a family.
namespace {

using CatalogAdapters = cTSWinProcFamilyCatalogAdapters;
using DescriptionAdapters = cTSWinProcFamilyDescriptionAdapters;
using ThumbnailAdapters = cTSWinProcFamilyThumbnailAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcFamilyCatalog_ctor", 0x5d6d22, 32, 0xaa2f344e,
     const_cast<uint8_t *>(&cTSWinProcFamilyCatalog_Constructor)},
    {"cTSWinProcFamilyCatalog_dtor", 0x5d6f24, 32, 0xb32bb44a,
     const_cast<uint8_t *>(&cTSWinProcFamilyCatalog_Destructor)},
    {"cTSWinProcFamilyCatalog_QueryInterface", 0x5d7ace, 32, 0x997425df,
     reinterpret_cast<void *>(&CatalogAdapters::QueryInterface)},
    {"cTSWinProcFamilyCatalog_DeletingDestructor", 0x5d716e, 32, 0x0cf5c01e,
     reinterpret_cast<void *>(&CatalogAdapters::DeletingDestructor)},
    {"cTSWinProcFamilyCatalog_OnGenMessage5", 0x5d8588, 32, 0x14589afa,
     reinterpret_cast<void *>(&CatalogAdapters::OnGenMessage5)},
    {"cTSWinProcFamilyCatalog_OnGenMessage6", 0x5d8e76, 32, 0x5731c024,
     reinterpret_cast<void *>(&CatalogAdapters::OnGenMessage6)},
    {"cTSWinProcFamilyCatalog_OnCommand", 0x5d8cb8, 32, 0x9ccfccb8,
     reinterpret_cast<void *>(&CatalogAdapters::OnCommand)},
    {"cTSWinProcFamilyCatalog_OnTick", 0x5d9067, 32, 0xe05d8fcc, reinterpret_cast<void *>(&CatalogAdapters::OnTick)},
    {"cTSWinProcFamilyCatalog_PopulateCell", 0x5d8172, 32, 0x9b7b5f9a,
     reinterpret_cast<void *>(&CatalogAdapters::PopulateCell)},
    {"cTSWinProcFamilyCatalog_CreateCell", 0x5d724d, 32, 0x6f94f92a,
     reinterpret_cast<void *>(&CatalogAdapters::CreateCell)},
    {"cTSWinProcFamilyCatalog_OnGridCommand", 0x5d88c5, 32, 0x42bc2374,
     reinterpret_cast<void *>(&CatalogAdapters::OnGridCommand)},
    {"cTSWinProcFamilyCatalog_OnSizeChanged", 0x5d8f96, 32, 0xc99967f5,
     reinterpret_cast<void *>(&CatalogAdapters::OnSizeChanged)},
    {"cTSWinProcFamilyCatalog_AsSubPanel", 0x5d722c, 15, 0x22194a94,
     reinterpret_cast<void *>(&CatalogAdapters::AsSubPanel)},
    {"cTSWinProcFamilyCatalog_HideDescription", 0x5d77bc, 20, 0xf68bdc28,
     reinterpret_cast<void *>(&CatalogAdapters::HideDescription)},
    {"cTSWinProcFamilyCatalog_Refresh", 0x5d7c5a, 32, 0x075f7c67, reinterpret_cast<void *>(&CatalogAdapters::Refresh)},
    {"cTSWinProcFamilyCatalog_GetWindow", 0x5d77a3, 7, 0xc3cdcd57,
     reinterpret_cast<void *>(&CatalogAdapters::GetWindow)},
    {"cTSWinProcFamilyCatalog_SetShown", 0x5d8229, 32, 0x5b7155ce,
     reinterpret_cast<void *>(&CatalogAdapters::SetShown)},
    {"cTSWinProcFamilyCatalog_IsShown", 0x5d77d0, 14, 0x3e81100e, reinterpret_cast<void *>(&CatalogAdapters::IsShown)},
    {"cTSWinProcFamilyCatalog_DoMessage", 0x5d735b, 32, 0x17ad63a1,
     reinterpret_cast<void *>(&CatalogAdapters::DoMessage)},
    {"cTSWinProcFamilyCatalog_SelectFamily", 0x5d7e6a, 32, 0x7c2ee05b,
     reinterpret_cast<void *>(&CatalogAdapters::SelectFamily)},
    {"cTSWinProcFamilyCatalog_ShowDescription", 0x5d8395, 32, 0x8ca9f843,
     reinterpret_cast<void *>(&CatalogAdapters::ShowDescription)},
    {"cTSWinProcFamilyDescription_ctor", 0x5d6e1c, 32, 0x08c67fdb,
     const_cast<uint8_t *>(&cTSWinProcFamilyDescription_Constructor)},
    {"cTSWinProcFamilyDescription_dtor", 0x5d6fb0, 32, 0xcfafc253,
     const_cast<uint8_t *>(&cTSWinProcFamilyDescription_Destructor)},
    {"cTSWinProcFamilyDescription_QueryInterface", 0x5d7b51, 32, 0x4f2a3fab,
     reinterpret_cast<void *>(&DescriptionAdapters::QueryInterface)},
    {"cTSWinProcFamilyDescription_DeletingDestructor", 0x5d7190, 32, 0x5bf0186c,
     reinterpret_cast<void *>(&DescriptionAdapters::DeletingDestructor)},
    {"cTSWinProcFamilyDescription_DoWinProcMessage", 0x5d7622, 32, 0x11c938cc,
     reinterpret_cast<void *>(&DescriptionAdapters::DoWinProcMessage)},
    {"cTSWinProcFamilyDescription_GetScriptInstance", 0x5d77b6, 6, 0x547497e0,
     reinterpret_cast<void *>(&DescriptionAdapters::GetScriptInstance)},
    {"cTSWinProcFamilyDescription_OnBeforeShow", 0x5d7802, 32, 0x7b95985f,
     reinterpret_cast<void *>(&DescriptionAdapters::OnBeforeShow)},
    {"cTSWinProcFamilyDescription_OnBeforeHide", 0x5d77de, 32, 0xe68042b7,
     reinterpret_cast<void *>(&DescriptionAdapters::OnBeforeHide)},
    {"cTSWinProcFamilyThumbnail_ctor", 0x5d6e70, 32, 0xfb1d0960,
     const_cast<uint8_t *>(&cTSWinProcFamilyThumbnail_Constructor)},
    {"cTSWinProcFamilyThumbnail_dtor", 0x5d7016, 32, 0xac65698e,
     const_cast<uint8_t *>(&cTSWinProcFamilyThumbnail_Destructor)},
    {"cTSWinProcFamilyThumbnail_DeletingDestructor", 0x5d71b2, 31, 0xb091235c,
     reinterpret_cast<void *>(&ThumbnailAdapters::DeletingDestructor)},
    {"cTSWinProcFamilyThumbnail_OnGenMessage5", 0x5d8665, 32, 0x0b2f9ec7,
     reinterpret_cast<void *>(&ThumbnailAdapters::OnGenMessage5)},
    {"cTSWinProcFamilyThumbnail_OnGenMessage6", 0x5d8ed0, 32, 0x13e082a8,
     reinterpret_cast<void *>(&ThumbnailAdapters::OnGenMessage6)},
    {"cTSWinProcFamilyThumbnail_OnCommand", 0x5d8d15, 32, 0xa0c89a54,
     reinterpret_cast<void *>(&ThumbnailAdapters::OnCommand)},
    {"cTSWinProcFamilyThumbnail_SetFamily", 0x5d8015, 32, 0xdfccd186,
     reinterpret_cast<void *>(&ThumbnailAdapters::SetFamily)},
    {"cTSWinProcFamilyThumbnail_SetSelected", 0x5d8145, 30, 0x21a26462,
     reinterpret_cast<void *>(&ThumbnailAdapters::SetSelected)},
};
REGISTER_HOOKS(kHooks);

} // namespace
