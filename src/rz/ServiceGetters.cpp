#include "rz/ServiceGetters.h"

#include "rz/RZAutoRef.h"
#include "rz/cGZAllocatorService.h" // AllocatorServiceHolder
#include "ts/cTSCommonSystem.h" // cITSCommonSystem
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "sg/cSceneGraphSystem.h"

void ReleaseHeldObject(void *held)
{
    // The original releases its local holder with 0x1466e0.
    RZAutoRef holder{held};
    holder.ReleaseObject();
}

// The two caches (owned statics).
TS2_OWNED_STATIC(cITSCommonSystem *, 10faf64); // 0xb38f60's
TS2_OWNED_STATIC(cIGZUnknown *, 10faf84);      // 0xb39000's

namespace {
constexpr uint32_t kCommonSystemServiceId = 0x8af76dc8;
constexpr uint32_t kCheatSystemServiceId = 0x2a4915ea;
constexpr uint32_t kCheatSystemIid = 0x4a490e00;
constexpr uint32_t kSoundRendererServiceId = 0x23cecba0;
constexpr uint32_t kSoundRendererIid = 0x106077d2;
} // namespace

void *GetCachedPersistResourceManager()
{
    return CachedServiceGetter<ts2_rva_10cc2d8, kPersistResourceManagerService, kPersistResourceManagerIid>();
}

cITSCommonSystem *GetCachedCommonSystem()
{
    cITSCommonSystem *&cell = ts2_rva_10faf64;
    if (cell == nullptr) {
        ScopedRef held{nullptr};
        if (cIGZFrameWork *framework = RZFramework())
            framework->GetSystemService(kCommonSystemServiceId, cITSCommonSystem::kIid, &held.mObject);
        cell = static_cast<cITSCommonSystem *>(held.mObject);
        held.ReleaseObject();
    }
    return cell;
}

cIGZUnknown *GetCachedEffectsManager()
{
    cIGZUnknown *&cell = ts2_rva_10faf84;
    if (cell == nullptr)
        cell = GetCachedCommonSystem()->GetEffectsManager(); // ORIGINAL-BUG: no check that the common system exists
    return cell;
}

cIGZRealtimeDebugDisplay *GetCachedRealtimeDebugDisplay()
{
    if (!ts2_rva_10f51a0) {
        void *held;
        QueryServiceInto<kRealtimeDebugDisplayService, kRealtimeDebugDisplayIid>(&held);
        ts2_rva_10f51a0 = static_cast<cIGZRealtimeDebugDisplay *>(held);
        AllocatorServiceHolder{held}.Release();
    }
    return ts2_rva_10f51a0;
}

void *GetCachedCameraControllerManager()
{
    void *&cell = ts2_rva_10faf88;
    if (cell == nullptr)
        cell = GetCachedCommonSystem()->GetCameraControllerManager(); // ORIGINAL-BUG: 0xb38ef0 does not null-check GetCachedCommonSystem
    return cell;
}

void *GetCachedCheatSystem()
{
    void *&cell = ts2_rva_10faf68;
    if (cell == nullptr) {
        ScopedRef held{nullptr};
        if (cIGZFrameWork *framework = RZFramework())
            framework->GetSystemService(kCheatSystemServiceId, kCheatSystemIid, &held.mObject);
        cell = held.mObject;
        held.ReleaseObject();
    }
    return cell;
}

void *GetCachedMaterialManager()
{
    void *&cell = ts2_rva_10cc2cc;
    if (cell == nullptr) {
        auto *sg = static_cast<nGZSceneGraph::cISceneGraphSystem *>(GetCachedSceneGraphSystem());
        cell = sg->GetMaterialManager(); // ORIGINAL-BUG: 0x20de7c does not null-check GetCachedSceneGraphSystem
    }
    return cell;
}

ScopedRef *__fastcall GetSoundRendererService(ScopedRef *holder)
{
    holder->mObject = nullptr;
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(kSoundRendererServiceId, kSoundRendererIid, &holder->mObject);
    return holder;
}

void *GetCachedSoundProbe()
{
    void *&cell = ts2_rva_10f51b4;
    if (cell == nullptr) {
        ScopedRef held{nullptr};
        GetSoundRendererService(&held);
        cell = held.mObject;
        held.ReleaseObject();
    }
    return cell;
}

ScopedRef *__fastcall AcquireAudioMusicManager(ScopedRef *holder)
{
    holder->mObject = nullptr;
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(kAudioMusicManagerServiceId, kAudioMusicManagerIid, &holder->mObject);
    return holder;
}
