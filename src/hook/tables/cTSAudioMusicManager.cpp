// cTSAudioMusicManager (lanes KI, 261224b; src/audio/cTSAudioMusicManager.h): the factory (every music manager is ours, and
// so are its states, directories, stations and pieces of music; the rest is in effect through it), and the playlist's bodies
// that the game's derived class cTSAudioResourceSoundPlaylist uses (src/audio/cTSAudioSoundPlaylist.h).
#include "audio/cTSAudioMusicManager.h"
#include "audio/cTSAudioSoundPlaylist.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSAudioSoundPlaylist_Create", 0x23421a, 32, 0x1ec86485, reinterpret_cast<void *>(&cTSAudioSoundPlaylist::Create)},
    {"cTSAudioMusicManager_Create", 0x214c96, 32, 0x1dc27616, reinterpret_cast<void *>(&cTSAudioMusicManager::Create)},
    {"cTSAudioSoundPlaylist_Construct", 0x23413f, 32, 0x5c6b9656, reinterpret_cast<void *>(&cTSAudioSoundPlaylistAdapters::Construct)},
    {"cTSAudioSoundPlaylist_Destruct", 0x2341a8, 32, 0x809eb812, reinterpret_cast<void *>(&cTSAudioSoundPlaylistAdapters::Destruct)},
    {"cTSAudioSoundPlaylist_QueryInterface", 0x2342c6, 32, 0x79f3b947, reinterpret_cast<void *>(&cTSAudioSoundPlaylistAdapters::QueryInterface)},
    {"cTSAudioSoundPlaylist_SetFlags", 0x234430, 10, 0xccdbb078, reinterpret_cast<void *>(&cTSAudioSoundPlaylistAdapters::SetFlags)},
    {"cTSAudioSoundPlaylist_ClearFlags", 0x23420e, 12, 0x99603c4b, reinterpret_cast<void *>(&cTSAudioSoundPlaylistAdapters::ClearFlags)},
    {"cTSAudioSoundPlaylist_Add", 0x2341e7, 32, 0xe0006d57, reinterpret_cast<void *>(&cTSAudioSoundPlaylistAdapters::Add)},
    {"cTSAudioSoundPlaylist_Remove", 0x2343b8, 32, 0x64ab0392, reinterpret_cast<void *>(&cTSAudioSoundPlaylistAdapters::Remove)},
    {"cTSAudioSoundPlaylist_Clear", 0x2343ff, 25, 0x1b83ee8f, reinterpret_cast<void *>(&cTSAudioSoundPlaylistAdapters::Clear)},
    {"cTSAudioSoundPlaylist_Shuffle", 0x2342f9, 32, 0xaebfa293, reinterpret_cast<void *>(&cTSAudioSoundPlaylistAdapters::Shuffle)},
    {"cTSAudioSoundPlaylist_PickSoundId", 0x23425d, 32, 0xc34d313f, reinterpret_cast<void *>(&cTSAudioSoundPlaylistAdapters::PickSoundId)},
    {"cTSAudioSoundPlaylist_Reset", 0x234418, 24, 0x39cc0072, reinterpret_cast<void *>(&cTSAudioSoundPlaylistAdapters::Reset)},
};
REGISTER_HOOKS(kHooks);

} // namespace
