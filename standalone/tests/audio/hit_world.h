#pragma once
// What a HIT track reaches, stood up without the game: the framework (with the real cHitMan and resource manager behind it)
// and a sound system that only keeps the list of update targets. Events a script causes are appended to World::log.
#include "harness.h"

#include "audio/cHitMan.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cGZSndSys.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIHit.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/ServiceGetters.h"

#include <cstdlib>
#include <string>

namespace golden::hit {

[[noreturn]] inline void Unexpected(const char *what)
{
    std::printf("[FAIL] golden_audio: a stand-in was asked for %s\n", what);
    std::exit(2);
}

inline std::string gLog;
inline void Log(const std::string &entry) { gLog += entry + ';'; }

inline std::string gReports;
inline void __cdecl RecordReport(cIHitTrackPlayer *, const char *text) { gReports += std::string(text) + ';'; }

class SoundSystem final : public cIGZSndSys {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    cIGZSnd3DListener *AsListener() override { Unexpected("AsListener"); }
    cIGZSnd3DListenerEx *AsListenerEx() override { Unexpected("AsListenerEx"); }
    bool SendEventText(uint32_t, const cIGZString *, uint32_t, uint32_t, uint32_t, uint32_t) override { Unexpected("event"); }
    bool SendEventObject(uint32_t, cIGZUnknown *, uint32_t, uint32_t, uint32_t, uint32_t) override { Unexpected("event"); }
    bool SendEvent(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override { Unexpected("event"); }
    bool DispatchEvent(cIGZUnknown *) override { Unexpected("event"); }
    bool PostEventText(uint32_t, const cIGZString *, uint32_t, uint32_t, uint32_t, uint32_t) override { Unexpected("event"); }
    bool PostEventObject(uint32_t, cIGZUnknown *, uint32_t, uint32_t, uint32_t, uint32_t) override { Unexpected("event"); }
    bool PostEvent(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override { Unexpected("event"); }
    bool QueueEvent(cIGZUnknown *) override { Unexpected("QueueEvent"); }
    bool CreateEvent(uint32_t, uint32_t, void **, uint32_t, uint32_t, uint32_t, uint32_t) override { Unexpected("event"); }
    bool CreateEmptyEvent(uint32_t, void **) override { Unexpected("CreateEmptyEvent"); }
    bool AddEventHandler(cIGZSndEventHandler *) override { Unexpected("AddEventHandler"); }
    bool RemoveEventHandler(cIGZSndEventHandler *) override { Unexpected("RemoveEventHandler"); }
    bool Update(uint32_t) override { Unexpected("Update"); }
    bool IsRunning() override { return true; }
    void SetName(const cIGZString &) override { Unexpected("SetName"); }
    cIGZString *GetName() override { Unexpected("GetName"); }
    bool IsEnabled() override { return true; }
    void SetEnabled(bool) override {}
    bool SetNamedValue(const cIGZString *, uint32_t) override { Unexpected("SetNamedValue"); }
    bool GetNamedValue(const cIGZString *, uint32_t *) override { Unexpected("GetNamedValue"); }
    uint32_t GetNamedValueCount() override { return 0; }
    bool GetNamedValueAt(uint32_t, uint32_t *) override { return false; }
    bool GetNameAfter(uint32_t, cIGZString *) override { return false; }
    int32_t GetLevel() override { return 0; }
    bool ApplyLevel(uint32_t) override { Unexpected("ApplyLevel"); }
    bool AddUpdateTarget(cIGZSndUpdateTarget *, uint32_t period) override
    {
        Log("listen " + std::to_string(period));
        return true;
    }
    bool RemoveUpdateTarget(cIGZSndUpdateTarget *) override
    {
        Log("unlisten");
        return true;
    }
    bool ForEachUpdateTarget(UpdateTargetFn, uint32_t, void *) override { return true; }
    bool EnableUpdates() override { return true; }
    bool DisableUpdates() override { return true; }
    bool AddRenderer(cIGZSndRenderer *) override { Unexpected("AddRenderer"); }
    bool RemoveRenderer(cIGZSndRenderer *) override { Unexpected("RemoveRenderer"); }
    bool HasRenderer(cIGZSndRenderer *) override { return false; }
    uint32_t GetRendererCount() override { return 0; }
    bool QuerySound(uint32_t, uint32_t, void **) override { return false; }
    bool HasSound(uint32_t) override { return false; }
    cRZCriticalSection *GetLock() override { Unexpected("GetLock"); }
    uint32_t GetTime() override { return 0; }
    cIGZUnknown *GetPropertyCache() override { return nullptr; }
    bool GetPropertyCacheRef(cIGZUnknown **) override { return false; }
    cIGZUnknown *GetInstanceCache() override { return nullptr; }
    bool GetInstanceCacheRef(cIGZUnknown **) override { return false; }
    bool HoldUntilDispatched(cIGZUnknown *) override { Unexpected("HoldUntilDispatched"); }
    void StopAllSounds() override {}
    void SetFreshnessSuspended(bool) override {}
    bool IsFreshnessSuspended() override { return false; }
    uint32_t GetTimerThreadId() override { return 0; }
    bool SetTimerPeriod(uint32_t) override { return false; }
    void SetRunning(bool) override {}
};

// The manager, but with draws that don't come from the clock, and the scripts' callbacks recorded.
class HitMan final : public cHitMan {
public:
    uint32_t Random(int32_t high, int32_t low) override
    {
        const uint32_t range = static_cast<uint32_t>(high) - static_cast<uint32_t>(low);
        const uint32_t drawn = range ? (mDraws * 7 + 3) % range : 0;
        ++mDraws;
        return static_cast<uint32_t>(low) + drawn;
    }
    uint32_t Callback(uint32_t a, uint32_t b) override
    {
        Log("callback " + std::to_string(static_cast<int32_t>(a)) + ' ' + std::to_string(static_cast<int32_t>(b)));
        return 0;
    }
    uint32_t mDraws = 0;
};

class Framework final : public cIGZFrameWork {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool AddSystemService(cIGZSystemService *) override { Unexpected("AddSystemService"); }
    bool RemoveSystemService(cIGZSystemService *) override { Unexpected("RemoveSystemService"); }
    bool GetSystemService(uint32_t serviceId, uint32_t iid, void **ppv) override
    {
        if (serviceId == kPersistResourceManagerService) return mResources.QueryInterface(iid, ppv);
        if (serviceId == cIHitMan::kServiceId) return mHitMan->QueryInterface(iid, ppv);
        if (iid != cIGZSndSys::kIid) return false; // the sound manager: these tracks make no sound
        *ppv = static_cast<cIGZSndSys *>(&mSound);
        return true;
    }
    bool EnumSystemServices(cIGZUnknownEnumerator *, uint32_t, uint32_t) override { Unexpected("EnumSystemServices"); }
    bool AddHook(cIGZFrameWorkHooks *) override { Unexpected("AddHook"); }
    bool RemoveHook(cIGZFrameWorkHooks *) override { Unexpected("RemoveHook"); }
    bool AddToTick(cIGZSystemService *) override { Unexpected("AddToTick"); }
    bool RemoveFromTick(cIGZSystemService *) override { Unexpected("RemoveFromTick"); }
    bool AddToOnIdle(cIGZSystemService *) override { Unexpected("AddToOnIdle"); }
    bool RemoveFromOnIdle(cIGZSystemService *) override { Unexpected("RemoveFromOnIdle"); }
    uint32_t GetOnIdleInterval() override { Unexpected("GetOnIdleInterval"); }
    void SetOnIdleInterval(int32_t) override { Unexpected("SetOnIdleInterval"); }
    void OnTick(uint32_t) override { Unexpected("OnTick"); }
    void OnIdle() override { Unexpected("OnIdle"); }
    uint8_t IsTickEnabled() override { Unexpected("IsTickEnabled"); }
    void ToggleTick(uint32_t) override { Unexpected("ToggleTick"); }
    void Quit(int32_t) override { Unexpected("Quit"); }
    void AbortiveQuit(int32_t) override { Unexpected("AbortiveQuit"); }
    cIGZCmdLine *CommandLine() override { Unexpected("CommandLine"); }
    uint8_t IsInstall() override { Unexpected("IsInstall"); }
    cIGZCOM *GetCOMObject() override { Unexpected("GetCOMObject"); }
    uint32_t GetState() override { Unexpected("GetState"); }
    void *GetDebugStream() override { Unexpected("GetDebugStream"); }
    void *DefaultDebugStream() override { Unexpected("DefaultDebugStream"); }
    void *DebugStream() override { Unexpected("DebugStream"); }
    void SetDebugStream(void *) override { Unexpected("SetDebugStream"); }
    bool SetDebugLevel(int32_t) override { Unexpected("SetDebugLevel"); }
    int32_t GetDebugLevel() override { Unexpected("GetDebugLevel"); }
    void *StdOut() override { Unexpected("StdOut"); }
    void *StdErr() override { Unexpected("StdErr"); }
    void *StdIn() override { Unexpected("StdIn"); }
    bool GetStream(uint32_t, uint32_t, void **) override { Unexpected("GetStream"); }
    bool SetStream(uint32_t, void *) override { Unexpected("SetStream"); }
    void SetApplication(cIGZApp *) override { Unexpected("SetApplication"); }
    cIGZApp *Application() override { Unexpected("Application"); }
    void ReportException(const char *) override { Unexpected("ReportException"); }
    void *ExceptionNotificationObj() override { Unexpected("ExceptionNotificationObj"); }

    cGZPersistResourceManager mResources;
    SoundSystem mSound;
    HitMan *mHitMan = nullptr;
};

// The one world, made on first use and never torn down.
inline HitMan &World()
{
    static Framework *framework;
    if (!framework) {
        framework = new Framework;
        framework->mResources.AddRef();
        framework->mHitMan = new HitMan;
        framework->mHitMan->AddRef();
        GlobalFrameworkFace() = static_cast<cIGZFrameWork *>(framework);
        framework->mHitMan->Init();
        // The manager's own handler fails the track; here reports are only recorded, so that a script may run on.
        framework->mHitMan->SetErrorFunction(RecordReport);
    }
    return *framework->mHitMan;
}

} // namespace golden::hit
