// cTSCameraSmoothFirstPersonController as a whole class (lane 261124i). Layout, faces and hook decisions:
// src/sg/cTSCameraSmoothFirstPersonController.h.
#include "ifaces/cICanvasW32.h"
#include "sg/cTSCameraSmoothFirstPersonController.h"

#include "compgeom/Matrix4.h"   // EulerAnglesToMatrix3
#include "compgeom/Rigid.h"     // Dot4
#include "compgeom/VecStream.h" // ReadVec3, WriteVec3
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cCanvasEvents.h"
#include "gz/cGZClipboardManagerClipboard.h" // GetMessageServer
#include "gz/cGZMessageServer.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cRZCursorManager.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "misc/UtilitiesC.h"     // GetCachedServiceObjectD
#include "rz/Singleton_20ddfb.h" // RZFramework, ScopedRef
#include "sg/cIViewerRefNode.h"
#include "sg/cIndexedMeshBuilder.h" // indexedmesh::QuaternionFromMatrix
#include "sg/cTSCameraSmoothSims1Controller.h" // s1camevents
#include "simantics/SimGeometry.h"             // simgeom::RotateByQuaternion

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>

// 0xb4df80's hook target: our constructor's code (see the generic controller's note on /alternatename).
#pragma comment(linker, "/alternatename:_L261124i_cTSCameraSmoothFirstPersonController_Constructor=??0cTSCameraSmoothFirstPersonController@@QAE@XZ")

using FirstPerson = cTSCameraSmoothFirstPersonController;
static_assert(sizeof(FirstPerson) == FirstPerson::kSize, "cTSCameraSmoothFirstPersonController size (0x2f0 freed)");
static_assert(offsetof(FirstPerson, mBookmarks) == 0x64, "mBookmarks");
static_assert(offsetof(FirstPerson, mStateLoaded) == 0x198, "mStateLoaded");
static_assert(offsetof(FirstPerson, mUnidentified199) == 0x199, "mUnidentified199");
static_assert(offsetof(FirstPerson, mPoint) == 0x19c, "mPoint");
static_assert(offsetof(FirstPerson, mRotation) == 0x1c8, "mRotation");
static_assert(offsetof(FirstPerson, mVelocity) == 0x1fc, "mVelocity");
static_assert(offsetof(FirstPerson, mFov) == 0x228, "mFov");
static_assert(offsetof(FirstPerson, mLook) == 0x244, "mLook");
static_assert(offsetof(FirstPerson, mUnidentified254) == 0x254, "mUnidentified254");
static_assert(offsetof(FirstPerson, mUnidentified258) == 0x258, "mUnidentified258");
static_assert(offsetof(FirstPerson, mMaxVelocity) == 0x264, "mMaxVelocity");
static_assert(offsetof(FirstPerson, mTranslationActive) == 0x268, "mTranslationActive");
static_assert(offsetof(FirstPerson, mFovs) == 0x26c, "mFovs");
static_assert(offsetof(FirstPerson, mFovIndex) == 0x278, "mFovIndex");
static_assert(offsetof(FirstPerson, mHeadingSensitivity) == 0x284, "mHeadingSensitivity");
static_assert(offsetof(FirstPerson, mCentreX) == 0x28c, "mCentreX");
static_assert(offsetof(FirstPerson, mCaptureWanted) == 0x294, "mCaptureWanted");
static_assert(offsetof(FirstPerson, mOrientationPlaced) == 0x298, "mOrientationPlaced");
static_assert(offsetof(FirstPerson, mInputX) == 0x29c, "mInputX");
static_assert(offsetof(FirstPerson, mHeading) == 0x2a8, "mHeading");
static_assert(offsetof(FirstPerson, mPitch) == 0x2b0, "mPitch");
static_assert(offsetof(FirstPerson, mVelocitySensitivityMin) == 0x2c0, "mVelocitySensitivityMin");
static_assert(offsetof(FirstPerson, mUnidentified2c4) == 0x2c4, "mUnidentified2c4");
static_assert(offsetof(FirstPerson, mCanvasActive) == 0x2c6, "mCanvasActive");

namespace {

constexpr math::Quaternion kIdentity{0.0f, 0.0f, 0.0f, 1.0f}; // the image's 0x107a7f4
constexpr nGZCompGeom::Vec3 kZero{0.0f, 0.0f, 0.0f};          // the image's .bss vectors (0x10fb3f0)

float Bits(uint32_t bits) { return std::bit_cast<float>(bits); }

// The registry (the original's a game global, with the holder's flag beside it).
bool gHolderRan = false;
std::optional<nGZEvent::cEventAttributeMap> gFirstPersonRegistry;

// The fifteen records the holder 0xb4dc20 stores, in its order.
const nGZEvent::cEventAttribute *const kFirstPersonEvents[] = {
    &fpcamevents::kMouseEvent,
    &fpcamevents::kKeyEvent,
    &fpcamevents::kCanvasEvent,
    &s1camevents::kAxis1,
    &s1camevents::kAxis2,
    &s1camevents::kAxis7,
    &s1camevents::kStartTransMovement,
    &s1camevents::kContinueTransMovement,
    &s1camevents::kStartRotMovement,
    &s1camevents::kContinueRotMovement,
    &s1camevents::kEndRotMovement,
    &s1camevents::kSavePosition,
    &s1camevents::kRestorePosition,
    &s1camevents::kRestorePositionWithoutInterpolation,
    &camevents::kViewerUpdated,
};

// The input messages (the generic controller's message ids; Init registers them, DoMessage(void *) answers them).
enum : uint32_t {
    kLeftStart = 0x4ca2994f,    // x -1
    kRightStart = 0x8ca29985,   // x +1
    kLeftStop = 0x4ca29940,
    kRightStop = 0x8ca29986,
    kBackStart = 0x2ca299bd,    // y -1
    kForwardStart = 0xaca299bb, // y +1
    kBackStop = 0x2ca299be,
    kForwardStop = 0xaca299bc,
    kDownStart = 0xccc365b5,    // z -1
    kUpStart = 0xccc365c9,      // z +1
    kDownStop = 0xccc365bf,
    kUpStop = 0xecc365d1,
    kNextFov = 0x8d37738a,
    kPreviousFov = 0x8d377398,
    kSaveBookmark = 0xaca2982a,    // the message's first word + 1
    kRestoreBookmark = 0xcca29895, // the message's first word + 1
};
// Init's order.
const uint32_t kInputMessageIds[] = {kLeftStart, kRightStart, kForwardStart, kBackStart, kLeftStop, kRightStop,
                                     kForwardStop, kBackStop, kNextFov, kPreviousFov, kDownStart, kDownStop,
                                     kUpStart, kUpStop, kSaveBookmark, kRestoreBookmark};

// The canvas events this behaviour listens to (EnableMessages connects them on the canvas service).
constexpr uint32_t kCanvasServiceId = 0xfb6372ee, kCanvasServiceIid = 0x5b637209;
constexpr uint32_t kCanvasEventIds[] = {fpcamevents::kMouseEvent.mId, fpcamevents::kKeyEvent.mId,
                                        fpcamevents::kCanvasEvent.mId};
constexpr uint32_t kMouseMoved = 0xd; // cMouseEvent::mKind

void GetCanvasService(ScopedRef *service)
{
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kCanvasServiceId, kCanvasServiceIid, &service->mObject);
}

template <class S> void SetMinChange(S &s, float change)
{
    s.mMinChange = change;
    s.mMinChangeSq = change * change;
}

// The 0x1a77c0 / 0x1a8220 / 0x1a82f0 helpers (nGZCompGeom, all ours).
void QuaternionToEulerAngles(float *angles, const math::Quaternion *q) { nGZCompGeom::QuaternionToEulerAngles(angles, &q->x); }
void ReadQuaternion(ifaces::cIGZIStream *stream, math::Quaternion *q) { nGZCompGeom::ReadQuaternion(stream, q); }
void WriteQuaternion(ifaces::cIGZOStream *stream, const math::Quaternion *q) { nGZCompGeom::WriteQuaternion(stream, q); }

} // namespace

// ---- the registry ----

// 0xb4f2a0: the holder 0xb4dc20 first (its flag set before it runs: the base events 0x1464f0, then the fifteen records
// through this function), the map a copy of the base registry 0x1480d0 as it then stands (unlike the Sims 1
// controller's, not the generic controller's), then a non-zero `id` stores `*attribute`.
nGZEvent::cEventAttributeMap *__cdecl cTSCameraSmoothFirstPersonControllerRegistry::RegistryFor(
    uint32_t id, const nGZEvent::cEventAttribute *attribute)
{
    if (!gHolderRan) {
        gHolderRan = true;
        nGZEvent::cAbstractBehaviorType::RegisterBaseEvents();
        for (const nGZEvent::cEventAttribute *record : kFirstPersonEvents) RegistryFor(record->mId, record);
    }
    if (!gFirstPersonRegistry) gFirstPersonRegistry.emplace(*nGZEvent::cAbstractBehaviorType::Registry());
    if (id != 0) (*gFirstPersonRegistry)[id] = *attribute;
    return &*gFirstPersonRegistry;
}

nGZEvent::cEventAttributeMap *cTSCameraSmoothFirstPersonControllerRegistry::Registry()
{
    const nGZEvent::cEventAttribute defaults = nGZEvent::behavior_mt::DefaultAttribute();
    return RegistryFor(0, &defaults);
}

void cTSCameraSmoothFirstPersonControllerRegistry::ResetRegistryForTest()
{
    gHolderRan = false;
    gFirstPersonRegistry.reset();
}

// ---- construction ----

// 0xb4df80: the smoothers' defaults, the look orientation the identity, an empty field-of-view list, the mouse look and
// the canvas on, the capture flags and the message block off. The bookmarks and the other members stay as allocated
// until Reset (Init) or LoadState sets them.
cTSCameraSmoothFirstPersonController::cTSCameraSmoothFirstPersonController()
    : mLook(kIdentity), mCaptureWanted(false), mCaptured(false), mMouseLook(true), mUnidentified2c4(0), mMessageBlocked(false),
      mCanvasActive(true)
{
}

cTSCameraSmoothFirstPersonController::~cTSCameraSmoothFirstPersonController() = default;

// ---- own slots ----

// 0xb4f740 (ret 4): bookmark `index` (below seven) takes the current point, orientation and field-of-view index.
void cTSCameraSmoothFirstPersonController::SaveBookmark(uint32_t index)
{
    if (index >= kBookmarks) return;
    cTSCameraFirstPersonBookmark &b = mBookmarks[index];
    b.mValid = true;
    b.mPoint = mPoint.mCurrent;
    b.mOrientation = mRotation.mCurrent;
    b.mFovIndex = static_cast<float>(mFovIndex);
}

// 0xb4f630 (ret 4): a valid bookmark `index` becomes the targets (point, orientation, field of view), both motions on,
// the look orientation set from it and the heading taken from its angles.
void cTSCameraSmoothFirstPersonController::RestoreBookmark(uint32_t index)
{
    if (index > 6 || !mBookmarks[index].mValid) return;
    const cTSCameraFirstPersonBookmark &b = mBookmarks[index];
    mPoint.SetTarget(b.mPoint);
    mRotation.SetTarget(b.mOrientation);
    mFovIndex = static_cast<int32_t>(b.mFovIndex);
    mFov.SetTarget(mFovs[mFovIndex]);
    mTranslationActive = true;
    mOrientationActive = true;
    math::Quaternion q = b.mOrientation;
    SetLookOrientation(&q);
    float angles[3];
    QuaternionToEulerAngles(angles, &q);
    mPitch = angles[0];
    mHeading = angles[2];
}

// 0xb504a0 (ret 4): with the translation on, the keys' velocity (scaled by the sensitivity between its minimum and one)
// becomes the velocity's target; when moving, the point steps by the current velocity in the camera's frame (forward the
// orientation's y flattened onto the ground, up z, sideways their cross) and becomes the point's target; the controller's
// position is then the point's current value. With the translation off, nothing changes.
void cTSCameraSmoothFirstPersonController::StepTranslation(uint32_t)
{
    if (mTranslationActive) {
        const float s = (1.0f - mVelocitySensitivityMin) * mVelocitySensitivity + mVelocitySensitivityMin;
        const nGZCompGeom::Vec3 v{mMaxVelocity * mInputX * s, mMaxVelocity * mInputY * s, mMaxVelocity * mInputZ * s};
        mVelocity.SetTarget(v);
        const float len = static_cast<float>(std::sqrt(static_cast<double>(v.y * v.y + v.x * v.x + v.z * v.z)));
        if (len != 0.0f) {
            nGZCompGeom::Vec3 f{0.0f, 1.0f, 0.0f}; // the image's 0x107a7ac
            simgeom::RotateByQuaternion(&f.x, &mRotation.mCurrent.x);
            f.z = 0.0f;
            const nGZCompGeom::Vec3 u{0.0f, 0.0f, 1.0f}; // 0x107a7b8
            const nGZCompGeom::Vec3 vel = mVelocity.mCurrent;
            const nGZCompGeom::Vec3 pt = mPoint.mCurrent;
            nGZCompGeom::Vec3 p;
            p.x = ((f.x * vel.y + pt.x) - (u.y * f.z - f.y * u.z) * vel.x) + vel.z * u.x;
            p.y = ((f.y * vel.y + pt.y) - (f.x * u.z - u.x * f.z) * vel.x) + u.y * vel.z;
            p.z = ((f.z * vel.y + pt.z) - (f.y * u.x - f.x * u.y) * vel.x) + u.z * vel.z;
            AdjustPoint(&p);
            mPoint.SetTarget(p);
            if (!mPointPlaced) {
                mPoint.mCurrent = p;
                mPointPlaced = true;
            }
        }
        const nGZCompGeom::Vec3 c = mPoint.mCurrent;
        SetPosition(&c);
    }
}

// 0xb50930 (ret 4): with the orientation on, the look orientation becomes the rotation's target (and, the first time,
// its current value), and the controller's orientation is the rotation's current value. Off, nothing changes.
void cTSCameraSmoothFirstPersonController::StepOrientation(uint32_t)
{
    if (mOrientationActive) {
        math::Quaternion t;
        mRotation.SetTarget(*GetLookOrientation(&t));
        if (!mOrientationPlaced) {
            mOrientationPlaced = true;
            math::Quaternion t2;
            mRotation.mCurrent = *GetLookOrientation(&t2);
        }
        const math::Quaternion q = mRotation.mCurrent;
        SetOrientation(&q);
    }
}

// 0xb503e0 (ret 4): the point and rotation one frame on (the rotation normalised), then the velocity and field of view.
void cTSCameraSmoothFirstPersonController::StepSmoothers(uint32_t ms)
{
    mPoint.Step(ms);
    mRotation.Step(ms);
    math::Quaternion &r = mRotation.mCurrent;
    const float inv =
        1.0f / static_cast<float>(std::sqrt(static_cast<double>(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w)));
    r.x = inv * r.x;
    r.y = inv * r.y;
    r.z = inv * r.z;
    r.w = inv * r.w;
    mVelocity.Step(ms);
    mFov.Step(ms);
}

// 0xb509c0 (ret 4): the mouse capture brought up to date, then the viewer (when given) takes the position, orientation,
// clip planes and field of view.
void cTSCameraSmoothFirstPersonController::ApplyToViewer(nGZSceneGraph::cIViewerRefNode *viewer)
{
    UpdateMouseCapture();
    if (!viewer) return;
    const nGZCompGeom::Vec3 p = GetPosition();
    viewer->SetTranslation(&p.x);
    const math::Quaternion q = GetOrientation();
    viewer->SetRotation(&q.x);
    viewer->SetNearFar(0, mNearClip, mFarClip);
    viewer->SetPerspective(0, FieldOfView());
}

// 0xb50190 (ret 4).
void cTSCameraSmoothFirstPersonController::SetMouseLook(bool enable) { mMouseLook = enable; }

// 0xb50220 (ret 8).
void cTSCameraSmoothFirstPersonController::SetMouseCapture(bool a, bool capture)
{
    mUnidentified2c4 = a;
    mCaptureWanted = capture;
    UpdateMouseCapture();
}

// 0xb50880: the mouse is captured while wanted, not blocked and the canvas is active: the cursor held at the canvas's
// centre, and on a change the cursor shown or hidden and the input service told.
void cTSCameraSmoothFirstPersonController::UpdateMouseCapture()
{
    const bool want = mCaptureWanted && !mMessageBlocked && mCanvasActive;
    auto *const manager = As<ifaces::cIGZWinMgr>(GetCachedServiceObjectD());
    if (want) manager->SetCursorPos(mCentreX, mCentreY);
    if (mCaptured != want) {
        auto *const cursors = As<ifaces::cRZCursorManager>(manager->GetCursorManager());
        if (want)
            cursors->HideCursor();
        else
            cursors->ShowCursor();
        mCaptured = want;
        auto *const main = As<ifaces::cIGZWin>(manager->GetMainWindow());
        if (void *const window = main->GetChildWindowFromIDRecursive(0x480e8304u))
            As<ifaces::cIGZWin>(window)->SetFlag(0x200000u, want);
    }
}

// 0xb501a0 (ret 4): the look orientation, on the near side of the previous one (negated unless their dot product is at
// least zero).
void cTSCameraSmoothFirstPersonController::SetLookOrientation(const math::Quaternion *orientation)
{
    const math::Quaternion previous = mLook;
    const math::Quaternion q = *orientation;
    if (0.0f <= nGZCompGeom::Dot4(&q.x, &previous.x)) {
        mLook = *orientation;
        return;
    }
    mLook.x = -q.x;
    mLook.y = -q.y;
    mLook.z = -q.z;
    mLook.w = -q.w;
}

// 0xb4f1b0 (ret 4).
math::Quaternion *cTSCameraSmoothFirstPersonController::GetLookOrientation(math::Quaternion *out)
{
    *out = mLook;
    return out;
}

// 0xb50130 (ret 4): clamped to +-the limit when there is one (raised to -limit first, then lowered to the limit).
void cTSCameraSmoothFirstPersonController::SetHeading(float heading)
{
    mHeading = heading;
    if (mHeadingLimit != 0.0f) {
        if (mHeading < -mHeadingLimit) mHeading = -mHeadingLimit;
        if (mHeadingLimit < mHeading) mHeading = mHeadingLimit;
    }
}

// 0xb50250 (ret 4): raised to the lower limit, lowered to the upper (each when non-zero).
void cTSCameraSmoothFirstPersonController::SetPitch(float pitch)
{
    mPitch = pitch;
    if (mLowerPitchLimit != 0.0f && mPitch < mLowerPitchLimit) mPitch = mLowerPitchLimit;
    if (mUpperPitchLimit != 0.0f && mUpperPitchLimit < mPitch) mPitch = mUpperPitchLimit;
}

// 0xb507f0: the look orientation from the pitch and heading.
void cTSCameraSmoothFirstPersonController::ApplyHeadingPitch()
{
    float m[9];
    nGZCompGeom::EulerAnglesToMatrix3(m, mPitch, 0.0f, mHeading);
    math::Quaternion q;
    nGZSceneGraph::indexedmesh::QuaternionFromMatrix(&q.x, m);
    SetLookOrientation(&q);
}

// 0xb4fb40 (ret 4).
void cTSCameraSmoothFirstPersonController::SetPlaced(bool placed)
{
    mPointPlaced = placed;
    mOrientationPlaced = placed;
}

// 0xb502b0 (ret 4): only 0..1 taken.
void cTSCameraSmoothFirstPersonController::SetVelocitySensitivity(float value)
{
    if (0.0f <= value && value <= 1.0f) mVelocitySensitivity = value;
}

// ---- cIGZUnknown / cIAbstractBehavior ----

// 0xb4f260 (ret 8): the interface itself (counted), else the generic controller's.
bool cTSCameraSmoothFirstPersonController::QueryInterface(uint32_t iid, void **out)
{
    if (iid == cITSCameraSmoothFirstPersonController::kIid) {
        *out = this;
        AddRef();
        return true;
    }
    return cTSCameraGenericController::QueryInterface(iid, out);
}

// 0xb4e420 / 0xb4f3f0: the generic controller's template's count.
uint32_t cTSCameraSmoothFirstPersonController::AddRef() { return cTSCameraGenericControllerBehavior::AddRef(); }
uint32_t cTSCameraSmoothFirstPersonController::Release() { return cTSCameraGenericControllerBehavior::Release(); }

// 0xb4eca0 (ret 0x10): the template's connection sync, then the canvas events: 1 / 2 the canvas active or not; a mouse
// move (with the mouse look on and not blocked) away from the centre turns the heading and pitch by the move.
void cTSCameraSmoothFirstPersonController::OnEvent(uint32_t type, uint32_t arg1, void *data, cIGZUnknown *arg3)
{
    Own::OnEvent(type, arg1, data, arg3);
    if (type == fpcamevents::kCanvasEvent.mId) {
        const uint32_t code = static_cast<nGZGraphic4::cCanvasEvent *>(data)->mCode;
        if (code == 1)
            mCanvasActive = true;
        else if (code == 2)
            mCanvasActive = false;
    } else if (type == fpcamevents::kMouseEvent.mId) {
        nGZGraphic4::cMouseEvent local(0, 0, 0, 0, false, 0, 0.0f);
        static_cast<nGZEvent::cIEventHeader *>(data)->CloneInto(&local);
        if (local.mKind == kMouseMoved && mMouseLook && !mMessageBlocked &&
            (static_cast<float>(local.mX) != static_cast<float>(mCentreX) ||
             static_cast<float>(local.mY) != static_cast<float>(mCentreY))) {
            mHeading -= (static_cast<float>(local.mX) - static_cast<float>(mCentreX)) * mHeadingSensitivity;
            mPitch -= (static_cast<float>(local.mY) - static_cast<float>(mCentreY)) * mPitchSensitivity;
            SetHeading(mHeading);
            SetPitch(mPitch);
            ApplyHeadingPitch();
        }
    }
}

// 0xb4ee40 (ret 0xc): a point query (0xbb661105) aims the point, an orientation query (0xccb772e6) aims the rotation
// (on the near side of the current one); everything else is the generic controller's (no answer).
bool cTSCameraSmoothFirstPersonController::OnQuery(uint32_t type, uint32_t arg1, void *data)
{
    auto *const body = static_cast<uint8_t *>(data) + 4; // past the event body's vtable
    switch (type) {
    case 0xbb661105:
        mPoint.SetTarget(*reinterpret_cast<const nGZCompGeom::Vec3 *>(body));
        mTranslationActive = true;
        return true;
    case 0xccb772e6: {
        math::Quaternion q = *reinterpret_cast<const math::Quaternion *>(body);
        // Unordered counts as below (comiss, jb): a NaN dot product negates too (lane 261125b).
        if (!(0.0f <= nGZCompGeom::Dot4(&q.x, &mRotation.mCurrent.x))) {
            q.x = -q.x;
            q.y = -q.y;
            q.z = -q.z;
            q.w = -q.w;
        }
        mRotation.SetTarget(q);
        mOrientationActive = true;
        return true;
    }
    default: return cTSCameraGenericController::OnQuery(type, arg1, data);
    }
}

// 0xb4f1d0: the registry's size.
uint32_t cTSCameraSmoothFirstPersonController::GetEventCount()
{
    return static_cast<uint32_t>(cTSCameraSmoothFirstPersonControllerRegistry::Registry()->size());
}

// 0xb4e440 (ret 4, the range by value): every id of the registry, in order (the end iterator made first).
nGZEvent::cAttributeIDRange cTSCameraSmoothFirstPersonController::GetEventIds()
{
    using Registry = cTSCameraSmoothFirstPersonControllerRegistry;
    nGZEvent::behavior_mt::EventIdList *const ids = new nGZEvent::behavior_mt::EventIdList;
    ids->AddRef();
    for (auto it = Registry::Registry()->begin(); it != Registry::Registry()->end(); ++it) ids->mIds.push_back(it->first);
    nGZEvent::cIAttributeIDIterator *const last = nGZEvent::behavior_mt::NewIdIterator(ids, ids->mIds.data() + ids->mIds.size());
    nGZEvent::cIAttributeIDIterator *const first = nGZEvent::behavior_mt::NewIdIterator(ids, ids->mIds.data());
    const nGZEvent::cAttributeIDRange range = nGZEvent::MakeIteratorRange(first, last);
    ids->Release();
    return range;
}

// 0xb4e6c0 (ret 8): the event's record, else the first-person copy's missing record 0x107a778.
nGZEvent::cEventAttribute cTSCameraSmoothFirstPersonController::GetEventAttribute(uint32_t event)
{
    using Registry = cTSCameraSmoothFirstPersonControllerRegistry;
    const auto found = Registry::Registry()->find(event);
    if (found != Registry::Registry()->end()) return found->second;
    return ts2_rva_107a778;
}

// ---- messages ----

// 0xb4e8a0 (ret 4): 0x62ba7b42 blocks the camera; 0x62ba7b43 with a zero fourth word unblocks it, snapping the point
// and rotation to their targets and stopping the keys. Every message is handled.
bool cTSCameraSmoothFirstPersonController::DoMessage(cGZMessage *message)
{
    if (message->mId == kMessageOn) {
        mMessageBlocked = true;
    } else if (message->mId == kMessageOff && message->mData3 == 0) {
        mPoint.mCurrent = mPoint.mTarget;
        mMessageBlocked = false;
        mInputX = 0.0f;
        mInputY = 0.0f;
        mInputZ = 0.0f;
        mRotation.mCurrent = mRotation.mTarget;
    }
    return true;
}

// 0xb4e910 (ret 4): the keys set the inputs, the field-of-view messages step the index (within the list), the bookmark
// messages save or restore bookmark (first word + 1). Answers false.
bool cTSCameraSmoothFirstPersonController::DoMessage(void *data)
{
    auto *const message = static_cast<cIGZMessage2Standard *>(data);
    switch (message->GetType()) { // receiver: cIGZMessage2Standard
    case kLeftStart: mInputX = -1.0f; break;
    case kRightStart: mInputX = 1.0f; break;
    case kLeftStop:
    case kRightStop: mInputX = 0.0f; break;
    case kBackStart: mInputY = -1.0f; break;
    case kForwardStart: mInputY = 1.0f; break;
    case kBackStop:
    case kForwardStop: mInputY = 0.0f; break;
    case kDownStart: mInputZ = -1.0f; break;
    case kUpStart: mInputZ = 1.0f; break;
    case kDownStop:
    case kUpStop: mInputZ = 0.0f; break;
    case kNextFov: {
        const int32_t count = static_cast<int32_t>(mFovs.size());
        if (count != 0 && mFovIndex < count - 1) {
            ++mFovIndex;
            mFov.SetTarget(mFovs[mFovIndex]);
        }
        break;
    }
    case kPreviousFov:
        if (!mFovs.empty() && mFovIndex >= 1) {
            --mFovIndex;
            mFov.SetTarget(mFovs[mFovIndex]);
        }
        break;
    case kSaveBookmark: SaveBookmark(message->GetData1() + 1); break;
    case kRestoreBookmark: RestoreBookmark(message->GetData1() + 1); break;
    default: break;
    }
    return false;
}

// ---- cITSCameraGenericController ----

// 0xb4ef80: Reset, the input messages, the two block messages; true.
bool cTSCameraSmoothFirstPersonController::Init()
{
    Reset();
    for (uint32_t id : kInputMessageIds) AddMessageId(id);
    GetMessageServer()->AddNotification(static_cast<cIGZMessageTarget *>(this), kMessageOn);
    GetMessageServer()->AddNotification(static_cast<cIGZMessageTarget *>(this), kMessageOff);
    return true;
}

// 0xb502e0: the two block messages off, then the generic Shutdown.
bool cTSCameraSmoothFirstPersonController::Shutdown()
{
    GetMessageServer()->RemoveNotification(static_cast<cIGZMessageTarget *>(this), kMessageOn);
    GetMessageServer()->RemoveNotification(static_cast<cIGZMessageTarget *>(this), kMessageOff);
    return cTSCameraGenericController::Shutdown();
}

// 0xb4fb60 (ret 4): the generic CopyParams, the fields of view and clip planes when given, then the ini parameters
// (each smoother's steps and smallest change in pairs, both needed; the limits in degrees).
void cTSCameraSmoothFirstPersonController::CopyParams(const void *source)
{
    cTSCameraGenericController::CopyParams(source);
    const auto *const params = static_cast<const cTSCameraFirstPersonParams *>(source);
    if (!params->mFovs.empty()) mFovs = params->mFovs;
    if (!params->mNearClips.empty()) {
        mNearClip = params->mNearClips.front();
        mFarClip = params->mFarClips.front();
    }
    // The parameter values are raw words: the floats are read into floats.
    const auto get = [this](const char *name, float *value) { GetParam(name, reinterpret_cast<uint32_t *>(value)); };
    if (HasParam("defaultminchange")) {
        float change;
        get("defaultminchange", &change);
        SetMinChange(mRotation, change);
        SetMinChange(mPoint, change);
        SetMinChange(mVelocity, change);
        SetMinChange(mFov, change);
    }
    if (HasParam("mouseheadingsensitivity")) get("mouseheadingsensitivity", &mHeadingSensitivity);
    if (HasParam("mousepitchsensitivity")) get("mousepitchsensitivity", &mPitchSensitivity);
    if (HasParam("maxvelocity")) get("maxvelocity", &mMaxVelocity);
    // A smoother's steps (a float in the ini, truncated through 64 bits) and smallest change, when both are given.
    const auto lerp = [&](const char *minChange, const char *steps, auto &smoother) {
        if (HasParam(minChange) && HasParam(steps)) {
            float change, count;
            get(minChange, &change);
            get(steps, &count);
            smoother.mMinChange = change;
            smoother.mMinChangeSq = change * change;
            smoother.mSteps = static_cast<int32_t>(static_cast<int64_t>(count));
        }
    };
    lerp("orientationminchange", "orientationsteps", mRotation);
    lerp("translationminchange", "translationsteps", mPoint);
    lerp("velocityminchange", "velocitysteps", mVelocity);
    lerp("fovminchange", "fovsteps", mFov);
    if (HasParam("upperpitchlimit")) {
        get("upperpitchlimit", &mUpperPitchLimit);
        mUpperPitchLimit *= kDegreesToRadians;
    }
    if (HasParam("lowerpitchlimit")) {
        get("lowerpitchlimit", &mLowerPitchLimit);
        mLowerPitchLimit *= kDegreesToRadians;
    }
    if (HasParam("headinglimit")) {
        get("headinglimit", &mHeadingLimit);
        mHeadingLimit *= kDegreesToRadians;
    }
    if (HasParam("velocitysensitivitymin")) get("velocitysensitivitymin", &mVelocitySensitivityMin);
}

// 0xb4f970 (ret 8): the generic EnableMessages, then on enabling: the three canvas events connected to this behaviour,
// the field of view aimed at the current index, the mouse centre from the canvas's rectangle and the look orientation
// the identity. On disabling: the capture and placement off, the events disconnected, the keys stopped.
void cTSCameraSmoothFirstPersonController::EnableMessages(bool enable, void *context)
{
    cTSCameraGenericController::EnableMessages(enable, context);
    cITSCameraSmoothFirstPersonController *const self = this;
    if (enable) {
        ScopedRef canvas{nullptr};
        GetCanvasService(&canvas);
        if (canvas.mObject)
            for (uint32_t id : kCanvasEventIds) As<ifaces::cICanvasW32>(canvas.mObject)->Connect(id, self, id);
        mFov.SetTarget(mFovs[mFovIndex]);
        int32_t r[4];
        // ORIGINAL-BUG: 0xb4f970 asks the canvas for its rectangle without a null check.
        As<ifaces::cICanvasW32>(canvas.mObject)->GetClientRect(r);
        mUnidentified254 = 0;
        mCentreX = (r[2] - r[0]) / 2;
        mCentreY = (r[3] - r[1]) / 2;
        mLook = kIdentity;
        canvas.ReleaseObject();
    } else {
        SetMouseCapture(false, false);
        SetPlaced(false);
        ScopedRef canvas{nullptr};
        GetCanvasService(&canvas);
        if (canvas.mObject)
            for (uint32_t id : kCanvasEventIds) As<ifaces::cICanvasW32>(canvas.mObject)->Disconnect(id, self, id);
        mInputX = 0.0f;
        mInputY = 0.0f;
        mInputZ = 0.0f;
        canvas.ReleaseObject();
    }
}

// 0xb4f410: the generic Reset, then every setting back to its default (the smoothers snapped to zero and the identity).
void cTSCameraSmoothFirstPersonController::Reset()
{
    cTSCameraGenericController::Reset();
    mStateLoaded = false;
    mUnidentified199 = false; // written with mStateLoaded as one word
    mCentreX = 0;
    mCentreY = 0;
    mInputX = 0.0f;
    mInputY = 0.0f;
    mInputZ = 0.0f;
    mUnidentified258 = kZero;
    mMaxVelocity = 10.0f;
    mHeadingSensitivity = Bits(0x3b9374bc); // 0.0045
    mPitchSensitivity = Bits(0x3a83126f);   // 0.001
    mUnidentified254 = 0;
    mHeading = 0.0f;
    mPitch = 0.0f;
    mFovs.clear();
    mFovs.push_back(Bits(0x3f860a92)); // 60 degrees
    mFovIndex = 0;
    mNearClip = Bits(0x3e19999a); // 0.15
    mFarClip = 2000.0f;
    for (cTSCameraFirstPersonBookmark &b : mBookmarks) b.mValid = false;
    mTranslationActive = false;
    mPoint.SetTarget(kZero);
    mPoint.mCurrent = kZero;
    mOrientationActive = false;
    mRotation.SetTarget(kIdentity);
    mRotation.mCurrent = kIdentity;
    const auto smoothing = [](auto &s, int32_t steps) {
        s.mSteps = steps;
        s.mMinChangeSq = Bits(0x38d1b717); // 0.0001
        s.mMinChange = Bits(0x3c23d70a);   // 0.01
    };
    smoothing(mRotation, 10);
    smoothing(mPoint, 100);
    smoothing(mVelocity, 5);
    smoothing(mFov, 30);
    mUpperPitchLimit = Bits(0x3f060a92); // 30 degrees
    mLowerPitchLimit = Bits(0x3f060a92);
    mHeadingLimit = 0.0f;
    mPointPlaced = false;
    mOrientationPlaced = false;
    mVelocitySensitivity = 1.0f;
    mVelocitySensitivityMin = 0.25f;
}

// 0xb50350 (ret 8): blocked, the point and rotation snap and the keys stop; otherwise the motions step. Then the viewer
// takes the camera and the generic Update runs.
void cTSCameraSmoothFirstPersonController::Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer)
{
    if (mMessageBlocked) {
        mPoint.mCurrent = mPoint.mTarget;
        mInputX = 0.0f;
        mInputY = 0.0f;
        mInputZ = 0.0f;
        mRotation.mCurrent = mRotation.mTarget;
    } else {
        StepTranslation(ms);
        StepOrientation(ms);
        StepSmoothers(ms);
    }
    ApplyToViewer(viewer);
    cTSCameraGenericController::Update(ms, viewer);
}

// 0xb4f7a0 (ret 4): 64 zero bytes, the current camera as bookmark 0, a version (1) and the seven bookmarks (a valid flag,
// then the point, orientation, field-of-view index and two words).
bool cTSCameraSmoothFirstPersonController::SaveState(ifaces::cIGZOStream *stream)
{
    for (int i = 0; i < 0x40; ++i) stream->SetUint8(0);
    SaveBookmark(0);
    stream->SetUint8(1);
    stream->SetUint8(kBookmarks);
    for (const cTSCameraFirstPersonBookmark &b : mBookmarks) {
        stream->SetUint8(b.mValid);
        if (b.mValid) {
            nGZCompGeom::WriteVec3(stream, &b.mPoint);
            WriteQuaternion(stream, &b.mOrientation);
            stream->SetFloat32(b.mFovIndex);
            stream->SetSint32(b.mLevel);
            stream->SetSint32(b.mView);
        }
    }
    return true;
}

// 0xb4f0c0 (ret 4): SaveState's layout read back (at most seven bookmarks), then bookmark 0 restored and snapped to.
bool cTSCameraSmoothFirstPersonController::LoadState(ifaces::cIGZIStream *stream)
{
    stream->Skip(0x40);
    uint8_t version = 0; // stream locals start at 0 (uninitialised in the original): a silent stream reads no bookmarks
    stream->GetUint8(&version);
    uint8_t count = 0;
    stream->GetUint8(&count);
    if (count > kBookmarks) count = kBookmarks;
    for (uint32_t i = 0; i < count; ++i) {
        cTSCameraFirstPersonBookmark &b = mBookmarks[i];
        uint8_t valid = 0;
        stream->GetUint8(&valid);
        b.mValid = valid != 0;
        if (b.mValid) {
            nGZCompGeom::ReadVec3(stream, &b.mPoint);
            ReadQuaternion(stream, &b.mOrientation);
            stream->GetFloat32(&b.mFovIndex);
            stream->GetSint32(&b.mLevel);
            stream->GetSint32(&b.mView);
        }
    }
    RestoreBookmark(0);
    mPoint.mCurrent = mPoint.mTarget;
    mRotation.mCurrent = mRotation.mTarget;
    mStateLoaded = true;
    return true;
}

// 0xa22660 (through shared_vf_a2264d; folded, not hooked): the field of view's current value.
float cTSCameraSmoothFirstPersonController::FieldOfView() { return mFov.mCurrent; }

// ---- the hooks' entry points ----

using A = cTSCameraSmoothFirstPersonControllerAdapters;

void *__fastcall A::Delete(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothFirstPersonController::~cTSCameraSmoothFirstPersonController();
    if (flags & 1) ::operator delete(self, sizeof(Self)); // sized, 0x2f0, as the original
    return self;
}

bool __fastcall A::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSCameraSmoothFirstPersonController::QueryInterface(iid, out);
}
void __fastcall A::OnEvent(Self *self, void *, uint32_t type, uint32_t arg1, void *data, cIGZUnknown *arg3)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothFirstPersonController::OnEvent(type, arg1, data, arg3);
}
bool __fastcall A::OnQuery(Self *self, void *, uint32_t type, uint32_t arg1, void *data)
{
    [[msvc::forceinline_calls]] return self->cTSCameraSmoothFirstPersonController::OnQuery(type, arg1, data);
}
uint32_t __fastcall A::GetEventCount(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSCameraSmoothFirstPersonController::GetEventCount();
}
nGZEvent::cAttributeIDRange *__fastcall A::GetEventIds(Self *self, void *, nGZEvent::cAttributeIDRange *out)
{
    [[msvc::forceinline_calls]] *out = self->cTSCameraSmoothFirstPersonController::GetEventIds();
    return out;
}
nGZEvent::cEventAttribute *__fastcall A::GetEventAttribute(Self *self, void *, nGZEvent::cEventAttribute *out,
                                                           uint32_t event)
{
    [[msvc::forceinline_calls]] *out = self->cTSCameraSmoothFirstPersonController::GetEventAttribute(event);
    return out;
}
void __fastcall A::SaveBookmark(Self *self, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothFirstPersonController::SaveBookmark(index);
}
void __fastcall A::RestoreBookmark(Self *self, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothFirstPersonController::RestoreBookmark(index);
}
void __fastcall A::StepTranslation(Self *self, void *, uint32_t ms)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothFirstPersonController::StepTranslation(ms);
}
void __fastcall A::StepOrientation(Self *self, void *, uint32_t ms)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothFirstPersonController::StepOrientation(ms);
}
void __fastcall A::StepSmoothers(Self *self, void *, uint32_t ms)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothFirstPersonController::StepSmoothers(ms);
}
void __fastcall A::ApplyToViewer(Self *self, void *, nGZSceneGraph::cIViewerRefNode *viewer)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothFirstPersonController::ApplyToViewer(viewer);
}
void __fastcall A::SetMouseLook(Self *self, void *, bool enable)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothFirstPersonController::SetMouseLook(enable);
}
void __fastcall A::SetMouseCapture(Self *self, void *, bool a, bool capture)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothFirstPersonController::SetMouseCapture(a, capture);
}
void __fastcall A::UpdateMouseCapture(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothFirstPersonController::UpdateMouseCapture();
}
void __fastcall A::SetLookOrientation(Self *self, void *, const math::Quaternion *q)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothFirstPersonController::SetLookOrientation(q);
}
math::Quaternion *__fastcall A::GetLookOrientation(Self *self, void *, math::Quaternion *out)
{
    [[msvc::forceinline_calls]] return self->cTSCameraSmoothFirstPersonController::GetLookOrientation(out);
}
void __fastcall A::SetHeading(Self *self, void *, float heading)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothFirstPersonController::SetHeading(heading);
}
void __fastcall A::SetPitch(Self *self, void *, float pitch)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothFirstPersonController::SetPitch(pitch);
}
void __fastcall A::ApplyHeadingPitch(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothFirstPersonController::ApplyHeadingPitch();
}
void __fastcall A::SetPlaced(Self *self, void *, bool placed)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothFirstPersonController::SetPlaced(placed);
}
void __fastcall A::SetVelocitySensitivity(Self *self, void *, float value)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothFirstPersonController::SetVelocitySensitivity(value);
}
bool __fastcall A::DoMessage(void *face, void *, cGZMessage *message)
{
    [[msvc::forceinline_calls]] return At(face, Self::kMessageTargetOffset)
        ->cTSCameraSmoothFirstPersonController::DoMessage(message);
}
bool __fastcall A::DoMessage2(void *face, void *, void *message)
{
    [[msvc::forceinline_calls]] return At(face, Self::kMessage2Offset)
        ->cTSCameraSmoothFirstPersonController::DoMessage(message);
}
bool __fastcall A::Init(void *face, void *)
{
    [[msvc::forceinline_calls]] return At(face, Self::kGenericOffset)->cTSCameraSmoothFirstPersonController::Init();
}
bool __fastcall A::Shutdown(void *face, void *)
{
    [[msvc::forceinline_calls]] return At(face, Self::kGenericOffset)->cTSCameraSmoothFirstPersonController::Shutdown();
}
void __fastcall A::CopyParams(void *face, void *, const void *source)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->cTSCameraSmoothFirstPersonController::CopyParams(source);
}
void __fastcall A::EnableMessages(void *face, void *, bool enable, void *context)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)
        ->cTSCameraSmoothFirstPersonController::EnableMessages(enable, context);
}
void __fastcall A::Reset(void *face, void *)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->cTSCameraSmoothFirstPersonController::Reset();
}
void __fastcall A::Update(void *face, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer)
{
    At(face, Self::kGenericOffset)->cTSCameraSmoothFirstPersonController::Update(ms, viewer);
}
bool __fastcall A::SaveState(void *face, void *, ifaces::cIGZOStream *stream)
{
    return At(face, Self::kGenericOffset)->cTSCameraSmoothFirstPersonController::SaveState(stream);
}
bool __fastcall A::LoadState(void *face, void *, ifaces::cIGZIStream *stream)
{
    return At(face, Self::kGenericOffset)->cTSCameraSmoothFirstPersonController::LoadState(stream);
}
