#include "ts/cTSNeighborhoodGroupData.h"
#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/PersistResourceManager.h"
#include "ifaces/cIGZPersistResource.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ifaces/cITSNeighborhoodManager.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/ServiceRefVector.h"
#include "rz/ServiceGetters.h"

#include <new>
#include "ifaces/cITSLotInfo.h"

namespace {

void *PersistService()
{
    return CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

uint8_t RefreshFromSource(cTSNeighborhoodGroupData *group, void *source) { return group->LoadNeighborhoods(source); }

constexpr uint32_t kNeighborhoodType = 0x4e474248; // 'NGBH', the neighbourhood resource
constexpr uint32_t kNeighborhoodInstance = 1;      // every neighbourhood of a group is instance 1 of its own group
constexpr uint32_t kNeighborhoodIid = 0x7aa51c46;  // what GetResource is asked for (cITSNeighborhood)

// A counted pointer field takes `object` (counted first, the old one released after), unless it holds it already.
void AssignCounted(void *&field, void *object)
{
    void *old = field;
    if (object == old) return;
    if (object) As<cIGZUnknown>(object)->AddRef();
    field = object;
    if (old) As<cIGZUnknown>(old)->Release();
}

} // namespace

NeighborhoodGroupEntry::~NeighborhoodGroupEntry()
{
    if (mNeighborhood) As<cIGZUnknown>(mNeighborhood)->Release();
}

NeighborhoodGroupHeld::~NeighborhoodGroupHeld()
{
    if (mObject) As<cIGZUnknown>(mObject)->Release();
}

// ---- construction and destruction ----

cTSNeighborhoodGroupData::cTSNeighborhoodGroupData() : mById(), mByKey(), mCurrent(nullptr), mFirst(nullptr)
{
    new (&mOrdered) NeighborhoodGroupOrdered();
    mCursor = NeighborhoodGroupOrdered::iterator();
}

// Out of line, not defaulted: the compiler's destructor then stores both vtables first, as the original's (docs/standalone-shape.md,
// cTSFamilyHistory). The members left (the tables) are destroyed after the body, +0x2c before +0xc, then cRZUnknown's.
cTSNeighborhoodGroupData::~cTSNeighborhoodGroupData()
{
    mOrdered.~NeighborhoodGroupOrdered();
    if (mFirst) As<cIGZUnknown>(mFirst)->Release();
    if (mCurrent) As<cIGZUnknown>(mCurrent)->Release();
}

cTSNeighborhoodGroupData *cTSNeighborhoodGroupData::Create() { return new (std::nothrow) cTSNeighborhoodGroupData; }

bool cTSNeighborhoodGroupData::QueryInterface(uint32_t id, void **out)
{
    if (id != kInterfaceId) return rz::cRZUnknown::QueryInterface(id, out);
    *out = static_cast<cITSNeighborhoodGroupData *>(this);
    AddRef();
    return true;
}

uint32_t cTSNeighborhoodGroupData::AddRef() { return rz::cRZUnknown::AddRef(); }

uint32_t cTSNeighborhoodGroupData::Release() { return rz::cRZUnknown::Release(); }

// ---- the members ----

uint8_t cTSNeighborhoodGroupData::Add(void *source, void *neighborhood)
{
    void *old = mCurrent;
    if (neighborhood != old) {
        if (neighborhood) As<cIGZUnknown>(neighborhood)->AddRef();
        mCurrent = neighborhood;
        if (old) As<cIGZUnknown>(old)->Release();
    }
    auto *const current = As<ifaces::cITSNeighborhood>(mCurrent);
    current->SetGroupData(As<ifaces::cITSNeighborhoodGroupData>(this));
    current->Initialize(As<ifaces::cITSNeighborhoodInfo>(source));
    RefreshFromSource(this, source);

    void *holder = nullptr; // the original's local counted copy of the neighbourhood
    if (neighborhood) {
        As<cIGZUnknown>(neighborhood)->AddRef();
        holder = neighborhood;
    }
    void *sourceKeyObject = reinterpret_cast<void *>(As<ifaces::cITSNeighborhoodInfo>(source)->AsPersistResource());
    const uint32_t id = As<ifaces::cIGZPersistResource>(sourceKeyObject)->GetGroup();
    NeighborhoodGroupEntry &entry = mById[id];
    void *previous = entry.mNeighborhood;
    if (holder != previous) {
        if (holder) As<cIGZUnknown>(holder)->AddRef();
        entry.mNeighborhood = holder;
        if (previous) As<cIGZUnknown>(previous)->Release();
    }
    entry.mDirty = 0;

    if (mFirst == nullptr) {
        void *kept = mCurrent;
        if (kept != mFirst) {
            if (kept) As<cIGZUnknown>(kept)->AddRef();
            mFirst = kept;
        }
    } else {
        As<ifaces::cITSNeighborhood>(mCurrent)->SetDelegate(As<ifaces::cITSNeighborhood>(mFirst));
    }

    uint8_t all = 1;
    for (auto &item : mById)
        if (item.second.mNeighborhood != neighborhood) all &= As<ifaces::cITSNeighborhood>(item.second.mNeighborhood)->LoadLots();
    if (holder) As<cIGZUnknown>(holder)->Release();
    return all;
}

uint8_t cTSNeighborhoodGroupData::Refresh(void *source)
{
    uint8_t all = RefreshFromSource(this, source);
    for (auto &item : mById) all &= As<ifaces::cITSNeighborhood>(item.second.mNeighborhood)->LoadLots();
    Reset();
    return all;
}

// Kept out of line like the original (Add and Refresh call it), which also lets their tests replace it at its entry.
__declspec(noinline) uint8_t cTSNeighborhoodGroupData::LoadNeighborhoods(void *source)
{
    uint8_t initialized = 0;
    ifaces::cITSNeighborhoodManager *manager = TSGlobals()->GetNeighborhoodManager();
    ifaces::cITSPersistSystem *persist = As<ifaces::cITSPersistSystem>(PersistService());
    if (!manager) return 0;
    // ORIGINAL-BUG: only the first table is emptied; the second (+0x2c) keeps pointers into the entries freed here until the
    // group rebuilds it (Refresh does, through slot 9; Add does not).
    mById.clear();

    // The main neighbourhood: a local entry (counted pointer, clean) the resource is fetched into.
    NeighborhoodGroupEntry main;
    char *prefix = const_cast<char *>(As<cIGZString>(As<ifaces::cITSNeighborhoodInfo>(source)->GetFilePrefix())->ToChar());
    ifaces::cITSNeighborhoodInfo *info = manager->GetByName(prefix); // never null for a loaded hood (used unchecked)
    uint32_t key[4] = {kNeighborhoodType, info->AsPersistResource()->GetGroup(), kNeighborhoodInstance, 0};
    if (void *old = main.mNeighborhood) { // the holder's "address of" drops what it held (nothing here)
        main.mNeighborhood = nullptr;
        As<cIGZUnknown>(old)->Release();
    }
    if (persist->GetResource(reinterpret_cast<Key16 *>(key), kNeighborhoodIid, &main.mNeighborhood, 0, 0)) {
        auto *hood = As<ifaces::cITSNeighborhood>(main.mNeighborhood);
        hood->SetGroupData(As<ifaces::cITSNeighborhoodGroupData>(this));
        initialized = hood->Initialize(info) & 1;
        if (info == source) AssignCounted(mCurrent, main.mNeighborhood);
        AssignCounted(mFirst, main.mNeighborhood);
        NeighborhoodGroupEntry &stored = mById[info->AsPersistResource()->GetGroup()];
        AssignCounted(stored.mNeighborhood, main.mNeighborhood);
        stored.mDirty = main.mDirty;

        // The sub-neighbourhoods, each in its own group (the instance stays 1), delegating to the main one.
        ServiceRefVector children{};
        manager->GetNamedList(prefix, &children);
        for (void **it = children.mFirst; it != children.mLast; ++it) {
            NeighborhoodGroupEntry child;
            auto *childInfo = As<ifaces::cITSNeighborhoodInfo>(*it);
            key[1] = childInfo->AsPersistResource()->GetGroup();
            if (void *old = child.mNeighborhood) {
                child.mNeighborhood = nullptr;
                As<cIGZUnknown>(old)->Release();
            }
            if (persist->GetResource(reinterpret_cast<Key16 *>(key), kNeighborhoodIid, &child.mNeighborhood, 0, 0)) {
                auto *childHood = As<ifaces::cITSNeighborhood>(child.mNeighborhood);
                childHood->SetGroupData(As<ifaces::cITSNeighborhoodGroupData>(this));
                initialized &= childHood->Initialize(childInfo);
                childHood->SetDelegate(As<ifaces::cITSNeighborhood>(main.mNeighborhood));
                NeighborhoodGroupEntry &childStored = mById[childInfo->AsPersistResource()->GetGroup()];
                AssignCounted(childStored.mNeighborhood, child.mNeighborhood);
                childStored.mDirty = child.mDirty;
                if (childInfo == source) AssignCounted(mCurrent, child.mNeighborhood);
            }
        }
        // The original frees the list with 0x1f1f70, a copy of this with an EH frame (same work).
        children.ReleaseAndFree();
    }
    return initialized;
}

uint8_t cTSNeighborhoodGroupData::SaveAll()
{
    uint8_t ok = 1;
    void *persist = PersistService();
    for (auto &item : mById) {
        NeighborhoodGroupEntry &entry = item.second;
        void *neighborhood = entry.mNeighborhood;
        if (!entry.mDirty && neighborhood != mCurrent && neighborhood != mFirst) continue;
        As<ifaces::cITSNeighborhood>(neighborhood)->ResetLots();
        void *keyObject = reinterpret_cast<void *>(As<ifaces::cITSNeighborhood>(neighborhood)->AsPersistResource());
        auto *const records = As<ifaces::cITSPersistSystem>(persist)->GetResourceManager();
        uint32_t key[4];
        void *keyPointer = As<ifaces::cIGZPersistResource>(keyObject)->GetKey(key);
        ok &= records->ForgetResource(keyPointer);
        ok &= As<ifaces::cITSNeighborhood>(neighborhood)->Shutdown();
    }
    mById.clear();
    if (mCurrent) {
        void *current = mCurrent;
        mCurrent = nullptr;
        As<cIGZUnknown>(current)->Release();
    }
    return ok;
}

uint8_t cTSNeighborhoodGroupData::Flush()
{
    uint8_t ok = 1;
    PersistService();
    for (auto &item : mById) {
        NeighborhoodGroupEntry &entry = item.second;
        void *neighborhood = entry.mNeighborhood;
        if (!entry.mDirty && neighborhood != mCurrent && neighborhood != mFirst) continue;
        ok &= As<ifaces::cITSNeighborhood>(neighborhood)->Save();
        ok &= As<ifaces::cITSNeighborhood>(neighborhood)->SaveLots();
        entry.mDirty = 0;
    }
    return ok;
}

void cTSNeighborhoodGroupData::Reset()
{
    Rebuild(-1);
}

void cTSNeighborhoodGroupData::Rebuild(int32_t skipId)
{
    mOrdered.clear();
    mByKey.clear();
    for (auto &item : mById) {
        void *member = reinterpret_cast<void *>(As<ifaces::cITSNeighborhood>(item.second.mNeighborhood)->RewindLots());
        while (member) {
            // ORIGINAL-BUG: a member whose slot 18 equals skipId is never stepped past; the loop asks it again, for ever.
            if (skipId == As<ifaces::cITSLotInfo>(member)->GetLotNumber()) continue;
            const int32_t id = As<ifaces::cITSLotInfo>(member)->GetLotNumber();
            NeighborhoodGroupHeld &held = mOrdered[id];
            if (held.mObject != member) {
                As<cIGZUnknown>(member)->AddRef();
                void *old = held.mObject;
                held.mObject = member;
                if (old) As<cIGZUnknown>(old)->Release();
            }
            const uint32_t key = uint32_t(As<ifaces::cITSLotInfo>(member)->GetLotNumber());
            mByKey[key] = &item.second;
            member = reinterpret_cast<void *>(As<ifaces::cITSNeighborhood>(item.second.mNeighborhood)->NextLot());
        }
    }
}

void cTSNeighborhoodGroupData::TrackCurrent(int32_t id)
{
    if (!mCurrent) return;
    auto *const current = As<ifaces::cITSNeighborhood>(mCurrent);
    void *object = current->GetLot(id);
    NeighborhoodGroupHeld &held = mOrdered[id];
    if (held.mObject != object) {
        if (object) As<cIGZUnknown>(object)->AddRef();
        void *old = held.mObject;
        held.mObject = object;
        if (old) As<cIGZUnknown>(old)->Release();
    }
    const uint32_t key = current->AsPersistResource()->GetGroup();
    auto it = mById.find(key);
    if (it != mById.end()) mByKey[uint32_t(id)] = &it->second;
}

void cTSNeighborhoodGroupData::Remove(uint32_t id)
{
    auto it = mById.find(id);
    if (it == mById.end()) return;
    mById.erase(it);
    Reset();
}

void cTSNeighborhoodGroupData::MarkDirtyById(uint32_t id)
{
    for (auto &item : mById) {
        if (As<ifaces::cITSNeighborhood>(item.second.mNeighborhood)->AsPersistResource()->GetGroup() == id) {
            item.second.mDirty = 1;
            return;
        }
    }
}

void cTSNeighborhoodGroupData::MarkDirtyByKey(int32_t key)
{
    auto it = mByKey.find(key);
    if (it != mByKey.end()) it->second->mDirty = 1;
}

void *cTSNeighborhoodGroupData::GetByKey(int32_t key)
{
    auto it = mByKey.find(key);
    return it != mByKey.end() ? it->second->mNeighborhood : nullptr;
}

void *cTSNeighborhoodGroupData::GetById(uint32_t id)
{
    auto it = mById.find(id);
    return it != mById.end() ? it->second.mNeighborhood : nullptr;
}

void *cTSNeighborhoodGroupData::MarkAndQuery(int32_t key)
{
    auto it = mByKey.find(key);
    if (it == mByKey.end()) return nullptr;
    NeighborhoodGroupEntry *entry = it->second;
    void *neighborhood = entry->mNeighborhood;
    entry->mDirty = 1;
    return As<ifaces::cITSNeighborhood>(neighborhood)->GetLotInventory(key);
}

void *cTSNeighborhoodGroupData::QueryByKey(int32_t key)
{
    auto it = mByKey.find(key);
    if (it != mByKey.end()) return As<ifaces::cITSNeighborhood>(it->second->mNeighborhood)->GetLot(key);
    return nullptr;
}

uint32_t cTSNeighborhoodGroupData::BeginIteration()
{
    mCursor = mOrdered.begin();
    return Next();
}

uint32_t cTSNeighborhoodGroupData::Next()
{
    if (mCursor == mOrdered.end()) return 0;
    const uint32_t value = uint32_t(uintptr_t(mCursor->second.mObject));
    ++mCursor;
    return value;
}

uint32_t cTSNeighborhoodGroupData::NextKey(int32_t key)
{
    if (key == 0) return mOrdered.empty() ? 0 : uint32_t(mOrdered.begin()->first);
    auto it = mOrdered.find(key);
    if (it == mOrdered.end()) return 0;
    ++it;
    return it == mOrdered.end() ? 0 : uint32_t(it->first);
}

// ---- the RVA hooks' adapters (one statement each: matchcheck v7 ties them to the member in our vtable) ----

using Adapters = cTSNeighborhoodGroupDataAdapters;

// 0x4729f0: the deleting destructor (game callers: none but the +4 face's thunk 0x4728af).
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
// 0x4728af: the +4 face's slot 3 (sub ecx, 4; jmp 0x4729f0).
Adapters::Self *__fastcall Adapters::UnknownDeletingDestructor(rz::cRZUnknown *face, void *, uint32_t flags)
{
    Self *const self = &static_cast<Self &>(*face);
    [[msvc::forceinline_calls]] self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t id, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(id, out);
}
bool __fastcall Adapters::UnknownQueryInterface(rz::cRZUnknown *face, void *, uint32_t id, void **out)
{
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::QueryInterface(id, out);
}
uint8_t __fastcall Adapters::Add(Self *self, void *, void *source, void *neighborhood)
{
    [[msvc::forceinline_calls]] return self->Self::Add(source, neighborhood);
}
uint8_t __fastcall Adapters::Refresh(Self *self, void *, void *source)
{
    [[msvc::forceinline_calls]] return self->Self::Refresh(source);
}
uint8_t __fastcall Adapters::SaveAll(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::SaveAll();
}
uint8_t __fastcall Adapters::Flush(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Flush();
}
void __fastcall Adapters::Reset(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Reset();
}
void __fastcall Adapters::Rebuild(Self *self, void *, int32_t skipId)
{
    [[msvc::forceinline_calls]] return self->Self::Rebuild(skipId);
}
void __fastcall Adapters::TrackCurrent(Self *self, void *, int32_t id)
{
    [[msvc::forceinline_calls]] return self->Self::TrackCurrent(id);
}
void __fastcall Adapters::Remove(Self *self, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return self->Self::Remove(id);
}
void __fastcall Adapters::MarkDirtyById(Self *self, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return self->Self::MarkDirtyById(id);
}
void __fastcall Adapters::MarkDirtyByKey(Self *self, void *, int32_t key)
{
    [[msvc::forceinline_calls]] return self->Self::MarkDirtyByKey(key);
}
void *__fastcall Adapters::GetByKey(Self *self, void *, int32_t key)
{
    [[msvc::forceinline_calls]] return self->Self::GetByKey(key);
}
void *__fastcall Adapters::GetById(Self *self, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return self->Self::GetById(id);
}
void *__fastcall Adapters::MarkAndQuery(Self *self, void *, int32_t key)
{
    [[msvc::forceinline_calls]] return self->Self::MarkAndQuery(key);
}
void *__fastcall Adapters::QueryByKey(Self *self, void *, int32_t key)
{
    [[msvc::forceinline_calls]] return self->Self::QueryByKey(key);
}
uint32_t __fastcall Adapters::BeginIteration(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::BeginIteration();
}
uint32_t __fastcall Adapters::Next(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Next();
}
uint32_t __fastcall Adapters::NextKey(Self *self, void *, int32_t key)
{
    [[msvc::forceinline_calls]] return self->Self::NextKey(key);
}
uint8_t __fastcall Adapters::LoadNeighborhoods(Self *self, void *, void *source)
{
    [[msvc::forceinline_calls]] return self->Self::LoadNeighborhoods(source);
}
