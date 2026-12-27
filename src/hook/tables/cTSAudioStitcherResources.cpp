// The sound stitchers, the audio resource classes and cTSSoundInfo (src/audio/, lane 261225zq): the COM factories. Every
// object of these classes is ours, and the rest is in effect through them.
#include "audio/cTSAudioResourceFactory.h"
#include "audio/cTSAudioResourceFileNameToResKeyConverter.h"
#include "audio/cTSAudioSoundMultiPlaylist.h"
#include "audio/cTSAudioSoundStitcherManager.h"
#include "audio/cTSSoundInfo.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSAudioSoundStitcherManager_Create", 0x2332ee, 32, 0x24519524, reinterpret_cast<void *>(&cTSAudioSoundStitcherManager::Create)},
    {"cTSAudioResourceFileNameToResKeyConverter_Create", 0x233ce5, 31, 0xab9b9e04, reinterpret_cast<void *>(&cTSAudioResourceFileNameToResKeyConverter::Create)},
    {"cTSAudioResourceFactory_Create", 0x22ecd9, 32, 0x0eb06a0f, reinterpret_cast<void *>(&cTSAudioResourceFactory::Create)},
    {"cTSAudioSoundMultiPlaylist_Create", 0x2345c2, 32, 0x5ddba451, reinterpret_cast<void *>(&cTSAudioSoundMultiPlaylist::Create)},
    {"cTSSoundInfo_Create", 0xc0a1ec, 31, 0x18ef5ee0, reinterpret_cast<void *>(&cTSSoundInfo::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
