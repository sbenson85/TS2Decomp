#include "hook/hooks.h"
#include "ui/cTSWinProcAlbumShotsThumbnail.h"

namespace {

using A = cTSWinProcAlbumShotsThumbnailAdapters;

// cTSWinProcAlbumShotsThumbnail whole (standalone shape: ctor, dtor, and own slots).
// Its bin, cTSWinProcAlbumShotsBin, is in cTSWinProcDeferredWidgets.cpp. Folded face bodies (0x761dd3,
// 0x76264c, 0x147a30, 0x1e4d40, 0x145520, 0x3a6450, 0x169f60) are overridden on our vtable and never hooked here.
const HookSpec kHooks[] = {
    {"cTSWinProcAlbumShotsThumbnail_cTSWinProcAlbumShotsThumbnail", 0x761a01, 32, 0x42f3f620,
     const_cast<uint8_t *>(&cTSWinProcAlbumShotsThumbnail_Constructor)},
    {"cTSWinProcAlbumShotsThumbnail_Destruct", 0x761ae5, 32, 0xdf77738d,
     const_cast<uint8_t *>(&cTSWinProcAlbumShotsThumbnail_Destructor)},
    {"cTSWinProcAlbumShotsThumbnail_QueryInterface", 0x76201e, 32, 0x3bed27bc,
     reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSWinProcAlbumShotsThumbnail_vf5", 0x761bde, 31, 0x8662519c,
     reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSWinProcAlbumShotsThumbnail_vf6", 0x76278a, 32, 0x7d568759,
     reinterpret_cast<void *>(&A::OnGenMessage5)},
    {"cTSWinProcAlbumShotsThumbnail_vf7", 0x762b7d, 32, 0x0b5b5bf8,
     reinterpret_cast<void *>(&A::OnGenMessage6)},
    {"cTSWinProcAlbumShotsThumbnail_vf13", 0x762aee, 30, 0x4f3717da,
     reinterpret_cast<void *>(&A::OnCommand)},
    {"cTSWinProcAlbumShotsThumbnail_vf8_5", 0x7624f4, 31, 0x5e2bff9e,
     reinterpret_cast<void *>(&A::SetSelected)},
    {"cTSWinProcAlbumShotsThumbnail_vf8_11", 0x7624d9, 27, 0xefab6a83,
     reinterpret_cast<void *>(&A::SetAlbumEntry)},
    {"cTSWinProcAlbumShotsThumbnail_ShowEntry", 0x762051, 32, 0x53740432, reinterpret_cast<void *>(&A::ShowEntry)},
    {"cTSWinProcAlbumShotsThumbnail_OnButtonClick", 0x76292f, 32, 0xdc2ceb95, reinterpret_cast<void *>(&A::OnButtonClick)},
};
REGISTER_HOOKS(kHooks);

} // namespace
