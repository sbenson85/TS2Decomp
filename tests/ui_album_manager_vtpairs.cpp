// Vtable pairs for nTSUI::cAlbumManager (lanes 261222zk, 261222zw).
#include "vt_pairs.h"

#include <cstdint>

extern "C" const uint8_t ts2_nTSUI_cAlbumManager_service_vftable, ts2_nTSUI_cAlbumManager_album_vftable,
    ts2_nTSUI_cAlbumManager_target_vftable, ts2_nTSUI_cAlbumManager_container_vftable;
#pragma comment(linker, "/alternatename:_ts2_nTSUI_cAlbumManager_service_vftable=??_7cAlbumManager@nTSUI@@6BcTSUIService@@@")
#pragma comment(linker, "/alternatename:_ts2_nTSUI_cAlbumManager_album_vftable=??_7cAlbumManager@nTSUI@@6BcIAlbumManager@1@@")
#pragma comment(linker, "/alternatename:_ts2_nTSUI_cAlbumManager_target_vftable=??_7cAlbumManager@nTSUI@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_nTSUI_cAlbumManager_container_vftable=??_7cAlbumManager@nTSUI@@6BcITSDataContainer@@@")

namespace {

const vtpair::Entry kAlbumManagerPairs[] = {
    {"nTSUI::cAlbumManager (+0 cTSUIService)", 0xde11f8u,
     [] { return static_cast<const void *>(&ts2_nTSUI_cAlbumManager_service_vftable); }},
    {"nTSUI::cAlbumManager (+8 cIAlbumManager)", 0xde1218u,
     [] { return static_cast<const void *>(&ts2_nTSUI_cAlbumManager_album_vftable); }},
    {"nTSUI::cAlbumManager (+0xc cIGZMessageTarget2)", 0xde1280u,
     [] { return static_cast<const void *>(&ts2_nTSUI_cAlbumManager_target_vftable); }},
    {"nTSUI::cAlbumManager (+0x10 cITSDataContainer)", 0xde1294u,
     [] { return static_cast<const void *>(&ts2_nTSUI_cAlbumManager_container_vftable); }},
};

REGISTER_VT_PAIRS(kAlbumManagerPairs);

} // namespace
