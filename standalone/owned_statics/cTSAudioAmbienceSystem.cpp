// Owned statics of the ambience system and its layers (lane 261224a; standalone/owned_statics/README.md).
#include "audio/cTSAudioAmbienceLayer.h"
#include "audio/cTSAudioAmbienceLog.h"
#include "audio/cTSAudioAmbienceServices.h"
#include "audio/cTSAudioAmbienceSystem.h"

TS2_OWNED_STATIC(const char *, ff5f14) = "TSAudioAmbience  "; // the ambience log channel
TS2_OWNED_STATIC(audioambience::NameHash, 10cc540){0xff71187f, 0xa80c8491}; // "AmbienceSceneNodeConstants", hashed at start-up
TS2_OWNED_STATIC(audioambience::NameHash, 10cc548){0xff12f525, 0x26c24d29}; // "PrimitiveClassIds"
TS2_OWNED_STATIC(audioambience::NameHash, 10cc550){0xffcc79ec, 0xf8b61e1c}; // "AmbienceSystem"
TS2_OWNED_STATIC(cITSAudioAmbienceManager *, 10cc64c){};      // the cached ambience manager
TS2_OWNED_STATIC(audioambience::NameHash, 10cc690){0xfffc56ab, 0x44beb649}; // "defaultlayer"
