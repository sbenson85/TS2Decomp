// The Freshness engine (lane 261223r, src/audio/cIFresh.h): the five factories cFreshnessCOMDirector registers. Every
// object is ours, and the rest is in effect through them. The factories are manual entries in db/missed-functions.jsonl (the
// director only pushes their addresses).
#include "audio/cFreshCell.h"
#include "audio/cFreshCellPlayer.h"
#include "audio/cFreshDimensionPlayer.h"
#include "audio/cFreshPlayer.h"
#include "audio/cFreshScore.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"cFreshCell_Create", 0xb0e0e3, 22, 0x4bd10f10, reinterpret_cast<void *>(&cFreshCell::Create)},
    {"cFreshCellPlayer_Create", 0xb0e0f9, 22, 0x756ec22e, reinterpret_cast<void *>(&cFreshCellPlayer::Create)},
    {"cFreshDimensionPlayer_Create", 0xb0e10f, 32, 0xc06c3ca3, reinterpret_cast<void *>(&cFreshDimensionPlayer::Create)},
    {"cFreshPlayer_Create", 0xb0e133, 32, 0x9daf1308, reinterpret_cast<void *>(&cFreshPlayer::Create)},
    {"cFreshScore_Create", 0xb0e157, 25, 0xa3fd7491, reinterpret_cast<void *>(&cFreshScore::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
