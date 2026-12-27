// nGZSceneDBAnim::cChannelStrategyQ: the constructor, destructor, singleton and the quaternion strategy bodies (layout
// and RVAs: src/sg/cChannelStrategyQ.h).
#include "sg/cChannelStrategyQ.h"

#include "sg/SGUtilities.h"

#include <cmath>
#include <cstring>
#include <emmintrin.h>
#include <new>

// The constructor's hook target (cChannelStrategyQ.h).
#pragma comment(linker, "/alternatename:_AN_cChannelStrategyQ_Constructor=??0cChannelStrategyQ@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

using nGZSceneGraph::QuatMultiply;
using nGZSceneGraph::QuatSlerp;
using nGZSceneGraph::SinCos87;

// The key slots' constants (image floats).
constexpr float kFrameOffset = 16.666666f;     // 0xe62ca8
constexpr float kFramesPerMs = 0.03f;          // 0xe62ca4
constexpr float kMsPerFrame = 33.333332f;      // 0xe62cac
constexpr float kKeyBias = 0.16666667f;        // 0xdb6878
constexpr float kFps = 30.0f;                  // 0xdb50c8
constexpr float kMsPerSecond = 1000.0f;        // 0xda4568
constexpr float kDegToRad = 0.017453292f;      // 0xdb0998
constexpr float kPi = 3.14159274f;             // 0xda77d8
constexpr float kTwoPi = 6.28318548f;          // 0xda20f0

template <typename T> T *At(void *face, ptrdiff_t offset)
{
    return static_cast<T *>(static_cast<void *>(static_cast<uint8_t *>(face) + offset));
}

void StoreWord(void *at, uint32_t value) { std::memcpy(at, &value, 4); }
uint32_t LoadWord(const void *at)
{
    uint32_t value;
    std::memcpy(&value, at, 4);
    return value;
}

using Data = ifaces::cIChannelData;

// SSE's scalar operations in a set operand order: of two NaNs, the first operand's survives (quieted).
float QuietNaN(float nan)
{
    uint32_t bits;
    std::memcpy(&bits, &nan, 4);
    bits |= 0x00400000u;
    std::memcpy(&nan, &bits, 4);
    return nan;
}
float MulS(float x, float y) { return x != x ? QuietNaN(x) : x * y; }
float AddS(float x, float y) { return x != x ? QuietNaN(x) : x + y; }
float SubS(float x, float y) { return x != x ? QuietNaN(x) : x - y; }
float DivS(float x, float y) { return x != x ? QuietNaN(x) : x / y; }

// fld dword + fistp dword under the slots' toward-zero rounding: truncation, 0x80000000 out of range or NaN.
int32_t Truncate(float x) { return _mm_cvtt_ss2si(_mm_set_ss(x)); }
float FloatOf(int32_t i) { return float(i); } // cvtdq2ps

// The x87 control word (the key slots run their whole body, callees included, toward zero).
uint16_t StoreControlWord()
{
    uint16_t cw;
    __asm fnstcw cw
    return cw;
}
void LoadControlWord(uint16_t cw)
{
    __asm fldcw cw
}

// Slot 6's composition of half-angle sines and cosines (x, y, z), each product in the image's operand order.
void ComposeKeys(float *q, float sx, float cx, float sy, float cy, float sz, float cz)
{
    const float cysx = MulS(cy, sx), sycx = MulS(sy, cx), cycx = MulS(cy, cx), sysx = MulS(sy, sx);
    q[0] = SubS(MulS(cz, cysx), MulS(sz, sycx));
    q[1] = AddS(MulS(cz, sycx), MulS(sz, cysx));
    q[2] = SubS(MulS(sz, cycx), MulS(cz, sysx));
    q[3] = AddS(MulS(sz, sysx), MulS(cz, cycx));
}

// Slot 5's composition from a cache's sines and cosines (sin x, cos x, sin y, cos y, sin z, cos z), read from memory.
void ComposeCached(float *q, const float *sc)
{
    const float sxcy = MulS(sc[0], sc[3]), cxsy = MulS(sc[1], sc[2]), cxcy = MulS(sc[1], sc[3]),
                sysx = MulS(sc[2], sc[0]);
    q[0] = SubS(MulS(sxcy, sc[5]), MulS(cxsy, sc[4]));
    q[1] = AddS(MulS(sxcy, sc[4]), MulS(cxsy, sc[5]));
    q[2] = SubS(MulS(cxcy, sc[4]), MulS(sysx, sc[5]));
    q[3] = AddS(MulS(sysx, sc[4]), MulS(cxcy, sc[5]));
}

// Degrees to the quaternion of slot 6: radians, then the x87 sine and cosine of each half angle.
void EulerToQuat(float *q, const float *degrees)
{
    const float x = MulS(degrees[0], kDegToRad), y = MulS(degrees[1], kDegToRad), z = MulS(degrees[2], kDegToRad);
    float sx, cx, sy, cy, sz, cz;
    SinCos87(MulS(x, 0.5f), sx, cx);
    SinCos87(MulS(y, 0.5f), sy, cy);
    SinCos87(MulS(z, 0.5f), sz, cz);
    ComposeKeys(q, sx, cx, sy, cy, sz, cz);
}

// Slot 5's update of one key's cache: each radian angle that is not (ordered) equal to the cached one gets its half
// angle's sine and cosine (cosine stored first) and replaces it. A changed z always recomposes; otherwise only when x
// or y changed. When it recomposes, the quaternion goes to `quat`, then to `also` when given.
void UpdateCache(float *euler, float *sinCos, float *quat, const float *degrees, float *also)
{
    float radians[3];
    for (int i = 0; i < 3; ++i) radians[i] = MulS(degrees[i], kDegToRad);
    bool changed = false;
    for (int i = 0; i < 2; ++i) {
        if (radians[i] != euler[i]) {
            SinCos87(MulS(radians[i], 0.5f), sinCos[2 * i], sinCos[2 * i + 1]);
            changed = true;
            euler[i] = radians[i];
        }
    }
    if (radians[2] != euler[2]) {
        SinCos87(MulS(radians[2], 0.5f), sinCos[4], sinCos[5]);
        euler[2] = radians[2];
    } else if (!changed) {
        return;
    }
    float q[4];
    ComposeCached(q, sinCos);
    std::memcpy(quat, q, 16);
    if (also) std::memcpy(also, q, 16);
}

// The two key frames around `time` (30 per second, ms keys): the frame below it (one less below 0, wrapping), its
// key time and the next frame's, and the time itself, each truncated; and the blend fraction between them, clamped
// to [0, 1] (0 > t gives 0, then minss(1, t): a NaN passes).
struct KeyPair {
    int32_t k0, k1, kt;
};
KeyPair KeyFrames(float time)
{
    const uint32_t n = uint32_t(Truncate(DivS(MulS(time, kFps), kMsPerSecond)));
    const uint32_t i0 = 0.0f > time ? n - 1 : n;
    KeyPair keys;
    keys.k0 = Truncate(AddS(MulS(FloatOf(int32_t(i0)), kMsPerFrame), kKeyBias));
    keys.k1 = Truncate(AddS(MulS(FloatOf(int32_t(i0 + 1)), kMsPerFrame), kKeyBias));
    keys.kt = Truncate(time);
    return keys;
}
float KeyFraction(const KeyPair &keys)
{
    const float k0 = FloatOf(keys.k0);
    const float t = DivS(SubS(FloatOf(keys.kt), k0), SubS(FloatOf(keys.k1), k0));
    if (0.0f > t) return 0.0f;
    return 1.0f < t ? 1.0f : t;
}
// The single key time of the mode-byte path.
float SingleKeyTime(float time)
{
    const int32_t frame = Truncate(MulS(AddS(time, kFrameOffset), kFramesPerMs));
    return AddS(MulS(FloatOf(frame), kMsPerFrame), kKeyBias);
}

// Evaluate: one key set at `time` per angle into out[i]; EvaluateRange: the two keys k0 and k1 (at kt) into a[i], b[i].
// (The ids are the keys' cursors: Evaluate's int32 and EvaluateRange's uint32 view of the same words.)
void SingleKeys(cISharedChannelCubicKeys *keys, float time, int32_t *ids, float *out)
{
    for (uint32_t i = 0; i < 3; ++i) keys->Evaluate(time, ids + i, i, out + i);
}
void PairKeys(cISharedChannelCubicKeys *keys, const KeyPair &k, int32_t *ids, float *a, float *b)
{
    for (uint32_t i = 0; i < 3; ++i)
        keys->EvaluateRange(FloatOf(k.k0), FloatOf(k.k1), FloatOf(k.kt), reinterpret_cast<uint32_t *>(ids + i), i,
                a + i, b + i);
}
uint8_t KeysFlag(cISharedChannelCubicKeys *keys) { return uint8_t(keys->ReplacesBase()); }

// One weighted rotation of Blend: q's half angle acos(w) (0 unless -1 < w < 1; past pi, less 2 pi) scaled by `weight`,
// about q's axis (x, y, z scaled by sin(scaled) / sin(half), or by sin(scaled) when sin(half) is ordered-equal to 0).
void WeightedRotation(float *r, const float *q, float weight)
{
    float half = 0.0f;
    if (q[3] > -1.0f && 1.0f > q[3]) {
        half = float(std::acos(double(q[3])));
        if (half > kPi) half = SubS(half, kTwoPi);
    }
    const float sinHalf = float(std::sin(double(half)));
    const float scaled = MulS(half, weight);
    const float c = float(std::cos(double(scaled)));
    float k = float(std::sin(double(scaled)));
    if (sinHalf != 0.0f) k = DivS(k, sinHalf);
    r[0] = MulS(k, q[0]);
    r[1] = MulS(k, q[1]);
    r[2] = MulS(k, q[2]);
    r[3] = c;
}

} // namespace

// ---- cChannelStrategyQ ----

// 0x9df280: the count and the mode byte cleared (the compiler writes the vbptrs, the interfaces' tables and then the
// class's). cChannelStrategy's constructor is not called: the class is not one.
cChannelStrategyQ::cChannelStrategyQ() = default;

// 0x9df330: the singleton's cell cleared.
cChannelStrategyQ::~cChannelStrategyQ()
{
    ts2_rva_10f5ba0 = nullptr;
}

// 0x9e05b0: the singleton, made on first use (null, and the cell null, if operator new gave none).
void *__cdecl cChannelStrategyQ::Instance()
{
    if (ts2_rva_10f5ba0) return ts2_rva_10f5ba0;
    void *const block = ::operator new(kSize);
    ts2_rva_10f5ba0 = block ? new (block) cChannelStrategyQ : nullptr;
    return ts2_rva_10f5ba0;
}

// 0x9e0580.
void *__cdecl cChannelStrategyQ::InstanceUnknown()
{
    return static_cast<cIGZUnknown *>(static_cast<cChannelStrategyQ *>(Instance()));
}

// 0x9e05a0.
uint32_t __cdecl cChannelStrategyQ::ClassId()
{
    return kClassId;
}

// 0x9e09d0. Answers cIGZUnknown (iid 1), cIChannelStrategy and cIChannelStrategyQ, AddRef'd through the cIGZUnknown.
// Any other iid, or no out pointer: false.
bool cChannelStrategyQ::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == 1) *ppv = static_cast<cIGZUnknown *>(this); // cIGZUnknown's iid
    else if (riid == cIChannelStrategy::kIid) *ppv = static_cast<cIChannelStrategy *>(this);
    else if (riid == cIChannelStrategyQ::kIid) *ppv = static_cast<cIChannelStrategyQ *>(this);
    else return false;
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// The image's AddRef and Release are bodies folded with other classes': the count up; the count down, the object
// deleting itself (primary slot 0) at 0.
uint32_t cChannelStrategyQ::AddRef()
{
    return ++mRefCount;
}
uint32_t cChannelStrategyQ::Release()
{
    const uint32_t left = --mRefCount;
    if (left) return left;
    delete this;
    return 0;
}

// 0x9df3b0. Source 0 is taken even when count is 0. Each source's flag is asked (when its weight is positive) before
// its values; the rotations multiply onto the first in source order.
void cChannelStrategyQ::Blend(Data *dst, uint32_t count, Data *const *sources, const float *weights)
{
    Data *const *const end = sources + count;
    bool flag = false;
    float acc[4];
    float r[4];
    Data *const *src = sources;
    const float *weight = weights;
    do {
        const float w = *weight++;
        if (w > 0.0f && (*src)->GetFlag()) flag = true;
        const float *const q = (*src)->GetSource();
        ++src;
        WeightedRotation(r, q, w);
        if (src == sources + 1) std::memcpy(acc, r, 16);
        else QuatMultiply(acc, acc, r);
    } while (uintptr_t(src) < uintptr_t(end));
    dst->SetValues(acc);
    dst->SetFlag(flag);
}

// 0x9e0600. `normalize` is not read: the weights are always taken as fractions of their running sum.
void cChannelStrategyQ::BlendNormalized(Data *dst, uint32_t count, Data *const *sources, const float *weights, bool)
{
    if (count == 1) {
        dst->SetValues(sources[0]->GetSource());
        return;
    }
    Data *const *const end = sources + count;
    float sum = weights[0];
    const float *const first = sources[0]->GetSource();
    bool flag = sum > 0.0f && sources[0]->GetFlag();
    float acc[4];
    std::memcpy(acc, first, 16);
    const float *weight = weights + 1;
    for (Data *const *src = sources + 1; uintptr_t(src) < uintptr_t(end); ++src) {
        float next[4];
        std::memcpy(next, (*src)->GetSource(), 16);
        const float w = *weight++;
        sum = AddS(sum, w);
        QuatSlerp(acc, DivS(w, sum), acc, next);
        if (w > 0.0f && (*src)->GetFlag()) flag = true;
    }
    dst->SetValues(acc);
    dst->SetFlag(flag);
}

// 0x9e0750. a's four values are read (slot 6) before b's; the slerp runs at b's weight.
void cChannelStrategyQ::Blend2(Data *dst, Data *a, float wa, Data *b, float wb, bool normalize)
{
    if (normalize) {
        const float sum = AddS(wa, wb);
        if (sum != 0.0f) { // a NaN sum scales too
            const float inverse = DivS(1.0f, sum);
            wb = MulS(inverse, wb);
            wa = MulS(inverse, wa);
        }
    }
    float qa[4], qb[4], out[4];
    for (uint32_t i = 0; i < 4; ++i) qa[i] = a->GetValue(i);
    for (uint32_t i = 0; i < 4; ++i) qb[i] = b->GetValue(i);
    QuatSlerp(out, wb, qa, qb);
    dst->SetValues(out);
    bool flag = false;
    if (wa > 0.0f && a->GetFlag()) flag = true;
    if (wb > 0.0f && b->GetFlag()) flag = true;
    dst->SetFlag(flag);
}

// 0x9e0950. Element by element: x, y, z with the sign bit flipped, w copied as it is.
void cChannelStrategyQ::Negate(Data *dst, Data *src)
{
    float *const out = dst->GetValues();
    const float *const in = src->GetSource();
    for (int i = 0; i < 3; ++i) StoreWord(out + i, LoadWord(in + i) ^ 0x80000000u);
    StoreWord(out + 3, LoadWord(in + 3));
    dst->SetFlag(src->GetFlag());
}

// 0x9e0a50.
void cChannelStrategyQ::Clear(Data *dst)
{
    float *const out = dst->GetValues();
    out[0] = 0.0f;
    out[1] = 0.0f;
    out[2] = 0.0f;
    out[3] = 1.0f;
}

// 0x9dfda0. With the mode byte set: one key set; when it changed, the quaternion goes to cache->quat and out.
// Otherwise the two keys around `time` update the cache's two halves, and out is their slerp at the clamped fraction.
bool cChannelStrategyQ::ApplyKeysCached(float time, int32_t *ids, void *cacheWords, float *out,
        cISharedChannelCubicKeys *keys)
{
    QKeyCache *const cache = static_cast<QKeyCache *>(cacheWords);
    const uint16_t saved = StoreControlWord();
    LoadControlWord(uint16_t(saved | 0xc00));
    if (mMode) {
        float degrees[3];
        SingleKeys(keys, SingleKeyTime(time), ids, degrees);
        UpdateCache(cache->euler, cache->sinCos, cache->quat, degrees, out);
    } else {
        const KeyPair k = KeyFrames(time);
        float a[3], b[3];
        PairKeys(keys, k, ids, a, b);
        UpdateCache(cache->euler, cache->sinCos, cache->quat, a, nullptr);
        UpdateCache(cache->eulerB, cache->sinCosB, cache->quatB, b, nullptr);
        QuatSlerp(out, KeyFraction(k), cache->quat, cache->quatB);
    }
    LoadControlWord(saved);
    return true;
}

// 0x9df670. With the mode byte set: one key set; otherwise the slerp between the two keys around `time` at the clamped
// fraction. The result goes to dst (SetValues), then dst's flag from keys slot 27.
bool cChannelStrategyQ::ApplyKeys(float time, int32_t *ids, Data *dst, cISharedChannelCubicKeys *keys)
{
    const uint16_t saved = StoreControlWord();
    LoadControlWord(uint16_t(saved | 0xc00));
    float q[4];
    if (mMode) {
        float degrees[3];
        SingleKeys(keys, SingleKeyTime(time), ids, degrees);
        EulerToQuat(q, degrees);
    } else {
        const KeyPair k = KeyFrames(time);
        float a[3], b[3];
        PairKeys(keys, k, ids, a, b);
        float qa[4], qb[4];
        EulerToQuat(qa, a);
        EulerToQuat(qb, b);
        QuatSlerp(q, KeyFraction(k), qa, qb);
    }
    dst->SetValues(q);
    dst->SetFlag(KeysFlag(keys));
    LoadControlWord(saved);
    return true;
}

// Slot 7: the body the image's table shares with cChannelStrategy (0x9de0d0), the key range cut to zero.
uint32_t cChannelStrategyQ::Evaluate(cISharedChannelCubicKeys *keys, float t1, float t2, float end, uint32_t refuseEmpty)
{
    return ZeroKeyRange(keys, t1, t2, end, refuseEmpty);
}

// ---- the hooks' adapters ----

namespace {
using Self = cChannelStrategyQ;
Self *FromUnknown(void *face) { return At<Self>(face, -Self::kUnknownFaceOffset); }
Self *FromStrategy(void *face) { return At<Self>(face, -Self::kStrategyFaceOffset); }
} // namespace

using A = cChannelStrategyQAdapters;

void __fastcall A::Destruct(void *self, void *)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(self)->Self::~cChannelStrategyQ();
}
// 0x9df380: the destructor, then flag 1 frees the block (sized delete, 0x824624 in the image).
void *__fastcall A::DeletingDestructor(void *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(self)->Self::~cChannelStrategyQ();
    if (flags & 1) ::operator delete(self, Self::kSize);
    return self;
}
bool __fastcall A::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    return FromUnknown(unknown)->Self::QueryInterface(riid, ppv);
}
void __fastcall A::Blend(void *face, void *, Data *dst, uint32_t count, Data *const *sources, const float *weights)
{
    FromStrategy(face)->Self::Blend(dst, count, sources, weights);
}
void __fastcall A::BlendNormalized(void *face, void *, Data *dst, uint32_t count, Data *const *sources,
                                   const float *weights, bool normalize)
{
    FromStrategy(face)->Self::BlendNormalized(dst, count, sources, weights, normalize);
}
void __fastcall A::Blend2(void *face, void *, Data *dst, Data *a, float wa, Data *b, float wb, bool normalize)
{
    FromStrategy(face)->Self::Blend2(dst, a, wa, b, wb, normalize);
}
void __fastcall A::Negate(void *face, void *, Data *dst, Data *src) { FromStrategy(face)->Self::Negate(dst, src); }
void __fastcall A::Clear(void *face, void *, Data *dst) { FromStrategy(face)->Self::Clear(dst); }
bool __fastcall A::ApplyKeysCached(void *face, void *, float time, int32_t *ids, QKeyCache *cache, float *out,
                                   cISharedChannelCubicKeys *keys)
{
    return FromStrategy(face)->Self::ApplyKeysCached(time, ids, cache, out, keys);
}
bool __fastcall A::ApplyKeys(void *face, void *, float time, int32_t *ids, Data *dst, cISharedChannelCubicKeys *keys)
{
    return FromStrategy(face)->Self::ApplyKeys(time, ids, dst, keys);
}

} // namespace nGZSceneDBAnim
