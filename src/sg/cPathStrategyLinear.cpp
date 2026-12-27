#include "sg/cPathStrategyLinear.h"

#include "sg/cPath.h"
#include "sg/cWayPoint.h"

#include <cstring>
#include <new>

extern "C" void *ts2_rva_10f5d04;

// Our compiler's constructor, by the C name the hook table uses (thiscall, the most-derived flag on the stack).
#pragma comment(linker, "/alternatename:_AN_cPathStrategyLinear_Constructor=??0cPathStrategyLinear@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

static_assert(sizeof(cPathStrategyLinear) == cPathStrategyLinear::kSize, "cPathStrategyLinear size");

using paths::Add;
using paths::Bytes;
using paths::Mul;
using paths::Sub;

namespace {

inline cPathStrategyLinear *&Instance() { return reinterpret_cast<cPathStrategyLinear *&>(ts2_rva_10f5d04); }

} // namespace

cPathStrategyLinear::cPathStrategyLinear() = default;

cPathStrategyLinear::~cPathStrategyLinear() { Instance() = nullptr; }

// 0x9f3360. The original's operator new throws on failure (GetInstance's null branch dead).
cIGZUnknown *__cdecl cPathStrategyLinear::Create() { return static_cast<cIGZUnknown *>(GetInstance()); }

uint32_t __cdecl cPathStrategyLinear::ClassId() { return kClassId; }

cPathStrategyLinear *__cdecl cPathStrategyLinear::GetInstance()
{
    if (Instance()) return Instance();
    Instance() = new (::operator new(kSize)) cPathStrategyLinear;
    return Instance();
}

// Null for an object at 0 in the image, as the base's.
bool cPathStrategyLinear::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid) return cPathStrategy::QueryInterface(riid, ppv);
    *ppv = static_cast<cIPathStrategyLinear *>(this);
    AddRef();
    return true;
}

void cPathStrategyLinear::Prepare(void *path) { pathstrategy::PrepareKind(path, true); }

bool cPathStrategyLinear::ItemPosition(void *item, float along, float *out)
{
    const pathstrategy::Chain chain = pathstrategy::ItemChain(item);
    if (!chain.path) return false;
    auto *const wayPoint = static_cast<cIWayPoint *>(chain.wayPoint);
    auto *const path = static_cast<cIPath *>(chain.path);
    float local[3];
    const float *const here = wayPoint->GetPosition(local);
    std::memcpy(out, here, 8);
    std::memcpy(out + 2, here + 2, 4);
    const int32_t index = path->FindWayPoint(wayPoint);
    if (index < int32_t(uint32_t(pathstrategy::PathCount(chain.path)) - 1u)) {
        const float *const next = pathstrategy::PathPosition(chain.path, local, index + 1);
        const float x = Add(Mul(Sub(next[0], out[0]), along), out[0]);
        const float y = Add(Mul(Sub(next[1], out[1]), along), out[1]);
        const float z = Add(Mul(Sub(next[2], out[2]), along), out[2]);
        out[0] = x;
        out[1] = y;
        out[2] = z;
    }
    return true;
}

bool cPathStrategyLinear::ItemDirection(void *item, float, float *out)
{
    const pathstrategy::Chain chain = pathstrategy::ItemChain(item);
    if (!chain.path || pathstrategy::PathCount(chain.path) < 2) return false;
    int32_t index = static_cast<cIPath *>(chain.path)->FindWayPoint(static_cast<cIWayPoint *>(chain.wayPoint));
    if (index > int32_t(uint32_t(pathstrategy::PathCount(chain.path)) - 2u)) {
        index = int32_t(uint32_t(pathstrategy::PathCount(chain.path)) - 2u);
    }
    float a[3], b[3];
    pathstrategy::PathPosition(chain.path, a, index);
    pathstrategy::PathPosition(chain.path, b, index + 1);
    return pathstrategy::UnitStep(a, b, out);
}

bool cPathStrategyLinear::ItemSecondDerivative(void *item, float along, float *out)
{
    return ZeroSecondDerivative(item, along, out);
}
bool cPathStrategyLinear::ItemCurvature(void *item, float along, float *out) { return ZeroCurvature(item, along, out); }

// ---- the hooks' adapters ----

namespace {
template <class T> T *FromPlace(void *at, int32_t offset) { return reinterpret_cast<T *>(Bytes(at) - offset); }
cPathStrategyLinear *FromFace(void *face) { return FromPlace<cPathStrategyLinear>(face, cPathStrategy::kFaceOffset); }
} // namespace

void __fastcall cPathStrategyLinearAdapters::Destruct(cPathStrategyLinear *self, void *)
{
    [[msvc::forceinline_calls]] self->cPathStrategyLinear::~cPathStrategyLinear();
}
// The flag 4 is not read.
cPathStrategyLinear *__fastcall cPathStrategyLinearAdapters::DeletingDestructor(cPathStrategyLinear *self, void *,
                                                                               uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cPathStrategyLinear::~cPathStrategyLinear();
    if (flags & 1) ::operator delete(self, cPathStrategyLinear::kSize);
    return self;
}
bool __fastcall cPathStrategyLinearAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromPlace<cPathStrategyLinear>(unknown, cPathStrategy::kUnknownOffset)
        ->cPathStrategyLinear::QueryInterface(riid, ppv);
}
void __fastcall cPathStrategyLinearAdapters::Prepare(void *face, void *, void *path)
{
    [[msvc::forceinline_calls]] FromFace(face)->cPathStrategyLinear::Prepare(path);
}
bool __fastcall cPathStrategyLinearAdapters::Position(void *face, void *, void *item, float along, float *out)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cPathStrategyLinear::ItemPosition(item, along, out);
}
bool __fastcall cPathStrategyLinearAdapters::Direction(void *face, void *, void *item, float along, float *out)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cPathStrategyLinear::ItemDirection(item, along, out);
}

} // namespace nGZSceneDBAnim
