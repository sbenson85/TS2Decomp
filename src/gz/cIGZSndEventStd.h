#pragma once
// The sound event interface (iid 0x5b523ba4, lane 261204ak): what cGZSndSys asks of the events it makes (0xb286d4) and
// routes. Implemented by the GZ sound event cGZSndEventStd (its +0x2c face, vtable 0xe81488, whose +0 is a
// cRZMessage2Standard) and by the audio event cTSAudioEvent (src/audio/cTSAudioEvent.h), which answers this iid with its
// cITSAudioEvent face: the same vtable, so the names are cITSAudioEvent's slots 3 .. 6.
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZMessage2Standard;

class cIGZSndEventStd : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x5b523ba4;

    virtual bool IsEvent() = 0;                       // 3 (cGZSndEventStd 0x1480a0: whether SetEventId ran)
    virtual uint32_t GetEventId() = 0;                // 4 (0x147a30)
    virtual uint32_t SetEventId(uint32_t id) = 0;     // 5 (0xb288dc: the id, and IsEvent's flag set)
    virtual cIGZMessage2Standard *AsMessage() = 0;    // 6 (cGZSndEventStd: its +0 message, this - 0x2c)
};
