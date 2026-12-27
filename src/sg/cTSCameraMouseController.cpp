// cTSCameraMouseController as a whole class (lane 261127d). Layout, faces and hook decisions:
// src/sg/cTSCameraMouseController.h.
#include "sg/cTSCameraMouseController.h"

#include "compgeom/Frames.h" // AddInOrder
#include "compgeom/Rigid.h" // RotateByQuaternionOrdered
#include "game/vtable.h"    // RawSlot
#include "gz/cInputDeviceMap.h" // cIInputDeviceMap, cMotionKey, cVectorEvent
#include "misc/Quaternion.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h" // GrowByShapeBounds
#include "sg/cIViewerRefNode.h"
#include "sg/cTSCameraSmoothFirstPersonController.h" // cTSCameraFirstPersonParams, fpcamevents::kMouseEvent
#include "sg/cTSCameraSmoothSims1Controller.h"       // s1camevents (the drag events' records)

#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>

// 0xcbf920's and 0xcbfad0's hook targets: our constructor's and destructor's code (see the generic controller's note on
// /alternatename).
#pragma comment(linker, "/alternatename:_L261127d_cTSCameraMouseController_Constructor=??0cTSCameraMouseController@@QAE@XZ")
#pragma comment(linker, "/alternatename:_L261127d_cTSCameraMouseController_Destructor=??1cTSCameraMouseController@@UAE@XZ")

using Mouse = cTSCameraMouseController;
static_assert(sizeof(Mouse) == Mouse::kSize, "cTSCameraMouseController size (the deleting destructor frees 0x104)");
static_assert(offsetof(Mouse, mLookPoint) == 0x58, "mLookPoint");
static_assert(offsetof(Mouse, mEyeOffset) == 0x64, "mEyeOffset");
static_assert(offsetof(Mouse, mDragStartX) == 0x70, "mDragStartX");
static_assert(offsetof(Mouse, mUnidentified7c) == 0x7c, "mUnidentified7c");
static_assert(offsetof(Mouse, mPoint) == 0x80, "mPoint");
static_assert(offsetof(Mouse, mHeading) == 0xac, "mHeading");
static_assert(offsetof(Mouse, mPitch) == 0xb0, "mPitch");
static_assert(offsetof(Mouse, mUnidentifiedB4) == 0xb4, "mUnidentifiedB4");
static_assert(offsetof(Mouse, mSavedHeading) == 0xb8, "mSavedHeading");
static_assert(offsetof(Mouse, mSavedEyeOffset) == 0xc0, "mSavedEyeOffset");
static_assert(offsetof(Mouse, mSavedUnidentifiedB4) == 0xcc, "mSavedUnidentifiedB4");
static_assert(offsetof(Mouse, mFieldOfView) == 0xd0, "mFieldOfView");
static_assert(offsetof(Mouse, mFarClip) == 0xd8, "mFarClip");

namespace {

constexpr int32_t kBoundsSkipFlag = 0x1f; // the node flag whose subtrees the bounds leave out

// The registry (the original's map is the game global 0x11077c8; the events' flag 0x11077d4).
bool gEventsRegistered = false;
std::optional<nGZEvent::cEventAttributeMap> gMouseRegistry;

// The seven records RegisterEvents stores, in its order.
const nGZEvent::cEventAttribute *const kMouseEvents[] = {
    &s1camevents::kStartRotMovement,     &s1camevents::kContinueRotMovement,  &s1camevents::kStartTransMovement,
    &s1camevents::kContinueTransMovement, &s1camevents::kStartZoomMovement,   &s1camevents::kContinueZoomMovement,
    &fpcamevents::kMouseEvent,
};

// The rotation axes Update turns about (the image's 0x1087c00 and 0x1087be8, read only there).
constexpr float kHeadingAxis[3] = {0.0f, 0.0f, 1.0f};
constexpr float kPitchAxis[3] = {1.0f, 0.0f, 0.0f};

// The float length of a vector: the double square root of its float sum of squares ((x x + y y) + z z).
float Length(const nGZCompGeom::Vec3 &v)
{
    return static_cast<float>(std::sqrt(static_cast<double>(v.x * v.x + v.y * v.y + v.z * v.z)));
}

} // namespace

// ---- the registry ----

// 0xcbf730: once, the generic controller's events (its holder's constructor 0xb45960; the original hands it the new
// holder object, which it does not read), then each mouse event through RegistryFor.
void __cdecl cTSCameraMouseControllerRegistry::RegisterEvents()
{
    if (gEventsRegistered) return;
    gEventsRegistered = true;
    cTSCameraGenericControllerAdapters::RegisterEvents(nullptr, nullptr);
    for (const nGZEvent::cEventAttribute *record : kMouseEvents) RegistryFor(record->mId, record);
}

// 0xcc0660: RegisterEvents (its flag set before it runs, so its own calls here skip it), the map a copy of the generic
// registry as it then stands, then a non-zero `id` stores `*attribute`.
nGZEvent::cEventAttributeMap *__cdecl cTSCameraMouseControllerRegistry::RegistryFor(uint32_t id,
                                                                                  const nGZEvent::cEventAttribute *attribute)
{
    RegisterEvents();
    if (!gMouseRegistry) gMouseRegistry.emplace(*cTSCameraGenericControllerBehaviorTraits::Registry());
    if (id != 0) (*gMouseRegistry)[id] = *attribute;
    return &*gMouseRegistry;
}

nGZEvent::cEventAttributeMap *cTSCameraMouseControllerRegistry::Registry()
{
    const nGZEvent::cEventAttribute defaults = nGZEvent::behavior_mt::DefaultAttribute();
    return RegistryFor(0, &defaults);
}

void cTSCameraMouseControllerRegistry::ResetRegistryForTest()
{
    gEventsRegistered = false;
    gMouseRegistry.reset();
    cTSCameraGenericControllerBehaviorTraits::ResetRegistryForTest();
}

// ---- construction ----

// 0xcbf920: the virtual bases when most-derived, the generic controller, the five vtables and three vtordisps (the
// compiler's), the look point's smoothing at its defaults (ten steps, zero, not started), the field of view 60 and the
// clip planes 1 and 100, then Reset (qualified). The drag state stays as the allocation left it.
cTSCameraMouseController::cTSCameraMouseController() : mFieldOfView(60.0f), mNearClip(1.0f), mFarClip(100.0f)
{
    cTSCameraMouseController::Reset();
}

// 0xcbfad0: no members to destroy; the generic controller (0xb46130) and, in the deleting destructor 0xcbfb80, the
// template's part (0xb460e0).
cTSCameraMouseController::~cTSCameraMouseController() = default;

// 0xcc02a0: a new object (the library's operator new; null when it fails), answered as the behaviour face.
nGZEvent::cIAbstractBehavior *__cdecl cTSCameraMouseController::Create()
{
    cTSCameraMouseController *const object = new (std::nothrow) cTSCameraMouseController;
    if (!object) return nullptr;
    return static_cast<nGZEvent::cIAbstractBehavior *>(static_cast<cITSCameraGenericController *>(object));
}

// ---- own slots ----

void cTSCameraMouseController::SetTargetPoint(const nGZCompGeom::Vec3 *point) { mPoint.SetTarget(*point); }

void cTSCameraMouseController::SetCurrentPoint(const nGZCompGeom::Vec3 *point)
{
    mPoint.mCurrent = *point;
    mPoint.SetTarget(*point);
}

// 0xcc0ae0: the direction negated and normalised (about zero, at most 1e-8 long: straight along +y), its pitch from the
// arcsine of z and its heading from atan2 of x and y, in half turns. The eye offset's y gains the direction's length (read
// again after the offset is copied, as the original). The result is saved as a drag's start (the +0xb4 word's copy aside).
void cTSCameraMouseController::AimFromDirection(const nGZCompGeom::Vec3 *direction, const nGZCompGeom::Vec3 *offset)
{
    const float length = Length(*direction);
    float nx = 0.0f, ny = 1.0f, nz = 0.0f;
    if (static_cast<double>(length) > 1e-8) {
        const float inverse = 1.0f / length;
        nx = -(direction->x * inverse);
        nz = -(direction->z * inverse);
        ny = -(direction->y * inverse);
    }
    mPitch = -static_cast<float>(std::asin(static_cast<double>(nz))) / kPi;
    mHeading = -static_cast<float>(std::atan2(static_cast<double>(-nx), static_cast<double>(ny))) / kPi;
    mEyeOffset = *offset;
    mEyeOffset.y = Length(*direction) + mEyeOffset.y;
    mSavedHeading = mHeading;
    mSavedPitch = mPitch;
    mSavedEyeOffset = mEyeOffset;
}

nGZCompGeom::Vec3 cTSCameraMouseController::GetCurrentPoint() { return mPoint.mCurrent; }

void cTSCameraMouseController::SetLookPoint(const nGZCompGeom::Vec3 *point) { mLookPoint = *point; }

void cTSCameraMouseController::SetEyeOffset(const nGZCompGeom::Vec3 *offset) { mEyeOffset = *offset; }

// 0xcc0770: the root's shape bounds (an empty box when nothing grows it: a unit box at the origin; a NaN bound counts as
// not empty), the look point snapped to their centre through SetCurrentPoint (own slot 4, virtual) and the eye offset
// 1.1 diagonals back along y.
void cTSCameraMouseController::FrameNode(nGZSceneGraph::cICompositionTreeNode *node)
{
    if (!node) return;
    while (node->GetParent()) node = node->GetParent();
    float box[6] = {FLT_MAX, FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX};
    nGZSceneGraph::GrowByShapeBounds(box, kBoundsSkipFlag, node, node);
    float sx = 1.0f, sy = 1.0f, sz = 1.0f;
    nGZCompGeom::Vec3 centre = {0.0f, 0.0f, 0.0f};
    if (!(box[0] > box[3] || box[1] > box[4] || box[2] > box[5])) {
        sx = box[3] - box[0];
        sy = box[4] - box[1];
        sz = box[5] - box[2];
        centre = {sx * 0.5f + box[0], sy * 0.5f + box[1], sz * 0.5f + box[2]};
    }
    SetCurrentPoint(&centre);
    const float diagonal = static_cast<float>(std::sqrt(static_cast<double>(sy * sy + sx * sx + sz * sz)));
    mEyeOffset = {0.0f, static_cast<float>(static_cast<double>(diagonal) * 1.1), 0.0f};
}

// ---- cIAbstractBehavior ----

// 0xcc0360 (ret 0xc): the drags (`data` a cVectorEvent<int>, the pointer). A start event saves the heading, pitch, eye
// offset and +0xb4 word and the pointer (zeroing +0x78 / +0x7c). A continue event takes the pointer's movement since the
// start over 400 pixels (dx, dy) and applies it to the saved camera: a turn adds dx to the heading and dy to the pitch
// (the pitch then clamped to +-0.5); a pan moves the eye offset's x by 4 dx and its z by -4 dy; a zoom its y by -4 dy.
// Anything else goes to the generic controller (which answers false).
bool cTSCameraMouseController::OnQuery(uint32_t type, uint32_t arg1, void *data)
{
    const auto *const pointer = static_cast<const nGZEvent::cVectorEvent *>(data);
    const auto movement = [](int32_t now, int32_t start) {
        const int32_t pixels = static_cast<int32_t>(static_cast<uint32_t>(now) - static_cast<uint32_t>(start));
        return static_cast<float>(static_cast<double>(pixels) / kPixelsPerHalfTurn);
    };
    switch (type) {
    case kStartTransMovement:
    case kStartZoomMovement:
    case kStartRotMovement:
        mSavedHeading = mHeading;
        mSavedPitch = mPitch;
        mSavedEyeOffset = mEyeOffset;
        mSavedUnidentifiedB4 = mUnidentifiedB4;
        mDragStartX = pointer->mX;
        mDragStartY = pointer->mY;
        mUnidentified7c = 0;
        mUnidentified78 = 0;
        return true;
    case kContinueRotMovement: {
        const float dx = movement(pointer->mX, mDragStartX);
        const float dy = movement(pointer->mY, mDragStartY);
        mPitch = dy + mSavedPitch;
        mHeading = dx + mSavedHeading;
        if (-kPitchLimit > mPitch) mPitch = -kPitchLimit;
        if (mPitch > kPitchLimit) mPitch = kPitchLimit;
        return true;
    }
    case kContinueTransMovement: {
        const float dx = movement(pointer->mX, mDragStartX);
        const float dy = movement(pointer->mY, mDragStartY);
        mEyeOffset = mSavedEyeOffset;
        mEyeOffset.x = static_cast<float>(static_cast<double>(dx) * kDragDistanceScale + static_cast<double>(mEyeOffset.x));
        mEyeOffset.z = static_cast<float>(static_cast<double>(mEyeOffset.z) - static_cast<double>(dy) * kDragDistanceScale);
        return true;
    }
    case kContinueZoomMovement: {
        const float dy = movement(pointer->mY, mDragStartY);
        mEyeOffset = mSavedEyeOffset;
        mEyeOffset.y = static_cast<float>(static_cast<double>(mEyeOffset.y) - static_cast<double>(dy) * kDragDistanceScale);
        return true;
    }
    default: return cTSCameraGenericController::OnQuery(type, arg1, data);
    }
}

// 0xcc0570: the mouse registry's size.
uint32_t cTSCameraMouseController::GetEventCount()
{
    return static_cast<uint32_t>(cTSCameraMouseControllerRegistry::Registry()->size());
}

// 0xcbfbc0 (ret 4, the range by value): every id of the mouse registry, in order (the end iterator made first).
nGZEvent::cAttributeIDRange cTSCameraMouseController::GetEventIds()
{
    using Registry = cTSCameraMouseControllerRegistry;
    nGZEvent::behavior_mt::EventIdList *const ids = new nGZEvent::behavior_mt::EventIdList;
    ids->AddRef();
    for (auto it = Registry::Registry()->begin(); it != Registry::Registry()->end(); ++it) ids->mIds.push_back(it->first);
    nGZEvent::cIAttributeIDIterator *const last = nGZEvent::behavior_mt::NewIdIterator(ids, ids->mIds.data() + ids->mIds.size());
    nGZEvent::cIAttributeIDIterator *const first = nGZEvent::behavior_mt::NewIdIterator(ids, ids->mIds.data());
    const nGZEvent::cAttributeIDRange range = nGZEvent::MakeIteratorRange(first, last);
    ids->Release();
    return range;
}

// 0xcbfe40 (ret 8, the record by value): the event's record from the mouse registry, else the class's missing record
// 0x1087bc0.
nGZEvent::cEventAttribute cTSCameraMouseController::GetEventAttribute(uint32_t event)
{
    using Registry = cTSCameraMouseControllerRegistry;
    const auto found = Registry::Registry()->find(event);
    if (found != Registry::Registry()->end()) return found->second;
    return ts2_rva_1087bc0;
}

// ---- cITSCameraGenericController ----

// 0xcc09e0 (ret 4): the generic CopyParams, then the first near and the first far clip plane, each when its list has one.
void cTSCameraMouseController::CopyParams(const void *source)
{
    cTSCameraGenericController::CopyParams(source);
    const auto *const params = static_cast<const cTSCameraFirstPersonParams *>(source);
    if (!params->mNearClips.empty()) mNearClip = params->mNearClips.front();
    if (!params->mFarClips.empty()) mFarClip = params->mFarClips.front();
}

void cTSCameraMouseController::Reset()
{
    mHeading = 1.275f;    // bits 0x3fa33333
    mPitch = 0.145f;      // bits 0x3e147ae1
    mUnidentifiedB4 = 1.0f;
    mPoint.mMinChangeSq = 0.0001f; // bits 0x38d1b717
    mPoint.mMinChange = 0.01f;     // bits 0x3c23d70a
    mPoint.mSteps = 5;
}

// 0xcc05f0 (ret 4): the scene framed (FrameNode, own slot 9, virtual: a null node too), then for a node the starting
// pitch 0.19444 and heading 1.13889 (35 and 205 degrees in half turns).
void cTSCameraMouseController::PlaceOnScene(nGZSceneGraph::cICompositionTreeNode *node)
{
    FrameNode(node);
    if (!node) return;
    mPitch = 0.194444433f;  // bits 0x3e471c71
    mHeading = 1.13888884f; // bits 0x3f91c71c
}

// 0xcc0ce0 (ret 8): the look point one frame on (and kept as mLookPoint). With a viewer that has an entry: its rotation
// the heading about z then the pitch about x (each negated, in radians), its position the look point (GetCurrentPoint,
// own slot 6, virtual) plus the negated eye offset turned by that rotation, its field of view and clip planes. Then the
// generic Update.
void cTSCameraMouseController::Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer)
{
    mPoint.Step(ms);
    mLookPoint = mPoint.mCurrent;
    if (viewer && static_cast<int32_t>(viewer->GetEntryCount()) >= 1) {
        const nGZCompGeom::Vec3 offset = mEyeOffset;
        const float heading = mHeading;
        const float pitch = mPitch;
        const nGZCompGeom::Vec3 point = GetCurrentPoint();
        const math::Quaternion turn =
            math::Quaternion::FromAxisHalfAngle(kHeadingAxis, static_cast<double>(-heading * kPi * 0.5f));
        math::Quaternion rotation =
            math::Quaternion::FromAxisHalfAngle(kPitchAxis, static_cast<double>(-pitch * kPi * 0.5f));
        rotation.PreMultiplyNormalised(&turn);
        viewer->SetRotation(&rotation.x); // 65, cITransformNode
        nGZCompGeom::Vec3 eye = {-offset.x, -offset.y, -offset.z};
        nGZCompGeom::RotateByQuaternionOrdered(&eye.x, &rotation.x);
        // (x eye first, y and z the point first: the operand order decides which NaN a sum of two NaNs keeps)
        // (AddInOrder: the compiler may swap the operands of a plain +)
        const nGZCompGeom::Vec3 position = {nGZCompGeom::AddInOrder(eye.x, point.x),
                                            nGZCompGeom::AddInOrder(point.y, eye.y),
                                            nGZCompGeom::AddInOrder(point.z, eye.z)};
        viewer->SetTranslation(&position.x); // 64, cITransformNode
        viewer->SetPerspective(0, mFieldOfView * kDegreesToRadians);
        viewer->SetNearFar(0, mNearClip, mFarClip);
    }
    cTSCameraGenericController::Update(ms, viewer);
}

// 0xcbff70 (ret 4): the mouse in the input device map it is given (the generic bindings are not added). Motion mode 0
// (the pointer with a button held): the left button turns, the right zooms, the middle pans; mode 2 (another drag
// binding) pans; the wheel (mode 4) zooms, half a unit per notch, a whole one with modifier set 4. Each in its two
// phases, start then continue; the motion code is mode + (phase + modifiers * 4) * 9.
void cTSCameraMouseController::RegisterBindings(cITSCameraBindingTable *table)
{
    // The generic interface declares the argument as cITSCameraBindingTable; it is the event system's input device map.
    auto *const map = reinterpret_cast<nGZEvent::cIInputDeviceMap *>(table);
    const auto bind = [map](uint32_t mode, uint32_t modifiers, float scale, uint32_t start, uint32_t next) {
        map->MapMotionKey(nGZEvent::cMotionKey{mode, 1, modifiers, scale, mode + (1 + modifiers * 4) * 9}, start);
        map->MapMotionKey(nGZEvent::cMotionKey{mode, 2, modifiers, scale, mode + (2 + modifiers * 4) * 9}, next);
    };
    bind(0, 0, 1.0f, kStartRotMovement, kContinueRotMovement);
    bind(0, 1, 1.0f, kStartZoomMovement, kContinueZoomMovement);
    bind(0, 2, 1.0f, kStartTransMovement, kContinueTransMovement);
    bind(2, 0, 1.0f, kStartTransMovement, kContinueTransMovement);
    bind(4, 0, -0.5f, kStartZoomMovement, kContinueZoomMovement);
    bind(4, 4, -1.0f, kStartZoomMovement, kContinueZoomMovement);
}

// ---- the hooks' entry points ----

using A = cTSCameraMouseControllerAdapters;

void *__fastcall A::Delete(void *face, void *, uint32_t flags)
{
    Self *const self = At(face, Self::kTemplateOffset);
    [[msvc::forceinline_calls]] self->cTSCameraMouseController::~cTSCameraMouseController();
    if (flags & 1) ::operator delete(self, sizeof(Self)); // sized, 0x104, as the original
    return self; // the object's start, as the original leaves in eax
}

void __fastcall A::SetTargetPoint(Self *self, void *, const nGZCompGeom::Vec3 *point)
{
    [[msvc::forceinline_calls]] self->cTSCameraMouseController::SetTargetPoint(point);
}

void __fastcall A::SetCurrentPoint(Self *self, void *, const nGZCompGeom::Vec3 *point)
{
    [[msvc::forceinline_calls]] self->cTSCameraMouseController::SetCurrentPoint(point);
}

void __fastcall A::AimFromDirection(Self *self, void *, const nGZCompGeom::Vec3 *direction, const nGZCompGeom::Vec3 *offset)
{
    [[msvc::forceinline_calls]] self->cTSCameraMouseController::AimFromDirection(direction, offset);
}

nGZCompGeom::Vec3 *__fastcall A::GetCurrentPoint(Self *self, void *, nGZCompGeom::Vec3 *out)
{
    [[msvc::forceinline_calls]] *out = self->cTSCameraMouseController::GetCurrentPoint();
    return out;
}

void __fastcall A::SetLookPoint(Self *self, void *, const nGZCompGeom::Vec3 *point)
{
    [[msvc::forceinline_calls]] self->cTSCameraMouseController::SetLookPoint(point);
}

void __fastcall A::SetEyeOffset(Self *self, void *, const nGZCompGeom::Vec3 *offset)
{
    [[msvc::forceinline_calls]] self->cTSCameraMouseController::SetEyeOffset(offset);
}

void __fastcall A::FrameNode(Self *self, void *, nGZSceneGraph::cICompositionTreeNode *node)
{
    [[msvc::forceinline_calls]] self->cTSCameraMouseController::FrameNode(node);
}

bool __fastcall A::OnQuery(void *face, void *, uint32_t type, uint32_t arg1, void *data)
{
    [[msvc::forceinline_calls]] return FromBehavior(face)->cTSCameraMouseController::OnQuery(type, arg1, data);
}

uint32_t __fastcall A::GetEventCount(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromBehavior(face)->cTSCameraMouseController::GetEventCount();
}

nGZEvent::cAttributeIDRange *__fastcall A::GetEventIds(void *face, void *, nGZEvent::cAttributeIDRange *out)
{
    [[msvc::forceinline_calls]] *out = FromBehavior(face)->cTSCameraMouseController::GetEventIds();
    return out;
}

nGZEvent::cEventAttribute *__fastcall A::GetEventAttribute(void *face, void *, nGZEvent::cEventAttribute *out, uint32_t event)
{
    [[msvc::forceinline_calls]] *out = FromBehavior(face)->cTSCameraMouseController::GetEventAttribute(event);
    return out;
}

void __fastcall A::CopyParams(void *face, void *, const void *source)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraMouseController::CopyParams(source);
}

void __fastcall A::Reset(void *face, void *)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraMouseController::Reset();
}

void __fastcall A::PlaceOnScene(void *face, void *, nGZSceneGraph::cICompositionTreeNode *node)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraMouseController::PlaceOnScene(node);
}

void __fastcall A::Update(void *face, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer)
{
    FromGeneric(face)->cTSCameraMouseController::Update(ms, viewer); // too big to inline usefully
}

void __fastcall A::RegisterBindings(void *face, void *, cITSCameraBindingTable *table)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraMouseController::RegisterBindings(table);
}
