#pragma once
#include "gz/cIGZUnknown.h"

struct cGZPersistResourceKey;

// cIGZPersistDBSegmentNamespace (game table 0xda5244, 7 slots): what a segment holds at cGZPersistDBSegment's
// mNamespace, translating record keys between the form stored in the file and the form the game uses. Each mapping
// writes `to` (which may be `from`) and answers whether a rule applied; with none it copies the key unchanged. The one
// implementer is the cTSPersistDBSegmentT segment's +0x1c4 face (slot 3 0x1d46c0, slot 4 0x1d4680). Slots 5 and 6 hold
// the group the persist reader and writer look dependent resources up in.
class cIGZPersistDBSegmentNamespace : public cIGZUnknown {
public:
    virtual bool MapKeyForSave(const cGZPersistResourceKey *from, cGZPersistResourceKey *to) = 0; // slot 3: writing an index
    virtual bool MapKeyOnLoad(const cGZPersistResourceKey *from, cGZPersistResourceKey *to) = 0;  // slot 4: reading one
    virtual uint32_t GetGroup() = 0;              // slot 5
    virtual void SetGroup(uint32_t group) = 0;    // slot 6
};
