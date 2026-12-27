#pragma once
// The interfaces of a creator of sounds (lane 261225zr), implemented by cHitSegmentTrackCreator and
// cHitSegmentDataSourceChannelCreator (audio/cHitSegmentCreators.h). The names of the classes are the RTTI's; slot names are
// tentative.
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZString;

// What cIGZSndMgr::AddCreator takes.
class cIGZSoundCreator : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x3af9866f;
    // `instance` and `instanceHigh` are the low and the high half of the sound's id.
    virtual bool CreateSound(uint32_t instance, uint32_t instanceHigh, uint32_t a, uint32_t b, uint32_t riid, void **out) = 0; // 3
};

// Told each key of the creator's section in the sound ini file (cHitIniFile::ConfigureCreator), a resource group.
// The last two arguments mean nothing: cHitIniFile (0xb2b566), the one caller, gives zeroes, and neither creator reads them.
class cIGZSoundCreatorSoundDefRegistrar : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x1b6c8b18;
    virtual bool RegisterGroup(uint32_t group, const cIGZString *value, uint32_t unused1, uint32_t unused2) = 0; // 3
};

class cIGZSndDefParserRegistrar : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x5b8d131c;
    virtual bool SetParser(cIGZUnknown *parser) = 0; // 3
};
