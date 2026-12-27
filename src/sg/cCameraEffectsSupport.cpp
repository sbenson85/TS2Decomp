#include "sg/cCameraEffectsSupport.h"

#include "app/AppServices2.h" // as2::AcquireTestingService
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cCanvasEvents.h" // cMouseEvent (the copy's size)
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZAny.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "gz/cInputDeviceMap.h" // nGZEvent::cIEventHeader
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "misc/UtilitiesC.h"     // MessageIdSet
#include "rz/MiscHelpersB.h"     // MessageIdSet
#include "rz/RZAutoRef.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"  // GetCachedMessageServer
#include "rz/ServiceGetters.h"   // GetCachedEffectsManager (0xb39000)
#include "rz/Singleton_20ddfb.h" // RZFramework, TSGlobals, ScopedRef
#include "rz/StaticGetters2.h"   // GetGameStateController, GetCachedSingletonB
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cTSCameraSmoothSims1Controller.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ui/cTSMainToolbar.h"

#include <cstdint>
#include <new>

namespace nTSSG {

namespace {

// Services (the framework's GetSystemService ids).
constexpr uint32_t kViewServiceId = 0xfb6372ee, kViewServiceIid = 0x5b637209;     // the view (its input events)
constexpr uint32_t kRenderServiceId = 0x85522803, kRenderServiceIid = 0xa55227bb; // the graphics (render scene)
constexpr uint32_t kSettingsId = 0x0ac1887e, kSettingsIid = 0x6bb22f38;           // the settings
constexpr uint32_t kCommonId = 0x8af76dc8, kCommonIid = 0x4af76d8c;               // cTSCommonSystem
// Interfaces asked of the messages and objects.
constexpr uint32_t kLotViewMessageIid = 0x65297976; // the lot view message's standard face
constexpr uint32_t kLotIid = 0x4c7af090;            // the lot's effect face (slots 17, 19)
constexpr uint32_t kLevelIid = 0x9b25d761;          // the lot's level (slot 36)
constexpr uint32_t kCameraIid = 0xeaf75329;         // the camera (slot 21: its position)
// The camera options (GetCachedSingletonB) and the singleton's objects.
constexpr uint32_t kSpecialEventOption = 0x2d; // the singleton's slot 3 object's slot 16 option
constexpr uint32_t kLotViewOption = 2;
constexpr uint32_t kMouseMoved = 0xd;          // cMouseEvent::mKind of a move
// Internal engine keys and effect names.
constexpr const char *kDriftSettingName = "CameraDriftCamEnabled";
constexpr const char *kSpecialEventSettingName = "CameraSpecialEventEnabled";
constexpr const char *kFlythroughSettingName = "CameraNeighborhoodFlythroughEnabled";
constexpr const char *kDriftEffectName = "nhoodcam";
constexpr const char *kFlythroughSuffix = "_flythroughfx";
constexpr const char *kSpace = " ";
constexpr const char *kUnderscore = "_";

// A system service from the framework, counted (left null when there is no framework or no such service).
template <class Ref> Ref Service(uint32_t id, uint32_t iid)
{
    Ref ref{nullptr};
    if (cIGZFrameWork *const framework = RZFramework()) framework->GetSystemService(id, iid, &ref.mObject);
    return ref;
}
ScopedRef Settings() { return Service<ScopedRef>(kSettingsId, kSettingsIid); }
// 0x1cbb62's work (its 37 bytes are not replaced; written out here, as Settings is).
ScopedRef CommonSystem() { return Service<ScopedRef>(kCommonId, kCommonIid); }

// The setting `name` read into `value` (its value left alone when the set has none).
void GetSetting(cIGZPropertyManagerString *settings, const char *name, gz::AnyBoolean *value)
{
    GZServiceString key(name);
    settings->GetPropertySet()->GetPropertyValue(&key, value);
}
void SetSetting(cIGZPropertyManagerString *settings, const char *name, gz::AnyBoolean *value)
{
    GZServiceString key(name);
    settings->GetPropertySet()->SetProperty(&key, value);
}
bool HasSetting(cIGZPropertyManagerString *settings, const char *name)
{
    GZServiceString key(name);
    return settings->GetPropertySet()->HasProperty(&key);
}

// CameraSpecialEventEnabled written back with its own value (false when the set has none): every caller of the setting
// hears it again (Init, and the 0xb3 message).
void RefreshSpecialEventSetting(cIGZPropertyManagerString *settings)
{
    gz::AnyBoolean value(false);
    GetSetting(settings, kSpecialEventSettingName, &value);
    SetSetting(settings, kSpecialEventSettingName, &value);
}

// A new counted standard message (null when the allocation fails).
cIGZMessage2Standard *NewMessage()
{
    auto *const message = reinterpret_cast<cIGZMessage2Standard *>(new cRZMessage2Standard);
    if (message) message->AddRef();
    return message;
}

// Posts kFlythroughDoneMessage with `data` (0x362090 and 0x361180 each build it inline).
void PostFlythroughDone(uint32_t data)
{
    cIGZMessage2Standard *const message = NewMessage();
    // ORIGINAL-BUG: a failed allocation is used anyway.
    cIGZMessage2Standard *volatile posted = message;
    posted->SetType(cCameraEffectsSupport::kFlythroughDoneMessage);
    posted->SetData1(data);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message, false);
    if (message) message->Release();
}

// A cRZString local, constructed empty and destroyed at scope end.
struct Text {
    cRZString s;
    Text() { s.Construct(); }
    Text(const Text &) = delete;
    Text &operator=(const Text &) = delete;
    ~Text() noexcept { s.Destruct(); }
};

} // namespace

// ---- life ---------------------------------------------------------------------------------------------------------

cCameraEffectsSupport::cCameraEffectsSupport()
{
    for (uint32_t id : {kResumeMessage, kPauseMessage, kResetSpecialEventMessage, kNeighborhoodOpenedMessage,
                        kNeighborhoodResumedMessage, kLotViewMessage, kStopFlythroughMessage})
        mMessageIds.insert(id);
}

cCameraEffectsSupport::~cCameraEffectsSupport() = default;

cIGZMessageTarget2 *__cdecl cCameraEffectsSupportAdapters::Create()
{
    auto *const object = new (std::nothrow) cCameraEffectsSupport;
    return object ? object->MessageTarget() : nullptr;
}

// ---- cIGZUnknown --------------------------------------------------------------------------------------------------

bool cCameraEffectsSupport::QueryInterface(uint32_t riid, void **out)
{
    cICameraEffectsSupport *const self = this;
    if (riid == cICameraEffectsSupport::kIid) {
        *out = self;
        AddRef();
        return true;
    }
    // The behaviour's answers (0x148310).
    if (!out) return false;
    switch (riid) {
    case 1:
    case kIidBehavior2:
        *out = self;
        AddRef();
        return true;
    case kIidBehaviorType:
        *out = self;
        return true;
    }
    return false;
}

uint32_t cCameraEffectsSupport::AddRef() { return Behavior::AddRef(); }
uint32_t cCameraEffectsSupport::Release() { return Behavior::Release(); }

// ---- the behaviour ------------------------------------------------------------------------------------------------

void cCameraEffectsSupport::OnEvent(uint32_t type, uint32_t arg1, void *data, cIGZUnknown *arg3)
{
    Behavior::OnEvent(type, arg1, data, arg3);
    if (type == kRenderSceneEvent) {
        // A frame drawn (the event's code 1).
        if (static_cast<const uint32_t *>(data)[1] != 1) return;
        ++mFrames;
        ++mIdleFrames;
        if (mFlythrough.p && mFlythrough.p->Slot5()) mIdleFrames = 0; // the flythrough still running
        if (mSuppressDrift) mIdleFrames = 0;
        if (mIdleFrames > kIdleFrames && !mDrift.p) StartDriftCam();
        return;
    }
    if (type == kKeyEvent) StopFlythrough();
    else if (type != kMouseEvent) return;
    // Input: anything but a mouse move stops the flythrough; the drift camera stops; the idle count starts again.
    alignas(4) uint8_t copy[sizeof(nGZGraphic4::cMouseEvent)];
    static_cast<nGZEvent::cIEventHeader *>(data)->CloneInto(copy);
    if (reinterpret_cast<const uint32_t *>(copy)[1] != kMouseMoved) StopFlythrough();
    if (mDrift.p && mDrift.p->Slot5()) StopDriftCam();
    mIdleFrames = 0;
}

// ---- cIGZMessageTarget2 -------------------------------------------------------------------------------------------

bool cCameraEffectsSupport::DoMessage(void *data)
{
    auto *const message = static_cast<cIGZMessage2Standard *>(data);
    if (message) message->AddRef();
    // ORIGINAL-BUG: a null message is used.
    switch (message->GetType()) {
    case kDriftSettingMessage:
        if (message->HasData2())
            if (const uint8_t *const value = static_cast<const uint8_t *>(message->GetVoid2())) mDriftEnabled = value[4];
        break;
    case kResumeMessage: mPaused = 0; break;
    case kPauseMessage: mPaused = 1; break;
    case kResetSpecialEventMessage: {
        ScopedRef settings;
        as2::AcquireTestingService(settings);
        if (settings.mObject) RefreshSpecialEventSetting(static_cast<cIGZPropertyManagerString *>(settings.mObject));
        settings.ReleaseObject();
        break;
    }
    case kNeighborhoodResumedMessage:
    case kNeighborhoodOpenedMessage: OnNeighborhood(message); break;
    case kLotViewMessage: OnLotViewChange(message); break;
    case kFlythroughSettingMessage:
        if (message->HasData2())
            if (const uint8_t *const value = static_cast<const uint8_t *>(message->GetVoid2()))
                if (value[4] == 0) StopFlythrough();
        break;
    case kSpecialEventSettingMessage:
        if (message->HasData2()) {
            if (const uint8_t *const value = static_cast<const uint8_t *>(message->GetVoid2())) {
                const uint8_t enabled = value[4];
                if (cITSGlobals *const singleton = TSGlobals()) {
                    if (singleton->GetSimulator() != nullptr)
                        static_cast<ifaces::cTSSimulator *>(singleton->GetSimulator())
                            ->SetGlobal(kSpecialEventOption, enabled != 0);
                }
            }
        }
        break;
    case kStopFlythroughMessage: StopFlythrough(); break;
    }
    // ORIGINAL-BUG: released without a null check (the type was already read through it).
    message->Release();
    return true;
}

// ---- cICameraEffectsSupport ---------------------------------------------------------------------------------------

bool cCameraEffectsSupport::Init()
{
    mMessageIds.AddNotifications(MessageTarget(), nullptr);
    cIGZUnknown *const self = static_cast<cICameraEffectsSupport *>(this);
    RZAutoRef view = Service<RZAutoRef>(kViewServiceId, kViewServiceIid);
    if (auto *const behavior = static_cast<nGZEvent::cIAbstractBehavior *>(view.mObject)) {
        behavior->Connect(kMouseEvent, self, kMouseEvent);
        behavior->Connect(kKeyEvent, self, kKeyEvent);
    }
    RZAutoRef render = Service<RZAutoRef>(kRenderServiceId, kRenderServiceIid);
    if (auto *const behavior = static_cast<nGZEvent::cIAbstractBehavior *>(render.mObject))
        behavior->Connect(kRenderSceneEvent, self, kRenderSceneEvent);
    ScopedRef settingsRef = Settings();
    if (auto *const settings = static_cast<cIGZPropertyManagerString *>(settingsRef.mObject)) {
        const char *const names[3] = {kDriftSettingName, kSpecialEventSettingName, kFlythroughSettingName};
        const uint32_t messages[3] = {kDriftSettingMessage, kSpecialEventSettingMessage, kFlythroughSettingMessage};
        for (int i = 0; i < 3; ++i) {
            GZServiceString key(names[i]);
            settings->AddNotification(MessageTarget(), messages[i], &key, nullptr);
        }
        RefreshSpecialEventSetting(settings);
        if (!HasSetting(settings, kFlythroughSettingName)) {
            gz::AnyBoolean on(true);
            SetSetting(settings, kFlythroughSettingName, &on);
        }
    }
    settingsRef.ReleaseObject();
    render.ReleaseObject();
    view.ReleaseObject();
    return true;
}

bool cCameraEffectsSupport::Shutdown()
{
    ScopedRef settings = Settings();
    // ORIGINAL-BUG: the settings service is used without a null check.
    static_cast<cIGZPropertyManagerString *>(settings.mObject)->RemoveAllNotifications(MessageTarget());
    mMessageIds.RemoveNotifications(MessageTarget(), nullptr);
    cIGZUnknown *const self = static_cast<cICameraEffectsSupport *>(this);
    RZAutoRef view = Service<RZAutoRef>(kViewServiceId, kViewServiceIid);
    if (auto *const behavior = static_cast<nGZEvent::cIAbstractBehavior *>(view.mObject)) {
        behavior->Disconnect(kMouseEvent, self, kMouseEvent);
        behavior->Disconnect(kKeyEvent, self, kKeyEvent);
    }
    RZAutoRef render = Service<RZAutoRef>(kRenderServiceId, kRenderServiceIid);
    if (auto *const behavior = static_cast<nGZEvent::cIAbstractBehavior *>(render.mObject))
        behavior->Disconnect(kRenderSceneEvent, self, kRenderSceneEvent);
    StopFlythrough();
    StopDriftCam();
    render.ReleaseObject();
    view.ReleaseObject();
    settings.ReleaseObject();
    return true;
}

void cCameraEffectsSupport::SetSuppressDrift(bool suppress) { mSuppressDrift = suppress; }

bool cCameraEffectsSupport::IsLotView() { return mLotView != 0; }

// ---- the effects --------------------------------------------------------------------------------------------------

void cCameraEffectsSupport::StopFlythrough()
{
    if (mFlythrough.p) {
        mFlythrough.p->Slot4(1);
        PostFlythroughDone(1);
    }
    mFlythrough.Reset();
}

void cCameraEffectsSupport::StopDriftCam()
{
    if (mDrift.p) mDrift.p->Slot4(1);
    mDrift.Reset();
}

// The drift camera: in the neighbourhood view, while the setting allows it and it has not failed ten times, "nhoodcam"
// placed at the camera's position.
void cCameraEffectsSupport::StartDriftCam()
{
    if (!mDriftEnabled) return;
    if (As<ifaces::cITSGameStateController>(GetGameStateController())->GetModeId() != kDriftViewKind ||
        ts2_rva_10d9c6c >= kDriftTries)
        return;
    ScopedRef common = CommonSystem();
    // ORIGINAL-BUG: the common system is used without a null check.
    auto *const effects = static_cast<cITSEffectsManager *>(static_cast<cITSCommonSystem *>(common.mObject)->GetEffectsManager());
    mDrift.Reset();
    const bool created = effects->CreateVisualEffect(kDriftEffectName, mDrift.Out());
    common.ReleaseObject();
    if (!created) {
        ++ts2_rva_10d9c6c;
        return;
    }
    ScopedRef common2 = CommonSystem();
    // ORIGINAL-BUG: the common system is used without a null check.
    auto *const cameras =
        static_cast<cITSCameraControllerManager *>(static_cast<cITSCommonSystem *>(common2.mObject)->GetCameraControllerManager());
    common2.ReleaseObject();
    if (!cameras) return;
    cITSCameraGenericController *const camera = cameras->GetActiveController();
    if (!camera) return;
    struct PositionedCameraRef {
        void *mObject = nullptr;
        ~PositionedCameraRef()
        {
            if (mObject)
                static_cast<nGZEvent::cIAbstractBehavior *>(
                    static_cast<cITSCameraSmoothSims1Controller *>(mObject))
                    ->Release();
        }
    } positioned;
    if (static_cast<nGZEvent::cIAbstractBehavior *>(camera)->QueryInterface(kCameraIid, &positioned.mObject)) {
        fx::EffectsTransform transform;
        transform.Reset();
        const nGZCompGeom::Vec3 target =
            static_cast<cITSCameraSmoothSims1Controller *>(positioned.mObject)->GetTargetPoint();
        transform.translation = {target.x, target.y, target.z};
        transform.flags |= fx::EffectsTransform::kTranslated;
        ++transform.Version();
        mDrift.p->UpdateInside(&transform);
        mDrift.p->Slot3(0);
    }
}

// The lot view's message: entering it saves the camera options and moves them to the lot's level; leaving puts them back.
void cCameraEffectsSupport::OnLotViewChange(cIGZMessage2Standard *message)
{
    cIGZMessage2Standard *lotView = nullptr;
    message->QueryInterface(kLotViewMessageIid, reinterpret_cast<void **>(&lotView));
    auto *const options = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    // ORIGINAL-BUG: the message is used without checking that it answered the interface.
    if (lotView->GetData2() == 0) {
        mLotView = 0;
        if (options) {
            options->SetLevel(mSavedOption26);
            options->SetView(mSavedOption28);
            options->SetGameSpeed(static_cast<int32_t>(mSavedViewOption), false, false);
        }
    } else {
        mLotView = 1;
        mSavedViewOption = static_cast<uint32_t>(
            static_cast<ifaces::cTSSimulator *>(TSGlobals()->GetSimulator())->GetGameSpeed());
        if (options) options->SetGameSpeed(static_cast<int32_t>(kLotViewOption), false, false);
        cIGZUnknown *const object = lotView->GetIGZUnknown();
        if (object) object->AddRef();
        cITSVisualEffectFull *lot = nullptr;
        // ORIGINAL-BUG: the message's object and its lot face are used without null checks.
        object->QueryInterface(kLotIid, reinterpret_cast<void **>(&lot));
        cIGZUnknown *current = object;
        cIGZUnknown *const resource = lot->Resource(3);
        if (resource != object) {
            if (resource) resource->AddRef();
            if (object) object->Release();
            current = resource;
        }
        if (current) {
            cIGZUnknown *level = nullptr;
            current->QueryInterface(kLevelIid, reinterpret_cast<void **>(&level));
            if (level) {
                const int16_t value = As<ifaces::cTSObject>(level)->GetCategory();
                mLevel = value;
                if (value != 0) mLevel = value - 1;
                if (options) {
                    mSavedOption26 = static_cast<uint32_t>(options->Level());
                    options->SetLevel(static_cast<uint32_t>(mLevel));
                    mSavedOption28 = static_cast<uint32_t>(options->View());
                    if (mSavedOption28 != 0) options->SetView(1u);
                    fx::EffectsTransform transform;
                    transform.Reset();
                    lot->GetBlockB(&transform);
                }
                level->Release();
            }
        }
        if (lot) lot->Release();
        if (current) current->Release();
    }
    if (lotView) lotView->Release();
}

// A neighbourhood opened (or resumed): the drift camera stops; on opening, the flythrough starts when the setting allows
// it and the support is not paused, and a "flythrough done" message is posted when none runs.
void cCameraEffectsSupport::OnNeighborhood(cIGZMessage2Standard *message)
{
    StopDriftCam();
    const uint32_t type = message->GetType();
    if (type == kNeighborhoodResumedMessage) {
        if (mFlythrough.p) mFlythrough.p->SetSuspended(false);
        return;
    }
    if (type != kNeighborhoodOpenedMessage) return;
    if (!mPaused) {
        ScopedRef settingsRef = Settings();
        if (auto *const settings = static_cast<cIGZPropertyManagerString *>(settingsRef.mObject)) {
            gz::AnyBoolean enabled(true);
            GetSetting(settings, kFlythroughSettingName, &enabled);
            if (enabled.mValue) StartFlythrough();
        } else {
            StartFlythrough();
        }
        settingsRef.ReleaseObject();
    }
    if (!mFlythrough.p) {
        PostFlythroughDone(0);
        return;
    }
    ScopedRef common = CommonSystem();
    // ORIGINAL-BUG: the common system and its effects manager are used without null checks.
    static_cast<cITSEffectsManager *>(static_cast<cITSCommonSystem *>(common.mObject)->GetEffectsManager())->UpdateMs(1, 1);
    common.ReleaseObject();
    if (mFlythrough.p) mFlythrough.p->SetSuspended(true);
}

// The neighbourhood's flythrough: the effect "<neighbourhood name>_flythroughfx" (spaces made underscores), placed at the
// neighbourhood's centre, when the effects have one.
void cCameraEffectsSupport::StartFlythrough()
{
    Text name;
    auto *const view = As<ifaces::cITSGameStateController>(GetGameStateController());
    void *text;
    if (view->GetModeId() == kDriftViewKind)
        text = As<cITSNeighborhoodInfo>(view->GetNeighborhoodInfo())->GetName();
    else
        text = As<cITSLotInfo>(view->GetNeighborhoodSubInfo())->GetBaseName();
    name.s = *static_cast<const cIGZString *>(text);
    if (name.s.mString.empty()) return;
    name.s.mString.append(kFlythroughSuffix, 0xd);
    for (int32_t at; (at = name.s.Find(kSpace, 0, true)) != -1;)
        name.s.Replace(static_cast<uint32_t>(at), kUnderscore, 1);
    cIGZMessage2Standard *const message = NewMessage();
    // ORIGINAL-BUG: a failed allocation is used anyway.
    cIGZMessage2Standard *volatile sent = message;
    sent->SetType(kFlythroughStartingMessage);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message);
    auto *const effects = static_cast<cITSEffectsManager *>(GetCachedEffectsManager());
    if (effects->HasEffect(name.s.ToChar())) {
        mFlythrough.Reset();
        if (effects->CreateVisualEffect(name.s.ToChar(), mFlythrough.Out())) {
            mFlythrough.p->SetParameters(kStopFlythroughMessage, 0);
            fx::EffectsTransform transform;
            transform.Reset();
            NeighborhoodCenter(&transform);
            mFlythrough.p->UpdateFrom(&transform);
            mFlythrough.p->Slot3(0);
        }
    }
    if (message) message->Release();
}

// The neighbourhood's centre: half its width and depth (tiles times the tile size, each truncated to a whole number), at
// the terrain's height there or the water level, whichever is higher.
void cCameraEffectsSupport::NeighborhoodCenter(fx::EffectsTransform *transform)
{
    cITSNeighborhood *const terrain = TSGlobals()->GetNeighborhood();
    const float tilesX = static_cast<float>(As<ifaces::cITSNeighborhood>(terrain)->GetTerrainWidth());
    const float width = static_cast<float>(static_cast<uint32_t>(static_cast<int64_t>(tilesX * As<ifaces::cITSNeighborhood>(terrain)->GetTerrainCellSize())));
    const float tilesY = static_cast<float>(As<ifaces::cITSNeighborhood>(terrain)->GetTerrainHeight());
    const float depth = static_cast<float>(static_cast<uint32_t>(static_cast<int64_t>(tilesY * As<ifaces::cITSNeighborhood>(terrain)->GetTerrainCellSize())));
    const float x = width * 0.5f;
    const float y = depth * 0.5f;
    const float height = TSGlobals()->GetNeighborhoodTerrain()->GetInterpolatedHeight(x, y);
    const float water = TSGlobals()->GetNeighborhoodTerrain()->GetWaterLevel();
    transform->flags |= fx::EffectsTransform::kTranslated;
    ++transform->Version();
    transform->translation = {x, y, height > water ? height : water};
}

} // namespace nTSSG
