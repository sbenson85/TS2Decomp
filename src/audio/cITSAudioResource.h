#pragma once
// cITSAudioResource (iid 0x6ea603ce): what cTSAudioResourceFactory reads and writes, a resource of the audio system. Its two
// implementers are cTSAudioResourceSoundPlaylist and cTSAudioResourceSoundMetaData, each also a cIGZPersistResource with the
// same key.
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZIStream;
class cIGZOStream;
struct cGZPersistResourceKey;

class cITSAudioResource : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6ea603ce;
    virtual bool SetKey(const cGZPersistResourceKey &key) = 0; // 3
    // The last two arguments are the factory's (cIGZPersistResourceFactory::CreateInstance); neither implementer uses them.
    virtual bool Read(cIGZIStream *stream, uint32_t a, uint32_t b) = 0;  // 4
    virtual bool Write(cIGZOStream *stream, uint32_t a, uint32_t b) = 0; // 5
};
