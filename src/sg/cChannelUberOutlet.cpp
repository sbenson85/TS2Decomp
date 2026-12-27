// nGZSceneDBAnim::cChannelUberOutlet: the constructor, destructor and every face's bodies (layout and RVAs:
// src/sg/cChannelUberOutlet.h).
#include "sg/cChannelUberOutlet.h"

#include "game/vtable.h"
#include "ifaces/cChannelUber.h"
#include "gz/GZFill.h"
#include "sg/AnimChannels.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <new>

// The constructor's hook target (AN_cChannelUberOutlet_Constructor, cChannelUberOutlet.h).
#pragma comment(linker, "/alternatename:_AN_cChannelUberOutlet_Constructor=??0cChannelUberOutlet@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {
namespace {

using namespace nGZSceneGraph;
using Sample = cChannelUberOutlet::Sample;

// The channel's outlet (counted through the outlet's cIGZUnknown, which the face's own vbptr finds).
void SetChannelOutlet(cChannelUber &channel, cIChannelUberOutlet *outlet)
{
    void *const previous = channel.outlet_;
    if (outlet != previous) {
        if (outlet) static_cast<cIGZUnknown *>(outlet)->AddRef();
        channel.outlet_ = outlet;
        if (previous) static_cast<cIGZUnknown *>(static_cast<cIChannelUberOutlet *>(previous))->Release();
    }
}

// The outlet kept alive while a channel goes (its own count on the face's cIGZUnknown); the Release may throw.
struct OutletReference {
    cIChannelUberOutlet *face;

    explicit OutletReference(cIChannelUberOutlet *face) : face(face)
    {
        if (face) static_cast<cIGZUnknown *>(face)->AddRef();
    }
    ~OutletReference() noexcept(false)
    {
        if (face) static_cast<cIGZUnknown *>(face)->Release();
    }
};

int32_t Find(const std::vector<Sample> &samples, const cChannelUber *channel)
{
    const auto found = std::find_if(samples.begin(), samples.end(),
                                    [channel](const Sample &sample) { return sample.channel == channel; });
    return found == samples.end() ? -1 : static_cast<int32_t>(found - samples.begin());
}

int32_t InsertionIndex(const std::vector<Sample> &samples, int32_t count, uint32_t layer)
{
    int32_t index = 0;
    while (index < count && samples[index].layer > layer) ++index;
    return index;
}

// Scalar SSE addition keeps its destination's payload when both operands are NaNs.
float Add(float left, float right)
{
    if (left != left) return std::bit_cast<float>(std::bit_cast<uint32_t>(left) | 0x00400000u);
    return left + right;
}

void ClearLowerLayers(cChannelUberOutlet &self, int32_t layer)
{
    while (--layer >= 0) {
        self.layerWeights[layer] = 0.0f;
        self.layerScales[layer] = 0.0f;
    }
}

void NormalizeLayers(cChannelUberOutlet &self, int32_t activeCount)
{
    if (self.weight > 0.0f && self.weight < 1.0f) {
        const float inverse = 1.0f / self.weight;
        for (int32_t i = 0; i < activeCount; ++i) self.layerScales[self.activeLayers[i]] *= inverse;
    }
}

Sample NewSample(cChannelUber *channel, uint32_t layer)
{
    Sample sample;
    sample.channel = channel;
    sample.layer = layer;
    sample.weight = 0.0f;
    std::fill_n(sample.rotation, 3, 0.0f);
    sample.rotation[3] = 1.0f;
    std::fill_n(sample.translation, 3, 0.0f);
    // The attribute payload is written by the channel when it is sampled.
    return sample;
}

} // namespace

cChannelUberOutlet::cChannelUberOutlet()
{
    tag = nullptr;
    nodeDepth = 0;
    binding = nullptr;
    target = nullptr;
    firstWeights = nullptr;
    secondWeights = nullptr;
    weight = 0.0f;
    firstWeight = 0.0f;
    reverseComposition = 1;
    firstChannelSpecial = 0;
    flag = 0;

    GZFillDwords(layerWeights.data(), 0, 9);
    GZFillDwords(layerScales.data(), 0, 9);
}

cChannelUberOutlet::~cChannelUberOutlet()
{
    while (cChannelUberOutlet::ChannelCount() > 0) cChannelUberOutlet::RemoveChannel(0);
    while (cChannelUberOutlet::AdditiveChannelCount() > 0) cChannelUberOutlet::RemoveAdditiveChannel(0);
    firstWeights = nullptr;
    secondWeights = nullptr;
    target = nullptr;
    tag = nullptr;
}

// ---- the outlet face ----

// 0xa27160: the extension, through the vbptr. (The image also answers null for a null object, which a face pointer
// never is.)
cIExtension *cChannelUberOutlet::GetExtensionConst() { return static_cast<cIExtension *>(this); }
cIExtension *cChannelUberOutlet::GetExtension() { return static_cast<cIExtension *>(this); }

cChannelUber *cChannelUberOutlet::GetChannel(int32_t index) { return channels[index].channel; }
float *cChannelUberOutlet::GetLayerWeights() { return layerWeights.data(); }
const char *cChannelUberOutlet::GetName() { return name.AsInterface()->ToChar(); }
void *cChannelUberOutlet::GetTag() { return tag; }
int32_t cChannelUberOutlet::FindChannel(const cChannelUber *channel) { return Find(channels, channel); }
int32_t cChannelUberOutlet::FindAdditiveChannel(const cChannelUber *channel) { return Find(additiveChannels, channel); }
int32_t cChannelUberOutlet::ChannelCount() { return static_cast<int32_t>(channels.size()); }
int32_t cChannelUberOutlet::AdditiveChannelCount() { return static_cast<int32_t>(additiveChannels.size()); }
void cChannelUberOutlet::SetTag(void *value) { tag = value; }
void cChannelUberOutlet::SetBinding(void *value) { binding = value; }
void cChannelUberOutlet::SetFlag(uint8_t value) { flag = value; }
uint32_t cChannelUberOutlet::GetNodeDepth() { return nodeDepth; }
uint8_t cChannelUberOutlet::Flag() { return flag; }

// The folded slots (bodies shared with other classes' fields at the same distance; not hooked).
void *cChannelUberOutlet::SetName(const char *text)
{
    name.mString.assign(text); // 0x1ad827: cRZString = const char *
    return &name;
}
void cChannelUberOutlet::SetReverseComposition(uint8_t value) { reverseComposition = value; }
void cChannelUberOutlet::SetFirstWeights(const float *weights) { firstWeights = weights; }
void cChannelUberOutlet::SetSecondWeights(const float *weights) { secondWeights = weights; }
void *cChannelUberOutlet::Binding() { return binding; }
uint8_t cChannelUberOutlet::ReverseComposition() { return reverseComposition; }
float cChannelUberOutlet::Weight() { return weight; }

// 0xa27c60: the steps from `node` up to `root` (or to the top).
void cChannelUberOutlet::SetNodeDepth(cICompositionTreeNode *node, const cICompositionTreeNode *root)
{
    nodeDepth = 0;
    while (node && node != root) {
        ++nodeDepth;
        node = node->GetParentConst();
    }
}

// 0xa26f40: the channel inserted after the rows of higher layers (the count from slot 24, which a derived outlet
// answers), fed to this outlet (counted), marked a blend channel; mode 2 makes the first row special.
void cChannelUberOutlet::AddChannel(cChannelUber *channel, uint32_t layer, int32_t mode)
{
    cIChannelUberOutlet *const face = this;
    const int32_t index = InsertionIndex(channels, face->ChannelCount(), layer);
    SetChannelOutlet(*channel, face);
    channel->flagC_ = 1;
    channels.insert(channels.begin() + index, NewSample(channel, layer));
    firstChannelSpecial |= mode == 2;
}

// 0xa27050: the same for the additive rows (the count from slot 26); not a blend channel.
void cChannelUberOutlet::AddAdditiveChannel(cChannelUber *channel, uint32_t layer)
{
    cIChannelUberOutlet *const face = this;
    const int32_t index = InsertionIndex(additiveChannels, face->AdditiveChannelCount(), layer);
    SetChannelOutlet(*channel, face);
    channel->flagC_ = 0;
    additiveChannels.insert(additiveChannels.begin() + index, NewSample(channel, layer));
}

// 0xa27980: the row's layer cleared, the channel let go, the special first row reset; the outlet kept alive meanwhile.
void cChannelUberOutlet::RemoveChannel(int32_t index)
{
    const OutletReference keepAlive(this);
    auto &sample = channels[index];
    layerWeights[sample.layer] = 0.0f;
    layerScales[sample.layer] = 0.0f;
    SetChannelOutlet(*sample.channel, nullptr);
    if (firstChannelSpecial && index == 0) {
        firstChannelSpecial = 0;
        firstWeight = 0.0f;
    }
    sample.channel = nullptr;
    channels.erase(channels.begin() + index);
}

// 0xa27a90.
void cChannelUberOutlet::RemoveAdditiveChannel(int32_t index)
{
    const OutletReference keepAlive(this);
    SetChannelOutlet(*additiveChannels[index].channel, nullptr);
    additiveChannels.erase(additiveChannels.begin() + index);
}

// 0xa273d0: each layer's rows sampled (highest layer first), the layer's weight and scale; a layer at full weight
// hides the ones below.
void cChannelUberOutlet::EvaluateLayers(uint32_t time)
{
    weight = 0.0f;
    Sample *sample = channels.data();
    const Sample *const end = sample + channels.size();
    float remaining = 1.0f;
    int32_t activeCount = 0;
    for (int32_t layer = 8; layer >= 0; --layer) {
        float layerWeight = 0.0f;
        float effectiveWeight = 0.0f;
        while (sample != end && sample->layer == uint32_t(layer)) {
            float blend = 0.0f;
            // Receiver: cChannelUber's primary face, which writes the sample's payload.
            const float sampledWeight =
                As<ifaces::cChannelUber>(sample->channel)->EvaluateBlended(time, sample, &blend);
            sample->weight = sampledWeight;
            layerWeight = Add(sampledWeight, layerWeight);
            effectiveWeight = Add(Add(sampledWeight, blend), effectiveWeight);
            ++sample;
        }
        layerWeights[layer] = layerWeight;
        if (effectiveWeight > 0.0f) {
            activeLayers[activeCount++] = layer;
            if (effectiveWeight >= 1.0f) {
                layerScales[layer] = layerWeight > 0.0f ? remaining / layerWeight : 0.0f;
                // MINSS returns its second operand for equal or unordered inputs.
                weight = Add(1.0f < layerWeight ? 1.0f : layerWeight, weight);
                ClearLowerLayers(*this, layer);
                break;
            }
            weight = Add(layerWeight, weight);
            layerScales[layer] = remaining;
            remaining *= 1.0f - effectiveWeight;
        } else {
            layerScales[layer] = 0.0f;
        }
    }
    NormalizeLayers(*this, activeCount);
}

// 0xa27640: the special mode: the first row sampled alone, then each layer starts from the larger of the two weight
// tables' entries.
void cChannelUberOutlet::EvaluateSpecialLayers(uint32_t time)
{
    weight = 0.0f;
    firstWeight = 0.0f;
    Sample *sample = channels.data();
    const Sample *const end = sample + channels.size();
    // Receiver: cChannelUber's primary face. Special mode always has its leading channel.
    sample->weight = As<ifaces::cChannelUber>(sample->channel)->EvaluateUnblended(time, sample);
    ++sample;

    float remaining = 1.0f;
    int32_t activeCount = 0;
    for (int32_t layer = 8; layer >= 0; --layer) {
        float first = firstWeights ? firstWeights[layer] : 0.0f;
        if (firstWeights && secondWeights) {
            const float second = secondWeights[layer];
            if (second > first) first = second;
        }
        float layerWeight = first;
        while (sample != end && sample->layer == uint32_t(layer)) {
            // Receiver: cChannelUber's primary face.
            const float sampledWeight = As<ifaces::cChannelUber>(sample->channel)->EvaluateUnblended(time, sample);
            sample->weight = sampledWeight;
            layerWeight = Add(sampledWeight, layerWeight);
            ++sample;
        }
        layerWeights[layer] = layerWeight;
        if (layerWeight > 0.0f) {
            activeLayers[activeCount++] = layer;
            const float firstContribution = first * remaining;
            if (layerWeight >= 1.0f) {
                weight = Add(weight, 1.0f);
                layerScales[layer] = remaining / layerWeight;
                firstWeight = Add(firstContribution / layerWeight, firstWeight);
                ClearLowerLayers(*this, layer);
                break;
            }
            weight = Add(weight, layerWeight);
            layerScales[layer] = remaining;
            firstWeight = Add(firstContribution, firstWeight);
            remaining *= 1.0f - layerWeight;
        } else {
            layerScales[layer] = 0.0f;
        }
    }
    NormalizeLayers(*this, activeCount);
}

// ---- the referent face ----

// 0xa27910 (ret 8): a null out answers false; kIid the outlet face, counted through its cIGZUnknown; anything else
// cExtension's 0xa3be60.
bool cChannelUberOutlet::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != kIid) return cExtension::QueryInterface(iid, out);
    cIChannelUberOutlet *const face = this;
    *out = face;
    static_cast<cIGZUnknown *>(face)->AddRef();
    return true;
}

uint32_t cChannelUberOutlet::AddRef() { return cExtension::AddRef(); }
uint32_t cChannelUberOutlet::Release() { return cExtension::Release(); }
void cChannelUberOutlet::Read(ifaces::cIGZPersistReader *) {}
void cChannelUberOutlet::Write(ifaces::cIGZPersistWriter *) {}

namespace outlet_detail {

cPersistTypeInfo *TypeInfo(cPersistTypeInfo *out, const char *name, uint32_t classId)
{
    out->mName = new cRZString(name);
    out->mName->AddRef();
    out->mTypeId = classId;
    out->mVersion = 1;
    return out;
}

} // namespace outlet_detail

// 0xa27cf0 (hidden out).
cPersistTypeInfo cChannelUberOutlet::GetTypeInfo()
{
    cPersistTypeInfo info;
    outlet_detail::TypeInfo(&info, "cChannelUberOutlet", kClassId);
    return info;
}

// ---- cIExtension ----

// 0xa27be0: cExtension's (0xa3c0d0), then the owner as a transform node, uncounted (null when it is not one).
// eax-ignored: the image's answer is whatever its last call left (the hook's adapter returns nothing).
cIObjectGraphNode *cChannelUberOutlet::SetOwner(cIObjectGraphNode *owner)
{
    cExtension::SetOwner(owner);
    if (owner && owner->QueryInterface(cITransformNode::kIid, reinterpret_cast<void **>(&target))) {
        target->Release();
    } else {
        target = nullptr;
    }
    return owner;
}

// 0xa27cb0: kIid, else cExtension's (0xa3c130).
bool cChannelUberOutlet::IsKindOf(uint32_t iid) { return iid == kIid || cExtension::IsKindOf(iid); }

// 0xa27250: the outlet's type name (the text at 0xe67db0).
const char *cChannelUberOutlet::GetTypeName() { return "outlet_uber"; }

// ---- the hooks' adapters ----

namespace {
// The outlet a hooked face pointer belongs to: the face sits that many bytes into the object.
cChannelUberOutlet *OutletAt(void *face, ptrdiff_t offset)
{
    return reinterpret_cast<cChannelUberOutlet *>(static_cast<char *>(face) - offset);
}
cChannelUberOutlet *FromReferent(void *face) { return OutletAt(face, cExtension::kReferentOffset); }
cChannelUberOutlet *FromFace(void *face) { return OutletAt(face, cChannelUberOutlet::kFaceOffset); }
cChannelUberOutlet *FromExtension(void *face) { return OutletAt(face, cChannelUberOutlet::kExtensionFaceOffset); }
} // namespace

using A = cChannelUberOutletAdapters;
using Self = cChannelUberOutlet;

void __fastcall A::Destruct(Self *self, void *) { [[msvc::forceinline_calls]] self->cChannelUberOutlet::~cChannelUberOutlet(); }
Self *__fastcall A::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChannelUberOutlet::~cChannelUberOutlet();
    if (flags & 1) ::operator delete(self, Self::kSize);
    return self;
}
bool __fastcall A::QueryInterface(void *referent, void *, uint32_t iid, void **out)
{
    return FromReferent(referent)->Self::QueryInterface(iid, out);
}
cPersistTypeInfo *__fastcall A::GetTypeInfo(void *referent, void *, cPersistTypeInfo *out)
{
    // The image builds the record in the caller's buffer, so the name's AddRef already sees the record's earlier fields
    // there; assigning a returned copy would fill the buffer only after it. The member does the same work through NRVO.
    (void)referent;
    return outlet_detail::TypeInfo(out, "cChannelUberOutlet", Self::kClassId);
}
void __fastcall A::SetOwner(void *extension, void *, cIObjectGraphNode *owner)
{
    FromExtension(extension)->Self::SetOwner(owner);
}
bool __fastcall A::IsKindOf(void *extension, void *, uint32_t iid) { return FromExtension(extension)->Self::IsKindOf(iid); }
const char *__fastcall A::GetTypeName(void *extension, void *) { return FromExtension(extension)->Self::GetTypeName(); }
cIExtension *__fastcall A::GetExtension(void *face, void *) { return FromFace(face)->Self::GetExtension(); }
void __fastcall A::SetTag(void *face, void *, void *tag) { FromFace(face)->Self::SetTag(tag); }
void __fastcall A::SetNodeDepth(void *face, void *, Node *node, const Node *root)
{
    FromFace(face)->Self::SetNodeDepth(node, root);
}
void __fastcall A::SetFlag(void *face, void *, uint8_t flag) { FromFace(face)->Self::SetFlag(flag); }
void __fastcall A::SetBinding(void *face, void *, void *binding) { FromFace(face)->Self::SetBinding(binding); }
void __fastcall A::EvaluateLayers(void *face, void *, uint32_t time) { FromFace(face)->Self::EvaluateLayers(time); }
void __fastcall A::EvaluateSpecialLayers(void *face, void *, uint32_t time)
{
    FromFace(face)->Self::EvaluateSpecialLayers(time);
}
cChannelUber *__fastcall A::GetChannel(void *face, void *, int32_t index) { return FromFace(face)->Self::GetChannel(index); }
void __fastcall A::AddChannel(void *face, void *, cChannelUber *channel, uint32_t layer, int32_t mode)
{
    FromFace(face)->Self::AddChannel(channel, layer, mode);
}
void __fastcall A::RemoveChannel(void *face, void *, int32_t index) { FromFace(face)->Self::RemoveChannel(index); }
void __fastcall A::AddAdditiveChannel(void *face, void *, cChannelUber *channel, uint32_t layer)
{
    FromFace(face)->Self::AddAdditiveChannel(channel, layer);
}
void __fastcall A::RemoveAdditiveChannel(void *face, void *, int32_t index)
{
    FromFace(face)->Self::RemoveAdditiveChannel(index);
}
void *__fastcall A::GetTag(void *face, void *) { return FromFace(face)->Self::GetTag(); }
uint32_t __fastcall A::GetNodeDepth(void *face, void *) { return FromFace(face)->Self::GetNodeDepth(); }
const char *__fastcall A::GetName(void *face, void *) { return FromFace(face)->Self::GetName(); }
int32_t __fastcall A::FindChannel(void *face, void *, const cChannelUber *channel)
{
    return FromFace(face)->Self::FindChannel(channel);
}
int32_t __fastcall A::ChannelCount(void *face, void *) { return FromFace(face)->Self::ChannelCount(); }
int32_t __fastcall A::FindAdditiveChannel(void *face, void *, const cChannelUber *channel)
{
    return FromFace(face)->Self::FindAdditiveChannel(channel);
}
int32_t __fastcall A::AdditiveChannelCount(void *face, void *) { return FromFace(face)->Self::AdditiveChannelCount(); }
float *__fastcall A::GetLayerWeights(void *face, void *) { return FromFace(face)->Self::GetLayerWeights(); }

} // namespace nGZSceneDBAnim
