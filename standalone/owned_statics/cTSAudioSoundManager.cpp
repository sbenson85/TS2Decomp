// cTSAudioSoundManager's statics (src/audio/cTSAudioSoundManager.cpp) for image-free builds.
#include <cstdint>

#include "game/owned.h"
#include "gz/cConnectionManager.h"

// ---- RVA-sorted owned statics (tools/py -I tools/ownedcheck.py --add; keep sorted by RVA) ----

TS2_OWNED_STATIC(uint32_t, ff4af8) = 0x10000; // the last sound instance id handed out
TS2_OWNED_STATIC(uint32_t, 10cc4c8) = 0xff11ce39; // the tuning resource's instance words (XC slot 120)
TS2_OWNED_STATIC(uint32_t, 10cc4cc) = 0x067b4265;
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10cc528){}; // the behaviour connection manager, once asked for
