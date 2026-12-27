#pragma once
#include <cstdint>
#include "game/owned.h"
#include "rz/MessageIdSet.h"

class cIGZMessageServer2;
class cIGZMessageTarget2;

// Helpers of the MiscHelpersB group. RVAs are 1.18.0.187.

// A holder whose only field is an object pointer, filled by the service object (the same 4-byte
// layout as RZAutoRef and ScopedRef).
struct ServiceHolder {
    void *mObject;

    // 0x1c02bf (__thiscall, no arguments, plain ret): clears mObject, then asks the service object
    // (RZFramework, game global 0x10c9378) for one through its vtable slot 5, with the
    // identifiers 0x04fa845b (first parameter) and 0x652294c7 (second), and mObject as the output.
    // Nothing else happens when there is no service object. Returns this.
    ServiceHolder *QueryFromService();
};

static_assert(sizeof(ServiceHolder) == 4, "ServiceHolder layout");

// Cache of GetCachedServiceObjectB (0x9c5baa): the UI defaults service (cell 0x10f51b0).
TS2_OWNED_STATIC(void *, 10f51b0);
inline void *&CachedServiceObjectB() { return ts2_rva_10f51b0; }

// 0x9c5baa (__cdecl, no arguments): returns game global 0x10f51b0 (a cached object). When it is
// null, the object is queried from the service (identifiers 0xc2c2eb0f first, 0x22c2eb1f second,
// as 0x20dbb3 does), stored in the global, and the local reference is released with
// ScopedRef::ReleaseObject (0x1cbd79, exceptions propagate). Re-reads the global on return.
void *GetCachedServiceObjectB();
