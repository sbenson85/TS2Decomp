#include "sg/cChoreoHandlerLoco.h"

#include "game/vtable.h"
#include "sg/cIChoreoRequest.h"
#include "ifaces/cIChoreoRequestLoco.h"
#include "sg/cActiveAnimLoco.h" // cIActiveAnimLoco

#include <cstdint>

// The constructor's code for the hook on 0xa23880 (cChoreoHandlerLoco.h).
#pragma comment(linker, "/alternatename:_AN_cChoreoHandlerLoco_Constructor=??0cChoreoHandlerLoco@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

// 0xa23bb0.
void *cChoreoHandlerLoco::Create()
{
    cChoreoHandlerLoco *const object = new cChoreoHandlerLoco;
    return static_cast<cIGZUnknown *>(object);
}

// 0xa23c20.
uint32_t cChoreoHandlerLoco::ClassId() { return kClassId; }

cChoreoHandlerLoco::cChoreoHandlerLoco() {}

cChoreoHandlerLoco::~cChoreoHandlerLoco()
{
    mLocoSet.Reset();
    while (cChoreoHandlerLoco::EntryCount() != 0) cChoreoHandlerLoco::RemoveEntryAt(0);
}

// 0xa23e80.
bool cChoreoHandlerLoco::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cIChoreoHandlerLoco::kIid) return cChoreoHandler::QueryInterface(riid, ppv);
    *ppv = static_cast<cIChoreoHandlerLoco *>(this);
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// 0xa23c30. The request's cIChoreoRequestLoco view is not checked.
bool cChoreoHandlerLoco::Handle(void *request, bool add)
{
    if (!add) return cChoreoHandler::Handle(request, false);
    if (As<cIChoreoRequest>(request)->Kind() != 2) return false;
    ChoreoFaceRef loco;
    AsChoreoFace(request)->Unknown()->QueryInterface(kIidRequestLoco, reinterpret_cast<void **>(loco.Address()));
    if (!As<ifaces::cIChoreoRequestLoco>(loco.Get())->Path()) return false;
    fx::CountedRef<cIActiveAnimLoco> anim;
    NewAnim(anim, kClassLoco, kIidLoco);
    Insert(static_cast<cIActiveAnim *>(anim.Get()), request);
    return true;
}

uint32_t cChoreoHandlerLoco::Kind() { return kKind; }

// 0xa23fe0.
void cChoreoHandlerLoco::SetLocoSet(cILocoSet *set) { mLocoSet.Assign(set); }

// 0xa23ae0.
void cChoreoHandlerLoco::PushEntry(ChoreoFace *entry)
{
    const ChoreoFaceRef held(entry);
    mEntries.push_back(held);
}

// 0xa23f00.
void cChoreoHandlerLoco::RemoveEntryAt(uint32_t index) { mEntries.erase(mEntries.begin() + index); }

cILocoSet *cChoreoHandlerLoco::LocoSet() { return mLocoSet.Get(); }
ChoreoFace *cChoreoHandlerLoco::EntryAt(int32_t index) { return mEntries[index].Get(); }

// 0xa23e00. The count asked once (through the face); each entry's slot 4 is its id.
ChoreoFace *cChoreoHandlerLoco::FindEntry(uint32_t id)
{
    const uint32_t count = static_cast<uint32_t>(EntryCount());
    for (uint32_t i = 0; i < count; ++i) {
        ChoreoFace *const entry = mEntries[i].Get();
        // The entries are loco sets: 0xa23e00 calls their slot 4 and compares the answer with the id.
        auto *const set = reinterpret_cast<cILocoSet *>(entry);
        if (static_cast<uint32_t>(set->GetId()) == id) return entry;
    }
    return nullptr;
}

// 0xa23da0.
int32_t cChoreoHandlerLoco::IndexOfEntry(ChoreoFace *entry)
{
    const uint32_t count = static_cast<uint32_t>(EntryCount());
    for (uint32_t i = 0; i < count; ++i)
        if (mEntries[i].Get() == entry) return static_cast<int32_t>(i);
    return -1;
}

int32_t cChoreoHandlerLoco::EntryCount() { return static_cast<int32_t>(mEntries.size()); }

// ---- the adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cChoreoHandlerLoco *FromFace(void *face)
{
    return reinterpret_cast<cChoreoHandlerLoco *>(Bytes(face) - cChoreoHandlerLoco::kFace);
}
cChoreoHandlerLoco *FromUnknown(void *unknown)
{
    return reinterpret_cast<cChoreoHandlerLoco *>(Bytes(unknown) - cChoreoHandlerLoco::kUnknown);
}
cChoreoHandlerLoco *FromLocoFace(void *face)
{
    return reinterpret_cast<cChoreoHandlerLoco *>(Bytes(face) - cChoreoHandlerLoco::kLocoFace);
}
} // namespace

void __fastcall cChoreoHandlerLocoAdapters::Destruct(cChoreoHandlerLoco *self, void *)
{
    [[msvc::forceinline_calls]] self->cChoreoHandlerLoco::~cChoreoHandlerLoco();
}
// 0xa23a90.
cChoreoHandlerLoco *__fastcall cChoreoHandlerLocoAdapters::DeletingDestructor(cChoreoHandlerLoco *self, void *,
                                                                              uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChoreoHandlerLoco::~cChoreoHandlerLoco();
    if (flags & 1) ::operator delete(self, cChoreoHandlerLoco::kSize);
    return self;
}
bool __fastcall cChoreoHandlerLocoAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cChoreoHandlerLoco::QueryInterface(riid, ppv);
}
bool __fastcall cChoreoHandlerLocoAdapters::Handle(void *face, void *, void *request, bool add)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoHandlerLoco::Handle(request, add);
}
void __fastcall cChoreoHandlerLocoAdapters::SetLocoSet(void *face, void *, cILocoSet *set)
{
    [[msvc::forceinline_calls]] FromLocoFace(face)->cChoreoHandlerLoco::SetLocoSet(set);
}
void __fastcall cChoreoHandlerLocoAdapters::PushEntry(void *face, void *, ChoreoFace *entry)
{
    [[msvc::forceinline_calls]] FromLocoFace(face)->cChoreoHandlerLoco::PushEntry(entry);
}
void __fastcall cChoreoHandlerLocoAdapters::RemoveEntryAt(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] FromLocoFace(face)->cChoreoHandlerLoco::RemoveEntryAt(index);
}
ChoreoFace *__fastcall cChoreoHandlerLocoAdapters::FindEntry(void *face, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return FromLocoFace(face)->cChoreoHandlerLoco::FindEntry(id);
}
int32_t __fastcall cChoreoHandlerLocoAdapters::IndexOfEntry(void *face, void *, ChoreoFace *entry)
{
    [[msvc::forceinline_calls]] return FromLocoFace(face)->cChoreoHandlerLoco::IndexOfEntry(entry);
}

} // namespace nGZSceneDBAnim
