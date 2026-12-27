// cGZSndEaRenderer (lane KJ): the whole class in the standalone shape (src/gz/cGZSndEaRenderer.h).
#include "gz/cGZSndEaRenderer.h"

#include "compgeom/Frames.h"
#include "gz/cGZSndSys.h"
#include "gz/cIGZSndFaces.h" // cIGZSndEa3d
#include "ifaces/cIGZFrameWork.h"
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "rz/cRZRefCount.h"      // RZAtomicAdd

#include <bit>
#include <cmath>
#include <cstring>
#include <new>

#include <xmmintrin.h>

namespace {

// The 3 x 3 inverse (0x1a62e0, cdecl: out, in; returns out): ours (src/compgeom/Frames.h).
const float *Invert3x3(float *out, const float *in)
{
    return nGZCompGeom::InverseMatrix3(out, in);
}

constexpr uint32_t kUpdatePeriod = 0x14;       // ms
constexpr uint32_t kMaxStreams = 30, kVoiceCount = 60;
constexpr uint32_t kInitializeFlags = 0x90400; // the library ignores them

// Two floats within 32 units in the last place, the original's test (0xb1359a / 0xb13746): sign-magnitude bits made
// two's complement, the difference in [-32, 31].
int32_t Ordered(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    return bits & 0x80000000u ? -int32_t(bits & 0x7fffffffu) : int32_t(bits);
}
bool Near(float field, float value)
{
    const int32_t d = int32_t(uint32_t(Ordered(field)) - uint32_t(Ordered(value)));
    return d >= -32 && d <= 31;
}
bool Near(const cGZSndVec3 &field, const cGZSndVec3 &value)
{
    return Near(field.x, value.x) && Near(field.y, value.y) && Near(field.z, value.z);
}

void Put(float *out, float value)
{
    if (out) *out = value;
}

// Single-precision a * b and a + b with the operands in this order: of two NaN operands SSE returns the first, so the
// order is part of the result (the compiler may swap the operands of a plain * or +).
float Mul(float a, float b) { return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a), _mm_set_ss(b))); }
float Add(float a, float b) { return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a), _mm_set_ss(b))); }

} // namespace

// ---- construction ----

cGZSndEaRenderer::cGZSndEaRenderer() = default; // 0xb12ce3

// 0xb12de1: the members (the voices, the service, the buffer).
cGZSndEaRenderer::~cGZSndEaRenderer() noexcept = default;

cGZSndEaRenderer *__cdecl cGZSndEaRenderer::Create() { return new cGZSndEaRenderer; }

cGZSndEaRenderer *__fastcall cGZSndEaRendererAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cGZSndEaRenderer;
}

// ---- cIGZUnknown ----

// 0xb133f0: the out pointer is cleared first; the system service id gives the primary face.
bool cGZSndEaRenderer::QueryInterface(uint32_t iid, void **out)
{
    *out = nullptr;
    switch (iid) {
    case cIGZSystemService::kIID: *out = static_cast<cIGZSystemService *>(this); break;
    case 1:
    case cIGZSndRenderer::kIid: *out = static_cast<cIGZSndRenderer *>(this); break;
    case cIGZSnd3DListener::kIid: *out = static_cast<cIGZSnd3DListener *>(this); break;
    case cIGZSnd3DListenerEx::kIid: *out = static_cast<cIGZSnd3DListenerEx *>(this); break;
    case cIGZSndEaRenderer::kIid: *out = static_cast<cIGZSndEaRenderer *>(this); break;
    case cIGZSndUpdateTarget::kIid: *out = static_cast<cIGZSndUpdateTarget *>(this); break;
    case cIGZSndEaRendererEffects::kIid: *out = static_cast<cIGZSndEaRendererEffects *>(this); break;
    default: return false;
    }
    AddRef();
    return true;
}

// 0xb12e59
uint32_t cGZSndEaRenderer::AddRef() { return uint32_t(RZAtomicAdd(&mRefCount, 1)); }

// 0xb134b5: the last reference (a count of 0 or 1, unsigned) destroys it.
uint32_t cGZSndEaRenderer::Release()
{
    if (uint32_t(mRefCount) > 1) return uint32_t(RZAtomicAdd(&mRefCount, -1));
    delete this;
    return 0;
}

// ---- cIGZSystemService ----

// 0xb132a5: takes the sound renderer service, starts EA's library on a work buffer and registers with the service; a
// failure after the service was taken shuts down (through the vtable) and fails. Without a stereo device it succeeds
// without starting.
bool cGZSndEaRenderer::Init()
{
    cRZAutoRefCount<cIGZSndSys> service;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(cGZSndSys::kServiceId, cIGZSndSys::kIid, service.AsPPVoid());
    if (!service) return false;
    mService.Assign(service.Get());
    if (!static_cast<cIGZSndEaRenderer *>(this)->SupportsStereo()) return true;
    mBuffer.resize(kBufferSize);
    bool ok = isnd::SetWorkBuffer(0, mBuffer.data(), uint32_t(mBuffer.size())) == 0;
    if (ok) {
        static_cast<cIGZSndEaRenderer *>(this)->SetMaxStreams(kMaxStreams);
        static_cast<cIGZSndEaRenderer *>(this)->SetVoiceCount(0, kVoiceCount);
        static_cast<cIGZSndEaRendererEffects *>(this)->SetMaxVoices(1);
        ok = (isnd::IsInitialized() || isnd::Initialize(kInitializeFlags) >= 0) &&
             isnd::SetOutputMode(isnd::kOutputStereo) == 0 && mService->AddRenderer(this) &&
             mService->AddUpdateTarget(this, kUpdatePeriod);
    }
    if (!ok) {
        static_cast<cIGZSystemService *>(this)->Shutdown();
        return false;
    }
    mInitialized = true;
    return true;
}

// 0xb13c35: when initialised, unregisters from the service and lets it go, closes every voice (through the vtable),
// stops the library and empties the buffer.
bool cGZSndEaRenderer::Shutdown()
{
    if (!mInitialized) return true;
    if (mService) {
        mService->RemoveUpdateTarget(this);
        mService->RemoveRenderer(this);
    }
    mService.Assign(nullptr);
    for (uint32_t i = 0; i < mVoices.size(); ++i) static_cast<cIGZSndEaRendererEffects *>(this)->CloseVoice(i);
    mVoices.clear();
    isnd::Terminate();
    mBuffer.clear();
    mInitialized = false;
    return true;
}

// ---- cIGZSndUpdateTarget ----

// 0xb13d27
void cGZSndEaRenderer::Update(uint32_t)
{
    if (!mDirty) return;
    mDirty = false;
    RebuildListener();
}

// 0xb13d42: the matrix with columns (top x front, top, front), inverted; then the service calls NotifySound on its
// sounds (the service is not checked).
void cGZSndEaRenderer::RebuildListener()
{
    const cGZSndVec3 &t = mTop, &f = mFront;
    float *const m = mMatrix;
    m[0] = Mul(f.z, t.y) - Mul(f.y, t.z);
    m[3] = Mul(f.x, t.z) - Mul(f.z, t.x);
    m[6] = Mul(f.y, t.x) - Mul(f.x, t.y);
    m[1] = t.x;
    m[4] = t.y;
    m[7] = t.z;
    m[2] = f.x;
    m[5] = f.y;
    m[8] = f.z;
    float inverse[9];
    std::memcpy(m, Invert3x3(inverse, m), sizeof(inverse));
    mService->ForEachUpdateTarget(&NotifySound, 0, nullptr);
}

// 0xb12fa6: a sound with a place (cIGZSndEa3d) works it out again for the new listener.
bool __cdecl cGZSndEaRenderer::NotifySound(cIGZUnknown *sound, uint32_t, void *)
{
    cRZAutoRefCount<cIGZSndEa3d> placed;
    if (sound->QueryInterface(cIGZSndEa3d::kIid, placed.AsPPVoid())) placed->UpdateForListener();
    return true;
}

// ---- cIGZSndRenderer ----

// 0xb13a6e
bool cGZSndEaRenderer::SetLevel(int32_t level) { return SetLevelValue(float(level)); }

// 0xb13a4b: EA's level is out of 127.
bool cGZSndEaRenderer::SetLevelValue(float level)
{
    mLevel = level;
    isnd::SetMasterVolume(int(level * 127.0f));
    return true;
}

// 0xb13102
int32_t cGZSndEaRenderer::GetLevel()
{
    float level;
    GetLevelValue(&level);
    return int32_t(level);
}

// 0xb130f4
bool cGZSndEaRenderer::GetLevelValue(float *out)
{
    *out = mLevel;
    return true;
}

// 0xb133e4
bool cGZSndEaRenderer::Pause(uint32_t)
{
    mPaused = true;
    return true;
}

// 0xb13d1d
bool cGZSndEaRenderer::Resume()
{
    mPaused = false;
    return true;
}

// ---- cIGZSndEaRenderer ----

// 0xb133c0
bool cGZSndEaRenderer::SupportsStereo()
{
    uint8_t flag = 1;
    return isnd::QueryOutputMode(isnd::kOutputStereo, &flag) < 0 ? false : flag != 0;
}

// 0xb13cef
bool cGZSndEaRenderer::SetMixCallback(isnd::MixCallback callback)
{
    isnd::EnterCritical();
    isnd::SetMixCallback(callback);
    isnd::LeaveCritical();
    return true;
}

// 0xb13d08
bool cGZSndEaRenderer::ClearMixCallback()
{
    isnd::EnterCritical();
    isnd::SetMixCallback(nullptr);
    isnd::LeaveCritical();
    return true;
}

// 0xb13268
void cGZSndEaRenderer::GetMatrix(float *out9) { std::memcpy(out9, mMatrix, sizeof(mMatrix)); }

// 0xb136af
void cGZSndEaRenderer::SetFactors(float a, float b, float c)
{
    mFactors = {a, b, c};
    mDirty = true;
}

// 0xb13082
void cGZSndEaRenderer::GetFactors(float *a, float *b, float *c)
{
    *a = mFactors.x;
    *b = mFactors.y;
    *c = mFactors.z;
}

// 0xb12ea3
bool cGZSndEaRenderer::SupportsOutputMode(uint32_t mode)
{
    uint8_t flag = 0;
    return isnd::QueryOutputMode(mode, &flag) < 0 ? false : flag != 0;
}

// 0xb13b5d
bool cGZSndEaRenderer::SetOutputMode(uint32_t mode)
{
    if (!static_cast<cIGZSndEaRenderer *>(this)->SupportsOutputMode(mode)) return false;
    return isnd::SetOutputMode(mode) >= 0;
}

// 0xb131a5: the out word is written whatever the library did, like slots 14, 16 and 19's.
bool cGZSndEaRenderer::GetOutputMode(uint32_t *mode)
{
    uint32_t value = 0; // DEVIATION(init): 0xb131a5 hands on an uninitialised word when the library fails
    const int status = isnd::GetOutputMode(&value);
    *mode = value;
    return status >= 0;
}

// 0xb12eca
bool cGZSndEaRenderer::ClampSampleRate(uint32_t rate, uint32_t *clamped)
{
    int result = 0; // DEVIATION(init): 0xb12eca, as 0xb131a5
    const int status = isnd::ClampSampleRate(0, int(rate), &result);
    *clamped = uint32_t(result);
    return status >= 0;
}

// 0xb13b7c: the rate itself is set, not what it was clamped to.
bool cGZSndEaRenderer::SetSampleRate(uint32_t rate)
{
    uint32_t clamped;
    if (!static_cast<cIGZSndEaRenderer *>(this)->ClampSampleRate(rate, &clamped)) return false;
    return isnd::SetSampleRate(0, int(rate)) >= 0;
}

// 0xb131c4
bool cGZSndEaRenderer::GetSampleRate(uint32_t *rate)
{
    uint32_t value = 0; // DEVIATION(init): 0xb131c4, as 0xb131a5
    const int status = isnd::GetSampleRate(0, &value);
    *rate = value;
    return status >= 0;
}

// 0xb12ef0
bool cGZSndEaRenderer::QueryDeviceMaxVoices(uint32_t device, uint32_t)
{
    uint32_t count;
    return isnd::GetDeviceMaxVoices(device, &count) >= 0;
}

// 0xb13afa
bool cGZSndEaRenderer::SetVoiceCount(uint32_t device, uint32_t count) { return isnd::SetVoiceCount(device, count) >= 0; }

// 0xb13133
bool cGZSndEaRenderer::GetDeviceMaxVoices(uint32_t device, uint32_t *count)
{
    uint32_t value = 0; // DEVIATION(init): 0xb13133, as 0xb131a5
    const int status = isnd::GetVoiceCount(device, &value);
    *count = value;
    return status >= 0;
}

// 0xb13ae8
bool cGZSndEaRenderer::SetMaxStreams(uint32_t count) { return isnd::SetMaxStreams(count) >= 0; }

// 0xb1359a: stored (and marked dirty) only when it moved by more than a few units in the last place.
void cGZSndEaRenderer::SetPositionB(const cGZSndVec3 *v)
{
    if (Near(mPositionB, *v)) return;
    mPositionB = *v;
    mDirty = true;
}

// 0xb13746: the same test for each vector.
void cGZSndEaRenderer::SetListener(const cGZSndVec3 *position, const cGZSndVec3 *top, const cGZSndVec3 *front)
{
    if (!Near(mPosition, *position)) {
        mPosition = *position;
        mDirty = true;
    }
    if (!Near(mTop, *top)) {
        mTop = *top;
        mDirty = true;
    }
    if (!Near(mFront, *front)) {
        mFront = *front;
        mDirty = true;
    }
}

// 0xb13071
void cGZSndEaRenderer::GetPositionB(cGZSndVec3 *out) { *out = mPositionB; }

// 0xb130cf
void cGZSndEaRenderer::GetListener(cGZSndVec3 *position, cGZSndVec3 *top, cGZSndVec3 *front)
{
    *position = mPosition;
    *top = mTop;
    *front = mFront;
}

// ---- cIGZSnd3DListener ----

// 0xb131e6
void cGZSndEaRenderer::GetPosition(float *x, float *y, float *z)
{
    Put(x, mPosition.x);
    Put(y, mPosition.y);
    Put(z, mPosition.z);
}

// 0xb13ba5: the second position follows.
bool cGZSndEaRenderer::SetPosition(float x, float y, float z)
{
    mPosition = {x, y, z};
    mPositionB = mPosition;
    mDirty = true;
    return true;
}

// 0xb13156
void cGZSndEaRenderer::GetOrientation(float *topX, float *topY, float *topZ, float *frontX, float *frontY, float *frontZ)
{
    Put(topX, mTop.x);
    Put(topY, mTop.y);
    Put(topZ, mTop.z);
    Put(frontX, mFront.x);
    Put(frontY, mFront.y);
    Put(frontZ, mFront.z);
}

// 0xb13b11
bool cGZSndEaRenderer::SetOrientation(float topX, float topY, float topZ, float frontX, float frontY, float frontZ)
{
    mTop = {topX, topY, topZ};
    mFront = {frontX, frontY, frontZ};
    mDirty = true;
    return true;
}

// 0xb12e97
cIGZSnd3DListenerEx *cGZSndEaRenderer::AsListenerEx() { return this; }

// ---- cIGZSnd3DListenerEx ----

// 0xb1327b
void cGZSndEaRenderer::GetVector70(float *x, float *y, float *z)
{
    Put(x, mVector70.x);
    Put(y, mVector70.y);
    Put(z, mVector70.z);
}

// 0xb13c08
bool cGZSndEaRenderer::SetVector70(float x, float y, float z)
{
    mVector70 = {x, y, z};
    mDirty = true;
    return true;
}

// 0xb12fda
void cGZSndEaRenderer::GetAll(float *px, float *py, float *pz, float *vx, float *vy, float *vz, float *tx, float *ty,
                              float *tz, float *fx, float *fy, float *fz)
{
    GetPosition(px, py, pz);
    Put(vx, mVector70.x);
    Put(vy, mVector70.y);
    Put(vz, mVector70.z);
    GetOrientation(tx, ty, tz, fx, fy, fz);
}

// 0xb13506
bool cGZSndEaRenderer::SetAll(float px, float py, float pz, float vx, float vy, float vz, float tx, float ty, float tz,
                              float fx, float fy, float fz)
{
    mPosition = {px, py, pz};
    mPositionB = mPosition;
    mVector70 = {vx, vy, vz};
    mTop = {tx, ty, tz};
    mFront = {fx, fy, fz};
    mDirty = true;
    return true;
}

// 0xb130bc
void cGZSndEaRenderer::GetValueAc(float *out) { Put(out, mValueAc); }

// 0xb13733
bool cGZSndEaRenderer::SetValueAc(float value)
{
    mValueAc = value;
    return true;
}

// 0xb13210: the factors' length, summed y, x, z in single precision.
void cGZSndEaRenderer::GetFactorLength(float *out)
{
    if (!out) return;
    const float sum = Add(Add(mFactors.y * mFactors.y, mFactors.x * mFactors.x), mFactors.z * mFactors.z);
    *out = float(std::sqrt(double(sum)));
}

// 0xb13bde
bool cGZSndEaRenderer::SetAllFactors(float value)
{
    mFactors = {value, value, value};
    mDirty = true;
    return true;
}

// 0xb130a9
void cGZSndEaRenderer::GetUnidentifiedB0(float *out) { Put(out, mUnidentifiedB0); }

// 0xb13720
bool cGZSndEaRenderer::SetUnidentifiedB0(float value)
{
    mUnidentifiedB0 = value;
    return true;
}

// ---- cIGZSndEaRendererEffects ----

// 0xb13119
uint32_t cGZSndEaRenderer::GetMaxVoices()
{
    uint32_t count;
    return isnd::GetEffectBusCount(&count) < 0 ? 0 : count;
}

// 0xb13a88: the handle table grows to the library's count when asked for more than it holds; more voices than the library
// has can be set only before Init.
bool cGZSndEaRenderer::SetMaxVoices(uint32_t count)
{
    uint32_t have = 0;
    if (isnd::GetEffectBusCount(&have) < 0) return false;
    if (count > mVoices.size()) mVoices.resize(have);
    if (count <= have) return true;
    if (mInitialized) return false;
    return isnd::SetEffectBusCount(count) >= 0;
}

// 0xb12f0b
bool cGZSndEaRenderer::OpenVoice(uint32_t index, uint32_t preset)
{
    if (index >= mVoices.size()) return false;
    isnd::EffectBus *bus = nullptr;
    if (isnd::OpenEffectBus(0, index, &bus) < 0) return false;
    mVoices[index] = bus;
    if (preset) bus->SetPreset(std::bit_cast<const void *>(preset));
    return true;
}

// 0xb12f68
bool cGZSndEaRenderer::CloseVoice(uint32_t index)
{
    if (index >= mVoices.size()) return false;
    if (mVoices[index]) mVoices[index]->Close();
    mVoices[index] = nullptr;
    return true;
}

// 0xb136e3
bool cGZSndEaRenderer::SetVoiceLevel(uint32_t index, float level)
{
    if (index >= mVoices.size() || !mVoices[index]) return false;
    return mVoices[index]->SetLevel(level) >= 0;
}
