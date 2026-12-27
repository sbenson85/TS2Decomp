// The sound data sources, caches and creators of lane 261225zr: each class's COM factory. Everything else is in effect through
// it: only the constructors and the destructors name the vtables.
#include "audio/cGZSndDefaultEventHandler.h"
#include "audio/cGZSndInstanceCache.h"
#include "audio/cGZSndPropertyCache.h"
#include "audio/cGZSndSegmentDataSourceCreator.h"
#include "audio/cGZWave.h"
#include "audio/cHitMp3DecoderDataSource.h"
#include "audio/cHitSegmentCreators.h"
#include "audio/cWaveXA.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZSndPropertyCache_Create", 0xb2234c, 22, 0xf7dd40f0,
     reinterpret_cast<void *>(&cGZSndPropertyCache::Create)},
    {"cGZSndInstanceCache_Create", 0xb2231d, 22, 0x932c2966,
     reinterpret_cast<void *>(&cGZSndInstanceCache::Create)},
    {"cGZSndDefaultEventHandler_Create", 0xb22307, 22, 0x83ba7150,
     reinterpret_cast<void *>(&cGZSndDefaultEventHandler::Create)},
    {"cGZSndSegmentDataSourceCreator_Create", 0xb22362, 22, 0xfdf6add8,
     reinterpret_cast<void *>(&cGZSndSegmentDataSourceCreator::Create)},
    {"cGZWave_Create", 0xb22391, 22, 0x296e1cf8,
     reinterpret_cast<void *>(&cGZWave::Create)},
    {"cWaveXA_Create", 0xb223a7, 25, 0xce447b4a,
     reinterpret_cast<void *>(&cWaveXA::Create)},
    {"cHitSegmentTrackCreator_Create", 0xb2a388, 22, 0xbd37841e,
     reinterpret_cast<void *>(&cHitSegmentTrackCreator::Create)},
    {"cHitSegmentDataSourceChannelCreator_Create", 0xb2a372, 22, 0xeb19aba4,
     reinterpret_cast<void *>(&cHitSegmentDataSourceChannelCreator::Create)},
    {"cHitMp3DecoderDataSource_Create", 0xb382bc, 32, 0xfb4f56f4,
     reinterpret_cast<void *>(&cHitMp3DecoderDataSource::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
