// Owned statics of cRZNameLookup's threads and address cache (standalone/owned_statics/README.md). The image's static
// initialiser builds the cache (XC slot 526).
#include "rz/cRZNameLookup.h"

TS2_OWNED_STATIC(cRZThread *, 10f4fd0)[cRZNameLookup::kMaxThreads]{};
TS2_OWNED_STATIC(bool, 10f4fdc)[cRZNameLookup::kMaxThreads]{};
TS2_OWNED_STATIC(bool, 10f4fe0)[cRZNameLookup::kMaxThreads]{};
TS2_OWNED_STATIC(uint32_t, 10f4fe4){};
TS2_OWNED_STATIC(RZAddressCache, 10f4fe8){};
