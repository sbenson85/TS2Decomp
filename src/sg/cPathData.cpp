#include "game/owned.h"
#include "sg/cPathData.h"

#include "sg/AnimPathsCommon.h"

#include <cstring>
#include <new>

// Our compiler's constructors, by the C names the hook table uses (thiscall, the most-derived flag on the stack).
#pragma comment(linker, "/alternatename:_AN_cPathData_Constructor=??0cPathData@nGZSceneDBAnim@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cPathDataLinear_Constructor=??0cPathDataLinear@nGZSceneDBAnim@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cPathDataCubic_Constructor=??0cPathDataCubic@nGZSceneDBAnim@@QAE@XZ")

TS2_OWNED_STATIC(nGZSceneDBAnim::paths::Pool, 1065ed0);

namespace nGZSceneDBAnim {

using paths::Add;
using paths::Div;
using paths::Mul;
using paths::Sub;

namespace {

constexpr uint32_t kIidUnknown = 1, kIidPathData = 0x3c3878c7, kIidLinear = 0x1c38b79b, kIidCubic = 0xbc38d2c6;

// The interpolation both ways: `key` the searched member, `value` the other. From the first pair, the first pair
// before the last whose key is at or past `at` (comiss: a NaN is not), else the last; the pair before it (the first
// for the first). Its value when the keys' step is not above 0 (a NaN step interpolates); else the value between the
// two, linearly at `at` (the original's operand order). 0 below two pairs.
template <float cPathData::Pair::*kKey, float cPathData::Pair::*kValue>
float Interpolate(const cPathData::Pairs &pairs, float at)
{
    if (pairs.size() < 2) return 0.0f;
    const cPathData::Pair *prev = pairs.data(), *cur = pairs.data();
    const cPathData::Pair *const last = pairs.data() + pairs.size() - 1;
    while (cur != last) {
        if (cur->*kKey >= at) break;
        prev = cur;
        ++cur;
    }
    const float base = prev->*kKey, from = prev->*kValue;
    const float step = Sub(cur->*kKey, base);
    if (0.0f >= step) return from;
    return Add(Div(Mul(Sub(cur->*kValue, from), Sub(at, base)), step), from);
}

} // namespace

// ---- cPathData ----

// 0xa28590.
cPathData::cPathData() : mRefCount(0), mWayPoint(nullptr), mStart(0.0f) {}

// 0xa28640.
cPathData::~cPathData() = default;

// 0xa28860 (after its vtordisp thunk 0xa28858, in one function). The image also answers null for an object at 0 (the
// cIGZUnknown at 0x24); a C++ `this` is never null, so ours has no such branch (no caller can reach it).
bool cPathData::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIidUnknown) *ppv = static_cast<cIGZUnknown *>(this);
    else if (riid == kIidPathData) *ppv = static_cast<cIPathData *>(this);
    else return false;
    AddRef();
    return true;
}

// 0x9f57f0 (the image's, shared with cPath and cBlendFunction2).
uint32_t cPathData::AddRef() { return ++mRefCount; }

// 0x9f61b0 (shared likewise): at 0 the object's deleting destructor with 1.
uint32_t cPathData::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

void cPathData::SetWayPoint(void *wayPoint) { mWayPoint = wayPoint; } // 0xa018b0 (shared)
void cPathData::SetStart(float start) { mStart = start; }             // 0x9d8c50 (shared)
void *cPathData::WayPoint() { return mWayPoint; }                     // 0x9d6290 (shared)
float cPathData::Start() { return mStart; }                           // 0x9d6280 (shared)

// 0xa288c0 (behind its vtordisp thunks 0x9f666c and 0x9f69ca): the pairs dropped (the storage kept).
void cPathData::Clear() { mPairs.clear(); }

// 0xa28810 (behind its vtordisp thunks 0x9f660e and 0x9f6951): a pair appended (growing as the STL does).
void cPathData::Append(float x, float y) { mPairs.push_back(Pair{x, y}); }

// 0xa288d0 (behind its vtordisp thunk 0x9f667c): the last pair's x, 0 below two pairs.
float cPathData::LastX()
{
    const size_t count = mPairs.size();
    if (count < 2) return 0.0f;
    return mPairs[count - 1].x;
}

// 0xa286f0 (behind its vtordisp thunks 0x9f6580 and 0x9f68c5): the x at `y`.
float cPathData::XAtY(float y) { return Interpolate<&Pair::y, &Pair::x>(mPairs, y); }

// 0xa28780 (behind its vtordisp thunks 0x9f6606 and 0x9f6946): the y at `x`.
float cPathData::YAtX(float x) { return Interpolate<&Pair::x, &Pair::y>(mPairs, x); }

// ---- cPathDataLinear ----

cPathDataLinear::cPathDataLinear() = default;  // 0x9f6460
cPathDataLinear::~cPathDataLinear() = default; // 0x9f6510

// 0x9f6590. The new object's cIGZUnknown. The original's operator new throws on failure (its null branch dead).
cIGZUnknown *__cdecl cPathDataLinear::Create()
{
    void *const memory = ::operator new(kSize);
    if (!memory) return nullptr;
    return new (memory) cPathDataLinear;
}

uint32_t __cdecl cPathDataLinear::ClassId() { return kClassId; } // 0x9f6600

// 0x9f6620 (after its vtordisp thunk 0x9f6616, in one function). Null for an object at 0 in the image, as cPathData's.
bool cPathDataLinear::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIidLinear) return cPathData::QueryInterface(riid, ppv);
    *ppv = static_cast<cIPathDataLinear *>(this);
    AddRef();
    return true;
}

// ---- cPathDataCubic ----

cPathDataCubic::cPathDataCubic() = default;  // 0x9f6690 (the records left as they were)
cPathDataCubic::~cPathDataCubic() = default; // 0x9f6760

inline paths::Pool &PathDataCubicPool() { return ts2_rva_1065ed0; }

void *__cdecl cPathDataCubic::PoolAlloc(uint32_t) { return paths::PoolTake(PathDataCubicPool()); } // 0x9f67c0
void __cdecl cPathDataCubic::PoolFree(void *element) { paths::PoolGive(PathDataCubicPool(), element); } // 0x9f6840

// 0x9f68d0. The new object's cIGZUnknown (never null: the pool does not fail).
cIGZUnknown *__cdecl cPathDataCubic::Create()
{
    void *const element = PoolAlloc(kSize);
    if (!element) return nullptr;
    return ::new (element) cPathDataCubic;
}

uint32_t __cdecl cPathDataCubic::ClassId() { return kClassId; } // 0x9f6940

// 0x9f6970 (after its vtordisp thunk 0x9f695c, in one function): as cPathDataLinear's, with the cubic face.
bool cPathDataCubic::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIidCubic) return cPathData::QueryInterface(riid, ppv);
    *ppv = static_cast<cIPathDataCubic *>(this);
    AddRef();
    return true;
}

// 0x9f69e0 (behind its vtordisp thunk 0x9f69d5): sixteen bytes read, then written.
// ORIGINAL-BUG: 0x9f69e0: the record index is not checked; an index outside 0..2 addresses memory past mControls.
void cPathDataCubic::SetControl(int32_t index, const uint32_t *record)
{
    uint32_t words[4];
    std::memcpy(words, record, 16);
    std::memcpy(mControls[index], words, 16);
}

// 0x9f68b0 (behind its vtordisp thunk 0x9f689f): sixteen bytes read, then written; `out` returned (eax).
// ORIGINAL-BUG: 0x9f68b0: the record index is not checked; an index outside 0..2 addresses memory past mControls.
uint32_t *cPathDataCubic::GetControl(uint32_t *out, int32_t index)
{
    uint32_t words[4];
    std::memcpy(words, mControls[index], 16);
    std::memcpy(out, words, 16);
    return out;
}

// ---- the hooks' adapters ----

namespace {
template <class T> T *FromPlace(void *at, int32_t offset) { return reinterpret_cast<T *>(paths::Bytes(at) - offset); }
cPathData *FromFace(void *face) { return FromPlace<cPathData>(face, cPathData::kFaceOffset); }
} // namespace

void __fastcall cPathDataAdapters::Destruct(cPathData *self, void *)
{
    [[msvc::forceinline_calls]] self->cPathData::~cPathData();
}
// The flag 4 is not read.
cPathData *__fastcall cPathDataAdapters::DeletingDestructor(cPathData *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cPathData::~cPathData();
    if (flags & 1) ::operator delete(self, cPathData::kSize);
    return self;
}
// `unknown` is object + 0x24 whatever the kind (the cubic kind's QueryInterface hands its own, 0x30 on, moved back).
bool __fastcall cPathDataAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromPlace<cPathData>(unknown, cPathData::kUnknownOffset)
        ->cPathData::QueryInterface(riid, ppv);
}
void __fastcall cPathDataAdapters::Clear(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cPathData::Clear();
}
void __fastcall cPathDataAdapters::Append(void *face, void *, float x, float y)
{
    [[msvc::forceinline_calls]] FromFace(face)->cPathData::Append(x, y);
}
float __fastcall cPathDataAdapters::LastX(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cPathData::LastX();
}
float __fastcall cPathDataAdapters::XAtY(void *face, void *, float y)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cPathData::XAtY(y);
}
float __fastcall cPathDataAdapters::YAtX(void *face, void *, float x)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cPathData::YAtX(x);
}

void __fastcall cPathDataAdapters::LinearDestruct(cPathDataLinear *self, void *)
{
    [[msvc::forceinline_calls]] self->cPathDataLinear::~cPathDataLinear();
}
// The flag 4 is not read.
cPathDataLinear *__fastcall cPathDataAdapters::LinearDeletingDestructor(cPathDataLinear *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cPathDataLinear::~cPathDataLinear();
    if (flags & 1) ::operator delete(self, cPathDataLinear::kSize);
    return self;
}
bool __fastcall cPathDataAdapters::LinearQueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromPlace<cPathDataLinear>(unknown, cPathData::kUnknownOffset)
        ->cPathDataLinear::QueryInterface(riid, ppv);
}

void __fastcall cPathDataAdapters::CubicDestruct(cPathDataCubic *self, void *)
{
    [[msvc::forceinline_calls]] self->cPathDataCubic::~cPathDataCubic();
}
// With the flag 4 too the image calls a sized delete that does nothing (0x140fe0 is a bare ret): no free.
cPathDataCubic *__fastcall cPathDataAdapters::CubicDeletingDestructor(cPathDataCubic *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cPathDataCubic::~cPathDataCubic();
    if ((flags & 1) && !(flags & 4)) cPathDataCubic::PoolFree(self);
    return self;
}
bool __fastcall cPathDataAdapters::CubicQueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromPlace<cPathDataCubic>(unknown, cPathDataCubic::kUnknownOffset)
        ->cPathDataCubic::QueryInterface(riid, ppv);
}
void __fastcall cPathDataAdapters::SetControl(void *face, void *, int32_t index, const uint32_t *record)
{
    [[msvc::forceinline_calls]] FromPlace<cPathDataCubic>(face, cPathDataCubic::kCubicFaceOffset)
        ->cPathDataCubic::SetControl(index, record);
}
uint32_t *__fastcall cPathDataAdapters::GetControl(void *face, void *, uint32_t *out, int32_t index)
{
    [[msvc::forceinline_calls]] return FromPlace<cPathDataCubic>(face, cPathDataCubic::kCubicFaceOffset)
        ->cPathDataCubic::GetControl(out, index);
}

} // namespace nGZSceneDBAnim
