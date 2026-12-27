#include "sg/cCustomChoreoQueue.h"

#include "sg/cEventKey.h"     // cIEventKey
#include "sg/cEventKeyList.h" // cIEventKeyList

#include <cstdint>

// The compiler's constructor is the hook target for 0x2bb520 (it takes the most-derived flag, as the image's does).
#pragma comment(linker, "/alternatename:_TS_cCustomChoreoQueue_Constructor=??0cCustomChoreoQueue@nTSSG@@QAE@XZ")

namespace nTSSG {

using nGZSceneDBAnim::cChoreoQueue;
using nGZSceneDBAnim::cIEventKey;
using nGZSceneDBAnim::cIEventKeyList;
using nGZSceneGraph::cIExtension;

// 0x2bbaa0.
cIGZUnknown *__cdecl cCustomChoreoQueue::Create()
{
    cCustomChoreoQueue *const queue = new cCustomChoreoQueue;
    cIExtension *const extension = static_cast<cICustomChoreoQueue *>(queue);
    return extension;
}

// 0x2bbb20.
uint32_t __cdecl cCustomChoreoQueue::ClassId() { return kClassId; }

// 0x2bb520.
cCustomChoreoQueue::cCustomChoreoQueue() = default;

// 0x2bb640.
cCustomChoreoQueue::~cCustomChoreoQueue() { mKeys.clear(); }

// 0x2bbd00. The new reference is counted through the cIExtension face (dispatched), as the image's.
bool cCustomChoreoQueue::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != cICustomChoreoQueue::kIid) return cChoreoQueue::QueryInterface(iid, out);
    cICustomChoreoQueue *const face = this;
    *out = face;
    static_cast<cIExtension *>(face)->AddRef();
    return true;
}

// 0x2bb920: a counted copy of the key at the back (the key counted by a temporary first, then by the list's copy).
void cCustomChoreoQueue::PushKey(cIEventKey *key) { mKeys.push_back(KeyRef(key)); }

// 0x2bb9b0: each key in the list's order; the list's slots hand out its cIGZUnknown, which is the key's face (the
// list holds cEventKey faces). The count is read once and compared signed.
void cCustomChoreoQueue::PushKeys(cIEventKeyList *list)
{
    const int32_t count = static_cast<int32_t>(list->Count());
    for (int32_t i = 0; i < count; ++i)
        mKeys.push_back(KeyRef(static_cast<cIEventKey *>(list->GetAt(static_cast<uint32_t>(i)))));
}

// 0x2bb820: the count asked through the face (dispatched); the front's reference handed out counted, then the front
// erased (the rest shifted down by counted assignment, the last released).
bool cCustomChoreoQueue::PopKey(cIEventKey **out)
{
    if (KeyCount() == 0) {
        *out = nullptr;
        return false;
    }
    cIEventKey *const front = mKeys.front().Get();
    *out = front;
    front->AddRef(); // unchecked, as the image's: a null key at the front is never popped (PushKey's callers pass keys)
    mKeys.erase(mKeys.begin());
    return true;
}

// 0x2bbd90.
void cCustomChoreoQueue::ClearKeys() { mKeys.clear(); }

// 0x2bbcb0 (folded with cChoreoHandlerLoco's body; ours in our table only).
int32_t cCustomChoreoQueue::KeyCount() { return static_cast<int32_t>(mKeys.size()); }

// ---- the adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cCustomChoreoQueue *FromReferent(void *referent)
{
    return reinterpret_cast<cCustomChoreoQueue *>(Bytes(referent) - cCustomChoreoQueue::kReferent);
}
cCustomChoreoQueue *FromFace(void *face)
{
    return reinterpret_cast<cCustomChoreoQueue *>(Bytes(face) - cCustomChoreoQueue::kCustomFace);
}
} // namespace

using A = cCustomChoreoQueueAdapters;

// 0x2bb640.
void __fastcall A::Destruct(cCustomChoreoQueue *self, void *)
{
    [[msvc::forceinline_calls]] self->cCustomChoreoQueue::~cCustomChoreoQueue();
}
// 0x2bb6d0.
cCustomChoreoQueue *__fastcall A::DeletingDestructor(cCustomChoreoQueue *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cCustomChoreoQueue::~cCustomChoreoQueue();
    if (flags & 1) ::operator delete(self, cCustomChoreoQueue::kSize);
    return self;
}
bool __fastcall A::QueryInterface(void *referent, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return FromReferent(referent)->cCustomChoreoQueue::QueryInterface(iid, out);
}
void __fastcall A::PushKey(void *face, void *, cIEventKey *key)
{
    [[msvc::forceinline_calls]] FromFace(face)->cCustomChoreoQueue::PushKey(key);
}
void __fastcall A::PushKeys(void *face, void *, cIEventKeyList *list)
{
    [[msvc::forceinline_calls]] FromFace(face)->cCustomChoreoQueue::PushKeys(list);
}
bool __fastcall A::PopKey(void *face, void *, cIEventKey **out)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cCustomChoreoQueue::PopKey(out);
}
void __fastcall A::ClearKeys(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cCustomChoreoQueue::ClearKeys();
}

} // namespace nTSSG
