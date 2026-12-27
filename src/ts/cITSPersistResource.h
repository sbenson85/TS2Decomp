#pragma once
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZString.h"

#include <cstdint>

// cITSPersistResource (interface id 0x456b8543): a persisted resource that tracks whether it has unsaved changes. Its
// RTTI base is cIGZPersistResource; only the dirty-state pair is used here (cTSPersistContext).
class cITSPersistResource : public cIGZPersistResource {
public:
    // UNKNOWN: slot 12 (ret 4; cTSBusinessInfo's 0x47c680, cTSDataTables' 0xb62c30); no caller seen.
    virtual void UnidentifiedSlot12(cIGZString *out) = 0; // cTSDataTables writes its class name to out; eax-ignored: no caller of this slot was found, so none reads the result
    // UNKNOWN: slot 13 (ret 4; cTSBusinessInfo's 0x47d430, cTSDataTables' 0x300a0); no caller seen.
    virtual void UnidentifiedSlot13(uint32_t) = 0;
    virtual uint8_t IsDirty() = 0;                 // slot 14
    virtual void SetDirty(uint32_t dirty) = 0;     // slot 15
};
