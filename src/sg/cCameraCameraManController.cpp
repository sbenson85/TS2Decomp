// nTSSG::cCameraCameraManController as a whole class (lane 261125b). Layout, faces and hook decisions:
// src/sg/cCameraCameraManController.h.
#include "sg/cCameraCameraManController.h"

#include "compgeom/ConvexMath.h" // MulS, AddS: the SSE operations in operand order
#include "compgeom/Linear3.h"
#include "compgeom/LookMatrix.h"
#include "compgeom/Matrix4.h" // EulerAnglesToMatrix3
#include "game/game.h"
#include "game/original.h"
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cITSGlobals.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborhood.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"   // CachedServiceGetter
#include "rz/Singleton_20ddfb.h" // RZFramework, ScopedRef, TSGlobals
#include "rz/StaticGetters2.h"   // GetCachedSingletonB, GetGameStateController
#include "rz/cRZMessage2Standard.h"
#include "sg/SGNodeInterfaces.h" // cISceneNode::SceneRayCast
#include "sg/SgSystemService.h" // ts2_rva_10cc460
#include "sg/cITSCameraControllerManager.h"
#include "sg/cQueryStrategyManager.h"
#include "sg/cSceneManager.h"
#include "sg/cTSCameraSmoothSims1Controller.h" // cITSCameraSmoothSims1Controller::kIid
#include "simantics/SimGeometry.h"             // RotateByQuaternion
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIServiceManager.h"
#include "world/WorldService.h"  // CachedWorldDB
#include "world/WorldTileMath.h" // PositionToTile
#include "world/cWorldDB.h"

#include <bit>
#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <new>
#include "ifaces/cITSSGSystem.h"

// 0x35c7e0's hook target: our constructor's code (see the generic controller's note on /alternatename).
#pragma comment(linker,                                                                                                \
                "/alternatename:_L261125b_nTSSG_cCameraCameraManController_Constructor=??0cCameraCameraManController@nTSSG@@QAE@XZ")

using nTSSG::cCameraCameraManController;
using FP = cTSCameraSmoothFirstPersonController;
using nGZCompGeom::Vec3;

static_assert(sizeof(cCameraCameraManController) == cCameraCameraManController::kSize,
              "cCameraCameraManController size (the deleting destructor frees 0x35c)");
static_assert(offsetof(cCameraCameraManController, mAccelerator) == 0x2c8, "mAccelerator");
static_assert(offsetof(cCameraCameraManController, mMinHeight) == 0x2cc, "mMinHeight");
static_assert(offsetof(cCameraCameraManController, mMaxHeight) == 0x2d0, "mMaxHeight");
static_assert(offsetof(cCameraCameraManController, mCentre) == 0x2d4, "mCentre");
static_assert(offsetof(cCameraCameraManController, mTracking) == 0x2e0, "mTracking");
static_assert(offsetof(cCameraCameraManController, mSpeed) == 0x2e4, "mSpeed");
static_assert(offsetof(cCameraCameraManController, mTickLimit) == 0x2e8, "mTickLimit");
static_assert(offsetof(cCameraCameraManController, mConstraintWidth) == 0x2ec, "mConstraintWidth");
static_assert(offsetof(cCameraCameraManController, mProbeCounter) == 0x2f0, "mProbeCounter");
static_assert(offsetof(cCameraCameraManController, mCacheA) == 0x2f4, "mCacheA");
static_assert(offsetof(cCameraCameraManController, mCacheB) == 0x304, "mCacheB");
static_assert(offsetof(cCameraCameraManController, mControllerName) == 0x314, "mControllerName");

namespace {

constexpr float kNoFloor = -200.0f;  // the samples' "nothing hit" (bits 0xc3480000)
constexpr float kRayHeight = 200.0f; // where the rays start (0x43480000), and the clamp outside the neighbourhood
constexpr float kNeighborhoodCeiling = 10000.0f; // the clamp in the neighbourhood view (0x461c4000)
constexpr float kCornerOffset = 0.5f;            // the corner samples' distance from the point (and their weight)
constexpr float kDegreesToRadians = 0.017453292f;
constexpr uint32_t kAllFloors = 0xf;          // HasAnyFloor's mask: every floor kind
// The accelerator service (the UI service manager's GetService6): a table found by id comes back counted.
class cITSUIAcceleratorTables : public cIGZUnknown {
public:
    virtual bool FindAccelerator(uint32_t id, cIGZUnknown **table) = 0; // slot 3
    virtual void PushAccelerator(cIGZUnknown *table, uint32_t active) = 0; // slot 4
    virtual void RemoveAccelerator(cIGZUnknown *table) = 0;               // slot 5
};

// The game state controller's active mode (slot 5).
class cITSGameStateMode : public padslots::PadAfter<cIGZUnknown, 2> {
public:
    virtual uint32_t GetModeId() = 0; // slot 5
};

uint32_t Mode() { return static_cast<cITSGameStateMode *>(GetGameStateController())->GetModeId(); }

// The lot view (null outside a lot).
cITSMainToolbar *LotView() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

// The scene graph system (service 0x9a353ce8): the cell 0x10cc460 holds its scene manager, filled once.
constexpr uint32_t kSceneServiceId = 0x9a353ce8, kSceneServiceIid = 0xfa353cdb;
nTSSG::cISceneManager *SceneHolder()
{
    void **const cell = &ts2_rva_10cc460;
    if (!*cell) {
        ScopedRef held{nullptr};
        if (cIGZFrameWork *const framework = RZFramework())
            framework->GetSystemService(kSceneServiceId, kSceneServiceIid, &held.mObject);
        // ORIGINAL-BUG: 0x35d260 calls the service's slot 33 without a null check (the service is always registered).
        *cell = As<ifaces::cITSSGSystem>(held.mObject)->GetSceneManager();
        held.ReleaseObject();
    }
    return static_cast<nTSSG::cISceneManager *>(*cell);
}
// The scene graph system itself (the cell 0x10cc458).
ifaces::cITSSGSystem *SceneSystem()
{
    return As<ifaces::cITSSGSystem>(CachedServiceGetter<ts2_rva_10cc458, kSceneServiceId, kSceneServiceIid>());
}
nTSSG::cIQueryStrategyManager *QueryStrategies()
{
    return static_cast<nTSSG::cIQueryStrategyManager *>(SceneSystem()->GetQueryStrategyManager());
}

// The UI service manager (fetched each time, released by the caller).
void GetUIServices(ScopedRef *services)
{
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(cTSUIServiceManager::kServiceId, cITSUIServiceManager::kIid, &services->mObject);
}

// The math helpers (nGZCompGeom, __cdecl).
// 0x1a7400: a rotation matrix's three Euler angles (ours).
void MatrixAngles(float *angles, const float *matrix) { nGZCompGeom::Matrix3ToEulerAngles(angles, matrix); }
// 0x1a77c0: a rotation quaternion's three Euler angles (ours).
void QuaternionAngles(float *angles, const math::Quaternion *rotation)
{
    nGZCompGeom::QuaternionToEulerAngles(angles, &rotation->x);
}

constexpr Vec3 kUp{0.0f, 0.0f, 1.0f}; // the image's 0x1007088

} // namespace

// ---- construction ----

// 0x35c7e0: the first-person controller, no accelerator table, the corner counter 0, the name empty and every corner
// sample cleared (both caches in step). The heights, centre, speed and limits are left as they are (Reset sets them).
cCameraCameraManController::cCameraCameraManController()
{
    for (int i = 0; i < kCorners; ++i) {
        mCacheA[i] = kNoFloor;
        mCacheB[i] = kNoFloor;
    }
}

// 0x35cf10: a new object (the library's operator new; null when it fails), answered as itself.
nGZEvent::cIAbstractBehavior *__cdecl cCameraCameraManController::Create()
{
    cCameraCameraManController *const object = new (std::nothrow) cCameraCameraManController;
    return static_cast<nGZEvent::cIAbstractBehavior *>(static_cast<cITSCameraSmoothFirstPersonController *>(object));
}

// ---- own slots ----

// 0x35dad0: the first-person controller's bookmark, then (when it is valid) the lot view's level (slot 26) and its view
// (slot 28), -1 without a lot view.
void cCameraCameraManController::SaveBookmark(uint32_t index)
{
    if (index >= kBookmarks) return;
    FP::SaveBookmark(index);
    cTSCameraFirstPersonBookmark &bookmark = mBookmarks[index];
    if (!bookmark.mValid) return;
    bookmark.mLevel = -1;
    bookmark.mView = -1;
    if (cITSMainToolbar *const lotView = LotView()) {
        bookmark.mLevel = lotView->Level();
        bookmark.mView = lotView->View();
    }
}

// 0x35da70: the first-person controller's restore, then the level and view put back when the bookmark is valid, there
// is a lot view and neither is negative.
void cCameraCameraManController::RestoreBookmark(uint32_t index)
{
    if (index >= kBookmarks) return;
    FP::RestoreBookmark(index);
    const cTSCameraFirstPersonBookmark &bookmark = mBookmarks[index];
    if (!bookmark.mValid) return;
    cITSMainToolbar *const lotView = LotView();
    if (lotView && bookmark.mLevel >= 0 && bookmark.mView >= 0) {
        lotView->SetLevel(static_cast<uint32_t>(bookmark.mLevel));
        lotView->SetView(static_cast<uint32_t>(bookmark.mView));
    }
}

// 0x35cae0: in the lot view the point kept inside the lot's bounds less the constraint width; then (the mode read
// again) in the neighbourhood view inside the terrain (0 to its width and depth in cells times the cell size) less the
// width. Each axis: the low bound, then the high one (a range narrower than twice the width ends on the high bound).
void cCameraCameraManController::AdjustPoint(Vec3 *point)
{
    if (Mode() == kModeLot) {
        nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
        const float loX = world->GetMinXF() + mConstraintWidth;
        const float hiX = world->GetMaxXF() - mConstraintWidth;
        if (point->x < loX) point->x = loX;
        if (hiX < point->x) point->x = hiX;
        const float loY = world->GetMinYF() + mConstraintWidth;
        const float hiY = world->GetMaxYF() - mConstraintWidth;
        if (point->y < loY) point->y = loY;
        if (hiY < point->y) point->y = hiY;
    }
    if (Mode() == kModeNeighborhood) {
        cITSNeighborhood *const hood = TSGlobals()->GetNeighborhood();
        const float width = static_cast<float>(static_cast<double>(hood->GetWidth()));
        const float cellX = hood->GetTerrainCellSize();
        const float depth = static_cast<float>(static_cast<double>(hood->GetHeight()));
        const float cellY = hood->GetTerrainCellSize();
        const float loX = mConstraintWidth + 0.0f;
        const float extentX = cellX * width;
        const float hiX = extentX - mConstraintWidth;
        if (point->x < loX) point->x = loX;
        if (hiX < point->x) point->x = hiX;
        const float loY = mConstraintWidth + 0.0f;
        const float extentY = cellY * depth;
        const float hiY = extentY - mConstraintWidth;
        if (point->y < loY) point->y = loY;
        if (hiY < point->y) point->y = hiY;
    }
}

// ---- private members ----

// 0x35cf80. Narrowing: the original passes the tile key's fourth word holding the point's x (the position it converted
// lies after the key on its stack) and the elevation key's with a stale word; the world reads only x, y and the level,
// so ours are 0.
bool cCameraCameraManController::GroundHeightAt(const Vec3 *point, float *height)
{
    if (Mode() == kModeLot) {
        cITSMainToolbar *const lotView = LotView();
        nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
        if (lotView && world) {
            const int32_t level = lotView->Level();
            const float position[3] = {point->x, point->y, std::bit_cast<float>(level)};
            int32_t tile[3];
            worldmath::PositionToTile(tile, position);
            nTSWorld::WorldTile key{};
            key.x = tile[0];
            key.y = tile[1];
            key.level = tile[2];
            if (world->IsInterior(&key) && world->GetMinLevel() <= key.level) {
                do {
                    if (world->HasAnyFloor(&key, kAllFloors, true)) {
                        nTSWorld::WorldTile at{};
                        at.x = key.x;
                        at.y = key.y;
                        at.level = key.level;
                        const float elevation = world->GetElevation(&at);
                        *height = *height < elevation ? *height : elevation; // minss: a NaN elevation is taken
                    }
                    --key.level;
                } while (world->GetMinLevel() <= key.level);
            }
        }
        // ORIGINAL-BUG: the lowest floor is kept in *height but false answered, so the callers cast the scene instead.
        return false;
    }
    if (Mode() != kModeNeighborhood) return false;
    cITSNeighborhood *const hood = TSGlobals()->GetNeighborhood();
    const float width = static_cast<float>(static_cast<double>(hood->GetWidth()));
    const float extentX = hood->GetTerrainCellSize() * width;
    const float depth = static_cast<float>(static_cast<double>(hood->GetHeight()));
    const float extentY = hood->GetTerrainCellSize() * depth;
    const float x = point->x;
    if (0.0f > x || x >= extentX) return false; // (a NaN passes)
    const float y = point->y;
    if (0.0f > y || y >= extentY) return false;
    *height = TSGlobals()->GetNeighborhoodTerrain()->GetInterpolatedHeight(x, y);
    const float water = TSGlobals()->GetNeighborhoodTerrain()->GetWaterLevel();
    *height = water > *height ? water : *height; // maxss water, height
    return true;
}

// 0x35d260. Narrowing: the original's height local is not initialised; it is read only after GroundHeightAt answered
// true (having set it), so ours starts at 0.
float cCameraCameraManController::GroundHeightAround(float x, float y, float *cache)
{
    using nGZSceneGraph::cINearerIntersectionQueryStrategy;
    using nGZSceneGraph::cISceneNode;
    cISceneNode *const scene = SceneHolder()->GetScene();
    if (!scene) return 0.0f;
    cINearerIntersectionQueryStrategy *const visitor = QueryStrategies()->GetNearer4400000();

    const nGZCompGeom::cRay3 ray(Vec3{x, y, kRayHeight}, Vec3{0.0f, 0.0f, -1.0f});
    float best = kNoFloor;
    float height = 0.0f;
    const Vec3 under{x, y, 0.0f};
    if (GroundHeightAt(&under, &height)) {
        best = height;
    } else {
        float t = FLT_MAX;
        if (scene->SceneRayCast(&t, visitor, const_cast<nGZCompGeom::cRay3 *>(&ray)))
            best = const_cast<nGZCompGeom::cRay3 &>(ray).PointAt(t).z;
    }

    const uint32_t corner = mProbeCounter & 3;
    ++mProbeCounter;
    float cx, cy;
    switch (corner) {
    case 0: cx = x - kCornerOffset; cy = y - kCornerOffset; break;
    case 1: cx = x + kCornerOffset; cy = y - kCornerOffset; break;
    case 2: cx = x + kCornerOffset; cy = y + kCornerOffset; break;
    default: cx = x - kCornerOffset; cy = y + kCornerOffset; break;
    }
    nGZCompGeom::cSegment3 segment(Vec3{cx, cy, kRayHeight}, Vec3{cx, cy, best});
    cache[corner] = kNoFloor;
    const Vec3 origin = segment.GetOrigin();
    if (GroundHeightAt(&origin, &height)) {
        cache[corner] = height;
    } else {
        float t = FLT_MAX;
        if (scene->SceneRayCast(&t, visitor, &segment)) cache[corner] = segment.PointAt(t).z;
    }
    for (int i = 0; i < kCorners; ++i) {
        const float sample = cache[i] * kCornerOffset;
        if (!(best > sample)) best = sample; // maxss best, sample: a NaN height takes the sample, a NaN sample sticks
    }

    const float ceiling = Mode() == kModeNeighborhood ? kNeighborhoodCeiling : kRayHeight;
    if (kNoFloor > best) best = kNoFloor;
    else if (best > ceiling) best = ceiling; // (a NaN passes both)
    return best;
}

// 0x35d790.
bool cCameraCameraManController::PickUnderEye(Vec3 *point)
{
    using nGZSceneGraph::cINearerIntersectionQueryStrategy;
    using nGZSceneGraph::cISceneNode;
    const math::Quaternion orientation = GetOrientation();
    Vec3 ahead{0.0f, 1.0f, 0.0f}; // the image's 0x100707c
    simgeom::RotateByQuaternion(&ahead.x, &orientation.x);
    const Vec3 eye = GetPosition();
    const nGZCompGeom::cRay3 ray(Vec3{eye.x + 0.0f, eye.y + 0.0f, eye.z + 0.0f}, ahead);
    cISceneNode *const scene = static_cast<nTSSG::cISceneManager *>(SceneSystem()->GetSceneManager())->GetScene();
    if (!scene) return false;
    cINearerIntersectionQueryStrategy *const visitor = QueryStrategies()->GetNearer400();
    float t = FLT_MAX;
    if (!scene->SceneRayCast(&t, visitor, const_cast<nGZCompGeom::cRay3 *>(&ray))) return false;
    *point = const_cast<nGZCompGeom::cRay3 &>(ray).PointAt(t);
    return true;
}

// 0x35df00. The field-of-view index ends on the last listed field not above the controller's (left as it was when the
// first is above it).
void cCameraCameraManController::TakePoseFrom()
{
    // ORIGINAL-BUG: the manager is used without a null check (EnableMessages checks it before calling here).
    cITSCameraGenericController *const active =
        static_cast<cITSCameraControllerManager *>(mManager.p)->GetPreviousController();
    if (active) active->AddRef();
    if (active) {
        cITSCameraSmoothSims1Controller *sims1 = nullptr;
        if (active->QueryInterface(cITSCameraSmoothSims1Controller::kIid, reinterpret_cast<void **>(&sims1))) {
            SetPlaced(false);
            mPoint.SetTarget(active->GetPosition());
            mPoint.mCurrent = active->GetPosition();
            mTranslationActive = true;
            for (uint32_t i = 0; i < mFovs.size(); ++i) {
                if (mFovs[i] > active->FieldOfView()) break;
                mFovIndex = static_cast<int32_t>(i);
            }
            mFov.mCurrent = active->FieldOfView();
            mFov.SetTarget(active->FieldOfView());
            float angles[3];
            const math::Quaternion orientation = active->GetOrientation();
            QuaternionAngles(angles, &orientation);
            SetPitch(angles[0]);
            SetHeading(angles[2]);
            ApplyHeadingPitch();
            mOrientationActive = true;
        }
        if (sims1) sims1->Release();
    }
    if (active) active->Release();
}

// 0x35e330 (only when both the translation and the orientation are active).
void cCameraCameraManController::Drive(uint32_t)
{
    if (!mTranslationActive || !mOrientationActive) return;
    const float scale = (1.0f - mVelocitySensitivityMin) * mVelocitySensitivity + mVelocitySensitivityMin;
    mVelocity.SetTarget(Vec3{mSpeed * mInputX * scale, mSpeed * mInputY * scale, mSpeed * mInputZ * scale});
    const Vec3 velocity = mVelocity.mCurrent;
    const Vec3 eye = mPoint.mCurrent;
    float m[9];
    nGZCompGeom::EulerAnglesToMatrix3(m, velocity.z * kDegreesToRadians, 0.0f, velocity.x * kDegreesToRadians);
    const Vec3 c = mCentre;
    const float dx = c.x - eye.x, dy = c.y - eye.y, dz = c.z - eye.z;
    // Each product is the offset times the matrix element, the offset first (mulss offset, element: a NaN pair keeps the
    // offset's NaN; the compiler would otherwise load the element first); the sums left to right.
    using nGZCompGeom::convex::AddS;
    using nGZCompGeom::convex::MulS;
    const auto row = [&](int r, float base) {
        return AddS(AddS(AddS(MulS(dy, m[3 * r + 1]), MulS(dx, m[3 * r])), MulS(dz, m[3 * r + 2])), base);
    };
    const Vec3 turned{row(0, c.x), row(1, c.y), row(2, c.z)};
    const Vec3 direction{turned.x - c.x, turned.y - c.y, turned.z - c.z};
    float look[12];
    nGZCompGeom::LookMatrix(look, &direction, &kUp); // 0x1a50c0, compgeom/LookMatrix.h
    float angles[3];
    MatrixAngles(angles, look);
    SetHeading(angles[0]);
    SetPitch(angles[2]);
    ApplyHeadingPitch();
    mPoint.SetTarget(turned);
    if (!mPointPlaced) {
        mPoint.mCurrent = turned;
        mPointPlaced = true;
    }
    const Vec3 position = mPoint.mCurrent;
    SetPosition(&position);
}

// ---- cIGZMessageTarget2 ----

// 0x35cde0: a pick tracks the scene point under the eye (tracking while one was hit), a hand-back activates the
// controller the camera man took over from, the stop messages end the tracking; then (and for every other message) the
// first-person controller's DoMessage.
bool cCameraCameraManController::DoMessage(void *data)
{
    const uint32_t type = static_cast<cIGZMessage2Standard *>(data)->GetType();
    switch (type) {
    case kMessagePick[0]:
    case kMessagePick[1]:
    case kMessagePick[2]:
    case kMessagePick[3]:
        mTracking = PickUnderEye(&mCentre);
        break;
    case kMessageHandBack:
    case kMessageHandBack2:
        // ORIGINAL-BUG: the manager is used without a null check (it is set before any message arrives).
        static_cast<cITSCameraControllerManager *>(mManager.p)->ActivateController(mControllerName.s.ToChar());
        break;
    case kMessageStopTracking[0]:
    case kMessageStopTracking[1]:
    case kMessageStopTracking[2]:
    case kMessageStopTracking[3]:
    case kMessageStopTracking[4]:
    case kMessageStopTracking[5]:
        mTracking = false;
        break;
    default:
        break;
    }
    return FP::DoMessage(data);
}

// ---- cITSCameraGenericController ----

// 0x35d710: the first-person controller's Init (false stops here), then both hand-back messages added.
bool cCameraCameraManController::Init()
{
    if (!FP::Init()) return false;
    AddMessageId(kMessageHandBack);
    AddMessageId(kMessageHandBack2);
    return true;
}

// 0x35ddb0: the first-person controller's parameters, then the camera man's when given (the tick limit read as a float
// and truncated).
void cCameraCameraManController::CopyParams(const void *source)
{
    FP::CopyParams(source);
    const auto get = [this](const char *name, float *value) { GetParam(name, reinterpret_cast<uint32_t *>(value)); };
    if (HasParam("mincameraheight")) get("mincameraheight", &mMinHeight);
    if (HasParam("maxcameraheight")) get("maxcameraheight", &mMaxHeight);
    if (HasParam("ticklimit")) {
        float limit;
        get("ticklimit", &limit);
        mTickLimit = static_cast<uint32_t>(static_cast<int64_t>(limit)); // _ftol3: the low word
    }
    if (HasParam("constraintwidth")) get("constraintwidth", &mConstraintWidth);
}

// 0x35db60: the first-person controller's; then message 0x6cc07514 posted (data 1: 1 disabling, 0 enabling; data 2: 8)
// and the mouse captured or released. Disabling, the accelerator table held is removed from the UI and dropped.
// Enabling, the active controller's name remembered and its pose taken, and the accelerator table 0x6a9362f7 taken from
// the UI (any held before dropped) and pushed when found.
void cCameraCameraManController::EnableMessages(bool enable, void *context)
{
    FP::EnableMessages(enable, context);
    auto *const message =
        reinterpret_cast<cIGZMessage2Standard *>(new cRZMessage2Standard);
    if (message) message->AddRef();
    // ORIGINAL-BUG: the message is filled without the null check the AddRef and Release have (a failed allocation
    // crashes), and the message server is used unchecked.
    message->SetType(kMessageCameraMan);
    message->SetData1(static_cast<uint32_t>(enable) ^ 1u);
    message->SetData2(8);
    As<ifaces::cIGZMessageServer2>(GetCachedMessageServer())->MessagePost(message, false);
    SetMouseCapture(enable, enable);
    if (!enable) {
        if (mAccelerator.Get()) {
            ScopedRef services{nullptr};
            GetUIServices(&services);
            if (services.mObject) {
                if (cIGZUnknown *const accelerators = static_cast<cITSUIServiceManager *>(services.mObject)->GetService6())
                    static_cast<cITSUIAcceleratorTables *>(accelerators)->RemoveAccelerator(mAccelerator.Get());
                mAccelerator.Reset();
            }
            services.ReleaseObject();
        }
    } else {
        if (auto *const manager = static_cast<cITSCameraControllerManager *>(mManager.p)) {
            cITSCameraGenericController *const active = manager->GetPreviousController();
            if (active) active->AddRef();
            // ORIGINAL-BUG: the previous controller's name is read without a null check (there always is one here).
            mControllerName.s.FromChar(active->GetName());
            TakePoseFrom();
            if (active) active->Release();
        }
        ScopedRef services{nullptr};
        GetUIServices(&services);
        cIGZUnknown *accelerators = nullptr;
        if (services.mObject &&
            (accelerators = static_cast<cITSUIServiceManager *>(services.mObject)->GetService6()) != nullptr) {
            mAccelerator.Reset();
            auto *const tables = static_cast<cITSUIAcceleratorTables *>(accelerators);
            if (tables->FindAccelerator(kAcceleratorTable, mAccelerator.Address()))
                tables->PushAccelerator(mAccelerator.Get(), 1);
        }
        services.ReleaseObject();
    }
    if (message) message->Release();
}

// 0x35d9e0: the first-person controller's Reset, then the camera man's defaults and every corner sample cleared.
void cCameraCameraManController::Reset()
{
    FP::Reset();
    mMinHeight = 1.0f;
    mMaxHeight = 100.0f;
    mTracking = false;
    mCentre = ts2_rva_10d9c00;
    mSpeed = 10.0f;
    mTickLimit = 50;
    mConstraintWidth = 0.0f;
    for (int i = 0; i < kCorners; ++i) {
        mCacheA[i] = kNoFloor;
        mCacheB[i] = kNoFloor;
    }
}

// 0x35e140: the step limited to the tick limit; unless messages are blocked, the eye moved (orbiting while tracking),
// turned and smoothed, its current height kept between the heights over the ground around it (the velocity's
// sensitivity from where it sits in that band) and its target's likewise. Then the viewer set and the generic
// controller's Update.
void cCameraCameraManController::Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer)
{
    if (mTickLimit < ms) ms = mTickLimit;
    if (!IsMessageBlocked()) {
        if (mTracking) Drive(ms);
        else StepTranslation(ms);
        StepOrientation(ms);
        StepSmoothers(ms);

        const Vec3 eye = mPoint.mCurrent;
        const float ground = GroundHeightAround(eye.x, eye.y, mCacheA);
        const float lo = mMinHeight + ground;
        const float hi = mMaxHeight + ground;
        float z = eye.z;
        if (z < lo) z = lo;
        if (hi < z) z = hi;
        mPoint.mCurrent = Vec3{eye.x, eye.y, z};
        SetVelocitySensitivity((z - lo) / (mMaxHeight - mMinHeight));

        const Vec3 target = mPoint.mTarget;
        const float groundB = GroundHeightAround(target.x, target.y, mCacheB);
        const float loB = groundB + mMinHeight;
        const float hiB = groundB + mMaxHeight;
        float tz = target.z;
        if (tz < loB) tz = loB;
        if (hiB < tz) tz = hiB;
        mPoint.SetTarget(Vec3{target.x, target.y, tz});
    }
    ApplyToViewer(viewer);
    cTSCameraGenericController::Update(ms, viewer);
}

// ---- the hooks' entry points ----

using A = cCameraCameraManControllerAdapters;

void *__fastcall A::Delete(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->nTSSG::cCameraCameraManController::~cCameraCameraManController();
    if (flags & 1) ::operator delete(self, sizeof(Self)); // sized, 0x35c, as the original
    return self;
}

void __fastcall A::SaveBookmark(Self *self, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] self->nTSSG::cCameraCameraManController::SaveBookmark(index);
}

void __fastcall A::RestoreBookmark(Self *self, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] self->nTSSG::cCameraCameraManController::RestoreBookmark(index);
}

void __fastcall A::AdjustPoint(Self *self, void *, Vec3 *point)
{
    [[msvc::forceinline_calls]] self->nTSSG::cCameraCameraManController::AdjustPoint(point);
}

bool __fastcall A::GroundHeightAt(Self *self, void *, const Vec3 *point, float *height)
{
    return self->GroundHeightAt(point, height);
}

float __fastcall A::GroundHeightAround(Self *self, void *, float x, float y, float *cache)
{
    return self->GroundHeightAround(x, y, cache);
}

bool __fastcall A::PickUnderEye(Self *self, void *, Vec3 *point) { return self->PickUnderEye(point); }

void __fastcall A::TakePoseFrom(Self *self, void *) { self->TakePoseFrom(); }

void __fastcall A::Drive(Self *self, void *, uint32_t ms) { self->Drive(ms); }

bool __fastcall A::DoMessage2(void *face, void *, void *message)
{
    [[msvc::forceinline_calls]] return At(face, Self::kMessage2Offset)
        ->nTSSG::cCameraCameraManController::DoMessage(message);
}

bool __fastcall A::Init(void *face, void *)
{
    [[msvc::forceinline_calls]] return At(face, Self::kGenericOffset)->nTSSG::cCameraCameraManController::Init();
}

void __fastcall A::CopyParams(void *face, void *, const void *source)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->nTSSG::cCameraCameraManController::CopyParams(source);
}

void __fastcall A::EnableMessages(void *face, void *, bool enable, void *context)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)
        ->nTSSG::cCameraCameraManController::EnableMessages(enable, context);
}

void __fastcall A::Reset(void *face, void *)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->nTSSG::cCameraCameraManController::Reset();
}

void __fastcall A::Update(void *face, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->nTSSG::cCameraCameraManController::Update(ms, viewer);
}
