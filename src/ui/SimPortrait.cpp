#include "ui/SimPortrait.h"

#include "game/vtable.h"
#include "gz/cIGZBuffer.h"
#include "rz/Singleton_20ddfb.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

cRZAutoRefCount<cIGZBuffer> LoadSimPortrait(uint32_t personDataId, uint32_t width, uint32_t height)
{
    cRZAutoRefCount<cIGZBuffer> portrait;
    ScopedRef services{};
    services.AcquireUIServiceManagerRef();
    auto *const manager = static_cast<cITSUIServiceManager *>(services.mObject);
    if (auto *const thumbnails = manager ? As<cITSUIThumbnailService>(manager->GetService3()) : nullptr) {
        const bool found = thumbnails->GetScaledSimThumbnail(personDataId, width, height, cIGZBuffer::kIid,
                                                             portrait.AsPPVoid(), true, true);
        if (!found) portrait = nullptr;
    }
    services.ReleaseObject();
    return portrait;
}
