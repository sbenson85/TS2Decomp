// nTSSG::cTSSGSystem: the primary face's small slots and the reference counting (lane IR). See src/sg/cTSSGSystem.h.
// The behaviour slots (4-14) and the connection manager's getter are the template's (gz/cAbstractBehaviorTypeMT.h).
#include "sg/DetailObject.h"
#include "sg/cTSSGSystem.h"
#include "sg/cTSSGSystemHelpers.h"
#include "sg/cTSSGSystemRefs.h"

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cFileParser.h"
#include "ifaces/cITSPersistSystem.h"
#include "sg/SGLightingReceivers.h"
#include "sg/SceneStatisticsInterfaces.h"
#include "sg/cConfigParserState.h"
#include "sg/cIDisplayList.h"
#include "ifaces/cITSGameStateController.h"
#include "sg/cIAnimRequest.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cICustomAnimTimer2.h"
#include "sg/cShadowManager.h"
#include "sg/cLightSettings.h"
#include "sg/cILightingManager.h"
#include "sg/cSceneManager.h"
#include "sg/SGNodeInterfaces.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"

#include <cstring>

namespace {

using nTSSG::VirtualBase;

constexpr uint32_t kConnectionChangedEvent = 0x5b51e806;
constexpr uint32_t kDetailEvent = 0x2b5745f8;
constexpr uint32_t kShadowEvent = 0xca7ccbbc;
constexpr uint32_t kLotWorld = 0x0bea28c2;
constexpr int32_t kCounterFrozen = int32_t(0x80000100u);

// Slot 78's colour for an index past the eight (the image's 0xff796c, initialised .data only read: opaque white).
constexpr nTSSG::cITSSGSystem::Color4 kDefaultColor = {{1.0f, 1.0f, 1.0f, 1.0f}};

// The event data's kind (the dword at +4).
uint32_t KindOf(const void *data) { return static_cast<const uint32_t *>(data)[1]; }

} // namespace

namespace nTSSG {

bool cTSSGSystem::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    switch (riid) {
    case kIidTSSGSystem:
    case kIidTSSGSystem2:
    case kIidUnknown:
    case kIidBehavior:
        *out = static_cast<cITSSGSystem *>(this);
        AddRef();
        return true;
    case kIidBehaviorType:
        *out = static_cast<cITSSGSystem *>(this);
        return true;
    default:
        return false;
    }
}

uint32_t cTSSGSystem::AddRef() { return Behavior::AddRef(); }

uint32_t cTSSGSystem::Release() { return Behavior::Release(); }

void cTSSGSystem::OnEvent(uint32_t event, uint32_t, void *data, cIGZUnknown *)
{
    if (event == kConnectionChangedEvent) SyncActive();
    if (event == kDetailEvent) {
        if (KindOf(data) == 2) cTSSGSystem::RefreshDetailFloat(); // inline in the original (no slot call)
    } else if (event == kShadowEvent) {
        const uint32_t kind = KindOf(data);
        if (kind == 1) {
            if (mShadowManager.mObject) As<cIShadowManager>(mShadowManager.mObject)->ResetResources();
            As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>())->AgeCaches();
            mCaptureSuspended = 0;
        } else if (kind == 4) {
            mCaptureSuspended = 1;
            As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>())->AgeCaches();
        }
    }
}

void cTSSGSystem::SetUnidentifiedC0(void *object)
{
    void *old = mObjectModule.mObject;
    if (object == old) return;
    if (object) As<cIGZUnknown>(VirtualBase(object, 4, 1))->AddRef();
    mObjectModule.mObject = object;
    if (old) As<cIGZUnknown>(VirtualBase(old, 4, 1))->Release();
}

void cTSSGSystem::AdvanceCounters(int32_t delta)
{
    // Wrapping adds, as the original's (unsigned, so no signed overflow).
    if (mCounter194 != kCounterFrozen) mCounter194 = int32_t(uint32_t(mCounter194) + uint32_t(delta));
    if (mCounter198) mCounter198 = int32_t(uint32_t(mCounter198) + uint32_t(delta));
}

void cTSSGSystem::SetMinFrameTime(uint32_t value)
{
    mMinFrameTime = value;
    void *timer = GetAnimTimer();
    if (!timer) return;
    mCounter198 = value != 0 ? As<cICustomAnimTimer2>(timer)->GetTicks() : 0;
}

void cTSSGSystem::SetParserValue(uint32_t value)
{
    mWorldLoaded = 0;
    if (!mParserTarget || mParserTarget->GetLot() == int32_t(value)) return;
    mParserTarget->SetLot(int32_t(value));
    ReadLotTunables(As<nGZCommandParser::cIFileParser>(mCommandParser.mObject)->GetParser());
    auto *target = As<cILightingManager>(GetLightingManager())->LightSettings();
    auto *source = As<cISceneManager>(GetSceneManager())->GetScene();
    target->Apply(source);
}

bool cTSSGSystem::IsCinematicPlaying()
{
    if (!mViewService.mObject || !mCinematicController.mObject) return false;
    if (!As<cIAnimRequest>(mCinematicController.mObject)->GetChoreoRequest()) return false;
    return !As<cIAnimRequest>(mCinematicController.mObject)->GetChoreoRequest()->IsDone();
}

void *cTSSGSystem::GetRenderStrategy()
{
    return As<cITSConfigurationChangeTarget>(TSGlobals()->GetConfigurationChangeManager())->GetRenderStrategy();
}

bool cTSSGSystem::UnidentifiedConfigSlot25(uint32_t first, uint32_t second, uint32_t third)
{
    auto *manager = As<cITSConfigurationChangeManager>(TSGlobals()->GetConfigurationChangeManager());
    return manager->UnidentifiedConfigStub(first, second, third);
}

bool cTSSGSystem::BackgroundPrediction() { return mRenderOptions[7] && mRenderOptions[6]; }

float cTSSGSystem::GetLotTunable(int32_t which)
{
    if (which == 3) return mLotTunables[1];
    if (which == 4) return mLotTunables[2];
    return mLotTunables[0];
}

cTSSGSystem::Color4 cTSSGSystem::GetColor(uint32_t index)
{
    if (index >= 8) return kDefaultColor;
    Color4 color;
    std::memcpy(color.v, mColors[index], sizeof(color.v));
    return color;
}

bool cTSSGSystem::GetLotBounds(void *out)
{
    if (!mObjectFadeSet || As<ifaces::cITSGameStateController>(GetGameStateController())->GetModeId() != kLotWorld) return false;
    std::memcpy(out, &mObjectFade, sizeof(mObjectFade));
    return true;
}

void cTSSGSystem::FillTarget(void *target) { DumpAnimTrackRecordsToString(static_cast<cIGZString *>(target)); }

void cTSSGSystem::RefreshDetailFloat()
{
    if (!mLightsSetUp || !mWorldLoaded) return;
    As<nGZSceneGraph::cIDisplayList>(nGZSceneGraph::GetDetailObject())->BeginFrame(mAnimClock);
}

} // namespace nTSSG
