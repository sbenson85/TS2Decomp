// nGZSceneDBAnim::cChannelUberOutletAttribute: the constructor, destructor, pool and every face's bodies (layout and RVAs:
// src/sg/cChannelUberOutletAttribute.h).
#include "sg/cChannelUberOutletAttribute.h"

#include "game/vtable.h"
#include "gz/GZFill.h"
#include "gz/cConnectionManager.h"
#include "gz/cEventSystemService.h"
#include "gz/cFloatEvents.h"
#include "gz/cGZEventReflector.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cVector4fEvent.h"
#include "ifaces/cChannelUber.h"
#include "rz/RZMemory.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/SGUtilities.h"
#include "sg/cExtension.h"
#include "sg/cNullArrayAttributeEntryIterator.h"

#include <algorithm>
#include <bit>
#include <cstring>

// The constructor's hook target (AN_cChannelUberOutletAttribute_Constructor, cChannelUberOutletAttribute.h).
#pragma comment(linker, "/alternatename:_AN_cChannelUberOutletAttribute_Constructor=??0cChannelUberOutletAttribute@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

using Sample = cChannelUberOutlet::Sample;

constexpr float kMinContribution = 0.00075f;

// SSE addss keeps the first operand's payload when both are NaN.
float AddKeepingFirst(float left, float right)
{
    if (left != left) return std::bit_cast<float>(std::bit_cast<uint32_t>(left) | 0x00400000u);
    return left + right;
}

// out[i] = contribution * attribute[i] + out[i] up to end, one word at a time (the image's unrolled and packed paths
// run only where the two ranges don't overlap). A count above four reads on past the record's attribute words.
void AddWeighted(float *out, const float *end, float contribution, const float *attribute)
{
    for (float *at = out; at < end; ++at, ++attribute) *at = AddKeepingFirst(contribution * *attribute, *at);
}

// The local event Apply hands each target: the image's event vtable for the count, then the components.
struct AttributeEvent {
    const void *vtable;
    float components[4];
};

// cScalarEvent<float> (0xdb07f4), cVectorEvent<cVector<2>> (0xdb2bc8), <3> (0xdb5e70), <4> (0xdb07d4).
inline const void *EventVTable(uint32_t count)
{
    switch (count) {
    case 1: return &ts2_rva_db07f4;
    case 2: return &ts2_rva_db2bc8;
    case 3: return &ts2_rva_db5e70;
    case 4: return &ts2_rva_db07d4;
    default: return nullptr;
    }
}

// The event an owner sends when its attribute list changes; the outlet binds again.
constexpr uint32_t kAttributesChanged = 0xe9dd42cf;

// The event system service (the framework's slot 5: service id, interface id).
constexpr uint32_t kEventServiceId = 0x5b1e896f;
constexpr uint32_t kEventServiceIid = 0x1b1e895a;

// "*" (the image's text at 0xe640b0): a scope name that matches every entry's first name.
constexpr const char kAnyScope[] = "*";

} // namespace

// 0x9ee500 (thiscall on the object): the targets cleared and the receiver forgotten; with an owner, its
// cICompositionTreeNode face becomes the receiver (uncounted: the answer is released at once), and every entry of the
// receiver's attribute range for attributeId whose second name is attributeName (and, unless the scope is "*", whose
// first name is scopeName; both case blind) has its index listed in targets.
void cChannelUberOutletAttribute::Bind()
{
    targets.clear();
    receiver = nullptr;
    nGZSceneGraph::cIExtension *const extension = this;
    if (!extension->GetOwner()) return;

    // (the image's helper 0x2b7d50: the out word cleared, then the owner's QueryInterface)
    void *answer = nullptr;
    extension->GetOwner()->QueryInterface(nGZSceneGraph::cICompositionTreeNode::kIid, &answer);
    receiver = static_cast<nGZSceneGraph::cICompositionTreeNode *>(answer);
    if (answer) static_cast<cIGZUnknown *>(answer)->Release();

    nGZSceneGraph::cICompositionTreeNode *const node = receiver;
    // The tag is read and dropped. ORIGINAL-BUG: an owner without the face leaves the receiver null and this call crashes.
    nGZSceneGraph::GetNodeTag(node);
    const bool anyScope = _stricmp(scopeName.c_str(), kAnyScope) == 0;

    uint32_t index = 0;
    nGZSceneGraph::cArrayAttributeEntryRange range;
    node->MakeIterator51(&range, attributeId);
    for (; !range.mCurrent->IsEqual(range.mEnd); range.mCurrent->Next(), ++index) {
        const char *const name = range.mCurrent->Get().mName;
        if (_stricmp(attributeName.c_str(), name) != 0) continue;
        if (!anyScope) {
            const char *const scope = range.mCurrent->Get().mGroup;
            if (_stricmp(scopeName.c_str(), scope) != 0) continue;
        }
        targets.push_back(index);
    }
    if (range.mEnd) range.mEnd->Release();
    if (range.mBegin) range.mBegin->Release();
    if (range.mCurrent) range.mCurrent->Release();
}

cChannelUberOutletAttribute::cChannelUberOutletAttribute()
{
    attributeId = 0;
    componentCount = 0;
    receiver = nullptr;
    value[0] = 0.0f;
    value[1] = 0.0f;
    value[2] = 0.0f;
    value[3] = 0.0f;
}

cChannelUberOutletAttribute::~cChannelUberOutletAttribute()
{
    targets.clear();
    receiver = nullptr;
}

void *__cdecl cChannelUberOutletAttribute::PoolAllocate(uint32_t)
{
    void *&head = ts2_rva_1064900;
    auto *item = static_cast<uint8_t *>(head);
    if (!item) {
        void *&blocks = ts2_rva_10648fc;
        const uint32_t stride = ts2_rva_10648f4;
        const uint32_t blockBytes = ts2_rva_10648f8;
        auto *const block = static_cast<void **>(RZMemory::Malloc(blockBytes + 8));
        *block = blocks;
        blocks = block;
        item = reinterpret_cast<uint8_t *>(block + 1);
        auto *const last = item + (blockBytes / stride - 1) * stride;
        for (auto *row = item; row < last; row += stride) *reinterpret_cast<uint8_t **>(row) = row + stride;
        *reinterpret_cast<void **>(last) = nullptr;
    }
    head = *reinterpret_cast<void **>(item);
    return item;
}

void __cdecl cChannelUberOutletAttribute::PoolFree(void *block)
{
    if (block) {
        void *&head = ts2_rva_1064900;
        *static_cast<void **>(block) = head;
        head = block;
    }
}

// 0x9ee700: the object's cIGZUnknown reached through the attribute face, as the image's factory does (the block goes
// back to the pool if the constructor throws).
cIGZUnknown *__cdecl cChannelUberOutletAttribute::Create()
{
    cChannelUberOutletAttribute *const object = new cChannelUberOutletAttribute;
    return static_cast<cIGZUnknown *>(static_cast<cIChannelUberOutletAttribute *>(object));
}

uint32_t __cdecl cChannelUberOutletAttribute::ClassId() { return kClassId; }

// ---- the attribute face ----

void cChannelUberOutletAttribute::SetNames(const char *attribute, const char *scope)
{
    scopeName.assign(scope);
    attributeName.assign(attribute);
}

const char *cChannelUberOutletAttribute::GetAttributeName() { return attributeName.c_str(); }
const char *cChannelUberOutletAttribute::GetScopeName() { return scopeName.c_str(); }

// The folded slots (bodies shared with other classes' fields at the same distance; not hooked).
void cChannelUberOutletAttribute::SetAttributeId(uint32_t id) { attributeId = id; }
void cChannelUberOutletAttribute::SetComponentCount(uint32_t count) { componentCount = count; }
uint32_t cChannelUberOutletAttribute::AttributeId() { return attributeId; }
uint32_t cChannelUberOutletAttribute::ComponentCount() { return componentCount; }

// 0x9edf90, slot 3 behind the vtordisp thunk 0x9edf7c: the weighted mean of the records' attribute words over the
// layers, then the additive records' weighted words on top.
bool cChannelUberOutletAttribute::SampleAttribute(uint32_t time, float *out)
{
    weight = 0.0f;
    if (channels.empty()) return false;

    // The outlet face's slot 8 (a derived override can write the layer weights, the records and the count).
    static_cast<cIChannelUberOutlet *>(this)->EvaluateLayers(time);
    if (weight == 0.0f) return false;

    GZFillDwords(out, 0, componentCount);
    const float *const end = out + int32_t(componentCount);
    float accumulated = 0.0f;
    for (const Sample &sample : channels) {
        const float contribution = layerScales[sample.layer] * sample.weight;
        if (contribution > kMinContribution) {
            accumulated = contribution + accumulated;
            AddWeighted(out, end, contribution, sample.attribute);
        }
    }
    if (!(accumulated > 0.0f)) return false;

    const float inverse = 1.0f / accumulated;
    for (float *at = out; at < end; ++at) *at = *at * inverse;

    for (Sample &sample : additiveChannels) {
        // Receiver: the record's cChannelUber primary face, returning the record's weight on the x87 stack.
        const float contribution = As<ifaces::cChannelUber>(sample.channel)->EvaluateUnblended(time, &sample);
        if (contribution > kMinContribution) AddWeighted(out, end, contribution, sample.attribute);
    }
    return true;
}

// ---- the outlet face ----

// 0x9edd00, slot 2 behind the vtordisp thunk 0x9edceb, eax-ignored: callers use no value. Samples the attribute into
// value (the attribute face's slot 3) and sends it, as the event type of its count, to every target the receiver listed.
void cChannelUberOutletAttribute::Apply(uint32_t time)
{
    if (targets.empty() || !componentCount || int32_t(channels.size()) <= 0 || !receiver) return;
    if (!static_cast<cIChannelUberOutletAttribute *>(this)->SampleAttribute(time, value)) return;

    const uint32_t count = componentCount;
    if (count - 1 > 3) return;
    AttributeEvent event{EventVTable(count), {}};
    std::copy_n(value, count, event.components);
    const uint32_t *const end = targets.data() + targets.size();
    for (const uint32_t *target = targets.data(); target != end; ++target) {
        // Receiver: the owner's cICompositionTreeNode (cIAbstractBehavior slot 7: attribute id, target entry, event);
        // reread per target.
        receiver->SetAttribute(attributeId, *target, nGZEvent::AsAttributeValue(&event));
    }
}

// ---- the referent face ----

// 0x9ee8b0: a null out answers false; kIid the attribute face, counted through cIExtension; else the base's.
bool cChannelUberOutletAttribute::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != kIid) return cChannelUberOutlet::QueryInterface(iid, out);
    cIChannelUberOutletAttribute *const face = this;
    *out = face;
    // Counted through the extension face (the first virtual base), not through the face handed out.
    static_cast<nGZSceneGraph::cIExtension *>(this)->AddRef();
    return true;
}

// 0x9eec10 (hidden out).
cPersistTypeInfo cChannelUberOutletAttribute::GetTypeInfo()
{
    cPersistTypeInfo info;
    outlet_detail::TypeInfo(&info, "cChannelUberOutletAttribute", kClassId);
    return info;
}

// ---- cIExtension ----

// 0x9ee7b0: cExtension's handling (0xa3bd10, the behaviour template's body at object + 0x10), then Bind again when the
// owner's attribute list changed.
void cChannelUberOutletAttribute::OnEvent(uint32_t type, uint32_t argument, void *data, cIGZUnknown *extra)
{
    nGZSceneGraph::cExtension *const extension = this;
    nGZSceneGraph::cExtensionAdapters::OnEvent(
        reinterpret_cast<uint8_t *>(extension) + nGZSceneGraph::cExtension::kBehaviorOffset, nullptr, type, argument,
        data, extra);
    if (type == kAttributesChanged) Bind();
}

// Slot 15 is the folded return-zero body (0x2a58eb -> 0x6c6b0): the class does not copy itself.
nGZSceneGraph::cIExtension *cChannelUberOutletAttribute::Clone() { return nullptr; }

// 0x9ee9a0 (this = the extension face, as its vtordisp thunk 0x9ee996 hands it), eax-ignored: no caller uses the
// answer. The old owner's attribute-change subscription is dropped when the event system lists it, the base takes the
// owner, the new owner is subscribed and the receiver bound again.
nGZSceneGraph::cIObjectGraphNode *cChannelUberOutletAttribute::SetOwner(nGZSceneGraph::cIObjectGraphNode *owner)
{
    nGZSceneGraph::cIExtension *const extension = this;
    if (extension->GetOwner()) {
        void *service = nullptr;
        if (cIGZFrameWork *const framework = RZFramework())
            framework->GetSystemService(kEventServiceId, kEventServiceIid, &service);
        if (service) {
            nGZEvent::cIConnectionManager *const manager =
                static_cast<nGZEvent::cIEventSystemService *>(service)->GetConnectionManager();
            if (manager->IsConnected(extension->GetOwner(), kAttributesChanged, extension, kAttributesChanged))
                extension->GetOwner()->Disconnect(kAttributesChanged, extension, kAttributesChanged);
        }
        ReleaseHeldObject(service);
    }
    cChannelUberOutlet::SetOwner(owner);
    if (nGZSceneGraph::cIObjectGraphNode *const now = extension->GetOwner())
        now->Connect(kAttributesChanged, extension, kAttributesChanged);
    Bind();
    return owner;
}

// 0x9eebe0: kIid, else the base's (0xa27cb0).
bool cChannelUberOutletAttribute::IsKindOf(uint32_t iid) { return iid == kIid || cChannelUberOutlet::IsKindOf(iid); }

// 0x9ee4e0: .rdata string at 0xe642f0 ("outlet_uber_Attribute").
const char *cChannelUberOutletAttribute::GetTypeName() { return "outlet_uber_Attribute"; }

// ---- the hooks' adapters ----

namespace {
using Self = cChannelUberOutletAttribute;
Self *FromReferent(void *face)
{
    return reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - nGZSceneGraph::cExtension::kReferentOffset);
}
Self *FromOutlet(void *face)
{
    return reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - Self::kOutletFaceOffset);
}
Self *FromAttribute(void *face)
{
    return reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - Self::kAttributeFaceOffset);
}
Self *FromExtension(void *face)
{
    return reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - Self::kExtensionFaceOffset);
}
} // namespace

using A = cChannelUberOutletAttributeAdapters;

void __fastcall A::Destruct(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->cChannelUberOutletAttribute::~cChannelUberOutletAttribute();
}
// 0x9edc90: the destructor, then flag 1 (without 4) gives the block back to the pool.
Self *__fastcall A::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChannelUberOutletAttribute::~cChannelUberOutletAttribute();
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
    return outlet_detail::TypeInfo(out, "cChannelUberOutletAttribute", Self::kClassId);
}
void __fastcall A::OnEvent(void *extension, void *, uint32_t type, uint32_t argument, void *data, cIGZUnknown *extra)
{
    FromExtension(extension)->Self::OnEvent(type, argument, data, extra);
}
bool __fastcall A::IsKindOf(void *extension, void *, uint32_t iid) { return FromExtension(extension)->Self::IsKindOf(iid); }
const char *__fastcall A::GetTypeName(void *extension, void *) { return FromExtension(extension)->Self::GetTypeName(); }
void __fastcall A::Apply(void *outlet, void *, uint32_t time) { FromOutlet(outlet)->Self::Apply(time); }
void __fastcall A::SetNames(void *face, void *, const char *attributeName, const char *scopeName)
{
    FromAttribute(face)->Self::SetNames(attributeName, scopeName);
}
bool __fastcall A::SampleAttribute(void *face, void *, uint32_t time, float *out)
{
    return FromAttribute(face)->Self::SampleAttribute(time, out);
}
const char *__fastcall A::GetAttributeName(void *face, void *) { return FromAttribute(face)->Self::GetAttributeName(); }
const char *__fastcall A::GetScopeName(void *face, void *) { return FromAttribute(face)->Self::GetScopeName(); }
void __fastcall A::Bind(Self *self, void *) { self->Self::Bind(); }
nGZSceneGraph::cIObjectGraphNode *__fastcall A::SetOwner(void *extension, void *, nGZSceneGraph::cIObjectGraphNode *owner)
{
    return FromExtension(extension)->Self::SetOwner(owner);
}

} // namespace nGZSceneDBAnim
