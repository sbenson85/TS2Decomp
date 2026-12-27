// nGZSceneDBAnim::cChannelStrategy and cChannelStrategyXYZ: the constructors, destructors, singletons and the strategy
// bodies (layout and RVAs: src/sg/cChannelStrategy.h).
#include "sg/cChannelStrategy.h"

#include <cstring>
#include <new>

// The constructors' hook targets (cChannelStrategy.h).
#pragma comment(linker, "/alternatename:_AN_cChannelStrategy_Constructor=??0cChannelStrategy@nGZSceneDBAnim@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cChannelStrategyXYZ_Constructor=??0cChannelStrategyXYZ@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

template <typename T> T *At(void *face, ptrdiff_t offset)
{
    return static_cast<T *>(static_cast<void *>(static_cast<uint8_t *>(face) + offset));
}

using Data = ifaces::cIChannelData;

// The value count of a channel data's type.
uint32_t Count(Data *data) { return data->GetType()->Count(); }
bool Flag(Data *data) { return data->GetFlag() != 0; }

// SSE's mulss/addss in a set operand order: of two NaNs, the first operand's survives (quieted).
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

// Whether n floats at out and at in can be taken as apart: out past in's last, or out's last before in.
bool Apart(const float *out, const float *in, uint32_t n)
{
    return uintptr_t(out) > uintptr_t(in + (n - 1)) || uintptr_t(out + (n - 1)) < uintptr_t(in);
}

constexpr uint32_t kIidUnknown = 1; // cIGZUnknown's

} // namespace

// ---- cChannelStrategy ----

// 0x9ddc10: the count cleared (the compiler writes the vbptrs, the interfaces' tables and then the class's).
cChannelStrategy::cChannelStrategy() = default;

// 0x9ddc90: the singleton's cell cleared.
cChannelStrategy::~cChannelStrategy()
{
    ts2_rva_10f5b98 = nullptr;
}

// 0x9de140: the singleton, made on first use (null, and the cell null, if operator new gave none).
void *__cdecl cChannelStrategy::Instance()
{
    if (ts2_rva_10f5b98) return ts2_rva_10f5b98;
    void *const block = ::operator new(kSize);
    ts2_rva_10f5b98 = block ? new (block) cChannelStrategy : nullptr;
    return ts2_rva_10f5b98;
}

// 0x9de110.
void *__cdecl cChannelStrategy::InstanceUnknown()
{
    return static_cast<cIGZUnknown *>(static_cast<cChannelStrategy *>(Instance()));
}

// 0x9de130.
uint32_t __cdecl cChannelStrategy::ClassId()
{
    return kClassId;
}

// 0x9de950. Answers cIGZUnknown (iid 1) and cIChannelStrategy, AddRef'd through the cIGZUnknown. Any other iid, or no
// out pointer: false.
bool cChannelStrategy::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIidUnknown) *ppv = static_cast<cIGZUnknown *>(this);
    else if (riid == cIChannelStrategy::kIid) *ppv = static_cast<cIChannelStrategy *>(this);
    else return false;
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// The image's AddRef and Release bodies are folded with other classes' (0x204940, 0x9d1420): the count up; the count
// down, the object deleting itself (primary slot 0) at 0.
uint32_t cChannelStrategy::AddRef()
{
    return ++mRefCount;
}
uint32_t cChannelStrategy::Release()
{
    const uint32_t left = --mRefCount;
    if (left) return left;
    delete this;
    return 0;
}

// 0x9ddd10. The values are fetched again for every source, but the end stays the first fetch's plus the Count.
void cChannelStrategy::Blend(Data *dst, uint32_t count, Data *const *sources, const float *weights)
{
    float *out = dst->GetValues();
    float *const end = out + Count(dst);
    const float *in = sources[0]->GetSource();
    const float w0 = weights[0];
    for (; out < end; ++out, ++in) *out = w0 * *in;
    bool flag = w0 > 0.0f && Flag(sources[0]);
    for (uint32_t k = 1; k < count; ++k) {
        out = dst->GetValues();
        in = sources[k]->GetSource();
        const float w = weights[k];
        for (; out < end; ++out, ++in) *out = w * *in + *out;
        if (w > 0.0f && Flag(sources[k])) flag = true;
    }
    dst->SetFlag(flag);
}

// 0x9de190. The weights' sum is added in order from +0.
void cChannelStrategy::BlendNormalized(Data *dst, uint32_t count, Data *const *sources, const float *weights,
                                       bool normalize)
{
    if (count == 1) {
        dst->SetValues(sources[0]->GetSource());
        return;
    }
    float scale = 1.0f;
    if (normalize) {
        float sum = 0.0f;
        for (const float *w = weights, *const last = weights + count; w < last; ++w) sum += *w;
        scale = sum;
        if (sum != 0.0f) scale = 1.0f / sum;
    }
    float *out = dst->GetValues();
    float *const end = out + Count(dst);
    const float *in = sources[0]->GetSource();
    const float w0 = scale * weights[0];
    for (; out < end; ++out, ++in) *out = w0 * *in;
    bool flag = w0 > 0.0f && Flag(sources[0]);
    for (uint32_t k = 1; k < count; ++k) {
        out = dst->GetValues();
        in = sources[k]->GetSource();
        const float w = scale * weights[k];
        for (; out < end; ++out, ++in) *out = w * *in + *out;
        if (w > 0.0f && Flag(sources[k])) flag = true;
    }
    dst->SetFlag(flag);
}

// 0x9de560.
void cChannelStrategy::Blend2(Data *dst, Data *a, float wa, Data *b, float wb, bool normalize)
{
    if (normalize) {
        const float sum = AddS(wa, wb);
        if (sum != 0.0f) { // a NaN sum scales too
            const float scale = 1.0f / sum;
            wb = MulS(wb, scale);
            wa = MulS(wa, scale);
        }
    }
    const float *inA = a->GetSource();
    const float *const end = inA + Count(a);
    const float *inB = b->GetSource();
    float *out = dst->GetValues();
    // The values are the same whichever way, but which NaN survives depends on the operand order, and the original's
    // order differs between its three passes: blocks of 16 when dst overlaps neither source, then blocks of 4, then
    // single values.
    const uint32_t n = uint32_t(end - inA);
    if (n >= 16 && Apart(out, inA, n) && Apart(out, inB, n)) {
        for (const float *const stop = inA + (n & ~15u); inA < stop; ++inA, ++inB, ++out)
            *out = AddS(MulS(*inB, wb), MulS(wa, *inA));
    }
    if (inA < end && end - inA >= 4) {
        do {
            out[0] = AddS(MulS(wb, inB[0]), MulS(wa, inA[0]));
            out[1] = AddS(MulS(wa, inA[1]), MulS(wb, inB[1]));
            out[2] = AddS(MulS(wa, inA[2]), MulS(wb, inB[2]));
            out[3] = AddS(MulS(wa, inA[3]), MulS(wb, inB[3]));
            inA += 4, inB += 4, out += 4;
        } while (inA < end - 3);
    }
    for (; inA < end; ++inA, ++inB, ++out) *out = AddS(MulS(wb, *inB), MulS(wa, *inA));
    bool flag = false;
    if (wa > 0.0f && Flag(a)) flag = true;
    if (wb > 0.0f && Flag(b)) flag = true;
    dst->SetFlag(flag);
}

// 0x9de800.
void cChannelStrategy::Negate(Data *dst, Data *src)
{
    const float *in = src->GetSource();
    const float *const end = in + Count(src);
    float *out = dst->GetValues();
    for (; in < end; ++in, ++out) *out = -*in;
    dst->SetFlag(src->GetFlag()); // the byte as it is
}

// 0x9def90.
void cChannelStrategy::Clear(Data *dst)
{
    float *out = dst->GetValues();
    float *const end = out + Count(dst);
    for (; out < end; ++out) *out = 0.0f;
}

// 0x9de040. The count is the type's key channel count; each value comes from the keys' Evaluate, and the flag from the
// keys' slot 27.
bool cChannelStrategy::ApplyKeys(float time, int32_t *ids, Data *dst, cISharedChannelCubicKeys *keys)
{
    float *const values = dst->GetValues();
    const int32_t n = dst->GetType()->KeyChannelCount();
    for (int32_t i = 0; i < n; ++i) keys->Evaluate(time, ids + i, uint32_t(i), values + i);
    dst->SetFlag(uint8_t(keys->ReplacesBase()));
    return true;
}

// 0x9de0d0.
uint32_t cChannelStrategy::Evaluate(cISharedChannelCubicKeys *keys, float t1, float t2, float end, uint32_t refuseEmpty)
{
    return ZeroKeyRange(keys, t1, t2, end, refuseEmpty);
}

// Slot 5 is the image's folded return-false body (shared_vf_18a5a0): the plain strategy keeps no cache.
bool cChannelStrategy::ApplyKeysCached(float, int32_t *, void *, float *, cISharedChannelCubicKeys *)
{
    return false;
}

// ---- cChannelStrategyXYZ ----

// 0x9defd0: the base part, then the class's own count cleared (the compiler writes the tables).
cChannelStrategyXYZ::cChannelStrategyXYZ() = default;

// 0x9df080: the singleton's cell cleared, then the base's destructor.
// ORIGINAL-BUG: the base's destructor clears cChannelStrategy's cell as well, so destroying the XYZ singleton forgets a
// live plain strategy singleton (the next cChannelStrategy::Instance makes another).
cChannelStrategyXYZ::~cChannelStrategyXYZ()
{
    ts2_rva_10f5b9c = nullptr;
}

// 0x9df150.
void *__cdecl cChannelStrategyXYZ::Instance()
{
    if (ts2_rva_10f5b9c) return ts2_rva_10f5b9c;
    void *const block = ::operator new(kSize);
    ts2_rva_10f5b9c = block ? new (block) cChannelStrategyXYZ : nullptr;
    return ts2_rva_10f5b9c;
}

// 0x9df120.
void *__cdecl cChannelStrategyXYZ::InstanceUnknown()
{
    return static_cast<cIGZUnknown *>(static_cast<cChannelStrategyXYZ *>(Instance()));
}

// 0x9df140.
uint32_t __cdecl cChannelStrategyXYZ::ClassId()
{
    return kClassId;
}

// 0x9df1f0. Answers cIChannelStrategyXYZ, AddRef'd through the cIGZUnknown; anything else is the base's.
bool cChannelStrategyXYZ::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cIChannelStrategyXYZ::kIid) return cChannelStrategy::QueryInterface(riid, ppv);
    *ppv = static_cast<cIChannelStrategyXYZ *>(this);
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// The image's AddRef slot is the base's folded body, which counts at the unknown face minus 8: here the class's own
// count.
uint32_t cChannelStrategyXYZ::AddRef()
{
    return ++mRefCount;
}

// 0x9df250: the count down; at 0 the object deletes itself (primary slot 0) and 0 is returned.
uint32_t cChannelStrategyXYZ::Release()
{
    const uint32_t left = --mRefCount;
    if (left) return left;
    delete this;
    return 0;
}

// ---- the hooks' adapters ----

namespace {
using Base = cChannelStrategy;
using Xyz = cChannelStrategyXYZ;
Base *FromUnknown(void *face) { return At<Base>(face, -Base::kUnknownFaceOffset); }
Base *FromStrategy(void *face) { return At<Base>(face, -Base::kStrategyFaceOffset); }
Xyz *FromXyzUnknown(void *face) { return At<Xyz>(face, -Xyz::kUnknownFaceOffset); }
} // namespace

using A = cChannelStrategyAdapters;

void __fastcall A::Destruct(void *self, void *)
{
    [[msvc::forceinline_calls]] static_cast<Base *>(self)->Base::~cChannelStrategy();
}
// 0x9ddce0: the destructor, then flag 1 frees the block (sized delete, 0x824624 in the image).
void *__fastcall A::DeletingDestructor(void *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] static_cast<Base *>(self)->Base::~cChannelStrategy();
    if (flags & 1) ::operator delete(self, Base::kSize);
    return self;
}
bool __fastcall A::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    return FromUnknown(unknown)->Base::QueryInterface(riid, ppv);
}
void __fastcall A::Blend(void *face, void *, Data *dst, uint32_t count, Data *const *sources, const float *weights)
{
    FromStrategy(face)->Base::Blend(dst, count, sources, weights);
}
void __fastcall A::BlendNormalized(void *face, void *, Data *dst, uint32_t count, Data *const *sources,
                                   const float *weights, bool normalize)
{
    FromStrategy(face)->Base::BlendNormalized(dst, count, sources, weights, normalize);
}
void __fastcall A::Blend2(void *face, void *, Data *dst, Data *a, float wa, Data *b, float wb, bool normalize)
{
    FromStrategy(face)->Base::Blend2(dst, a, wa, b, wb, normalize);
}
void __fastcall A::Negate(void *face, void *, Data *dst, Data *src) { FromStrategy(face)->Base::Negate(dst, src); }
void __fastcall A::Clear(void *face, void *, Data *dst) { FromStrategy(face)->Base::Clear(dst); }
bool __fastcall A::ApplyKeys(void *face, void *, float time, int32_t *ids, Data *dst, cISharedChannelCubicKeys *keys)
{
    return FromStrategy(face)->Base::ApplyKeys(time, ids, dst, keys);
}
uint32_t __fastcall A::Evaluate(void *face, void *, cISharedChannelCubicKeys *keys, float t1, float t2, float end, uint32_t refuseEmpty)
{
    return FromStrategy(face)->Base::Evaluate(keys, t1, t2, end, refuseEmpty);
}

using AX = cChannelStrategyXYZAdapters;

void __fastcall AX::Destruct(void *self, void *)
{
    [[msvc::forceinline_calls]] static_cast<Xyz *>(self)->Xyz::~cChannelStrategyXYZ();
}
// 0x9df0d0: as the base's.
void *__fastcall AX::DeletingDestructor(void *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] static_cast<Xyz *>(self)->Xyz::~cChannelStrategyXYZ();
    if (flags & 1) ::operator delete(self, Xyz::kSize);
    return self;
}
bool __fastcall AX::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    return FromXyzUnknown(unknown)->Xyz::QueryInterface(riid, ppv);
}
uint32_t __fastcall AX::Release(void *unknown, void *) { return FromXyzUnknown(unknown)->Xyz::Release(); }

} // namespace nGZSceneDBAnim
