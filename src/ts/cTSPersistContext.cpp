#include "ts/cTSPersistContext.h"
#include "game/vtable.h"
#include "ts/cTSPersistSystem.h"
#include "ifaces/PersistResourceManager.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/ServiceGetters.h"
#include "simantics/PrimGenericSimCall.h" // Key16

#include <algorithm>
#include <bit>
#include <new>
#include <vector>

cTSPersistContext::cTSPersistContext() = default;
cTSPersistContext::~cTSPersistContext() = default;

bool cTSPersistContext::RemoveGroup(const uint32_t *group)
{
    bool removed = false;
    Index &index = mIndex;
    for (auto it = index.begin(); it != index.end();) {
        if (it->first.mWords[1] == *group) {
            it = index.erase(it);
            removed = true;
        } else {
            ++it;
        }
    }
    return removed;
}

namespace {

using Key = PersistKey;
using Entry = cTSPersistContext::Entry;

constexpr uint32_t kStateIid = 0x456b8543;
constexpr uint32_t kLoadIid = 0x456b8f1d;

// The persist system: the cached service at 0x10faf6c (0xb390c0).
ifaces::cITSPersistSystem *PersistSystem()
{
    return static_cast<ifaces::cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

} // namespace

bool cTSPersistContext::QueryInterface(uint32_t iid, void **out)
{
    if (out == nullptr) return false;
    if (iid != kIdContext) return cRZUnknown::QueryInterface(iid, out);
    *out = this;
    cRZUnknown::AddRef();
    return true;
}

uint8_t cTSPersistContext::GetResource(const Key *key, uint32_t iid, void **out)
{
    if (FindIndexedResource(key, iid, out) != 0) return 1;
    cRZAutoRefCount<cIGZPersistResource> loaded;
    uint8_t found = 0;
    if (PersistSystem()->GetResource(As<const Key16>(key), kLoadIid, loaded.AsPPVoid(), 0, 0)) {
        found = loaded->QueryInterface(iid, out);
        if (found != 0) AddResource(loaded.Get(), 0, 0, 0xffffffffu);
    }
    return found;
}

bool cTSPersistContext::AddResource(cIGZPersistResource *resource, uint8_t dirty, uint32_t priority, uint32_t mask)
{
    if (resource == nullptr) return false;
    const Key key = std::bit_cast<Key>(resource->GetKey());
    if (HasResource(&key)) return false;
    Entry &entry = mIndex.try_emplace(key).first->second;
    entry.mDirty = dirty;
    entry.mPriority = priority;
    entry.mMask = mask;
    // The entry is new (the key was not indexed), so both references are empty: the original's assignment of the
    // resource and reset of the state face release nothing.
    entry.mResource = resource;
    if (resource->QueryInterface(kStateIid, entry.mState.AsPPVoid())) entry.mDirty |= entry.mState->IsDirty();
    return true;
}

bool cTSPersistContext::RemoveResource(const Key *key)
{
    Index &index = mIndex;
    const auto found = index.find(*key);
    if (found == index.end()) return false;
    index.erase(found);
    return true;
}

uint8_t cTSPersistContext::DeleteResource(const Key *key)
{
    const uint8_t removed = RemoveResource(key);
    const uint8_t deleted = As<cITSPersistSystem>(PersistSystem())->DeleteResource(As<const cGZPersistResourceKey>(key));
    return deleted | removed;
}

uint8_t cTSPersistContext::FindIndexedResource(const Key *key, uint32_t iid, void **out)
{
    Index &index = mIndex;
    const auto found = index.find(*key);
    if (found == index.end()) return 0;
    return found->second.mResource->QueryInterface(iid, out);
}

bool cTSPersistContext::HasResource(const Key *key)
{
    return mIndex.find(*key) != mIndex.end();
}

bool cTSPersistContext::SetDirty(const Key *key, uint32_t dirty)
{
    Index &index = mIndex;
    const auto found = index.find(*key);
    if (found == index.end()) return false;
    Entry &entry = found->second;
    entry.mDirty = static_cast<uint8_t>(dirty);
    if (entry.mState) entry.mState->SetDirty(dirty);
    return true;
}

bool cTSPersistContext::GetDirty(const Key *key, uint8_t *out)
{
    Index &index = mIndex;
    const auto found = index.find(*key);
    if (found == index.end()) return false;
    const Entry &entry = found->second;
    *out = entry.mDirty;
    if (entry.mState) *out = entry.mState->IsDirty();
    return true;
}

bool cTSPersistContext::SetMask(const Key *key, uint32_t mask)
{
    Index &index = mIndex;
    const auto found = index.find(*key);
    if (found == index.end()) return false;
    found->second.mMask = mask;
    return true;
}

bool cTSPersistContext::GetMask(const Key *key, uint32_t *out)
{
    Index &index = mIndex;
    const auto found = index.find(*key);
    if (found == index.end()) return false;
    *out = found->second.mMask;
    return true;
}

uint8_t cTSPersistContext::Save(uint8_t force, uint32_t mask)
{
    uint8_t all = 1; // and'ed bitwise with each save's al, as the original does
    ifaces::cITSPersistSystem *system = PersistSystem();
    system->GetResourceManager(); // its result is not used
    std::vector<Entry *> chosen;
    Index &index = mIndex;
    if (index.size() != 0) chosen.reserve(index.size());
    for (auto &item : index) {
        Entry &entry = item.second;
        if ((entry.mMask & mask) != entry.mMask) continue;
        if (force || entry.mDirty || (entry.mState && entry.mState->IsDirty() != 0)) chosen.push_back(&entry);
    }
    std::sort(chosen.begin(), chosen.end(), [](const Entry *a, const Entry *b) {
        return static_cast<int32_t>(a->mPriority) < static_cast<int32_t>(b->mPriority);
    });
    for (Entry *entry : chosen) {
        const uint8_t saved = system->SaveResource(As<ifaces::cIGZPersistResource>(entry->mResource.Get()), nullptr);
        all &= saved;
        entry->mDirty = saved == 0;
        if (entry->mState) entry->mState->SetDirty(saved == 0 ? 1u : 0u);
    }
    return all;
}

bool cTSPersistContext::Clear()
{
    mIndex.clear();
    return true;
}

uint8_t cTSPersistContext::ReleaseResources(uint32_t mask)
{
    uint8_t all = 1; // and'ed bitwise with each hand-over's al
    ifaces::PersistResourceManager *target = PersistSystem()->GetResourceManager();
    Index &index = mIndex;
    for (auto it = index.begin(); it != index.end();) {
        Key copy = it->first;
        const Entry &entry = it->second;
        if ((entry.mMask & mask) != entry.mMask) {
            ++it;
            continue;
        }
        all &= target->ForgetResource(&copy);
        it = index.erase(it);
    }
    return all;
}

bool __fastcall cTSPersistContextAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSPersistContext::QueryInterface(iid, out);
}

uint8_t __fastcall cTSPersistContextAdapters::GetResource(Self *self, void *, const PersistKey *key, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSPersistContext::GetResource(key, iid, out);
}

bool __fastcall cTSPersistContextAdapters::AddResource(Self *self, void *, cIGZPersistResource *resource, uint8_t dirty, uint32_t priority, uint32_t mask)
{
    [[msvc::forceinline_calls]] return self->cTSPersistContext::AddResource(resource, dirty, priority, mask);
}

bool __fastcall cTSPersistContextAdapters::RemoveResource(Self *self, void *, const PersistKey *key)
{
    [[msvc::forceinline_calls]] return self->cTSPersistContext::RemoveResource(key);
}

uint8_t __fastcall cTSPersistContextAdapters::DeleteResource(Self *self, void *, const PersistKey *key)
{
    [[msvc::forceinline_calls]] return self->cTSPersistContext::DeleteResource(key);
}

uint8_t __fastcall cTSPersistContextAdapters::FindIndexedResource(Self *self, void *, const PersistKey *key, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSPersistContext::FindIndexedResource(key, iid, out);
}

bool __fastcall cTSPersistContextAdapters::HasResource(Self *self, void *, const PersistKey *key)
{
    [[msvc::forceinline_calls]] return self->cTSPersistContext::HasResource(key);
}

bool __fastcall cTSPersistContextAdapters::RemoveGroup(Self *self, void *, const uint32_t *group)
{
    [[msvc::forceinline_calls]] return self->cTSPersistContext::RemoveGroup(group);
}

bool __fastcall cTSPersistContextAdapters::SetDirty(Self *self, void *, const PersistKey *key, uint32_t dirty)
{
    [[msvc::forceinline_calls]] return self->cTSPersistContext::SetDirty(key, dirty);
}

bool __fastcall cTSPersistContextAdapters::GetDirty(Self *self, void *, const PersistKey *key, uint8_t *out)
{
    [[msvc::forceinline_calls]] return self->cTSPersistContext::GetDirty(key, out);
}

bool __fastcall cTSPersistContextAdapters::SetMask(Self *self, void *, const PersistKey *key, uint32_t mask)
{
    [[msvc::forceinline_calls]] return self->cTSPersistContext::SetMask(key, mask);
}

bool __fastcall cTSPersistContextAdapters::GetMask(Self *self, void *, const PersistKey *key, uint32_t *out)
{
    [[msvc::forceinline_calls]] return self->cTSPersistContext::GetMask(key, out);
}

uint8_t __fastcall cTSPersistContextAdapters::Save(Self *self, void *, uint8_t force, uint32_t mask)
{
    [[msvc::forceinline_calls]] return self->cTSPersistContext::Save(force, mask);
}

bool __fastcall cTSPersistContextAdapters::Clear(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSPersistContext::Clear();
}

uint8_t __fastcall cTSPersistContextAdapters::ReleaseResources(Self *self, void *, uint32_t mask)
{
    [[msvc::forceinline_calls]] return self->cTSPersistContext::ReleaseResources(mask);
}

cTSPersistContext *__fastcall cTSPersistContextAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSPersistContext::~cTSPersistContext();
    if (flags & 1) ::operator delete(self, sizeof(cTSPersistContext));
    return self;
}
