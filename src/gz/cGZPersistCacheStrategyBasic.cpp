#include "gz/cGZPersistCacheStrategyBasic.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cGZPersistResourceKeyFilterByType.h"

#include <new>

namespace {

// Whether the filter accepts the key (a filter reads the key's words from its type on).
bool Accepts(cIGZPersistResourceKeyFilter *filter, const cGZPersistResourceKey &key)
{
    return filter->IsKeyIncluded(&key.type);
}

} // namespace

cGZPersistCacheStrategyBasic::cGZPersistCacheStrategyBasic() noexcept
    : mMap(), mAccesses(0), mAutoPurge(0), mFilter(nullptr), mRefCount(0)
{
}

__declspec(noinline) cGZPersistCacheStrategyBasic *__fastcall cGZPersistCacheStrategyBasic::Construct(void *memory, void *)
{
    return new (memory) cGZPersistCacheStrategyBasic();
}

bool cGZPersistCacheStrategyBasic::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != 0x6bb923e4) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cGZPersistCacheStrategyBasic::AddRef()
{
    // ORIGINAL-BUG: answers the count before the increment (the game's `mov eax, [ecx+30h]; lea edx, [eax+1]`).
    return mRefCount++;
}

uint32_t cGZPersistCacheStrategyBasic::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this; // the deleting destructor through the vtable, flags 1
    return 0;
}

void cGZPersistCacheStrategyBasic::Init()
{
}

void cGZPersistCacheStrategyBasic::Shutdown()
{
    Clear(); // slot 18 through the vtable
    for (auto &entry : mMap)
        if (entry.second) entry.second->Release();
    mMap.clear();
}

void cGZPersistCacheStrategyBasic::SetKeyFilter(cIGZUnknown *filter)
{
    cIGZUnknown *old = mFilter;
    if (filter == old) return;
    if (filter) filter->AddRef();
    mFilter = filter;
    if (old) old->Release();
}

cIGZUnknown *cGZPersistCacheStrategyBasic::GetKeyFilter()
{
    return mFilter;
}

uint8_t cGZPersistCacheStrategyBasic::Get(const cGZPersistResourceKey &key, void **out)
{
    const auto found = mMap.find(key);
    if (found == mMap.end()) return false;
    *out = found->second;
    found->second->AddRef();
    return true;
}

uint8_t cGZPersistCacheStrategyBasic::Add(const cGZPersistResourceKey &key, cIGZUnknown *resource)
{
    if (mMap.find(key) != mMap.end()) return false;
    resource->AddRef();
    auto *const cached = static_cast<cIGZPersistResource *>(resource);
    cached->SetKey(key);
    mMap.emplace(key, cached); // the key is read after the resource has been given it, as the game's
    return true;
}

uint8_t cGZPersistCacheStrategyBasic::Remove(const cGZPersistResourceKey &key)
{
    const auto found = mMap.find(key);
    if (found == mMap.end()) return false;
    found->second->Release();
    mMap.erase(found);
    return true;
}

uint8_t cGZPersistCacheStrategyBasic::Contains(const cGZPersistResourceKey &key)
{
    return mMap.find(key) != mMap.end();
}

uint8_t cGZPersistCacheStrategyBasic::IsKeyAccepted(const cGZPersistResourceKey &key)
{
    return mFilter == nullptr || Accepts(static_cast<cIGZPersistResourceKeyFilter *>(mFilter), key);
}

uint32_t cGZPersistCacheStrategyBasic::GetKeys(cIGZPersistResourceKeyList *keys, cIGZPersistResourceKeyFilter *filter)
{
    uint32_t count = 0;
    for (const auto &entry : mMap) {
        const cGZPersistResourceKey key = entry.second->GetKey();
        if (mFilter != nullptr && !Accepts(static_cast<cIGZPersistResourceKeyFilter *>(mFilter), key)) continue;
        if (filter != nullptr && !Accepts(filter, key)) continue;
        if (keys != nullptr) keys->push_back(key);
        ++count;
    }
    return count;
}

uint32_t cGZPersistCacheStrategyBasic::GetKeysOfType(cIGZPersistResourceKeyList *keys, uint32_t type)
{
    auto *filter = new cGZPersistResourceKeyFilterByType(type);
    filter->AddRef();
    const uint32_t count = GetKeys(keys, filter); // slot 12 through the vtable
    filter->Release();
    return count;
}

uint8_t cGZPersistCacheStrategyBasic::OnAccess(uint32_t /*unused*/)
{
    if (mAutoPurge != 0 && ++mAccesses > 0x80) {
        mAccesses = 0;
        PurgeUnused(); // slot 20 through the vtable
    }
    return true;
}

uint8_t cGZPersistCacheStrategyBasic::GetAutoPurge()
{
    return mAutoPurge;
}

void cGZPersistCacheStrategyBasic::SetAutoPurge(uint32_t on)
{
    mAutoPurge = static_cast<uint8_t>(on);
}

uint8_t cGZPersistCacheStrategyBasic::AdvanceGeneration()
{
    uint32_t passes = 0;
    while (PurgeUnused()) { // slot 20 through the vtable
        if (++passes >= 8) break;
    }
    return passes != 0;
}

void cGZPersistCacheStrategyBasic::Clear()
{
    for (auto &entry : mMap)
        if (entry.second) entry.second->Release();
    mMap.clear();
}

cGZPersistCacheStrategyBasic::~cGZPersistCacheStrategyBasic()
{
    if (mFilter) mFilter->Release();
    // mMap's destructor frees the nodes and buckets; the resources are not released.
}

bool cGZPersistCacheStrategyBasic::PurgeUnused()
{
    bool released = false;
    for (auto it = mMap.begin(); it != mMap.end();) {
        cIGZPersistResource *resource = it->second;
        if (resource != nullptr) {
            if (resource->GetRefCount() >= 2) {
                ++it;
                continue;
            }
            released = true;
            resource->Release();
            it->second = nullptr;
        }
        it = mMap.erase(it);
    }
    return released;
}
