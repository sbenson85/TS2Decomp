// The cached world DB of nTSWorld's helper module (lane RZ): src/world/WorldService.h.
#include "world/WorldService.h"

#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"

namespace worldsvc {

nTSWorld::cIWorldDB *CachedWorldDB()
{
    void **const cached = &ts2_rva_10cc45c;
    if (*cached == nullptr) {
        ScopedRef ref{nullptr};
        if (cIGZFrameWork *const service = RZFramework()) {
            using Acquire = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, void **);
            service->GetSystemService(nTSWorld::cWorldDB::kServiceId, nTSWorld::cWorldDB::kIid, &ref.mObject);
        }
        *cached = ref.mObject;
        ref.ReleaseObject();
    }
    return static_cast<nTSWorld::cIWorldDB *>(*cached);
}

// 0x212e61
nTSWorld::cIWorldDB *__cdecl GetWorldDB()
{
    void **const cached = &ts2_rva_10cc45c;
    if (*cached == nullptr) {
        ScopedRef ref;
        *cached = AcquireWorldDBRef(&ref)->mObject;
        ref.ReleaseObject();
    }
    return static_cast<nTSWorld::cIWorldDB *>(*cached);
}

} // namespace worldsvc
