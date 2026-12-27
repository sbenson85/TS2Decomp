#include "sg/cBlendInterval.h"

#include "game/owned.h"
#include "rz/RZMemory.h"
#include "sg/cChannelUberSampling.h" // uber::X87Rounding, X87Result (and fenv_access on)

#include <bit>
#include <cstring>
#include <emmintrin.h>
#include <new>

// Our compiler's constructor, by the C name the hook table uses (thiscall, the most-derived flag on the stack).
#pragma comment(linker, "/alternatename:_AN_cBlendInterval_Constructor=??0cBlendInterval@nGZSceneDBAnim@@QAE@XZ")

// The pool's globals (owned statics, game/owned.h): the element size (0x30), the block size (0x1800), the list of blocks and
// the free list.
TS2_OWNED_STATIC(uint32_t, 1068260);
TS2_OWNED_STATIC(uint32_t, 1068264);
TS2_OWNED_STATIC(void *, 1068268);
TS2_OWNED_STATIC(void *, 106826c);

namespace nGZSceneDBAnim {

namespace {

constexpr uint32_t kIidUnknown = 1, kIidBlendInterval = 0x4b96aa0d;

uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }

// ---- SSE scalar arithmetic in the original's operand order: of two NaNs the first operand's, quieted ----
float QuietNaN(float v)
{
    uint32_t bits;
    std::memcpy(&bits, &v, 4);
    bits |= 0x00400000u;
    std::memcpy(&v, &bits, 4);
    return v;
}
double QuietNaN(double v)
{
    uint64_t bits;
    std::memcpy(&bits, &v, 8);
    bits |= 0x0008000000000000ull;
    std::memcpy(&v, &bits, 8);
    return v;
}
template <class T> T Add(T a, T b) { return a != a ? QuietNaN(a) : a + b; }
template <class T> T Sub(T a, T b) { return a != a ? QuietNaN(a) : a - b; }
template <class T> T Mul(T a, T b) { return a != a ? QuietNaN(a) : a * b; }
template <class T> T Div(T a, T b) { return a != a ? QuietNaN(a) : a / b; }
// maxss / minss a, b: b when either is a NaN.
float MaxS(float a, float b) { return a > b ? a : b; }
float MinS(float a, float b) { return a < b ? a : b; }
// xorps with the sign mask, andps with its complement: the sign bit only, NaNs too.
float FlipSign(float v)
{
    uint32_t bits;
    std::memcpy(&bits, &v, 4);
    bits ^= 0x80000000u;
    std::memcpy(&v, &bits, 4);
    return v;
}
float ClearSign(float v)
{
    uint32_t bits;
    std::memcpy(&bits, &v, 4);
    bits &= 0x7fffffffu;
    std::memcpy(&v, &bits, 4);
    return v;
}
// sqrtsd.
double SqrtSd(double v) { return _mm_cvtsd_f64(_mm_sqrt_sd(_mm_setzero_pd(), _mm_set_sd(v))); }
// cvtsd2ss (MXCSR's rounding). A plain float(v) of a double returned in st0 may be compiled as an fstp to a float,
// which rounds by the x87 control word instead (the test runs the two units' rounding apart).
float ToFloat(double v) { return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(v))); }

} // namespace

// 0xa1f9b0.
cBlendInterval::cBlendInterval() : mRefCount(0), mMode(1), mStart(0.0f), mEnd(0.0f), mDuration(0.0f) {}

// 0xa1fa50.
cBlendInterval::~cBlendInterval() = default;

// 0xa1fa90. Pops the free list; when it is empty, first takes a new block from RZMemory::Malloc (block size + 8 bytes),
// links it into the block list (its first word) and threads its elements, from block + 4, into the free list. A Malloc
// failure is not checked (the original writes through null).
void *__cdecl cBlendInterval::PoolAlloc(uint32_t)
{
    void *&freeList = ts2_rva_106826c;
    uint8_t *element = static_cast<uint8_t *>(freeList);
    if (!element) {
        void *&blocks = ts2_rva_1068268;
        const uint32_t &elementSize = ts2_rva_1068260;
        const uint32_t blockSize = ts2_rva_1068264;
        void **const block = static_cast<void **>(RZMemory::Malloc(blockSize + 8));
        block[0] = blocks;
        uint8_t *const first = Bytes(block + 1);
        blocks = block;
        const uint32_t count = blockSize / elementSize;
        // With a count of 0 this is first - elementSize, as in the original (it is never so: 0x1800 / 0x30).
        uint8_t *const last = first + uint32_t((count - 1) * elementSize);
        for (uint8_t *p = first; p < last; p += elementSize) *reinterpret_cast<uint8_t **>(p) = p + elementSize;
        *reinterpret_cast<void **>(last) = nullptr;
        element = first;
    }
    freeList = *reinterpret_cast<void **>(element);
    return element;
}

// 0xa1fb10.
void __cdecl cBlendInterval::PoolFree(void *element)
{
    if (!element) return;
    void *&freeList = ts2_rva_106826c;
    *static_cast<void **>(element) = freeList;
    freeList = element;
}

// 0xa1fb70. The new object's cIGZUnknown (the image's reaches it through the face's vbtable: the same place), each step
// null-checked as in the original (never null: the pool does not fail).
cIGZUnknown *__cdecl cBlendInterval::Create()
{
    void *const element = PoolAlloc(kSize);
    if (!element) return nullptr;
    return ::new (element) cBlendInterval;
}

// 0xa1fc80 (after its vtordisp thunk 0xa1fc75, in one function). The image also answers null for an object at 0 (the
// cIGZUnknown at 0x20); a C++ `this` is never null, so ours has no such branch (no caller can reach it).
bool cBlendInterval::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIidUnknown) *ppv = static_cast<cIGZUnknown *>(this);
    else if (riid == kIidBlendInterval) *ppv = static_cast<cIBlendInterval *>(this);
    else return false;
    AddRef();
    return true;
}

// 0x9d8e10 (the image's, shared).
uint32_t cBlendInterval::AddRef() { return ++mRefCount; }

// 0x9d8ee0 (shared likewise): at 0 the object's deleting destructor with 1.
uint32_t cBlendInterval::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

void cBlendInterval::SetMode(uint32_t mode) { mMode = mode; }               // 0x2b6b80 (shared)
void cBlendInterval::SetEnd(float value) { mEnd = value; }                  // 0x9d6fe0 (shared)
void cBlendInterval::SetDuration(float value) { mDuration = value; }        // 0xa1f5e0 (shared)
uint32_t cBlendInterval::Mode() { return mMode; }                           // 0x2b6340 (shared)
float cBlendInterval::Start() { return mStart; }                            // 0x9e3680 (shared)
float cBlendInterval::End() { return mEnd; }                                // 0x9d6640 (shared)
float cBlendInterval::Duration() { return mDuration; }                      // 0xa0be70 (shared)

// 0xa1fce0 (after its vtordisp thunk 0xa1fcd7, in one function).
void cBlendInterval::SetStart(float value) { mStart = value; }

// 0xa1fc40 (after its vtordisp thunk 0xa1fc31, in one function): A == B (ucomiss; a NaN false).
bool cBlendInterval::IsConstant() { return mStart == mEnd; }

// 0xa1fc60 (after its vtordisp thunk 0xa1fc55, in one function): A or B below 0 (comiss 0, v; a NaN no).
bool cBlendInterval::AnyNegative() { return 0.0f > mStart || 0.0f > mEnd; }

// 0xa1fed0 (after its vtordisp thunk 0xa1febd, in one function): A at or before 0, B at or past D, the ramp between.
// A NaN t is not at or before 0 (comiss 0, t; jb) but is at or past D (comiss D, t; jbe): B.
float cBlendInterval::Evaluate(float t)
{
    if (0.0f >= t) return mStart;
    const float d = mDuration;
    if (!(d > t)) return mEnd;
    return Add(Div(Mul(Sub(mEnd, mStart), t), d), mStart);
}

// 0xa1fbc0 (after its vtordisp thunk 0xa1fbb6, in one function): the ramp's integral over [from, to], each end
// clamped to [0, D] (maxss 0, then minss D: a NaN end stays NaN), 0 unless the upper end is above the lower: the
// trapezoid ((B - A) / 2 (l + u) / D) (u - l) + (u - l) A, the sum and products in the original's operand order.
float cBlendInterval::Integral(float from, float to)
{
    const float d = mDuration;
    const float upper = MinS(d, MaxS(0.0f, to));
    const float lower = MinS(d, MaxS(0.0f, from));
    if (!(upper > lower)) return 0.0f;
    const float width = Sub(upper, lower);
    const float ramp = Mul(Div(Mul(Mul(Sub(mEnd, mStart), 0.5f), Add(lower, upper)), d), width);
    return Add(ramp, Mul(width, mStart));
}

// 0xa1fd00 (behind its vtordisp thunk 0xa1fcee): from time `from`, the time at which the ramp's integral has grown by
// `amount`, into *at; the result is the amount left over past D (0 when it is reached before D).
//   - from at or past D (comiss from, D; a NaN goes on): *at = from, `amount` left.
//   - the integral from `from` to D (the face's slot 11, a virtual call: through the vbtable) at most `amount`: *at = D
//     (re-read), the rest left: fld amount; fsub integral on the x87 (its precision and rounding, not stored to a float).
//   - a flat ramp (|A - B| below 1e-5, in double): *at = 2 amount / (B + A) + max(0, from).
//   - else the root of the quadratic, (s - A) / 2k, or (-A - s) / 2k when that is before max(0, from), with
//     k = (B - A) / 2 / D and s the square root of the discriminant (clamped at 0 in float), in double.
// A, B and D are read after the slot call.
double cBlendInterval::Solve(float from, float amount, float *at)
{
    const float duration = mDuration;
    if (from >= duration) {
        *at = from;
        return amount;
    }
    const float integral = Integral(from, duration);
    if (amount >= integral) {
        double rest;
        {
            uber::X87Rounding rounding;
            rest = uber::X87Result(double(amount) - double(integral));
        }
        // D's bits (a signalling NaN not quieted through a float register).
        std::memcpy(at, &mDuration, 4);
        return rest;
    }
    const float a = mStart, b = mEnd;
    const float start = MaxS(0.0f, from);
    if (1e-5 > double(ClearSign(Sub(a, b)))) {
        *at = Add(Div(Add(amount, amount), Add(b, a)), start);
        return 0.0;
    }
    const float slope = Sub(b, a);
    const double k = double(Div(Mul(slope, 0.5f), mDuration));
    const float m = Add(Div(Mul(Mul(start, 0.5f), slope), mDuration), a);
    const float c = Sub(Mul(m, FlipSign(start)), amount);
    const double discriminant = Sub(double(Mul(a, a)), Mul(double(c), Mul(k, 4.0)));
    const float s = ToFloat(SqrtSd(double(MaxS(0.0f, ToFloat(discriminant)))));
    const double twoK = k + k;
    const float root = ToFloat(Div(double(Sub(s, a)), twoK));
    *at = root;
    if (start > root) *at = ToFloat(Div(double(Sub(FlipSign(a), s)), twoK));
    return 0.0;
}

// ---- the hooks' adapters ----

namespace {
cBlendInterval *FromPlace(void *at, int32_t offset) { return reinterpret_cast<cBlendInterval *>(Bytes(at) - offset); }
cBlendInterval *FromFace(void *face) { return FromPlace(face, cBlendInterval::kFaceOffset); }
} // namespace

void __fastcall cBlendIntervalAdapters::Destruct(cBlendInterval *self, void *)
{
    [[msvc::forceinline_calls]] self->cBlendInterval::~cBlendInterval();
}
// With the flag 4 too the image calls a sized delete that does nothing (0x140fe0 is a bare ret): the element is neither
// pooled nor freed.
cBlendInterval *__fastcall cBlendIntervalAdapters::DeletingDestructor(cBlendInterval *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cBlendInterval::~cBlendInterval();
    if ((flags & 1) && !(flags & 4)) cBlendInterval::PoolFree(self);
    return self;
}
bool __fastcall cBlendIntervalAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromPlace(unknown, cBlendInterval::kUnknownOffset)
        ->cBlendInterval::QueryInterface(riid, ppv);
}
void __fastcall cBlendIntervalAdapters::SetStart(void *face, void *, float value)
{
    [[msvc::forceinline_calls]] FromFace(face)->cBlendInterval::SetStart(value);
}
bool __fastcall cBlendIntervalAdapters::IsConstant(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendInterval::IsConstant();
}
bool __fastcall cBlendIntervalAdapters::AnyNegative(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendInterval::AnyNegative();
}
float __fastcall cBlendIntervalAdapters::Evaluate(void *face, void *, float t)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendInterval::Evaluate(t);
}
float __fastcall cBlendIntervalAdapters::Integral(void *face, void *, float from, float to)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendInterval::Integral(from, to);
}
double __fastcall cBlendIntervalAdapters::Solve(void *face, void *, float from, float amount, float *at)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cBlendInterval::Solve(from, amount, at);
}

} // namespace nGZSceneDBAnim
