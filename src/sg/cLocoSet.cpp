// nGZSceneDBAnim::cLocoSet (lane 261119e, row AN-4e; real C++ inheritance since lane 261123c).
#include "sg/cLocoSet.h"

#include "compgeom/ConvexMath.h"
#include "game/vtable.h"
#include "sg/cChannelUberSampling.h" // uber::X87Rounding, X87Result (and fenv_access on)

#include <bit>
#include <cstring>
#include <emmintrin.h>
#include <new>
#include "ifaces/cIAnimResourceConst.h"

// Our compiler's constructor, by the C name the hook table uses (thiscall, the most-derived flag on the stack).
#pragma comment(linker, "/alternatename:_AN_cLocoSet_Constructor=??0cLocoSet@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

using paths::AddRefThrough;
using paths::ReleaseThrough;

namespace {

constexpr uint32_t kIidUnknown = 1;
constexpr uint32_t kRunKind = 100;                    // the kind whose longest time +0x1c keeps
constexpr uint32_t kStillKindA = 6, kStillKindB = 7;  // the kinds whose longest still time +0x20 keeps
constexpr int32_t kPairKindOffset = 200;              // slot 11's kinds
constexpr int32_t kWeightedKinds = 20;                // slot 12: kinds 100..119, one weight each

constexpr float kPi = 3.14159274f, kTwoPi = 6.28318548f, kHeadingTop = 2.98451304f;
constexpr float kQuarterTurn = 0.785398185f, kSnapEdge = 0.698131680f;
constexpr float kTolerance = 0.00999999978f;
constexpr float kRoundMagic = 12582912.0f; // 1.5 x 2^23: adding it rounds to an integer (MXCSR's direction)
constexpr uint32_t kRoundMagicBits = 0x4b400000u;
constexpr float kDefaultLongest100 = 0.00175000005f, kStillShare = 0.649999976f, kNoWeightTime = 1.75f;
constexpr float kMillis = 1000.0f;
constexpr float kNoTime = -3.40282347e+38f; // -FLT_MAX

// A cycle is an animation resource face; its float slots are loads of its record's floats.
ifaces::cIAnimResourceConst *Resource(void *cycle) { return As<ifaces::cIAnimResourceConst>(cycle); }
uint32_t KindOf(void *cycle) { return Resource(cycle)->Kind(); }

float TimeOf(void *cycle) { return Resource(cycle)->Time(); }
// fstp dword: st0 stored as a float in the x87's rounding (cvtsd2ss under uber::X87Rounding).
float Stored(double st)
{
    const uber::X87Rounding x87;
    return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(st)));
}
// fsubr m (m - st0), fadd m (st0 + m), fmul m (st0 x m), each at the x87's precision and rounding; of two NaNs the
// x87's pick. The memory operands here are never NaN, st0 never signalling (a slot's float comes back through fld).
float SubRStored(double st, float m)
{
    const uber::X87Rounding x87;
    const double v = uber::BothNaN(st, m) ? nGZCompGeom::convex::X87Pick(st, m) : uber::X87Result(double(m) - st);
    return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(v)));
}
float AddStored(double st, float m)
{
    const uber::X87Rounding x87;
    const double v = uber::X87Add(st, m);
    return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(v)));
}
double MulX87(double st, float m)
{
    const uber::X87Rounding x87;
    return uber::X87Result(st * double(m));
}

// andps with 0x7fffffff: the sign bit cleared, NaNs too.
float Abs(float v) { return std::bit_cast<float>(std::bit_cast<uint32_t>(v) & 0x7fffffffu); }

} // namespace

// ---- the entry ----
cLocoSetEntry::cLocoSetEntry(void *cycle, uint32_t value) : mCycle(cycle)
{
    AddRefThrough(mCycle);
    mValue = value;
}
cLocoSetEntry::cLocoSetEntry(const cLocoSetEntry &other) : mCycle(other.mCycle)
{
    if (mCycle) AddRefThrough(mCycle);
    mValue = other.mValue; // read after the AddRef
}
cLocoSetEntry &cLocoSetEntry::operator=(const cLocoSetEntry &other)
{
    if (this != &other) {
        void *const old = mCycle;
        void *const cycle = other.mCycle;
        if (cycle != old) {
            if (cycle) AddRefThrough(cycle);
            mCycle = cycle;
            if (old) ReleaseThrough(old);
        }
    }
    mValue = other.mValue; // read after the pointer's assignment, for itself too
    return *this;
}
cLocoSetEntry::~cLocoSetEntry()
{
    if (mCycle) ReleaseThrough(mCycle);
}

// 0xa0cb60. With spare capacity at the end: copied in place. Elsewhere with spare capacity: a copy of the value made
// first, the last element copied one up, the rest assigned one up from the back, the copy assigned at `where`, then
// released. Full: reallocated (our STL's growth: half again, at least one). These are the image's steps, as our STL
// takes them.
cLocoSetEntry **cLocoSetEntries::Insert(cLocoSetEntry **out, cLocoSetEntry *where, const cLocoSetEntry *value)
{
    Vector &items = Items();
    const ptrdiff_t at = where - items.data();
    items.insert(items.begin() + at, *value);
    *out = items.data() + at;
    return out;
}

// 0xa0cd00 (the compiler writes the vbptrs, the interfaces' tables and then the class's, the vtordisps, then the
// members).
cLocoSet::cLocoSet()
    : mRefCount(0), mId(-1), mItems(), mLongest100(0.0f), mLongestStill(0.0f), mChanged(1), mMoving(0)
{
}

// 0xa0ce30. The entries are released by our Clear, called directly (not through a slot), then the vector freed.
cLocoSet::~cLocoSet() noexcept(false)
{
    cLocoSet::Clear();
}

// 0xa0d1a0.
cIGZUnknown *__cdecl cLocoSet::Create()
{
    return new cLocoSet;
}

// 0xa0d1d0.
uint32_t __cdecl cLocoSet::ClassId() { return kClassId; }

// 0xa0da60 (after its vtordisp thunk 0xa0da58). The image also answers null for an object at 0 (the cIGZUnknown at
// 0x2c); a C++ `this` is never null, so ours has no such branch (no caller can reach it).
bool cLocoSet::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIidUnknown) *ppv = static_cast<cIGZUnknown *>(this);
    else if (riid == cILocoSet::kIid) *ppv = static_cast<cILocoSet *>(this);
    else return false;
    AddRef();
    return true;
}

// 0xa0d0b0 (after its thunk 0xa0d0a3).
uint32_t cLocoSet::AddRef() { return ++mRefCount; }

// 0xa0dac0 (after its thunk 0xa0dab7): at 0 the object's deleting destructor with 1. The image skips it for an object
// at 0 (unreachable, as in QueryInterface).
uint32_t cLocoSet::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

// The image's shared bodies (0x2f472c, 0x2b6357), not hooked.
void cLocoSet::SetId(int32_t id) { mId = id; }
int32_t cLocoSet::GetId() { return mId; }

// 0xa0cf00 (after its thunk 0xa0cef0). Inserted after the cycles of lower kinds and those of its kind no later than it
// (times as floats; a NaN time never later); the cycle AddRef'd for a local entry, which the insert copies, then
// released. Then the longest times: kind 100 against +0x1c, kinds 6 and 7 against +0x20 when the cycle's slot 45 is 0
// (each slot asked again for the value stored). The count and the cycles compared through the face's own slots 14 and
// 5.
void cLocoSet::Add(void *cycle, float value)
{
    const uint32_t kind = KindOf(cycle);
    const float time = TimeOf(cycle);
    const uint32_t count = uint32_t(Count());
    uint32_t i = 0;
    for (; i < count; ++i) {
        const uint32_t other = KindOf(At(int32_t(i)));
        if (other > kind) break;
        if (other == kind && TimeOf(At(int32_t(i))) > time) break;
    }
    {
        cLocoSetEntry *const where = mItems.data() + i;
        const cLocoSetEntry local(cycle, std::bit_cast<uint32_t>(value));
        cLocoSetEntry *inserted;
        Entries().Insert(&inserted, where, &local);
    }
    if (kind == kRunKind) {
        if (TimeOf(cycle) > mLongest100) mLongest100 = TimeOf(cycle);
    } else if (kind == kStillKindA || kind == kStillKindB) {
        if (Resource(cycle)->TurnAngle() == 0.0f && TimeOf(cycle) > mLongestStill) mLongestStill = TimeOf(cycle);
    }
    mChanged = 1;
}

// 0xa0db20 (after its thunk 0xa0db18): the later entries assigned one down, the last released; not checked.
void cLocoSet::Erase(int32_t index)
{
    mItems.erase(mItems.begin() + index);
    mChanged = 1;
}

// 0xa0daf0 (after its thunk 0xa0dad9).
void cLocoSet::Clear()
{
    mItems.clear();
    mChanged = 1;
}

// 0xa0d2b0 (after its thunk 0xa0d2a5): not checked.
void *cLocoSet::At(int32_t index) { return mItems.data()[index].mCycle; }

// 0xa0d710 (after its thunk 0xa0d6fd): not checked.
float cLocoSet::ValueAt(int32_t index) { return std::bit_cast<float>(mItems.data()[index].mValue); }

// 0xa0d970 (after its thunk 0xa0d965): from after + 1 (0 when that is negative, INT_MAX's wrap too); the count through
// slot 14.
int32_t cLocoSet::FindNext(int32_t kind, int32_t after)
{
    const int32_t count = Count();
    const int32_t from = int32_t(uint32_t(after) + 1u);
    for (int32_t i = from < 0 ? 0 : from; i < count; ++i)
        if (int32_t(KindOf(mItems.data()[i].mCycle)) == kind) return i;
    return -1;
}

// 0xa0da00 (after its thunk 0xa0d9ea): from before - 1, or from the last when that is below -1 or not below the count.
int32_t cLocoSet::FindPrevious(int32_t kind, int32_t before)
{
    const int32_t count = Count();
    int32_t i = int32_t(uint32_t(before) - 1u);
    if (i < -1 || i >= count) i = int32_t(uint32_t(count) - 1u);
    for (; i >= 0; --i)
        if (int32_t(KindOf(mItems.data()[i].mCycle)) == kind) return i;
    return -1;
}

// 0xa0d730 (after its thunk 0xa0d71e). The heading brought into (-pi, 0.95 pi] by turns, then snapped to the nearest
// quarter turn (within 0.698 of it, in steps); the phase's fraction by the 1.5 x 2^23 rounding (phase - 0.5 rounded,
// one up when that lands on the phase). Then from after + 1 (as FindNext), each cycle of `kind`: its slot 40 within
// 0.01 of the fraction and its slot 45 within 0.01 of the snapped heading: *flipped 0; else (kinds 6 and 7: the slot
// 40 distance's distance from 0.5) within 0.01 and slot 45 within 0.01 of minus the heading: *flipped 1.
// ORIGINAL-BUG: an infinite heading, or one so large that a turn added changes nothing, never leaves the first loops.
int32_t cLocoSet::FindPose(int32_t kind, float heading, float phase, float *snapped, uint8_t *flipped, int32_t after)
{
    using paths::Add;
    using paths::Mul;
    using paths::Sub;
    float a = heading;
    while (-kPi > a) a = Add(a, kTwoPi);
    while (a > kHeadingTop) a = Sub(a, kTwoPi);
    int32_t steps = 0;
    while (-kSnapEdge > a) a = Add(a, kQuarterTurn), --steps;
    while (a > kSnapEdge) a = Sub(a, kQuarterTurn), ++steps;
    const float turn = Mul(float(steps), kQuarterTurn);
    *snapped = turn;

    const float rounded = Add(Sub(phase, 0.5f), kRoundMagic);
    int32_t whole = int32_t(std::bit_cast<uint32_t>(rounded) - kRoundMagicBits);
    const int32_t up = int32_t(uint32_t(whole) + 1u);
    if (float(up) == phase) whole = up;
    const float fraction = Sub(phase, float(whole));

    const int32_t count = Count();
    const int32_t from = int32_t(uint32_t(after) + 1u);
    for (int32_t i = from < 0 ? 0 : from; i < count; ++i) {
        const uint32_t k = KindOf(mItems.data()[i].mCycle);
        if (int32_t(k) != kind) continue;
        void *const cycle = mItems.data()[i].mCycle; // read again
        const float apart = Abs(SubRStored(Resource(cycle)->PhaseFraction(), fraction));
        if (kTolerance >= apart && kTolerance >= Abs(SubRStored(Resource(cycle)->TurnAngle(), turn))) {
            *flipped = 0;
            return i;
        }
        const float mirrored = k == kStillKindA || k == kStillKindB ? Abs(Sub(apart, 0.5f)) : apart;
        if (kTolerance >= mirrored && kTolerance >= Abs(AddStored(Resource(cycle)->TurnAngle(), turn))) {
            *flipped = 1;
            return i;
        }
    }
    return -1;
}

// 0xa0d2d0 (after its thunk 0xa0d2bd), through the face's own slots 7 and 5. None of `kind`: both -1, -FLT_MAX. One:
// it and -1, its time (st0). Else the pair moved on while `time` is after the second's time and a third follows; then
// the first's time when it is after `time`, the second's when `time` is after it (st0 of a fresh ask, each), or `time`.
double cLocoSet::Bracket(int32_t kind, float time, int32_t *first, int32_t *second)
{
    int32_t a = FindNext(kind, -1);
    if (a == -1) {
        *first = a;
        *second = a;
        return kNoTime;
    }
    int32_t b = FindNext(kind, a);
    if (b == -1) {
        *first = a;
        *second = b;
        return TimeOf(At(a));
    }
    for (int32_t c = FindNext(kind, b); c != -1 && time > TimeOf(At(b)); c = FindNext(kind, c)) a = b, b = c;
    *first = a;
    *second = b;
    if (TimeOf(At(a)) > time) return TimeOf(At(a));
    if (time > TimeOf(At(b))) return TimeOf(At(b));
    return time;
}

// 0xa0d0c0 (after its thunk 0xa0d0b8): the first two of kind + 200 (face slot 7); whether there are two. Only al is
// set (the upper bytes of eax the second out pointer's or the second index's, as left).
bool cLocoSet::FirstTwo(int32_t kind, int32_t *first, int32_t *second)
{
    const int32_t k = int32_t(uint32_t(kind) + uint32_t(kPairKindOffset));
    const int32_t a = FindNext(k, -1);
    *first = a;
    if (a == -1) {
        *second = a;
        return false;
    }
    const int32_t b = FindNext(k, a);
    *second = b;
    return b != -1;
}

// 0xa0d470 (after its thunk 0xa0d45b): kinds 100..119 (the first always, the others when their weight is above 0.01):
// each kind's last cycle's time x 1000 (x87, stored as a float; through slots 7 and 5); the weights of kinds whose
// value is above 0 summed. A sum above 0 (or a NaN): the products weighted by weight / sum, in order. Else the first
// kind's product when above 0, or 1.75.
float cLocoSet::WeightedTime(const float *weights)
{
    using paths::Add;
    using paths::Div;
    using paths::Mul;
    float products[kWeightedKinds];
    float sum = 0.0f;
    for (int32_t i = 0; i < kWeightedKinds; ++i) {
        float last = 0.0f;
        products[i] = 0.0f;
        if (i != 0 && !(weights[i] > kTolerance)) continue;
        const int32_t kind = int32_t(kRunKind) + i;
        for (int32_t at = FindNext(kind, -1); at != -1; at = FindNext(kind, at)) {
            last = Stored(MulX87(TimeOf(At(at)), kMillis));
            products[i] = last;
        }
        if (last > 0.0f) sum = Add(sum, weights[i]);
    }
    if (!(0.0f >= sum)) {
        const float scale = Div(1.0f, sum);
        float total = 0.0f;
        for (int32_t i = 0; i < kWeightedKinds; ++i) {
            // mulss operand order: the weight first for every tenth (the unrolled loop's first), else the product
            const float term = i % 10 == 0 ? Mul(weights[i], products[i]) : Mul(products[i], weights[i]);
            total = Add(total, Mul(term, scale));
        }
        return total;
    }
    return products[0] > 0.0f ? products[0] : kNoWeightTime;
}

// 0xa0d270 (after its thunk 0xa0d267): the first entry holding `cycle` (begin read once; the count through slot 14), or
// -1.
int32_t cLocoSet::IndexOf(const void *cycle)
{
    const uint32_t count = uint32_t(Count());
    const cLocoSetEntry *const items = mItems.data();
    for (uint32_t i = 0; i < count; ++i)
        if (items[i].mCycle == cycle) return int32_t(i);
    return -1;
}

// 0xa0d9e0 (after its thunk 0xa0d9ca): (end - begin) >> 3, arithmetic.
int32_t cLocoSet::Count() { return int32_t(mItems.end() - mItems.begin()); }

// 0xa0d130 (after its thunk 0xa0d11c): 0.00175 while +0x1c is 0 (either sign).
float cLocoSet::Longest100() { return mLongest100 == 0.0f ? kDefaultLongest100 : mLongest100; }

// 0xa0d160 (after its thunk 0xa0d155): while +0x20 is 0, the face's own slot 15 x 0.65 (x87, left in st0).
double cLocoSet::LongestStill()
{
    const float v = mLongestStill;
    if (v != 0.0f) return v;
    return MulX87(Longest100(), kStillShare);
}

// 0xa0d1e0 (after its thunk 0xa0d1d6): after a change, whether any kind 6 or 7 cycle's slot 45 is not 0 (a NaN too);
// the byte +0x25 returned as it is (unchanged since: as laid). The count through slot 14.
uint8_t cLocoSet::AnyMoving()
{
    if (mChanged) {
        mMoving = 0;
        const uint32_t count = uint32_t(Count());
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t k = KindOf(mItems.data()[i].mCycle);
            if ((k == kStillKindA || k == kStillKindB) && !(Resource(mItems.data()[i].mCycle)->TurnAngle() == 0.0f)) {
                mMoving = 1;
                break;
            }
        }
        mChanged = 0;
    }
    return mMoving;
}

// ---- the hooks' adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cLocoSet *FromPlace(void *at, int32_t offset) { return reinterpret_cast<cLocoSet *>(Bytes(at) - offset); }
cLocoSet *FromFace(void *face) { return FromPlace(face, cLocoSet::kFaceOffset); }
cLocoSet *FromUnknown(void *unknown) { return FromPlace(unknown, cLocoSet::kUnknownOffset); }
} // namespace

using A = cLocoSetAdapters;

void __fastcall A::Destruct(cLocoSet *self, void *)
{
    [[msvc::forceinline_calls]] self->cLocoSet::~cLocoSet();
}
// 0xa0ced0: the destructor, then flag 1 frees the block (sized delete, 0x3c). The flag 4 is not read.
cLocoSet *__fastcall A::DeletingDestructor(cLocoSet *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cLocoSet::~cLocoSet();
    if (flags & 1) ::operator delete(self, cLocoSet::kSize);
    return self;
}
bool __fastcall A::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cLocoSet::QueryInterface(riid, ppv);
}
uint32_t __fastcall A::AddRef(void *unknown, void *)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cLocoSet::AddRef();
}
uint32_t __fastcall A::Release(void *unknown, void *)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cLocoSet::Release();
}
void __fastcall A::Add(void *face, void *, void *cycle, float value)
{
    [[msvc::forceinline_calls]] FromFace(face)->cLocoSet::Add(cycle, value);
}
void __fastcall A::Erase(void *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] FromFace(face)->cLocoSet::Erase(index);
}
void __fastcall A::Clear(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cLocoSet::Clear();
}
void *__fastcall A::At(void *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cLocoSet::At(index);
}
float __fastcall A::ValueAt(void *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cLocoSet::ValueAt(index);
}
int32_t __fastcall A::FindNext(void *face, void *, int32_t kind, int32_t after)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cLocoSet::FindNext(kind, after);
}
int32_t __fastcall A::FindPrevious(void *face, void *, int32_t kind, int32_t before)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cLocoSet::FindPrevious(kind, before);
}
int32_t __fastcall A::FindPose(void *face, void *, int32_t kind, float heading, float phase, float *snapped,
                               uint8_t *flipped, int32_t after)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cLocoSet::FindPose(kind, heading, phase, snapped, flipped,
                                                                          after);
}
double __fastcall A::Bracket(void *face, void *, int32_t kind, float time, int32_t *first, int32_t *second)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cLocoSet::Bracket(kind, time, first, second);
}
bool __fastcall A::FirstTwo(void *face, void *, int32_t kind, int32_t *first, int32_t *second)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cLocoSet::FirstTwo(kind, first, second);
}
float __fastcall A::WeightedTime(void *face, void *, const float *weights)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cLocoSet::WeightedTime(weights);
}
int32_t __fastcall A::IndexOf(void *face, void *, const void *cycle)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cLocoSet::IndexOf(cycle);
}
int32_t __fastcall A::Count(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cLocoSet::Count();
}
float __fastcall A::Longest100(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cLocoSet::Longest100();
}
double __fastcall A::LongestStill(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cLocoSet::LongestStill();
}
uint8_t __fastcall A::AnyMoving(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cLocoSet::AnyMoving();
}

} // namespace nGZSceneDBAnim
