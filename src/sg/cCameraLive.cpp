// nTSSG::cCameraLive as a whole class (lane 261124o). Layout, faces and hook decisions: src/sg/cCameraLive.h.
#include "sg/cCameraLive.h"

#include "compgeom/Linear3.h"
#include "game/game.h"
#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cInputDeviceMap.h" // cIInputDeviceMap, cMotionKey
#include "ifaces/FamilyAppSingleton.h" // TSGlobals's face: GetLiveHousehold
#include "ifaces/FamilyCurrentLot.h"   // GetGameStateController's face: the mode (GetGZCLSID)
#include "ifaces/FamilyLiveHousehold.h" // GetHouseholdFlag (zoom-on-entry check)
#include "ifaces/GscObjectTable.h"      // GetSelectedPerson, FindObjectByHandle
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIPartitionManager.h"
#include "ifaces/cITSSGSystem.h"
#include "misc/UtilitiesC.h"     // MessageIdSet
#include "rz/MiscHelpersB.h"     // MessageIdSet
#include "rz/ServiceGetters.h"   // CachedServiceGetter
#include "rz/Singleton_20ddfb.h" // RZFramework, ScopedRef, TSGlobals
#include "rz/StaticGetters2.h"   // GetCachedSingletonB, GetGameStateController
#include "sg/SGNodeInterfaces.h"    // cISceneNode::SceneRayCast
#include "sg/SgSystemService.h"       // ts2_rva_10cc458, ts2_rva_10cc460
#include "sg/cITSCameraControllerManager.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cQueryStrategyManager.h" // cIQueryStrategyManager
#include "sg/cSceneManager.h"         // cISceneManager
#include "simantics/SimGeometry.h"    // RotateByQuaternion
#include "ui/cTSMainToolbar.h"        // cITSMainToolbar (GetCachedSingletonB)
#include "world/WorldService.h"  // CachedWorldDB
#include "world/WorldTileMath.h" // FixedToPosition, PositionToTile
#include "world/cWorldDB.h"

#include <bit>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"

// 0x3582a0's hook target: our constructor's code (see the generic controller's note on /alternatename).
#pragma comment(linker, "/alternatename:_L261124o_nTSSG_cCameraLive_Constructor=??0cCameraLive@nTSSG@@QAE@XZ")

using nTSSG::cCameraLive;
using Sims1 = cTSCameraSmoothSims1Controller;
using nGZCompGeom::Vec3;

static_assert(sizeof(cCameraLive) == cCameraLive::kSize, "cCameraLive size (the deleting destructor frees 0x4d0)");
static_assert(offsetof(cCameraLive, mSampleCounter) == 0x448, "mSampleCounter");
static_assert(offsetof(cCameraLive, mCornerOffset) == 0x44c, "mCornerOffset");
static_assert(offsetof(cCameraLive, mCornerRatio) == 0x450, "mCornerRatio");
static_assert(offsetof(cCameraLive, mFloorRange) == 0x454, "mFloorRange");
static_assert(offsetof(cCameraLive, mFloorInnerRange) == 0x458, "mFloorInnerRange");
static_assert(offsetof(cCameraLive, mCacheA) == 0x45c, "mCacheA");
static_assert(offsetof(cCameraLive, mCacheB) == 0x46c, "mCacheB");
static_assert(offsetof(cCameraLive, mUnused47c) == 0x47c, "mUnused47c");
static_assert(offsetof(cCameraLive, mLiveMessageIds) == 0x480, "mLiveMessageIds");
static_assert(offsetof(cCameraLive, mEnteringLot) == 0x488, "mEnteringLot");
static_assert(offsetof(cCameraLive, mConstraints) == 0x489, "mConstraints");
static_assert(offsetof(cCameraLive, mPivotHeight) == 0x48c, "mPivotHeight");
static_assert(offsetof(cCameraLive, mConstraintWidth) == 0x490, "mConstraintWidth");
static_assert(offsetof(cCameraLive, mDefaultPitch) == 0x494, "mDefaultPitch");
static_assert(offsetof(cCameraLive, mZoomOnEntry) == 0x498, "mZoomOnEntry");

namespace {

constexpr float kNoFloor = -200.0f;  // the samples' "nothing hit" (bits 0xc3480000)
constexpr float kRayHeight = 200.0f; // where the rays start (0x43480000), and the clamp outside the neighbourhood
constexpr float kNeighborhoodCeiling = 10000.0f; // the clamp in the neighbourhood view (0x461c4000)
constexpr float kWheelNotch = 1.0f / 120.0f;      // one notch of the wheel's 120

// The game's mode (GetGameStateController's slot 5): the neighbourhood view and the lot view (the camera-man controllers).
constexpr uint32_t kModeNeighborhood = 0xabea28c7, kModeLot = 0x0bea28c2;
uint32_t GameMode() { return As<ifaces::FamilyCurrentLot>(GetGameStateController())->GetGZCLSID(); }

// The lot view (GetCachedSingletonB): the main toolbar. Its level is Level (26, set by SetLevel), its view View (28, set
// by SetView), its level view RotatesCameraSims1Way (35), its active lot's handle GetFollowedObject (43).
cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

// The zoom events RegisterBindings maps the wheel to (the Sims 1 controller's StartZoomMovement /
// ContinueZoomMovement records).
constexpr uint32_t kEventStartZoom = 0xbc17e412, kEventContinueZoom = 0x9c17e415;

// The application's settings (the property manager service, src/gz/cGZPropertyManager.h), as its string-keyed set.
constexpr uint32_t kSettingsId = 0x0ac1887e, kSettingsIid = 0x4bb0d269;
void GetSettings(ScopedRef *settings)
{
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kSettingsId, kSettingsIid, &settings->mObject);
}

// The scene graph system (service 0x9a353ce8): the cell 0x10cc460 holds its scene manager, filled once.
constexpr uint32_t kSceneServiceId = 0x9a353ce8, kSceneServiceIid = 0xfa353cdb;
nTSSG::cISceneManager *SceneManager()
{
    void *&cell = ts2_rva_10cc460;
    if (!cell) {
        ScopedRef held{nullptr};
        if (cIGZFrameWork *const framework = RZFramework())
            framework->GetSystemService(kSceneServiceId, kSceneServiceIid, &held.mObject);
        // ORIGINAL-BUG: 0x358c60 asks the service without a null check (the service is always registered).
        cell = As<ifaces::cITSSGSystem>(held.mObject)->GetSceneManager();
        held.ReleaseObject();
    }
    return static_cast<nTSSG::cISceneManager *>(cell);
}

} // namespace

// ---- construction ----

// 0x3582a0: the Sims 1 controller, then the samples' defaults, the four message ids (in this order) and every corner
// sample cleared. mPivotHeight and mUnused47c are left as they are (Reset sets the height).
cCameraLive::cCameraLive()
    : mSampleCounter(0), mCornerOffset(0.5f), mCornerRatio(0.5f), mFloorRange(6.0f), mFloorInnerRange(2.0f),
      mEnteringLot(false), mConstraints(false), mConstraintWidth(0.0f), mDefaultPitch(0.15f), mZoomOnEntry(false)
{
    mLiveMessageIds.insert(kMessageZoomOnEntry);
    mLiveMessageIds.insert(kMessageEnteringLot);
    mLiveMessageIds.insert(kMessageEnteredLot);
    mLiveMessageIds.insert(kMessageUnused);
    for (int i = 0; i < kCacheSize; ++i) {
        mCacheA[i] = kNoFloor;
        mCacheB[i] = kNoFloor;
    }
}

// Inlined into 0x358520: the set freed, then the Sims 1 controller's destructor.
cCameraLive::~cCameraLive() = default;

// 0x358b00: a new object (the library's operator new; null when it fails), answered as the message face.
cIGZMessageTarget2 *__cdecl cCameraLive::Create()
{
    cCameraLive *const object = new (std::nothrow) cCameraLive;
    if (!object) return nullptr;
    return static_cast<cIGZMessageTarget2 *>(object);
}

// ---- own slots ----

// 0x359ac0: the point kept inside the lot's bounds less the constraint width (each axis: the low bound, then the high
// one, so a lot narrower than twice the width ends on the high bound), then the Sims 1 controller's SetTargetPoint.
void cCameraLive::SetTargetPoint(const Vec3 *point)
{
    Vec3 p = *point;
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    const float loX = world->GetMinXF() + mConstraintWidth;
    const float hiX = world->GetMaxXF() - mConstraintWidth;
    if (p.x < loX) p.x = loX;
    if (hiX < p.x) p.x = hiX;
    const float loY = world->GetMinYF() + mConstraintWidth;
    const float hiY = world->GetMaxYF() - mConstraintWidth;
    if (p.y < loY) p.y = loY;
    if (hiY < p.y) p.y = hiY;
    Sims1::SetTargetPoint(&p);
}

// 0x3595e0: the Sims 1 controller's bookmark, then (when it is valid) the lot view's level (Level) and its view
// (View), -1 without a lot view.
void cCameraLive::CaptureBookmark(uint32_t index)
{
    if (index >= kBookmarks) return;
    Sims1::CaptureBookmark(index);
    cTSCameraSims1Bookmark &bookmark = mBookmarks[index];
    if (!bookmark.mValid) return;
    bookmark.mLevel = -1;
    bookmark.mView = -1;
    if (cITSMainToolbar *const lotView = Toolbar()) {
        bookmark.mLevel = lotView->Level();
        bookmark.mView = lotView->View();
    }
}

// 0x359590: the Sims 1 controller's restore, then the level and view put back when the bookmark is valid, there is a
// lot view and neither is negative.
void cCameraLive::RestoreBookmark(uint32_t index)
{
    if (index >= kBookmarks) return;
    Sims1::RestoreBookmark(index);
    const cTSCameraSims1Bookmark &bookmark = mBookmarks[index];
    if (!bookmark.mValid) return;
    cITSMainToolbar *const lotView = Toolbar();
    if (lotView && bookmark.mLevel >= 0 && bookmark.mView >= 0) {
        lotView->SetLevel(static_cast<uint32_t>(bookmark.mLevel));
        lotView->SetView(static_cast<uint32_t>(bookmark.mView));
    }
}

// 0x3585c0: with the constraints on, the point's height becomes the floor under it scaled by how far in the zoom is
// (1 at the nearest level, 0 at the farthest; 0 when the levels span under 0.001). Then the eye's pose at the zoom's
// target and the near-clip point straight ahead of it (the y axis turned by the orientation, the near clip's target
// away): when the floor there is above that point, the height is raised by the difference.
void cCameraLive::UnidentifiedSlot12()
{
    if (!mConstraints) return;
    const float x = mPoint.mTarget.x, y = mPoint.mTarget.y;
    const float floor = SampleFloorHeight(x, y, mCacheA);
    const float zoom = mZoom.mTarget;
    const float nearest = mZoomLevels.back(), farthest = mZoomLevels.front();
    const float atLeast = nearest > zoom ? nearest : zoom; // (ordered as the original's maxss / minss: a NaN goes through)
    const float clamped = farthest < atLeast ? farthest : atLeast;
    float fraction = 0.0f;
    if (0.001f <= farthest - nearest) fraction = 1.0f - (clamped - nearest) / (farthest - nearest);
    float z = fraction * floor;
    mPoint.SetTarget(Vec3{x, y, z});

    Vec3 eye{};
    math::Quaternion orientation;
    ComputePose(&eye, &orientation, zoom, false);
    Vec3 ahead{0.0f, 1.0f, 0.0f};
    simgeom::RotateByQuaternion(&ahead.x, &orientation.x);
    const float distance = mNearClip.mTarget;
    const Vec3 clip{ahead.x * distance + eye.x, ahead.y * distance + eye.y, ahead.z * distance + eye.z};
    const float clipFloor = SampleFloorHeight(clip.x, clip.y, mCacheB);
    const float delta = clip.z - z;
    if (clipFloor > clip.z - delta) z = z + ((clipFloor - clip.z) + delta);
    mPoint.SetTarget(Vec3{x, y, z});
}

// ---- cIGZUnknown ----

// 0x359490 (shared with the neighbourhood camera).
bool cCameraLive::QueryInterface(uint32_t iid, void **out) { return nTSSG::QueryMessageFace(this, iid, out); }

// 0x359490: the message face for 0x452294aa (counted on the template), else the Sims 1 controller's answer.
bool nTSSG::QueryMessageFace(cTSCameraSmoothSims1Controller *self, uint32_t iid, void **out)
{
    if (iid != cTSCameraSmoothSims1Controller::kIidMessage2)
        return self->cTSCameraSmoothSims1Controller::QueryInterface(iid, out);
    *out = static_cast<cIGZMessageTarget2 *>(self);
    self->AddRef();
    return true;
}

// ---- cIAbstractBehavior ----

// 0x358bb0: while the lot view's RotatesCameraSims1Way answers false (its level view off), the two rotation events trade places.
bool cCameraLive::OnQuery(uint32_t type, uint32_t arg1, void *data)
{
    if (type == kEventRotateB) {
        cITSMainToolbar *const lotView = Toolbar();
        if (lotView && !lotView->RotatesCameraSims1Way()) type = kEventRotateA;
    } else if (type == kEventRotateA) {
        cITSMainToolbar *const lotView = Toolbar();
        if (lotView && !lotView->RotatesCameraSims1Way()) return Sims1::OnQuery(kEventRotateB, arg1, data);
    }
    return Sims1::OnQuery(type, arg1, data);
}

// ---- cIGZMessageTarget2 ----

// 0x358870: the live messages, then the Sims 1 controller's DoMessage (its answer returned). The two rotation messages
// are passed as each other while the lot view's level view is off (the type put back after). 0x0ca8d3f3 activates the
// neighbourhood camera man in the neighbourhood view, the lot's (after the lot view's ShowLivePicture(0)) in the lot view.
bool cCameraLive::DoMessage(void *data)
{
    auto *const message = static_cast<cIGZMessage2Standard *>(data);
    const uint32_t type = message->GetType();
    const auto swapped = [&](uint32_t as) -> int {
        cITSMainToolbar *const lotView = Toolbar();
        if (!lotView || lotView->RotatesCameraSims1Way()) return -1;
        message->SetType(as);
        const bool answer = Sims1::DoMessage(data);
        message->SetType(type);
        return answer ? 1 : 0;
    };
    switch (type) {
    case kMessageEnteredLot:
        mEnteringLot = false;
        break;
    case kMessageEnteringLot:
        mEnteringLot = true;
        break;
    case kMessageRotateLeft:
        if (const int answer = swapped(kMessageRotateRight); answer >= 0) return answer != 0;
        break;
    case kMessageRotateRight:
        if (const int answer = swapped(kMessageRotateLeft); answer >= 0) return answer != 0;
        break;
    case kMessageHandOver: {
        // ORIGINAL-BUG: the manager is used without a null check (it is set before any message arrives).
        auto *const manager = static_cast<cITSCameraControllerManager *>(mManager.p);
        if (GameMode() == kModeNeighborhood) {
            manager->ActivateController("CameraManNH");
        } else if (GameMode() == kModeLot) {
            if (cITSMainToolbar *const lotView = Toolbar()) lotView->ShowLivePicture(0);
            manager->ActivateController("CameraMan");
        }
        break;
    }
    case kMessageUnused:
        message->GetData1();
        break;
    case kMessageZoomOnEntry:
        if (message->HasData1()) mZoomOnEntry = message->GetData1() != 0;
        break;
    default:
        break;
    }
    return Sims1::DoMessage(data);
}

// ---- cITSCameraGenericController ----

// 0x3592d0: the Sims 1 controller's Init (false stops here), the hand-over message added, then every live message
// registered with the message face.
bool cCameraLive::Init()
{
    if (!Sims1::Init()) return false;
    AddMessageId(kMessageHandOver);
    mLiveMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return true;
}

// 0x359fb0: the live messages removed from the message face, then the Sims 1 controller's Shutdown.
bool cCameraLive::Shutdown()
{
    mLiveMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return Sims1::Shutdown();
}

// 0x359cb0: the Sims 1 controller's parameters, then the live ones when given (the pivot height also as the follow
// offset's height).
void cCameraLive::CopyParams(const void *source)
{
    Sims1::CopyParams(source);
    const auto get = [this](const char *name, float *value) { GetParam(name, reinterpret_cast<uint32_t *>(value)); };
    if (HasParam("pivotheightabovefloor")) {
        get("pivotheightabovefloor", &mPivotHeight);
        const Vec3 offset{0.0f, 0.0f, mPivotHeight};
        SetFollowOffset(&offset);
    }
    if (HasParam("constraintwidth")) get("constraintwidth", &mConstraintWidth);
    if (HasParam("defaultcamerapitch")) get("defaultcamerapitch", &mDefaultPitch);
    if (HasParam("cornersampleoffset")) get("cornersampleoffset", &mCornerOffset);
    if (HasParam("cornersampleratio")) get("cornersampleratio", &mCornerRatio);
    if (HasParam("floorheightsamplerange")) get("floorheightsamplerange", &mFloorRange);
    if (HasParam("floorheightsampleinnerrange")) get("floorheightsampleinnerrange", &mFloorInnerRange);
}

// 0x359660: the Sims 1 controller's EnableMessages; enabling, the settings' liveCameraConstraints read, then:
//  - outside a lot's entry: the state taken over from the active controller when it is the build or live camera (its
//    Sims 1 interface, own slot 8), placed from the viewer when it is the camera man, then every value at its target;
//  - entering a lot: no lot, the first zoom level; a lot whose slot 8's slot 188 answers true: the point on its cell (at
//    its level), snapped, and with more than two zoom levels the second-nearest level, zoomed in there when message
//    0xedd1b554 asked for it and the live household's slot 15 (0x2d) answers non-zero (else the zoom's current
//    value at the farthest level), and the pitch blend snapped to the default pitch.
void cCameraLive::EnableMessages(bool enable, void *context)
{
    Sims1::EnableMessages(enable, context);
    if (!enable) return;
    ScopedRef settings{nullptr};
    GetSettings(&settings);
    gz::AnyBoolean constraints(1);
    {
        GZServiceString key("liveCameraConstraints");
        // ORIGINAL-BUG: 0x359660 reads the settings without a null check (the property manager is always registered).
        static_cast<cIGZPropertySetString *>(settings.mObject)->GetPropertyValue(&key, static_cast<cIGZAny *>(&constraints));
    }
    mConstraints = constraints.mValue != 0;
    if (!mEnteringLot) {
        auto *const manager = static_cast<cITSCameraControllerManager *>(mManager.p);
        const char *name = nullptr;
        if (context && manager && manager->GetPreviousController() &&
            (name = manager->GetPreviousController()->GetName()) != nullptr) {
            if (!_stricmp(name, "Build") || !_stricmp(name, "Live")) {
                cITSCameraSmoothSims1Controller *other = nullptr;
                cITSCameraGenericController *const previous = manager->GetPreviousController();
                if (previous->QueryInterface(cITSCameraSmoothSims1Controller::kIid, reinterpret_cast<void **>(&other)))
                    CopyStateFrom(reinterpret_cast<cTSCameraGenericController *>(other));
                if (other) other->Release();
            } else if (!_stricmp(name, "CameraMan")) {
                PlaceFromViewer(static_cast<nGZSceneGraph::cIViewerRefNode *>(context));
            }
        }
        SnapToTargets();
        mHeadingValid = true;
    } else if (ifaces::GscObjectTable *const lots = TSGlobals()->GetObjectTable()) {
        void *const lot = lots->GetSelectedPerson();  // the selected Sim
        if (!lot) {
            SetZoomLevel(0);
        } else if (As<ifaces::cITSPerson>(lot)->GetSimObject()->IsAvailable() != 0) {
            auto *const lotA = As<ifaces::cITSPerson>(lot)->GetSimObject();
            auto *const lotB = As<ifaces::cITSPerson>(lot)->GetSimObject();
            const int32_t level = lotA->GetCategory();
            const int32_t *const cell = reinterpret_cast<const int32_t *>(lotB->GetFixedPosition());
            float position[3];
            worldmath::FixedToPosition(position, cell, level);
            SetTargetPoint(reinterpret_cast<const Vec3 *>(position));
            SnapToTargets();
            const size_t levels = mZoomLevels.size();
            if (levels > 2) {
                SetZoomLevel(static_cast<int32_t>(levels - 2));
                ifaces::FamilyAppSingleton *game = nullptr;
                if (mZoomOnEntry && (game = As<ifaces::FamilyAppSingleton>(TSGlobals())) != nullptr &&
                    game->GetLiveHousehold() && game->GetLiveHousehold()->GetHouseholdFlag(0x2d) != 0) {
                    mZoom.SetTarget(ClampToZoomRange(mZoomLevels[levels - 2]));
                    SnapToTargets();
                } else {
                    mZoom.mCurrent = mZoomLevels[0];
                }
                mPitchBlend.Snap(mDefaultPitch);
            }
        }
    }
    settings.ReleaseObject();
}

// 0x359520: the Sims 1 controller's Reset, then the sampling defaults, every corner sample cleared and the pivot height.
void cCameraLive::Reset()
{
    Sims1::Reset();
    mCornerOffset = 0.5f;
    mCornerRatio = 0.5f;
    mFloorRange = 6.0f;
    mFloorInnerRange = 2.0f;
    for (int i = 0; i < kCacheSize; ++i) {
        mCacheA[i] = kNoFloor;
        mCacheB[i] = kNoFloor;
    }
    mPivotHeight = 1.2f;
}

// 0x359370: the Sims 1 controller's PlaceOnScene; then, on a node and not yet placed, the point set to half the lot's
// width and depth (measured from 0, not the bounds' centre: the lots' bounds start at 0).
void cCameraLive::PlaceOnScene(nGZSceneGraph::cICompositionTreeNode *node)
{
    Sims1::PlaceOnScene(node);
    if (!node || mPlaced) return;
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    const float maxX = world->GetMaxXF();
    const float minX = world->GetMinXF();
    const float maxY = world->GetMaxYF();
    const float minY = world->GetMinYF();
    const Vec3 point{(maxX - minX) * 0.5f, (maxY - minY) * 0.5f, 0.0f};
    SetTargetPoint(&point);
}

// 0x35a030: while following, the lot view's level kept on the active lot's top level: when they differ, the level is
// moved to the top when the partitions' GetRoomAtPosition answers non-zero for the lot's position (its slot 42, one
// argument, a 12-byte scratch) or the view is below the top, and following set again. Then the Sims 1
// controller's Update.
void cCameraLive::Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer)
{
    if (GetFollowEnabled()) {
        ifaces::GscObjectTable *const lots = TSGlobals()->GetObjectTable();
        cITSMainToolbar *lotView = nullptr;
        if (lots && (lotView = Toolbar()) != nullptr) {
            cIGZUnknown *const lot = static_cast<cIGZUnknown *>(lots->FindObjectByHandle(lotView->GetFollowedObject()));
            if (lot) lot->AddRef();
            if (lot) {
                const int32_t current = lotView->Level();
                const int32_t top = As<ifaces::cITSPerson>(lot)->GetSimObject()->GetCategory() - 1;
                if (top != current) {
                    auto *const lotData = As<ifaces::cITSPerson>(lot)->GetSimObject();
                    auto *const partitions = As<ifaces::cIPartitionManager>(worldsvc::CachedWorldDB()->GetPartitions());
                    uint8_t scratch[12];
                    void *const position = lotData->GetDefinitionKey(scratch);
                    const int16_t answer = static_cast<int16_t>(partitions->GetRoomAtPosition(position, 0, 0));
                    if (answer != 0 || current < top) lotView->SetLevel(static_cast<uint32_t>(top));
                    SetFollowEnabled(true);
                }
            }
            if (lot) lot->Release();
        }
    }
    Sims1::Update(ms, viewer);
}

// 0x358a50: the wheel's two phases under each of the eight modifier sets mapped to the zoom events, one notch's scale
// (the Sims 1 controller's own bindings are not made).
void cCameraLive::RegisterBindings(cITSCameraBindingTable *table) { nTSSG::MapWheelToZoomEvents(table); }

void nTSSG::MapWheelToZoomEvents(cITSCameraBindingTable *table)
{
    auto *const map = reinterpret_cast<nGZEvent::cIInputDeviceMap *>(table);
    for (uint32_t modifiers = 0; modifiers < 8; ++modifiers) {
        map->MapMotionKey(nGZEvent::cMotionKey{4, 1, modifiers, kWheelNotch, 4 + (1 + modifiers * 4) * 9}, kEventStartZoom);
        map->MapMotionKey(nGZEvent::cMotionKey{4, 2, modifiers, kWheelNotch, 4 + (2 + modifiers * 4) * 9},
                          kEventContinueZoom);
    }
}

// 0x358c60: the floor height at (x, y).
//  1. The scene's ray straight down from 200: the hit's height, or -200.
//  2. One corner of the square `corner offset` around the point (the four in turn: -x-y, +x-y, +x+y, -x+y), its segment
//     from 200 down to that height cast into `cache` (-200 when it hits nothing); the height raised to each of the four
//     cached samples times the corner ratio.
//  3. Clamped to [-200, 200] (to 10000 above in the neighbourhood view).
//  4. Raised to the highest floor (faded linearly to 0 between the inner range and the range) of the world's interior
//     tiles within the sample range of the point's tile, at the lot view's level or the nearest floored level below.
// Narrowing: the original passes the tile keys' fourth word with stale low bytes (of the last ray's t for the interior
// test and the floor walk, of the distance for the elevation); the world reads only x, y and the level, so ours are 0.
float cCameraLive::SampleFloorHeight(float x, float y, float *cache)
{
    using nGZSceneGraph::cINearerIntersectionQueryStrategy;
    using nGZSceneGraph::cISceneNode;
    cISceneNode *const scene = SceneManager()->GetScene();
    auto *const strategies = static_cast<nTSSG::cIQueryStrategyManager *>(
        As<ifaces::cITSSGSystem>(CachedServiceGetter<ts2_rva_10cc458, kSceneServiceId, kSceneServiceIid>())
            ->GetQueryStrategyManager());
    cINearerIntersectionQueryStrategy *const visitor = strategies->GetNearer5400000();
    if (!scene) return 0.0f;

    const nGZCompGeom::cRay3 ray(Vec3{x, y, kRayHeight}, Vec3{0.0f, 0.0f, -1.0f});
    float t = FLT_MAX;
    float best = kNoFloor;
    if (scene->SceneRayCast(&t, visitor, const_cast<nGZCompGeom::cRay3 *>(&ray)))
        best = const_cast<nGZCompGeom::cRay3 &>(ray).PointAt(t).z;

    const uint32_t corner = mSampleCounter & 3;
    ++mSampleCounter;
    const float o = mCornerOffset;
    float cx = x, cy = y;
    switch (corner) {
    case 0: cx = x - o; cy = y - o; break;
    case 1: cx = o + x; cy = y - o; break;
    case 2: cx = o + x; cy = o + y; break;
    default: cx = x - o; cy = o + y; break;
    }
    nGZCompGeom::cSegment3 segment(Vec3{cx, cy, kRayHeight}, Vec3{cx, cy, best});
    t = FLT_MAX;
    cache[corner] = kNoFloor;
    if (scene->SceneRayCast(&t, visitor, &segment)) cache[corner] = segment.PointAt(t).z;
    const float ratio = mCornerRatio;
    for (int i = 0; i < kCacheSize; ++i) {
        const float sample = ratio * cache[i];
        if (!(best > sample)) best = sample; // maxss best, sample: a NaN height takes the sample, a NaN sample sticks
    }

    const uint32_t mode = GameMode();
    const float ceiling = mode == kModeNeighborhood ? kNeighborhoodCeiling : kRayHeight;
    if (kNoFloor > best) best = kNoFloor;
    else if (best > ceiling) best = ceiling; // (a NaN passes both)

    cITSMainToolbar *const lotView = Toolbar();
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (lotView && world) {
        const int32_t level = lotView->Level();
        const float position[3] = {x, y, std::bit_cast<float>(level)};
        int32_t tile[3];
        worldmath::PositionToTile(tile, position);
        // The range rounded to the nearest whole tile count (halves down), through the float 1.5 * 2^23 trick.
        const float rounded = (mFloorRange + 0.5f) + 12582912.0f;
        int32_t reach = std::bit_cast<int32_t>(rounded) - 0x4b400000;
        if (static_cast<float>(reach - 1) == mFloorRange) --reach;
        for (int32_t ty = tile[1] - reach; ty <= tile[1] + reach; ++ty) {
            for (int32_t tx = tile[0] - reach; tx <= tile[0] + reach; ++tx) {
                const float dy = static_cast<float>(ty - tile[1]);
                const float dx = static_cast<float>(tx - tile[0]);
                const float d = static_cast<float>(std::sqrt(static_cast<double>(dy * dy + dx * dx)));
                if (!(d < mFloorRange)) continue;
                nTSWorld::WorldTile key{};
                key.x = tx;
                key.y = ty;
                key.level = level;
                if (!world->IsInterior(&key) || !(world->GetMinLevel() <= key.level)) continue;
                constexpr uint32_t kAllFloorSides = 0xf;
                do {
                    if (world->HasAnyFloor(&key, kAllFloorSides, true)) {
                        nTSWorld::WorldTile at{};
                        at.x = key.x;
                        at.y = key.y;
                        at.level = key.level;
                        float h = world->GetElevation(&at);
                        if (mFloorInnerRange < d)
                            h = (1.0f - (d - mFloorInnerRange) / (mFloorRange - mFloorInnerRange)) * h;
                        if (h > best) best = h; // maxss h, best: a NaN either way keeps the height
                        break;
                    }
                    --key.level;
                } while (world->GetMinLevel() <= key.level);
            }
        }
    }
    return best;
}

// ---- the hooks' entry points ----

using A = cCameraLiveAdapters;

void *__fastcall A::Delete(void *face, void *, uint32_t flags)
{
    Self *const self = At(face, Self::kTemplateOffset);
    [[msvc::forceinline_calls]] self->nTSSG::cCameraLive::~cCameraLive();
    if (flags & 1) ::operator delete(self, sizeof(Self)); // sized, 0x4d0, as the original
    return self;
}

void __fastcall A::SetTargetPoint(Self *self, void *, const Vec3 *point)
{
    [[msvc::forceinline_calls]] self->nTSSG::cCameraLive::SetTargetPoint(point);
}

void __fastcall A::CaptureBookmark(Self *self, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] self->nTSSG::cCameraLive::CaptureBookmark(index);
}

void __fastcall A::RestoreBookmark(Self *self, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] self->nTSSG::cCameraLive::RestoreBookmark(index);
}

void __fastcall A::UnidentifiedSlot12(Self *self, void *) { [[msvc::forceinline_calls]] self->nTSSG::cCameraLive::UnidentifiedSlot12(); }

float __fastcall A::SampleFloorHeight(Self *self, void *, float x, float y, float *cache)
{
    return self->SampleFloorHeight(x, y, cache);
}

bool __fastcall A::QueryInterface(void *face, void *, uint32_t iid, void **out)
{
    auto *const self = static_cast<cTSCameraSmoothSims1Controller *>(static_cast<cIGZMessageTarget *>(face));
    [[msvc::forceinline_calls]] return nTSSG::QueryMessageFace(self, iid, out);
}

void __fastcall A::RegisterBindings(void *, void *, cITSCameraBindingTable *table)
{
    [[msvc::forceinline_calls]] nTSSG::MapWheelToZoomEvents(table);
}

bool __fastcall A::OnQuery(void *face, void *, uint32_t type, uint32_t arg1, void *data)
{
    [[msvc::forceinline_calls]] return At(face, Self::kBehaviorOffset)->nTSSG::cCameraLive::OnQuery(type, arg1, data);
}

bool __fastcall A::DoMessage2(void *face, void *, void *message)
{
    [[msvc::forceinline_calls]] return At(face, Self::kMessage2Offset)->nTSSG::cCameraLive::DoMessage(message);
}

bool __fastcall A::Init(void *face, void *)
{
    [[msvc::forceinline_calls]] return At(face, Self::kGenericOffset)->nTSSG::cCameraLive::Init();
}

bool __fastcall A::Shutdown(void *face, void *)
{
    [[msvc::forceinline_calls]] return At(face, Self::kGenericOffset)->nTSSG::cCameraLive::Shutdown();
}

void __fastcall A::CopyParams(void *face, void *, const void *source)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->nTSSG::cCameraLive::CopyParams(source);
}

void __fastcall A::EnableMessages(void *face, void *, bool enable, void *context)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->nTSSG::cCameraLive::EnableMessages(enable, context);
}

void __fastcall A::Reset(void *face, void *)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->nTSSG::cCameraLive::Reset();
}

void __fastcall A::PlaceOnScene(void *face, void *, nGZSceneGraph::cICompositionTreeNode *node)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->nTSSG::cCameraLive::PlaceOnScene(node);
}

void __fastcall A::Update(void *face, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->nTSSG::cCameraLive::Update(ms, viewer);
}
