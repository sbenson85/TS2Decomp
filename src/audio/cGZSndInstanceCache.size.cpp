// The sound system's instance cache: see cGZSndInstanceCache.h.
#include "audio/cGZSndInstanceCache.h"

#include <algorithm>

cGZSndInstanceCache::cGZSndInstanceCache() = default;

cGZSndInstanceCache::~cGZSndInstanceCache() = default;

cGZSndInstanceCache *__cdecl cGZSndInstanceCache::Create() { return new cGZSndInstanceCache; }

bool cGZSndInstanceCache::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cGZSndInstanceCache::Release()
{
    if (mRefCount != 1) return --mRefCount;
    delete this;
    return 0;
}

bool cGZSndInstanceCache::AddGroup(uint32_t group)
{
    if (!HasGroup(group)) mGroups[group] = std::make_unique<InstanceList>();
    return true;
}

bool cGZSndInstanceCache::RemoveGroup(uint32_t group)
{
    mGroups.erase(group);
    return true;
}

bool cGZSndInstanceCache::HasGroup(uint32_t group) { return mGroups.contains(group); }

bool cGZSndInstanceCache::AddInstance(uint32_t group, uint32_t instance)
{
    InstanceList *instances = GetInstances(group);
    if (!instances) {
        AddGroup(group);
        instances = GetInstances(group);
    }
    if (std::find(instances->begin(), instances->end(), instance) == instances->end()) instances->push_back(instance);
    return true;
}

bool cGZSndInstanceCache::RemoveFirst(uint32_t group, uint32_t)
{
    InstanceList *const instances = GetInstances(group);
    if (!instances) return false;
    if (!instances->empty()) instances->pop_front();
    return true;
}

bool cGZSndInstanceCache::HasInstances(uint32_t group, uint32_t)
{
    const InstanceList *const instances = GetInstances(group);
    return instances && !instances->empty();
}

cIGZSndInstanceCache::InstanceList *cGZSndInstanceCache::GetInstances(uint32_t group)
{
    const auto found = mGroups.find(group);
    return found != mGroups.end() ? found->second.get() : nullptr;
}

bool cGZSndInstanceCache::RemoveInstance(uint32_t instance)
{
    for (const auto &[group, instances] : mGroups) {
        const auto found = std::find(instances->begin(), instances->end(), instance);
        if (found != instances->end()) instances->erase(found);
    }
    return true;
}

bool cGZSndInstanceCache::FindGroup(uint32_t instance, uint32_t *group)
{
    for (const auto &[id, instances] : mGroups) {
        if (std::find(instances->begin(), instances->end(), instance) == instances->end()) continue;
        *group = id;
        return true;
    }
    return false;
}
