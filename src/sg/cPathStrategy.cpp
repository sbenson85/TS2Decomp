#include "sg/cPathStrategy.h"

#include "rz/StaticGetters.h"
#include "sg/cChannelUberSampling.h"

#include <cmath>
#include <cstring>
#include <new>
#include "ifaces/cIPath.h"
#include "sg/cPathData.h"
#include "sg/cWayPoint.h"

// Our compiler's constructor, by the C name the hook table uses (thiscall, the flag on the stack).
#pragma comment(linker, "/alternatename:_AN_cPathStrategy_Constructor=??0cPathStrategy@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

using paths::Add;
using paths::Bytes;
using paths::InterfaceRef;
using paths::Mul;
using paths::Sub;
using pathstrategy::PathCount;
using pathstrategy::PathPosition;

namespace {

constexpr uint32_t kIidUnknown = 1, kIidStrategy = 0xbc1e2fea;
constexpr uint32_t kPathDataClassId = 0x1c38b7a0, kIidPathData = 0x1c38b79b;
constexpr float kMargin = 0.0001f; // the margin at both ends of a path (the image's constant 0xda74e0, read only)

// The x87 narrowing the original does with fstp to a float: in the x87's rounding. An explicit cvtsd2ss under
// X87Rounding (a plain float(double) of a value a call returned in st0 may be narrowed before MXCSR is set).
float Narrow(double v)
{
    uber::X87Rounding rounding;
    return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(v)));
}

// x87: the path's last time less the margin, stored to a float.
float EndLimit(void *path)
{
    const double last = As<ifaces::cIPath>(path)->Length(); // the last time
    double limit;
    {
        uber::X87Rounding rounding;
        limit = uber::X87Result(last - static_cast<double>(kMargin));
    }
    return Narrow(limit);
}

// The item `time` falls in and the fraction of it at `time`: the path's waypoint before it, that waypoint's item before
// it (`clampAll` every negative index to 0, else only -1).
struct Along {
    void *item;
    float fraction;
};
Along ItemAt(void *path, int32_t index, float time, bool clampAll)
{
    cIWayPoint *const wayPoint = static_cast<cIWayPoint *>(As<ifaces::cIPath>(path)->WayPointAtConst(index));
    int32_t j = wayPoint->ItemBefore(time, 0);
    if (clampAll ? j < 0 : j == -1) j = 0;
    cIPathData *const item = wayPoint->ItemAt(j);
    const float start = item->Start();
    const float fraction = item->YAtX(Sub(time, start));
    return {item, fraction};
}

// A sum of squares in the original's order: (a*a + b*b) + c*c.
float Squares(float a, float b, float c) { return Add(Add(Mul(a, a), Mul(b, b)), Mul(c, c)); }

// The original's length: sqrtsd of the widened float, narrowed by cvtsd2ss (MXCSR's rounding). paths::Root narrows with
// an x87 fstp (the x87's rounding), which differs at a tie when the two units' modes differ.
float SseRoot(float v)
{
    const __m128d wide = _mm_cvtss_sd(_mm_setzero_pd(), _mm_set_ss(v));
    return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_sqrt_sd(_mm_setzero_pd(), wide)));
}

// The CRT's atan2 of two doubles on the x87: a NaN operand comes back as itself (quieted); of two, the x87's choice.
double Atan2(double y, double x)
{
    if (y != y && x != x) return nGZCompGeom::convex::X87Pick(y, x);
    if (y != y) return y;
    if (x != x) return x;
    return std::atan2(y, x);
}

float Negated(float v)
{
    uint32_t bits;
    std::memcpy(&bits, &v, 4);
    bits ^= 0x80000000u;
    std::memcpy(&v, &bits, 4);
    return v;
}

} // namespace

// ---- cPathStrategy ----

// 0xa27ed0.
cPathStrategy::cPathStrategy() : mRefCount(0) {}

// 0xa27f20.
cPathStrategy::~cPathStrategy() = default;

float *cPathStrategy::StartDirection(float *out, void *path)
{
    out[0] = 0.0f;
    out[1] = 0.0f;
    out[2] = 0.0f;
    float first[3];
    PathPosition(path, first, 0);
    const uint32_t count = PathCount(path);
    for (uint32_t i = 1; i < count; ++i) {
        float next[3];
        PathPosition(path, next, int32_t(i));
        out[0] = Sub(next[0], first[0]);
        out[1] = Sub(next[1], first[1]);
        out[2] = Sub(next[2], first[2]);
        if (Squares(out[1], out[0], out[2]) > 0.0f) break;
    }
    return out;
}

float *cPathStrategy::EndDirection(float *out, void *path)
{
    out[0] = 0.0f;
    out[1] = 0.0f;
    out[2] = 0.0f;
    const int32_t count = PathCount(path);
    float last[3];
    PathPosition(path, last, int32_t(uint32_t(count) - 1u));
    for (int32_t i = int32_t(uint32_t(count) - 2u); i >= 0; --i) {
        float before[3];
        PathPosition(path, before, i);
        out[0] = Sub(last[0], before[0]);
        out[1] = Sub(last[1], before[1]);
        out[2] = Sub(last[2], before[2]);
        if (Squares(out[1], out[0], out[2]) > 0.0f) break;
    }
    return out;
}

// 0xa28530 (after its vtordisp thunk 0xa28519). The image also answers null for an object at 0 (the cIGZUnknown at
// 0x10); a C++ `this` is never null, so ours has no such branch (no caller can reach it).
bool cPathStrategy::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIidUnknown) *ppv = static_cast<cIGZUnknown *>(this);
    else if (riid == kIidStrategy) *ppv = static_cast<cIPathStrategy *>(this);
    else return false;
    AddRef();
    return true;
}

// 0x9f57f0 (the image's, shared with cPath, cPathData and cBlendFunction2).
uint32_t cPathStrategy::AddRef() { return ++mRefCount; }

// 0x9f61b0 (shared likewise): at 0 the object's deleting destructor with 1.
uint32_t cPathStrategy::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

float *cPathStrategy::Position(float *out, void *path, float time)
{
    const int32_t index = As<ifaces::cIPath>(path)->WayPointBefore(time, 0);
    if (index == -1) {
        PathPosition(path, out, 0);
        return out;
    }
    const int32_t last = int32_t(uint32_t(PathCount(path)) - 1u);
    if (!(index < last)) {
        PathPosition(path, out, last);
        return out;
    }
    const Along along = ItemAt(path, index, time, true);
    uint32_t local[3];
    ItemPosition(along.item, along.fraction, reinterpret_cast<float *>(local));
    std::memcpy(out, local, 8);
    std::memcpy(out + 2, local + 2, 4);
    return out;
}

float *cPathStrategy::Direction(float *out, void *path, float time)
{
    if (kMargin >= time) return StartDirection(out, path), out;
    if (time >= EndLimit(path)) return EndDirection(out, path), out;
    const int32_t index = As<ifaces::cIPath>(path)->WayPointBefore(time, 0);
    PathCount(path);                                                // the count, not used
    const Along along = ItemAt(path, index, time, false);
    uint32_t local[3];
    ItemDirection(along.item, along.fraction, reinterpret_cast<float *>(local));
    std::memcpy(out, local, 12);
    return out;
}

float cPathStrategy::Heading(void *path, float time)
{
    float direction[3];
    Direction(direction, path, time);
    const double y = static_cast<double>(Negated(direction[0]));
    const double x = static_cast<double>(direction[1]);
    return Narrow(Atan2(y, x));
}

float cPathStrategy::Curvature(void *path, float time)
{
    if (kMargin >= time) return 0.0f;
    if (time >= EndLimit(path)) return 0.0f;
    const int32_t index = As<ifaces::cIPath>(path)->WayPointBefore(time, 0);
    PathCount(path);                                                // the count, not used
    const Along along = ItemAt(path, index, time, false);
    float second[3];
    ItemSecondDerivative(along.item, along.fraction, second);
    float size = 0.0f;
    ItemCurvature(along.item, along.fraction, &size);
    float direction[3];
    Direction(direction, path, time);
    const float cross = Sub(Mul(second[1], direction[0]), Mul(direction[1], second[0]));
    if (0.0f > cross) size = Negated(size);
    return size;
}

// 0x9f3420 (behind the vtordisp thunk 0x9f340b).
bool cPathStrategy::ZeroSecondDerivative(void *item, float, float *out)
{
    const pathstrategy::Chain chain = pathstrategy::ItemChain(item);
    if (!chain.path || PathCount(chain.path) < 2) return false;
    out[0] = 0.0f;
    out[1] = 0.0f;
    out[2] = 0.0f;
    return true;
}

// 0x9f36e0 (behind the vtordisp thunk 0x9f36cf).
bool cPathStrategy::ZeroCurvature(void *item, float, float *out)
{
    const pathstrategy::Chain chain = pathstrategy::ItemChain(item);
    if (!chain.path || PathCount(chain.path) < 2) return false;
    *out = 0.0f;
    return true;
}

// ---- the hooks' adapters ----

namespace {
template <class T> T *FromPlace(void *at, int32_t offset) { return reinterpret_cast<T *>(Bytes(at) - offset); }
cPathStrategy *FromFace(void *face) { return FromPlace<cPathStrategy>(face, cPathStrategy::kFaceOffset); }
} // namespace

void __fastcall cPathStrategyAdapters::Destruct(cPathStrategy *self, void *)
{
    [[msvc::forceinline_calls]] self->cPathStrategy::~cPathStrategy();
}
cPathStrategy *__fastcall cPathStrategyAdapters::DeletingDestructor(cPathStrategy *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cPathStrategy::~cPathStrategy();
    if (flags & 1) ::operator delete(self, cPathStrategy::kSize);
    return self;
}
float *__fastcall cPathStrategyAdapters::StartDirection(cPathStrategy *self, void *, float *out, void *path)
{
    [[msvc::forceinline_calls]] return self->cPathStrategy::StartDirection(out, path);
}
float *__fastcall cPathStrategyAdapters::EndDirection(cPathStrategy *self, void *, float *out, void *path)
{
    [[msvc::forceinline_calls]] return self->cPathStrategy::EndDirection(out, path);
}
bool __fastcall cPathStrategyAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromPlace<cPathStrategy>(unknown, cPathStrategy::kUnknownOffset)
        ->cPathStrategy::QueryInterface(riid, ppv);
}
float *__fastcall cPathStrategyAdapters::Position(void *face, void *, float *out, void *path, float time)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cPathStrategy::Position(out, path, time);
}
float *__fastcall cPathStrategyAdapters::Direction(void *face, void *, float *out, void *path, float time)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cPathStrategy::Direction(out, path, time);
}
float __fastcall cPathStrategyAdapters::Heading(void *face, void *, void *path, float time)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cPathStrategy::Heading(path, time);
}
float __fastcall cPathStrategyAdapters::Curvature(void *face, void *, void *path, float time)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cPathStrategy::Curvature(path, time);
}
bool __fastcall cPathStrategyAdapters::ZeroSecondDerivative(void *, void *, void *item, float along, float *out)
{
    return cPathStrategy::ZeroSecondDerivative(item, along, out);
}
bool __fastcall cPathStrategyAdapters::ZeroCurvature(void *, void *, void *item, float along, float *out)
{
    return cPathStrategy::ZeroCurvature(item, along, out);
}

namespace pathstrategy {

Chain ItemChain(void *item)
{
    if (!item) return {nullptr, nullptr};
    cIPathData *const data = static_cast<cIPathData *>(item);
    void *const wayPoint = data->WayPoint();
    if (!wayPoint) return {nullptr, nullptr};
    void *const again = data->WayPoint(); // asked again, as the original does
    return {wayPoint, static_cast<cIWayPoint *>(again)->Owner()};
}

int32_t PathCount(void *path) { return As<ifaces::cIPath>(path)->WayPointCount(); } // receiver: cIPath

float *PathPosition(void *path, float *out, int32_t index)
{
    return As<ifaces::cIPath>(path)->PositionOfWayPoint(out, index);
}

bool UnitStep(const float *a, const float *b, float *out)
{
    const float dx = Sub(b[0], a[0]), dy = Sub(b[1], a[1]), dz = Sub(b[2], a[2]);
    const float length = SseRoot(Squares(dx, dy, dz));
    if (length == 0.0f) return false;
    out[0] = paths::Div(dx, length);
    out[1] = paths::Div(dy, length);
    out[2] = paths::Div(dz, length);
    return true;
}

void PrepareKind(void *path, bool setTimes)
{
    if (!path || As<ifaces::cIPath>(path)->IsPrepared()) return;
    float total = 0.0f;
    const int32_t count = As<ifaces::cIPath>(path)->WayPointCount(); // receiver: cIPath
    for (int32_t i = 0; i < count; ++i) {
        const InterfaceRef wayPoint(As<ifaces::cIPath>(path)->WayPointAt(i));
        cIWayPoint *const wp = static_cast<cIWayPoint *>(wayPoint.Get());
        DataRef data;
        if (wp->Count() != 0) {
            cIGZUnknown *const item = wp->ItemAt(0);
            void **const slot = data.Out();
            if (!item->QueryInterface(kIidPathData, slot)) {
                while (wp->Count()) wp->RemoveItem(0);
            }
        }
        if (!data.Get()) {
            cIGZCOM *const framework = GZCOM();
            void **const slot = data.Out();
            framework->GetClassObject(kPathDataClassId, kIidPathData, slot); // receiver: cIGZCOM (0x145702, ret 12)
            wp->AddItem(DataRef::Face(data.Get()));
        }
        if (setTimes) wp->SetTime(total);
        data.Get()->SetStart(total);
        data.Get()->Clear();
        data.Get()->Append(0.0f, 0.0f);
        if (i + 1 < count) {
            const InterfaceRef next(As<ifaces::cIPath>(path)->WayPointAt(i + 1)); // receiver: cIPath
            float bufferA[3], bufferB[3];
            const float *const a = wp->GetPosition(bufferA);
            const float *const b = static_cast<cIWayPoint *>(next.Get())->GetPosition(bufferB);
            const float dx = Sub(b[0], a[0]), dy = Sub(b[1], a[1]), dz = Sub(b[2], a[2]);
            const float length = SseRoot(Squares(dy, dx, dz));
            data.Get()->Append(length, 1.0f);
            total = Add(length, total);
        }
    }
}

} // namespace pathstrategy

} // namespace nGZSceneDBAnim
