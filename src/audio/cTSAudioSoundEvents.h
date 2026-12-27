#pragma once
// The game's sound events (cITSAudioEvent): what is asked for when an object or a Sim makes a sound. The event modifier
// manager (cTSAudioEventModManager) receives them as messages, lets the modifiers change them and posts them to the sound
// manager, whose handler (cTSAudioEventHandler) starts and stops the sounds.
#include "audio/cTSAudioEvent.h"
#include "gz/cRZAutoRefCount.h"

#include <cstdint>

namespace soundevent {

enum EventId : uint32_t {
    kStart = 0xcbc78960,
    kStop = 0x2bc78968,
};

// The keys of an event's values.
enum Key : uint32_t {
    kName = 0x2bcb73fc,         // the sound's name
    kObjectId = 0xabd5d0a2,     // the object that makes it
    kInstance = 0xcd8fce67,     // the instance id: what a later event names it by
    kNameWord = 0xadd18547,     // music::WordOf the name
    kPosition = 0xabcb73f3,     // where it is heard
    kLowFilter = 0xac2b8c1c,    // the frequencies the object quality effect cuts at
    kHighFilter = 0xac2b8c25,
    kRoom = 0x0c683d79,         // the room and the level it is in
    kLevel = 0x0c683d7d,
};

} // namespace soundevent
