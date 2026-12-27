// cTSCameraSmoothSims1Controller as a whole class (lane 261123q). Layout, faces and hook decisions:
// src/sg/cTSCameraSmoothSims1Controller.h.
#include "sg/cTSCameraSmoothSims1Controller.h"

#include "game/original.h"
#include "gz/cGZClipboardManagerClipboard.h" // GetMessageServer
#include "gz/cEventFaces.h" // rzface::cNullEvent, rzface::cScalarEvent
#include "gz/cFloatEvents.h"
#include "gz/cVectorEvent.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer.h"
#include "gz/cInputDeviceMap.h" // cIInputDeviceMap, cMotionKey
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/cIGZFrameWork.h"
#include "rz/MiscHelpersB.h" // MessageIdSet
#include "rz/Singleton_20ddfb.h" // RZFramework, ScopedRef
#include "rz/StaticGetters.h"    // GZCOM
#include "compgeom/ConvexMath.h" // AddS, MulS, SubS
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h" // MakeSphereMesh, FindNodeByName, IsAncestorOf
#include "sg/cITSCameraControllerManager.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cViewerRefNodeImpl.h" // cViewerRefEntry (the field of view)
#include "ts/cTSCommonSystem.h"
#include "ts/cTSEffectsManager.h"

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>

// 0xb45b70's hook target: our constructor's code (see the generic controller's note on /alternatename).
#pragma comment(linker, "/alternatename:_L261123q_cTSCameraSmoothSims1Controller_Constructor=??0cTSCameraSmoothSims1Controller@@QAE@XZ")

using Sims1 = cTSCameraSmoothSims1Controller;
static_assert(sizeof(Sims1) == Sims1::kSize, "cTSCameraSmoothSims1Controller size (the deleting destructor frees 0x47c)");
static_assert(offsetof(Sims1, mZoomRamp) == 0x5c, "mZoomRamp");
static_assert(offsetof(Sims1, mZoomLevel) == 0x68, "mZoomLevel");
static_assert(offsetof(Sims1, mZoomLevels) == 0x70, "mZoomLevels");
static_assert(offsetof(Sims1, mZoomPitchesB) == 0xa0, "mZoomPitchesB");
static_assert(offsetof(Sims1, mPitchSlope) == 0xac, "mPitchSlope");
static_assert(offsetof(Sims1, mMove) == 0xb4, "mMove");
static_assert(offsetof(Sims1, mZoom) == 0xd0, "mZoom");
static_assert(offsetof(Sims1, mNearClip) == 0xec, "mNearClip");
static_assert(offsetof(Sims1, mFarClip) == 0x108, "mFarClip");
static_assert(offsetof(Sims1, mFieldOfView) == 0x124, "mFieldOfView");
static_assert(offsetof(Sims1, mPitchBlend) == 0x140, "mPitchBlend");
static_assert(offsetof(Sims1, mPoint) == 0x15c, "mPoint");
static_assert(offsetof(Sims1, mMarker) == 0x188, "mMarker");
static_assert(offsetof(Sims1, mZoomLevels2) == 0x18c, "mZoomLevels2");
static_assert(offsetof(Sims1, mHeadings) == 0x198, "mHeadings");
static_assert(offsetof(Sims1, mHeadingIndex) == 0x1a4, "mHeadingIndex");
static_assert(offsetof(Sims1, mVelocityX) == 0x1a8, "mVelocityX");
static_assert(offsetof(Sims1, mSmoothing) == 0x1b4, "mSmoothing");
static_assert(offsetof(Sims1, mFollowObject) == 0x1bc, "mFollowObject");
static_assert(offsetof(Sims1, mFollowResolved) == 0x1c0, "mFollowResolved");
static_assert(offsetof(Sims1, mFollowPart) == 0x1c4, "mFollowPart");
static_assert(offsetof(Sims1, mFollowId) == 0x1dc, "mFollowId");
static_assert(offsetof(Sims1, mFollowOffset) == 0x1e0, "mFollowOffset");
static_assert(offsetof(Sims1, mOrientationTurn) == 0x1ec, "mOrientationTurn");
static_assert(offsetof(Sims1, mZoomLevelValid) == 0x200, "mZoomLevelValid");
static_assert(offsetof(Sims1, mFollowEnabled) == 0x202, "mFollowEnabled");
static_assert(offsetof(Sims1, mInterpolationEnabled) == 0x205, "mInterpolationEnabled");
static_assert(offsetof(Sims1, mMessageFlag) == 0x206, "mMessageFlag");
static_assert(offsetof(Sims1, mKeyTurn) == 0x20c, "mKeyTurn");
static_assert(offsetof(Sims1, mKeyZoom) == 0x228, "mKeyZoom");
static_assert(offsetof(Sims1, mKeyPan) == 0x244, "mKeyPan");
static_assert(offsetof(Sims1, mBookmarks) == 0x280, "mBookmarks");
static_assert(offsetof(Sims1, mEffectsManager) == 0x440, "mEffectsManager");
static_assert(offsetof(Sims1, mDeadZone) == 0x444, "mDeadZone");
static_assert(offsetof(Sims1, mZoomMouseY) == 0x208, "mZoomMouseY");
static_assert(offsetof(Sims1, mKeyRotationSpeed) == 0x270, "mKeyRotationSpeed");
static_assert(sizeof(cTSCameraFloatVector) == 0xc, "the float list: first, last, end");
static_assert(sizeof(std::string) == 0x18, "the follow part name");

namespace {


// The registry (the original's is the game global 0x10fb3ac, with the holder's flag 0x10fb3c8 and its leaked 0x1d-byte
// holder object beside it).
bool gHolderRan = false;
std::optional<nGZEvent::cEventAttributeMap> gSims1Registry;

// The fifteen records the holder 0xb455d0 stores, in its order.
const nGZEvent::cEventAttribute *const kSims1Events[] = {
    &s1camevents::kAxis1,
    &s1camevents::kAxis2,
    &s1camevents::kAxis7,
    &s1camevents::kStartTransMovement,
    &s1camevents::kContinueTransMovement,
    &s1camevents::kStartZoomMovement,
    &s1camevents::kContinueZoomMovement,
    &s1camevents::kStartRotMovement,
    &s1camevents::kContinueRotMovement,
    &s1camevents::kEndRotMovement,
    &s1camevents::kZoomInMax,
    &s1camevents::kZoomOutMax,
    &s1camevents::kSavePosition,
    &s1camevents::kRestorePosition,
    &s1camevents::kRestorePositionWithoutInterpolation,
};

} // namespace

// ---- the registry ----

// 0xb49e80: the holder 0xb455d0 first (its flag set before it runs, so its own calls here skip it: the generic
// controller's events 0xb45960, then each Sims 1 event through this function), the map a copy of the generic registry as
// it then stands, then a non-zero `id` stores `*attribute`.
nGZEvent::cEventAttributeMap *__cdecl cTSCameraSmoothSims1ControllerRegistry::RegistryFor(
    uint32_t id, const nGZEvent::cEventAttribute *attribute)
{
    if (!gHolderRan) {
        gHolderRan = true;
        cTSCameraGenericControllerAdapters::RegisterEvents(nullptr, nullptr);
        for (const nGZEvent::cEventAttribute *record : kSims1Events) RegistryFor(record->mId, record);
    }
    if (!gSims1Registry) gSims1Registry.emplace(*cTSCameraGenericControllerBehaviorTraits::Registry());
    if (id != 0) (*gSims1Registry)[id] = *attribute;
    return &*gSims1Registry;
}

nGZEvent::cEventAttributeMap *cTSCameraSmoothSims1ControllerRegistry::Registry()
{
    const nGZEvent::cEventAttribute defaults = nGZEvent::behavior_mt::DefaultAttribute();
    return RegistryFor(0, &defaults);
}

void cTSCameraSmoothSims1ControllerRegistry::ResetRegistryForTest()
{
    gHolderRan = false;
    gSims1Registry.reset();
    cTSCameraGenericControllerBehaviorTraits::ResetRegistryForTest();
}

// ---- construction ----

// 0xb45b70: the virtual bases when most-derived, the generic controller, the seven vtables and four vtordisps (the
// compiler's), then the members: empty lists, smoothed values at ten steps and zero, no references, an empty part name,
// the identity orientation, interpolation on. The rest stays as the allocation left it.
cTSCameraSmoothSims1Controller::cTSCameraSmoothSims1Controller()
    : mOrientationTurn{0.0f, 0.0f, 0.0f, 1.0f}, mInterpolationEnabled(true)
{
}

// 0xb46210: the members in reverse (the references released, the part name and the lists freed), then the generic
// controller (0xb46130) and, in the deleting destructor 0x35a340, the template's part (0xb460e0).
cTSCameraSmoothSims1Controller::~cTSCameraSmoothSims1Controller() = default;

// 0xb48000: a new object (the library's operator new; null when it fails), answered as the behaviour face.
nGZEvent::cIAbstractBehavior *__cdecl cTSCameraSmoothSims1Controller::Create()
{
    cTSCameraSmoothSims1Controller *const object = new (std::nothrow) cTSCameraSmoothSims1Controller;
    if (!object) return nullptr;
    return static_cast<nGZEvent::cIAbstractBehavior *>(static_cast<cITSCameraGenericController *>(object));
}

uint32_t __cdecl cTSCameraSmoothSims1Controller::ClassId() { return kClassId; }

// ---- own slots ----

// 0xb4aeb0 (ret 4): the point's target (and its current value, the first time).
void cTSCameraSmoothSims1Controller::SetTargetPoint(const nGZCompGeom::Vec3 *point) { mPoint.SetTarget(*point); }

// (own slots 4, 6 and 7: src/sg/cTSCameraSmoothSims1Motion.cpp)

// 0xb4bc60: every smoothed value's current value set to its target (the started flags untouched).
void cTSCameraSmoothSims1Controller::SnapToTargets()
{
    mMove.mCurrent = mMove.mTarget;
    mZoom.mCurrent = mZoom.mTarget;
    mNearClip.mCurrent = mNearClip.mTarget;
    mFarClip.mCurrent = mFarClip.mTarget;
    mFieldOfView.mCurrent = mFieldOfView.mTarget;
    mPitchBlend.mCurrent = mPitchBlend.mTarget;
    mPoint.mCurrent = mPoint.mTarget;
}

// 0xb4d1c0 (ret 0x10): the zoom levels (descending) around `zoom`: the first level at or below it is the upper index, the
// one before it the lower (both 0 when it is the first), and how far `zoom` lies from the lower level toward the upper,
// clamped to [0, 1]. Fewer than two levels give 0, 0, 0.
// ORIGINAL-BUG: two equal levels at `zoom` give a NaN fraction (0 / 0 passes the clamp).
void cTSCameraSmoothSims1Controller::ZoomSegment(int32_t *lower, uint32_t *upper, float *t, float zoom)
{
    const float *const levels = mZoomLevels.data();
    const uint32_t count = static_cast<uint32_t>(mZoomLevels.size());
    int32_t low = 0;
    uint32_t high = 0;
    float fraction = 0.0f;
    if (count >= 2) {
        uint32_t i = 0;
        while (i < count && !(levels[i] <= zoom)) ++i;
        low = i == 0 ? 0 : static_cast<int32_t>(i - 1);
        high = static_cast<uint32_t>(low) + 1 < count ? static_cast<uint32_t>(low) + 1 : count - 1;
        // (the clamp keeps a NaN, from two equal levels at `zoom`, and a -0, from an ascending pair)
        fraction = (levels[low] - zoom) / (levels[low] - levels[high]);
        if (fraction < 0.0f) fraction = 0.0f;
        if (fraction > 1.0f) fraction = 1.0f;
    }
    *lower = low;
    *upper = high;
    *t = fraction;
}

// 0xb46e90 (ret 4): `zoom` clamped between the last level (the nearest) and the first. The lists are never empty here
// (an empty list reads before its start, as the original). The comparisons are ordered so a NaN `zoom` comes back
// unchanged, as it does from the original.
float cTSCameraSmoothSims1Controller::ClampToZoomRange(float zoom)
{
    const float *const levels = mZoomLevels.data();
    const float nearest = levels[mZoomLevels.size() - 1];
    const float f = nearest > zoom ? nearest : zoom;
    return levels[0] < f ? levels[0] : f;
}

void cTSCameraSmoothSims1Controller::UnidentifiedSlot11() {}
void cTSCameraSmoothSims1Controller::UnidentifiedSlot12() {}

// ---- cIGZUnknown ----

// 0xb49d00 (ret 8): a null out answers false; the message target, the message face, the object itself (0x4ddffa06) and
// the settings face are counted through the behaviour face's AddRef; everything else is the generic controller's.
bool cTSCameraSmoothSims1Controller::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    nGZEvent::cIAbstractBehavior *const behavior = static_cast<cITSCameraGenericController *>(this);
    switch (iid) {
    case cIGZMessageTarget::kIid: *out = static_cast<cIGZMessageTarget *>(this); break;
    case kIidMessage2: *out = static_cast<cIGZMessageTarget2 *>(this); break;
    case kIidSelf: *out = this; break;
    case cITSCameraSmoothSims1Controller::kIid: *out = static_cast<cITSCameraSmoothSims1Controller *>(this); break;
    default: return cTSCameraGenericController::QueryInterface(iid, out);
    }
    behavior->AddRef();
    return true;
}

// 0xb466f0 / 0xb49fe0: the template's count.
uint32_t cTSCameraSmoothSims1Controller::AddRef() { return Behavior::AddRef(); }
uint32_t cTSCameraSmoothSims1Controller::Release() { return Behavior::Release(); }

// ---- cIGZMessageTarget ----

// 0xb46fa0 (ret 4): 0x62ba7b42 sets the flag, 0x62ba7b43 clears it; every message is handled.
bool cTSCameraSmoothSims1Controller::DoMessage(cGZMessage *message)
{
    if (message->mId == kMessageOn)
        mMessageFlag = true;
    else if (message->mId == kMessageOff)
        mMessageFlag = false;
    return true;
}

// ---- cIAbstractBehavior ----

// (OnQuery 0xb48110: after Update's helpers below.)

// 0xb49a90: the Sims 1 registry's size.
uint32_t cTSCameraSmoothSims1Controller::GetEventCount()
{
    return static_cast<uint32_t>(cTSCameraSmoothSims1ControllerRegistry::Registry()->size());
}

// 0xb46990 (ret 4, the range by value): every id of the Sims 1 registry, in order (the end iterator made first).
nGZEvent::cAttributeIDRange cTSCameraSmoothSims1Controller::GetEventIds()
{
    using Registry = cTSCameraSmoothSims1ControllerRegistry;
    nGZEvent::behavior_mt::EventIdList *const ids = new nGZEvent::behavior_mt::EventIdList;
    ids->AddRef();
    for (auto it = Registry::Registry()->begin(); it != Registry::Registry()->end(); ++it) ids->mIds.push_back(it->first);
    nGZEvent::cIAttributeIDIterator *const last = nGZEvent::behavior_mt::NewIdIterator(ids, ids->mIds.data() + ids->mIds.size());
    nGZEvent::cIAttributeIDIterator *const first = nGZEvent::behavior_mt::NewIdIterator(ids, ids->mIds.data());
    const nGZEvent::cAttributeIDRange range = nGZEvent::MakeIteratorRange(first, last);
    ids->Release();
    return range;
}

// 0xb46cf0 (ret 8, the record by value): the event's record from the Sims 1 registry, else the template's missing record
// 0x1079b20.
nGZEvent::cEventAttribute cTSCameraSmoothSims1Controller::GetEventAttribute(uint32_t event)
{
    using Registry = cTSCameraSmoothSims1ControllerRegistry;
    const auto found = Registry::Registry()->find(event);
    if (found != Registry::Registry()->end()) return found->second;
    return ts2_rva_1079b20;
}

// ---- cIGZMessageTarget2 ----

// The input messages DoMessage(void *) answers (the generic controller's message ids; names tentative, from what the
// handler does with them). Each pair of starts drives one of the follow motion's velocities one way or the other, the
// stops set it back to zero.
namespace {
enum : uint32_t {
    kTurnStart = 0x4ca2991e,        // mKeyTurn toward mKeyRotationSpeed
    kTurnBackStart = 0x0ca29915,    // mKeyTurn toward -mKeyRotationSpeed
    kTurnStop = 0x4ca2991f,         // mKeyTurn toward 0
    kTurnBackStop = 0x0ca29916,     // the same
    kZoomStart = 0x6d41f7ab,        // mKeyZoom toward mKeyZoomSpeed
    kZoomBackStart = 0xad41f8d8,    // mKeyZoom toward -mKeyZoomSpeed
    kZoomStop = 0xed40965a,         // mKeyZoom toward 0
    kZoomBackStop = 0xed409660,     // the same
    kPanXStart = 0x8ca29985,        // mKeyPan's x toward the message's amount times mKeyTranslationSpeed
    kPanXBackStart = 0x4ca2994f,    // the same, negated
    kPanXStop = 0x4ca29940,         // x toward 0
    kPanXBackStop = 0x8ca29986,     // the same
    kPanYStart = 0x2ca299bd,        // mKeyPan's y toward the message's amount times mKeyTranslationSpeed
    kPanYBackStart = 0xaca299bb,    // the same, negated
    kPanYStop = 0x2ca299be,         // y toward 0
    kPanYBackStop = 0xaca299bc,     // the same
    // Passed on to OnQuery as camera events: two without a value, three with the message's first word plus 0x34.
    kQueryA = 0x2ca298e9,           // OnQuery 0x7b65fb6b (a cNullEvent)
    kQueryB = 0xcca298c4,           // OnQuery 0x9b65fb1f (a cNullEvent)
    kQueryC = 0x6dd2fa03,           // OnQuery 0xedd2f89e (a cScalarEvent<unsigned long>)
    kQueryD = 0xaca2982a,           // OnQuery 0xebbd1a55 (a cScalarEvent<unsigned long>)
    kQueryE = 0xcca29895,           // OnQuery 0x4bbd1a98 (a cScalarEvent<unsigned long>)
};

// The camera events RegisterBindings binds to keys and the wheel (OnQuery 0xb48110 takes them).
enum : uint32_t {
    kEventZoomIn = 0x9b65fb1f,      // a null event: '+' and the keypad's '+'
    kEventZoomOut = 0x7b65fb6b,     // a null event: '-' and the keypad's '-'
    kEventRotateA = 0xfcf566cd,     // a null event: ','
    kEventRotateB = 0xbcf566d5,     // a null event: '.'
    kEventPanX = 0xbb6c7808,        // a cScalarEvent<float>: the left / right arrows (+ / - step)
    kEventPanY = 0x3b6c780f,        // a cScalarEvent<float>: the up / down arrows (+ / - step)
    kEventBookmarkA = 0xebbd1a55,   // a cScalarEvent<unsigned long> (the key): '4'-'9' with modifier set 2
    kEventBookmarkB = 0x4bbd1a98,   // the same with no modifier
    kEventBookmarkC = 0xedd2f89e,   // the same with modifier set 1
    kEventWheelA = 0xbc17e412,      // the wheel's phase 1 (a motion key)
    kEventWheelB = 0x9c17e415,      // the wheel's phase 2
};
constexpr float kWheelNotch = 1.0f / 120.0f; // bits 0x3c088889: one notch of the wheel's 120
} // namespace

// 0xb46fd0 (ret 4, `this` the message face +0x460): the key messages that start and stop the follow motion's three
// velocities (each through its smoother's SetTarget: the target, and the current value too before the first one), and
// five passed on to the behaviour face's OnQuery as events. Every message is handled (true).
bool cTSCameraSmoothSims1Controller::DoMessage(void *data)
{
    auto *const message = static_cast<cIGZMessage2Standard *>(data);
    nGZEvent::cIAbstractBehavior *const behavior = static_cast<cITSCameraGenericController *>(this);
    const auto query = [&](uint32_t event) {
        rzface::cNullEvent null;
        behavior->OnQuery(event, 0, &null);
    };
    const auto queryValue = [&](uint32_t event) {
        rzface::cScalarEvent<unsigned long> scalar(message->GetData1() + 0x34); // receiver: cIGZMessage2Standard
        behavior->OnQuery(event, 0, &scalar);
    };
    // The pan amount: the message's first word (unsigned) times the pan scale.
    const auto amount = [&] { return static_cast<float>(message->GetData1()) * mKeyTranslationSpeed; }; // receiver: cIGZMessage2Standard
    nGZCompGeom::Vec3 pan = mKeyPan.mTarget;
    switch (message->GetType()) { // receiver: cIGZMessage2Standard
    case kTurnStart: mKeyTurn.SetTarget(mKeyRotationSpeed); break;
    case kTurnBackStart: mKeyTurn.SetTarget(-mKeyRotationSpeed); break;
    case kTurnStop:
    case kTurnBackStop: mKeyTurn.SetTarget(0.0f); break;
    case kZoomStart: mKeyZoom.SetTarget(mKeyZoomSpeed); break;
    case kZoomBackStart: mKeyZoom.SetTarget(-mKeyZoomSpeed); break;
    case kZoomStop:
    case kZoomBackStop: mKeyZoom.SetTarget(0.0f); break;
    case kPanXStart: pan.x = amount(), mKeyPan.SetTarget(pan); break;
    case kPanXBackStart: pan.x = -amount(), mKeyPan.SetTarget(pan); break;
    case kPanXStop:
    case kPanXBackStop: pan.x = 0.0f, mKeyPan.SetTarget(pan); break;
    case kPanYStart: pan.y = amount(), mKeyPan.SetTarget(pan); break;
    case kPanYBackStart: pan.y = -amount(), mKeyPan.SetTarget(pan); break;
    case kPanYStop:
    case kPanYBackStop: pan.y = 0.0f, mKeyPan.SetTarget(pan); break;
    case kQueryA: query(0x7b65fb6b); break;
    case kQueryB: query(0x9b65fb1f); break;
    case kQueryC: queryValue(0xedd2f89e); break;
    case kQueryD: queryValue(0xebbd1a55); break;
    case kQueryE: queryValue(0x4bbd1a98); break;
    default: break;
    }
    return true;
}

// ---- cITSCameraGenericController ----

// The input messages the camera answers (Init adds them to the generic controller's set, in this order).
static constexpr uint32_t kInputMessageIds[] = {
    0xcca298c4, 0x2ca298e9, 0xcca2977c, 0x2ca2978b, 0x6d41f7ab, 0xad41f8d8, 0xed409660, 0xed40965a,
    0x0ca29915, 0x4ca2991e, 0x0ca29916, 0x4ca2991f, 0x4ca2994f, 0x8ca29985, 0xaca299bb, 0x2ca299bd,
    0x4ca29940, 0x8ca29986, 0xaca299bc, 0x2ca299be, 0xaca2982a, 0xcca29895, 0x6dd2fa03,
};

// 0xb48cc0: the camera reset (the virtual Reset), the common system's effects manager held, both messages registered
// with the message server (the message target face), the 23 input message ids the camera answers added, then the generic
// controller's Init (true).
bool cTSCameraSmoothSims1Controller::Init()
{
    Reset();
    cIGZUnknown *common = nullptr;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(cTSCommonSystem::kServiceId, cITSCommonSystem::kIid, reinterpret_cast<void **>(&common));
    // ORIGINAL-BUG: the common system is used without a null check (it is the app's first service: always there).
    cIGZUnknown *const effects = static_cast<cITSCommonSystem *>(common)->GetEffectsManager();
    cIGZUnknown *const old = mEffectsManager.p;
    if (effects != old) {
        if (effects) effects->AddRef();
        mEffectsManager.p = effects;
        if (old) old->Release();
    }
    if (common) common->Release();
    GetMessageServer()->AddNotification(static_cast<cIGZMessageTarget *>(this), kMessageOn);
    GetMessageServer()->AddNotification(static_cast<cIGZMessageTarget *>(this), kMessageOff);
    for (uint32_t id : kInputMessageIds) AddMessageId(id);
    return cTSCameraGenericController::Init();
}

// 0xb4bbe0: both messages unregistered from the message server (the message target face), every message id from the
// message face, then the generic controller's Shutdown (which unregisters the ids again).
bool cTSCameraSmoothSims1Controller::Shutdown()
{
    GetMessageServer()->RemoveNotification(static_cast<cIGZMessageTarget *>(this), kMessageOn);
    GetMessageServer()->RemoveNotification(static_cast<cIGZMessageTarget *>(this), kMessageOff);
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this),
                                                                         nullptr);
    return cTSCameraGenericController::Shutdown();
}

namespace {
// The application's settings (the property manager service, src/gz/cGZPropertyManager.h), as its string-keyed set.
constexpr uint32_t kSettingsId = 0x0ac1887e, kSettingsIid = 0x4bb0d269;
constexpr uint32_t kShapeRefNodeClass = 0x65245517; // the director's shape-reference node (sg/cShapeRefNode.h)
constexpr uint32_t kShapeClass = 0xfc6eb1f7;        // the director's shape (sg/cShape.h)

// The settings property set (the framework's slot 5), or null.
void GetSettings(ScopedRef *settings)
{
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kSettingsId, kSettingsIid, &settings->mObject);
}

// A smoother's two tolerances from one minimum change: its square (+0x04) and itself (+0x08).
void SetMinChange(cTSCameraSmoothFloat &s, float change)
{
    s.mMinChange = change;
    s.mMinChangeSq = change * change;
}
void SetMinChange(cTSCameraSmoothVec3 &s, float change)
{
    s.mMinChange = change;
    s.mMinChangeSq = change * change;
}
} // namespace

// 0xb4aef0 (ret 4): the generic CopyParams first, then the parameter block through the settings slots: the zoom levels
// and level (with the curves and pitches when given) when the levels are, the headings and heading index when given,
// the smoothing steps when non-zero, the two values when above zero, the ramp when it is exactly four. Then the ini
// parameters: defaultminchange sets every smoother's tolerances (itself and its square); the keyboard speeds and scale
// are read straight into +0x270.., and each lerpsteps / lerpminchange pair (both needed) gives a follow smoother its
// steps and tolerances. Last, the settings' centerTrackingDeadZoneMagnitude (30 when absent) is kept in +0x444.
void cTSCameraSmoothSims1Controller::CopyParams(const void *source)
{
    cTSCameraGenericController::CopyParams(source);
    const auto *const params = static_cast<const cTSCameraSims1Params *>(source);
    if (!params->mZoomLevels.empty()) {
        SetZoomLevels(&params->mZoomLevels, &params->mZoomLevels2);
        SetZoomLevel(params->mZoomLevel);
        if (!params->mZoomCurveA.empty()) SetZoomCurves(&params->mZoomCurveA, &params->mZoomCurveB);
        if (!params->mZoomPitchesA.empty()) SetZoomPitches(&params->mZoomPitchesA, &params->mZoomPitchesB);
    }
    // The parameter values are raw words: the floats are read into floats.
    const auto get = [this](const char *name, float *value) { GetParam(name, reinterpret_cast<uint32_t *>(value)); };
    if (HasParam("defaultminchange")) {
        float change;
        get("defaultminchange", &change);
        SetMinChange(mKeyTurn, change);
        SetMinChange(mKeyPan, change);
        SetMinChange(mKeyZoom, change);
        SetMinChange(mPoint, change);
        SetMinChange(mMove, change);
        SetMinChange(mZoom, change);
        SetMinChange(mNearClip, change);
        SetMinChange(mFarClip, change);
        SetMinChange(mFieldOfView, change);
        SetMinChange(mPitchBlend, change);
    }
    if (!params->mHeadings.empty()) {
        SetHeadings(&params->mHeadings);
        SetHeadingIndex(params->mHeadingIndex);
    }
    if (params->mSmoothing != 0) SetSmoothing(params->mSmoothing);
    if (params->mMoveSmoothing != 0) SetMoveSmoothing(params->mMoveSmoothing);
    if (0.0f < params->mPitchSlope) SetPitchSlope(params->mPitchSlope);
    if (0.0f < params->mZoomScale) SetZoomScale(params->mZoomScale);
    if (params->mZoomRamp.size() == 4) {
        const float *const r = params->mZoomRamp.data();
        SetZoomRamp(r[0], r[1], r[2], r[3]);
    }
    // A follow smoother's steps (a float in the ini, converted as the low word of a 64-bit truncation: _ftol3) and
    // minimum change, when both are given.
    const auto lerp = [&](const char *steps, const char *minChange, int32_t *outSteps, auto &smoother) {
        if (HasParam(steps) && HasParam(minChange)) {
            float count, change;
            get(steps, &count);
            get(minChange, &change);
            *outSteps = static_cast<int32_t>(static_cast<int64_t>(count));
            SetMinChange(smoother, change);
        }
    };
    if (HasParam("keyboardrotationspeed")) get("keyboardrotationspeed", &mKeyRotationSpeed);
    lerp("keyboardrotationlerpsteps", "keyboardrotationlerpminchange", &mKeyTurn.mSteps, mKeyTurn);
    if (HasParam("keyboardtranslationspeed")) get("keyboardtranslationspeed", &mKeyTranslationSpeed);
    lerp("keyboardtranslationlerpsteps", "keyboardtranslationlerpminchange", &mKeyPan.mSteps, mKeyPan);
    if (HasParam("keyboardzoomspeed")) get("keyboardzoomspeed", &mKeyZoomSpeed);
    lerp("keyboardzoomlerpsteps", "keyboardzoomlerpminchange", &mKeyZoom.mSteps, mKeyZoom);
    if (HasParam("keyboardzoomscale")) get("keyboardzoomscale", &mKeyZoomScale);

    ScopedRef settings{nullptr};
    GetSettings(&settings);
    gz::AnyFloat32 deadZone(30.0f);
    {
        GZServiceString key("centerTrackingDeadZoneMagnitude");
        // ORIGINAL-BUG: 0xb4aef0 reads the settings without a null check (the property manager is always registered).
        static_cast<cIGZPropertySetString *>(settings.mObject)->GetPropertyValue(&key, static_cast<cIGZAny *>(&deadZone));
    }
    mDeadZone = deadZone.mValue;
    settings.ReleaseObject();
}

// 0xb4ac70 (ret 8): the centre-of-interest marker (+0x188, a shape-reference node) taken off its parent first. Then,
// enabling with a viewer `context` (a composition tree node) and the settings' visualizeCOI on: when the viewer's slot 31
// answers a scene, a new marker (the old one released) holding a shape with a 0.1 sphere ("subset0", 32 segments,
// material VisCameraCOI) is added to it. Last the generic EnableMessages.
void cTSCameraSmoothSims1Controller::EnableMessages(bool enable, void *context)
{
    using namespace nGZSceneGraph;
    const auto marker = [this] { return reinterpret_cast<cIShapeRefNode *>(mMarker.p); };
    if (marker() && marker()->GetParent()) marker()->GetParent()->RemoveChild(marker());
    auto *const viewer = static_cast<cICompositionTreeNode *>(context);
    if (enable && viewer) {
        ScopedRef settings{nullptr};
        GetSettings(&settings);
        gz::AnyBoolean visualize(0);
        {
            GZServiceString key("visualizeCOI");
            // ORIGINAL-BUG: 0xb4ac70 reads the settings without a null check (the property manager is always registered).
            static_cast<cIGZPropertySetString *>(settings.mObject)->GetPropertyValue(&key, static_cast<cIGZAny *>(&visualize));
        }
        if (visualize.mValue) {
            if (cICompositionTreeNode *const scene = viewer->GetSceneConst()) {
                cIGZCOM *const com = GZCOM();
                if (cIGZUnknown *const old = mMarker.p) {
                    mMarker.p = nullptr;
                    old->Release();
                }
                com->GetClassObject(kShapeRefNodeClass, cIShapeRefNode::kIid, reinterpret_cast<void **>(&mMarker.p));
                cIShape *shape = nullptr;
                cIGZCOM *const com2 = GZCOM();
                com2->GetClassObject(kShapeClass, cIShape::kIid, reinterpret_cast<void **>(&shape));
                // ORIGINAL-BUG: the new marker and shape are used unchecked.
                marker()->AddShape(shape);
                cIGeometryNode *mesh = nullptr;
                MakeSphereMesh(&mesh, 0.1f, 32, "subset0", false);
                shape->AddPart(reinterpret_cast<cIGZUnknown *>(mesh), 0);
                shape->BindMaterialToAllSubsets("VisCameraCOI"); // the material's name
                scene->AddChild(marker());
                if (mesh) reinterpret_cast<cIGZUnknown *>(mesh)->Release();
                if (shape) shape->Release();
            }
        }
        settings.ReleaseObject();
    }
    cTSCameraGenericController::EnableMessages(enable, context);
}

// 0xb4b730 (ret 4): the follow motion stopped: its two smoothed floats and its smoothed point snapped to zero (the point
// to the static 0x10fb378), the three floats +0x1a8.. cleared.
void cTSCameraSmoothSims1Controller::UnidentifiedSlot6(uint32_t)
{
    mKeyTurn.Snap(0.0f);
    mKeyPan.Snap(ts2_rva_10fb378);
    mKeyZoom.Snap(0.0f);
    mVelocityX = 0.0f;
    mVelocityY = 0.0f;
    mVelocityZ = 0.0f;
}

// (Reset 0xb4a000: src/sg/cTSCameraSmoothSims1Motion.cpp)

namespace {
// The events Update passes to OnQuery (the game's classes, built on the stack for the call).
constexpr uint32_t kEventPanMotion = 0x9b66110a; // a cVectorEvent<cVector<3>>: the keyboard pan's step (x, y, 0)

constexpr float kTwoPi = 6.28318548f;       // 0xda20f0
constexpr float kDefaultNear = 1.0f;        // 0xd9c698 (also SetDetail's + 1)
constexpr float kDefaultFar = 100.0f;       // 0xd9fac4
constexpr float kDefaultFov = 1.04719758f;  // 0xe85bdc: pi / 3
constexpr double kOrthoScale = 0.2;         // 0xe80968: the half-width per unit of zoom when the view is orthographic

// sqrt in double of a float sum, rounded back (the image's _libm_sse2_sqrt_precise / sqrtsd pair).
float Length(float sumOfSquares)
{
    return static_cast<float>(std::sqrt(static_cast<double>(sumOfSquares)));
}

// A lerp in `list` at segment `lower` by `t`, as the image orders it: (b - a) * t + a.
float LerpAt(const cTSCameraFloatVector &list, int32_t lower, float t)
{
    using namespace nGZCompGeom::convex;
    const float a = list[lower], b = list[lower + 1];
    return AddS(MulS(SubS(b, a), t), a);
}

// An angle wrapped into [0, 2 pi) by whole turns (the image's two loops).
float Wrapped(float angle)
{
    while (0.0f > angle) angle += kTwoPi;
    while (angle >= kTwoPi) angle -= kTwoPi;
    return angle;
}

// The events OnQuery reads besides the vector ones (the game's classes; OnQuery reads the value after the vtable).
// A read-only view: the value follows the event header's vtable word.
struct QuaternionEvent : nGZEvent::cIEventHeader {
    math::Quaternion mValue;
};

constexpr float kPanXScale = 0.002f;      // 0xe85bd0: Axis1's step per unit of zoom
// 0xe85bd8: Axis2's (0.0032, one ulp above the nearest float 0x3b51b717 the literal 0.0032f gives).
constexpr float kPanYScale = std::bit_cast<float>(0x3b51b718u);
constexpr float kPanFovScale = 30.0f;     // 0xdb50c8: the field of view's weight in the pan (its square root)
constexpr float kTurnScale = 0.003f;      // 0xe85bd4: ContinueRotMovement's turn per unit of x
constexpr float kTurnLimit = 3.0f;        // 0xd9ff30 (and -3 at 0xdbbd90): the turn's clamp per event
constexpr float kTiltScale = 0.005f;      // 0xdba3e8: its tilt per unit of y
constexpr uint32_t kBookmarkKeyBase = 0x33; // the bookmark events carry the key ('4'.. name bookmarks 1..)
} // namespace

// 0xb48110 (ret 0xc; `this` the behaviour face): the camera events. Each one handled answers true; any other goes to the
// generic controller's (which answers false).
//  - Axis1 / Axis2 (the arrows, a cScalarEvent<float>): following off, the repeat count (+0x1b8) up by one (back to 1 for a
//    zero value), and the point's target moved across / along the heading by the value times the zoom, a scale, the
//    square root of 30 times the field of view and the repeat count.
//  - SavePosition / RestorePosition / RestorePositionWithoutInterpolation (the key): that bookmark captured, restored
//    or restored and snapped.
//  - StartZoomMovement / ContinueZoomMovement (a cVectorEvent<int>, the wheel): the zoom word (+0x208) kept; the zoom
//    moved by the change in y times +0xb0, scaled by the zoom, kept as the restored zoom (clamped), and the level the
//    first it reaches.
//  - ZoomIn / ZoomOut / ZoomInMax / ZoomOutMax: the zoom level stepped or set to an end (ZoomIn first drops a restored
//    zoom).
//  - RotateLeft / RotateRight: the heading index stepped. ContinueRotMovement (a cVectorEvent<int>, the mouse): mostly
//    sideways turns the heading (x times 0.003, clamped to 3) and picks the first heading it reaches; mostly vertical
//    tilts the fourth smoothed value (+0x140, y times 0.005, clamped to 0..1); exactly diagonal does both.
//  - StartHeadingRelative / ContHeadingRelative (a cScalarEvent<float>): the heading offset (+0x1fc) folded into the move
//    and replaced, or only replaced. OrientRelative: the orientation turn (+0x1ec) replaced.
//  - MoveTo / MoveToImmediateAndStopMotion (a cVectorEvent<cVector<3>>): following off, the point's target set (and
//    every value snapped). MoveToRelative (the same, a screen step): following off, the velocity (+0x1a8) the step
//    taken back into the world at the point, in the view's frame, turned onto the heading.
bool cTSCameraSmoothSims1Controller::OnQuery(uint32_t type, uint32_t arg1, void *data)
{
    using namespace nGZSceneGraph;
    using namespace nGZCompGeom::convex;
    auto *const manager = static_cast<cITSCameraControllerManager *>(mManager.p);
    const auto viewerOf = [manager] { return static_cast<cIViewerRefNode *>(manager->GetViewer()); }; // asked each use
    const auto panAmount = [&](float value, float scale) {
        SetFollowEnabled(false);
        mPanRepeat = AddS(mPanRepeat, 1.0f);
        if (value == 0.0f) mPanRepeat = 1.0f;
        const float spread = Length(MulS(viewerOf()->GetEntry(0)->mFov, kPanFovScale));
        return MulS(MulS(spread, MulS(MulS(-value, mZoom.mCurrent), scale)), mPanRepeat);
    };
    const auto bookmark = [data] { return static_cast<const rzface::cScalarEvent<unsigned long> *>(data)->mValue - kBookmarkKeyBase; };

    switch (type) {
    case s1camevents::kAxis2.mId: {
        const float amount = panAmount(static_cast<const nGZEvent::cFloatEvent *>(data)->mValue, kPanYScale);
        const nGZCompGeom::Vec3 point = mPoint.mCurrent;
        const double heading = mMove.mCurrent;
        const nGZCompGeom::Vec3 to{AddS(MulS(static_cast<float>(std::cos(heading)), amount), point.x),
                                   AddS(MulS(static_cast<float>(std::sin(heading)), amount), point.y), AddS(point.z, 0.0f)};
        SetTargetPoint(&to);
        return true;
    }
    case s1camevents::kAxis1.mId: {
        const float amount = panAmount(static_cast<const nGZEvent::cFloatEvent *>(data)->mValue, kPanXScale);
        const nGZCompGeom::Vec3 point = mPoint.mCurrent;
        const double heading = mMove.mCurrent;
        const nGZCompGeom::Vec3 to{SubS(point.x, MulS(static_cast<float>(std::sin(heading)), amount)),
                                   AddS(MulS(static_cast<float>(std::cos(heading)), amount), point.y), AddS(point.z, 0.0f)};
        SetTargetPoint(&to);
        return true;
    }
    case camevents::kContHeadingRelative.mId:
        mHeadingOffset = static_cast<const nGZEvent::cFloatEvent *>(data)->mValue;
        return true;
    case camevents::kOrientRelative.mId:
        mOrientationTurn = static_cast<const QuaternionEvent *>(data)->mValue;
        return true;
    case s1camevents::kSavePosition.mId:
        CaptureBookmark(bookmark());
        return true;
    case s1camevents::kRestorePosition.mId:
        RestoreBookmark(bookmark());
        return true;
    case s1camevents::kRestorePositionWithoutInterpolation.mId:
        RestoreBookmark(bookmark());
        SnapToTargets();
        return true;
    case s1camevents::kStartZoomMovement.mId:
        mZoomMouseY = static_cast<uint32_t>(static_cast<const nGZEvent::cVectorEvent *>(data)->mY);
        return true;
    case s1camevents::kContinueZoomMovement.mId: {
        const int32_t y = static_cast<const nGZEvent::cVectorEvent *>(data)->mY;
        const int32_t change = y - static_cast<int32_t>(mZoomMouseY);
        mZoomMouseY = static_cast<uint32_t>(y);
        // ORIGINAL-BUG: 0xb48110 reads the level unchecked, and with no levels its search below counts from 0xffffffff.
        const double zoom = mZoomLevelValid ? mRestoredZoom : mZoomLevels[mZoomLevel];
        const double step = MulS(static_cast<float>(change), mZoomScale);
        const float zoomed = ClampToZoomRange(static_cast<float>(zoom - step * (zoom + 10.0) / 50.0));
        mRestoredZoom = zoomed;
        const uint32_t last = static_cast<uint32_t>(mZoomLevels.size()) - 1;
        uint32_t level = 0;
        for (; level < last; ++level)
            if (zoomed >= mZoomLevels[level]) break;
        SetZoomLevel(static_cast<int32_t>(level));
        mZoomLevelValid = true;
        return true;
    }
    case camevents::kZoomIn.mId:
        if (mZoomLevelValid)
            mZoomLevelValid = false; // the restored zoom dropped: back to the level's own distance
        else
            SetZoomLevel(mZoomLevel + 1);
        return true;
    case camevents::kZoomOut.mId:
        SetZoomLevel(mZoomLevel - 1);
        return true;
    case s1camevents::kZoomOutMax.mId:
        SetZoomLevel(0);
        return true;
    case s1camevents::kZoomInMax.mId:
        SetZoomLevel(static_cast<int32_t>(mZoomLevels.size()) - 1);
        return true;
    case camevents::kRotateRight.mId:
        SetHeadingIndex(mHeadingIndex - 1);
        return true;
    case camevents::kRotateLeft.mId:
        SetHeadingIndex(mHeadingIndex + 1);
        return true;
    case camevents::kStartHeadingRelative.mId: {
        const float offset = static_cast<const nGZEvent::cFloatEvent *>(data)->mValue;
        const float heading = AddS(mMove.mTarget, mHeadingOffset);
        mMove.mTarget = Wrapped(heading);
        if (!mMove.mStarted) { // the first target: the current value unwrapped
            mMove.mCurrent = heading;
            mMove.mStarted = true;
        }
        mMove.mCurrent = AddS(mHeadingOffset, mMove.mCurrent);
        mHeadingOffset = offset;
        return true;
    }
    case s1camevents::kContinueRotMovement.mId: {
        const auto *const motion = static_cast<const nGZEvent::cVectorEvent *>(data);
        const float turn = static_cast<float>(motion->mX);
        float tilt = static_cast<float>(motion->mY);
        if (turn != 0.0f) {
            bool rotate = true;
            if (tilt != 0.0f) {
                const float ratio = std::fabs(turn / tilt);
                if (ratio > 1.0f)
                    tilt = 0.0f; // mostly sideways: a turn only
                else if (1.0f > ratio)
                    rotate = false; // mostly vertical: a tilt only
            }
            if (rotate) {
                const float raw = MulS(turn, kTurnScale);
                const float low = -kTurnLimit > raw ? -kTurnLimit : raw;
                const float heading = SubS(mMove.mCurrent, kTurnLimit < low ? kTurnLimit : low);
                mMove.mTarget = Wrapped(heading);
                if (!mMove.mStarted) { // the first target: the current value unwrapped
                    mMove.mCurrent = heading;
                    mMove.mStarted = true;
                }
                uint32_t index = 0;
                while (index < mHeadings.size() && !(mHeadings[index] >= heading)) ++index;
                SetHeadingIndex(static_cast<int32_t>(index));
                mHeadingValid = true;
            }
        }
        if (tilt != 0.0f) {
            const float tilted = SubS(mPitchBlend.mCurrent, MulS(tilt, kTiltScale));
            const float low = 0.0f > tilted ? 0.0f : tilted;
            mPitchBlend.SetTarget(1.0f < low ? 1.0f : low);
        }
        return true;
    }
    case camevents::kMoveTo.mId: {
        SetFollowEnabled(false);
        const float *const value = static_cast<const nGZEvent::cVector3fEvent *>(data)->mValue;
        const nGZCompGeom::Vec3 target{value[0], value[1], value[2]};
        SetTargetPoint(&target);
        return true;
    }
    case camevents::kMoveToImmediateAndStopMotion.mId: {
        SetFollowEnabled(false);
        const float *const value = static_cast<const nGZEvent::cVector3fEvent *>(data)->mValue;
        const nGZCompGeom::Vec3 point{value[0], value[1], value[2]};
        mPoint.mCurrent = point;
        SetTargetPoint(&point);
        SnapToTargets();
        return true;
    }
    case camevents::kMoveToRelative.mId: {
        SetFollowEnabled(false);
        const float *const step = static_cast<const nGZEvent::cVector3fEvent *>(data)->mValue; // the step's z is not read
        const float dx = step[0], dy = step[1];
        cIViewerRefNode *viewer = viewerOf();
        const nGZCompGeom::Vec3 point = mPoint.mCurrent;
        float screen[3];
        viewer->WorldToScreen(screen, &point.x, 0);
        const float moved[3] = {AddS(dx, screen[0]), AddS(screen[1], dy), AddS(screen[2], 0.0f)};
        float from[3], to[3];
        viewerOf()->ScreenToWorld(from, screen, 0);
        viewerOf()->ScreenToWorld(to, moved, 0);
        nGZCompGeom::Vec3 delta{SubS(to[0], from[0]), SubS(to[1], from[1]), SubS(to[2], from[2])};
        cRigidTransform view;
        reinterpret_cast<const nGZCompGeom::RigidTransform3 *>(viewerOf()->GetView(&view, 0))->InverseTransformVector(&delta);
        const double angle = AddS(mMove.mCurrent, mHeadingOffset);
        const float sine = static_cast<float>(std::sin(angle)), cosine = static_cast<float>(std::cos(angle));
        mVelocityX = SubS(MulS(-sine, delta.x), MulS(delta.z, cosine));
        mVelocityY = SubS(MulS(delta.x, cosine), MulS(delta.z, sine));
        mVelocityZ = 0.0f;
        return true;
    }
    default:
        return cTSCameraGenericController::OnQuery(type, arg1, data);
    }
}

// 0xb4c1b0 (ret 8; `this` the generic face): one frame of the camera.
//  1. When DoMessage's flag is set, the follow motion stopped (as generic slot 6).
//  2. The turn velocity stepped and passed on as ContinueRotMovement (x its truncated value); the tilt velocity stepped
//     and, when it was moving, passed on as ContinueZoomMovement (y the zoom word plus it) with +0xb0 swapped for the
//     zoom scale +0x278 during the call; the pan velocity stepped and, when it was moving, passed on as 0x9b66110a.
//  3. The point stepped by its velocity (own slot 4); the zoom's target the level's distance (or a restored zoom)
//     clamped to the levels.
//  4. Following (when enabled, with a target, a part name and a viewer with a view): the part resolved again unless the
//     resolved node is still under the target; when the target's projection is further than the dead zone (+0x444) from
//     the point's on screen, the point's target moves to it.
//  5. The heading index wrapped into the headings, the heading as the move's target (wrapped into 0..2pi) unless a
//     restored one is valid; near / far / field of view as targets from the curves at the zoom's segment.
//  6. Every smoothed value stepped; the centre-of-interest marker moved to the point.
//  7. Unless the manager holds the camera, with a viewer with a view: every ancestor below the root reset to the
//     identity, the pose computed from the current values and put on the viewer with its projection (orthographic when
//     the field of view is zero), then the generic Update.
//  8. The effects manager's detail set from the zoom's place among the levels.
void cTSCameraSmoothSims1Controller::Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer)
{
    using namespace nGZSceneGraph;
    using namespace nGZCompGeom::convex;
    nGZEvent::cIAbstractBehavior *const behavior = static_cast<cITSCameraGenericController *>(this);

    if (mMessageFlag) cTSCameraSmoothSims1Controller::UnidentifiedSlot6(0);

    mKeyTurn.Step(ms);
    {
        nGZEvent::cVectorEvent turn(static_cast<int32_t>(mKeyTurn.mCurrent), 0);
        behavior->OnQuery(s1camevents::kContinueRotMovement.mId, 0, &turn);
    }
    const float tilt = mKeyZoom.mCurrent;
    mKeyZoom.Step(ms);
    if (tilt != 0.0f) {
        const float saved = mZoomScale;
        mZoomScale = mKeyZoomScale;
        nGZEvent::cVectorEvent zoom(0, static_cast<int32_t>(AddS(static_cast<float>(static_cast<int32_t>(mZoomMouseY)), mKeyZoom.mCurrent)));
        behavior->OnQuery(s1camevents::kContinueZoomMovement.mId, 0, &zoom);
        mZoomScale = saved;
    }
    const nGZCompGeom::Vec3 pan = mKeyPan.mCurrent;
    mKeyPan.Step(ms);
    if (Length(AddS(AddS(pan.y * pan.y, pan.x * pan.x), pan.z * pan.z)) != 0.0f) {
        nGZEvent::cVector3fEvent step(mKeyPan.mCurrent.x, mKeyPan.mCurrent.y, 0.0f);
        behavior->OnQuery(kEventPanMotion, 0, &step);
    }

    StepPointByVelocity(ms, viewer);
    // ORIGINAL-BUG: 0xb4c1b0 indexes the levels with the level unchecked (SetZoomLevel clamps it; an empty list does not).
    const float zoomTarget = ClampToZoomRange(mZoomLevelValid ? mRestoredZoom : mZoomLevels[mZoomLevel]);
    mZoom.SetTarget(zoomTarget);

    if (GetFollowEnabled() && mFollowObject.p && mFollowPart.size() && viewer &&
        static_cast<int32_t>(viewer->GetEntryCount()) >= 1) {
        auto *const object = reinterpret_cast<cICompositionTreeNode *>(mFollowObject.p);
        auto *resolved = reinterpret_cast<cICompositionTreeNode *>(mFollowResolved.p);
        if (!resolved || (!IsAncestorOf(object, resolved) && resolved != object)) {
            cITransformNode *const found = FindNodeByName(mFollowPart.c_str(), object, static_cast<int32_t>(mFollowId));
            cIGZUnknown *const old = mFollowResolved.p;
            if (reinterpret_cast<cIGZUnknown *>(found) != old) {
                if (found) found->AddRef();
                mFollowResolved.p = reinterpret_cast<cIGZUnknown *>(found);
                if (old) old->Release();
            }
            if (!mFollowResolved.p && &mFollowResolved != &mFollowObject) {
                if (cIGZUnknown *const target = mFollowObject.p) {
                    target->AddRef();
                    mFollowResolved.p = target;
                }
            }
            resolved = reinterpret_cast<cICompositionTreeNode *>(mFollowResolved.p);
        }
        const auto targetPoint = [&] {
            const cRigidTransform world = resolved->GetWorldTransform();
            const float *const t = world.Translation();
            return nGZCompGeom::Vec3{SubS(t[0], mFollowOffset.x), SubS(t[1], mFollowOffset.y), SubS(t[2], mFollowOffset.z)};
        };
        const nGZCompGeom::Vec3 point = mPoint.mTarget;
        float a[3], b[3];
        viewer->WorldToScreen(a, &point.x, 0);
        const nGZCompGeom::Vec3 followed = targetPoint();
        viewer->WorldToScreen(b, &followed.x, 0);
        const float dx = SubS(a[0], b[0]), dy = SubS(a[1], b[1]);
        if (Length(AddS(AddS(MulS(dy, dy), MulS(dx, dx)), 0.0f)) > mDeadZone) {
            const nGZCompGeom::Vec3 moved = targetPoint();
            SetTargetPoint(&moved);
        }
    }

    const int32_t headings = static_cast<int32_t>(mHeadings.size());
    if (headings > 0) {
        while (mHeadingIndex < 0) mHeadingIndex += headings;
        while (static_cast<uint32_t>(mHeadingIndex) >= static_cast<uint32_t>(headings)) mHeadingIndex -= headings;
    }
    if (!mHeadingValid) {
        // ORIGINAL-BUG: 0xb4c1b0 reads the heading unchecked when there are none.
        const float heading = mHeadings[mHeadingIndex];
        float wrapped = heading;
        while (0.0f > wrapped) wrapped += kTwoPi;
        while (wrapped >= kTwoPi) wrapped -= kTwoPi;
        mMove.mTarget = wrapped;
        if (!mMove.mStarted) { // the first target: the current value is the heading as given (not wrapped)
            mMove.mCurrent = heading;
            mMove.mStarted = true;
        }
    }

    UnidentifiedSlot11();
    int32_t lower;
    uint32_t upper;
    float t;
    ZoomSegment(&lower, &upper, &t, zoomTarget);
    const int32_t levels = static_cast<int32_t>(mZoomLevels.size());
    const auto fits = [levels](const cTSCameraFloatVector &list) {
        const int32_t n = static_cast<int32_t>(list.size());
        return n == levels && static_cast<uint32_t>(n) > 1;
    };
    float nearClip = kDefaultNear, farClip = kDefaultFar;
    if (fits(mZoomCurveA) && fits(mZoomCurveB)) {
        nearClip = LerpAt(mZoomCurveA, lower, t);
        farClip = LerpAt(mZoomCurveB, lower, t);
    }
    mNearClip.SetTarget(nearClip);
    mFarClip.SetTarget(farClip);
    float fov = kDefaultFov;
    if (fits(mZoomLevels2)) fov = LerpAt(mZoomLevels2, lower, t);
    mFieldOfView.SetTarget(fov);
    UnidentifiedSlot12();

    mPitchBlend.Step(ms);
    mZoom.Step(ms);
    mPoint.Step(ms);
    mMove.StepAngle(ms);
    mNearClip.Step(ms);
    mFarClip.Step(ms);
    mFieldOfView.Step(ms);

    if (mMarker.p) {
        const nGZCompGeom::Vec3 point = mPoint.mCurrent;
        reinterpret_cast<cIShapeRefNode *>(mMarker.p)->SetTranslation(&point.x);
    }

    auto *const manager = static_cast<cITSCameraControllerManager *>(mManager.p);
    if (!manager->IsHeld() && viewer && static_cast<int32_t>(viewer->GetEntryCount()) >= 1) {
        for (cICompositionTreeNode *node = viewer->GetParent(); node && node->GetParent(); node = node->GetParent()) {
            const cRigidTransform identity = {{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f}};
            static_cast<cITransformNode *>(node)->SetTransform(&identity);
        }
        nGZCompGeom::Vec3 eye;
        math::Quaternion orientation;
        ComputePose(&eye, &orientation, mZoom.mCurrent, true);
        if (fov == 0.0f) {
            const float half = static_cast<float>(static_cast<double>(mZoom.mCurrent) * kOrthoScale);
            viewer->SetOrtho(0, -half, half, -half, half, mNearClip.mCurrent, mFarClip.mCurrent);
        } else {
            viewer->SetPerspective(0, mFieldOfView.mCurrent);
            viewer->SetNearFar(0, mNearClip.mCurrent, mFarClip.mCurrent);
        }
        SetPose(viewer, &eye, &orientation);
        cTSCameraGenericController::Update(ms, viewer);
    }

    if (mEffectsManager.p) {
        int32_t level;
        uint32_t next;
        float fraction;
        ZoomSegment(&level, &next, &fraction, mZoom.mCurrent);
        const float detail = static_cast<float>(static_cast<double>(static_cast<uint32_t>(level))); // converted unsigned
        static_cast<cITSEffectsManager *>(mEffectsManager.p)->SetDetail(AddS(AddS(detail, fraction), kDefaultNear));
    }
}

// 0xb475b0 (ret 4): the camera's input bindings put in the input device map it is given: MapButton (slot 4) for keys by
// their virtual-key codes, MapMotionKey (slot 7) for the wheel. Each button binding is handed an event built on the
// stack for the call (the map copies it): a null event for the zoom and rotate keys; a cScalarEvent<float> with the
// step for the arrow keys (1 when pressed or repeated, 2 with modifier set 1, 0 when released); a
// cScalarEvent<unsigned long> holding the key itself for '4'-'9' (the bookmarks). Then the wheel: one motion key for each
// of the eight modifier sets, scaled to one notch (1/120), for each of its two phases.
void cTSCameraSmoothSims1Controller::RegisterBindings(cITSCameraBindingTable *table)
{
    // The generic interface declares the argument as cITSCameraBindingTable (only its slot 7, the map's MapMotionKey,
    // was known); it is the event system's input device map.
    auto *const map = reinterpret_cast<nGZEvent::cIInputDeviceMap *>(table);
    const auto key = [&](uint32_t vk, uint32_t modifiers, uint32_t event) {
        const rzface::cNullEvent null;
        map->MapButton(vk, modifiers, 2, event, &null);
    };
    key(0xbb, 0, kEventZoomIn); // VK_OEM_PLUS
    key(0xbb, 1, kEventZoomIn);
    key(0xbd, 0, kEventZoomOut); // VK_OEM_MINUS
    key(0xbd, 1, kEventZoomOut);
    key(0x6b, 0, kEventZoomIn);  // VK_ADD
    key(0x6d, 0, kEventZoomOut); // VK_SUBTRACT
    key(0xbc, 0, kEventRotateA); // VK_OEM_COMMA
    key(0xbe, 0, kEventRotateB); // VK_OEM_PERIOD

    // The arrows, for modifier sets 0 and 1 and buttons 1, 2 and 4 (pressed, repeated, released).
    const auto arrow = [&](uint32_t vk, uint32_t event, float step) {
        static const uint32_t kButtons[3] = {1, 2, 4};
        for (uint32_t modifiers = 0; modifiers < 2; ++modifiers)
            for (uint32_t b = 0; b < 3; ++b) {
                const nGZEvent::cFloatEvent body(b == 2 ? 0.0f : step * float(modifiers + 1));
                map->MapButton(vk, modifiers, kButtons[b], event, &body);
            }
    };
    arrow(0x25, kEventPanX, 1.0f);  // VK_LEFT
    arrow(0x27, kEventPanX, -1.0f); // VK_RIGHT
    arrow(0x26, kEventPanY, 1.0f);  // VK_UP
    arrow(0x28, kEventPanY, -1.0f); // VK_DOWN

    // '4'-'9': each binding's event carries the key.
    const auto bookmark = [&](uint32_t modifiers, uint32_t event) {
        for (uint32_t vk = 0x34; vk <= 0x39; ++vk) {
            const rzface::cScalarEvent<unsigned long> body(vk);
            map->MapButton(vk, modifiers, 2, event, &body);
        }
    };
    bookmark(2, kEventBookmarkA);
    bookmark(0, kEventBookmarkB);
    bookmark(1, kEventBookmarkC);

    // The wheel (motion mode 4): phase 1 then phase 2 for each modifier set.
    for (uint32_t modifiers = 0; modifiers < 8; ++modifiers) {
        map->MapMotionKey(nGZEvent::cMotionKey{4, 1, modifiers, kWheelNotch, 4 + (1 + modifiers * 4) * 9}, kEventWheelA);
        map->MapMotionKey(nGZEvent::cMotionKey{4, 2, modifiers, kWheelNotch, 4 + (2 + modifiers * 4) * 9}, kEventWheelB);
    }
}

float cTSCameraSmoothSims1Controller::FieldOfView() { return mFieldOfView.mCurrent; }

// ---- cITSCameraSmoothSims1Controller ----

// 0xb4bb20 (ret 4): following off also lets the resolved object go.
void cTSCameraSmoothSims1Controller::SetFollowEnabled(bool enable)
{
    mFollowEnabled = enable;
    if (!enable && mFollowResolved.p) {
        cIGZUnknown *const old = mFollowResolved.p;
        mFollowResolved.p = nullptr;
        old->Release();
    }
}

void cTSCameraSmoothSims1Controller::SetInterpolationEnabled(bool enable) { mInterpolationEnabled = enable; } // 0xb4aea0

// 0xb4b960 (ret 0xc): the object counted and stored (the old one released; nothing when it is the same), the resolved
// object let go, the part name (null: empty) and the id stored.
void cTSCameraSmoothSims1Controller::SetFollowTarget(cIGZUnknown *object, const char *part, uint32_t id)
{
    cIGZUnknown *const old = mFollowObject.p;
    if (object != old) {
        if (object) object->AddRef();
        mFollowObject.p = object;
        if (old) old->Release();
    }
    if (cIGZUnknown *const resolved = mFollowResolved.p) {
        mFollowResolved.p = nullptr;
        resolved->Release();
    }
    mFollowPart = part ? part : "";
    mFollowId = id;
}

void cTSCameraSmoothSims1Controller::SetFollowOffset(const nGZCompGeom::Vec3 *offset) { mFollowOffset = *offset; } // 0xb4bb00

// 0xb4bbb0 (ret 8).
void cTSCameraSmoothSims1Controller::SetZoomLevels(const cTSCameraFloatVector *levels, const cTSCameraFloatVector *second)
{
    mZoomLevels = *levels;
    mZoomLevels2 = *second;
}

// 0xb4b600 (ret 4): the index clamped to the levels (a negative one to 0; with no levels only that).
void cTSCameraSmoothSims1Controller::SetZoomLevel(int32_t index)
{
    mZoomLevel = index;
    const uint32_t last = static_cast<uint32_t>(mZoomLevels.size()) - 1;
    if (index < 0) {
        mZoomLevel = 0;
        index = 0;
    }
    if (last < static_cast<uint32_t>(index)) mZoomLevel = static_cast<int32_t>(last);
    mZoomLevelValid = false;
}

// 0xb4b580 (ret 8).
void cTSCameraSmoothSims1Controller::SetZoomCurves(const cTSCameraFloatVector *first, const cTSCameraFloatVector *second)
{
    mZoomCurveA = *first;
    mZoomCurveB = *second;
}

// 0xb4b810 (ret 8): both lists in radians, as many as the first has (the second read by the same index).
void cTSCameraSmoothSims1Controller::SetZoomPitches(const cTSCameraFloatVector *degrees, const cTSCameraFloatVector *second)
{
    mZoomPitchesA.clear();
    mZoomPitchesB.clear();
    for (uint32_t i = 0; i < degrees->size(); ++i) {
        mZoomPitchesA.push_back(degrees->data()[i] * kDegreesToRadians);
        mZoomPitchesB.push_back(second->data()[i] * kDegreesToRadians);
    }
}

void cTSCameraSmoothSims1Controller::SetPitchSlope(float value) { mPitchSlope = value; } // 0xb4bb50
void cTSCameraSmoothSims1Controller::SetZoomScale(float value) { mZoomScale = value; }   // 0xb4bb70

void cTSCameraSmoothSims1Controller::SetHeadings(const cTSCameraFloatVector *headings) { mHeadings = *headings; } // 0xb4b800

// 0xb4b5b0 (ret 4): the index wrapped into the headings (when there are any).
void cTSCameraSmoothSims1Controller::SetHeadingIndex(int32_t index)
{
    mHeadingIndex = index;
    const uint32_t count = static_cast<uint32_t>(mHeadings.size());
    if (static_cast<int32_t>(count) > 0) {
        while (index < 0) {
            index += static_cast<int32_t>(count);
            mHeadingIndex = index;
        }
        while (count <= static_cast<uint32_t>(index)) {
            index -= static_cast<int32_t>(count);
            mHeadingIndex = index;
        }
    }
    mHeadingValid = false;
}

// 0xb4bb90 (ret 4): the step count, and the zoom's and the two smoothed values' steps.
void cTSCameraSmoothSims1Controller::SetSmoothing(int32_t steps)
{
    mSmoothing = steps;
    mZoom.mSteps = steps;
    mNearClip.mSteps = steps;
    mFarClip.mSteps = steps;
}

void cTSCameraSmoothSims1Controller::SetMoveSmoothing(int32_t steps) { mMove.mSteps = steps; } // 0xb4b950

// 0xb4b640 (ret 0x10): the four values, when a + c and b + d are both below 1 (otherwise nothing changes).
void cTSCameraSmoothSims1Controller::SetZoomRamp(float a, float b, float c, float d)
{
    if (a + c < 1.0f && b + d < 1.0f) {
        mZoomRamp.clear();
        mZoomRamp.push_back(a);
        mZoomRamp.push_back(b);
        mZoomRamp.push_back(c);
        mZoomRamp.push_back(d);
    }
}

// (PlaceFromViewer 0xb495b0, slot 15: cTSCameraSmoothSims1Motion.cpp.)

bool cTSCameraSmoothSims1Controller::GetFollowEnabled() { return mFollowEnabled; }               // 0xb4bcd0
bool cTSCameraSmoothSims1Controller::GetInterpolationEnabled() { return mInterpolationEnabled; } // 0xb46710

// 0xb4d140: where the zoom stands between the first level (0) and the last (1); 1 with no levels or a zero range, 0 before
// the first.
float cTSCameraSmoothSims1Controller::GetZoomFraction()
{
    if (!mZoomLevels.empty()) {
        const float first = mZoomLevels.front();
        const float last = mZoomLevels.back();
        const float range = std::fabs(first - last);
        if (range != 0.0f) {
            const float zoom = mZoom.mCurrent;
            if (first < zoom) return 0.0f;
            if (last > zoom) return 1.0f; // (a NaN zoom goes through to the fraction, as in the original)
            return 1.0f - (zoom - last) / range;
        }
    }
    return 1.0f;
}

// 0xb4d250 (ret 8): the last level and the first, when there are any.
bool cTSCameraSmoothSims1Controller::GetZoomRange(float *nearest, float *farthest)
{
    if (mZoomLevels.empty()) return false;
    *nearest = mZoomLevels.back();
    *farthest = mZoomLevels.front();
    return true;
}

uint32_t cTSCameraSmoothSims1Controller::GetZoomLevelCount() { return static_cast<uint32_t>(mZoomLevels.size()); } // 0xb49ae0
nGZCompGeom::Vec3 cTSCameraSmoothSims1Controller::GetTargetPoint() { return mPoint.mTarget; }  // 0xb46f30
nGZCompGeom::Vec3 cTSCameraSmoothSims1Controller::GetCurrentPoint() { return mPoint.mCurrent; } // 0xb46f00
float cTSCameraSmoothSims1Controller::GetMoveTarget() { return mMove.mTarget; }                // 0xb46f20
float cTSCameraSmoothSims1Controller::GetMoveCurrent() { return mMove.mCurrent; }              // 0xb46ee0
float cTSCameraSmoothSims1Controller::GetZoomCurrent() { return mZoom.mCurrent; }              // 0xb46ec0
float cTSCameraSmoothSims1Controller::GetNearClip() { return mNearClip.mCurrent; }             // 0xb46ef0
float cTSCameraSmoothSims1Controller::GetFarClip() { return mFarClip.mCurrent; }               // 0xb46ed0

// 0xb48090: the current camera saved into the first bookmark (own slot 6), which is answered.
const cTSCameraSims1Bookmark *cTSCameraSmoothSims1Controller::CaptureCurrentBookmark()
{
    CaptureBookmark(0);
    return &mBookmarks[0];
}

// 0xb4b900 (ret 4): the bookmark copied into the first, then restored from it (own slot 7).
void cTSCameraSmoothSims1Controller::RestoreBookmarkFrom(const cTSCameraSims1Bookmark *bookmark)
{
    mBookmarks[0] = *bookmark;
    RestoreBookmark(0);
}

// ---- the hooks' entry points ----

using A = cTSCameraSmoothSims1ControllerAdapters;

void *__fastcall A::Delete(void *face, void *, uint32_t flags)
{
    Self *const self = At(face, Self::kTemplateOffset);
    [[msvc::forceinline_calls]] self->cTSCameraSmoothSims1Controller::~cTSCameraSmoothSims1Controller();
    if (flags & 1) ::operator delete(self, sizeof(Self)); // sized, 0x47c, as the original
    return self; // the object's start, as the original leaves in eax
}

// 0xb46c10 (template + 0x10): the template's own slot 14 (the generic registry; the template's missing record).
nGZEvent::cEventAttribute *__fastcall A::TemplateGetEventAttribute(void *, void *, nGZEvent::cEventAttribute *out,
                                                                   uint32_t event)
{
    using Traits = cTSCameraGenericControllerBehaviorTraits;
    const auto found = Traits::Registry()->find(event);
    *out = found != Traits::Registry()->end() ? found->second : ts2_rva_1079b20;
    return out;
}

nGZEvent::cEventAttributeMap *__cdecl A::GenericRegistry() { return cTSCameraGenericControllerBehaviorTraits::Registry(); }

void __fastcall A::SetTargetPoint(Self *self, void *, const nGZCompGeom::Vec3 *point)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothSims1Controller::SetTargetPoint(point);
}

void __fastcall A::SnapToTargets(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothSims1Controller::SnapToTargets();
}

void __fastcall A::ZoomSegment(Self *self, void *, int32_t *lower, uint32_t *upper, float *t, float zoom)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothSims1Controller::ZoomSegment(lower, upper, t, zoom);
}

float __fastcall A::ClampToZoomRange(Self *self, void *, float zoom)
{
    [[msvc::forceinline_calls]] return self->cTSCameraSmoothSims1Controller::ClampToZoomRange(zoom);
}

bool __fastcall A::QueryInterface(void *face, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return FromMessage(face)->cTSCameraSmoothSims1Controller::QueryInterface(iid, out);
}

uint32_t __fastcall A::AddRef(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromMessage(face)->cTSCameraSmoothSims1Controller::AddRef();
}

uint32_t __fastcall A::Release(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromMessage(face)->cTSCameraSmoothSims1Controller::Release();
}

bool __fastcall A::DoMessage(void *face, void *, cGZMessage *message)
{
    [[msvc::forceinline_calls]] return FromMessage(face)->cTSCameraSmoothSims1Controller::DoMessage(message);
}

bool __fastcall A::DoMessage2(void *face, void *, void *message)
{
    [[msvc::forceinline_calls]] return At(face, Self::kMessage2Offset)->cTSCameraSmoothSims1Controller::DoMessage(message);
}

bool __fastcall A::OnQuery(void *face, void *, uint32_t type, uint32_t arg1, void *data)
{
    [[msvc::forceinline_calls]] return FromBehavior(face)->cTSCameraSmoothSims1Controller::OnQuery(type, arg1, data);
}

uint32_t __fastcall A::GetEventCount(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromBehavior(face)->cTSCameraSmoothSims1Controller::GetEventCount();
}

nGZEvent::cAttributeIDRange *__fastcall A::GetEventIds(void *face, void *, nGZEvent::cAttributeIDRange *out)
{
    [[msvc::forceinline_calls]] *out = FromBehavior(face)->cTSCameraSmoothSims1Controller::GetEventIds();
    return out;
}

nGZEvent::cEventAttribute *__fastcall A::GetEventAttribute(void *face, void *, nGZEvent::cEventAttribute *out, uint32_t event)
{
    [[msvc::forceinline_calls]] *out = FromBehavior(face)->cTSCameraSmoothSims1Controller::GetEventAttribute(event);
    return out;
}

bool __fastcall A::Init(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromGeneric(face)->cTSCameraSmoothSims1Controller::Init();
}

bool __fastcall A::Shutdown(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromGeneric(face)->cTSCameraSmoothSims1Controller::Shutdown();
}

void __fastcall A::CopyParams(void *face, void *, const void *source)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraSmoothSims1Controller::CopyParams(source);
}

void __fastcall A::EnableMessages(void *face, void *, bool enable, void *context)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraSmoothSims1Controller::EnableMessages(enable, context);
}

void __fastcall A::RegisterBindings(void *face, void *, cITSCameraBindingTable *table)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraSmoothSims1Controller::RegisterBindings(table);
}

void __fastcall A::UnidentifiedSlot6(void *face, void *, uint32_t a)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraSmoothSims1Controller::UnidentifiedSlot6(a);
}

void __fastcall A::Update(void *face, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer)
{
    FromGeneric(face)->cTSCameraSmoothSims1Controller::Update(ms, viewer); // too big to inline usefully
}

void __fastcall A::SetFollowEnabled(void *face, void *, bool enable)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::SetFollowEnabled(enable);
}

void __fastcall A::SetInterpolationEnabled(void *face, void *, bool enable)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::SetInterpolationEnabled(enable);
}

void __fastcall A::SetFollowTarget(void *face, void *, cIGZUnknown *object, const char *part, uint32_t id)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::SetFollowTarget(object, part, id);
}

void __fastcall A::SetFollowOffset(void *face, void *, const nGZCompGeom::Vec3 *offset)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::SetFollowOffset(offset);
}

void __fastcall A::SetZoomLevels(void *face, void *, const cTSCameraFloatVector *a, const cTSCameraFloatVector *b)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::SetZoomLevels(a, b);
}

void __fastcall A::SetZoomLevel(void *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::SetZoomLevel(index);
}

void __fastcall A::SetZoomCurves(void *face, void *, const cTSCameraFloatVector *a, const cTSCameraFloatVector *b)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::SetZoomCurves(a, b);
}

void __fastcall A::SetZoomPitches(void *face, void *, const cTSCameraFloatVector *a, const cTSCameraFloatVector *b)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::SetZoomPitches(a, b);
}

void __fastcall A::SetPitchSlope(void *face, void *, float value)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::SetPitchSlope(value);
}

void __fastcall A::SetZoomScale(void *face, void *, float value)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::SetZoomScale(value);
}

void __fastcall A::SetHeadings(void *face, void *, const cTSCameraFloatVector *headings)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::SetHeadings(headings);
}

void __fastcall A::SetHeadingIndex(void *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::SetHeadingIndex(index);
}

void __fastcall A::SetSmoothing(void *face, void *, int32_t steps)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::SetSmoothing(steps);
}

void __fastcall A::SetMoveSmoothing(void *face, void *, int32_t steps)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::SetMoveSmoothing(steps);
}

void __fastcall A::SetZoomRamp(void *face, void *, float a, float b, float c, float d)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::SetZoomRamp(a, b, c, d);
}

float __fastcall A::GetZoomFraction(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromSettings(face)->cTSCameraSmoothSims1Controller::GetZoomFraction();
}

bool __fastcall A::GetZoomRange(void *face, void *, float *nearest, float *farthest)
{
    [[msvc::forceinline_calls]] return FromSettings(face)->cTSCameraSmoothSims1Controller::GetZoomRange(nearest, farthest);
}

uint32_t __fastcall A::GetZoomLevelCount(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromSettings(face)->cTSCameraSmoothSims1Controller::GetZoomLevelCount();
}

nGZCompGeom::Vec3 *__fastcall A::GetTargetPoint(void *face, void *, nGZCompGeom::Vec3 *out)
{
    [[msvc::forceinline_calls]] *out = FromSettings(face)->cTSCameraSmoothSims1Controller::GetTargetPoint();
    return out;
}

nGZCompGeom::Vec3 *__fastcall A::GetCurrentPoint(void *face, void *, nGZCompGeom::Vec3 *out)
{
    [[msvc::forceinline_calls]] *out = FromSettings(face)->cTSCameraSmoothSims1Controller::GetCurrentPoint();
    return out;
}

float __fastcall A::FieldOfView(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromGeneric(face)->cTSCameraSmoothSims1Controller::FieldOfView();
}

bool __fastcall A::GetFollowEnabled(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromSettings(face)->cTSCameraSmoothSims1Controller::GetFollowEnabled();
}

bool __fastcall A::GetInterpolationEnabled(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromSettings(face)->cTSCameraSmoothSims1Controller::GetInterpolationEnabled();
}

float __fastcall A::GetMoveTarget(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromSettings(face)->cTSCameraSmoothSims1Controller::GetMoveTarget();
}

float __fastcall A::GetMoveCurrent(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromSettings(face)->cTSCameraSmoothSims1Controller::GetMoveCurrent();
}

float __fastcall A::GetZoomCurrent(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromSettings(face)->cTSCameraSmoothSims1Controller::GetZoomCurrent();
}

float __fastcall A::GetNearClip(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromSettings(face)->cTSCameraSmoothSims1Controller::GetNearClip();
}

float __fastcall A::GetFarClip(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromSettings(face)->cTSCameraSmoothSims1Controller::GetFarClip();
}

const cTSCameraSims1Bookmark *__fastcall A::CaptureCurrentBookmark(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromSettings(face)->cTSCameraSmoothSims1Controller::CaptureCurrentBookmark();
}

void __fastcall A::RestoreBookmarkFrom(void *face, void *, const cTSCameraSims1Bookmark *bookmark)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::RestoreBookmarkFrom(bookmark);
}

void __fastcall A::DestroyTemplatePart(void *self, void *)
{
    auto *const behavior = static_cast<cTSCameraGenericControllerBehavior *>(self);
    behavior->cTSCameraGenericControllerBehavior::~cAbstractBehaviorTypeST();
}
