// cTSCameraEffect (lane 261126i): see the header. RVAs 1.18.0.187.
#include "ts/cTSCameraEffect.h"

#include "compgeom/ConvexMath.h"   // X87Pick, Mul87, Add87
#include "compgeom/Matrix4.h"      // EulerAnglesToQuaternion
#include "compgeom/SeparatingAxes.h" // MatrixProduct
#include "game/vtable.h"
#include "gz/cEventFaces.h"
#include "gz/cFloatEvents.h"
#include "gz/cGZEventReflector.h"
#include "gz/cVector4fEvent.h"
#include "ifaces/cIGZFrameWork.h"
#include "misc/Quaternion.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZRandom.h"
#include "sg/SGUtilities.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cIndexedMeshBuilder.h" // QuaternionFromMatrix
#include "sg/cTSCameraGenericController.h"
#include "sg/cTextureManager.h"
#include "sg/cViewerRefNodeBaseImpl.h" // cViewerTargetSize
#include "sg/cViewerRefNodeImpl.h"     // cViewerRefEntry
#include "ts/EffectsTransform.h"
#include "ts/ParticleCurve.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSCompDescription.h"
#include "ts/cTSEffectsManager.h" // cITSEffectsManager: the owner

#include <cmath>
#include <cstring>
#include <new>

using fx::Add;
using fx::Div;
using fx::Mul;
using fx::Sub;

std::vector<cTSCameraEffect::ShakePoint> cTSCameraEffect::sRandomShake;
std::vector<cTSCameraEffect::ShakePoint> cTSCameraEffect::sSineShake;

namespace {
constexpr float kTwoPi = 6.2831855f;          // 0xda20f0
constexpr float kDegrees = 0.017453292f;      // 0xdb0998: pi / 180
constexpr float kShakeStep = 0.09817477f;     // 0xe91560: pi / 32
constexpr float kShakeHeight = 10.0f;         // 0xda8658
constexpr double kViewerTurn = -0.7853981852531433; // 0xe91568: -pi/4 as a float, widened
constexpr float kRoundBias = 12582912.0f;     // 0xd9ff00: 1.5 * 2^23
constexpr uint32_t kShakePoints = 64;
constexpr uint32_t kDescriptionMoveMask = 0x1c;   // bits 2..4: the viewer turned
constexpr uint32_t kControllerMask = 0x1fc2;      // 0x107fad0's word: bits 1, 6..12
constexpr uint32_t kHoldMask = 0x82;              // 0x107fad4's word: bits 1, 7

// Controller event ids (OnQuery's type).
constexpr uint32_t kEventPosition = 0xbb661105;
constexpr uint32_t kEventOrientationAngles = 0x2c851df7;
constexpr uint32_t kEventOrientationMatrix = 0xccb772e6;
constexpr uint32_t kEventOrbitFrame = 0x6c8fffa9;
constexpr uint32_t kEventOrbitStart = 0x8c8ea211;
constexpr uint32_t kEventRotateUp = 0xfcf566cd;
constexpr uint32_t kEventRotateDown = 0xbcf566d5;
constexpr uint32_t kEventZoomIn = 0x9b65fb1f;
constexpr uint32_t kEventZoomOut = 0x7b65fb6b;

bool Send(cITSCameraGenericController *target, uint32_t id, void *event)
{
    // cIAbstractBehavior (the controller's virtual base) slot 4 OnQuery
    return static_cast<nGZEvent::cIAbstractBehavior *>(target)->OnQuery(id, 0, event);
}

void SendNull(cITSCameraGenericController *target, uint32_t id)
{
    rzface::cNullEvent event;
    Send(target, id, &event);
}

void SendScalar(cITSCameraGenericController *target, uint32_t id, float value)
{
    nGZEvent::cFloatEvent event(value);
    Send(target, id, &event);
}

// 0xc082a0: a curve that is the constant zero (a list of one value, 0).
bool IsConstantZero(const cTSEffectCurve &curve)
{
    return curve.mKind == 0 && curve.mValues.size() == 1 && curve.mValues[0] == 0.0f;
}

// atan2 as the x87 helper 0x831270 gives it, the float operands widened.
float Atan2(float y, float x)
{
    const double dy = y, dx = x;
    if (dy != dy && dx != dx) return static_cast<float>(nGZCompGeom::convex::X87Pick(dy, dx));
    if (dy != dy) return static_cast<float>(dy);
    if (dx != dx) return static_cast<float>(dx);
    return static_cast<float>(std::atan2(dy, dx));
}

// 0xc082d0: the turn about z of a 3x3 rotation (its yaw), as a quaternion.
math::Quaternion YawOf(const float *m)
{
    const float half = Mul(Atan2(m[3], m[0]), 0.5f);
    return {0.0f, 0.0f, fx::SinF(half), fx::CosF(half)};
}

math::Quaternion FromMatrix(const float *m)
{
    math::Quaternion q;
    nGZSceneGraph::indexedmesh::QuaternionFromMatrix(&q.x, m);
    return q;
}

math::Quaternion FromAngles(const float *angles)
{
    math::Quaternion q;
    nGZCompGeom::EulerAnglesToQuaternion(&q.x, angles);
    return q;
}

// The common system's camera controller manager (its slot 3), the holder released (the holder is not checked).
cITSCameraControllerManager *ControllerManager(bool counted)
{
    ScopedRef ref{nullptr};
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(0x8af76dc8, 0x4af76d8c, &ref.mObject);
    // ORIGINAL-BUG: the common system is used without a null check.
    // cITSCommonSystem slot 3 GetCameraControllerManager
    auto *manager = reinterpret_cast<cITSCameraControllerManager *>(
        static_cast<cITSCommonSystem *>(ref.mObject)->GetCameraControllerManager());
    if (counted && manager) manager->AddRef(); // cIGZUnknown slot 1
    ref.ReleaseObject();
    return manager;
}

// The viewer state Capture / ApplyViewerTextures use, its counted cells released last first.
struct ViewerState {
    nGZSceneGraph::ViewerTextureState v;
    ViewerState()
    {
        for (cIGZUnknown *&texture : v.mTextures) texture = nullptr;
        v.mTextureDepthSurface = nullptr;
        v.mHandle = nGZSceneGraph::cTextureHandle::kNone;
    }
    ~ViewerState()
    {
        nGZSceneGraph::cTextureHandle::At(&v.mHandle)->Destroy();
        if (v.mTextureDepthSurface) v.mTextureDepthSurface->Release(); // cIGZUnknown slot 2
        for (int i = 3; i >= 0; --i)
            if (v.mTextures[i]) v.mTextures[i]->Release(); // cIGZUnknown slot 2
    }
};
} // namespace

cTSCameraEffect::cTSCameraEffect(const cTSCameraDescription *description)
    : mDescription(description), mFlags(description->mFlags), mRunning(false)
{
}

cTSCameraEffect::~cTSCameraEffect() = default;

cITSComponentEffect *__cdecl cTSCameraEffect::Create(const cTSCameraDescription *description)
{
    return new (std::nothrow) cTSCameraEffect(description);
}

bool cTSCameraEffect::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kMessageTargetIid) return false;
    *out = static_cast<cIGZMessageTarget2 *>(this);
    AddRef();
    return true;
}

nGZSceneGraph::cIViewerRefNode *cTSCameraEffect::Viewer()
{
    // cITSEffectsManager (the owner) slot 43 GetCamera, no arguments: its viewer
    return reinterpret_cast<nGZSceneGraph::cIViewerRefNode *>(static_cast<cITSEffectsManager *>(mOwner.Get())->GetCamera());
}

void cTSCameraEffect::Attach(cIGZUnknown *owner)
{
    mOwner.Assign(owner);
    if (!sRandomShake.empty()) return;
    cRZRandom random;
    random.Construct(0x58);
    for (uint32_t i = 0; i < kShakePoints; ++i) {
        const float x = static_cast<float>(random.RandomDoubleRangeUniform(-10.0, 10.0));
        const float y = static_cast<float>(random.RandomDoubleRangeUniform(-10.0, 10.0));
        sRandomShake.push_back({x, y});
    }
    for (int i = 0; i < static_cast<int>(kShakePoints); ++i)
        sSineShake.push_back({0.0f, Mul(fx::SinF(Mul(static_cast<float>(i), kShakeStep)), kShakeHeight)});
}

void cTSCameraEffect::Update(const fx::EffectsTransform *local, const fx::EffectsTransform *parent)
{
    const float sx = Mul(parent->scale, local->translation.x);
    const float sy = Mul(parent->scale, local->translation.y);
    const float sz = Mul(parent->scale, local->translation.z);
    const float *t = &parent->translation.x;
    float position[3];
    for (int r = 0; r < 3; ++r)
        position[r] = Add(Add(Add(Mul(parent->m[r][1], sy), Mul(parent->m[r][0], sx)), Mul(parent->m[r][2], sz)), t[r]);
    float parentRotation[9];
    for (int i = 0; i < 9; ++i) parentRotation[i] = parent->m[i / 3][i % 3];
    float product[9];
    const float *rotation = nGZCompGeom::MatrixProduct(product, &local->m[0][0], parentRotation);
    for (int i = 0; i < 3; ++i) mPosition[i] = position[i];
    for (int i = 0; i < 9; ++i) mRotation[i] = rotation[i];
    for (int i = 0; i < 9; ++i) mParentRotation[i] = parent->m[i / 3][i % 3];
}

void cTSCameraEffect::AddToScene(void *a, void *)
{
    float dt;
    std::memcpy(&dt, &a, sizeof dt);
    if (dt == 0.0f) return;
    const cTSCameraDescription *d = mDescription;
    mProgress = Add(Mul(dt, mRate), mProgress);
    if (mProgress > 1.0f) mProgress = 1.0f;

    if (cITSCameraGenericController *target = mTarget.Get()) {
        if ((d->mFlags >> 11) & 1) {
            nGZEvent::cVector3fEvent event(mPosition[0], mPosition[1], mPosition[2]);
            Send(target, kEventPosition, &event);
        }
        if ((d->mFlags >> 12) & 1) {
            if ((d->mFlags >> 4) & 1) {
                float angles[3];
                angles[0] = Mul(fx::EvaluateCurve(d->mPitch, mProgress), kTwoPi);
                angles[1] = Mul(fx::EvaluateCurve(d->mRoll, mProgress), kTwoPi);
                angles[2] = Mul(fx::EvaluateCurve(d->mHeading, mProgress), kTwoPi);
                const math::Quaternion q = FromAngles(angles);
                nGZEvent::cVector4fEvent event(q.x, q.y, q.z, q.w);
                Send(mTarget.Get(), kEventOrientationAngles, &event);
            } else {
                const math::Quaternion q = FromMatrix(mRotation);
                nGZEvent::cVector4fEvent event(q.x, q.y, q.z, q.w);
                Send(mTarget.Get(), kEventOrientationMatrix, &event);
            }
        }
        if ((d->mFlags >> 6) & 1) SendScalar(mTarget.Get(), kEventOrbitFrame, Mul(fx::EvaluateCurve(d->mOrbit, mProgress), kDegrees));
    }
    ApplyCamera();
    if (nGZSceneGraph::cIViewerRefNode *viewer = Viewer())
        if (!IsConstantZero(d->mAmplitude) && !IsConstantZero(d->mFrequency)) Shake(viewer);
    if (mProgress == 1.0f && !((d->mFlags >> 15) & 1)) Stop(0); // cITSComponentEffect slot 3 (ours)
}

void cTSCameraEffect::Shake(nGZSceneGraph::cIViewerRefNode *viewer)
{
    const cTSCameraDescription *d = mDescription;
    const float t = mProgress;
    const float amplitude = fx::EvaluateCurve(d->mAmplitude, t);
    const float aspect = d->mShakeAspect;
    const float ax = Div(amplitude, aspect);
    const float ay = Mul(aspect, amplitude);
    // fld (the curve's result); fmul dword t; fadd dword phase; fstp.
    const double product = nGZCompGeom::convex::Mul87(fx::EvaluateCurve(d->mFrequency, mProgress), t);
    const float phase = mShakePhase;
    const double sum = (product != product && phase != phase &&
                        !(nGZCompGeom::convex::BitsOf(phase) & 0x00400000u))
                           ? product
                           : nGZCompGeom::convex::Add87(product, static_cast<double>(phase));
    mShakePhase = static_cast<float>(sum);

    // The phase in whole tables: its fraction picks the point.
    const float u = Div(mShakePhase, fx::FromUnsigned(static_cast<uint32_t>(sRandomShake.size())));
    const float biased = Add(Sub(u, 0.5f), kRoundBias);
    uint32_t bits;
    std::memcpy(&bits, &biased, sizeof bits);
    int32_t whole = static_cast<int32_t>(bits + 0xb4c00000u);
    if (static_cast<float>(whole + 1) == u) ++whole;
    const float fraction = Sub(u, static_cast<float>(whole));

    float x, y;
    if (d->mTable == 0) {
        const ShakePoint *points = sRandomShake.data();
        const uint32_t last = static_cast<uint32_t>(sRandomShake.size()) - 1;
        if (last == 0) {
            x = points[0].x;
            y = points[0].y;
        } else {
            const fx::KeyPosition key = fx::FindKey(Mul(fx::FromUnsigned(last), fraction));
            x = points[key.mIndex].x;
            y = points[key.mIndex].y;
            if (key.mFraction > 0.0f) {
                x = Add(x, Mul(Sub(points[key.mIndex + 1].x, x), key.mFraction));
                y = Add(y, Mul(Sub(points[key.mIndex + 1].y, y), key.mFraction));
            }
        }
        x = Mul(x, ax);
        y = Mul(y, ay);
    } else if (d->mTable == 1) {
        const ShakePoint *points = sSineShake.data();
        const uint32_t last = static_cast<uint32_t>(sSineShake.size()) - 1;
        if (last == 0) {
            x = points[0].x;
            y = points[0].y;
        } else {
            const fx::KeyPosition key = fx::FindKey(Mul(fx::FromUnsigned(last), fraction));
            y = points[key.mIndex].y;
            if (key.mFraction > 0.0f) {
                x = Add(Mul(Sub(points[key.mIndex + 1].x, points[key.mIndex].x), key.mFraction), points[key.mIndex].x);
                y = Add(y, Mul(Sub(points[key.mIndex + 1].y, y), key.mFraction));
            } else {
                x = points[key.mIndex].x;
            }
        }
        x = Mul(x, ax);
        y = Mul(ay, y);
    } else {
        // ORIGINAL-BUG: another table leaves both offsets the viewer pointer's bits (a stack slot the
        // compiler shared with the argument).
        std::memcpy(&x, &viewer, sizeof x);
        y = x;
    }
    nGZSceneGraph::cViewerTargetSize size;
    viewer->GetTargetSize(&size); // cIViewerRefNode slot 110
    // cIViewerRefNode slot 135 SetOffsets
    viewer->SetOffsets(0, Div(x, fx::FromUnsigned(size.mWidth)), Div(y, fx::FromUnsigned(size.mHeight)));
}

void cTSCameraEffect::ApplyCamera()
{
    nGZSceneGraph::cIViewerRefNode *viewer = Viewer();
    if (!viewer) return;
    const cTSCameraDescription *d = mDescription;
    const uint32_t flags = d->mFlags;
    if ((flags >> 1) & 1) viewer->SetTranslation(mPosition); // cITransformNode slot 64

    if (flags & kDescriptionMoveMask) {
        math::Quaternion q;
        if ((flags >> 2) & 1)
            q = ((flags >> 3) & 1) ? YawOf(mRotation) : FromMatrix(mRotation);
        else
            q = FromMatrix(mParentRotation);
        if ((flags >> 4) & 1) {
            float angles[3];
            angles[1] = Mul(fx::EvaluateCurve(d->mPitch, mProgress), kTwoPi);
            angles[2] = Mul(fx::EvaluateCurve(d->mHeading, mProgress), kTwoPi);
            angles[0] = Mul(fx::EvaluateCurve(d->mRoll, mProgress), kTwoPi);
            math::Quaternion e = FromAngles(angles);
            e.PreMultiplyNormalised(&q);
            q = e;
        }
        // The viewer looks down its own axis: an eighth turn about z on top.
        math::Quaternion r{0.0f, 0.0f, static_cast<float>(std::sin(kViewerTurn)), static_cast<float>(std::cos(kViewerTurn))};
        r.PreMultiplyNormalised(&q);
        viewer->SetRotation(&r.x); // cITransformNode slot 65
    }

    if ((flags >> 5) & 1 && static_cast<int32_t>(viewer->GetEntryCount()) > 0) { // cIViewerRefNode slot 138
        if (!IsConstantZero(d->mFov))
            viewer->SetPerspective(0, Mul(fx::EvaluateCurve(d->mFov, mProgress), kTwoPi)); // cIViewerRefNode slot 132
        const bool nearFixed = IsConstantZero(d->mNearClip);
        if (!nearFixed || !IsConstantZero(d->mFarClip)) {
            const nGZSceneGraph::cViewerRefEntry *entry = viewer->GetEntry(0); // cIViewerRefNode slot 139
            float nearClip = entry->mNear;
            float farClip = entry->mFar;
            if (!IsConstantZero(d->mNearClip)) nearClip = fx::EvaluateCurve(d->mNearClip, mProgress);
            if (!IsConstantZero(d->mFarClip)) farClip = fx::EvaluateCurve(d->mFarClip, mProgress);
            viewer->SetNearFar(0, nearClip, farClip); // cIViewerRefNode slot 134
        }
    }
}

void cTSCameraEffect::ApplyViewerTexture()
{
    // cITSEffectsManager (the owner) slot 43 GetCamera (its viewer) and slot 44 GetDebugValue (the texture's manager
    // id), no arguments each
    auto *owner = static_cast<cITSEffectsManager *>(mOwner.Get());
    nGZSceneGraph::cIViewerRefNode *viewer = reinterpret_cast<nGZSceneGraph::cIViewerRefNode *>(owner->GetCamera());
    nGZSceneGraph::cTextureHandle texture(static_cast<uint32_t>(owner->GetDebugValue()));
    if (!viewer || texture.mId == nGZSceneGraph::cTextureHandle::kNone) return;
    ViewerState state;
    nGZSceneGraph::CaptureViewerTextures(&state.v, viewer);
    viewer->SetTexture(texture.mId); // the render target
    viewer->Render();            // cIViewerRefNode slot 123
    nGZSceneGraph::ApplyViewerTextures(viewer, &state.v);
}

void cTSCameraEffect::Start(uint32_t)
{
    if (mRunning) return;
    mRunning = true;
    if (!Viewer()) return;
    const cTSCameraDescription *d = mDescription;
    if ((d->mFlags >> 16) & 1) ApplyViewerTexture();

    if (d->mFlags & kControllerMask) {
        cITSCameraControllerManager *manager = ControllerManager(false);
        if (manager) {
            if ((d->mFlags >> 8) & 1) {
                if (manager->GetActiveController())                          // slot 37
                    mSelected = manager->GetActiveController()->GetName(); // slot 37; controller slot 12
                manager->ActivateController(d->mSelect.c_str());           // slot 20
            }
            mTarget.Assign(manager->GetActiveController()); // slot 37
        }
        if (mTarget.Get()) {
            if ((d->mFlags >> 10) & 1) {
                if (static_cast<int8_t>(d->mRotate) > 0) {
                    for (int i = 0; i < static_cast<int8_t>(mDescription->mRotate); ++i) SendNull(mTarget.Get(), kEventRotateUp);
                } else {
                    for (int i = 0; i < -static_cast<int8_t>(mDescription->mRotate); ++i) SendNull(mTarget.Get(), kEventRotateDown);
                }
            }
            if ((mDescription->mFlags >> 9) & 1) {
                if (static_cast<int8_t>(mDescription->mZoom) > 0) {
                    for (int i = 0; i < static_cast<int8_t>(mDescription->mZoom); ++i) SendNull(mTarget.Get(), kEventZoomIn);
                } else {
                    for (int i = 0; i < -static_cast<int8_t>(mDescription->mZoom); ++i) SendNull(mTarget.Get(), kEventZoomOut);
                }
            }
            // ORIGINAL-BUG: a controller kept from an earlier Start, with no manager now, is held through null.
            if (mDescription->mFlags & kHoldMask) manager->Hold(); // slot 26
            if ((mDescription->mFlags >> 6) & 1)
                SendScalar(mTarget.Get(), kEventOrbitStart, Mul(fx::EvaluateCurve(mDescription->mOrbit, 0.0f), kDegrees));
        }
    }

    const float life = mDescription->mLife;
    if (life > 0.0f) {
        mRate = 1.0f / life;
        mProgress = 0.0f;
        mShakePhase = 0.0f;
    } else {
        mRunning = false;
    }
}

void cTSCameraEffect::Stop(uint32_t)
{
    if (!mRunning) {
        mRunning = false;
        return;
    }
    if ((mFlags >> 17) & 1) {
        ApplyCamera();
        ApplyViewerTexture();
    }
    if (mTarget.Get() && ((mFlags >> 12) & 1)) {
        nGZEvent::cVector4fEvent event(0.0f, 0.0f, 0.0f, 1.0f); // 0xda8660
        Send(mTarget.Get(), kEventOrientationAngles, &event);
    }
    if (cITSCameraControllerManager *manager = ControllerManager(true)) {
        if (((mFlags >> 8) & 1) && !mSelected.empty() && !((mFlags >> 13) & 1))
            manager->ActivateController(mSelected.c_str()); // slot 20
        if ((mFlags & kHoldMask) && mTarget.Get()) manager->Unhold(); // slot 27
        manager->Release(); // cIGZUnknown slot 2
    }
    mRunning = false;
}
