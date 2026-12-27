// nTSSG::cCameraNeighborhood as a whole class (lane 261124o). Layout, faces and hook decisions:
// src/sg/cCameraNeighborhood.h.
#include "ifaces/FamilyCurrentLot.h"
#include "ui/cTSMainToolbar.h"
#include "sg/cCameraNeighborhood.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cITSGlobals.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborhood.h"
#include "misc/UtilitiesC.h"     // MessageIdSet
#include "rz/MiscHelpersB.h"     // MessageIdSet
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"   // GetCachedSingletonB, GetGameStateController
#include "sg/cCameraLive.h"      // MapWheelToZoomEvents
#include "sg/cITSCameraControllerManager.h"
#include "simantics/SimGeometry.h" // RotateByQuaternion

#include <bit>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <new>

// 0x35ab10's hook target: our constructor's code (see the generic controller's note on /alternatename).
#pragma comment(linker, "/alternatename:_L261124o_nTSSG_cCameraNeighborhood_Constructor=??0cCameraNeighborhood@nTSSG@@QAE@XZ")

using nTSSG::cCameraNeighborhood;
using Sims1 = cTSCameraSmoothSims1Controller;
using nGZCompGeom::Vec3;

static_assert(sizeof(cCameraNeighborhood) == cCameraNeighborhood::kSize,
              "cCameraNeighborhood size (the deleting destructor frees 0x498)");
static_assert(offsetof(cCameraNeighborhood, mWidth) == 0x448, "mWidth");
static_assert(offsetof(cCameraNeighborhood, mDepth) == 0x44c, "mDepth");
static_assert(offsetof(cCameraNeighborhood, mWaterLevel) == 0x450, "mWaterLevel");
static_assert(offsetof(cCameraNeighborhood, mClearance) == 0x454, "mClearance");
static_assert(offsetof(cCameraNeighborhood, mRestoreOnEnable) == 0x458, "mRestoreOnEnable");
static_assert(offsetof(cCameraNeighborhood, mHoodMessageIds) == 0x45c, "mHoodMessageIds");

namespace {

constexpr float kTwoPi = 6.2831855f;       // 0xda20f0
constexpr float kMinVelocity = 0.001f;     // StepPointByVelocity: slower than this is no velocity
constexpr float kBackOffSteps = 5.0f;      // StepPointByVelocity: the step backs off in fifths
constexpr int32_t kBackOffTries = 5;
constexpr float kLowestHeight = -200.0f;   // IsBelowClearance: the terrain's heights clamped to these
constexpr float kHighestHeight = 10000.0f;
constexpr float kDefaultClearance = 50.0f;

// The game's mode (GetGameStateController's slot 5): the neighbourhood view and the lot view (the camera-man controllers).
constexpr uint32_t kModeNeighborhood = 0xabea28c7, kModeLot = 0x0bea28c2;


// The heading kept in [0, 2 pi) (the Sims 1 controller's, src/sg/cTSCameraSmoothSims1Motion.cpp; a NaN stays).
float WrapHeading(float heading)
{
    float w = heading;
    while (0.0f > w) w += kTwoPi;
    while (w >= kTwoPi) w -= kTwoPi;
    return w;
}

// The heading's target set (wrapped); the first target is also the current value, unwrapped (as the Sims 1
// controller's).
void SetHeadingTarget(cTSCameraSmoothFloat &move, float heading)
{
    move.mTarget = WrapHeading(heading);
    if (!move.mStarted) {
        move.mCurrent = heading;
        move.mStarted = true;
    }
}

// The cell under a terrain coordinate: `f - 0.5` rounded to the nearest through the float 1.5 * 2^23 trick, one more
// when that one more is exactly `f` (so whole values land on themselves).
int32_t TerrainCellOf(float f)
{
    const float t = (f - 0.5f) + 12582912.0f;
    int32_t r = static_cast<int32_t>(std::bit_cast<uint32_t>(t) + 0xb4c00000u);
    const int32_t next = static_cast<int32_t>(static_cast<uint32_t>(r) + 1u);
    if (static_cast<float>(next) == f) r = next;
    return r;
}

// The cell kept in [0, count].
int32_t ClampCell(int32_t cell, int32_t count)
{
    const int32_t c = cell < 0 ? 0 : cell;
    return count < c ? count : c;
}

} // namespace

// ---- construction ----

// 0x35ab10: the Sims 1 controller, then the terrain's size and water level zero, the clearance 50 and the loaded
// message in the set.
cCameraNeighborhood::cCameraNeighborhood()
    : mWidth(0.0f), mDepth(0.0f), mWaterLevel(0.0f), mClearance(kDefaultClearance), mRestoreOnEnable(false)
{
    mHoodMessageIds.insert(kMessageHoodLoaded);
}

// 0x35acf0 (only the deleting destructor 0x35ade0 calls it): the set freed, then the Sims 1 controller's destructor.
cCameraNeighborhood::~cCameraNeighborhood() = default;

// 0x35b350: a new object (the library's operator new; null when it fails), answered as the message face.
cIGZMessageTarget2 *__cdecl cCameraNeighborhood::Create()
{
    cCameraNeighborhood *const object = new (std::nothrow) cCameraNeighborhood;
    if (!object) return nullptr;
    return static_cast<cIGZMessageTarget2 *>(object);
}

// ---- own slots ----

// 0x35b8c0: while the manager is not held and the terrain has a size, the point kept inside it (the ramp's four values
// the margins as fractions of the width and depth: low x, low y, high x, high y) and put at the water level (each axis
// the low bound first, so a margin past the middle ends on the high bound).
void cCameraNeighborhood::SetTargetPoint(const Vec3 *point)
{
    Vec3 p = *point;
    // ORIGINAL-BUG: the manager is used without a null check (as in DoMessage).
    auto *const manager = static_cast<cITSCameraControllerManager *>(mManager.p);
    if (!manager->IsHeld() && !(mWidth == 0.0f) && !(mDepth == 0.0f)) {
        const float w = mWidth, d = mDepth;
        float loX = 0.0f, loY = 0.0f, hiX = w, hiY = d;
        if (mZoomRamp.size() == 4) {
            const float *const ramp = mZoomRamp.data();
            loX = w * ramp[0] + 0.0f;
            loY = 0.0f + d * ramp[1];
            hiX = w - w * ramp[2];
            hiY = d - d * ramp[3];
        }
        // (comiss / cmova: a NaN coordinate takes the low bound; written as tests, which the compiler keeps ordered)
        if (!(p.x > loX)) p.x = loX;
        if (!(p.y > loY)) p.y = loY;
        if (!(hiX > p.x)) p.x = hiX;
        if (!(hiY > p.y)) p.y = hiY;
        p.z = mWaterLevel;
    }
    Sims1::SetTargetPoint(&p);
}

// 0x35bb80: the velocity's length (in double) at least 0.001: the point one smoothing span along it from the current
// point, its target set, backed off a fifth at a time (up to five times) while the nearest level's view is below the
// clearance; then SetTargetPoint (virtual) at what is left. Without the terrain (no size, no terrain object) nothing.
void cCameraNeighborhood::StepPointByVelocity(uint32_t, nGZSceneGraph::cIViewerRefNode *)
{
    const float vx = mVelocityX, vy = mVelocityY, vz = mVelocityZ;
    const float length = static_cast<float>(std::sqrt(static_cast<double>((vx * vx + vy * vy) + vz * vz)));
    if (!(length > kMinVelocity)) {
        Vec3 target = mPoint.mTarget;
        SetTargetPoint(&target);
        return;
    }
    if (mWidth == 0.0f || mDepth == 0.0f) return;
    cITSNHoodTerrain *const terrain = TSGlobals()->GetNeighborhoodTerrain();
    if (!terrain) return;
    const float span = static_cast<float>(static_cast<double>(static_cast<uint32_t>(mSmoothing)));
    const Vec3 current = mPoint.mCurrent;
    const float sx = vx * span, sy = vy * span, sz = vz * span;
    Vec3 p{sx + current.x, sy + current.y, current.z + sz};
    const Vec3 step{sx / kBackOffSteps, sy / kBackOffSteps, sz / kBackOffSteps};
    int32_t tries = kBackOffTries;
    for (;;) {
        mPoint.SetTarget(p);
        if (!IsBelowClearance(0, terrain)) break;
        --tries;
        p.x -= step.x;
        p.y -= step.y;
        p.z -= step.z;
        if (tries <= 0) break;
    }
    SetTargetPoint(&p);
}

// 0x35ae70: from the nearest level out, the first level whose view is not below the clearance; when that is farther than
// `zoom` it is the answer, else (and without the terrain) the Sims 1 controller's clamp.
float cCameraNeighborhood::ClampToZoomRange(float zoom)
{
    if (mWidth == 0.0f || mDepth == 0.0f) return Sims1::ClampToZoomRange(zoom);
    cITSNHoodTerrain *const terrain = TSGlobals()->GetNeighborhoodTerrain();
    if (!terrain) return Sims1::ClampToZoomRange(zoom);
    int32_t i = static_cast<int32_t>(mZoomLevels.size()) - 1;
    while (i >= 0 && IsBelowClearance(i, terrain)) --i;
    // ORIGINAL-BUG: when every level's view is below the clearance (or there are no levels) the original reads the
    // float before the list (index -1).
    const float level = mZoomLevels.data()[i];
    return level > zoom ? level : Sims1::ClampToZoomRange(zoom); // (comiss: a NaN goes to the Sims 1 clamp)
}

// 0x35af50: while the heading moves (current and target differ) and the terrain is there, when the nearest level's view
// is below the clearance the heading stops where it is (its target set to the current value, wrapped).
void cCameraNeighborhood::UnidentifiedSlot11()
{
    if (mMove.mCurrent == mMove.mTarget) return;
    if (mWidth == 0.0f || mDepth == 0.0f) return;
    cITSNHoodTerrain *const terrain = TSGlobals()->GetNeighborhoodTerrain();
    if (!terrain) return;
    if (!IsBelowClearance(0, terrain)) return;
    SetHeadingTarget(mMove, mMove.mCurrent);
}

// 0x35b510: the targets' pose at level `level`'s distance; the point the curve's value at that level (1 without a
// curve) along the pose's y axis from the eye; its cell on the neighbourhood's terrain grid and the next one each way
// (kept in the grid); the highest of those cells' heights (each clamped to [-200, 10000]). Below when the point's
// height is under that plus the clearance (or either is NaN).
bool cCameraNeighborhood::IsBelowClearance(int32_t level, cITSNHoodTerrain *terrain)
{
    Vec3 eye{};
    math::Quaternion orientation;
    ComputePose(&eye, &orientation, mZoomLevels.data()[level], false);
    Vec3 ahead{0.0f, 1.0f, 0.0f};
    simgeom::RotateByQuaternion(&ahead.x, &orientation.x);
    const float scale = mZoomCurveA.empty() ? 1.0f : mZoomCurveA.data()[level];
    const Vec3 p{eye.x + ahead.x * scale, ahead.y * scale + eye.y, ahead.z * scale + eye.z};

    cITSNeighborhood *const hood = TSGlobals()->GetNeighborhood();
    const int32_t columns = static_cast<int32_t>(hood->GetWidth());
    const int32_t rows = static_cast<int32_t>(hood->GetHeight());
    const int32_t cellX = TerrainCellOf((p.x / mWidth) * static_cast<float>(columns));
    const int32_t cellY = TerrainCellOf((p.y / mDepth) * static_cast<float>(rows));
    const int32_t x0 = ClampCell(cellX, columns);
    const int32_t x1 = ClampCell(static_cast<int32_t>(static_cast<uint32_t>(cellX) + 1u), columns);
    const int32_t y0 = ClampCell(cellY, rows);
    const int32_t y1 = ClampCell(static_cast<int32_t>(static_cast<uint32_t>(cellY) + 1u), rows);

    float highest = -FLT_MAX;
    for (int32_t y = y0; y <= y1; ++y) {
        for (int32_t x = x0; x <= x1; ++x) {
            float h = terrain->GetHeightAt(x, y);
            if (kLowestHeight > h) h = kLowestHeight;
            else if (h > kHighestHeight) h = kHighestHeight; // (a NaN passes both)
            highest = h > highest ? h : highest;            // (maxss h, highest: a NaN height keeps the highest)
        }
    }
    return !(p.z >= highest + mClearance);
}

// ---- cIGZUnknown ----

// 0x359490 (the live camera's body, shared: nTSSG::QueryMessageFace in sg/cCameraLive.cpp).
bool cCameraNeighborhood::QueryInterface(uint32_t iid, void **out) { return nTSSG::QueryMessageFace(this, iid, out); }

// ---- cIAbstractBehavior ----

// 0x35b400: while the toolbar's level view is off, the two rotation events trade places.
bool cCameraNeighborhood::OnQuery(uint32_t type, uint32_t arg1, void *data)
{
    if (type == kEventRotateB) {
        auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
        if (toolbar && !toolbar->RotatesCameraSims1Way()) type = kEventRotateA;
    } else if (type == kEventRotateA) {
        auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
        if (toolbar && !toolbar->RotatesCameraSims1Way()) return Sims1::OnQuery(kEventRotateB, arg1, data);
    }
    return Sims1::OnQuery(type, arg1, data);
}

// ---- cIGZMessageTarget2 ----

// 0x35b080: the neighbourhood's messages, then the Sims 1 controller's DoMessage (its answer returned). The two rotation
// messages are passed as each other while the lot view's level view is off (the type put back after). 0x0ca8d3f3
// activates the neighbourhood camera man in the neighbourhood view, the lot's in the lot view. 0xb6 (the neighbourhood
// loaded) takes the terrain's size and water level; unless a saved state placed the camera, the point goes to the
// terrain's middle (at half the water level) and the zoom to the farthest level, both snapped; else bookmark 0 is
// restored when the messages are next enabled.
bool cCameraNeighborhood::DoMessage(void *data)
{
    auto *const message = static_cast<cIGZMessage2Standard *>(data);
    const uint32_t type = message->GetType();
    const auto swapped = [&](uint32_t as) -> int {
        auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
        if (!toolbar || toolbar->RotatesCameraSims1Way()) return -1;
        message->SetType(as);
        const bool answer = Sims1::DoMessage(data);
        message->SetType(type);
        return answer ? 1 : 0;
    };
    switch (type) {
    case kMessageRotateLeft:
        if (const int answer = swapped(kMessageRotateRight); answer >= 0) return answer != 0;
        break;
    case kMessageRotateRight:
        if (const int answer = swapped(kMessageRotateLeft); answer >= 0) return answer != 0;
        break;
    case kMessageHandOver: {
        // ORIGINAL-BUG: the manager is used without a null check (it is set before any message arrives).
        auto *const manager = static_cast<cITSCameraControllerManager *>(mManager.p);
        if (As<ifaces::FamilyCurrentLot>(GetGameStateController())->GetGZCLSID() == kModeNeighborhood) manager->ActivateController("CameraManNH");
        else if (As<ifaces::FamilyCurrentLot>(GetGameStateController())->GetGZCLSID() == kModeLot) manager->ActivateController("CameraMan");
        break;
    }
    case kMessageHoodLoaded: {
        cITSNeighborhood *const hood = TSGlobals()->GetNeighborhood();
        const float columns = static_cast<float>(static_cast<double>(hood->GetWidth()));
        mWidth = hood->GetTerrainCellSize() * columns;
        const float rows = static_cast<float>(static_cast<double>(hood->GetHeight()));
        mDepth = hood->GetTerrainCellSize() * rows;
        // ORIGINAL-BUG: the terrain is used without a null check (it exists once the neighbourhood is loaded).
        mWaterLevel = TSGlobals()->GetNeighborhoodTerrain()->GetWaterLevel();
        if (mPlaced) {
            mRestoreOnEnable = true;
            break;
        }
        mPoint.Snap(Vec3{mWidth * 0.5f, mDepth * 0.5f, mWaterLevel * 0.5f});
        if (!mZoomLevels.empty()) mZoom.Snap(mZoomLevels.front());
        break;
    }
    default:
        break;
    }
    return Sims1::DoMessage(data);
}

// ---- cITSCameraGenericController ----

// 0x35b4b0: the Sims 1 controller's Init (false stops here), the hand-over message added, then the neighbourhood's
// messages registered with the message face.
bool cCameraNeighborhood::Init()
{
    if (!Sims1::Init()) return false;
    AddMessageId(kMessageHandOver);
    mHoodMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return true;
}

// 0x35bb00: the neighbourhood's messages removed from the message face, then the Sims 1 controller's Shutdown.
bool cCameraNeighborhood::Shutdown()
{
    mHoodMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return Sims1::Shutdown();
}

// 0x35b870: when enabled after the neighbourhood loaded over a saved state, bookmark 0 restored (own slot 7, virtual)
// first; then the Sims 1 controller's.
void cCameraNeighborhood::EnableMessages(bool enable, void *context)
{
    if (enable && mRestoreOnEnable) {
        RestoreBookmark(0);
        mRestoreOnEnable = false;
    }
    Sims1::EnableMessages(enable, context);
}

// 0x358a50 (shared_vf_358a46): the live camera's wheel bindings.
void cCameraNeighborhood::RegisterBindings(cITSCameraBindingTable *table) { nTSSG::MapWheelToZoomEvents(table); }

// ---- the hooks' entry points ----

using A = cCameraNeighborhoodAdapters;

void *__fastcall A::Delete(void *face, void *, uint32_t flags)
{
    Self *const self = At(face, Self::kTemplateOffset);
    [[msvc::forceinline_calls]] self->nTSSG::cCameraNeighborhood::~cCameraNeighborhood();
    if (flags & 1) ::operator delete(self, sizeof(Self)); // sized, 0x498, as the original
    return self;
}

void __fastcall A::SetTargetPoint(Self *self, void *, const Vec3 *point)
{
    [[msvc::forceinline_calls]] self->nTSSG::cCameraNeighborhood::SetTargetPoint(point);
}

void __fastcall A::StepPointByVelocity(Self *self, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer)
{
    [[msvc::forceinline_calls]] self->nTSSG::cCameraNeighborhood::StepPointByVelocity(ms, viewer);
}

float __fastcall A::ClampToZoomRange(Self *self, void *, float zoom)
{
    [[msvc::forceinline_calls]] return self->nTSSG::cCameraNeighborhood::ClampToZoomRange(zoom);
}

void __fastcall A::UnidentifiedSlot11(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->nTSSG::cCameraNeighborhood::UnidentifiedSlot11();
}

bool __fastcall A::IsBelowClearance(Self *self, void *, int32_t level, cITSNHoodTerrain *terrain)
{
    [[msvc::forceinline_calls]] return self->nTSSG::cCameraNeighborhood::IsBelowClearance(level, terrain);
}

bool __fastcall A::OnQuery(void *face, void *, uint32_t type, uint32_t arg1, void *data)
{
    [[msvc::forceinline_calls]] return At(face, Self::kBehaviorOffset)->nTSSG::cCameraNeighborhood::OnQuery(type, arg1, data);
}

bool __fastcall A::DoMessage2(void *face, void *, void *message)
{
    [[msvc::forceinline_calls]] return At(face, Self::kMessage2Offset)->nTSSG::cCameraNeighborhood::DoMessage(message);
}

bool __fastcall A::Init(void *face, void *)
{
    [[msvc::forceinline_calls]] return At(face, Self::kGenericOffset)->nTSSG::cCameraNeighborhood::Init();
}

bool __fastcall A::Shutdown(void *face, void *)
{
    [[msvc::forceinline_calls]] return At(face, Self::kGenericOffset)->nTSSG::cCameraNeighborhood::Shutdown();
}

void __fastcall A::EnableMessages(void *face, void *, bool enable, void *context)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->nTSSG::cCameraNeighborhood::EnableMessages(enable, context);
}
