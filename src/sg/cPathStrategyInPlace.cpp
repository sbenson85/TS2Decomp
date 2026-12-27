#include "sg/cPathStrategyInPlace.h"

#include "game/owned.h"

#include <cstring>
#include <new>

// Our compiler's constructor, by the C name the hook table uses (thiscall, the most-derived flag on the stack).
#pragma comment(linker, "/alternatename:_AN_cPathStrategyInPlace_Constructor=??0cPathStrategyInPlace@nGZSceneDBAnim@@QAE@XZ")

// The single instance GetInstance hands out (owned static, game/owned.h).
TS2_OWNED_STATIC(nGZSceneDBAnim::cPathStrategyInPlace *, 10f5d0c);

namespace nGZSceneDBAnim {

using paths::Bytes;

namespace {

cPathStrategyInPlace *&Instance() { return ts2_rva_10f5d0c; }

} // namespace

cPathStrategyInPlace::cPathStrategyInPlace() = default;

cPathStrategyInPlace::~cPathStrategyInPlace() { Instance() = nullptr; }

// 0x9f5080. The original's operator new throws on failure (GetInstance's null branch dead).
cIGZUnknown *__cdecl cPathStrategyInPlace::Create() { return static_cast<cIGZUnknown *>(GetInstance()); }

uint32_t __cdecl cPathStrategyInPlace::ClassId() { return kClassId; }

cPathStrategyInPlace *__cdecl cPathStrategyInPlace::GetInstance()
{
    if (Instance()) return Instance();
    void *const memory = ::operator new(kSize);
    Instance() = memory ? new (memory) cPathStrategyInPlace : nullptr;
    return Instance();
}

// Null for an object at 0 in the image, as the base's.
bool cPathStrategyInPlace::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid) return cPathStrategy::QueryInterface(riid, ppv);
    *ppv = static_cast<cIPathStrategyInPlace *>(this);
    AddRef();
    return true;
}

void cPathStrategyInPlace::Prepare(void *path) { pathstrategy::PrepareKind(path, false); }

bool cPathStrategyInPlace::ItemPosition(void *item, float, float *out)
{
    const pathstrategy::Chain chain = pathstrategy::ItemChain(item);
    if (!chain.path) return false;
    float local[3];
    const float *const first = pathstrategy::PathPosition(chain.path, local, 0);
    std::memcpy(out, first, 8);
    std::memcpy(out + 2, first + 2, 4);
    return true;
}

bool cPathStrategyInPlace::ItemDirection(void *item, float, float *out)
{
    const pathstrategy::Chain chain = pathstrategy::ItemChain(item);
    if (!chain.path || pathstrategy::PathCount(chain.path) < 2) return false;
    float a[3], b[3];
    pathstrategy::PathPosition(chain.path, a, 0);
    pathstrategy::PathPosition(chain.path, b, 1);
    return pathstrategy::UnitStep(a, b, out);
}

bool cPathStrategyInPlace::ItemSecondDerivative(void *item, float along, float *out)
{
    return ZeroSecondDerivative(item, along, out);
}
bool cPathStrategyInPlace::ItemCurvature(void *item, float along, float *out) { return ZeroCurvature(item, along, out); }

// ---- the hooks' adapters ----

namespace {
template <class T> T *FromPlace(void *at, int32_t offset) { return reinterpret_cast<T *>(Bytes(at) - offset); }
cPathStrategyInPlace *FromFace(void *face) { return FromPlace<cPathStrategyInPlace>(face, cPathStrategy::kFaceOffset); }
} // namespace

void __fastcall cPathStrategyInPlaceAdapters::Destruct(cPathStrategyInPlace *self, void *)
{
    [[msvc::forceinline_calls]] self->cPathStrategyInPlace::~cPathStrategyInPlace();
}
// The flag 4 is not read.
cPathStrategyInPlace *__fastcall cPathStrategyInPlaceAdapters::DeletingDestructor(cPathStrategyInPlace *self, void *,
                                                                                 uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cPathStrategyInPlace::~cPathStrategyInPlace();
    if (flags & 1) ::operator delete(self, cPathStrategyInPlace::kSize);
    return self;
}
bool __fastcall cPathStrategyInPlaceAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromPlace<cPathStrategyInPlace>(unknown, cPathStrategy::kUnknownOffset)
        ->cPathStrategyInPlace::QueryInterface(riid, ppv);
}
void __fastcall cPathStrategyInPlaceAdapters::Prepare(void *face, void *, void *path)
{
    [[msvc::forceinline_calls]] FromFace(face)->cPathStrategyInPlace::Prepare(path);
}
bool __fastcall cPathStrategyInPlaceAdapters::Position(void *face, void *, void *item, float along, float *out)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cPathStrategyInPlace::ItemPosition(item, along, out);
}
bool __fastcall cPathStrategyInPlaceAdapters::Direction(void *face, void *, void *item, float along, float *out)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cPathStrategyInPlace::ItemDirection(item, along, out);
}

} // namespace nGZSceneDBAnim
