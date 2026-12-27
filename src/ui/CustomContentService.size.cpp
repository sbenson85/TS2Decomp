// The custom content service for the UI's material pickers (src/ui/CustomContentService.h).
#include "ui/CustomContentService.h"

#include "gz/cIGZFrameWork.h"
#include "rz/RZFrameworkHelpers.h"
#include "ts/cTSCustomContentSupport.h"

ScopedRef *__fastcall AcquireCustomContentSupport(ScopedRef *ref)
{
    ref->mObject = nullptr;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(cTSCustomContentSupport::kServiceId, cTSCustomContentSupport::kIid, &ref->mObject);
    return ref;
}
