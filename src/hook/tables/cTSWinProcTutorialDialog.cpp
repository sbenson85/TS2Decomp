#include "hook/hooks.h"
#include "ui/cTSWinProcTutorialDialog.h"
#include "ui/cTSWinProcTutorialEpisodeCatalog.h"

#pragma comment(linker, "/include:??0cTSWinProcTutorialEpisodeCatalog@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcTutorialEpisodeThumbnail@@QAE@XZ")

namespace {

using A = cTSWinProcTutorialDialogAdapters;
using CatalogAdapters = cTSWinProcTutorialEpisodeCatalogAdapters;
using ThumbnailAdapters = cTSWinProcTutorialEpisodeThumbnailAdapters;

// The tutorial dialog, its catalog of episodes and the catalog's cells, whole (real classes: constructors and destructor
// bodies by C names, slots through the adapters). Bodies shared with other classes (the dialog's face slot 5, 0x14a260,
// and the catalog's and the cells' folded ones, listed in their headers) are overridden and not hooked.
const HookSpec kHooks[] = {
    {"cTSWinProcTutorialDialog_cTSWinProcTutorialDialog", 0x7ca0c8, 32, 0x462265be,
     const_cast<uint8_t *>(&cTSWinProcTutorialDialog_Constructor)},
    {"cTSWinProcTutorialDialog_Destruct", 0x7ca112, 32, 0xa16d9b42, const_cast<uint8_t *>(&cTSWinProcTutorialDialog_Destructor)},
    {"cTSWinProcTutorialDialog_DeletingDestructor", 0x7ca17b, 31, 0x512bbff0,
     reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSWinProcTutorialDialog_vf8_3", 0x7ca19a, 32, 0xbdda7210, reinterpret_cast<void *>(&A::LoadWindow)},
    {"cTSWinProcTutorialDialog_QueryInterface", 0x7ca25c, 32, 0xb8e7451a, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSWinProcTutorialDialog_SyncList", 0x7ca2a1, 18, 0x099cc5d0, reinterpret_cast<void *>(&A::SyncList)},
    {"cTSWinProcTutorialDialog_ShowEpisode", 0x7ca2b3, 32, 0x3f4d3662, reinterpret_cast<void *>(&A::ShowEpisode)},
    {"cTSWinProcTutorialDialog_vf8_4", 0x7ca7a4, 32, 0x1e890e3b, reinterpret_cast<void *>(&A::Show)},
    {"cTSWinProcTutorialDialog_vf6", 0x7ca8d4, 32, 0x13030558, reinterpret_cast<void *>(&A::OnGenMessage5)},
    {"cTSWinProcTutorialDialog_vf25", 0x7ca9ce, 32, 0x13b04ee6, reinterpret_cast<void *>(&A::OnButton)},
    {"cTSWinProcTutorialDialog_vf13", 0x7caa01, 32, 0x942ca6f2, reinterpret_cast<void *>(&A::OnCommand)},
    {"cTSWinProcTutorialDialog_vf7", 0x7caa46, 29, 0xc606865e, reinterpret_cast<void *>(&A::OnGenMessage6)},
    {"cTSWinProcTutorialEpisodeCatalog_ctor", 0x7dacab, 32, 0xaf92c69e,
     const_cast<uint8_t *>(&cTSWinProcTutorialEpisodeCatalog_Constructor)},
    {"cTSWinProcTutorialEpisodeThumbnail_ctor", 0x7dad06, 32, 0xd17dfc6e,
     const_cast<uint8_t *>(&cTSWinProcTutorialEpisodeThumbnail_Constructor)},
    {"cTSWinProcTutorialEpisodeCatalog_dtor", 0x7dad50, 32, 0xe3873783,
     const_cast<uint8_t *>(&cTSWinProcTutorialEpisodeCatalog_Destructor)},
    {"cTSWinProcTutorialEpisodeThumbnail_dtor", 0x7dad84, 32, 0x9c4053ce,
     const_cast<uint8_t *>(&cTSWinProcTutorialEpisodeThumbnail_Destructor)},
    {"cTSWinProcTutorialEpisodeCatalog_DeletingDestructor", 0x7dae21, 32, 0x499517b6,
     reinterpret_cast<void *>(&CatalogAdapters::DeletingDestructor)},
    {"cTSWinProcTutorialEpisodeThumbnail_DeletingDestructor", 0x7dae43, 31, 0x3a6de9f5,
     reinterpret_cast<void *>(&ThumbnailAdapters::DeletingDestructor)},
    {"cTSWinProcTutorialEpisodeCatalog_CreateCell", 0x7dae62, 32, 0xd10b6ad7,
     reinterpret_cast<void *>(&CatalogAdapters::CreateCell)},
    {"cTSWinProcTutorialEpisodeCatalog_GetChosenEpisode", 0x7daf70, 25, 0x42b25dea,
     reinterpret_cast<void *>(&CatalogAdapters::GetChosenEpisode)},
    {"cTSWinProcTutorialEpisodeCatalog_HideCell", 0x7daf89, 32, 0x8d03f833,
     reinterpret_cast<void *>(&CatalogAdapters::HideCell)},
    {"cTSWinProcTutorialEpisodeCatalog_ShowEpisodes", 0x7daff0, 32, 0xd8fd6aa7,
     reinterpret_cast<void *>(&CatalogAdapters::ShowEpisodes)},
    {"cTSWinProcTutorialEpisodeCatalog_QueryInterface", 0x7db149, 32, 0x9eb771c5,
     reinterpret_cast<void *>(&CatalogAdapters::QueryInterface)},
    {"cTSWinProcTutorialEpisodeThumbnail_Refresh", 0x7db1a4, 32, 0x2f18cfcb,
     reinterpret_cast<void *>(&ThumbnailAdapters::Refresh)},
    {"cTSWinProcTutorialEpisodeThumbnail_SetEpisode", 0x7db381, 8, 0xd349706a,
     reinterpret_cast<void *>(&ThumbnailAdapters::SetEpisode)},
    {"cTSWinProcTutorialEpisodeThumbnail_SetSelected", 0x7db389, 32, 0xde9b8d09,
     reinterpret_cast<void *>(&ThumbnailAdapters::SetSelected)},
    {"cTSWinProcTutorialEpisodeCatalog_PopulateCell", 0x7db3aa, 32, 0xecd1d369,
     reinterpret_cast<void *>(&CatalogAdapters::PopulateCell)},
    {"cTSWinProcTutorialEpisodeCatalog_OnGenMessage5", 0x7db475, 32, 0xda9999a0,
     reinterpret_cast<void *>(&CatalogAdapters::OnGenMessage5)},
    {"cTSWinProcTutorialEpisodeThumbnail_OnGenMessage5", 0x7db4be, 32, 0xc23e0c6e,
     reinterpret_cast<void *>(&ThumbnailAdapters::OnGenMessage5)},
    {"cTSWinProcTutorialEpisodeCatalog_OnCommand", 0x7db5ad, 32, 0xab466fab,
     reinterpret_cast<void *>(&CatalogAdapters::OnCommand)},
    {"cTSWinProcTutorialEpisodeThumbnail_OnCommand", 0x7db691, 32, 0xf60d0753,
     reinterpret_cast<void *>(&ThumbnailAdapters::OnCommand)},
    {"cTSWinProcTutorialEpisodeThumbnail_OnGenMessage6", 0x7db6e7, 32, 0x56182f31,
     reinterpret_cast<void *>(&ThumbnailAdapters::OnGenMessage6)},
};
REGISTER_HOOKS(kHooks);

} // namespace
