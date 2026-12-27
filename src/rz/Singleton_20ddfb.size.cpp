#include "rz/Singleton_20ddfb.h"

#include "game/owned.h"
#include "rz/RZFrameworkHelpers.h"
#include "gz/cIGZFrameWork.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSRouteManager.h"

#include <windows.h>

// The caches (owned statics).
TS2_OWNED_STATIC(void *, 10cc288); // TSGlobals
TS2_OWNED_STATIC(void *, 10cc2b8); // CachedRouteManager
TS2_OWNED_STATIC(void *, 10cc2d4); // GetCachedCatalog

namespace {

inline void *&CatalogCache() { return ts2_rva_10cc2d4; }

// Identifiers passed to the framework's GetSystemService (slot 5). The original pushes the output pointer first, then
// 0x7a3e566d, then 0x7a3e667d, so the latter is the first argument.
constexpr uint32_t kServiceIdFirst = 0x7a3e667d;
constexpr uint32_t kServiceIdSecond = 0x7a3e566d;
constexpr uint32_t kLanguageManagerServiceId = 0x441e5070;
constexpr uint32_t kLanguageManagerIid = 0x54b7d5;

} // namespace

cIGZFrameWork *RZFramework()
{
    return static_cast<cIGZFrameWork *>(ts2_rva_10c9378);
}

ScopedRef *ScopedRef::AcquireFromService()
{
    mObject = nullptr;
    if (cIGZFrameWork *framework = RZFramework()) {
        // The result is not used by the original.
        framework->GetSystemService(kServiceIdFirst, kServiceIdSecond, &mObject);
    }
    return this;
}

ScopedRef *ScopedRef::AcquireLanguageManagerRef()
{
    mObject = nullptr;
    if (cIGZFrameWork *framework = RZFramework()) {
        // The result is not used by the original.
        framework->GetSystemService(kLanguageManagerServiceId, kLanguageManagerIid, &mObject);
    }
    return this;
}

void ScopedRef::ReleaseObject()
{
    // The original is `try { p->Release(); } catch (...) {}` compiled with /EHs (its FuncInfo
    // flags are 5: EHs | noexcept): C++ exceptions are swallowed, SEH exceptions propagate. Our
    // /EHsc catch(...) behaves the same.
    if (!mObject) return;
    try {
        static_cast<cIGZUnknown *>(mObject)->Release();
    } catch (...) {
    }
}

cITSGlobals *TSGlobals()
{
    void **cached = &ts2_rva_10cc288;
    if (*cached == nullptr) {
        ScopedRef ref{nullptr};
        *cached = ref.AcquireFromService()->mObject;
        ref.ReleaseObject();
    }
    return static_cast<cITSGlobals *>(*cached);
}

cITSRouteManager *CachedRouteManager()
{
    void **cached = &ts2_rva_10cc2b8;
    if (*cached == nullptr) *cached = TSGlobals()->GetRouteManager();
    return static_cast<cITSRouteManager *>(*cached);
}

__declspec(noinline) cITSCatalog *__cdecl GetCachedCatalog()
{
    void *&cached = CatalogCache();
    if (cached == nullptr) cached = TSGlobals()->GetCatalog();
    return static_cast<cITSCatalog *>(cached);
}
