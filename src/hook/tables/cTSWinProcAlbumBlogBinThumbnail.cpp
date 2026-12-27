#include "hook/hooks.h"
#include "ui/cTSWinProcAlbumBlogBinThumbnail.h"

namespace {

using A = cTSWinProcAlbumBlogBinThumbnailAdapters;

// cTSWinProcAlbumBlogBinThumbnail whole (standalone shape: ctor, dtor, and own slots).
// Its bin, cTSWinProcAlbumBlogBin, is in cTSWinProcDeferredWidgets.cpp. Folded face bodies (0x761dd3,
// 0x76264c, 0x147a30, 0x149c60, 0x145770, 0x14a260, 0x46390) are overridden on our vtable and never hooked here.
const HookSpec kHooks[] = {
    {"cTSWinProcAlbumBlogBinThumbnail_cTSWinProcAlbumBlogBinThumbnail", 0x764ced, 32, 0x8c58dbcd,
     const_cast<uint8_t *>(&cTSWinProcAlbumBlogBinThumbnail_Constructor)},
    {"cTSWinProcAlbumBlogBinThumbnail_Destruct", 0x764da9, 32, 0xa84e2eab,
     const_cast<uint8_t *>(&cTSWinProcAlbumBlogBinThumbnail_Destructor)},
    {"cTSWinProcAlbumBlogBinThumbnail_QueryInterface", 0x76545a, 32, 0x893a540b,
     reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSWinProcAlbumBlogBinThumbnail_vf3", 0x764fc5, 32, 0x9c0ffe98,
     reinterpret_cast<void *>(&A::DoWinProcMessage)},
    {"cTSWinProcAlbumBlogBinThumbnail_vf5", 0x764e6d, 31, 0x1f73556f,
     reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSWinProcAlbumBlogBinThumbnail_vf6", 0x765a4a, 32, 0x13eeb5a9,
     reinterpret_cast<void *>(&A::OnGenMessage5)},
    {"cTSWinProcAlbumBlogBinThumbnail_vf7", 0x765d0b, 32, 0x99953f97,
     reinterpret_cast<void *>(&A::OnGenMessage6)},
    {"cTSWinProcAlbumBlogBinThumbnail_vf13", 0x765c8b, 30, 0xc721fd28,
     reinterpret_cast<void *>(&A::OnCommand)},
    {"cTSWinProcAlbumBlogBinThumbnail_vf8_5", 0x7657c5, 32, 0x0f1428f1,
     reinterpret_cast<void *>(&A::SetSelected)},
    {"cTSWinProcAlbumBlogBinThumbnail_vf8_11", 0x7657aa, 27, 0x42ed81e8,
     reinterpret_cast<void *>(&A::SetAlbumEntry)},
    {"cTSWinProcAlbumBlogBinThumbnail_ShowEntry", 0x76548d, 32, 0xb0a9d85f, reinterpret_cast<void *>(&A::ShowEntry)},
    {"cTSWinProcAlbumBlogBinThumbnail_OnButtonClick", 0x765b4c, 32, 0xf5bf2276, reinterpret_cast<void *>(&A::OnButtonClick)},
};
REGISTER_HOOKS(kHooks);

} // namespace
