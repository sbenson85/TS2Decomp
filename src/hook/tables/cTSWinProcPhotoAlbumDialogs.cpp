#include "hook/hooks.h"
#include "ui/cTSWinProcPhotoAlbumDialogs.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcCreatePhotoAlbum_Create", 0x709c6a, 32, 0xb57b2092, reinterpret_cast<void *>(&cTSWinProcCreatePhotoAlbum::Create)},
    {"cTSWinProcViewPhotoAlbum_Create", 0x70b3d3, 32, 0xb3a90a43, reinterpret_cast<void *>(&cTSWinProcViewPhotoAlbum::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
