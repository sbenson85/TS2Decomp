// nGZSceneDBAnim::cChannelUberOutletQ: the constructor, destructor, pool and every face's bodies (layout and RVAs:
// src/sg/cChannelUberOutletQ.h).
#include "sg/cChannelUberOutletQ.h"

#include "game/game.h"
#include "ifaces/cChannelUber.h"
#include "game/vtable.h"
#include "rz/RZMemory.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"

#include <bit>
#include <cmath>
#include <cstring>

// The constructor's hook target (AN_cChannelUberOutletQ_Constructor, cChannelUberOutletQ.h).
#pragma comment(linker, "/alternatename:_AN_cChannelUberOutletQ_Constructor=??0cChannelUberOutletQ@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

using nGZSceneGraph::QuatMultiply;
using nGZSceneGraph::QuatSlerp;
using Sample = cChannelUberOutlet::Sample;

constexpr float kMinContribution = 0.00075f;

template <typename T> T *At(void *base, ptrdiff_t offset)
{
    return reinterpret_cast<T *>(reinterpret_cast<uintptr_t>(base) + offset);
}

float ScaleComponent(float scale, float component)
{
    // If scaling produced a NaN and the component is also NaN, SSE keeps the scale's payload.
    if (scale != scale) return std::bit_cast<float>(std::bit_cast<uint32_t>(scale) | 0x00400000u);
    return scale * component;
}

// The additive records' quaternions, each scaled to its weight (the angle times the weight about the same axis),
// multiplied into `combined` in turn.
void AccumulateAdditive(float *combined, uint32_t time, Sample *it, const Sample *end)
{
    for (; it != end; ++it) {
        // Receiver: cChannelUber's primary face, supplying the four quaternion words in the record.
        const float weight = As<ifaces::cChannelUber>(it->channel)->EvaluateUnblended(time, it);
        if (weight > kMinContribution) {
            const float w = it->rotation[3];
            float angle = 0.0f;
            if (w > -1.0f && w < 1.0f) {
                angle = static_cast<float>(std::acos(static_cast<double>(w)));
                if (angle > 3.1415927f) angle -= 6.2831855f;
            }
            const float sine = static_cast<float>(std::sin(static_cast<double>(angle)));
            const float weightedAngle = angle * weight;
            const float cosine = static_cast<float>(std::cos(static_cast<double>(weightedAngle)));
            float scale = static_cast<float>(std::sin(static_cast<double>(weightedAngle)));
            if (sine != 0.0f) scale /= sine;
            const float scaled[4] = {ScaleComponent(scale, it->rotation[0]), ScaleComponent(scale, it->rotation[1]),
                                     ScaleComponent(scale, it->rotation[2]), cosine};
            QuatMultiply(combined, combined, scaled);
        }
    }
}

} // namespace

cChannelUberOutletQ::cChannelUberOutletQ() { applyAdditiveWithoutSample = 0; }

cChannelUberOutletQ::~cChannelUberOutletQ() = default;

void *__cdecl cChannelUberOutletQ::PoolAllocate(uint32_t)
{
    cChannelUberOutletQPool &pool = ts2_rva_1064314;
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

void __cdecl cChannelUberOutletQ::PoolFree(void *block)
{
    if (block) {
        void *&head = ts2_rva_1064314.freeList;
        *static_cast<void **>(block) = head;
        head = block;
    }
}

// 0x9ecb60: the object's cIGZUnknown reached through the quaternion face, as the image's factory does (the block goes
// back to the pool if the constructor throws).
cIGZUnknown *__cdecl cChannelUberOutletQ::Create()
{
    cChannelUberOutletQ *const object = new cChannelUberOutletQ;
    return static_cast<cIGZUnknown *>(static_cast<cIChannelUberOutletQ *>(object));
}

uint32_t __cdecl cChannelUberOutletQ::ClassId() { return kClassId; }

// ---- the quaternion face ----

void cChannelUberOutletQ::SetApplyAdditiveWithoutSample(uint8_t enabled) { applyAdditiveWithoutSample = enabled; }

// 0x9ec730, slot 1 behind its vtordisp thunk: the records' quaternions slerped by contribution (layer scale times record
// weight), the additive records multiplied on (before or after, by reverseComposition), then the special first record
// slerped in by its own weight.
bool cChannelUberOutletQ::SampleRotation(uint32_t time, float *out)
{
    weight = 0.0f;
    if (channels.empty()) return false;

    // The outlet face's slot 9 or 8 (a derived override can write the layer weights and records).
    cIChannelUberOutlet *const outlet = this;
    if (firstChannelSpecial) outlet->EvaluateSpecialLayers(time);
    else outlet->EvaluateLayers(time);
    if (weight == 0.0f) return false;

    float accumulated = 0.0f;
    Sample *const begin = channels.data();
    const Sample *const end = begin + channels.size();
    for (auto *sample = begin + (firstChannelSpecial != 0); sample != end; ++sample) {
        const float contribution = layerScales[sample->layer] * sample->weight;
        if (contribution > kMinContribution) {
            if (accumulated == 0.0f) {
                std::memmove(out, sample->rotation, sizeof(sample->rotation));
                accumulated = contribution;
            } else {
                accumulated = contribution + accumulated;
                QuatSlerp(out, contribution / accumulated, out, sample->rotation);
            }
        }
    }

    float additive[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    if ((accumulated > 0.0f || applyAdditiveWithoutSample) && !additiveChannels.empty()) {
        Sample *const first = additiveChannels.data();
        AccumulateAdditive(additive, time, first, first + additiveChannels.size());
        if (reverseComposition) QuatMultiply(out, out, additive);
        else QuatMultiply(out, additive, out);
    }

    if (firstChannelSpecial && firstWeight > kMinContribution) {
        const float *leading = channels.front().rotation;
        if (accumulated == 0.0f) {
            std::memmove(out, leading, sizeof(additive));
            if (applyAdditiveWithoutSample && additive[3] != 1.0f) {
                if (reverseComposition) QuatMultiply(out, out, additive);
                else QuatMultiply(out, additive, out);
            }
        } else {
            const float fraction = firstWeight / (firstWeight + accumulated);
            if (applyAdditiveWithoutSample && additive[3] != 1.0f) {
                if (reverseComposition) QuatMultiply(additive, leading, additive);
                else QuatMultiply(additive, additive, leading);
                leading = additive;
            }
            QuatSlerp(out, fraction, out, leading);
        }
    }
    return accumulated + firstWeight > kMinContribution;
}

// ---- the outlet face ----

// 0x9ec660, slot 2 behind its vtordisp thunk, eax-ignored: callers use no value. With records (the outlet face's
// ChannelCount) and a target, samples into rotation (the quaternion face's slot 1) and hands it to the target.
void cChannelUberOutletQ::Apply(uint32_t time)
{
    if (static_cast<cIChannelUberOutlet *>(this)->ChannelCount() > 0 && target) {
        if (static_cast<cIChannelUberOutletQ *>(this)->SampleRotation(time, rotation)) target->SetRotation(rotation);
    }
}

// ---- the referent face ----

// 0x9eccb0: a null out answers false; kIid the quaternion face, counted through cIExtension; else the base's.
bool cChannelUberOutletQ::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != kIid) return cChannelUberOutlet::QueryInterface(iid, out);
    cIChannelUberOutletQ *const face = this;
    *out = face;
    // Counted through the extension face (the first virtual base), not through the face handed out.
    static_cast<nGZSceneGraph::cIExtension *>(this)->AddRef();
    return true;
}

// 0x9ece20 (hidden out).
cPersistTypeInfo cChannelUberOutletQ::GetTypeInfo()
{
    cPersistTypeInfo info;
    outlet_detail::TypeInfo(&info, "cChannelUberOutletQ", kClassId);
    return info;
}

// ---- cIExtension ----

// Slot 15 is the folded return-zero body (0x2a58eb -> 0x6c6b0): the class does not copy itself.
nGZSceneGraph::cIExtension *cChannelUberOutletQ::Clone() { return nullptr; }

// 0x9ecdf0: kIid, else the base's (0xa27cb0).
bool cChannelUberOutletQ::IsKindOf(uint32_t iid) { return iid == kIid || cChannelUberOutlet::IsKindOf(iid); }

// 0x9ecb30: the image's text (read only, 0xe63e68).
const char *cChannelUberOutletQ::GetTypeName() { return "outlet_uber_Q"; }

// ---- the hooks' adapters ----

namespace {
using Self = cChannelUberOutletQ;
Self *FromReferent(void *face) { return At<Self>(face, -nGZSceneGraph::cExtension::kReferentOffset); }
Self *FromOutlet(void *face) { return At<Self>(face, -Self::kOutletFaceOffset); }
Self *FromQ(void *face) { return At<Self>(face, -Self::kQFaceOffset); }
Self *FromExtension(void *face) { return At<Self>(face, -Self::kExtensionFaceOffset); }
} // namespace

using A = cChannelUberOutletQAdapters;

void __fastcall A::Destruct(Self *self, void *) { [[msvc::forceinline_calls]] self->cChannelUberOutletQ::~cChannelUberOutletQ(); }
// 0x9ec5e0: the destructor, then flag 1 (without 4) gives the block back to the pool.
Self *__fastcall A::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChannelUberOutletQ::~cChannelUberOutletQ();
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
    return outlet_detail::TypeInfo(out, "cChannelUberOutletQ", Self::kClassId);
}
bool __fastcall A::IsKindOf(void *extension, void *, uint32_t iid) { return FromExtension(extension)->Self::IsKindOf(iid); }
const char *__fastcall A::GetTypeName(void *extension, void *) { return FromExtension(extension)->Self::GetTypeName(); }
void __fastcall A::Apply(void *outlet, void *, uint32_t time) { FromOutlet(outlet)->Self::Apply(time); }
void __fastcall A::SetApplyAdditiveWithoutSample(void *face, void *, uint8_t enabled)
{
    FromQ(face)->Self::SetApplyAdditiveWithoutSample(enabled);
}
bool __fastcall A::SampleRotation(void *face, void *, uint32_t time, float *out)
{
    return FromQ(face)->Self::SampleRotation(time, out);
}

} // namespace nGZSceneDBAnim
