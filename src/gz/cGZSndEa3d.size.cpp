// cGZSndEa3d (gz/cGZSndEa3d.h).
#include "gz/cGZSndEa3d.h"

#include <climits>
#include <cmath>

struct cGZSndEaLayout {
    static_assert(offsetof(cGZSndEa3d, mPosition) == 0x1b8 && offsetof(cGZSndEa3d, mVelocity) == 0x1d0);
    static_assert(offsetof(cGZSndEa3d, mMinDistance) == 0x200 && offsetof(cGZSndEa3d, mExtent) == 0x20c);
    static_assert(offsetof(cGZSndEa3d, mHeadRelative) == 0x218 && offsetof(cGZSndEa3d, mMoved) == 0x219);
};

namespace {

// Angles in radians; the original's constants are the single-precision ones.
constexpr double kQuarterTurn = 1.5707963705062866, kFullTurn = 6.2831854820251465;
constexpr double kMixerTurn = 65536.0; // the mixer's full turn

void Put(float *out, float value)
{
    if (out) *out = value;
}

// An offset along the listener's three axes, a row of the matrix each.
cGZSndVec3 AlongAxes(const float *axes, const cGZSndVec3 &v)
{
    return {(axes[1] * v.y + axes[0] * v.x) + axes[2] * v.z, (axes[4] * v.y + axes[3] * v.x) + axes[5] * v.z,
            (axes[7] * v.y + axes[6] * v.x) + axes[8] * v.z};
}

// From the listener to the sound. A head-relative position is that already.
cGZSndVec3 Offset(const cGZSndVec3 &position, const cGZSndVec3 &listener, bool headRelative)
{
    if (headRelative) return position;
    return {position.x - listener.x, position.y - listener.y, position.z - listener.z};
}

float Length(const cGZSndVec3 &v) { return float(std::sqrt(double((v.y * v.y + v.x * v.x) + v.z * v.z))); }

} // namespace

cIGZSnd *__cdecl cGZSndEa3d::Create() { return new cGZSndEa3d; }

cGZSndEa3d::cGZSndEa3d() = default;
cGZSndEa3d::~cGZSndEa3d() = default;

bool cGZSndEa3d::QueryInterface(uint32_t iid, void **out)
{
    switch (iid) {
    case gzsnd::cIGZSnd3D::kIid: *out = static_cast<gzsnd::cIGZSnd3D *>(this); break;
    case cIGZSndEa3d::kIid: *out = static_cast<cIGZSndEa3d *>(this); break;
    default: return cGZSndEa::QueryInterface(iid, out);
    }
    AddRef();
    return true;
}

// ---- cGZSndEa ----

void cGZSndEa3d::ApplySettings()
{
    UpdateSpatial(mPosition);
    cGZSndEa::ApplySettings();
}

bool cGZSndEa3d::ApplyVolume(int32_t volume) { return cGZSndEa::ApplyVolume(int32_t(float(volume) * mAttenuation)); }

void cGZSndEa3d::Update(uint32_t now)
{
    cGZSndEa::Update(now);
    if (!mMoved) return;
    mMoved = false;
    UpdateForListener();
}

// ---- where it is heard ----

float cGZSndEa3d::Attenuate(float distance, float rolloff) const
{
    if (distance < mMinDistance || rolloff == 0) return 1.0f;
    if (distance > mMaxDistance) return 0;
    return 1.0f / ((distance / mMinDistance - 1.0f) * rolloff + 1.0f);
}

// The direction is taken from the listener's place, the distances from the renderer's second position (the setters of the
// listener keep the two apart).
void cGZSndEa3d::UpdateSpatial(const cGZSndVec3 &position)
{
    cRZAutoRefCount<cIGZSndEaRenderer> renderer;
    Services().renderer->QueryInterface(cIGZSndEaRenderer::kIid, renderer.AsPPVoid());
    cGZSndVec3 listener, top, front, distanceFrom, factors;
    float axes[9]; // the listener's three, a row each
    renderer->GetListener(&listener, &top, &front);
    renderer->GetPositionB(&distanceFrom);
    renderer->GetMatrix(axes);
    renderer->GetFactors(&factors.x, &factors.y, &factors.z);

    const cGZSndVec3 heard = AlongAxes(axes, Offset(position, listener, mHeadRelative));
    double turn = double(float(std::atan2(double(heard.y), double(heard.x)))) - kQuarterTurn;
    if (turn < 0) turn += kFullTurn;
    {
        isnd::EnterCritical();
        // ORIGINAL-BUG: 0xb15ce0 turns the angle into half of what the mixer takes (its quarter turn up is 0x4000), and a
        // sound exactly where the listener is (a division by 0) ends up straight below, as if by the smallest integer.
        const float length = Length(heard);
        const int elevation = length == 0 ? INT_MIN : int(std::asin(double(heard.z) / double(length)) * (kMixerTurn / 2 / kFullTurn));
        isnd::SetVoiceAzimuth(mVoice, int((kFullTurn - turn) * (kMixerTurn / kFullTurn)), elevation);
        isnd::LeaveCritical();
    }

    const cGZSndVec3 distance = AlongAxes(axes, Offset(position, distanceFrom, mHeadRelative));
    const float second = Attenuate(std::fabs(distance.y), factors.y * mExtent.y);
    const float third = Attenuate(std::fabs(distance.z), factors.z * mExtent.z);
    const float first = Attenuate(std::fabs(distance.x), factors.x * mExtent.x);
    mAttenuation = float(double(first) * second * third);
}

// ---- cIGZSnd3D ----

void cGZSndEa3d::GetPosition(float *x, float *y, float *z)
{
    Put(x, mPosition.x);
    Put(y, mPosition.y);
    Put(z, mPosition.z);
}

bool cGZSndEa3d::SetPosition(float x, float y, float z)
{
    mPosition = {x, y, z};
    mMoved = true;
    return true;
}

void cGZSndEa3d::UnidentifiedSlot6(float *x, float *y, float *z)
{
    Put(x, mVelocity.x);
    Put(y, mVelocity.y);
    Put(z, mVelocity.z);
}

bool cGZSndEa3d::UnidentifiedSlot7(float x, float y, float z)
{
    mVelocity = {x, y, z};
    mMoved = true;
    return true;
}

void cGZSndEa3d::UnidentifiedSlot8(float *x, float *y, float *z, float *vx, float *vy, float *vz)
{
    cGZSndEa3d::GetPosition(x, y, z);
    cGZSndEa3d::UnidentifiedSlot6(vx, vy, vz);
}

bool cGZSndEa3d::UnidentifiedSlot9(float x, float y, float z, float vx, float vy, float vz)
{
    mPosition = {x, y, z};
    mVelocity = {vx, vy, vz};
    mMoved = true;
    return true;
}

void cGZSndEa3d::GetMinDistance(float *distance) { Put(distance, mMinDistance); }

bool cGZSndEa3d::SetMinDistance(float distance)
{
    mMinDistance = distance;
    mMoved = true;
    return true;
}

void cGZSndEa3d::GetMaxDistance(float *distance) { Put(distance, mMaxDistance); }

bool cGZSndEa3d::SetMaxDistance(float distance)
{
    mMaxDistance = distance;
    mMoved = true;
    return true;
}

bool cGZSndEa3d::UnidentifiedSlot15(uint32_t headRelative)
{
    mHeadRelative = (headRelative & 0xff) != 0;
    return true;
}

// ---- cIGZSndEa3d ----

void cGZSndEa3d::UpdateForListener()
{
    if (!IsPlaying()) return;
    UpdateSpatial(mPosition);
    if (!mFlags.test(kStopAfterFade)) ApplyVolume(int32_t(mVolume));
    mMoved = false;
}

void cGZSndEa3d::SetExtent(float width, float height, float scaled)
{
    mExtent = {width, height, scaled};
    mMoved = true;
}

void cGZSndEa3d::GetExtent(float *width, float *height, float *scaled)
{
    *width = mExtent.x;
    *height = mExtent.y;
    *scaled = mExtent.z;
}

void cGZSndEa3d::SetUniformExtent(float extent)
{
    mExtent = {extent, extent, extent};
    mMoved = true;
}

void cGZSndEa3d::GetExtentLength(float *length) { *length = Length(mExtent); }
