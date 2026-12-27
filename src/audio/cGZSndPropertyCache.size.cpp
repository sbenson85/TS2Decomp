// The sound system's property cache: see cGZSndPropertyCache.h.
#include "audio/cGZSndPropertyCache.h"

#include "audio/SoundResourceServices.h"
#include "gz/cGZAny.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cGZSndSys.h"
#include "gz/cIGZPropertySet.h"
#include "rz/ServiceGetters.h"

#include <cstddef>

namespace {

constexpr uint32_t kPropertySetIid = 0xebb10cdd, kResourceIid = 0x456b8f1d;
constexpr uint32_t kGlobals = 0xcc3014ee; // the object that holds the global values

// The events the changes are posted as.
constexpr uint32_t kGlobalValueSet = 0xaa232cf8;
constexpr uint32_t kObjectValueRemoved = 0xca232cf2;
constexpr uint32_t kGlobalValueRemoved = 0xca232cff;

cGZPersistResourceKey KeyOf(uint32_t object) { return {0xebfee345, 0xac31543d, object, 0}; }

// The object's property set; null when it has none.
cRZAutoRefCount<cIGZPropertySetUint32> GetProperties(cIGZPersistResourceManager &resources, uint32_t object)
{
    cRZAutoRefCount<cIGZPropertySetUint32> properties;
    if (!static_cast<uint8_t>(resources.GetResource(KeyOf(object), kPropertySetIid, properties.AsPPVoid(), 0, 0)))
        properties = nullptr;
    return properties;
}

} // namespace

void cGZSndPropertyCache::CheckLayout()
{
    static_assert(offsetof(cGZSndPropertyCache, mResources) == 0x08);
    static_assert(offsetof(cGZSndPropertyCache, mObjects) == 0x0c);
}

cGZSndPropertyCache::cGZSndPropertyCache() : mResources(QueryResourceManager()) {}

cGZSndPropertyCache::~cGZSndPropertyCache() = default;

cGZSndPropertyCache *__cdecl cGZSndPropertyCache::Create() { return new cGZSndPropertyCache; }

bool cGZSndPropertyCache::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cGZSndPropertyCache::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

// A new, empty set. The resource manager's cache holds it for good, and so does mObjects.
bool cGZSndPropertyCache::AddObject(uint32_t object)
{
    cRZAutoRefCount<cIGZPersistResource> properties;
    if (!mResources->GetNewResource(KeyOf(object), kResourceIid, properties.AsPPVoid(), 0, 0)) return false;
    if (!static_cast<uint8_t>(mResources->CacheResource(properties.Get()))) return false;
    mObjects[object] = properties;
    return true;
}

bool cGZSndPropertyCache::RemoveObject(uint32_t object)
{
    mObjects.erase(object);
    return mResources->ForgetResource(KeyOf(object)) != 0;
}

bool cGZSndPropertyCache::HasObject(uint32_t object) { return mResources->IsResourceCached(KeyOf(object)) != 0; }

bool cGZSndPropertyCache::SetObjectValue(uint32_t object, uint32_t key, uint32_t value)
{
    gz::AnyUint32 any(value);
    return SetObjectProperty(object, key, &any);
}

bool cGZSndPropertyCache::SetObjectProperty(uint32_t object, uint32_t key, cIGZAny *value)
{
    const auto properties = GetProperties(*mResources.Get(), object);
    return properties && properties->SetProperty(&key, value);
}

bool cGZSndPropertyCache::GetObjectProperty(uint32_t object, uint32_t key, cIGZAny *out)
{
    const auto properties = GetProperties(*mResources.Get(), object);
    return properties && properties->GetPropertyValue(&key, out);
}

bool cGZSndPropertyCache::HasObjectProperty(uint32_t object, uint32_t key)
{
    const auto properties = GetProperties(*mResources.Get(), object);
    return properties && properties->HasProperty(&key);
}

// DEVIATION(ub-fix): 0xb270c5 calls this function again (slot 10 with the global object) instead of removing the value,
// until the stack is gone; ours removes it.
bool cGZSndPropertyCache::RemoveObjectValue(uint32_t object, uint32_t key)
{
    const auto properties = GetProperties(*mResources.Get(), object);
    const bool removed = properties && properties->RemoveProperty(&key);
    PostChange(kObjectValueRemoved, key, object, 0, 0);
    return removed;
}

bool cGZSndPropertyCache::SetGlobalValue(uint32_t key, uint32_t value)
{
    gz::AnyUint32 any(value);
    return SetGlobalProperty(key, &any);
}

bool cGZSndPropertyCache::SetGlobalProperty(uint32_t key, cIGZAny *value)
{
    const bool set = SetObjectProperty(kGlobals, key, value);
    PostChange(kGlobalValueSet, key, 0, 0, 0);
    return set;
}

bool cGZSndPropertyCache::GetGlobalValue(uint32_t key, cIGZAny *out) { return GetObjectProperty(kGlobals, key, out); }

bool cGZSndPropertyCache::HasGlobalProperty(uint32_t key) { return HasObjectProperty(kGlobals, key); }

// Two events: the global object's own, then this one.
bool cGZSndPropertyCache::RemoveGlobalValue(uint32_t key)
{
    RemoveObjectValue(kGlobals, key);
    PostChange(kGlobalValueRemoved, key, 0, 0, 0);
    return true;
}

void cGZSndPropertyCache::PostChange(uint32_t event, uint32_t d1, uint32_t d2, uint32_t d3, uint32_t d4)
{
    cIGZSndSys *&soundSystem = ts2_rva_10fad8c;
    bool &notFound = ts2_rva_10fad90;
    if (!soundSystem) {
        if (notFound) return;
        ScopedRef found;
        GetSoundRendererService(&found);
        soundSystem = static_cast<cIGZSndSys *>(found.mObject);
        notFound = soundSystem == nullptr;
        found.ReleaseObject();
        if (notFound) return;
    }
    soundSystem->PostEventObject(event, this, d1, d2, d3, d4);
}
