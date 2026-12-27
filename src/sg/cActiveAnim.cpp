#include "sg/cActiveAnim.h"

#include "game/game.h"
#include "game/vtable.h"
#include "ifaces/cIEventKeyList.h"
#include "ifaces/cIGZCOM.h"
#include "rz/RZAutoRef.h"
#include "rz/StaticGetters.h"
#include "sg/AnimChannels.h"       // cChannelUber
#include "sg/cChannelUberOutlet.h" // cIChannelUberOutlet: a channel's outlet
#include "sg/cChoreoHandler.h"     // cIChoreoHandler: the owner list
#include "sg/cIChoreoQueue.h"      // cIChoreoQueue: an outlet's tag
#include "sg/cIKStrategy.h"        // cIActiveAnimIK: a channel's link

#include <new>

// The constructor's code for the hook on 0xa288f0 (cActiveAnim.h).
#pragma comment(linker, "/alternatename:_AN_cActiveAnim_Constructor=??0cActiveAnim@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

constexpr uint32_t kClassEventKeyList = 0x9b427bf9, kIidEventKeyList = 0xbb427bfe;
constexpr uint32_t kIidUnknown = 1, kIidActiveAnim = 0x5b008a36;

using Ref = cActiveAnim::Ref;
using RefVector = cActiveAnim::RefVector;
using HeldVector = cActiveAnim::HeldVector;

ifaces::cIEventKeyList *EventKeys(cIGZUnknown *list) { return As<ifaces::cIEventKeyList>(list); }

// The channels the vector holds are cChannelUber objects, counted through the cIGZUnknown slots of their own table.
cChannelUber *Uber(cIGZUnknown *channel) { return reinterpret_cast<cChannelUber *>(channel); }

// The object from a virtual base's place in the base layout, `at` (cActiveAnim::kFace or kUnknown): the static distance
// the image's bodies use (C++ has no cast from a virtual base to the class).
cActiveAnim *FromBase(void *base, int32_t at) { return reinterpret_cast<cActiveAnim *>(static_cast<uint8_t *>(base) - at); }
cActiveAnim *FromFace(void *face) { return FromBase(face, cActiveAnim::kFace); }

} // namespace

template <class Store> void cActiveAnim::AddCounted(cIGZUnknown *channel, Store store)
{
    {
        const Ref parameter(channel); // AddRef; the vector's copy AddRefs again; Release here (or as a throw leaves)
        store(Channels(), parameter);
    }
    // ORIGINAL-BUG: a null channel is told its animation unchecked (0xa28b9b, 0xa28c36: SetActiveAnim on a null `this`).
    Uber(channel)->SetActiveAnim(this);
}

// 0xa288f0. The event key list from the framework (its out pointer a local here; the image passes the member's address).
// A throw from the framework releases whatever it stored first.
cActiveAnim::cActiveAnim()
{
    void *list = nullptr;
    try {
        GZCOM()->GetClassObject(kClassEventKeyList, kIidEventKeyList, &list);
    } catch (...) {
        mEventKeys = static_cast<cIGZUnknown *>(list);
        Held().~HeldVector();
        RZAutoRef holder{mEventKeys};
        holder.ReleaseUnguarded();
        Channels().~RefVector();
        throw;
    }
    mEventKeys = static_cast<cIGZUnknown *>(list);
}

// 0xa289f0. The last release of +0x20 finds it null (the clear before it zeroed it) unless the list's Clear set it.
cActiveAnim::~cActiveAnim() noexcept(false)
{
    cActiveAnim::ClearChannels(0);
    mOwnerList = nullptr;
    mOwner = nullptr;
    if (mEventKeys) {
        EventKeys(mEventKeys)->Clear();
        if (mEventKeys) {
            cIGZUnknown *const list = mEventKeys;
            mEventKeys = nullptr;
            list->Release();
        }
    }
    Held().~HeldVector();
    if (mEventKeys) mEventKeys->Release();
    Channels().~RefVector();
}

// 0xa28cd0. The list's count is read once; each element is asked again for every step (the list is re-read too).
int32_t cActiveAnim::FindOwnerIndexFrom(int32_t start)
{
    if (!mOwnerList) return -1;
    const int32_t count = mOwnerList->Count();
    if (start < 0 || start >= count) return -1;
    cIActiveAnim *const face = this;
    for (int32_t i = start; i < count; ++i) {
        cIActiveAnim *const anim = mOwnerList->AtConst(i);
        if (anim == face) continue;
        const int32_t size = int32_t(anim->HeldAnims()->size());
        for (int32_t j = 0; j < size; ++j)
            if (anim->HeldAnims()->data()[j].Get() == face) return i;
    }
    return -1;
}

// 0xa28b00, 0xa28e00, 0xa28e10, 0xa28df0, 0xa28c50, 0xa28c60, 0xa28cc0.
uint32_t cActiveAnim::EventKeysPushBack(cIGZUnknown *key) { return EventKeys(mEventKeys)->PushBack(key); }
void cActiveAnim::EventKeysRemoveAt(uint32_t index) { EventKeys(mEventKeys)->RemoveAt(index); }
void cActiveAnim::EventKeysEraseFrom(uint32_t index) { EventKeys(mEventKeys)->EraseFrom(index); }
void cActiveAnim::EventKeysClear() { EventKeys(mEventKeys)->Clear(); }
cIGZUnknown *cActiveAnim::EventKeyList() { return mEventKeys; }
void *cActiveAnim::EventKeysGetAt(uint32_t index) { return EventKeys(mEventKeys)->GetAt(index); }
int32_t cActiveAnim::EventKeysFind(cIGZUnknown *key, uint32_t start) { return EventKeys(mEventKeys)->Find(key, start); }
uint32_t cActiveAnim::EventKeysCount() { return EventKeys(mEventKeys)->Count(); }

// 0xa28d90. The unknown (iid 1) or the face (0x5b008a36), each through the vbtable, AddRef'd on the unknown; any other
// iid, or no out pointer: false.
bool cActiveAnim::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIidUnknown) *ppv = static_cast<cIGZUnknown *>(this);
    else if (riid == kIidActiveAnim) *ppv = static_cast<cIActiveAnim *>(this);
    else return false;
    AddRef();
    return true;
}

uint32_t cActiveAnim::AddRef() { return ++mRefCount; }

uint32_t cActiveAnim::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

void cActiveAnim::AddTime(int32_t) {}
void cActiveAnim::SetOwner(void *owner) { mOwner = owner; }
void cActiveAnim::SetHold(uint32_t count) { mHold = count; }
void cActiveAnim::SetOwnerList(cIChoreoHandler *list) { mOwnerList = list; }
cIGZUnknown *cActiveAnim::ChannelAt(uint32_t index) { return Channels().data()[index].Get(); }
cIGZUnknown *cActiveAnim::ChannelAtConst(uint32_t index) { return Channels().data()[index].Get(); }

// 0xa28b10.
void cActiveAnim::AddChannel(cIGZUnknown *channel)
{
    AddCounted(channel, [](RefVector &channels, const Ref &ref) { channels.push_back(ref); });
}

// 0xa28bc0 (the image's emplace 0x9e18d0).
void cActiveAnim::InsertChannelFront(cIGZUnknown *channel)
{
    AddCounted(channel, [](RefVector &channels, const Ref &ref) { channels.insert(channels.begin(), ref); });
}

// 0xa28e20. The index is not checked.
void cActiveAnim::RemoveChannelAt(int32_t index)
{
    RefVector &channels = Channels();
    Uber(channels[index].Get())->SetActiveAnim(nullptr);
    channels.erase(channels.begin() + index);
}

// 0xa28ef0. While the animation (through its real face: virtual calls) has channels, the first one is detached: from the
// channel's outlet (+8, counted through its virtual base meanwhile), which drops the channel and, for a released channel
// that left the outlet empty, leaves its queue (the outlet's tag) and its node; then removed through the face's slot 9.
// Last, each held animation's hold is counted down (cleared, with `release`, at the last) and the held vector emptied.
void cActiveAnim::ClearChannels(uint8_t release)
{
    while (ChannelCount() > 0) {
        cIGZUnknown *const channel = Channels()[0].Get();
        if (channel) channel->AddRef();
        cChannelUber *const uber = Uber(channel);
        try {
            // Counted through the slot of its own table, with no matching release here.
            if (uber->ref14_) static_cast<cIGZUnknown *>(uber->ref14_)->AddRef();
            cIChannelUberOutlet *const outlet = static_cast<cIChannelUberOutlet *>(uber->outlet_);
            if (outlet) static_cast<cIGZUnknown *>(outlet)->AddRef();
            try {
                if (outlet) {
                    if (uber->flagC_) {
                        const int32_t at = outlet->FindChannel(uber);
                        if (at != -1) outlet->RemoveChannel(at);
                    } else {
                        const int32_t at = outlet->FindAdditiveChannel(uber);
                        if (at != -1) outlet->RemoveAdditiveChannel(at);
                    }
                    if (uber->mode_ == 2) {
                        outlet->SetFirstWeights(nullptr);
                        outlet->SetSecondWeights(nullptr);
                        if (outlet->GetTag()) static_cast<cIChoreoQueue *>(outlet->GetTag())->EraseRaw(outlet);
                    }
                    if (release && outlet->ChannelCount() == 0 && outlet->AdditiveChannelCount() == 0) {
                        // The tag is asked again for each call.
                        if (outlet->GetTag()) {
                            const int32_t at = static_cast<cIChoreoQueue *>(outlet->GetTag())->IndexOfQueued(outlet);
                            static_cast<cIChoreoQueue *>(outlet->GetTag())->RemoveQueuedAt(at);
                        }
                        if (outlet->GetExtension()->GetOwner()) {
                            nGZSceneGraph::cIObjectGraphNode *const node = outlet->GetExtension()->GetOwner();
                            node->RemoveExtension(outlet->GetExtension());
                        }
                    }
                }
                RemoveChannelAt(0);
            } catch (...) {
                RZAutoRef holder{outlet};
                holder.ReleaseVirtualBase();
                throw;
            }
            if (outlet) static_cast<cIGZUnknown *>(outlet)->Release();
        } catch (...) {
            RZAutoRef holder{channel};
            holder.ReleaseUnguarded();
            throw;
        }
        channel->Release();
    }
    HeldVector &held = Held();
    for (cActiveAnim::HeldRef &ref : held) {
        cIActiveAnim *const anim = ref.Get();
        const uint32_t hold = anim->IsActive();
        anim->SetHold(hold - 1);
        if (hold < 2) anim->ClearChannels(release);
    }
    if (!held.empty()) held.clear();
}

void *cActiveAnim::Owner() { return mOwner; }
cIChoreoHandler *cActiveAnim::OwnerList() { return mOwnerList; }

// 0xa28cb0.
uint32_t cActiveAnim::IsActive() { return mOwner ? 1 : mHold; }

// 0xa28c70. Among the first ChannelCount channels (the real face's count).
int32_t cActiveAnim::FindChannel(cIGZUnknown *channel)
{
    const int32_t count = ChannelCount();
    const RefVector &channels = Channels();
    for (int32_t i = 0; i < count; ++i)
        if (channels.data()[i].Get() == channel) return i;
    return -1;
}

int32_t cActiveAnim::ChannelCount() { return int32_t(Channels().size()); }
uint32_t cActiveAnim::UpdateOrder() { return 0; }
cActiveAnim::HeldVector *cActiveAnim::HeldAnims() { return &Held(); }

// ---- the adapters ----
void __fastcall cActiveAnimAdapters::Destruct(cActiveAnim *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnim::~cActiveAnim();
}

// 0xa28ac0. Destruct, then the flag 1 frees the object (sized delete, 0x48).
cActiveAnim *__fastcall cActiveAnimAdapters::DeletingDestructor(cActiveAnim *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cActiveAnim::~cActiveAnim();
    if (flags & 1) ::operator delete(self, cActiveAnim::kSize);
    return self;
}

int32_t __fastcall cActiveAnimAdapters::FindOwnerIndexFrom(cActiveAnim *self, void *, int32_t start)
{
    [[msvc::forceinline_calls]] return self->cActiveAnim::FindOwnerIndexFrom(start);
}
uint32_t __fastcall cActiveAnimAdapters::EventKeysPushBack(cActiveAnim *self, void *, cIGZUnknown *key)
{
    [[msvc::forceinline_calls]] return self->cActiveAnim::EventKeysPushBack(key);
}
void __fastcall cActiveAnimAdapters::EventKeysRemoveAt(cActiveAnim *self, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] self->cActiveAnim::EventKeysRemoveAt(index);
}
void __fastcall cActiveAnimAdapters::EventKeysEraseFrom(cActiveAnim *self, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] self->cActiveAnim::EventKeysEraseFrom(index);
}
void __fastcall cActiveAnimAdapters::EventKeysClear(cActiveAnim *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnim::EventKeysClear();
}
void *__fastcall cActiveAnimAdapters::EventKeysGetAt(cActiveAnim *self, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->cActiveAnim::EventKeysGetAt(index);
}
int32_t __fastcall cActiveAnimAdapters::EventKeysFind(cActiveAnim *self, void *, cIGZUnknown *key, uint32_t start)
{
    [[msvc::forceinline_calls]] return self->cActiveAnim::EventKeysFind(key, start);
}
uint32_t __fastcall cActiveAnimAdapters::EventKeysCount(cActiveAnim *self, void *)
{
    [[msvc::forceinline_calls]] return self->cActiveAnim::EventKeysCount();
}
void __fastcall cActiveAnimAdapters::AddChannel(void *face, void *, cIGZUnknown *channel)
{
    [[msvc::forceinline_calls]] FromFace(face)->cActiveAnim::AddChannel(channel);
}
void __fastcall cActiveAnimAdapters::InsertChannelFront(void *face, void *, cIGZUnknown *channel)
{
    [[msvc::forceinline_calls]] FromFace(face)->cActiveAnim::InsertChannelFront(channel);
}
void __fastcall cActiveAnimAdapters::RemoveChannelAt(void *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] FromFace(face)->cActiveAnim::RemoveChannelAt(index);
}
void __fastcall cActiveAnimAdapters::ClearChannels(void *face, void *, uint32_t release)
{
    [[msvc::forceinline_calls]] FromFace(face)->cActiveAnim::ClearChannels(uint8_t(release));
}
uint32_t __fastcall cActiveAnimAdapters::IsActive(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cActiveAnim::IsActive();
}
int32_t __fastcall cActiveAnimAdapters::FindChannel(void *face, void *, cIGZUnknown *channel)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cActiveAnim::FindChannel(channel);
}
bool __fastcall cActiveAnimAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromBase(unknown, cActiveAnim::kUnknown)->cActiveAnim::QueryInterface(riid, ppv);
}

// 0xa26700. The animation's interface is borrowed: QueryInterface counted it, and it is released at once.
void cChannelUber::SetActiveAnim(cIActiveAnim *face)
{
    target_ = face;
    if (face && static_cast<cIGZUnknown *>(face)->QueryInterface(cIActiveAnimIK::kIid, &raw1c_)) {
        static_cast<cIGZUnknown *>(static_cast<cIActiveAnimIK *>(raw1c_))->Release();
        return;
    }
    raw1c_ = nullptr;
}

} // namespace nGZSceneDBAnim
