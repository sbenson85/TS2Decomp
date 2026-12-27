#include "hook/hooks.h"
#include "ui/cAlbum.h"
#include "ui/cTSWinProcAlbumUpload.h"
#include "ui/cTSWinProcViewfinder.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSUI_cAlbum_Create", 0x60a5b8, 32, 0xe290d8ca, reinterpret_cast<void *>(&nTSUI::cAlbum::Create)},
    {"nTSUI_cTSWinProcViewfinder_Create", 0x612dc1, 32, 0x3d11ff78,
     reinterpret_cast<void *>(&nTSUI::cTSWinProcViewfinder::Create)},
    {"nTSUI_cTSWinProcAlbumUpload_Create", 0x613260, 32, 0xe454312e,
     reinterpret_cast<void *>(&nTSUI::cTSWinProcAlbumUpload::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
