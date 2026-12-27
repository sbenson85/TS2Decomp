#pragma once
#include "rz/Singleton_20ddfb.h" // ScopedRef

// The two service references the UI script's bitmap classes take (RVAs 1.18.0.187). Each is __thiscall on a ScopedRef
// (the same shape as AcquireGraphicSystem in gz/cRZCursor.h): the holder is nulled, then the framework's
// GetSystemService writes the service into it (nothing when there is no framework). The caller releases the holder with
// ScopedRef::ReleaseObject.

// 0x5c7444: the UI script service (cGZUIScriptService, id 0x5a356e15 / iid 0xfa3562fa).
ScopedRef *AcquireUIScriptService(ScopedRef *ref);

// 0x6754b3: the draw system (cIGZDrawSystem, id 0xeb2ea3cb / iid 0x4b2ea3b3).
ScopedRef *AcquireDrawSystem(ScopedRef *ref);

// The RVA hooks' entry points: `this` (the holder) in ecx, no stack arguments.
struct cTSUIScriptServiceRefsAdapters {
    static ScopedRef *__fastcall AcquireUIScriptService(ScopedRef *ref, void *);
    static ScopedRef *__fastcall AcquireDrawSystem(ScopedRef *ref, void *);
};
