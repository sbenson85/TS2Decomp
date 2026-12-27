// nTSSG::cCameraCreateASimController as a whole class (lane 261125b). Layout, faces and hook decisions:
// src/sg/cCameraCreateASimController.h.
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cIGZWin.h"
#include "sg/cCameraCreateASimController.h"

#include "compgeom/Matrix4.h"        // EulerAnglesToMatrix3
#include "compgeom/Rigid.h"          // QuaternionToMatrix
#include "compgeom/SeparatingAxes.h" // MatrixProduct
#include "game/vtable.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cIGZFrameWork.h"
#include "rz/Singleton_20ddfb.h" // RZFramework, ScopedRef
#include "sg/cCameraLive.h"      // MapWheelToZoomEvents
#include "sg/cITSCameraControllerManager.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <new>

// 0x35e670's hook target: our constructor's code (see the generic controller's note on /alternatename).
#pragma comment(linker, "/alternatename:_L261125b_nTSSG_cCameraCreateASimController_Constructor="                     \
                        "??0cCameraCreateASimController@nTSSG@@QAE@XZ")

using nTSSG::cCameraCreateASimController;
using FP = cTSCameraSmoothFirstPersonController;
using nGZCompGeom::Vec3;

static_assert(sizeof(cCameraCreateASimController) == cCameraCreateASimController::kSize,
              "cCameraCreateASimController size (the deleting destructor frees 0x394)");
static_assert(offsetof(cCameraCreateASimController, mPositionGiven) == 0x2c8, "mPositionGiven");
static_assert(offsetof(cCameraCreateASimController, mMinZoom) == 0x2cc, "mMinZoom");
static_assert(offsetof(cCameraCreateASimController, mZoomRate) == 0x2d4, "mZoomRate");
static_assert(offsetof(cCameraCreateASimController, mLastWheel) == 0x2dc, "mLastWheel");
static_assert(offsetof(cCameraCreateASimController, mSpeedTo) == 0x2e4, "mSpeedTo");
static_assert(offsetof(cCameraCreateASimController, mBlend) == 0x2ec, "mBlend");
static_assert(offsetof(cCameraCreateASimController, mFromSpeed) == 0x2f4, "mFromSpeed");
static_assert(offsetof(cCameraCreateASimController, mPositionFrom) == 0x2f8, "mPositionFrom");
static_assert(offsetof(cCameraCreateASimController, mPositionTo) == 0x304, "mPositionTo");
static_assert(offsetof(cCameraCreateASimController, mOrientationFrom) == 0x310, "mOrientationFrom");
static_assert(offsetof(cCameraCreateASimController, mOrientationTo) == 0x320, "mOrientationTo");
static_assert(offsetof(cCameraCreateASimController, mFovFrom) == 0x330, "mFovFrom");
static_assert(offsetof(cCameraCreateASimController, mZoomFrom) == 0x338, "mZoomFrom");
static_assert(offsetof(cCameraCreateASimController, mHeadingFrom) == 0x340, "mHeadingFrom");
static_assert(offsetof(cCameraCreateASimController, mElevationTo) == 0x34c, "mElevationTo");
static_assert(offsetof(cCameraCreateASimController, mZoomSmooth) == 0x350, "mZoomSmooth");

namespace {

// The image's unit axes (0x1007768 and 0x1007774): x, the camera's right; y, its forward.
constexpr Vec3 kAxisX{1.0f, 0.0f, 0.0f};
constexpr Vec3 kAxisY{0.0f, 1.0f, 0.0f};
constexpr float kWideAspect = 1.7777778f; // 16:9 (0xdbb200): wider windows move the Sim aside
constexpr float kDegreesToRadians = 0.017453292f;
constexpr float kMeasureBlend = 0.99f; // where the blend's distance is measured from (0x3f7d70a4)
constexpr float kMinBlendSpeed = 0.001f;
constexpr float kMinBlendDistance = 0.001f;
constexpr float kFrameMs = 50.0f; // the speeds are per 50 ms

// Row r of a 3x3 matrix times the axis, ((m0 a.x + m1 a.y) + m2 a.z).
float RowDot(const float *m, int r, const Vec3 &axis)
{
    return m[3 * r] * axis.x + m[3 * r + 1] * axis.y + m[3 * r + 2] * axis.z;
}

float InverseLength(float x, float y, float z)
{
    return 1.0f / static_cast<float>(std::sqrt(static_cast<double>(y * y + x * x + z * z)));
}

float MsToFloat(uint32_t ms) { return static_cast<float>(static_cast<double>(ms)); }

} // namespace

// ---- construction ----

// 0x35e670: the first-person controller, both flags clear, speeds 0.1, the blend done (1), both poses at the origin and
// unturned, both fields of view 30 degrees, the rest 0. The zoom limits, rates, wheel and sensitivity are left as they
// are (Reset sets them).
cCameraCreateASimController::cCameraCreateASimController() = default;

// 0x35ebc0: a new object (the library's operator new; null when it fails), answered as itself.
nGZEvent::cIAbstractBehavior *__cdecl cCameraCreateASimController::Create()
{
    cCameraCreateASimController *const object = new (std::nothrow) cCameraCreateASimController;
    return static_cast<nGZEvent::cIAbstractBehavior *>(static_cast<cITSCameraSmoothFirstPersonController *>(object));
}

// ---- own slots ----

// 0x35f580: kIid answers the object itself (counted); every other id the first-person controller's.
bool cCameraCreateASimController::QueryInterface(uint32_t iid, void **out)
{
    if (iid == kIid) {
        AddRef();
        *out = this;
        return true;
    }
    return FP::QueryInterface(iid, out);
}

// 0x35ec50 (a jump stub): the template's OnEvent, past the first-person controller's.
void cCameraCreateASimController::OnEvent(uint32_t type, uint32_t arg1, void *data, cIGZUnknown *arg3)
{
    nGZEvent::cAbstractBehaviorTypeST<cITSCameraSmoothFirstPersonController, cTSCameraFirstPersonTraits>::OnEvent(
        type, arg1, data, arg3);
}

// 0x35ec70. The wheel's queries zoom by the notches moved; the position query takes the Sim's position (and, in a window
// wider than 16:9, moves it: high enough above the floor and not exactly 1 up, aside and back by the window's excess;
// otherwise up 0.13 with the zoom target at its minimum); the orientation query takes the Sim's orientation. Any other
// query starts the blend's end when both have arrived and either speed is 0, and is not answered.
bool cCameraCreateASimController::OnQuery(uint32_t type, uint32_t, void *data)
{
    const uint8_t *const bytes = static_cast<const uint8_t *>(data);
    switch (type) {
    case kQueryWheelStart:
        mLastWheel = *reinterpret_cast<const int32_t *>(bytes + 8);
        return true;
    case kQueryWheelMove: {
        const int32_t wheel = *reinterpret_cast<const int32_t *>(bytes + 8);
        // (wrapping, as the original's 32-bit subtraction)
        const int32_t moved = static_cast<int32_t>(static_cast<uint32_t>(wheel) - static_cast<uint32_t>(mLastWheel));
        mLastWheel = wheel;
        ZoomTo(static_cast<float>(moved) * mWheelSensitivity + mZoomSmooth.mTarget);
        return true;
    }
    case kQueryPosition: {
        mPositionGiven = true;
        mPositionTo = *reinterpret_cast<const Vec3 *>(bytes + 4);
        ScopedRef held{nullptr};
        if (cIGZFrameWork *const framework = RZFramework())
            framework->GetSystemService(kWindowServiceId, kWindowServiceIid, &held.mObject);
        ifaces::cIGZWin *window = nullptr;
        if (held.mObject &&
            (window = static_cast<ifaces::cIGZWin *>(As<ifaces::cIGZWinMgr>(held.mObject)->GetMainWindow())) != nullptr) {
            const float width = static_cast<float>(window->GetWidth());
            const float aspect = width / static_cast<float>(window->GetHeight());
            if (aspect > kWideAspect) {
                Vec3 shift{0.0f, 0.0f, 0.13f};
                if (mPositionTo.y > 8.0f && !(mPositionTo.z == 1.0f)) {
                    const float excess = aspect / kWideAspect * 0.5f;
                    const math::Quaternion orientation = GetOrientation();
                    float m[9];
                    nGZCompGeom::QuaternionToMatrix(m, &orientation.x);
                    const Vec3 right{RowDot(m, 0, kAxisX), RowDot(m, 1, kAxisX), RowDot(m, 2, kAxisX)};
                    const float inverseRight = InverseLength(right.x, right.y, right.z);
                    const Vec3 ahead{RowDot(m, 0, kAxisY), RowDot(m, 1, kAxisY), RowDot(m, 2, kAxisY)};
                    const float inverseAhead = InverseLength(ahead.x, ahead.y, ahead.z);
                    shift.x = (right.x * inverseRight - ahead.x * inverseAhead * 2.4f) * excess;
                    shift.y = (right.y * inverseRight - ahead.y * inverseAhead * 2.4f) * excess;
                    shift.z = excess * 0.25f;
                } else {
                    mZoomSmooth.SetTarget(mMinZoom);
                }
                mPositionTo.x = shift.x + mPositionTo.x;
                mPositionTo.y = shift.y + mPositionTo.y;
                mPositionTo.z = shift.z + mPositionTo.z;
            }
        }
        held.ReleaseObject();
        return true;
    }
    case kQueryOrientation:
        mOrientationGiven = true;
        mOrientationTo = *reinterpret_cast<const math::Quaternion *>(bytes + 4);
        return true;
    default:
        if (mPositionGiven && mOrientationGiven && (mFromSpeed == 0.0f || mSpeedTo == 0.0f)) mBlend = 1.0f;
        return false;
    }
}

// 0x360240: the eye put on the blended position (the time is not used).
void cCameraCreateASimController::StepTranslation(uint32_t)
{
    const Vec3 position = BlendPosition();
    SetPosition(&position);
}

// 0x360270: the eye turned to the blended orientation (the time is not used).
void cCameraCreateASimController::StepOrientation(uint32_t)
{
    const math::Quaternion orientation = BlendOrientation();
    SetOrientation(&orientation);
}

// ---- private members ----

float cCameraCreateASimController::Smoothstep() const
{
    const float b = mBlend;
    return (3.0f - (b + b)) * (b * b);
}

// 0x35f1e0.
float cCameraCreateASimController::BlendFov() { return Smoothstep() * (mFovTo - mFovFrom) + mFovFrom; }

// 0x35f410: the blend done (exactly 1), the smoothed zoom's current value; else blended.
float cCameraCreateASimController::BlendZoom()
{
    if (mBlend == 1.0f) return mZoomSmooth.mCurrent;
    return Smoothstep() * (mZoomTo - mZoomFrom) + mZoomFrom;
}

// 0x35f470.
float cCameraCreateASimController::BlendElevation()
{
    return Smoothstep() * (mElevationTo - mElevationFrom) + mElevationFrom;
}

// 0x35f4c0.
float cCameraCreateASimController::BlendHeading() { return Smoothstep() * (mHeadingTo - mHeadingFrom) + mHeadingFrom; }

// 0x35f350.
Vec3 cCameraCreateASimController::BlendPosition()
{
    const float s = Smoothstep();
    return Vec3{(mPositionTo.x - mPositionFrom.x) * s + mPositionFrom.x,
                (mPositionTo.y - mPositionFrom.y) * s + mPositionFrom.y,
                (mPositionTo.z - mPositionFrom.z) * s + mPositionFrom.z};
}

// 0x35f230: the "from" orientation turned to the same side as the "to" (their dot product not negative), each
// component blended, then normalised.
math::Quaternion cCameraCreateASimController::BlendOrientation()
{
    const float s = Smoothstep();
    const math::Quaternion &to = mOrientationTo;
    math::Quaternion from = mOrientationFrom;
    const float dot = to.y * from.y + to.x * from.x + to.z * from.z + to.w * from.w;
    if (0.0f > dot) from = math::Quaternion{-from.x, -from.y, -from.z, -from.w};
    const math::Quaternion r{s * (to.x - from.x) + from.x, s * (to.y - from.y) + from.y, s * (to.z - from.z) + from.z,
                             s * (to.w - from.w) + from.w};
    const float inverse =
        1.0f / static_cast<float>(std::sqrt(static_cast<double>(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w)));
    return math::Quaternion{inverse * r.x, inverse * r.y, inverse * r.z, inverse * r.w};
}

void cCameraCreateASimController::ZoomTo(float value)
{
    const float low = mMinZoom > value ? mMinZoom : value; // maxss min, value: a NaN value takes the value
    mZoomSmooth.SetTarget(mMaxZoom < low ? mMaxZoom : low); // minss max, low
}

// ---- cIGZMessageTarget2 ----

// 0x35e9b0: the keyboard's zoom: a step out or in (by the keyboard speed, kept between the limits), a continuous zoom out
// or in, or stopped; any other message the first-person controller's.
bool cCameraCreateASimController::DoMessage(void *data)
{
    switch (static_cast<cIGZMessage2Standard *>(data)->GetType()) {
    case kMessageZoomInStep:
        ZoomTo(mKeyboardZoomSpeed + mZoomSmooth.mTarget);
        return true;
    case kMessageZoomOutStep:
        ZoomTo(mZoomSmooth.mTarget - mKeyboardZoomSpeed);
        return true;
    case kMessageZoomIn:
        mZoomRate = mKeyboardZoomSpeed;
        return true;
    case kMessageZoomOut:
        mZoomRate = -mKeyboardZoomSpeed;
        return true;
    case kMessageZoomStop:
    case kMessageZoomStop2:
        mZoomRate = 0.0f;
        return true;
    default:
        return FP::DoMessage(data);
    }
}

// ---- cITSCameraGenericController ----

// 0x35f170: the first-person controller's Init (false stops here), then the keyboard's zoom messages added.
bool cCameraCreateASimController::Init()
{
    if (!FP::Init()) return false;
    AddMessageId(kMessageZoomInStep);
    AddMessageId(kMessageZoomOutStep);
    AddMessageId(kMessageZoomIn);
    AddMessageId(kMessageZoomOut);
    AddMessageId(kMessageZoomStop);
    AddMessageId(kMessageZoomStop2);
    return true;
}

// 0x35fa60: the first-person controller's parameters, then Create-a-Sim's when given (the heading and elevation in
// degrees, each setting both ends of the blend; the elevation negated).
void cCameraCreateASimController::CopyParams(const void *source)
{
    FP::CopyParams(source);
    const auto get = [this](const char *name, float *value) { GetParam(name, reinterpret_cast<uint32_t *>(value)); };
    if (HasParam("interpolatespeedto")) get("interpolatespeedto", &mSpeedTo);
    if (HasParam("interpolatespeedfrom")) get("interpolatespeedfrom", &mSpeedFrom);
    if (HasParam("minzoom")) get("minzoom", &mMinZoom);
    if (HasParam("maxzoom")) get("maxzoom", &mMaxZoom);
    if (HasParam("keyboardzoomspeed")) get("keyboardzoomspeed", &mKeyboardZoomSpeed);
    if (HasParam("zoomheading")) {
        // Narrowing: the original's local is unset when GetParam fails (it never does for a parameter HasParam found);
        // ours starts at 0.
        float degrees = 0.0f;
        get("zoomheading", &degrees);
        mHeadingTo = degrees * kDegreesToRadians;
        mHeadingFrom = degrees * kDegreesToRadians;
    }
    if (HasParam("zoomelevation")) {
        float degrees = 0.0f; // (as the heading's)
        get("zoomelevation", &degrees);
        mElevationTo = -(degrees * kDegreesToRadians);
        mElevationFrom = -(degrees * kDegreesToRadians);
    }
    if (HasParam("mousewheelsensitivity")) get("mousewheelsensitivity", &mWheelSensitivity);
}

// 0x35f750: the first-person controller's; the field of view taken from the list. With no Create-a-Sim camera active the
// blend is done and the zoom snapped to its minimum. Enabling after one: this camera blends from that one's current
// (blended) pose and speed, and that one is put on its own pose at once. Then the eye stepped onto the blend, the mouse
// look and capture off.
void cCameraCreateASimController::EnableMessages(bool enable, void *context)
{
    FP::EnableMessages(enable, context);
    mFovTo = mFovs[mFovIndex];
    // ORIGINAL-BUG: the manager is used without a null check (it is set before the camera is enabled).
    cITSCameraGenericController *const active =
        static_cast<cITSCameraControllerManager *>(mManager.p)->GetPreviousController();
    if (active) active->AddRef();
    cCameraCreateASimController *other = nullptr;
    if (active) active->QueryInterface(kIid, reinterpret_cast<void **>(&other));
    if (!other) {
        mBlend = 1.0f;
        mBlendDistance = 0.0f;
        mZoomSmooth.Snap(mMinZoom);
    } else if (enable) {
        mFromSpeed = other->mSpeedFrom;
        mPositionFrom = other->BlendPosition();
        mOrientationFrom = other->BlendOrientation();
        mFovFrom = other->BlendFov();
        const float zoom = other->BlendZoom();
        mZoomFrom = zoom;
        mHeadingFrom = other->BlendHeading();
        mElevationFrom = other->BlendElevation();
        mZoomSmooth.Snap(zoom);
        mPositionGiven = false;
        mOrientationGiven = false;
        mBlend = 0.0f;
        mBlendDistance = -1.0f;

        other->mBlend = 1.0f;
        other->mBlendDistance = 0.0f;
        other->mFromSpeed = mSpeedFrom;
        other->mPositionFrom = other->mPositionTo;
        other->mOrientationFrom = other->mOrientationTo;
        other->mFovFrom = other->mFovTo;
        other->mZoomFrom = other->mZoomTo;
        other->mHeadingFrom = other->mHeadingTo;
        other->mElevationFrom = other->mElevationTo;
        other->mZoomSmooth.Snap(other->mZoomTo);
        other->StepTranslation(0);
        other->StepOrientation(0);
    }
    StepTranslation(0);
    StepOrientation(0);
    SetMouseLook(false);
    SetMouseCapture(false, false);
    if (active) active->Release();
    if (other) other->Release();
}

// 0x35f610: the first-person controller's Reset, then Create-a-Sim's defaults (the wheel, the speeds and the rate's
// keyboard speed aside).
void cCameraCreateASimController::Reset()
{
    FP::Reset();
    mPositionGiven = false;
    mOrientationGiven = false;
    mMinZoom = 0.0f;
    mMaxZoom = 0.0f;
    mZoomRate = 0.0f;
    mKeyboardZoomSpeed = 0.05f;
    mWheelSensitivity = 1.0f;
    mBlend = 0.0f;
    mBlendDistance = -1.0f;
    mFromSpeed = mSpeedFrom;
    mPositionFrom = Vec3{};
    mPositionTo = Vec3{};
    mOrientationFrom = math::Quaternion{0.0f, 0.0f, 0.0f, 1.0f};
    mOrientationTo = math::Quaternion{0.0f, 0.0f, 0.0f, 1.0f};
    mFovFrom = kDefaultFov;
    mFovTo = kDefaultFov;
    mZoomFrom = 0.0f;
    mZoomTo = 0.0f;
    mHeadingFrom = 0.0f;
    mHeadingTo = 0.0f;
    mElevationFrom = 0.0f;
    mElevationTo = 0.0f;
    mZoomSmooth.Snap(0.0f);
}

// 0x35ff70: unless messages are blocked: with the blend done, the keyboard's continuous zoom moves the zoom target (kept
// between the limits) and the zoom is smoothed; else, once both the position and the orientation have arrived, the
// blend advances (its distance measured first, between the eye at 0.99 and at 0) at a speed from the "from" speed to
// the "to" speed over that distance, and when it reaches 1 the zoom snaps to its own. Then the first-person Update.
void cCameraCreateASimController::Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer)
{
    if (!mMessageBlocked) {
        if (mBlend == 1.0f) {
            if (mZoomRate != 0.0f) {
                float frame = MsToFloat(ms);
                if (frame == 0.0f) frame = 1.0f;
                ZoomTo(mZoomRate * kFrameMs / frame + mZoomSmooth.mTarget);
            }
            mZoomSmooth.Step(ms);
        } else if (mPositionGiven && mOrientationGiven) {
            if (0.0f > mBlendDistance) {
                mBlend = kMeasureBlend;
                StepTranslation(0);
                StepOrientation(0);
                const Vec3 near = GetPosition();
                mBlend = 0.0f;
                StepTranslation(0);
                StepOrientation(0);
                const Vec3 far = GetPosition();
                const float dx = far.x - near.x, dy = far.y - near.y, dz = far.z - near.z;
                mBlendDistance = static_cast<float>(std::sqrt(static_cast<double>(dy * dy + dx * dx + dz * dz)));
                if (kMinBlendDistance > mBlendDistance) mBlendDistance = 1.0f;
            }
            if (mFromSpeed == 0.0f || mSpeedTo == 0.0f) {
                mBlend = 1.0f;
            } else {
                const float speed = ((mSpeedTo - mFromSpeed) * mBlend + mFromSpeed) / mBlendDistance;
                const float least = kMinBlendSpeed > speed ? kMinBlendSpeed : speed;
                mBlend = least * (MsToFloat(ms) / kFrameMs) + mBlend;
            }
            if (mBlend >= 1.0f) {
                mBlend = 1.0f;
                mZoomSmooth.Snap(mZoomTo);
            }
        }
    }
    FP::Update(ms, viewer);
}

// 0x35eb00: the first-person controller's bindings (none), then the wheel mapped to the zoom events.
void cCameraCreateASimController::RegisterBindings(cITSCameraBindingTable *table)
{
    FP::RegisterBindings(table);
    nTSSG::MapWheelToZoomEvents(table);
}

// 0x35fd10: the eye: from the Sim's (blended) position back along the camera's forward axis, turned by the blended
// heading and elevation, by the blended zoom.
Vec3 cCameraCreateASimController::GetPosition()
{
    const float elevation = BlendElevation();
    const float heading = BlendHeading();
    const math::Quaternion orientation = GetOrientation();
    float turn[9], tilt[9], spin[9], both[9], view[9];
    nGZCompGeom::QuaternionToMatrix(turn, &orientation.x);
    nGZCompGeom::EulerAnglesToMatrix3(tilt, elevation, 0.0f, 0.0f);
    nGZCompGeom::EulerAnglesToMatrix3(spin, 0.0f, 0.0f, heading);
    nGZCompGeom::MatrixProduct(both, spin, tilt);
    nGZCompGeom::MatrixProduct(view, both, turn);
    const Vec3 forward{RowDot(view, 0, kAxisY), RowDot(view, 1, kAxisY), RowDot(view, 2, kAxisY)};
    const float inverse = InverseLength(forward.x, forward.y, forward.z);
    const float zoom = BlendZoom();
    const Vec3 base = cTSCameraGenericController::GetPosition();
    // The original has forward * inverse; MSVC commutes it to inverse * forward, so with two NaNs the other one survives
    // (no caller can tell: tests/sg_camera_fx.h, casfx::FoldTranslationNaNs).
    return Vec3{forward.x * inverse * zoom + base.x, forward.y * inverse * zoom + base.y,
                forward.z * inverse * zoom + base.z};
}

// 0x35f550: the generic controller's orientation.
math::Quaternion cCameraCreateASimController::GetOrientation() { return mOrientation; }

// ---- the hooks' entry points ----

using A = cCameraCreateASimControllerAdapters;

void *__fastcall A::Delete(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->nTSSG::cCameraCreateASimController::~cCameraCreateASimController();
    if (flags & 1) ::operator delete(self, sizeof(Self)); // sized, 0x394, as the original
    return self;
}

bool __fastcall A::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->nTSSG::cCameraCreateASimController::QueryInterface(iid, out);
}

bool __fastcall A::OnQuery(Self *self, void *, uint32_t type, uint32_t arg1, void *data)
{
    [[msvc::forceinline_calls]] return self->nTSSG::cCameraCreateASimController::OnQuery(type, arg1, data);
}

void __fastcall A::StepTranslation(Self *self, void *, uint32_t ms)
{
    [[msvc::forceinline_calls]] self->nTSSG::cCameraCreateASimController::StepTranslation(ms);
}

void __fastcall A::StepOrientation(Self *self, void *, uint32_t ms)
{
    [[msvc::forceinline_calls]] self->nTSSG::cCameraCreateASimController::StepOrientation(ms);
}

float __fastcall A::BlendFov(Self *self, void *) { return self->BlendFov(); }
float __fastcall A::BlendZoom(Self *self, void *) { return self->BlendZoom(); }
float __fastcall A::BlendElevation(Self *self, void *) { return self->BlendElevation(); }
float __fastcall A::BlendHeading(Self *self, void *) { return self->BlendHeading(); }

Vec3 *__fastcall A::BlendPosition(Self *self, void *, Vec3 *out)
{
    *out = self->BlendPosition();
    return out;
}

math::Quaternion *__fastcall A::BlendOrientation(Self *self, void *, math::Quaternion *out)
{
    *out = self->BlendOrientation();
    return out;
}

bool __fastcall A::DoMessage2(void *face, void *, void *message)
{
    [[msvc::forceinline_calls]] return At(face, Self::kMessage2Offset)
        ->nTSSG::cCameraCreateASimController::DoMessage(message);
}

bool __fastcall A::Init(void *face, void *)
{
    [[msvc::forceinline_calls]] return At(face, Self::kGenericOffset)->nTSSG::cCameraCreateASimController::Init();
}

void __fastcall A::CopyParams(void *face, void *, const void *source)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->nTSSG::cCameraCreateASimController::CopyParams(source);
}

void __fastcall A::EnableMessages(void *face, void *, bool enable, void *context)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)
        ->nTSSG::cCameraCreateASimController::EnableMessages(enable, context);
}

void __fastcall A::Reset(void *face, void *)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->nTSSG::cCameraCreateASimController::Reset();
}

void __fastcall A::Update(void *face, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->nTSSG::cCameraCreateASimController::Update(ms, viewer);
}

void __fastcall A::RegisterBindings(void *face, void *, cITSCameraBindingTable *table)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)
        ->nTSSG::cCameraCreateASimController::RegisterBindings(table);
}

Vec3 *__fastcall A::GetPosition(void *face, void *, Vec3 *out)
{
    [[msvc::forceinline_calls]] *out = At(face, Self::kGenericOffset)->nTSSG::cCameraCreateASimController::GetPosition();
    return out;
}

math::Quaternion *__fastcall A::GetOrientation(void *face, void *, math::Quaternion *out)
{
    [[msvc::forceinline_calls]] *out =
        At(face, Self::kGenericOffset)->nTSSG::cCameraCreateASimController::GetOrientation();
    return out;
}
