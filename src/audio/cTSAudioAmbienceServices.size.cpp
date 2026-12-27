#include "audio/cTSAudioAmbienceServices.h"

#include "audio/cTSAudioAmbienceManager.h"
#include "gz/cIGZFrameWork.h"

ScopedRef *__fastcall AcquireAudioAmbienceManager(ScopedRef *holder)
{
    holder->mObject = nullptr;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(cTSAudioAmbienceManager::kServiceId, cITSAudioAmbienceManager::kIid, &holder->mObject);
    return holder;
}

cITSAudioAmbienceManager *__cdecl GetCachedAudioAmbienceManager()
{
    cITSAudioAmbienceManager *&cell = ts2_rva_10cc64c;
    if (!cell) {
        ScopedRef held;
        AcquireAudioAmbienceManager(&held);
        cell = static_cast<cITSAudioAmbienceManager *>(held.mObject);
        held.ReleaseObject();
    }
    return cell;
}
