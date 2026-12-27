#include "gz/cGZPersistResourceManager.h"
#include "game/game.h"
#include "game/vtable.h"
#include "gz/cGZPersistCacheStrategyBasic.h"
#include "gz/cGZPersistResourceKeyFilterByType.h"
#include "gz/cIGZPersistCacheStrategy.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceFactory.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZPersistDBRecord.h"
#include "rz/QueryInterfaces.h"
#include "rz/StaticGetters.h"

#include <algorithm>
#include <iterator>
#include <memory>
#include <new>
#include <stdexcept>

namespace {

// The locks are called through their vtables, as the game does.
int32_t Enter(cIGZCriticalSection &lock) { return lock.Lock(); }
int32_t Leave(cIGZCriticalSection &lock) { return lock.Unlock(); }

// The maps are std::unordered_map<uint32_t, uint32_t>-shaped (the game's destructor 0x15d6a0 is the library's).
using U32Map = std::unordered_map<uint32_t, uint32_t>;
static_assert(sizeof(U32Map) == sizeof(cGZPersistHashMap), "unordered_map layout");

cGZPersistValueNode *NewStrategySentinel()
{
    auto *head = static_cast<cGZPersistValueNode *>(::operator new(sizeof(cGZPersistValueNode)));
    head->next = head;
    head->prev = head;
    return head;
}

// The interface id a loaded or created resource is asked for (cIGZPersistResource).
constexpr uint32_t kResourceInterfaceId = 0x456b8f1d;

// The interface id the framework is asked for when it creates a factory (resource factory).
constexpr uint32_t kFactoryInterfaceId = 0xa56b8f17;

} // namespace

void cGZPersistHashMap::Construct(uint32_t nodeSize)
{
    maxLoadFactor = 0.0f;
    head = nullptr;
    size = 0;
    auto *sentinel = static_cast<cGZPersistListNode *>(::operator new(nodeSize));
    sentinel->next = sentinel;
    sentinel->prev = sentinel;
    head = sentinel;
    buckets = nullptr;
    bucketsEnd = nullptr;
    bucketsCap = nullptr;
    mask = 7;
    maxIndex = 8;
    maxLoadFactor = 1.0f;
    buckets = std::allocator<cGZPersistBucket>().allocate(maxIndex);
    bucketsEnd = bucketsCap = buckets + maxIndex;
    std::fill(buckets, bucketsEnd, cGZPersistBucket{sentinel, sentinel});
}

void cGZPersistHashMap::Destroy()
{
    reinterpret_cast<U32Map *>(this)->~U32Map();
}

// The cache list's clear (the game's 0x99df40: the last node's link cut, then each strategy released and its node freed
// from the first on; the sentinel stays, its links stale).
void cGZPersistResourceManager::ClearStrategyList()
{
    mStrategies->prev->next = nullptr;
    cGZPersistValueNode *node = mStrategies->next;
    while (node) {
        cGZPersistValueNode *next = node->next;
        if (node->value) node->value->Release();
        ::operator delete(node, sizeof(cGZPersistValueNode));
        node = next;
    }
}

// 0x9b3f30: the system service (id 0x56b906e, priority 1000000), the four locks, the two factory maps (node 0x10), the
// segment deque, the cache list (node 0xc), next instance 0xffff; then a basic cache strategy (0x34 bytes, the game's
// constructor 0x9b35f0) held by a local reference is appended to the cache list (0x8c1350, the list's push_back: AddRef,
// count, link at the back).
cGZPersistResourceManager::cGZPersistResourceManager()
    : rz::cRZSystemService(kServiceId, kPriority), mDefaultSegment(nullptr), mStrategies(NewStrategySentinel()),
      mStrategyCount(0), mNextInstance(0xffff), mNewKeyGroup(0)
{
    void *memory = ::operator new(cGZPersistCacheStrategyBasic::kObjectSize);
    cIGZPersistCacheStrategy *cache = cGZPersistCacheStrategyBasic::Construct(memory);
    cache->AddRef();
    auto *node = static_cast<cGZPersistValueNode *>(::operator new(sizeof(cGZPersistValueNode)));
    node->value = cache;
    cache->AddRef();
    ++mStrategyCount;
    cGZPersistValueNode *last = mStrategies->prev;
    node->next = mStrategies;
    node->prev = last;
    mStrategies->prev = node;
    last->next = node;
    cache->Release();
}

cIGZUnknown *__cdecl cGZPersistResourceManager::Create()
{
    return static_cast<cIGZPersistResourceManager *>(new cGZPersistResourceManager);
}

// 0x9b4120: the cache list (each strategy released, every node freed, then the sentinel) and the default segment
// released; the members and the system service then destroy themselves.
cGZPersistResourceManager::~cGZPersistResourceManager()
{
    ClearStrategyList();
    ::operator delete(mStrategies, sizeof(cGZPersistValueNode));
    if (mDefaultSegment) mDefaultSegment->Release();
}

bool cGZPersistResourceManager::QueryInterface(uint32_t riid, void **out)
{
    // `out` is not checked: kIID stores through it, so a null one faults in the original too.
    if (riid == kIID) {
        *out = this;
        AddRef(); // through this's own vtable
        return true;
    }
    // Everything else is the cRZSystemService QueryInterface of the face at +4 (a tail jump in the original).
    return qi::SystemServiceQueryInterface(static_cast<cIGZSystemService *>(this), nullptr, riid, out);
}

uint32_t cGZPersistResourceManager::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cGZPersistResourceManager::Release() { return rz::cRZSystemService::Release(); }

cGZRawBool cGZPersistResourceManager::GetResource(const cGZPersistResourceKey &key, uint32_t riid, void **out,
                                                  uint32_t loadFlags, uint32_t reserved)
{
    return GetResourceFromSegment(key, riid, out, loadFlags, reserved, nullptr);
}

cGZRawBool cGZPersistResourceManager::CacheResourceWithKey(const cGZPersistResourceKey &key, cIGZPersistResource *resource)
{
    resource->SetKey(key);
    return CacheResource(resource);
}

cGZRawBool cGZPersistResourceManager::FindFactoryForKey(const cGZPersistResourceKey &key, cIGZPersistResourceFactory **out)
{
    return FindFactoryByType(key.type, out);
}

uint32_t cGZPersistResourceManager::GetFactoryCount()
{
    Enter(mLockA);
    const uint32_t size = static_cast<uint32_t>(mFactories.size());
    Leave(mLockA);
    return size;
}

cIGZPersistResourceFactory *cGZPersistResourceManager::GetFactoryAt(uint32_t index)
{
    Enter(mLockA);
    cIGZPersistResourceFactory *factory = nullptr;
    if (index < mFactories.size()) factory = std::next(mFactories.begin(), index)->second;
    Leave(mLockA);
    return factory;
}

uint32_t cGZPersistResourceManager::GetSegmentCount()
{
    Enter(mLockB);
    const uint32_t count = static_cast<uint32_t>(mSegments.size());
    Leave(mLockB);
    return count;
}

cIGZPersistDBSegment *cGZPersistResourceManager::GetDefaultSegment()
{
    Enter(mLockB);
    cIGZPersistDBSegment *segment = mDefaultSegment;
    Leave(mLockB);
    return segment;
}

uint32_t cGZPersistResourceManager::FlushDefaultSegment()
{
    Enter(mLockB);
    if (mDefaultSegment) mDefaultSegment->Flush();
    return Leave(mLockB);
}

uint8_t cGZPersistResourceManager::IsResourceCached(const cGZPersistResourceKey &key)
{
    Enter(mLockC);
    uint8_t result = 0;
    for (cGZPersistValueNode *node = mStrategies->next; node != mStrategies && result == 0; node = node->next) {
        if (node->value->Contains(key)) result = 1;
    }
    Leave(mLockC);
    return result;
}

uint8_t cGZPersistResourceManager::OpenRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **record,
                                              uint32_t write)
{
    cIGZPersistDBSegment *segment = nullptr; // cleared first; slot 34 fills it in
    if (!FindSegmentWithKey(key, &segment)) return 0;
    const uint32_t mode = static_cast<uint8_t>(write) != 0 ? 3 : 1;
    const uint8_t result = segment->OpenRecord(key, record, mode);
    segment->Release();
    return result;
}

uint8_t cGZPersistResourceManager::CloseRecord(const cGZPersistResourceKey &, cIGZPersistDBRecord *const *record)
{
    const uint8_t result = (*record)->Close();
    (*record)->Release(); // the original reads the holder again
    return result;
}

uint8_t cGZPersistResourceManager::AddCacheStrategy(cIGZPersistCacheStrategy *cache)
{
    Enter(mLockC);
    cGZPersistValueNode *sentinel = mStrategies;
    for (cGZPersistValueNode *node = sentinel->next; node != sentinel; node = node->next) {
        if (node->value == cache) {
            Leave(mLockC);
            return 0;
        }
    }
    if (cache) cache->AddRef();
    if (mStrategyCount == 0x15555555u) throw std::length_error("list too long"); // ORIGINAL-BUG: the lock stays held on this throw
    cGZPersistValueNode *before = mStrategies->next;
    auto *node = static_cast<cGZPersistValueNode *>(::operator new(sizeof(cGZPersistValueNode)));
    node->value = cache;
    if (cache) cache->AddRef();
    ++mStrategyCount;
    cGZPersistValueNode *prev = before->prev;
    node->next = before;
    node->prev = prev;
    before->prev = node;
    prev->next = node;
    if (cache) cache->Release();
    Leave(mLockC);
    return 1;
}

uint8_t cGZPersistResourceManager::GetAutoPurge()
{
    Enter(mLockC);
    uint8_t result = 0;
    for (cGZPersistValueNode *node = mStrategies->next; node != mStrategies; node = node->next)
        result |= node->value->GetAutoPurge();
    Leave(mLockC);
    return result;
}

void cGZPersistResourceManager::SetAutoPurge(uint32_t on)
{
    Enter(mLockC);
    for (cGZPersistValueNode *node = mStrategies->next; node != mStrategies; node = node->next)
        node->value->SetAutoPurge(on);
    Leave(mLockC);
}

uint8_t cGZPersistResourceManager::AdvanceCacheGenerations()
{
    Enter(mLockC);
    uint8_t result = 0;
    for (cGZPersistValueNode *node = mStrategies->next; node != mStrategies; node = node->next)
        result |= node->value->AdvanceGeneration();
    Leave(mLockC);
    return result;
}

void cGZPersistResourceManager::SetDefaultSegment(cIGZPersistDBSegment *segment)
{
    Enter(mLockB);
    cIGZPersistDBSegment *old = mDefaultSegment;
    if (segment != old) {
        if (segment) segment->AddRef();
        mDefaultSegment = segment;
        if (old) old->Release();
    }
    Leave(mLockB);
}

uint8_t cGZPersistResourceManager::AddToCache(const cGZPersistResourceKey &key, cIGZPersistResource *resource)
{
    Enter(mLockC);
    uint8_t result = 0;
    for (cGZPersistValueNode *node = mStrategies->next; node != mStrategies && result == 0; node = node->next) {
        cIGZPersistCacheStrategy *cache = node->value;
        if (cache->IsKeyAccepted(key)) {
            cache->Add(key, resource);
            result = 1;
        }
    }
    Leave(mLockC);
    return result;
}

uint8_t cGZPersistResourceManager::CreateResource(const cGZPersistResourceKey &key, uint32_t riid, void **out,
                                                  uint32_t loadFlags, uint32_t reserved)
{
    cIGZPersistResourceFactory *factory = nullptr;
    if (!static_cast<uint8_t>(FindFactoryForKey(key, &factory))) return 0;
    const uint8_t result = factory->CreateInstanceByType(key.type, riid, out, loadFlags, reserved); // 0x9b61b0, ret 0x14
    factory->Release();
    return result;
}

uint8_t cGZPersistResourceManager::IdleCacheStrategies(uint32_t counter)
{
    Enter(mLockC);
    // The original starts from the low byte of its argument and ORs in every result.
    uint8_t result = static_cast<uint8_t>(counter);
    for (cGZPersistValueNode *node = mStrategies->next; node != mStrategies; node = node->next)
        result |= node->value->OnAccess(counter);
    Leave(mLockC);
    return result;
}

bool cGZPersistResourceManager::OnIdle(uint32_t counter)
{
    return IdleCacheStrategies(counter) != 0;
}

bool cGZPersistResourceManager::Shutdown()
{
    // The cache strategies: each one's Shutdown, then the list emptied, each strategy released with its node.
    Enter(mLockC);
    for (cGZPersistValueNode *node = mStrategies->next; node != mStrategies; node = node->next) node->value->Shutdown();
    ClearStrategyList();
    mStrategies->next = mStrategies;
    mStrategies->prev = mStrategies;
    mStrategyCount = 0;
    Leave(mLockC);

    // The factories: each released, then the factory map emptied (the type map keeps its entries).
    Enter(mLockA);
    for (const auto &entry : mFactories)
        if (entry.second) entry.second->Release();
    mFactories.clear();
    Leave(mLockA);

    // The segments: each closed, shut down and released; the deque emptied; then the default segment.
    Enter(mLockB);
    for (cIGZPersistDBSegment *segment : mSegments) {
        if (segment == nullptr) continue;
        segment->Close();
        segment->Shutdown();
        segment->Release();
    }
    mSegments.clear();
    if (mDefaultSegment) {
        // The original reads +0x84 again for every call.
        mDefaultSegment->Flush();
        mDefaultSegment->Close();
        mDefaultSegment->Shutdown();
        if (cIGZPersistDBSegment *segment = mDefaultSegment) {
            mDefaultSegment = nullptr;
            segment->Release();
        }
    }
    Leave(mLockB);
    return true;
}

uint8_t cGZPersistResourceManager::ForgetResource(const cGZPersistResourceKey &key)
{
    Enter(mLockC);
    uint8_t result = 0;
    // The loop only goes on while the result is 0, so a strategy whose removal answers 0 leaves it to the next.
    for (cGZPersistValueNode *node = mStrategies->next; node != mStrategies && result == 0; node = node->next) {
        cIGZPersistCacheStrategy *cache = node->value;
        if (cache->Contains(key)) result = cache->Remove(key);
    }
    Leave(mLockC);
    return result;
}

uint8_t cGZPersistResourceManager::SaveResources(const cGZPersistResourceKeyRange &keys, cIGZPersistDBSegment *segment)
{
    // end must not be below begin. Slot 13 is called for every one of them.
    const uint32_t count = static_cast<uint32_t>(keys.end - keys.begin);
    uint8_t all = 1;
    for (uint32_t i = 0; i < count; ++i) {
        if (SaveResource(keys.begin[i], segment) == 0) all = 0;
    }
    return all;
}

uint8_t cGZPersistResourceManager::TestForKey(const cGZPersistResourceKey &key)
{
    Enter(mLockB);
    uint8_t result = 0;
    for (uint32_t i = 0; i < mSegments.size() && result == 0; ++i) {
        if (mSegments[i]->TestForRecord(key)) result = 1;
    }
    Leave(mLockB);
    return result;
}

uint32_t cGZPersistResourceManager::GetCachedKeyList(cIGZPersistResourceKeyList *list, cIGZPersistResourceKeyFilter *filter)
{
    Enter(mLockC);
    uint32_t sum = 0;
    for (cGZPersistValueNode *node = mStrategies->next; node != mStrategies; node = node->next)
        sum += node->value->GetKeys(list, filter);
    Leave(mLockC);
    return sum;
}

uint32_t cGZPersistResourceManager::GetResourceKeyList(cIGZPersistResourceKeyList *list,
                                                       cIGZPersistResourceKeyFilter *filter)
{
    Enter(mLockB);
    uint32_t sum = 0;
    for (uint32_t i = 0; i < mSegments.size(); ++i) sum += mSegments[i]->GetResourceKeyList(list, filter);
    Leave(mLockB);
    return sum;
}

cGZRawBool cGZPersistResourceManager::FindFactory(cIGZPersistResource *resource, cIGZPersistResourceFactory **out)
{
    return FindFactoryByType(resource->GetType(), out);
}

uint8_t cGZPersistResourceManager::IsSegmentRegistered(cIGZPersistDBSegment *segment)
{
    Enter(mLockB);
    uint8_t found = 0;
    for (uint32_t i = 0; i < mSegments.size() && found == 0; ++i) {
        if (mSegments[i] == segment) found = 1;
    }
    Leave(mLockB);
    return found;
}

uint8_t cGZPersistResourceManager::FlushSegments()
{
    Enter(mLockB);
    // Every segment is flushed (no early stop); the flag only accumulates.
    uint8_t all = 1;
    for (uint32_t i = 0; i < mSegments.size(); ++i) {
        if (mSegments[i]->Flush() == 0) all = 0;
    }
    Leave(mLockB);
    return all;
}

uint8_t cGZPersistResourceManager::FindSegmentWithID(uint32_t segmentId, cIGZPersistDBSegment **out)
{
    Enter(mLockB);
    *out = nullptr;
    uint8_t found = 0;
    for (uint32_t i = 0; i < mSegments.size(); ++i) {
        cIGZPersistDBSegment *segment = mSegments[i];
        if (segment->GetSegmentID() == segmentId) {
            *out = segment;
            segment->AddRef();
            found = 1;
            break;
        }
    }
    Leave(mLockB);
    return found;
}

cIGZPersistDBSegment *cGZPersistResourceManager::GetSegmentAt(uint32_t index)
{
    Enter(mLockB);
    cIGZPersistDBSegment *segment = nullptr;
    if (index < mSegments.size()) segment = mSegments[index];
    Leave(mLockB);
    return segment;
}

cGZRawBool cGZPersistResourceManager::GetResourceFromSegment(const cGZPersistResourceKey &key, uint32_t riid, void **out,
                                                             uint32_t loadFlags, uint32_t reserved, cIGZPersistDBSegment *segment)
{
    if (FindCachedResource(key, riid, out)) return 1;

    void *raw = nullptr;
    const uint8_t loaded = LoadResource(key, kResourceInterfaceId, &raw, loadFlags, reserved, segment);
    auto *resource = static_cast<cIGZPersistResource *>(raw);
    uint8_t result = 0;
    if (loaded) {
        AddToCache(key, resource);
        result = resource->QueryInterface(riid, out);
    }
    // Released on both paths, but only when it is non-null.
    if (resource) resource->Release();
    return result;
}

uint8_t cGZPersistResourceManager::GetPrivateResource(const cGZPersistResourceKey &key, uint32_t riid, void **out,
                                                      uint32_t loadFlags, uint32_t reserved)
{
    void *raw = nullptr;
    if (!LoadResource(key, kResourceInterfaceId, &raw, loadFlags, reserved, nullptr)) return 0;
    auto *resource = static_cast<cIGZPersistResource *>(raw);
    const uint8_t result = resource->QueryInterface(riid, out);
    resource->Release();
    return result;
}

uint8_t cGZPersistResourceManager::FindSegmentWithKey(const cGZPersistResourceKey &key, cIGZPersistDBSegment **out)
{
    Enter(mLockB);
    *out = nullptr;
    uint8_t found = 0;
    for (uint32_t i = 0; i < mSegments.size(); ++i) {
        cIGZPersistDBSegment *segment = mSegments[i];
        if (segment->TestForRecord(key)) {
            *out = segment;
            segment->AddRef();
            found = 1;
            break;
        }
    }
    Leave(mLockB);
    return found;
}

uint32_t cGZPersistResourceManager::GetSegments(cIGZPersistDBSegment **out, uint32_t *count)
{
    // No lock here. The original returns the deque size in every case.
    const uint32_t size = static_cast<uint32_t>(mSegments.size());
    if (!out) return size;
    const uint32_t wanted = *count;
    if (wanted == 0) return size;
    *count = 0;
    // Unsigned minimum of the deque size and the wanted count.
    const uint32_t limit = size < wanted ? size : wanted;
    uint32_t copied = 0;
    while (copied < limit) {
        cIGZPersistDBSegment *segment = mSegments[copied];
        out[copied] = segment;
        segment->AddRef();
        ++copied;
        *count = copied;
    }
    return size;
}

uint8_t cGZPersistResourceManager::FindCachedResource(const cGZPersistResourceKey &key, uint32_t riid, void **out)
{
    Enter(mLockC);
    cIGZUnknown *resource = nullptr;
    uint8_t result = 0;
    for (cGZPersistValueNode *node = mStrategies->next; node != mStrategies;) {
        cIGZPersistCacheStrategy *cache = node->value;
        cache->AddRef();
        if (resource) {
            cIGZUnknown *previous = resource;
            resource = nullptr;
            previous->Release();
        }
        void *raw = nullptr;
        const bool found = cache->Get(key, &raw) != 0;
        resource = static_cast<cIGZUnknown *>(raw);
        if (found) {
            result = resource->QueryInterface(riid, out);
            cache->Release();
            break;
        }
        // The original reads the next node before releasing the strategy.
        cGZPersistValueNode *next = node->next;
        cache->Release();
        node = next;
    }
    Leave(mLockC);
    if (resource) resource->Release();
    return result;
}

uint8_t cGZPersistResourceManager::LoadResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags,
                                                uint32_t reserved, cIGZPersistDBSegment *segment)
{
    cIGZPersistResourceFactory *factory = nullptr;
    if (!static_cast<uint8_t>(FindFactoryForKey(key, &factory))) return 0;

    cIGZPersistDBSegment *source = segment;
    bool owned = false;
    bool ok = true;
    if (segment == nullptr) {
        ok = FindSegmentWithKey(key, &source) != 0;
        owned = ok;
    }
    uint8_t result = 0;
    if (ok) {
        result = LoadResourceFromSegment(key, factory, source, riid, out, loadFlags, reserved) != 0;
        if (owned) source->Release();
    }
    factory->Release();
    return result;
}

uint8_t cGZPersistResourceManager::LoadResourceFromSegment(const cGZPersistResourceKey &key,
                                                           cIGZPersistResourceFactory *factory,
                                                           cIGZPersistDBSegment *segment, uint32_t riid, void **out,
                                                           uint32_t loadFlags, uint32_t reserved)
{
    // `this` is not used: the original works on its arguments only.
    cIGZPersistDBRecord *record = nullptr;
    if (!segment->OpenRecord(key, &record, 1)) {
        if (record) {
            segment->AbortRecord(record);
            record->Release();
        }
        return 0;
    }

    void *raw = nullptr;
    // The factory takes the generated view of the record.
    if (!factory->CreateInstance(As<ifaces::cIGZPersistDBRecord>(record), kResourceInterfaceId, &raw, loadFlags, reserved)) {
        segment->AbortRecord(record);
        record->Release();
        return 0;
    }

    auto *resource = static_cast<cIGZPersistResource *>(raw);
    resource->SetKey(key);
    const uint8_t result = resource->QueryInterface(riid, out);
    segment->CloseRecord(record);
    resource->Release();
    record->Release();
    return result;
}

uint8_t cGZPersistResourceManager::CreateResourceWithNewKey(uint32_t type, uint32_t riid, void **out, uint32_t loadFlags,
                                                            uint32_t reserved)
{
    Enter(mLockC);
    // Lock D is entered twice: the instance is taken and bumped under the first hold, the group is read under the second.
    Enter(mLockD);
    const uint32_t instance = mNextInstance;
    mNextInstance = instance + 1;
    Leave(mLockD);
    Enter(mLockD);
    const uint32_t group = mNewKeyGroup;
    Leave(mLockD);

    const cGZPersistResourceKey key = {type, group, instance, 0};
    void *raw = nullptr;
    uint8_t result = 0;
    if (CreateResource(key, kResourceInterfaceId, &raw, loadFlags, reserved)) {
        auto *resource = static_cast<cIGZPersistResource *>(raw);
        resource->SetKey(key);
        if (resource->QueryInterface(riid, out)) {
            AddToCache(key, resource);
            result = 1;
        }
        resource->Release();
    }
    Leave(mLockC);
    return result;
}

cGZRawBool cGZPersistResourceManager::CacheResource(cIGZPersistResource *resource)
{
    if (!resource) return 0;
    Enter(mLockC);
    const cGZPersistResourceKey key = resource->GetKey();
    uint8_t result = IsResourceCached(key);
    if (!result) result = AddToCache(key, resource);
    Leave(mLockC);
    return result;
}

cGZRawBool cGZPersistResourceManager::AddSegment(cIGZPersistDBSegment *segment)
{
    return AddSegmentToFront(segment); // a tail jump in the original
}

uint8_t cGZPersistResourceManager::ForEachSegment(cGZPersistSegmentPredicate predicate, uint32_t context)
{
    // A null predicate or an empty deque leaves eax as the caller had it (undefined): 0 here.
    if (predicate == nullptr || mSegments.empty()) return 0;
    uint8_t answer = 0;
    for (uint32_t i = 0; i < mSegments.size(); ++i) {
        answer = predicate(mSegments[i], context);
        if (answer == 0) break;
    }
    return answer;
}

uint8_t cGZPersistResourceManager::RemoveCacheStrategy(cIGZPersistCacheStrategy *cache)
{
    Enter(mLockC);
    uint8_t result = 0;
    cGZPersistValueNode *sentinel = mStrategies;
    for (cGZPersistValueNode *node = sentinel->next; node != sentinel; node = node->next) {
        if (node->value == cache) {
            node->prev->next = node->next;
            node->next->prev = node->prev;
            --mStrategyCount;
            if (node->value) node->value->Release();
            ::operator delete(node, sizeof(cGZPersistValueNode));
            result = 1;
            break;
        }
    }
    Leave(mLockC);
    return result;
}

uint32_t cGZPersistResourceManager::GetCachedKeyListOfType(cIGZPersistResourceKeyList *list, uint32_t type)
{
    auto *filter = new cGZPersistResourceKeyFilterByType(type);
    filter->AddRef();
    const uint32_t count = GetCachedKeyList(list, filter);
    filter->Release();
    return count;
}

uint32_t cGZPersistResourceManager::GetResourceKeyListOfType(cIGZPersistResourceKeyList *list, uint32_t type)
{
    auto *filter = new cGZPersistResourceKeyFilterByType(type);
    filter->AddRef();
    const uint32_t count = GetResourceKeyList(list, filter);
    filter->Release();
    return count;
}

uint8_t cGZPersistResourceManager::SaveResource(const cGZPersistResourceKey &key, cIGZPersistDBSegment *segment)
{
    void *raw = nullptr;
    uint8_t result = 0;
    if (static_cast<uint8_t>(GetResource(key, kResourceInterfaceId, &raw, 0, 0))) {
        auto *resource = static_cast<cIGZPersistResource *>(raw);
        result = SaveResourceTo(resource, key, segment);
        resource->Release();
    }
    return result;
}

uint8_t cGZPersistResourceManager::GetNewResource(const cGZPersistResourceKey &key, uint32_t riid, void **out,
                                                  uint32_t loadFlags, uint32_t reserved)
{
    Enter(mLockC);
    void *raw = nullptr;
    uint8_t result = 0;
    if (CreateResource(key, kResourceInterfaceId, &raw, loadFlags, reserved)) {
        auto *resource = static_cast<cIGZPersistResource *>(raw);
        resource->SetKey(key);
        if (resource->QueryInterface(riid, out)) {
            result = 1;
            AddToCache(key, resource);
        }
        resource->Release();
    }
    Leave(mLockC);
    return result;
}

cGZRawBool cGZPersistResourceManager::FindFactoryByType(uint32_t type, cIGZPersistResourceFactory **out)
{
    Enter(mLockA);
    uint8_t found = 0;
    const auto typeEntry = mTypes.find(type);
    if (typeEntry != mTypes.end()) {
        const auto factory = mFactories.find(typeEntry->second);
        if (factory != mFactories.end()) {
            *out = factory->second;
            (*out)->AddRef();
            found = 1;
        }
    }
    Leave(mLockA);
    return found;
}

cGZRawBool cGZPersistResourceManager::AddSegmentToFront(cIGZPersistDBSegment *segment)
{
    Enter(mLockB);
    segment->AddRef();
    RemoveSegment(segment);
    mSegments.push_front(segment);
    Leave(mLockB);
    return 1;
}

uint8_t cGZPersistResourceManager::AddSegmentToBack(cIGZPersistDBSegment *segment)
{
    Enter(mLockB);
    segment->AddRef();
    RemoveSegment(segment);
    mSegments.push_back(segment);
    Leave(mLockB);
    return 1;
}

uint8_t cGZPersistResourceManager::RemoveSegment(cIGZPersistDBSegment *segment)
{
    Enter(mLockB);
    uint8_t removed = 0;
    for (auto it = mSegments.begin(); it != mSegments.end(); ++it) {
        cIGZPersistDBSegment *element = *it;
        if (element == segment) {
            element->Release();
            mSegments.erase(it, it + 1);
            removed = 1;
            break;
        }
    }
    Leave(mLockB);
    return removed;
}

uint8_t cGZPersistResourceManager::SaveResourceTo(cIGZPersistResource *resource, const cGZPersistResourceKey &key,
                                                  cIGZPersistDBSegment *segment)
{
    cIGZPersistDBRecord *record = nullptr;
    cIGZPersistResourceFactory *factory = nullptr;
    bool ok;
    if (segment->TestForRecord(resource->GetKey())) {
        // An existing record is reopened for writing and emptied.
        ok = segment->OpenRecord(resource->GetKey(), &record, 3);
        if (ok) record->SetSize(0);
    } else {
        ok = segment->CreateNewRecord(key, &record);
    }
    if (ok) {
        ok = false;
        if (static_cast<uint8_t>(FindFactory(resource, &factory))) {
            if (factory->Write(resource, record) && segment->CloseRecord(record)) {
                record->Release();
                record = nullptr;
                ok = true;
            }
            factory->Release();
        }
    }
    // A record still held here was not written: abort it.
    if (record) {
        segment->AbortRecord(record);
        record->Release();
    }
    return ok;
}

uint8_t cGZPersistResourceManager::RegisterFactory(uint32_t factoryId, uint32_t type, cIGZPersistResourceFactory *factory)
{
    uint8_t registered = 0;
    if (factory) {
        factory->AddRef();
    } else if (cIGZCOM *framework = GZCOM()) {
        void *raw = nullptr;
        framework->GetClassObject(factoryId, kFactoryInterfaceId, &raw);
        factory = static_cast<cIGZPersistResourceFactory *>(raw);
    }
    if (factory) {
        Enter(mLockA);
        // Both inserts (the game's instantiations 0x9b3cf0 and 0x314ec0) are the library's multimap insert.
        mFactories.insert({factoryId, factory});
        mTypes.insert({type, factoryId});
        registered = 1;
        Leave(mLockA);
    }
    return registered;
}

uint8_t cGZPersistResourceManager::UnregisterFactory(uint32_t factoryId)
{
    Enter(mLockA);
    uint8_t removed = 0;
    for (auto it = mFactories.find(factoryId); it != mFactories.end(); it = mFactories.find(factoryId)) {
        removed = 1;
        it->second->Release();
        mFactories.erase(it);
    }
    // Every type that maps to this factory goes too.
    for (auto it = mTypes.begin(); it != mTypes.end();) {
        if (it->second == factoryId) it = mTypes.erase(it);
        else ++it;
    }
    Leave(mLockA);
    return removed;
}

// The hook entry points.

cGZPersistResourceManager *__fastcall cGZPersistResourceManagerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cGZPersistResourceManager;
}

void __fastcall cGZPersistResourceManagerAdapters::Destruct(cGZPersistResourceManager *self, void *)
{
    self->cGZPersistResourceManager::~cGZPersistResourceManager();
}

[[msvc::forceinline_calls]] bool __fastcall cGZPersistResourceManagerAdapters::QueryInterface(cGZPersistResourceManager *self,
                                                                                              void *, uint32_t riid,
                                                                                              void **out)
{
    return self->cGZPersistResourceManager::QueryInterface(riid, out);
}

uint8_t __fastcall cGZPersistResourceManagerAdapters::Shutdown(cIGZSystemService *face, void *)
{
    return static_cast<cGZPersistResourceManager *>(face)->cGZPersistResourceManager::Shutdown();
}

uint8_t __fastcall cGZPersistResourceManagerAdapters::OnIdle(cIGZSystemService *face, void *, uint32_t counter)
{
    return static_cast<cGZPersistResourceManager *>(face)->IdleCacheStrategies(counter);
}

[[msvc::forceinline_calls]] cGZRawBool __fastcall cGZPersistResourceManagerAdapters::GetResource(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved)
{
    return self->cGZPersistResourceManager::GetResource(key, riid, out, loadFlags, reserved);
}

[[msvc::forceinline_calls]] cGZRawBool __fastcall cGZPersistResourceManagerAdapters::GetResourceFromSegment(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved, cIGZPersistDBSegment *segment)
{
    return self->cGZPersistResourceManager::GetResourceFromSegment(key, riid, out, loadFlags, reserved, segment);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::GetPrivateResource(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved)
{
    return self->cGZPersistResourceManager::GetPrivateResource(key, riid, out, loadFlags, reserved);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::CreateResourceWithNewKey(cGZPersistResourceManager *self, void *, uint32_t type, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved)
{
    return self->cGZPersistResourceManager::CreateResourceWithNewKey(type, riid, out, loadFlags, reserved);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::GetNewResource(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved)
{
    return self->cGZPersistResourceManager::GetNewResource(key, riid, out, loadFlags, reserved);
}

[[msvc::forceinline_calls]] cGZRawBool __fastcall cGZPersistResourceManagerAdapters::CacheResource(cGZPersistResourceManager *self, void *, cIGZPersistResource *resource)
{
    return self->cGZPersistResourceManager::CacheResource(resource);
}

[[msvc::forceinline_calls]] cGZRawBool __fastcall cGZPersistResourceManagerAdapters::CacheResourceWithKey(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key, cIGZPersistResource *resource)
{
    return self->cGZPersistResourceManager::CacheResourceWithKey(key, resource);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::ForgetResource(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key)
{
    return self->cGZPersistResourceManager::ForgetResource(key);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::IsResourceCached(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key)
{
    return self->cGZPersistResourceManager::IsResourceCached(key);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::SaveResources(cGZPersistResourceManager *self, void *, const cGZPersistResourceKeyRange &keys, cIGZPersistDBSegment *segment)
{
    return self->cGZPersistResourceManager::SaveResources(keys, segment);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::SaveResource(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key, cIGZPersistDBSegment *segment)
{
    return self->cGZPersistResourceManager::SaveResource(key, segment);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::SaveResourceTo(cGZPersistResourceManager *self, void *, cIGZPersistResource *resource, const cGZPersistResourceKey &key, cIGZPersistDBSegment *segment)
{
    return self->cGZPersistResourceManager::SaveResourceTo(resource, key, segment);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::TestForKey(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key)
{
    return self->cGZPersistResourceManager::TestForKey(key);
}

[[msvc::forceinline_calls]] uint32_t __fastcall cGZPersistResourceManagerAdapters::GetCachedKeyList(cGZPersistResourceManager *self, void *, cIGZPersistResourceKeyList *list, cIGZPersistResourceKeyFilter *filter)
{
    return self->cGZPersistResourceManager::GetCachedKeyList(list, filter);
}

[[msvc::forceinline_calls]] uint32_t __fastcall cGZPersistResourceManagerAdapters::GetCachedKeyListOfType(cGZPersistResourceManager *self, void *, cIGZPersistResourceKeyList *list, uint32_t type)
{
    return self->cGZPersistResourceManager::GetCachedKeyListOfType(list, type);
}

[[msvc::forceinline_calls]] uint32_t __fastcall cGZPersistResourceManagerAdapters::GetResourceKeyList(cGZPersistResourceManager *self, void *, cIGZPersistResourceKeyList *list, cIGZPersistResourceKeyFilter *filter)
{
    return self->cGZPersistResourceManager::GetResourceKeyList(list, filter);
}

[[msvc::forceinline_calls]] uint32_t __fastcall cGZPersistResourceManagerAdapters::GetResourceKeyListOfType(cGZPersistResourceManager *self, void *, cIGZPersistResourceKeyList *list, uint32_t type)
{
    return self->cGZPersistResourceManager::GetResourceKeyListOfType(list, type);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::RegisterFactory(cGZPersistResourceManager *self, void *, uint32_t factoryId, uint32_t type, cIGZPersistResourceFactory *factory)
{
    return self->cGZPersistResourceManager::RegisterFactory(factoryId, type, factory);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::UnregisterFactory(cGZPersistResourceManager *self, void *, uint32_t factoryId)
{
    return self->cGZPersistResourceManager::UnregisterFactory(factoryId);
}

[[msvc::forceinline_calls]] cGZRawBool __fastcall cGZPersistResourceManagerAdapters::FindFactoryByType(cGZPersistResourceManager *self, void *, uint32_t type, cIGZPersistResourceFactory **out)
{
    return self->cGZPersistResourceManager::FindFactoryByType(type, out);
}

[[msvc::forceinline_calls]] cGZRawBool __fastcall cGZPersistResourceManagerAdapters::FindFactoryForKey(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key, cIGZPersistResourceFactory **out)
{
    return self->cGZPersistResourceManager::FindFactoryForKey(key, out);
}

[[msvc::forceinline_calls]] cGZRawBool __fastcall cGZPersistResourceManagerAdapters::FindFactory(cGZPersistResourceManager *self, void *, cIGZPersistResource *resource, cIGZPersistResourceFactory **out)
{
    return self->cGZPersistResourceManager::FindFactory(resource, out);
}

[[msvc::forceinline_calls]] uint32_t __fastcall cGZPersistResourceManagerAdapters::GetFactoryCount(cGZPersistResourceManager *self, void *)
{
    return self->cGZPersistResourceManager::GetFactoryCount();
}

[[msvc::forceinline_calls]] cIGZPersistResourceFactory *__fastcall cGZPersistResourceManagerAdapters::GetFactoryAt(cGZPersistResourceManager *self, void *, uint32_t index)
{
    return self->cGZPersistResourceManager::GetFactoryAt(index);
}

[[msvc::forceinline_calls]] cGZRawBool __fastcall cGZPersistResourceManagerAdapters::AddSegment(cGZPersistResourceManager *self, void *, cIGZPersistDBSegment *segment)
{
    return self->cGZPersistResourceManager::AddSegment(segment);
}

[[msvc::forceinline_calls]] cGZRawBool __fastcall cGZPersistResourceManagerAdapters::AddSegmentToFront(cGZPersistResourceManager *self, void *, cIGZPersistDBSegment *segment)
{
    return self->cGZPersistResourceManager::AddSegmentToFront(segment);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::AddSegmentToBack(cGZPersistResourceManager *self, void *, cIGZPersistDBSegment *segment)
{
    return self->cGZPersistResourceManager::AddSegmentToBack(segment);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::RemoveSegment(cGZPersistResourceManager *self, void *, cIGZPersistDBSegment *segment)
{
    return self->cGZPersistResourceManager::RemoveSegment(segment);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::IsSegmentRegistered(cGZPersistResourceManager *self, void *, cIGZPersistDBSegment *segment)
{
    return self->cGZPersistResourceManager::IsSegmentRegistered(segment);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::FlushSegments(cGZPersistResourceManager *self, void *)
{
    return self->cGZPersistResourceManager::FlushSegments();
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::FindSegmentWithID(cGZPersistResourceManager *self, void *, uint32_t segmentId, cIGZPersistDBSegment **out)
{
    return self->cGZPersistResourceManager::FindSegmentWithID(segmentId, out);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::FindSegmentWithKey(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key, cIGZPersistDBSegment **out)
{
    return self->cGZPersistResourceManager::FindSegmentWithKey(key, out);
}

[[msvc::forceinline_calls]] uint32_t __fastcall cGZPersistResourceManagerAdapters::GetSegmentCount(cGZPersistResourceManager *self, void *)
{
    return self->cGZPersistResourceManager::GetSegmentCount();
}

[[msvc::forceinline_calls]] cIGZPersistDBSegment *__fastcall cGZPersistResourceManagerAdapters::GetSegmentAt(cGZPersistResourceManager *self, void *, uint32_t index)
{
    return self->cGZPersistResourceManager::GetSegmentAt(index);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::ForEachSegment(cGZPersistResourceManager *self, void *, cGZPersistSegmentPredicate predicate, uint32_t context)
{
    return self->cGZPersistResourceManager::ForEachSegment(predicate, context);
}

[[msvc::forceinline_calls]] uint32_t __fastcall cGZPersistResourceManagerAdapters::GetSegments(cGZPersistResourceManager *self, void *, cIGZPersistDBSegment **out, uint32_t *count)
{
    return self->cGZPersistResourceManager::GetSegments(out, count);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::OpenRecord(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key, cIGZPersistDBRecord **record, uint32_t write)
{
    return self->cGZPersistResourceManager::OpenRecord(key, record, write);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::CloseRecord(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key, cIGZPersistDBRecord *const *record)
{
    return self->cGZPersistResourceManager::CloseRecord(key, record);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::AddCacheStrategy(cGZPersistResourceManager *self, void *, cIGZPersistCacheStrategy *cache)
{
    return self->cGZPersistResourceManager::AddCacheStrategy(cache);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::RemoveCacheStrategy(cGZPersistResourceManager *self, void *, cIGZPersistCacheStrategy *cache)
{
    return self->cGZPersistResourceManager::RemoveCacheStrategy(cache);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::GetAutoPurge(cGZPersistResourceManager *self, void *)
{
    return self->cGZPersistResourceManager::GetAutoPurge();
}

[[msvc::forceinline_calls]] void __fastcall cGZPersistResourceManagerAdapters::SetAutoPurge(cGZPersistResourceManager *self, void *, uint32_t on)
{
    self->cGZPersistResourceManager::SetAutoPurge(on);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::AdvanceCacheGenerations(cGZPersistResourceManager *self, void *)
{
    return self->cGZPersistResourceManager::AdvanceCacheGenerations();
}

[[msvc::forceinline_calls]] void __fastcall cGZPersistResourceManagerAdapters::SetDefaultSegment(cGZPersistResourceManager *self, void *, cIGZPersistDBSegment *segment)
{
    self->cGZPersistResourceManager::SetDefaultSegment(segment);
}

[[msvc::forceinline_calls]] cIGZPersistDBSegment *__fastcall cGZPersistResourceManagerAdapters::GetDefaultSegment(cGZPersistResourceManager *self, void *)
{
    return self->cGZPersistResourceManager::GetDefaultSegment();
}

[[msvc::forceinline_calls]] uint32_t __fastcall cGZPersistResourceManagerAdapters::FlushDefaultSegment(cGZPersistResourceManager *self, void *)
{
    return self->cGZPersistResourceManager::FlushDefaultSegment();
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::FindCachedResource(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key, uint32_t riid, void **out)
{
    return self->cGZPersistResourceManager::FindCachedResource(key, riid, out);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::AddToCache(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key, cIGZPersistResource *resource)
{
    return self->cGZPersistResourceManager::AddToCache(key, resource);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::CreateResource(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved)
{
    return self->cGZPersistResourceManager::CreateResource(key, riid, out, loadFlags, reserved);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::LoadResource(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved, cIGZPersistDBSegment *segment)
{
    return self->cGZPersistResourceManager::LoadResource(key, riid, out, loadFlags, reserved, segment);
}

[[msvc::forceinline_calls]] uint8_t __fastcall cGZPersistResourceManagerAdapters::LoadResourceFromSegment(cGZPersistResourceManager *self, void *, const cGZPersistResourceKey &key, cIGZPersistResourceFactory *factory, cIGZPersistDBSegment *segment, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved)
{
    return self->cGZPersistResourceManager::LoadResourceFromSegment(key, factory, segment, riid, out, loadFlags, reserved);
}
