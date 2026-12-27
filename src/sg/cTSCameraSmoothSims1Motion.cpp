// cTSCameraSmoothSims1Controller, second part (lane 261123u): the bookmarks, the saved state, placing the camera on a
// scene and the per-frame motion. Layout, faces and hook decisions: src/sg/cTSCameraSmoothSims1Controller.h.
#include "sg/cTSCameraSmoothSims1Controller.h"

#include "compgeom/LookMatrix.h"
#include "compgeom/Matrix4.h"
#include "compgeom/VecStream.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/SGUtilities.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cViewerRefNodeImpl.h"

#include <cfloat>
#include <cmath>
#include <cstdint>

using Sims1 = cTSCameraSmoothSims1Controller;
static_assert(offsetof(Sims1, mRestoredZoom) == 0x6c, "mRestoredZoom");
static_assert(offsetof(Sims1, mPlaced) == 0x204, "mPlaced");

namespace {

constexpr int32_t kBoundsSkipFlag = 0x1f; // the node flag whose subtrees the bounds leave out

constexpr uint32_t kBookmarkSaved = 0xed5059d3; // the message CaptureBookmark sends
constexpr uint32_t kViewerMoved = 0xad07f2ce;   // the message SetPose posts after moving the viewer node
constexpr float kTwoPi = 6.2831855f;            // 0xda20f0
constexpr float kStillVelocity = 0.001f;        // 0xda20dc: StepPointByVelocity's "not moving"
constexpr float kDefaultFieldOfView = 1.04719758f; // bits 0x3f860a92 (pi / 3, the 60 degrees a viewer's field of view starts at)

// A heading brought into [0, 2pi) by whole turns (the loops the original inlines at each use).
float WrapHeading(float heading)
{
    float wrapped = heading;
    while (0.0f > wrapped) wrapped += kTwoPi;
    while (wrapped >= kTwoPi) wrapped -= kTwoPi;
    return wrapped;
}

// The heading's smoothed value: the target wrapped, but a first value taken unwrapped (RestoreBookmark, PlaceOnScene, PlaceFromViewer).
void SetHeadingTarget(cTSCameraSmoothFloat &move, float heading)
{
    move.mTarget = WrapHeading(heading);
    if (!move.mStarted) {
        move.mCurrent = heading;
        move.mStarted = true;
    }
}

constexpr float kQuarterTurn = 1.5707964f; // 0xda20ec

// A rotation quaternion's three angles (0x1a77c0, ours).
void QuaternionAngles(float *angles, const float *quaternion) { nGZCompGeom::QuaternionToEulerAngles(angles, quaternion); }

} // namespace

// ---- own slots ----

// 0xb4cd90 (ret 8; the arguments unread): the velocity's length, when over 0.001, moves the point's target one smoothing
// span (mSmoothing frames, as an unsigned count) ahead of the current point; otherwise the target is set again as it is.
void cTSCameraSmoothSims1Controller::StepPointByVelocity(uint32_t, nGZSceneGraph::cIViewerRefNode *)
{
    const float lengthSquared = mVelocityX * mVelocityX + mVelocityY * mVelocityY + mVelocityZ * mVelocityZ;
    const float length = static_cast<float>(std::sqrt(static_cast<double>(lengthSquared)));
    if (length > kStillVelocity) {
        const float span = static_cast<float>(static_cast<double>(static_cast<uint32_t>(mSmoothing)));
        const nGZCompGeom::Vec3 ahead = {mPoint.mCurrent.x + mVelocityX * span, mPoint.mCurrent.y + mVelocityY * span,
                                         mPoint.mCurrent.z + mVelocityZ * span};
        SetTargetPoint(&ahead);
    } else {
        SetTargetPoint(&mPoint.mTarget);
    }
}

// 0xb4a920 (ret 4): bookmark `index` (0-6; any other does nothing) filled from the camera's current values (the zoom
// level and heading index with their valid flags, the current heading, zoom, the four smoothed values and the point),
// then message 0xed5059d3 sent through the cached message server.
void cTSCameraSmoothSims1Controller::CaptureBookmark(uint32_t index)
{
    if (index > kBookmarks - 1) return;
    cTSCameraSims1Bookmark &bookmark = mBookmarks[index];
    bookmark.mValid = 1;
    bookmark.mZoomLevel = mZoomLevel;
    bookmark.mZoomLevelValid = mZoomLevelValid;
    bookmark.mZoom = mZoom.mCurrent;
    bookmark.mHeadingIndex = mHeadingIndex;
    bookmark.mHeadingValid = mHeadingValid;
    bookmark.mHeading = mMove.mCurrent;
    bookmark.mNearClip = mNearClip.mCurrent;
    bookmark.mFarClip = mFarClip.mCurrent;
    bookmark.mFieldOfView = mFieldOfView.mCurrent;
    bookmark.mPitchBlend = mPitchBlend.mCurrent;
    bookmark.mPoint = mPoint.mCurrent;

    auto *const message =
        reinterpret_cast<cIGZMessage2Standard *>(new cRZMessage2Standard);
    if (message) message->AddRef();
    // ORIGINAL-BUG: the type is set without the null check the AddRef and Release have (a failed allocation crashes).
    message->SetType(kBookmarkSaved);
    As<ifaces::cIGZMessageServer2>(GetCachedMessageServer())->MessageSend(message);
    if (message) message->Release();
}

// 0xb4a760 (ret 4): a saved bookmark `index` (0-6) made the camera's targets: its zoom level and heading index (with their
// valid flags), its zoom clamped to the levels (kept at +0x6c), its heading (wrapped), the four smoothed values and the
// point; following is then switched off.
void cTSCameraSmoothSims1Controller::RestoreBookmark(uint32_t index)
{
    if (index > kBookmarks - 1) return;
    const cTSCameraSims1Bookmark &bookmark = mBookmarks[index];
    if (!bookmark.mValid) return;
    cITSCameraSmoothSims1Controller *const settings = this;
    settings->SetZoomLevel(bookmark.mZoomLevel);
    mZoomLevelValid = bookmark.mZoomLevelValid;
    const float zoom = ClampToZoomRange(bookmark.mZoom);
    mRestoredZoom = zoom;
    settings->SetHeadingIndex(bookmark.mHeadingIndex);
    mHeadingValid = bookmark.mHeadingValid;
    SetHeadingTarget(mMove, bookmark.mHeading);
    mNearClip.SetTarget(bookmark.mNearClip);
    mFarClip.SetTarget(bookmark.mFarClip);
    mFieldOfView.SetTarget(bookmark.mFieldOfView);
    mPitchBlend.SetTarget(bookmark.mPitchBlend);
    mZoom.SetTarget(zoom);
    SetTargetPoint(&bookmark.mPoint);
    settings->SetFollowEnabled(false);
}

// 0xb49360 (ret 4): another Sims 1 controller's looking state taken over: its orientation and heading offset as they are,
// then each smoothed value (heading, zoom, the four floats, the point) its current value copied and its target set
// (the heading's wrapped). The reference QueryInterface took is released; its count is the answer (0 without one).
uint32_t cTSCameraSmoothSims1Controller::CopyStateFrom(cTSCameraGenericController *other)
{
    cTSCameraSmoothSims1Controller *source = nullptr;
    other->QueryInterface(kIidSelf, reinterpret_cast<void **>(&source));
    if (!source) return 0;
    mOrientationTurn = source->mOrientationTurn;
    mHeadingOffset = source->mHeadingOffset;
    mMove.mCurrent = source->mMove.mCurrent;
    SetHeadingTarget(mMove, source->mMove.mTarget);
    cTSCameraSmoothFloat *const mine[] = {&mZoom, &mNearClip, &mFarClip, &mFieldOfView, &mPitchBlend};
    const cTSCameraSmoothFloat *const theirs[] = {&source->mZoom, &source->mNearClip, &source->mFarClip,
                                                  &source->mFieldOfView, &source->mPitchBlend};
    for (int i = 0; i < 5; ++i) {
        mine[i]->mCurrent = theirs[i]->mCurrent;
        mine[i]->SetTarget(theirs[i]->mTarget);
    }
    mPoint.mCurrent = source->mPoint.mCurrent;
    mPoint.SetTarget(source->mPoint.mTarget);
    return source->Release();
}

// 0xb4cec0 (ret 0x10): the eye and the looking orientation for `distance` from the point (its current value or its
// target, as the heading and the pitch blend). The pitch's tangent is mPitchSlope, or, with interpolation on and pitch
// lists, the tangent of the zoom segment's pitch from list A blended toward list B's by the fourth smoothed value. The
// eye sits `distance` from the point (plus the follow offset) along that slope at the heading plus the offset; the
// orientation looks from the eye at the point (up +z) and is then turned by mOrientationTurn. Returns `orientation`.
math::Quaternion *cTSCameraSmoothSims1Controller::ComputePose(nGZCompGeom::Vec3 *eye, math::Quaternion *orientation,
                                                               float distance, bool current)
{
    float slope = mPitchSlope;
    if (mInterpolationEnabled && !mZoomPitchesA.empty()) {
        int32_t lower;
        uint32_t upper;
        float t;
        ZoomSegment(&lower, &upper, &t, distance);
        const float *const a = mZoomPitchesA.data();
        const float *const b = mZoomPitchesB.data(); // (list B's size unchecked, as the original)
        const float pitchA = (a[upper] - a[lower]) * t + a[lower];
        const float pitchB = (b[upper] - b[lower]) * t + b[lower];
        const float weight = current ? mPitchBlend.mCurrent : mPitchBlend.mTarget;
        slope = static_cast<float>(std::tan(static_cast<double>((pitchB - pitchA) * weight + pitchA)));
    }
    const float across = distance / static_cast<float>(std::sqrt(static_cast<double>(slope * slope + 1.0f)));
    const nGZCompGeom::Vec3 point = current ? mPoint.mCurrent : mPoint.mTarget;
    const nGZCompGeom::Vec3 centre = {point.x + mFollowOffset.x, point.y + mFollowOffset.y, point.z + mFollowOffset.z};
    const float heading = current ? mMove.mCurrent : mMove.mTarget;
    eye->x = static_cast<float>(std::cos(static_cast<double>(heading + mHeadingOffset))) * across + centre.x;
    eye->y = static_cast<float>(std::sin(static_cast<double>(heading + mHeadingOffset))) * across + centre.y;
    eye->z = across * slope + centre.z;
    const nGZCompGeom::Vec3 toward = {centre.x - eye->x, centre.y - eye->y, centre.z - eye->z};
    float look[9];
    nGZCompGeom::LookMatrix(look, &toward, &ts2_rva_10fb36c); // 0x1a50c0, compgeom/LookMatrix.h
    math::Quaternion looking;
    nGZSceneGraph::indexedmesh::QuaternionFromMatrix(&looking.x, look);
    math::Quaternion turned = mOrientationTurn;
    *orientation = *turned.PreMultiplyNormalised(&looking);
    return orientation;
}

// ---- cITSCameraGenericController ----

// 0xb49af0 (ret 4): nothing without a node. Unless a saved state was loaded (+0x204), the point is put (current and
// target) at the centre of the bounds of the node's root (nothing in them: the origin) and, with zoom levels, the zoom at
// the first level and the zoom level the middle one. Then always: the heading set from the heading list at the heading
// index (the current value too) and the zoom level applied again.
void cTSCameraSmoothSims1Controller::PlaceOnScene(nGZSceneGraph::cICompositionTreeNode *node)
{
    if (!node) return;
    cITSCameraSmoothSims1Controller *const settings = this;
    if (!mPlaced) {
        while (node->GetParent()) node = node->GetParent();
        float box[6] = {FLT_MAX, FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX};
        nGZSceneGraph::GrowByShapeBounds(box, kBoundsSkipFlag, node, node);
        nGZCompGeom::Vec3 centre = {0.0f, 0.0f, 0.0f};
        if (!(box[0] > box[3]) && !(box[1] > box[4]) && !(box[2] > box[5]))
            centre = {(box[3] - box[0]) * 0.5f + box[0], (box[4] - box[1]) * 0.5f + box[1], (box[5] - box[2]) * 0.5f + box[2]};
        mPoint.mCurrent = centre;
        mPoint.SetTarget(centre);
        if (!mZoomLevels.empty()) {
            mZoom.mCurrent = mZoomLevels.front();
            settings->SetZoomLevel(static_cast<int32_t>(mZoomLevels.size() / 2));
        }
    }
    // (no check that the heading list holds the index, as the original)
    const float heading = mHeadings.data()[mHeadingIndex];
    mMove.mCurrent = heading;
    SetHeadingTarget(mMove, heading);
    settings->SetZoomLevel(mZoomLevel);
}

// 0xb4aa40 (ret 4): the saved state (LoadState 0xb48f30 reads it): 64 zero bytes, the camera now captured as bookmark 0,
// the version 4 and the count 7, then each bookmark: its valid byte and, when valid, the zoom level, its flag, the zoom,
// the heading index, its flag, the heading, the fourth smoothed value, the point and the two words +0x38 / +0x3c.
bool cTSCameraSmoothSims1Controller::SaveState(ifaces::cIGZOStream *stream)
{
    for (int i = 0; i < 64; ++i) stream->SetUint8(0);
    CaptureBookmark(0);
    stream->SetUint8(4);
    stream->SetUint8(kBookmarks);
    for (const cTSCameraSims1Bookmark &bookmark : mBookmarks) {
        stream->SetUint8(static_cast<uint8_t>(bookmark.mValid));
        if (!bookmark.mValid) continue;
        stream->SetSint32(bookmark.mZoomLevel);
        stream->SetUint8(static_cast<uint8_t>(bookmark.mZoomLevelValid));
        stream->SetFloat32(bookmark.mZoom);
        stream->SetSint32(bookmark.mHeadingIndex);
        stream->SetUint8(static_cast<uint8_t>(bookmark.mHeadingValid));
        stream->SetFloat32(bookmark.mHeading);
        stream->SetFloat32(bookmark.mPitchBlend);
        nGZCompGeom::WriteVec3(stream, &bookmark.mPoint);
        stream->SetSint32(bookmark.mLevel);
        stream->SetSint32(bookmark.mView);
    }
    return true;
}

// 0xb48f30 (ret 4): the saved state read back (SaveState 0xb4aa40 writes it). After the 64-byte header comes a version
// byte. Before version 3 the state is the zoom level, the heading index (both applied through the settings face, the zoom,
// two smoothed values and the heading taken from their lists), the point and, in version 2, the fourth smoothed value
// clamped to [0, 1]; the bookmarks are all cleared. From version 3 on it is a count (at most 7) of bookmarks, each read as
// SaveState wrote it (the two words +0x38 / +0x3c from version 4 on, else -1) and brought into range: the zoom level and
// the zoom to the levels, the heading index wrapped into the heading list, and the first, second and third smoothed values
// set from their lists' first entries (1, 100 and about pi / 3 without them). Bookmark 0 is then restored and every
// smoothed value snapped to its target. Either way the camera counts as placed (PlaceOnScene keeps it) and the answer is true.
bool cTSCameraSmoothSims1Controller::LoadState(ifaces::cIGZIStream *stream)
{
    cITSCameraSmoothSims1Controller *const settings = this;
    stream->Skip(64);
    uint8_t version = 0; // the stream locals start at 0 (uninitialised in the original)
    stream->GetUint8(&version);
    if (version < 3) {
        uint32_t zoomLevel = 0;
        stream->GetUint32(&zoomLevel);
        settings->SetZoomLevel(static_cast<int32_t>(zoomLevel));
        if (mZoomLevels.size() != 0) mZoom.mCurrent = mZoomLevels.front();
        if (!mZoomCurveA.empty()) {
            mNearClip.mCurrent = mZoomCurveA.front();
            mFarClip.mCurrent = *mZoomCurveB.data(); // (list B's size unchecked, as the original)
        }
        uint32_t headingIndex = 0;
        stream->GetUint32(&headingIndex);
        settings->SetHeadingIndex(static_cast<int32_t>(headingIndex));
        mMove.mCurrent = mHeadings.data()[mHeadingIndex]; // (no check that the list is not empty, as the original)
        nGZCompGeom::Vec3 point;
        nGZCompGeom::ReadVec3(stream, &point);
        mPoint.mCurrent = point;
        mPoint.SetTarget(point);
        if (version == 2) {
            float pitchBlend = 0.0f;
            stream->GetFloat32(&pitchBlend);
            if (0.0f > pitchBlend)
                pitchBlend = 0.0f;
            else if (pitchBlend > 1.0f)
                pitchBlend = 1.0f;
            mPitchBlend.mCurrent = pitchBlend;
            mPitchBlend.SetTarget(pitchBlend);
        }
        for (cTSCameraSims1Bookmark &bookmark : mBookmarks) bookmark.mValid = false;
        mPlaced = true;
        return true;
    }

    uint8_t count = 0;
    stream->GetUint8(&count);
    if (count > kBookmarks) count = kBookmarks;
    for (int32_t i = 0; i < count; ++i) {
        cTSCameraSims1Bookmark &bookmark = mBookmarks[i];
        uint8_t flag = 0;
        stream->GetUint8(&flag);
        bookmark.mValid = flag != 0;
        if (!flag) continue;
        stream->GetSint32(&bookmark.mZoomLevel);
        stream->GetUint8(&flag);
        bookmark.mZoomLevelValid = flag != 0;
        stream->GetFloat32(&bookmark.mZoom);
        stream->GetSint32(&bookmark.mHeadingIndex);
        stream->GetUint8(&flag);
        bookmark.mHeadingValid = flag != 0;
        stream->GetFloat32(&bookmark.mHeading);
        stream->GetFloat32(&bookmark.mPitchBlend);
        nGZCompGeom::ReadVec3(stream, &bookmark.mPoint);
        bookmark.mLevel = -1;
        bookmark.mView = -1;
        if (version >= 4) {
            stream->GetSint32(&bookmark.mLevel);
            stream->GetSint32(&bookmark.mView);
        }

        const uint32_t lastLevel = static_cast<uint32_t>(mZoomLevels.size()) - 1;
        if (bookmark.mZoomLevel < 0) bookmark.mZoomLevel = 0;
        if (static_cast<uint32_t>(bookmark.mZoomLevel) > lastLevel) bookmark.mZoomLevel = static_cast<int32_t>(lastLevel);
        // (both ends of the levels read without checking there are any, as the original)
        const float *const levels = mZoomLevels.data();
        const float farthest = levels[0];
        const float nearest = levels[mZoomLevels.size() - 1];
        if (nearest > bookmark.mZoom) bookmark.mZoom = nearest;
        if (bookmark.mZoom > farthest) bookmark.mZoom = farthest;

        const int32_t headings = static_cast<int32_t>(mHeadings.size());
        if (headings > 0) {
            while (bookmark.mHeadingIndex < 0) bookmark.mHeadingIndex += headings;
            while (static_cast<uint32_t>(bookmark.mHeadingIndex) >= static_cast<uint32_t>(headings))
                bookmark.mHeadingIndex -= headings;
        }

        bookmark.mNearClip = 1.0f;
        bookmark.mFarClip = 100.0f;
        if (!mZoomCurveA.empty()) {
            bookmark.mNearClip = mZoomCurveA.front();
            bookmark.mFarClip = *mZoomCurveB.data(); // (list B's size unchecked, as the original)
        }
        bookmark.mFieldOfView = kDefaultFieldOfView;
        if (!mZoomLevels2.empty()) bookmark.mFieldOfView = mZoomLevels2.front();
    }
    RestoreBookmark(0);
    SnapToTargets();
    if (!mZoomLevels.empty()) mZoom.mCurrent = mZoomLevels.front();
    mPlaced = true;
    return true;
}

// 0xb4a000: the camera's defaults. The follow motion is snapped to rest and stopped (the settings slots: no target, off,
// no offset); the pitch is 0.6 and the zoom ramp's B 2; the smoothed values get their steps (the heading 8, the rest the
// smoothing, 7), tolerances and first targets (the heading pi / 4, wrapped as SetHeadingIndex does; the field of view
// pi / 6); the five default zoom levels and their pitch-like second list, then the eight headings (10 degrees, then every
// 45) go in through the settings slots at index 0, between them the zoom curves and pitch lists emptied; the bookmarks
// are marked unsaved and every smoothed value snapped to its target (own slot 5).
void cTSCameraSmoothSims1Controller::Reset()
{
    constexpr float kFollowMinChangeSq = 0.00250000018f; // bits 0x3b23d70b (one ulp above 0.0025)
    constexpr float kFollowMinChange = 0.05f;
    constexpr int32_t kFollowSteps = 20;
    constexpr float kMinChangeSq = 0.0001f;
    constexpr float kMinChange = 0.01f;
    constexpr float kDefaultHeading = 0.785398185f; // [0x107a2c8] pi / 4
    constexpr float kDefaultFieldOfView = 0.52359879f; // [0x107a2c4] pi / 6

    mKeyTurn.Snap(0.0f);
    mKeyTurn.mMinChangeSq = kFollowMinChangeSq;
    mKeyTurn.mMinChange = kFollowMinChange;
    mKeyTurn.mSteps = kFollowSteps;
    mKeyRotationSpeed = 5.0f;
    mKeyPan.Snap(ts2_rva_10fb378);
    mKeyPan.mMinChangeSq = kFollowMinChangeSq;
    mKeyPan.mMinChange = kFollowMinChange;
    mKeyPan.mSteps = kFollowSteps;
    mKeyTranslationSpeed = 0.0f;
    mKeyZoom.Snap(0.0f);
    mKeyZoom.mMinChangeSq = kFollowMinChangeSq;
    mKeyZoom.mMinChange = kFollowMinChange;
    mKeyZoom.mSteps = kFollowSteps;
    mKeyZoomSpeed = 5.0f;
    mKeyZoomScale = 1.0f;
    SetFollowTarget(nullptr, nullptr, 0);
    SetFollowEnabled(false);
    SetFollowOffset(&ts2_rva_10fb378);

    mZoomMouseY = 0;
    mPitchSlope = 0.6f;
    mZoomScale = 2.0f;
    mHeadingIndex = 0;
    mVelocityX = ts2_rva_10fb378.x;
    mVelocityY = ts2_rva_10fb378.y;
    mVelocityZ = ts2_rva_10fb378.z;
    mSmoothing = 7;
    mPanRepeat = 1.0f;
    mZoomLevelValid = false;
    mHeadingValid = false;
    mPlaced = false;
    mMessageFlag = false;
    mPoint.mSteps = 7;
    mPoint.mMinChangeSq = kMinChangeSq;
    mPoint.mMinChange = kMinChange;
    mMove.mSteps = 8;
    mMove.mMinChangeSq = kMinChangeSq;
    mMove.mMinChange = kMinChange;
    SetHeadingTarget(mMove, kDefaultHeading);
    mZoom.mSteps = mSmoothing;
    mZoom.mMinChangeSq = kMinChangeSq;
    mZoom.mMinChange = kMinChange;
    mZoom.SetTarget(0.0f);
    mRestoredZoom = 0.0f;
    mNearClip.mSteps = mSmoothing;
    mNearClip.mMinChangeSq = kMinChangeSq;
    mNearClip.mMinChange = kMinChange;
    mNearClip.SetTarget(1.0f);
    mFarClip.mSteps = mSmoothing;
    mFarClip.mMinChangeSq = kMinChangeSq;
    mFarClip.mMinChange = kMinChange;
    mFarClip.SetTarget(100.0f);
    mFieldOfView.mSteps = 7;
    mFieldOfView.mMinChangeSq = kMinChangeSq;
    mFieldOfView.mMinChange = kMinChange;
    mFieldOfView.SetTarget(kDefaultFieldOfView);
    mPitchBlend.mSteps = 7;
    mPitchBlend.mMinChangeSq = kMinChangeSq;
    mPitchBlend.mMinChange = kMinChange;
    mPitchBlend.SetTarget(0.5f);
    mHeadingOffset = 0.0f;
    mOrientationTurn = math::Quaternion{0.0f, 0.0f, 0.0f, 1.0f};

    const cTSCameraFloatVector levels = {56.0f, 40.0f, 20.0f, 15.0f, 10.0f};
    // [0x107a2cc..]: about 32.2, 28.6, 23.0, 22.3 and 21.8 degrees, in radians
    const cTSCameraFloatVector second = {0.561996043f, 0.499164164f, 0.401425719f, 0.389208406f, 0.38048175f};
    // [0x107a2e0..]: 10 degrees, then every 45, in radians
    const cTSCameraFloatVector headings = {0.17453292f, 0.959931076f, 1.74532926f, 2.53072739f,
                                           3.31612563f, 4.10152388f, 4.88692188f, 5.67231989f};
    SetZoomLevels(&levels, &second);
    SetZoomLevel(0);
    mZoomCurveB.clear();
    mZoomCurveA.clear();
    mZoomPitchesA.clear();
    mZoomPitchesB.clear();
    SetHeadings(&headings);
    SetHeadingIndex(0);
    for (cTSCameraSims1Bookmark &bookmark : mBookmarks) bookmark.mValid = false;
    mDeadZone = 1.0f;
    SnapToTargets();
}

// 0xb4bce0 (ret 0xc): the camera placed at `position` facing `orientation` (own slots 0 / 1); a given viewer node then
// takes the camera's transform when its own local transform differs (a quaternion and its negation are the same rotation),
// and the change is posted as message 0xad07f2ce.
void cTSCameraSmoothSims1Controller::SetPose(nGZSceneGraph::cITransformNode *viewer, const nGZCompGeom::Vec3 *position,
                                             const math::Quaternion *orientation)
{
    SetPosition(position);
    SetOrientation(orientation);
    if (!viewer) return;

    nGZSceneGraph::cRigidTransform desired;
    const nGZCompGeom::Vec3 eye = GetPosition();
    desired.mValues[0] = eye.x;
    desired.mValues[1] = eye.y;
    desired.mValues[2] = eye.z;
    const math::Quaternion rotation = GetOrientation();
    desired.mValues[3] = rotation.x;
    desired.mValues[4] = rotation.y;
    desired.mValues[5] = rotation.z;
    desired.mValues[6] = rotation.w;

    const nGZSceneGraph::cRigidTransform local = viewer->GetLocalTransform();
    bool same = nGZCompGeom::NearlyEqual(desired.mValues[0], local.mValues[0]) &&
                nGZCompGeom::NearlyEqual(desired.mValues[1], local.mValues[1]) &&
                nGZCompGeom::NearlyEqual(desired.mValues[2], local.mValues[2]);
    if (same) {
        bool sameRotation = true;
        for (int k = 3; k < 7 && sameRotation; ++k) sameRotation = nGZCompGeom::NearlyEqual(desired.mValues[k], local.mValues[k]);
        if (!sameRotation) {
            sameRotation = true;
            for (int k = 3; k < 7 && sameRotation; ++k)
                sameRotation = nGZCompGeom::NearlyEqual(desired.mValues[k], -local.mValues[k]);
        }
        same = sameRotation;
    }
    if (same) return;

    viewer->SetTransform(&desired);
    if (!GetCachedMessageServer()) return;
    auto *const message =
        reinterpret_cast<cIGZMessage2Standard *>(new cRZMessage2Standard);
    if (message) message->AddRef();
    // ORIGINAL-BUG: the type is set without the null check the AddRef and Release have (a failed allocation crashes).
    message->SetType(kViewerMoved);
    As<ifaces::cIGZMessageServer2>(GetCachedMessageServer())->MessagePost(message, false);
    if (message) message->Release();
}

// 0xb495b0 (ret 4): the camera placed where a viewer-ref node's first view looks from (the node is used unchecked). From
// the view's position, its orientation's angles and its field of view: the orientation turn and heading offset reset;
// the pitch (the view's, clamped by the last entries of the two pitch lists when interpolating with both, else
// mPitchSlope, the view's own pitch then replaced); the heading (the view's yaw less a quarter turn, the target wrapped);
// the field of view; the zoom (the height over the follow offset divided by the pitch's sine, clamped through own slot
// 10, kept at +0x6c); the target point (the view's position moved the zoom along the view's turned forward axis, less
// the follow offset, at height 0); the zoom level (the first level the zoom reaches, applied through settings slot 5);
// the zoom fraction (the pitch's place between the two pitch lists' values at the zoom, interpolated along the level's
// segment); with zoom curves, the two curve values at the level. Then every smoothed value snapped (own slot 5).
void cTSCameraSmoothSims1Controller::PlaceFromViewer(nGZSceneGraph::cIViewerRefNode *viewer)
{
    nGZSceneGraph::cRigidTransform view;
    const float *const position = viewer->GetView(&view, 0)->Translation();
    const nGZCompGeom::Vec3 eye = {position[0], position[1], position[2]};
    const float *const rotation = viewer->GetView(&view, 0)->Rotation();
    const float turn[4] = {rotation[0], rotation[1], rotation[2], rotation[3]};
    const float fov = viewer->GetEntry(0)->mFov;
    float angles[3];
    QuaternionAngles(angles, turn);

    mOrientationTurn = math::Quaternion{0.0f, 0.0f, 0.0f, 1.0f};
    mHeadingOffset = 0.0f;
    float pitch;
    if (mInterpolationEnabled && !mZoomPitchesA.empty() && !mZoomPitchesB.empty()) {
        const float lowest = mZoomPitchesA.back();
        const float raised = lowest > -angles[0] ? lowest : -angles[0];
        const float highest = mZoomPitchesB.back();
        pitch = highest < raised ? highest : raised;
    } else {
        pitch = mPitchSlope;
        angles[0] = -mPitchSlope; // (reaches only the dropped height: x and y take the pitch through its cosine)
    }

    const float heading = angles[2] - kQuarterTurn;
    mMove.mCurrent = heading;
    SetHeadingTarget(mMove, heading);
    mFieldOfView.Snap(fov);

    const float height = eye.z - mFollowOffset.z;
    const float zoom = ClampToZoomRange(height / static_cast<float>(std::sin(static_cast<double>(pitch))));
    mRestoredZoom = zoom;
    mZoom.Snap(zoom);

    float m[9];
    nGZCompGeom::EulerAnglesToMatrix3(m, angles[0], 0.0f, angles[2]);
    const float x = m[1] * zoom + m[0] * 0.0f + m[2] * 0.0f + eye.x - mFollowOffset.x;
    const float y = m[4] * zoom + m[3] * 0.0f + m[5] * 0.0f + eye.y - mFollowOffset.y;
    mPoint.Snap(nGZCompGeom::Vec3{x, y, 0.0f}); // (the height the same sum gives is dropped, as the original)

    // ORIGINAL-BUG: 0xb495b0 finds the level with no check that there are levels (none: the search runs off the list),
    // reads the levels and both pitch lists one past the level (past the end at the last level) and the pitch lists and
    // zoom curve B at it without checking their sizes.
    const float *const levels = mZoomLevels.data();
    const uint32_t last = static_cast<uint32_t>(mZoomLevels.size()) - 1;
    uint32_t level = 0;
    if (last != 0) {
        do {
            if (zoom >= levels[level]) break;
            ++level;
        } while (level < last);
    }
    cITSCameraSmoothSims1Controller *const settings = this;
    settings->SetZoomLevel(static_cast<int32_t>(level));
    const int32_t i = mZoomLevel;
    mZoomLevelValid = true;

    const float t = (levels[i] - mRestoredZoom) / (levels[i] - levels[i + 1]);
    const float *const a = mZoomPitchesA.data();
    const float *const b = mZoomPitchesB.data();
    const float low = a[i] - (a[i] - a[i + 1]) * t;
    const float high = b[i] - (b[i] - b[i + 1]) * t;
    float clamped = pitch;
    if (low > clamped) clamped = low;
    if (clamped > high) clamped = high;
    mPitchBlend.Snap((clamped - low) / (high - low));

    if (!mZoomCurveA.empty() && !mZoomCurveB.empty()) {
        mNearClip.SetTarget(mZoomCurveA.data()[i]);
        mFarClip.SetTarget(mZoomCurveB.data()[i]);
    }
    SnapToTargets();
}

// ---- adapters ----

using A = cTSCameraSmoothSims1ControllerAdapters;

void __fastcall A::SetPose(void *face, void *, nGZSceneGraph::cITransformNode *viewer, const nGZCompGeom::Vec3 *position,
                           const math::Quaternion *orientation)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::SetPose(viewer, position, orientation);
}

void __fastcall A::StepPointByVelocity(Self *self, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothSims1Controller::StepPointByVelocity(ms, viewer);
}

void __fastcall A::CaptureBookmark(Self *self, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothSims1Controller::CaptureBookmark(index);
}

void __fastcall A::RestoreBookmark(Self *self, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] self->cTSCameraSmoothSims1Controller::RestoreBookmark(index);
}

uint32_t __fastcall A::CopyStateFrom(Self *self, void *, cTSCameraGenericController *other)
{
    [[msvc::forceinline_calls]] return self->cTSCameraSmoothSims1Controller::CopyStateFrom(other);
}

math::Quaternion *__fastcall A::ComputePose(Self *self, void *, nGZCompGeom::Vec3 *eye, math::Quaternion *orientation,
                                            float distance, bool current)
{
    [[msvc::forceinline_calls]] return self->cTSCameraSmoothSims1Controller::ComputePose(eye, orientation, distance, current);
}

void __fastcall A::Reset(void *face, void *)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraSmoothSims1Controller::Reset();
}

void __fastcall A::PlaceOnScene(void *face, void *, nGZSceneGraph::cICompositionTreeNode *node)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraSmoothSims1Controller::PlaceOnScene(node);
}

bool __fastcall A::SaveState(void *face, void *, ifaces::cIGZOStream *stream)
{
    [[msvc::forceinline_calls]] return FromGeneric(face)->cTSCameraSmoothSims1Controller::SaveState(stream);
}

bool __fastcall A::LoadState(void *face, void *, ifaces::cIGZIStream *stream)
{
    [[msvc::forceinline_calls]] return FromGeneric(face)->cTSCameraSmoothSims1Controller::LoadState(stream);
}

void __fastcall A::PlaceFromViewer(void *face, void *, nGZSceneGraph::cIViewerRefNode *viewer)
{
    [[msvc::forceinline_calls]] FromSettings(face)->cTSCameraSmoothSims1Controller::PlaceFromViewer(viewer);
}
