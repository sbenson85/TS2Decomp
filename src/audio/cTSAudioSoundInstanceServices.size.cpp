// The audio services' getters (lane 261222zq, src/audio/cTSAudioSoundInstanceServices.h).
#include "audio/cTSAudioSoundInstanceServices.h"

#include "audio/cTSAudioAmbienceSystem.h"
#include "audio/cTSAudioListener.h"
#include "audio/cTSAudioResourceManager.h"
#include "gz/cIGZFrameWork.h"

namespace {

constexpr uint32_t kEsperServiceId = 0x8d127822, kEsperStatisticsIid = 0x6d1922a7;

ScopedRef *Acquire(ScopedRef *holder, uint32_t serviceId, uint32_t iid)
{
    holder->mObject = nullptr;
    if (cIGZFrameWork *const framework = RZFramework()) framework->GetSystemService(serviceId, iid, &holder->mObject);
    return holder;
}

} // namespace

ScopedRef *__fastcall AcquireAudioListener(ScopedRef *holder)
{
    return Acquire(holder, cTSAudioListener::kServiceId, cITSAudioListener::kIid);
}

ScopedRef *__fastcall AcquireAudioAmbienceSystem(ScopedRef *holder)
{
    return Acquire(holder, cTSAudioAmbienceSystem::kServiceId, cTSAudioAmbienceSystem::kIid);
}

ScopedRef *__fastcall AcquireAudioResourceManager(ScopedRef *holder)
{
    return Acquire(holder, cTSAudioResourceManager::kServiceId, cTSAudioResourceManager::kIid);
}

ScopedRef *__fastcall AcquireEsperStatistics(ScopedRef *holder)
{
    return Acquire(holder, kEsperServiceId, kEsperStatisticsIid);
}

cITSAudioListener *__cdecl GetCachedAudioListener()
{
    cITSAudioListener *&cell = ts2_rva_10cc644;
    if (!cell) {
        ScopedRef held;
        AcquireAudioListener(&held);
        cell = static_cast<cITSAudioListener *>(held.mObject);
        held.ReleaseObject();
    }
    return cell;
}

cITSAudioAmbienceSystem *__cdecl GetCachedAudioAmbienceSystem()
{
    cITSAudioAmbienceSystem *&cell = ts2_rva_10cc650;
    if (!cell) {
        ScopedRef held;
        AcquireAudioAmbienceSystem(&held);
        cell = static_cast<cITSAudioAmbienceSystem *>(held.mObject);
        held.ReleaseObject();
    }
    return cell;
}

cITSAudioResourceManager *__cdecl GetCachedAudioResourceManager()
{
    cITSAudioResourceManager *&cell = ts2_rva_10cc654;
    if (!cell) {
        ScopedRef held;
        AcquireAudioResourceManager(&held);
        cell = static_cast<cITSAudioResourceManager *>(held.mObject);
        held.ReleaseObject();
    }
    return cell;
}
