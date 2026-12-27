#include "hook/hooks.h"
#include "ui/cAlbumManager.h"
#include "ui/cAlbumManagerImages.h"

namespace {

using A = nTSUI::cAlbumManagerAdapters;

// nTSUI::cAlbumManager (0x154 bytes, vtables 0xde11f8, 0xde1218, 0xde1280, 0xde1294), whole, with the album's file names
// and picture files. The factory's managers have our vtables; the slots are hooked too, for the original's direct calls. The
// folded slots (0x237d60, 0x4e4420, 0x254bb0, 0x2309ea, 0x300a0, 0x377e0, 0x24bdb0, 0x156180, 0x148260, 0x18a7a0) are not.
// LoadAlbumById (0x60aaac) is in cTSAlbumLoader.cpp's table.
const HookSpec kHooks[] = {
    {"cAlbumManager_DeletingDestructor", 0x608e4d, 32, 0xed514546, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cAlbumManager_Destruct", 0x608c25, 32, 0x0df90f09, reinterpret_cast<void *>(&A::Destruct)},
    {"cAlbumManager_QueryInterface", 0x60b1b0, 32, 0x74b769e8, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cAlbumManager_Init", 0x60aa89, 28, 0xe80a13bc, reinterpret_cast<void *>(&A::Init)},
    {"cAlbumManager_SelectAlbum", 0x60cb43, 32, 0x75299e43, reinterpret_cast<void *>(&A::SelectAlbum)},
    {"cAlbumManager_CreateAlbum", 0x6094ae, 32, 0x913933bd, reinterpret_cast<void *>(&A::CreateAlbum)},
    {"cAlbumManager_DeleteAlbum", 0x609967, 32, 0xf48cc61f, reinterpret_cast<void *>(&A::DeleteAlbum)},
    {"cAlbumManager_SaveAlbum", 0x60c38a, 32, 0xffc63ce8, reinterpret_cast<void *>(&A::SaveAlbum)},
    {"cAlbumManager_CreateEntry", 0x608e6f, 28, 0x5aa3bf73, reinterpret_cast<void *>(&A::CreateEntry)},
    {"cAlbumManager_SelectContextAlbum", 0x60d70e, 24, 0x2808c1a5, reinterpret_cast<void *>(&A::SelectContextAlbum)},
    {"cAlbumManager_GetContextAlbumId", 0x60a85c, 32, 0x447ad8f6, reinterpret_cast<void *>(&A::GetContextAlbumId)},
    {"cAlbumManager_ShowFirstUseMessage", 0x60ce0d, 32, 0xbd963b15, reinterpret_cast<void *>(&A::ShowFirstUseMessage)},
    {"cAlbumManager_StartCapture", 0x60aff1, 32, 0x406734f9, reinterpret_cast<void *>(&A::StartCapture)},
    {"cAlbumManager_StopCapture", 0x609486, 32, 0x1cbd11ea, reinterpret_cast<void *>(&A::StopCapture)},
    {"cAlbumManager_HasCapturedFile", 0x60a94d, 21, 0xdc2cd0cb, reinterpret_cast<void *>(&A::HasCapturedFile)},
    {"cAlbumManager_GetCapturedFilePath", 0x60a92c, 32, 0x275613a0, reinterpret_cast<void *>(&A::GetCapturedFilePath)},
    {"cAlbumManager_Import", 0x60b205, 32, 0x9f41fba9, reinterpret_cast<void *>(&A::Import)},
    {"cAlbumManager_AlbumExists", 0x609408, 32, 0x2fcf7281, reinterpret_cast<void *>(&A::AlbumExists)},
    {"nTSUI_AlbumIdFromFilename", 0x60a78c, 32, 0xd354af7d, reinterpret_cast<void *>(&nTSUI::AlbumIdFromFilename)},
    {"nTSUI_ParseImageFilename", 0x75fcb0, 32, 0x79a9834e, reinterpret_cast<void *>(&nTSUI::ParseImageFilename)},
    {"nTSUI_FormatSnapshotFilename", 0x75f7c7, 32, 0xa3bd73dd, reinterpret_cast<void *>(&nTSUI::FormatSnapshotFilename)},
    {"nTSUI_FormatThumbnailFilename", 0x75fb15, 32, 0xbab93f97, reinterpret_cast<void *>(&nTSUI::FormatThumbnailFilename)},
    {"nTSUI_GetNeighborhoodKindLetter", 0x75fc52, 32, 0xb1542868,
     reinterpret_cast<void *>(&nTSUI::GetNeighborhoodKindLetter)},
    {"nTSUI_ShowMessageBox", 0x743e2d, 32, 0xcc03e0ff, reinterpret_cast<void *>(&nTSUI::ShowMessageBox)},
    {"cAlbumManager_Shutdown", 0x60cffe, 32, 0xaa49d336, reinterpret_cast<void *>(&A::Shutdown)},
    {"cAlbumManager_AddSnapshot", 0x60993f, 25, 0xd7a6df3f, reinterpret_cast<void *>(&A::AddSnapshot)},
    {"cAlbumManager_DoMessage", 0x609ae3, 32, 0x6d082cac, reinterpret_cast<void *>(&A::DoMessage)},
    {"cAlbumManager_Construct", 0x608881, 32, 0xe57b91f2, reinterpret_cast<void *>(&A::Construct)},
    {"cAlbumManager_Create", 0x60a622, 32, 0x983e9892, reinterpret_cast<void *>(&nTSUI::cAlbumManager::Create)},
    {"cAlbumManager_AddFamilyPortrait", 0x608fa2, 32, 0xe64f7706,
     MemberAddress<&nTSUI::cAlbumManager::AddFamilyPortrait>()},
    {"cAlbumManager_EnableCameraEffects", 0x60a4e2, 32, 0xc8657eff,
     MemberAddress<&nTSUI::cAlbumManager::EnableCameraEffects>()},
    {"cAlbumManager_DisableCameraEffects", 0x609a7b, 32, 0xa07a53e2,
     MemberAddress<&nTSUI::cAlbumManager::DisableCameraEffects>()},
    {"cAlbumManager_ApplyCameraEffects", 0x60cc60, 32, 0xbc332a63,
     MemberAddress<&nTSUI::cAlbumManager::ApplyCameraEffects>()},
    {"cAlbumManager_TakePicture", 0x60a20a, 32, 0xf39c921e, MemberAddress<&nTSUI::cAlbumManager::TakePicture>()},
    {"cAlbumManager_SnapPicture", 0x60d08d, 32, 0x5cd7e305, MemberAddress<&nTSUI::cAlbumManager::SnapPicture>()},
    {"cAlbumManager_SnapPictureWithoutMarker", 0x60a962, 32, 0x3ffb68bd,
     MemberAddress<&nTSUI::cAlbumManager::SnapPictureWithoutMarker>()},
    {"cAlbumManager_ShowAlbum", 0x60cec3, 32, 0xfaa18c9d, MemberAddress<&nTSUI::cAlbumManager::ShowAlbum>()},
    {"cAlbumManager_CollectAlbumIds", 0x60a6c4, 32, 0x9498e2d4, MemberAddress<&nTSUI::cAlbumManager::CollectAlbumIds>()},
    {"cAlbumManager_MoveAlbumsToNeighborhood", 0x60abb4, 32, 0x96691c77,
     MemberAddress<&nTSUI::cAlbumManager::MoveAlbumsToNeighborhood>()},
    {"cAlbumManager_RenumberAlbums", 0x60afac, 32, 0xf6e3e1a4, MemberAddress<&nTSUI::cAlbumManager::RenumberAlbums>()},
    {"cAlbumManager_RenumberAlbum", 0x60c13b, 32, 0xdaa3e74e, MemberAddress<&nTSUI::cAlbumManager::RenumberAlbum>()},
    {"cAlbumManager_RenameAlbumPictures", 0x60bb0f, 32, 0x22ab1efe,
     MemberAddress<&nTSUI::cAlbumManager::RenameAlbumPictures>()},
    {"nTSUI_AddAlbumPicture", 0x75f5b3, 32, 0x3279b796, reinterpret_cast<void *>(&nTSUI::AddAlbumPicture)},
    {"nTSUI_CurrentAlbumDirectory", 0x75fd9c, 32, 0xb5a210e0, reinterpret_cast<void *>(&nTSUI::CurrentAlbumDirectory)},
    {"nTSUI_LoadPicture", 0x75f4d6, 32, 0x1f4365aa, reinterpret_cast<void *>(&nTSUI::LoadPicture)},
    {"nTSUI_WriteSnapshot", 0x75f362, 32, 0x68ba3744, reinterpret_cast<void *>(&nTSUI::WriteSnapshot)},
    {"nTSUI_WriteThumbnail", 0x75f904, 32, 0xe31c6551, reinterpret_cast<void *>(&nTSUI::WriteThumbnail)},
    {"nTSUI_SaveBitmap", 0x75fdda, 32, 0x39ba9983, reinterpret_cast<void *>(&nTSUI::SaveBitmap)},
    {"nTSUI_ApplySketchEffect", 0x76160b, 32, 0x19dc6284, reinterpret_cast<void *>(&nTSUI::ApplySketchEffect)},
    {"nTSUI_FindEdgeStrengths", 0x760f5d, 32, 0xa6c4e23c, reinterpret_cast<void *>(&nTSUI::FindEdgeStrengths)},
    {"nTSUI_TraceEdges", 0x7617d5, 32, 0xf27f23ff, reinterpret_cast<void *>(&nTSUI::TraceEdges)},
    {"nTSUI_FollowEdge", 0x760eae, 32, 0x6be7b6b7, reinterpret_cast<void *>(&nTSUI::FollowEdge)},
    {"nTSUI_DrawSketch", 0x760dc4, 32, 0x39474b8b, reinterpret_cast<void *>(&nTSUI::DrawSketch)},
    {"nTSUI_FormatSnapshotPath", 0x75f88f, 32, 0x1d14dee5, reinterpret_cast<void *>(&nTSUI::FormatSnapshotPath)},
    {"nTSUI_FormatThumbnailPath", 0x75fbdd, 32, 0x408e09b6, reinterpret_cast<void *>(&nTSUI::FormatThumbnailPath)},
};
REGISTER_HOOKS(kHooks);

} // namespace
