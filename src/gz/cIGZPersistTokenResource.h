#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZPersistTokenRecord;

// Interface id 0xa2ace668: a resource that loads and saves itself through a token record. cSLTokenResourceFactory asks
// the resources it reads and writes for it; no implementer is known in the game, so the name and slot 5 are guesses from
// that one caller.
class cIGZPersistTokenResource : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xa2ace668;

    virtual bool ReadTokens(cIGZPersistTokenRecord *record) = 0;  // slot 3
    virtual bool WriteTokens(cIGZPersistTokenRecord *record) = 0; // slot 4
    // Slot 5; nothing calls it: the factory uses slots 3, 4 and 6
    virtual void UnidentifiedSlot5() = 0;
    virtual bool WritesText() = 0;                                // slot 6: the record is to be written as text
};
