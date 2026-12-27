#include "game/owned.h"
#include "sg/cWayPoint.h"

#include "sg/cPathData.h" // cIPathData: the attached items' interface

#include <cstring>
#include <new>

// Our compiler's constructor, by the C name the hook table uses (thiscall, the most-derived flag on the stack).
#pragma comment(linker, "/alternatename:_AN_cWayPoint_Constructor=??0cWayPoint@nGZSceneDBAnim@@QAE@XZ")

TS2_OWNED_STATIC(nGZSceneDBAnim::paths::Pool, 10656f0);

namespace nGZSceneDBAnim {

using paths::InterfaceRef;

namespace {

constexpr uint32_t kIidUnknown = 1, kIidWayPoint = 0x3c1d30c7;

cIPathData *ItemOf(const InterfaceRef &ref) { return static_cast<cIPathData *>(ref.Get()); }

} // namespace

// 0x9f2c60. Most derived, the image first stores the interface's own tables (cIWayPoint's and its cIGZUnknown's), then
// the class's; only the class's stay.
cWayPoint::cWayPoint() : mRefCount(0), mOwner(nullptr), mPosition{}, mKind(0), mTime(0.0f), mWord(0) {}

// 0x9f2d30. The items released in order, then their storage freed.
cWayPoint::~cWayPoint() = default;

inline paths::Pool &WayPointPool() { return ts2_rva_10656f0; }

// 0x9f2da0.
void *__cdecl cWayPoint::PoolAlloc(uint32_t) { return paths::PoolTake(WayPointPool()); }

// 0x9f2e20.
void __cdecl cWayPoint::PoolFree(void *element) { paths::PoolGive(WayPointPool(), element); }

// 0x9f2f60. The new object's cIGZUnknown (never null: the pool does not fail; the image checks each step anyway).
cIGZUnknown *__cdecl cWayPoint::Create()
{
    void *const element = PoolAlloc(kSize);
    if (!element) return nullptr;
    return ::new (element) cWayPoint;
}

// 0x9f2fa0.
uint32_t __cdecl cWayPoint::ClassId() { return kClassId; }

// 0x9f3090 (after its vtordisp thunk 0x9f3086, in one function). The image also answers null for an object at 0 (the
// cIGZUnknown at 0x38); a C++ `this` is never null, so ours has no such branch (no caller can reach it).
bool cWayPoint::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIidUnknown) *ppv = static_cast<cIGZUnknown *>(this);
    else if (riid == kIidWayPoint) *ppv = static_cast<cIWayPoint *>(this);
    else return false;
    AddRef();
    return true;
}

// 0x9e14c4 (the image's, shared with cEventKey).
uint32_t cWayPoint::AddRef() { return ++mRefCount; }

// 0x9e169a (shared likewise): at 0 the object's deleting destructor with 1.
uint32_t cWayPoint::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

void cWayPoint::SetOwner(void *owner) { mOwner = owner; }  // 0x9f3220 (shared)
void cWayPoint::SetKind(uint32_t kind) { mKind = kind; }   // 0x326070 (shared)
void cWayPoint::SetTime(float time) { mTime = time; }      // in its thunk 0x9f31ca
void cWayPoint::SetWord(uint32_t word) { mWord = word; }   // 0x2b6b80 (shared)
void *cWayPoint::Owner() { return mOwner; }                // 0x9d9278 (shared)
uint32_t cWayPoint::Kind() { return mKind; }               // 0x2bc27c (shared)
double cWayPoint::Time() { return mTime; }                 // 0x9f2f46
uint32_t cWayPoint::Word() { return mWord; }               // 0x2b6337 (shared)

// 0x9e627b (shared): the item at `index`, not checked.
cIPathData *cWayPoint::ItemAt(int32_t index) { return ItemOf(mItems.data()[index]); }

// 0x9e641d (shared): (end - begin) >> 2.
int32_t cWayPoint::Count() { return int32_t(mItems.size()); }

// 0x9f3200 (behind its vtordisp thunk 0x9f31ee): eight bytes, then four.
void cWayPoint::SetPosition(const void *position)
{
    std::memcpy(mPosition, position, 8);
    std::memcpy(&mPosition[2], static_cast<const uint8_t *>(position) + 8, 4);
}

// 0x9f3070 (behind its vtordisp thunk 0x9f3059): all twelve bytes read, then written; `out` returned (the path's
// searches read the position through it).
float *cWayPoint::GetPosition(float *out)
{
    float words[3];
    std::memcpy(words, mPosition, 12);
    std::memcpy(out, words, 12);
    return out;
}

// 0x9f2e80 (behind its vtordisp thunk 0x9f2e74): the item counted (a local reference), the vector's own counted copy
// appended (growing as the STL does; a failure unwinds the local), the local released; then the item (not
// null-checked) told the waypoint's face. The image also tells null for an object at 0 (the face at 0x40); a C++
// `this` is never null, so ours has no such branch.
void cWayPoint::AddItem(cIPathData *item)
{
    {
        const InterfaceRef local(item);
        mItems.push_back(local);
    }
    item->SetWayPoint(static_cast<cIWayPoint *>(this));
}

// 0x9f30f0 (behind its vtordisp thunk 0x9f30e7): the item at `index` (not checked) told null, then erased: the later
// items move down (counted assignment), the last slot is released.
void cWayPoint::RemoveItem(uint32_t index)
{
    ItemOf(mItems.data()[index])->SetWayPoint(nullptr);
    mItems.erase(mItems.begin() + index);
}

// 0x9f3030 (behind its vtordisp thunk 0x9f2fae): the first slot holding the pointer, or -1.
int32_t cWayPoint::FindItem(const cIPathData *item)
{
    const uint32_t count = uint32_t(mItems.size());
    for (uint32_t i = 0; i < count; ++i)
        if (mItems.data()[i].Get() == item) return int32_t(i);
    return -1;
}

// 0x9f2fc0 (behind its vtordisp thunk 0x9f2fa6): from `start`, the index before the first item (the face's own slot
// 12, ItemAt) whose start (its slot 5, stored to a float) is at or past `time` (comiss: a NaN is not); the last index
// (count - 1) when none is. The count is the face's slot 15, read once, signed.
int32_t cWayPoint::ItemBefore(float time, int32_t start)
{
    const int32_t count = Count();
    for (int32_t i = start; i < count; ++i) {
        const float v = ItemAt(i)->Start();
        if (v >= time) return i - 1;
    }
    return count - 1;
}

// ---- the hooks' adapters ----

namespace {
template <class T> T *FromPlace(void *at, int32_t offset) { return reinterpret_cast<T *>(paths::Bytes(at) - offset); }
cWayPoint *FromFace(void *face) { return FromPlace<cWayPoint>(face, cWayPoint::kFaceOffset); }
} // namespace

void __fastcall cWayPointAdapters::Destruct(cWayPoint *self, void *)
{
    [[msvc::forceinline_calls]] self->cWayPoint::~cWayPoint();
}
// With the flag 4 too the image calls a sized delete that does nothing (0x140fe0 is a bare ret): the element is neither
// pooled nor freed.
cWayPoint *__fastcall cWayPointAdapters::DeletingDestructor(cWayPoint *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cWayPoint::~cWayPoint();
    if ((flags & 1) && !(flags & 4)) cWayPoint::PoolFree(self);
    return self;
}
bool __fastcall cWayPointAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromPlace<cWayPoint>(unknown, cWayPoint::kUnknownOffset)
        ->cWayPoint::QueryInterface(riid, ppv);
}
void __fastcall cWayPointAdapters::SetPosition(void *face, void *, const void *position)
{
    [[msvc::forceinline_calls]] FromFace(face)->cWayPoint::SetPosition(position);
}
void __fastcall cWayPointAdapters::AddItem(void *face, void *, cIPathData *item)
{
    [[msvc::forceinline_calls]] FromFace(face)->cWayPoint::AddItem(item);
}
void __fastcall cWayPointAdapters::RemoveItem(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] FromFace(face)->cWayPoint::RemoveItem(index);
}
float *__fastcall cWayPointAdapters::GetPosition(void *face, void *, float *out)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cWayPoint::GetPosition(out);
}
int32_t __fastcall cWayPointAdapters::FindItem(void *face, void *, const cIPathData *item)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cWayPoint::FindItem(item);
}
int32_t __fastcall cWayPointAdapters::ItemBefore(void *face, void *, float time, int32_t start)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cWayPoint::ItemBefore(time, start);
}

} // namespace nGZSceneDBAnim
