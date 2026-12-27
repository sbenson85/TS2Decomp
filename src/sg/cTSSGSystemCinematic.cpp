// nTSSG::cTSSGSystem: ending the cinematic (lane IR). See src/sg/cTSSGSystem.h.
#include "sg/cTSSGSystem.h"
#include "rz/ServiceGetters.h"
#include "sg/cTSSGSystemRefs.h"

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "audio/cTSAudioEvent.h"
#include "gz/cGZSndSys.h"
#include "ts/cTSConfigurationManager.h"
#include "ui/cTSMainToolbar.h"
#include "ifaces/cTSObject.h"
#include "ifaces/GscObjectTable.h"
#include "sg/cObject.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZStopwatch.h"
#include "sg/SGUtilities.h"
#include "sg/cIAnimRequest.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cICustomAnimTimer2.h"
#include "sg/cWallManager.h"

namespace {

using nTSSG::DropVirtual;


// The message the sound probe gets when a cinematic ends.
constexpr uint32_t kMessageClass = 0xcbc79579;
constexpr uint32_t kMessageIid = 0x0bc7957d;
constexpr uint32_t kMessageId = 0x8dcc55e7;
constexpr uint32_t kMessageKey = 0xadcc5609;
// Game text: the property the hiding value goes back to, and the three cinematic names.
constexpr char kObjectHiding[] = "ObjectHiding";
constexpr const char *kCinematicNames[] = {"Cinematic1", "Cinematic2", "Cinematic3"};
constexpr uint32_t kLayerSkipFlag = 0xf;

// The cached sound probe (0x9c5b7e), not replaced yet, and the per-object cleanup (0xaeb0e0, ours: render layer `name`
// removed from the nodes with flag 4).
void *SoundProbe() { return GetCachedSoundProbe(); }
void CleanUpActor(nTSSG::cIObject &actor)
{
    actor.ResetState(false);
    for (const char *name : kCinematicNames)
        nGZSceneGraph::SetLayersByFlag(&actor, 4, nullptr, name, kLayerSkipFlag);
}

// An interface reference released (slot 2) when it goes or is dropped.
struct Held {
    void *object = nullptr;
    Held() = default;
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
    ~Held() { Drop(); }
    void Drop()
    {
        if (void *old = object) {
            object = nullptr;
            As<cIGZUnknown>(old)->Release();
        }
    }
};

} // namespace

namespace nTSSG {

SGVirtualRef::~SGVirtualRef()
{
    ReleaseVirtual(mObject, 4);
}

void cTSSGSystem::EndCinematic(uint8_t abort)
{
    if (!mCinematic) return;
    if (mCinematicController.mObject) {
        if (!abort) {
            As<cICustomAnimTimer2>(mAnimTimer.mObject)->SetClamp(0);
            As<cICustomAnimTimer2>(mAnimTimer.mObject)->SetMaxDelta(mCinematicRestore);
        }
        auto *choreo = As<cIAnimRequest>(mCinematicController.mObject)->GetChoreoRequest();
        // An unfinished camera without abort: the controller stays, so the cinematic goes on.
        if (choreo && !choreo->IsDone() && !abort) return;
        auto *watch = &ts2_rva_10cc848;
        watch->Stop();
        watch->Elapsed();
        As<cICustomAnimTimer2>(mAnimTimer.mObject)->SetClamp(1);
        if (void *probe = SoundProbe()) {
            Held message;
            cIGZCOM *framework = GZCOM();
            framework->GetClassObject(kMessageClass, kMessageIid, &message.object);
            if (message.object) {
                As<cITSAudioEvent>(message.object)->SetEventId(kMessageId);
                As<cITSAudioEvent>(message.object)->SetUint32(kMessageKey, 0u);
                As<cIGZSndSys>(probe)->QueueEvent(As<cITSAudioEvent>(message.object));
            }
        }
        if (auto *settings = As<cITSMainToolbar>(GetCachedSingletonB())) {
            settings->SetLevel(mCinematicSaved[0]);
            settings->SetView(mCinematicSaved[1]);
            settings->SetPanelMode(mCinematicSaved[2], 1u);
        }
        if (mObjectHiding) {
            if (auto *properties = As<cITSConfigurationManager>(TSGlobals()->GetConfigurationManager()))
                properties->SetOptionValue(kObjectHiding, mObjectHidingValue);
        }
        if (mWallManager.mObject) {
            auto *walls = As<cIWallManager>(mWallManager.mObject);
            walls->SetUseCutawayPoints(false);
            walls->ClearCutawayPoints();
        }
        if (choreo && !choreo->IsDone()) {
            const int32_t ticks = As<cICustomAnimTimer2>(mAnimTimer.mObject)->GetTicks();
            choreo->SetState(ticks, nGZSceneDBAnim::cIChoreoRequest::kDone, false);
            choreo->Cancel();
        }
        As<cIAnimRequest>(mCinematicController.mObject)->SetChoreoRequest(nullptr);
        DropVirtual(mCinematicController.mObject, 4);
    }
    if (!abort && (mCinematicHeld || mCinematicController.mObject)) return;

    for (cTSSGCinematicActor *it = mCinematicActors.data(), *end = it + mCinematicActors.size(); it != end; ++it) {
        void *object = it->mObject.mObject;
        if (!object) continue;
        CleanUpActor(*As<cIObject>(object));
        if (it->mRestore && As<nTSSG::cIObject>(object)->GetOwner()) {
            auto *app = TSGlobals()->GetObjectTable();
            // The deferred deletion flag is pushed before the argument-free GetObjectId call.
            const uint16_t value = As<nTSSG::cIObject>(object)->GetOwner()->GetObjectId();
            app->DeleteObjectDeferred(value, 1);
        }
    }
    for (cTSSGCinematicActor *it = mCinematicExtras.data(), *end = it + mCinematicExtras.size(); it != end; ++it)
        CleanUpActor(*As<cIObject>(it->mObject.mObject));
    mCinematicActors.clear();
    mCinematicExtras.clear();
    mCinematicRefs.clear();
    mCinematicHeld = 0;
    DropVirtual(mCinematicSelection, 4);
    DropVirtual(mCinematic, 4);
}

} // namespace nTSSG
