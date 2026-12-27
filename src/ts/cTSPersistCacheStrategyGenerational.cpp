#include "ts/cTSPersistCacheStrategyGenerational.h"
#include "gz/cGZPersistResourceKeyFilterByType.h"

#include <iterator>
#include <new>

namespace {

using Generational = cTSPersistCacheStrategyGenerational;

// The three eviction profiles SetProfile chooses between (the game's read-only tables 0xda7290, 0xda72b8, 0xda72e0,
// which only this class refers to).
constexpr Generational::Profile kProfiles[3] = {
    {1, 100, {1, 2, 4, 8}, {3, 10, 25, 0xffffffff}},
    {30, 100, {1, 2, 3, 4}, {60, 30, 30, 0xffffffff}},
    {1, 100, {4, 4, 4, 4}, {6, 3, 4, 0xffffffff}},
};

// A resource key as the index holds it.
Generational::Key IndexKey(const cGZPersistResourceKey &key)
{
    return {{key.type, key.group, key.instance, key.resource}};
}

Generational::Key KeyOf(cIGZPersistResource *resource)
{
    return IndexKey(resource->GetKey());
}

} // namespace

cTSPersistCacheStrategyGenerational::cTSPersistCacheStrategyGenerational()
    : mKeyFilter(nullptr), mTick(0), mCount(0), mCountLimit(0), mProfile(&kProfiles[0]), mCounters{}, mAutoPurge(1),
      mUnidentified74(0)
{
}

__declspec(noinline) cTSPersistCacheStrategyGenerational *__fastcall cTSPersistCacheStrategyGenerational::Construct(
    void *memory, void *)
{
    return new (memory) cTSPersistCacheStrategyGenerational();
}

bool cTSPersistCacheStrategyGenerational::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != 0x6bb923e4) return false;
    *out = static_cast<cIGZPersistCacheStrategy *>(this);
    AddRef();
    return true;
}

uint32_t cTSPersistCacheStrategyGenerational::AddRef()
{
    return cRZRefCountMT::AddRef();
}

uint32_t cTSPersistCacheStrategyGenerational::Release()
{
    return cRZRefCountMT::Release();
}

void cTSPersistCacheStrategyGenerational::Init()
{
}

void cTSPersistCacheStrategyGenerational::Shutdown()
{
    Evict(4, 1, 0xffffffff);
    Clear();
}

void cTSPersistCacheStrategyGenerational::SetKeyFilter(cIGZUnknown *object)
{
    auto *const filter = static_cast<cIGZPersistResourceKeyFilter *>(object);
    cIGZPersistResourceKeyFilter *const old = mKeyFilter;
    if (filter == old) return;
    if (filter) filter->AddRef();
    mKeyFilter = filter;
    if (old) old->Release();
}

cIGZUnknown *cTSPersistCacheStrategyGenerational::GetKeyFilter()
{
    return mKeyFilter;
}

uint8_t cTSPersistCacheStrategyGenerational::IsKeyAccepted(const cGZPersistResourceKey &key)
{
    return mKeyFilter == nullptr || mKeyFilter->IsKeyIncluded(&key.type);
}

uint8_t cTSPersistCacheStrategyGenerational::OnAccess(uint32_t /*unused*/)
{
    if (mAutoPurge) AdvanceCounters(0);
    return true;
}

uint8_t cTSPersistCacheStrategyGenerational::GetAutoPurge()
{
    return mAutoPurge;
}

void cTSPersistCacheStrategyGenerational::SetAutoPurge(uint32_t on)
{
    mAutoPurge = static_cast<uint8_t>(on);
}

uint8_t cTSPersistCacheStrategyGenerational::AdvanceGeneration()
{
    ++mTick;
    uint32_t passes = 0;
    while (passes < 8 && Evict(4, 1, 0xffffffff)) ++passes;
    return passes != 0;
}

void cTSPersistCacheStrategyGenerational::SetUnidentified74(uint32_t value)
{
    mUnidentified74 = value;
}

void cTSPersistCacheStrategyGenerational::SetCountLimit(uint32_t limit)
{
    mCountLimit = limit;
}

void cTSPersistCacheStrategyGenerational::SetProfile(uint32_t which)
{
    if (which < 3) mProfile = &kProfiles[which];
}

bool cTSPersistCacheStrategyGenerational::AdvanceCounters(uint8_t force)
{
    int32_t wrapped = 0;
    for (; wrapped < 4; ++wrapped) {
        uint32_t &counter = mCounters[wrapped];
        if (++counter < mProfile->mPeriods[wrapped] && !(wrapped == 0 && force)) break;
        counter = 0;
    }
    return Evict(wrapped + 1, 0, mProfile->mBudget);
}

uint8_t cTSPersistCacheStrategyGenerational::Get(const cGZPersistResourceKey &key, void **out)
{
    const auto found = mIndex.find(IndexKey(key));
    if (found == mIndex.end()) return false;
    const Generation::iterator node = found->second;
    Generation &list = mGenerations[node->mGeneration];
    if (node->mResource != nullptr) {
        node->mStamp = mTick;
        node->mRecent = 1;
        // To the back (a no-op when it is there already). The original indexes the moved node again; splicing keeps
        // the node, so the index entry already names it.
        list.splice(list.end(), list, node);
        *out = node->mResource;
        node->mResource->AddRef();
        return true;
    }
    // No resource: the node is looked for in its generation and dropped; the index entry goes either way.
    for (auto it = list.begin(); it != list.end(); ++it) {
        if (it == node) {
            list.erase(it);
            break;
        }
    }
    --mCount;
    mIndex.erase(found);
    return false;
}

uint8_t cTSPersistCacheStrategyGenerational::Add(const cGZPersistResourceKey &key, cIGZUnknown *object)
{
    auto *const resource = static_cast<cIGZPersistResource *>(object);
    const Key indexKey = IndexKey(key);
    if (mIndex.find(indexKey) != mIndex.end()) return false;
    resource->AddRef();
    resource->SetKey(key);
    Generation &young = mGenerations[0];
    young.push_back(Entry{resource, 0, 0, 1, mTick});
    ++mCount;
    mIndex[indexKey] = std::prev(young.end());
    return true;
}

uint8_t cTSPersistCacheStrategyGenerational::Remove(const cGZPersistResourceKey &key)
{
    const auto found = mIndex.find(IndexKey(key));
    if (found == mIndex.end()) return false;
    const Generation::iterator node = found->second;
    mIndex.erase(found);
    if (node->mResource != nullptr) {
        node->mResource->Release();
        node->mResource = nullptr;
    }
    mGenerations[node->mGeneration].erase(node);
    --mCount;
    return true;
}

uint8_t cTSPersistCacheStrategyGenerational::Contains(const cGZPersistResourceKey &key)
{
    return mIndex.find(IndexKey(key)) != mIndex.end();
}

uint32_t cTSPersistCacheStrategyGenerational::GetKeys(cIGZPersistResourceKeyList *keys, cIGZPersistResourceKeyFilter *filter)
{
    uint32_t count = 0;
    for (const auto &item : mIndex) {
        const cGZPersistResourceKey key = item.second->mResource->GetKey();
        if (filter == nullptr || filter->IsKeyIncluded(&key.type)) {
            if (keys != nullptr) keys->push_back(key);
            ++count;
        }
    }
    return count;
}

uint32_t cTSPersistCacheStrategyGenerational::GetKeysOfType(cIGZPersistResourceKeyList *keys, uint32_t type)
{
    auto *filter = new cGZPersistResourceKeyFilterByType(type);
    filter->AddRef();
    const uint32_t count = GetKeys(keys, filter);
    filter->Release();
    return count;
}

void cTSPersistCacheStrategyGenerational::Clear()
{
    for (Generation &list : mGenerations) {
        for (Entry &entry : list) entry.mResource->Release();
        list.clear();
    }
    mIndex.clear();
    mCount = 0;
}

bool cTSPersistCacheStrategyGenerational::Evict(int32_t levels, uint8_t force, uint32_t budget)
{
    if (!force && mCount <= mCountLimit) return false;

    const Profile *profile = mProfile;
    const uint32_t minAge = profile->mMinimumAge;
    const int32_t generations = levels < 5 ? levels : 4;
    uint32_t evicted = 0;
    for (int32_t g = 0; g < generations; ++g) {
        Generation &list = mGenerations[g];
        const uint8_t threshold = static_cast<uint8_t>(profile->mPromoteAfter[g]);
        uint32_t remaining = budget;
        auto it = list.begin();
        while (it != list.end()) {
            if (remaining == 0) {
                // Out of budget: the walk resumes here next time (the rest of the list goes to the front).
                if (it != list.begin()) list.splice(list.begin(), list, it, list.end());
                break;
            }
            --remaining;
            Entry &entry = *it;
            cIGZPersistResource *resource = entry.mResource;
            const uint32_t uses = resource->GetRefCount();
            if (uses < 2) {
                if (entry.mRecent) {
                    entry.mRecent = 0;
                    entry.mStamp = mTick;
                }
                if (force || mTick - entry.mStamp > minAge) {
                    ++evicted;
                    const auto found = mIndex.find(KeyOf(resource));
                    if (found != mIndex.end() && found->second == it) {
                        mIndex.erase(found);
                    } else {
                        // The key does not lead here: every index entry naming this node goes.
                        for (auto m = mIndex.begin(); m != mIndex.end();) {
                            if (m->second == it)
                                m = mIndex.erase(m);
                            else
                                ++m;
                        }
                    }
                    resource->Release();
                    entry.mResource = nullptr;
                    it = list.erase(it);
                    --mCount;
                    if (!force && mCount <= mCountLimit) {
                        ++mTick;
                        return true;
                    }
                    continue;
                }
            } else if (!entry.mRecent) {
                entry.mRecent = 1;
            }
            const auto next = std::next(it);
            if (g < 3 && threshold <= ++entry.mAge) {
                Generation &older = mGenerations[g + 1];
                older.splice(older.end(), list, it);
                const auto moved = std::prev(older.end());
                mIndex[KeyOf(resource)] = moved;
                entry.mGeneration = static_cast<uint8_t>(g + 1);
                entry.mAge = 0;
            }
            it = next;
        }
    }
    ++mTick;
    return evicted != 0;
}

cTSPersistCacheStrategyGenerational::~cTSPersistCacheStrategyGenerational()
{
    if (mKeyFilter) mKeyFilter->Release();
    // ORIGINAL-BUG: the cached resources keep the references Add took; only Clear releases them.
}
