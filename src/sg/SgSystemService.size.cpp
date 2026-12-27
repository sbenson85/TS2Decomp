// nTSSG: the cached cTSSGSystem getter (lane 261112j, scenegraph row LT2c3b). Size profile (both originals are /O1).
// See sg/SgSystemService.h.
#include "sg/SgSystemService.h"

#include "game/vtable.h"
#include "ifaces/cITSSGSystem.h"
#include "rz/Singleton_20ddfb.h" // RZFramework, ScopedRef

namespace nTSSG {
namespace {
constexpr uint32_t kSgSystemFirstId = 0x9a353ce8, kSgSystemSecondId = 0xfa353cdb; // the service's slot 5 ids
} // namespace

SgSystemRef *SgSystemRef::Acquire()
{
    mObject = nullptr;
    if (cIGZFrameWork *service = RZFramework())
        service->GetSystemService(kSgSystemFirstId, kSgSystemSecondId, &mObject); // receiver: cIGZFrameWork
    return this;
}

void *GetCachedStateService()
{
    void **cell = &ts2_rva_10cc458;
    if (*cell == nullptr) {
        SgSystemRef held;
        held.Acquire();
        *cell = held.mObject;
        // The original's local is released by 0x1cbd79 (ScopedRef::ReleaseObject, exceptions propagate).
        held.ReleaseObject();
    }
    return *cell;
}

void *GetCachedSceneManager()
{
    void **cell = &ts2_rva_10cc460;
    if (*cell == nullptr) {
        SgSystemRef held;
        held.Acquire();
        // ORIGINAL-BUG: no check that the system was found. Receiver: nTSSG::cTSSGSystem (cITSSGSystemSceneManager).
        *cell = As<ifaces::cITSSGSystem>(held.mObject)->GetSceneManager();
        held.ReleaseObject(); // 0x1cbd79, as 0x211da3
    }
    return *cell;
}

} // namespace nTSSG
