// nGZSceneDBAnim::cAnimResource's life cycle (lane 261120b, row AN-5b; real C++ inheritance since lane 261122q):
// constructor, destructor, factory, QueryInterface, and the face's slots that count what they hold (the targets, the
// event channel, the held object). RVAs are 1.18.0.187.
#include "sg/cAnimResource.h"

#include "gz/cIGZUnknown.h"
#include "ifaces/cIAnimTarget.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cEventChannel.h"
#include "sg/cSGResource.h"

#include <cstdint>

#include <cstring>
#include <new>

// The constructor's hook target (AN_cAnimResource_Constructor, cAnimResource.h).
#pragma comment(linker, "/alternatename:_AN_cAnimResource_Constructor=??0cAnimResource@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

// An object held through its virtual base (vbptr at +4, word 1): that base, where it is counted.
cIGZUnknown *VirtualBaseOf(void *held)
{
    uint8_t *const p = static_cast<uint8_t *>(held);
    const int32_t *table;
    std::memcpy(&table, p + 4, 4);
    return reinterpret_cast<cIGZUnknown *>(p + 4 + table[1]);
}
void AddRefThroughVirtualBase(void *held) { VirtualBaseOf(held)->AddRef(); }
void ReleaseThroughVirtualBase(void *held) { VirtualBaseOf(held)->Release(); }

} // namespace

// 0xa0ee00 (ret 4): cSGResource's part, the fields (the scalars by their initialisers), then the strings empty and the
// target vector (the vbptrs, vtables and vtordisps the compiler's; the image's constructor also stores cIAnimResource's
// own vtables on the way, each overwritten before it returns).
cAnimResource::cAnimResource()
{
    mName.Construct();
    mEventText.Construct();
    new (&mTargets) TargetVector();
}

// 0xa0efd0: the held object cleared and released; +0x34 cleared; the targets removed from the front while there are
// any; the vector freed; the event text and the name destroyed; the +0x38 object released; the held object released
// again if one is back; then cSGResource's destructor (the compiler's).
cAnimResource::~cAnimResource()
{
    if (void *const held = mHeld) {
        mHeld = nullptr;
        ReleaseThroughVirtualBase(held);
    }
    mPreviousLink = nullptr;
    while (!mTargets.empty()) cAnimResource::RemoveTarget(0);
    mTargets.~TargetVector();
    mEventText.Destruct();
    mName.Destruct();
    if (mEventChannel) mEventChannel->Release();
    // The held-reference member's own destructor: it releases without clearing.
    if (mHeld) ReleaseThroughVirtualBase(mHeld);
}

// 0xa0f440 (cdecl): a new object (most derived); its block freed (sized) if the constructor throws; the virtual base
// found through the face's own vbptr, or null when the allocation gives none.
void *cAnimResource::Create()
{
    void *const block = ::operator new(kSize);
    if (!block) return nullptr;
    cAnimResource *object;
    try {
        object = ::new (block) cAnimResource;
    } catch (...) {
        ::operator delete(block, kSize);
        throw;
    }
    cIAnimResource *const face = object;
    return static_cast<nGZSceneGraph::cISGResource *>(face);
}

// 0xa0f810 (primary slot 0, ret 8): false without `out`; the virtual base for cIGZPersistSerializable2, the face for
// cIAnimResourceConst (cIAnimResource's iid is not answered), AddRef'd through the virtual base; other iids go to
// cSGResource's.
bool cAnimResource::QueryInterface(uint32_t iid, void **out)
{
    if (out == nullptr) return false;
    if (iid == kSerializableIid) {
        *out = static_cast<nGZSceneGraph::cISGResource *>(this);
    } else if (iid == kIid) {
        *out = static_cast<cIAnimResource *>(this);
    } else {
        return cSGResource::QueryInterface(iid, out);
    }
    static_cast<nGZSceneGraph::cISGResource *>(this)->AddRef();
    return true;
}

// 0xa0fb40 (face slot 19, ret 4): the target at `index` (face slot 21) is told it has no owner (its slot 7, 0), then
// erased from the vector (`index` not checked): the later ones move down by counted assignment and the last slot is
// released.
void cAnimResource::RemoveTarget(uint32_t index)
{
    ifaces::cIAnimTarget *const target = GetTargetConst(index);
    target->SetOwner(nullptr);
    mTargets.erase(mTargets.begin() + index);
}

// 0xa10200 (face slot 15, ret 4, behind the thunk 0xa101ee): the event channel replaced. The old one is told it has no
// owner first; a different one is counted, stored and the old one released (nothing for the same); the channel then
// held is told its owner is this resource's face (a tail call in the image).
void cAnimResource::SetEventObject(void *object)
{
    if (mEventChannel) mEventChannel->SetOwner(nullptr);
    cIEventChannel *const channel = static_cast<cIEventChannel *>(object);
    if (channel != mEventChannel) {
        if (channel) channel->AddRef();
        cIEventChannel *const old = mEventChannel;
        mEventChannel = channel;
        if (old) old->Release();
    }
    if (mEventChannel) mEventChannel->SetOwner(static_cast<cIAnimResource *>(this));
}

// 0xa0f1a0 (face slot 18, ret 4, behind the thunk 0xa0f193): the target appended (counted: a temporary reference, its
// copy pushed, the temporary released), then told its owner is this resource's face (its slot 7). A null target is not
// tested: the owner call goes through it.
void cAnimResource::AddTarget(void *target)
{
    {
        const TargetRef ref(static_cast<cIGZUnknown *>(target));
        mTargets.push_back(ref);
    }
    static_cast<ifaces::cIAnimTarget *>(target)->SetOwner(static_cast<cIAnimResource *>(this));
}

// 0xa10350 (face slot 29, ret 4, behind the thunk 0xa1033a): a different object counted through its virtual base,
// stored, and the old one released the same way (nothing for the same).
void cAnimResource::SetHeld(void *object)
{
    if (object == mHeld) return;
    if (object) AddRefThroughVirtualBase(object);
    void *const old = mHeld;
    mHeld = object;
    if (old) ReleaseThroughVirtualBase(old);
}

// ---- the adapters (life cycle) ----

void __fastcall cAnimResourceAdapters::Destruct(cAnimResource *self, void *)
{
    [[msvc::forceinline_calls]] self->cAnimResource::~cAnimResource();
}
cAnimResource *__fastcall cAnimResourceAdapters::DeletingDestructor(cAnimResource *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cAnimResource::~cAnimResource();
    if (flags & 1) ::operator delete(self, cAnimResource::kSize);
    return self;
}
bool __fastcall cAnimResourceAdapters::QueryInterface(cAnimResource *self, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cAnimResource::QueryInterface(iid, out);
}
void __fastcall cAnimResourceAdapters::RemoveTarget(void *face, void *, uint32_t index)
{
    __assume(face != nullptr);
    // The face is a virtual base (no static_cast down from it): its static distance.
    cAnimResource *const self =
        reinterpret_cast<cAnimResource *>(static_cast<uint8_t *>(face) - cAnimResource::kFaceOffset);
    [[msvc::forceinline_calls]] self->cAnimResource::RemoveTarget(index);
}

} // namespace nGZSceneDBAnim
