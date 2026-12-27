#include "sg/cPathStrategyCubic.h"
#include "sg/cPathData.h"

#include <cmath>
#include <cstring>
#include <emmintrin.h>
#include <new>

// Our compiler's constructor, by the C name the hook table uses (thiscall, the most-derived flag on the stack).
#pragma comment(linker, "/alternatename:_AN_cPathStrategyCubic_Constructor=??0cPathStrategyCubic@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

using paths::Add;
using paths::Bytes;
using paths::InterfaceRef;
using paths::Mul;
using paths::ThroughVbTable;

namespace {

constexpr uint32_t kIidPathDataCubic = 0xbc38d2c6;

cPathStrategyCubic *&Instance() { return ::ts2_rva_10f5d08; }

// Slots 5-8: the item's cIPathDataCubic (a counted reference, released at the end, also when the item did not
// answer but wrote it), handed to `compute`; false for no item or no answer.
template <class F> bool WithCubic(void *item, F &&compute)
{
    if (!item) return false;
    InterfaceRef data;
    void **const out = data.Out();
    auto *const unknown = reinterpret_cast<cIGZUnknown *>(ThroughVbTable(Bytes(item) + 4, 1));
    if (!unknown->QueryInterface(kIidPathDataCubic, out)) return false;
    compute(static_cast<cIPathDataCubic *>(data.Get()));
    return true;
}

// The axes' records as the slots read them: the first from the local buffer, the later ones through the pointer the
// data returns.
struct Records {
    cIPathDataCubic *data;
    float local[4];
    uint32_t first[4];
    uint32_t again[4];
    const float *Get(int32_t axis)
    {
        if (axis == 0) {
            data->GetControl(first, 0);
            std::memcpy(local, first, 16);
            return local;
        }
        const uint32_t *const r = data->GetControl(again, axis);
        std::memcpy(local, r, 16);
        return local;
    }
};

// SSE double arithmetic in the original's operand order (of two NaNs the first's, quieted).
double QuietNaN(double v)
{
    uint64_t bits;
    std::memcpy(&bits, &v, 8);
    bits |= 0x0008000000000000ull;
    std::memcpy(&v, &bits, 8);
    return v;
}
double AddD(double a, double b) { return a != a ? QuietNaN(a) : a + b; }
double SubD(double a, double b) { return a != a ? QuietNaN(a) : a - b; }
double MulD(double a, double b) { return a != a ? QuietNaN(a) : a * b; }
double DivD(double a, double b) { return a != a ? QuietNaN(a) : a / b; }

// c1 + 2 c2 t + 3 c3 t^2 and 2 c2 + 6 c3 t, as slots 6-8 sum them.
float First(const float *c, float t, float t2) { return Add(Add(Mul(Mul(c[3], 3.0f), t2), Mul(Mul(c[2], 2.0f), t)), c[1]); }
float Second(const float *c, float t) { return Add(Mul(Mul(c[3], 6.0f), t), Mul(c[2], 2.0f)); }

} // namespace

cPathStrategyCubic::cPathStrategyCubic() = default;

// The vector's elements released (clear), the global cleared; the vector's block then freed by its own destructor.
cPathStrategyCubic::~cPathStrategyCubic()
{
    mWayPoints.clear();
    Instance() = nullptr;
}

// 0x9f3c30. The original's operator new throws on failure (GetInstance's null branch dead).
cIGZUnknown *__cdecl cPathStrategyCubic::Create() { return static_cast<cIGZUnknown *>(GetInstance()); }

uint32_t __cdecl cPathStrategyCubic::ClassId() { return kClassId; }

cPathStrategyCubic *__cdecl cPathStrategyCubic::GetInstance()
{
    if (Instance()) return Instance();
    void *const memory = ::operator new(kSize);
    Instance() = memory ? new (memory) cPathStrategyCubic : nullptr;
    return Instance();
}

// Null for an object at 0 in the image, as the base's.
bool cPathStrategyCubic::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid) return cPathStrategy::QueryInterface(riid, ppv);
    *ppv = static_cast<cIPathStrategyCubic *>(this);
    AddRef();
    return true;
}

bool cPathStrategyCubic::ItemPosition(void *item, float along, float *out)
{
    return WithCubic(item, [&](cIPathDataCubic *data) {
        const float t2 = Mul(along, along), t3 = Mul(t2, along);
        Records records{data};
        for (int32_t k = 0; k < 3; ++k) {
            const float *const c = records.Get(k);
            out[k] = Add(Add(Add(Mul(c[3], t3), Mul(c[2], t2)), Mul(c[1], along)), c[0]);
        }
    });
}

bool cPathStrategyCubic::ItemDirection(void *item, float along, float *out)
{
    return WithCubic(item, [&](cIPathDataCubic *data) {
        const float t2 = Mul(along, along);
        Records records{data};
        for (int32_t k = 0; k < 3; ++k) out[k] = First(records.Get(k), along, t2);
    });
}

bool cPathStrategyCubic::ItemSecondDerivative(void *item, float along, float *out)
{
    return WithCubic(item, [&](cIPathDataCubic *data) {
        Records records{data};
        for (int32_t k = 0; k < 3; ++k) out[k] = Second(records.Get(k), along);
    });
}

bool cPathStrategyCubic::ItemCurvature(void *item, float along, float *out)
{
    return WithCubic(item, [&](cIPathDataCubic *data) {
        const float t2 = Mul(along, along);
        Records records{data};
        const float *const cx = records.Get(0);
        const double x1 = First(cx, along, t2), x2 = Second(cx, along);
        const float *const cy = records.Get(1);
        const double y1 = First(cy, along, t2), y2 = Second(cy, along);
        const double speed = AddD(MulD(y1, y1), MulD(x1, x1));
        double curvature = 0.0;
        if (speed > 0.0) {
            double cross = SubD(MulD(y2, x1), MulD(y1, x2));
            if (0.0 > cross) cross = -cross;
            const double q = DivD(cross, std::pow(speed, 1.5));
            const double cap = 3.4028234663852886e+38; // FLT_MAX, a double (0xe64718)
            curvature = cap < q ? cap : q;
        }
        *out = _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(curvature)));
    });
}

// ---- the hooks' adapters ----

namespace {
template <class T> T *FromPlace(void *at, int32_t offset) { return reinterpret_cast<T *>(Bytes(at) - offset); }
cPathStrategyCubic *FromFace(void *face) { return FromPlace<cPathStrategyCubic>(face, cPathStrategyCubic::kFaceOffset); }
} // namespace

void __fastcall cPathStrategyCubicAdapters::Destruct(cPathStrategyCubic *self, void *)
{
    [[msvc::forceinline_calls]] self->cPathStrategyCubic::~cPathStrategyCubic();
}
// The flag 4 is not read.
cPathStrategyCubic *__fastcall cPathStrategyCubicAdapters::DeletingDestructor(cPathStrategyCubic *self, void *,
                                                                             uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cPathStrategyCubic::~cPathStrategyCubic();
    if (flags & 1) ::operator delete(self, cPathStrategyCubic::kSize);
    return self;
}
bool __fastcall cPathStrategyCubicAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromPlace<cPathStrategyCubic>(unknown, cPathStrategyCubic::kUnknownOffset)
        ->cPathStrategyCubic::QueryInterface(riid, ppv);
}
void __fastcall cPathStrategyCubicAdapters::Prepare(void *face, void *, void *path)
{
    [[msvc::forceinline_calls]] FromFace(face)->cPathStrategyCubic::Prepare(path);
}
bool __fastcall cPathStrategyCubicAdapters::Position(void *face, void *, void *item, float along, float *out)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cPathStrategyCubic::ItemPosition(item, along, out);
}
bool __fastcall cPathStrategyCubicAdapters::Direction(void *face, void *, void *item, float along, float *out)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cPathStrategyCubic::ItemDirection(item, along, out);
}
bool __fastcall cPathStrategyCubicAdapters::SecondDerivative(void *face, void *, void *item, float along, float *out)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cPathStrategyCubic::ItemSecondDerivative(item, along, out);
}
bool __fastcall cPathStrategyCubicAdapters::Curvature(void *face, void *, void *item, float along, float *out)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cPathStrategyCubic::ItemCurvature(item, along, out);
}

} // namespace nGZSceneDBAnim
