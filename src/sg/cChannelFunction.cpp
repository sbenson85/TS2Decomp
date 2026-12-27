// nGZSceneDBAnim::cChannelFunction: the constructor, destructor and the interface's bodies (layout and RVAs:
// src/sg/cChannelFunction.h).
#include "sg/cChannelFunction.h"

#include "game/game.h"
#include "game/vtable.h"
#include "sg/AnimChannels.h"

#include <new>
#include "ifaces/cIChoreoQueue.h"

// The constructor's hook target (cChannelFunction.h).
#pragma comment(linker, "/alternatename:_AN_cChannelFunction_Constructor=??0cChannelFunction@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {
constexpr uint32_t kIidUnknown = 1; // cIGZUnknown's
} // namespace

// ---- cChannelFunction ----

// 0x9d8cf0 (the compiler writes the vbptrs, the interfaces' tables and then the class's, then the members).
cChannelFunction::cChannelFunction() = default;

// 0x9d8d90: our Detach, called directly (the image's passes the face's static place, as a qualified call does).
cChannelFunction::~cChannelFunction() noexcept(false)
{
    cChannelFunction::Detach();
}

// 0x9d8e80. The image also answers null for an object at 0 (the cIGZUnknown at 0x20); a C++ `this` is never null, so
// ours has no such branch (no caller can reach it).
bool cChannelFunction::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIidUnknown) *ppv = static_cast<cIGZUnknown *>(this);
    else if (riid == cIChannelFunction::kIid) *ppv = static_cast<cIChannelFunction *>(this);
    else return false;
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// The image's AddRef and Release bodies are shared with other classes' (0x9d8e10, 0x9d8ee0): the count up; the count
// down, the object deleting itself (primary slot 0, flag 1) at 0.
uint32_t cChannelFunction::AddRef()
{
    return ++mRefCount;
}
uint32_t cChannelFunction::Release()
{
    const uint32_t left = --mRefCount;
    if (left) return left;
    delete this;
    return 0;
}

// 0x9d8e30. Keeps both arguments, then registers the function face with the owner (owner slot 21). The image answers a
// null face for an object at 0; ours cannot meet one.
bool cChannelFunction::Init(void *owner, void *argument)
{
    mArgument = argument;
    mOwner = owner;
    As<ifaces::cIChoreoQueue>(owner)->AddClient(static_cast<cIChannelFunction *>(this)); // receiver: the owner (a channel set)
    return true;
}

// 0x9d8f30. Forgets the argument, drops the link (0xa26750 with null, cChannelUber's setter), and unregisters from the
// owner: slot 62 gives the face's index, and slot 22 removes that index unless it is -1.
void cChannelFunction::Detach()
{
    mArgument = nullptr;
    if (void *const link = mLink) {
        static_cast<cChannelUber *>(link)->SetFunction(nullptr);
        mLink = nullptr;
    }
    void *const owner = mOwner;
    if (!owner) return;
    mOwner = nullptr;
    // receiver: the owner
    const int32_t index = As<ifaces::cIChoreoQueue>(owner)->IndexOfClient(static_cast<cIChannelFunction *>(this));
    if (index != -1) As<ifaces::cIChoreoQueue>(owner)->RemoveClientAt(index); // receiver: the owner
}

// 0x2b6b80 (shared): the time stored.
void cChannelFunction::Update(int32_t time)
{
    mTime = time;
}

// 0x9d8fa0. Integer add (wrapping), only once the time is set.
void cChannelFunction::Advance(int32_t delta)
{
    if (mTime != kNoTime) mTime = int32_t(uint32_t(mTime) + uint32_t(delta));
}

// The getters and the link's setter (bodies the image shares with other classes').
void *cChannelFunction::Owner() { return mOwner; }
void *cChannelFunction::Owner2() { return mOwner; }
void cChannelFunction::SetLink(void *link) { mLink = link; }
int32_t cChannelFunction::Time() { return mTime; }
void *cChannelFunction::Argument() { return mArgument; }
void *cChannelFunction::Link() { return mLink; }

// ---- the hooks' adapters ----

using A = cChannelFunctionAdapters;

void __fastcall A::Destruct(cChannelFunction *self, void *)
{
    [[msvc::forceinline_calls]] self->cChannelFunction::~cChannelFunction();
}
// 0x9d8de0: the destructor, then flag 1 frees the block (sized delete, 0x824624 in the image).
cChannelFunction *__fastcall A::DeletingDestructor(cChannelFunction *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChannelFunction::~cChannelFunction();
    if (flags & 1) ::operator delete(self, cChannelFunction::kSize);
    return self;
}
bool __fastcall A::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    return cChannelFunction::FromFace(unknown, cChannelFunction::kUnknownFaceOffset)->cChannelFunction::QueryInterface(riid, ppv);
}
bool __fastcall A::Init(void *face, void *, void *owner, void *argument)
{
    return cChannelFunction::FromFace(face)->cChannelFunction::Init(owner, argument);
}
void __fastcall A::Detach(void *face, void *) { cChannelFunction::FromFace(face)->cChannelFunction::Detach(); }
void __fastcall A::Advance(void *face, void *, int32_t delta) { cChannelFunction::FromFace(face)->cChannelFunction::Advance(delta); }

} // namespace nGZSceneDBAnim
