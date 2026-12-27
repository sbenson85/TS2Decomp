// nGZSceneDBAnim::cChannelUberOutletXYZ: the constructor, destructor, pool and every face's bodies (layout and RVAs:
// src/sg/cChannelUberOutletXYZ.h).
#include "sg/cChannelUberOutletXYZ.h"

#include "game/game.h"
#include "ifaces/cChannelUber.h"
#include "game/vtable.h"
#include "rz/RZMemory.h"
#include "sg/SGNodeInterfaces.h"

#include <bit>

// The constructor's hook target (AN_cChannelUberOutletXYZ_Constructor, cChannelUberOutletXYZ.h).
#pragma comment(linker, "/alternatename:_AN_cChannelUberOutletXYZ_Constructor=??0cChannelUberOutletXYZ@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

using Sample = cChannelUberOutlet::Sample;

constexpr float kMinContribution = 0.00075f;

template <typename T> T *At(void *base, ptrdiff_t offset)
{
    return reinterpret_cast<T *>(reinterpret_cast<uintptr_t>(base) + offset);
}

// SSE addss keeps the first operand's payload when both are NaN.
float AddKeepingFirst(float left, float right)
{
    if (left != left) return std::bit_cast<float>(std::bit_cast<uint32_t>(left) | 0x00400000u);
    return left + right;
}

void AddWeighted(float *out, float contribution, const float *translation)
{
    const float x = AddKeepingFirst(contribution * translation[0], out[0]);
    const float y = AddKeepingFirst(contribution * translation[1], out[1]);
    const float z = AddKeepingFirst(contribution * translation[2], out[2]);
    out[0] = x;
    out[1] = y;
    out[2] = z;
}

} // namespace

cChannelUberOutletXYZ::cChannelUberOutletXYZ()
{
    position[0] = 0.0f;
    position[1] = 0.0f;
    position[2] = 0.0f;
}

cChannelUberOutletXYZ::~cChannelUberOutletXYZ() = default;

void *__cdecl cChannelUberOutletXYZ::PoolAllocate(uint32_t)
{
    cChannelUberOutletXYZPool &pool = ts2_rva_1064604;
    auto *item = static_cast<uint8_t *>(pool.freeList);
    if (!item) {
        const uint32_t stride = pool.elementSize;
        auto *const block = static_cast<void **>(RZMemory::Malloc(pool.blockBytes + 8));
        *block = pool.blocks;
        pool.blocks = block;
        item = reinterpret_cast<uint8_t *>(block + 1);
        auto *const last = item + (pool.blockBytes / stride - 1) * stride;
        for (auto *row = item; row < last; row += stride) {
            *static_cast<void **>(static_cast<void *>(row)) = row + stride;
        }
        *static_cast<void **>(static_cast<void *>(last)) = nullptr;
    }
    pool.freeList = *static_cast<void **>(static_cast<void *>(item));
    return item;
}

void __cdecl cChannelUberOutletXYZ::PoolFree(void *block)
{
    if (block) {
        void *&head = ts2_rva_1064604.freeList;
        *static_cast<void **>(block) = head;
        head = block;
    }
}

// 0x9ed4e0: the object's cIGZUnknown reached through the translation face, as the image's factory does (the block goes
// back to the pool if the constructor throws).
cIGZUnknown *__cdecl cChannelUberOutletXYZ::Create()
{
    cChannelUberOutletXYZ *const object = new cChannelUberOutletXYZ;
    return static_cast<cIGZUnknown *>(static_cast<cIChannelUberOutletXYZ *>(object));
}

uint32_t __cdecl cChannelUberOutletXYZ::ClassId() { return kClassId; }

// ---- the translation face ----

// 0x9ed2d0, slot 0 behind its vtordisp thunk: the records' translations averaged by contribution (layer scale times
// record weight), then the additive records added on, each by its own weight.
bool cChannelUberOutletXYZ::SampleTranslation(uint32_t time, float *out)
{
    weight = 0.0f;
    if (channels.empty()) return false;

    // The outlet face's slot 8 (a derived override can write the layer weights and records).
    static_cast<cIChannelUberOutlet *>(this)->EvaluateLayers(time);
    if (weight == 0.0f) return false;

    out[0] = 0.0f;
    out[1] = 0.0f;
    out[2] = 0.0f;
    float accumulated = 0.0f;
    for (const Sample &sample : channels) {
        const float contribution = layerScales[sample.layer] * sample.weight;
        if (contribution > kMinContribution) {
            accumulated = accumulated + contribution;
            AddWeighted(out, contribution, sample.translation);
        }
    }
    if (!(accumulated > 0.0f)) return false;

    const float inverse = 1.0f / accumulated;
    out[0] = inverse * out[0];
    out[1] = inverse * out[1];
    out[2] = inverse * out[2];

    for (Sample &sample : additiveChannels) {
        // Receiver: the record's cChannelUber primary face, returning the record's weight on the x87 stack.
        const float contribution = As<ifaces::cChannelUber>(sample.channel)->EvaluateUnblended(time, &sample);
        if (contribution > kMinContribution) AddWeighted(out, contribution, sample.translation);
    }
    return true;
}

// ---- the outlet face ----

// 0x9ed200, slot 2 behind its vtordisp thunk, eax-ignored: callers use no value. With records (the outlet face's
// ChannelCount) and a target, samples into position (the translation face's slot 0) and hands it to the target.
void cChannelUberOutletXYZ::Apply(uint32_t time)
{
    if (static_cast<cIChannelUberOutlet *>(this)->ChannelCount() > 0 && target) {
        if (static_cast<cIChannelUberOutletXYZ *>(this)->SampleTranslation(time, position))
            target->SetTranslation(position);
    }
}

// ---- the referent face ----

// 0x9ed630: a null out answers false; kIid the translation face, counted through cIExtension; else the base's.
bool cChannelUberOutletXYZ::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != kIid) return cChannelUberOutlet::QueryInterface(iid, out);
    cIChannelUberOutletXYZ *const face = this;
    *out = face;
    // Counted through the extension face (the first virtual base), not through the face handed out.
    static_cast<nGZSceneGraph::cIExtension *>(this)->AddRef();
    return true;
}

// 0x9ed780 (hidden out).
cPersistTypeInfo cChannelUberOutletXYZ::GetTypeInfo()
{
    cPersistTypeInfo info;
    outlet_detail::TypeInfo(&info, "cChannelUberOutletXYZ", kClassId);
    return info;
}

// ---- cIExtension ----

// Slot 15 is the folded return-zero body (0x2a58eb -> 0x6c6b0): the class does not copy itself.
nGZSceneGraph::cIExtension *cChannelUberOutletXYZ::Clone() { return nullptr; }

// 0x9ed750: kIid, else the base's (0xa27cb0).
bool cChannelUberOutletXYZ::IsKindOf(uint32_t iid) { return iid == kIid || cChannelUberOutlet::IsKindOf(iid); }

// 0x9ed4c0: the image's text (read only, 0xe64090).
const char *cChannelUberOutletXYZ::GetTypeName() { return "outlet_uber_XYZ"; }

// ---- the hooks' adapters ----

namespace {
using Self = cChannelUberOutletXYZ;
Self *FromReferent(void *face) { return At<Self>(face, -nGZSceneGraph::cExtension::kReferentOffset); }
Self *FromOutlet(void *face) { return At<Self>(face, -Self::kOutletFaceOffset); }
Self *FromXyz(void *face) { return At<Self>(face, -Self::kXyzFaceOffset); }
Self *FromExtension(void *face) { return At<Self>(face, -Self::kExtensionFaceOffset); }
} // namespace

using A = cChannelUberOutletXYZAdapters;

void __fastcall A::Destruct(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->cChannelUberOutletXYZ::~cChannelUberOutletXYZ();
}
// 0x9ed180: the destructor, then flag 1 (without 4) gives the block back to the pool.
Self *__fastcall A::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChannelUberOutletXYZ::~cChannelUberOutletXYZ();
    if ((flags & 1) && !(flags & 4)) Self::PoolFree(self);
    return self;
}
bool __fastcall A::QueryInterface(void *referent, void *, uint32_t iid, void **out)
{
    return FromReferent(referent)->Self::QueryInterface(iid, out);
}
cPersistTypeInfo *__fastcall A::GetTypeInfo(void *, void *, cPersistTypeInfo *out)
{
    // As the base's adapter: the record is built in the caller's buffer.
    return outlet_detail::TypeInfo(out, "cChannelUberOutletXYZ", Self::kClassId);
}
bool __fastcall A::IsKindOf(void *extension, void *, uint32_t iid) { return FromExtension(extension)->Self::IsKindOf(iid); }
const char *__fastcall A::GetTypeName(void *extension, void *) { return FromExtension(extension)->Self::GetTypeName(); }
void __fastcall A::Apply(void *outlet, void *, uint32_t time) { FromOutlet(outlet)->Self::Apply(time); }
bool __fastcall A::SampleTranslation(void *face, void *, uint32_t time, float *out)
{
    return FromXyz(face)->Self::SampleTranslation(time, out);
}

} // namespace nGZSceneDBAnim
