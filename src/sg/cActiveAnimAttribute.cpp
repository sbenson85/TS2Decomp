#include "sg/cActiveAnimAttribute.h"
#include "sg/cActiveAnimCamera.h"

#include "game/game.h"
#include "gz/cIGZUnknown.h"
#include "game/vtable.h"
#include "gz/cGZEventReflector.h"
#include "gz/cIGZCOM.h"
#include "rz/RZAutoRef.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/AnimChannels.h"
#include "sg/cChannelData.h"
#include "sg/cChannelFunction.h"
#include "sg/cChannelType.h"
#include "sg/cChannelUberOutletAttribute.h"
#include "sg/cFindAttributeNodesTraversal.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cNullArrayAttributeEntryIterator.h"
#include "sg/cSharedChannelFunctionHair.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cSharedChannel.h"

#include <cstring>
#include <string.h>
#include "ifaces/cIActiveAnim.h"
#include "ifaces/cIAnimResourceConst.h"
#include "ifaces/cIChannelUberOutletAttribute.h"
#include "ifaces/cIGZPersistSerializable2.h"
#include "ifaces/cIAnimTarget.h"
#include "ifaces/cIChoreoQueue.h"
#include "ifaces/cIChoreoRequest.h"

// The constructor's code for the hook on 0x9febe0 (cActiveAnimAttribute.h).
#pragma comment(linker, "/alternatename:_AN_cActiveAnimAttribute_Constructor=??0cActiveAnimAttribute@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
uint32_t LoadWord(const void *at)
{
    uint32_t value;
    std::memcpy(&value, at, 4);
    return value;
}
void StorePtr(void *at, void *value) { std::memcpy(at, &value, sizeof(value)); }
void *LoadPtr(const void *at)
{
    void *value;
    std::memcpy(&value, at, sizeof(value));
    return value;
}
// The string "*" at 0xe64e94 in the image (Camera's at 0xe64a80): a category it accepts everything for.
const char kAny[] = "*";

constexpr uint32_t kOutletIid = 0x6ce2f848, kOutletClass = 0x6ce2f84c;
constexpr uint32_t kChannelClass = 0x8ce2e07b, kChannelIid = 0x6ce2e072;
constexpr uint32_t kTraversalClass = 0x9d054f52, kTraversalIid = 0xfd054f4b;

// A counted store of `value` into the field at `at` (the old value released): the AssignRef of RZRefField.
void AssignCounted(void *at, void *value)
{
    void *const old = LoadPtr(at);
    if (value == old) return;
    if (value) static_cast<cIGZUnknown *>(value)->AddRef();
    StorePtr(at, value);
    if (old) static_cast<cIGZUnknown *>(old)->Release();
}

// A range's three counted iterator pointers, released (nGZEvent::ReleaseIteratorRange: end, begin, current) on leaving the
// scope, however it is left.
struct RangeRelease {
    nGZSceneGraph::cArrayAttributeEntryRange &range;
    ~RangeRelease()
    {
        cIGZUnknown *const words[3] = {range.mCurrent, range.mBegin, range.mEnd};
        nGZEvent::ReleaseIteratorRange(words);
    }
};

// The traversal vector (+0x34): begin, end, capacity as the words.
struct VectorWords {
    void **begin, **end, **cap;
};

} // namespace

// Slot 9, 0x9ff870. Frame states (FuncInfo 0xfbde38): 0 while the range record holds the iterator's three counted
// pointers, whose release (ReleaseIteratorRange) is the unwind; the other six states have no action.
template <class C>
void cActiveAnimOutletBodies<C>::FindOutlet(void *owner, void *nodes, const char *category, const char *name, uint32_t key,
                                            void *base, void **out)
{
    constexpr bool Camera = kCamera;
    const int anyCategory = _stricmp(category, kAny);
    auto *const finder = static_cast<nGZSceneGraph::cIFindAttributeNodesTraversal *>(nodes);
    auto *const type = static_cast<cIChannelType *>(base);
    const uint32_t count = finder->Count();
    for (uint32_t i = 0; i < count; ++i) {
        nGZSceneGraph::cICompositionTreeNode *const node = finder->At(i);
        nGZSceneGraph::cArrayAttributeEntryRange range{};
        node->MakeIterator51(&range, key); // the node's attribute names under `key`
        // The range holds three counted iterators, released when it goes out of scope: at the end of the node's turn, at
        // the return, and when a call below throws (the frame's state 0).
        const RangeRelease rangeRelease{range};
        bool found = false;
        {
            nGZSceneGraph::cIArrayAttributeEntryIterator *const it = range.mCurrent;
            for (; !it->IsEqual(range.mEnd); it->Next()) {
                if (_stricmp(name, it->Get().mName) == 0 &&
                    (anyCategory == 0 || _stricmp(category, it->Get().mGroup) == 0)) {
                    found = true;
                    break;
                }
            }
        }
        if (!found) continue;

        // The node has the attribute: an extension of it that already is this outlet, else a new one.
        for (nGZSceneGraph::cIExtension *ext = node->GetFirstExtension(); ext; ext = ext->GetNext()) {
            if (ext->QueryInterface(kOutletIid, out)) {
                auto *const outlet = static_cast<cIChannelUberOutletAttribute *>(*out);
                if (_stricmp(name, outlet->GetAttributeName()) == 0 &&
                    _stricmp(category, outlet->GetScopeName()) == 0) {
                    const uint32_t components = outlet->ComponentCount(); // asked before the type's count
                    if (components == uint32_t(type->KeyChannelCount())) return;
                }
                RZAutoRef held{*out};
                held.ReleaseVirtualBase();
                *out = nullptr;
            }
        }
        {
            cIGZCOM *const com = GZCOM();
            com->GetClassObject(kOutletClass, kOutletIid, out);
            auto *const outlet = static_cast<cIChannelUberOutletAttribute *>(*out);
            outlet->SetComponentCount(uint32_t(type->KeyChannelCount()));
            const char *nameCategory = category;
            if constexpr (Camera) {
                // The Camera names it by the matched entry's own first name (the entry asked again), not `category`.
                nameCategory = range.mCurrent->Get().mGroup;
            }
            outlet->SetNames(name, nameCategory);
            outlet->SetAttributeId(key);
            static_cast<cIChoreoQueue *>(owner)->AddQueued(outlet); // the tree object takes the outlet
            node->AddExtension(static_cast<cIChannelUberOutlet *>(outlet)->GetExtension());
        }
        return;
    }
    *out = nullptr;
}

// Slot 10, 0x9ff590. Frame states (FuncInfo 0xfbde94): 0 the channel's release, 2 the two virtual-base locals' releases
// before it, 3 only the first of those, 4 and 5 (and 1, never set) nothing beyond the channel's / nothing.
template <class C>
void cActiveAnimOutletBodies<C>::MakeChannel(C *self, void *owner, void *node, void *target, void *outlet, uint8_t flag)
{
    constexpr bool Camera = kCamera;
    void *channel = nullptr;
    void *local14 = nullptr, *local18 = nullptr;
    int state = 0;
    try {
        cIGZCOM *com = GZCOM();
        com->GetClassObject(kChannelClass, kChannelIid, &channel);
        const uint32_t count = As<ifaces::cIChannelUberOutletAttribute>(outlet)->ComponentCount(); // receiver: `outlet` (its component count)
        static_cast<cChannelAttributeData *>(channel)->MakeData(int32_t(count));
        // The animation's channel list: its face's slot 7 (through the vbtable, word 2)
        self->AddChannel(static_cast<cIGZUnknown *>(channel));
        AssignCounted(Bytes(channel) + 0x20, target);

        uint32_t mode = 4;
        local14 = nullptr;
        local18 = nullptr;
        state = 2;
        // receiver: `target` (QueryInterface)
        if (As<ifaces::cIGZPersistSerializable2>(target)->QueryInterface(uint32_t(0xac1eb603), &local18)) {
            mode = 9;
            void *const query = local18;
            com = GZCOM();
            if (local14) {
                void *const old = local14;
                local14 = nullptr;
                RZAutoRef held{old};
                held.ReleaseVirtualBase();
            }
            const uint32_t id = static_cast<cISharedChannelFunction *>(query)->FunctionId(); // the link's class
            com->GetClassObject(id, 0x4c1e66e9, &local14);
            auto *const function = static_cast<cIChannelFunction *>(local14);
            if (!function->Init(owner, query)) {
                function->Detach();
                if (local14) {
                    void *const old = local14;
                    local14 = nullptr;
                    RZAutoRef held{old};
                    held.ReleaseVirtualBase();
                }
            }
        }
        // `target` is the animation target's channel (cISharedChannel); its flag says it has data.
        cISharedChannel *const source = As<cISharedChannel>(target);
        if (source->GetFlag()) {
            void *data = self->mData[1];
            if (count <= 1) data = self->mData[0];
            else if (count == 4) data = self->mData[3];
            else if (count == 3) data = self->mData[2];
            int32_t ids[4] = {0, 0, 0, 0}; // the strategy's key-index hint, none found yet
            // Apply at time 0 (the image pushes the word 0) fills the data.
            source->Apply(0.0f, ids, data);
            const void *const words = static_cast<cIChannelData *>(data)->GetValues();
            std::memcpy(Bytes(channel) + 0xcc, words, size_t(LoadWord(Bytes(channel) + 0xc4)) * 4);
            mode = 5;
        }
        std::memcpy(Bytes(channel) + 0x10, &mode, 4);
        static_cast<cChannelUber *>(channel)->SetFunction(static_cast<cIChannelFunction *>(local14));
        if constexpr (!Camera) if (flag) {
            if (source->GetNameCrc() == 0x4485a8db) {
                *(Bytes(channel) + 0x8c) = 1;
                const uint32_t one = 1;
                std::memcpy(Bytes(channel) + 0x90, &one, 4);
            }
        }
        auto *const request = static_cast<cIChoreoRequest *>(node);
        // ReplacesBase as the image tests it: its low byte (al) only.
        const bool replaces = static_cast<uint8_t>(source->ReplacesBase()) != 0;
        // The outlet's face is taken after that call, which can change the outlet's row.
        auto *const part = static_cast<cIChannelUberOutlet *>(static_cast<cIChannelUberOutletAttribute *>(outlet));
        if (replaces) {
            part->AddChannel(static_cast<cChannelUber *>(channel), request->Rank(), int32_t(mode));
        } else {
            part->AddAdditiveChannel(static_cast<cChannelUber *>(channel), request->Rank());
        }
        state = 3;
        RZAutoRef{local18}.ReleaseVirtualBase();
        state = 4;
        RZAutoRef{local14}.ReleaseVirtualBase();
        state = 5;
        RZAutoRef{channel}.ReleaseUnguarded();
    } catch (...) {
        if (state == 2) RZAutoRef{local18}.ReleaseVirtualBase();
        if (state == 2 || state == 3) RZAutoRef{local14}.ReleaseVirtualBase();
        if (state <= 4) RZAutoRef{channel}.ReleaseUnguarded();
        throw;
    }
}

// The cIActiveAnim face's slot 10, 0x9ff130. Frame states (FuncInfo 0xfbe28c): see the unwind switch below.
template <class C> void cActiveAnimOutletBodies<C>::Update(C *self)
{
    constexpr bool Camera = kCamera;
    void *const node = self->Owner(); // the animation's choreography request
    auto *const request = static_cast<cIChoreoRequest *>(node);
    void *const ext = request->Animation();
    if (!ext) return;
    if (As<ifaces::cIAnimResourceConst>(ext)->TargetCount() == 0) return; // receiver: the extension (its child count)
    void *const objA = request->Node(); // the choreography queue
    auto *const queue = static_cast<cIChoreoQueue *>(objA);
    if (queue) queue->AddRef();
    void *local18 = nullptr, *local10 = nullptr, *out = nullptr;
    cRZString text;
    bool textAlive = false;
    int state = 0;
    try {
        local18 = nullptr;
        state = 1;
        // The queue's owner node, as a transform node (the queue's cIExtension face).
        queue->GetOwner()->QueryInterface(uint32_t(0xe51c10f5), &local18);
        uint8_t flag = 0;
        if constexpr (!Camera) flag = request->IsMirrored();
        const int32_t children = static_cast<int32_t>(As<ifaces::cIAnimResourceConst>(ext)->TargetCount()); // receiver: the extension
        // The traversals' words: the image pushes in place (the element stored, then counted) or through the vector's grow.
        VectorWords &vec = *reinterpret_cast<VectorWords *>(&self->mTraversals);
        for (int32_t i = 0; i < children; ++i) {
            // The extension's i-th animation target (cIAnimTarget).
            ifaces::cIAnimTarget *const child =
                reinterpret_cast<ifaces::cIAnimTarget *>(As<ifaces::cIAnimResourceConst>(ext)->GetTarget(i));
            // The Attribute skips the targets whose IsValidKind is set, the Camera takes only kind 0xa.
            if constexpr (Camera) {
                if (child->Kind() != 0xa) continue;
            } else {
                if (child->IsValidKind()) continue;
            }
            const char *const cn = child->NameText(); // the target's category
            const int32_t grandchildren = static_cast<int32_t>(child->ChannelsCount());
            for (int32_t j = 0; j < grandchildren; ++j) {
                // The target's j-th channel (cISharedChannel).
                void *const gc = child->ChannelsAt(static_cast<uint32_t>(j));
                cISharedChannel *const channel = As<cISharedChannel>(gc);
                if constexpr (Camera) {
                    text.Construct(channel->GetName());
                    textAlive = true;
                    state = 2;
                } else {
                    text.Construct();
                    textAlive = true;
                    state = 2;
                    if (flag) channel->CopySwappedNameTo(&text); // the side-swapped name into the string
                    else text.mString.assign(channel->GetName());
                }
                local10 = nullptr;
                state = 3;
                const uint32_t key = channel->ChannelTypeId(); // the channel's key
                for (void **p = vec.begin; p != vec.end; ++p) {
                    if (static_cast<nGZSceneGraph::cIFindAttributeNodesTraversal *>(*p)->GetAttributeId() == key) {
                        AssignCounted(&local10, *p);
                        break;
                    }
                }
                bool skip = false;
                if (!local10) {
                    cIGZCOM *const com = GZCOM();
                    com->GetClassObject(kTraversalClass, kTraversalIid, &local10);
                    auto *const t = static_cast<nGZSceneGraph::cIFindAttributeNodesTraversal *>(local10);
                    t->SetFilter(queue->SkipFlag());
                    t->SetAttributeId(key);
                    t->Traverse(static_cast<nGZSceneGraph::cICompositionTreeNode *>(local18));
                    if (vec.end != vec.cap) {
                        *vec.end = local10;
                        t->AddRef(); // counted into the vector
                        ++vec.end;
                    } else {
                        self->mTraversals.push_back(reinterpret_cast<const cActiveAnim::Ref &>(local10));
                    }
                    if (t->Count() == 0) {
                        state = 4;
                        skip = true;
                    }
                }
                if (!skip) {
                    void *const t = local10;
                    out = nullptr;
                    state = 5;
                    self->FindOutlet(objA, t, cn, text.ToChar(), key, channel->GetTarget(), &out);
                    if (out) {
                        // MakeChannel (primary slot 10)
                        if constexpr (Camera) self->MakeChannel(objA, node, gc, out);
                        else self->MakeChannel(objA, node, gc, out, flag);
                    }
                    state = 6;
                    {
                        RZAutoRef held{out};
                        held.ReleaseVirtualBase();
                    }
                    state = 7;
                }
                if (local10) static_cast<cIGZUnknown *>(local10)->Release(); // the traversal (the plain release)
                text.Destruct();
                textAlive = false;
                state = 1;
            }
        }
        self->mTraversals.clear();
        state = 8;
        if (local18) static_cast<cIGZUnknown *>(local18)->Release(); // the transform node
        state = 9;
    } catch (...) {
        // The frame's unwind map: 5 the out reference, 3 (and 5, 6 below it) the traversal, 2 (to 7) the string, 1 (to
        // 7) the interface list, 0 (to 8) the object.
        if (state == 5) RZAutoRef{out}.ReleaseVirtualBase();
        if (state == 3 || state == 5 || state == 6) RZAutoRef{local10}.ReleaseUnguarded();
        if (state >= 2 && state <= 7 && textAlive) text.Destruct();
        if (state >= 1 && state <= 7) RZAutoRef{local18}.ReleaseUnguarded();
        if (state <= 8) RZAutoRef{objA}.ReleaseVirtualBase();
        throw;
    }
    RZAutoRef{objA}.ReleaseVirtualBase();
}

// The cIGZUnknown's slot 0 (0x9ff540, 0x9f74a0): the class's own interface (through the vbtable, word 3) counted
// through the object's cIGZUnknown (word 1); any other id asked of cActiveAnim's (with `this` its unknown's static
// place, object + 0x38, as the image passes it). The image's test of the object pointer (this - 0x54 is never null)
// is the compiler's to leave out.
template <class C> bool cActiveAnimOutletBodies<C>::QueryInterface(C *self, uint32_t iid, void **ppv)
{
    if (!ppv) return false;
    if (iid != C::kIid) return self->cActiveAnim::QueryInterface(iid, ppv);
    *ppv = static_cast<typename C::Interface *>(self);
    self->AddRef();
    return true;
}

template struct cActiveAnimOutletBodies<cActiveAnimAttribute>;
template struct cActiveAnimOutletBodies<cActiveAnimCamera>;

// ---- cActiveAnimAttribute ----

using AttributeBodies = cActiveAnimOutletBodies<cActiveAnimAttribute>;

// 0x9ff0b0. The cIGZUnknown is reached through the cIActiveAnimAttribute, as the image's factory does.
void *cActiveAnimAttribute::Create()
{
    cActiveAnimAttribute *const object = new cActiveAnimAttribute;
    return static_cast<cIGZUnknown *>(static_cast<cIActiveAnimAttribute *>(object));
}

// 0x9febe0. The members are zero in their initialisers; the vector and the base are destroyed by the compiler's unwind.
cActiveAnimAttribute::cActiveAnimAttribute() { cActiveAnimDataFaces::Make(mData); }

// 0x9fef20.
cActiveAnimAttribute::~cActiveAnimAttribute() noexcept(false)
{
    mTraversals.clear();
    cActiveAnimDataFaces::Release(mData);
}

void cActiveAnimAttribute::FindOutlet(void *owner, void *nodes, const char *category, const char *name, uint32_t key,
                                      void *base, void **out)
{
    AttributeBodies::FindOutlet(owner, nodes, category, name, key, base, out);
}

void cActiveAnimAttribute::MakeChannel(void *owner, void *node, void *target, void *outlet, uint8_t flag)
{
    AttributeBodies::MakeChannel(this, owner, node, target, outlet, flag);
}

bool cActiveAnimAttribute::QueryInterface(uint32_t riid, void **ppv) { return AttributeBodies::QueryInterface(this, riid, ppv); }

uint32_t cActiveAnimAttribute::Advance(int32_t now) { return UpdateOwnerRequest(Owner(), now); }

void cActiveAnimAttribute::Update() { AttributeBodies::Update(this); }

// ---- the adapters ----

namespace {
// The static distances from a virtual base's place to the object (C++ has no cast from a virtual base to the class).
cActiveAnimAttribute *FromFace(void *face)
{
    return reinterpret_cast<cActiveAnimAttribute *>(Bytes(face) - cActiveAnimAttribute::kFace);
}
cActiveAnimAttribute *FromUnknown(void *unknown)
{
    return reinterpret_cast<cActiveAnimAttribute *>(Bytes(unknown) - cActiveAnimAttribute::kUnknown);
}
} // namespace

void __fastcall cActiveAnimAttributeAdapters::Destruct(cActiveAnimAttribute *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimAttribute::~cActiveAnimAttribute();
}
// 0x9ff090. Destruct, then the flag 1 frees the object (sized delete, 0x68).
cActiveAnimAttribute *__fastcall cActiveAnimAttributeAdapters::DeletingDestructor(cActiveAnimAttribute *self, void *,
                                                                                  uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cActiveAnimAttribute::~cActiveAnimAttribute();
    if (flags & 1) ::operator delete(self, cActiveAnimAttribute::kSize);
    return self;
}
void __fastcall cActiveAnimAttributeAdapters::FindOutlet(cActiveAnimAttribute *self, void *, void *owner, void *nodes,
                                                         const char *category, const char *name, uint32_t key, void *base,
                                                         void **out)
{
    [[msvc::forceinline_calls]] self->cActiveAnimAttribute::FindOutlet(owner, nodes, category, name, key, base, out);
}
void __fastcall cActiveAnimAttributeAdapters::MakeChannel(cActiveAnimAttribute *self, void *, void *owner, void *node,
                                                          void *target, void *outlet, uint8_t flag)
{
    [[msvc::forceinline_calls]] self->cActiveAnimAttribute::MakeChannel(owner, node, target, outlet, flag);
}
uint32_t __fastcall cActiveAnimAttributeAdapters::Advance(void *face, void *, int32_t now)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cActiveAnimAttribute::Advance(now);
}
void __fastcall cActiveAnimAttributeAdapters::Update(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cActiveAnimAttribute::Update();
}
bool __fastcall cActiveAnimAttributeAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cActiveAnimAttribute::QueryInterface(riid, ppv);
}

} // namespace nGZSceneDBAnim
