#include "sg/cSceneDBAnimSystem.h"

#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "numerics/PerlinNoise.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cChannelStrategyQ.h"
#include "sg/cSceneGraphFactory.h"
#include "sg/cSceneGraphSystem.h"

#include <cstring>
#include <new>
#include <tuple>
#include <utility>

namespace nGZSceneDBAnim {

namespace {

// The scene graph classes this system registers with the scene graph's factory (Init). Each id is the return value of
// a 6-byte getter in the image (mov eax, id; ret), named after the class it belongs to where known.
constexpr uint32_t kRegisteredClasses[] = {
    0xfb00791d, // getter 0xa0f4c0
    0xfb00791e, // getter 0xa11230
    0x499743e5, // getter 0xa1bc90
    0x4d51f042, // getter 0xa1d520
};

constexpr uint32_t kPerlinNoiseClassId = 0x9d332114;

// The resource map's insert (0x9d9af0): the node is built first (its resource counted), then the key looked up; for a key
// already present the new node is destroyed (the resource released) and freed, and the map keeps its entry.
void InsertResource(cSceneDBAnimSystem::ResourceMap &map, const std::pair<AnimKey, fx::CountedRef<cIAnimResource>> &entry)
{
    map.emplace(std::piecewise_construct, std::forward_as_tuple(entry.first), std::forward_as_tuple(entry.second));
}

// The image's return sites of the two seeding calls in the constructor: seed control keys a -1 seed by them.
constexpr uint32_t kConstructSeedSite = 0x9da01e;
constexpr uint32_t kSeedSite = 0x9da24b;

} // namespace

PredictiveHistory cSceneDBAnimSystem::sEmptyHistory;

// 0x9d9f90. The members are built in order (the vectors, the generator seeded with -1, the counters, the two maps),
// then the statistics are zeroed, the generator is seeded with -1 a second time and the shared empty history is cleared.
cSceneDBAnimSystem::cSceneDBAnimSystem() : rz::cRZSystemService(kServiceId, kPriority)
{
    mRandom.ConstructAt(UINT32_MAX, kConstructSeedSite);
    mUnused44[0] = mUnused44[1] = mUnused44[2] = 0;
    // Seed(-1) again; seed control replaces the clock reading keyed by the original's site, as for the original's call.
    mRandom.Seed(gRZRandomClockSeedOverride ? gRZRandomClockSeedOverride(0, kSeedSite) : UINT32_MAX);
    sEmptyHistory = PredictiveHistory{};
}

// 0x9da500: the members, in reverse (the maps release their resources, the vectors their timers and managers).
cSceneDBAnimSystem::~cSceneDBAnimSystem() noexcept = default;

// 0x9dae50: the scene-db director's creator for class 0x5afeed72.
cSceneDBAnimSystem *__cdecl cSceneDBAnimSystem::Create() { return new (std::nothrow) cSceneDBAnimSystem; }

// 0x9db320: the class id and the interface's iid give the primary face (counted), anything else the service's.
bool cSceneDBAnimSystem::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == kClassId || riid == cISceneDBAnimSystem::kIid) {
        *ppv = static_cast<cISceneDBAnimSystem *>(this);
        AddRef();
        return true;
    }
    return rz::cRZSystemService::QueryInterface(riid, ppv);
}

uint32_t cSceneDBAnimSystem::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cSceneDBAnimSystem::Release() { return rz::cRZSystemService::Release(); }

// 0x9daf20: registers four classes with the scene graph's factory, taking the scene graph service each time.
bool cSceneDBAnimSystem::Init()
{
    for (uint32_t classId : kRegisteredClasses) {
        fx::CountedRef<nGZSceneGraph::cISceneGraphSystem> sceneGraph;
        if (cIGZFrameWork *framework = RZFramework()) {
            framework->GetSystemService(nGZSceneGraph::cSceneGraphSystem::kServiceId, nGZSceneGraph::cISceneGraphSystem::kIid,
                                        reinterpret_cast<void **>(sceneGraph.Address()));
        }
        // ORIGINAL-BUG: no check that the scene graph service exists (it always does once the game has started).
        sceneGraph->GetFactory()->RegisterClass(classId);
    }
    return true;
}

// 0x9dba40: drops every resource and the predictive history, then detaches and removes the managers (with their
// timers) and stops and removes the remaining timers, and releases the noise object.
bool cSceneDBAnimSystem::Shutdown()
{
    FlushCached();
    FlushResident();
    ClearPredictive();
    while (ManagerCount() > 0) {
        GetManagerAt(0)->Detach();
        RemoveManagerAt(0, true);
    }
    while (TimerCount() > 0) {
        GetTimerAt(0)->Stop();
        RemoveTimerAt(0);
    }
    mPerlin.Reset();
    return true;
}

// Timers and managers

cIAnimTimer *cSceneDBAnimSystem::GetTimer(int32_t index) { return mTimers[index].Get(); }
cIAnimTimer *cSceneDBAnimSystem::GetTimerAt(int32_t index) { return mTimers[index].Get(); }

void cSceneDBAnimSystem::AddTimer(cIAnimTimer *timer)
{
    fx::CountedRef<cIAnimTimer> held(timer);
    mTimers.push_back(held);
}

void cSceneDBAnimSystem::RemoveTimerAt(int32_t index) { mTimers.erase(mTimers.begin() + index); }

cIAnimManager *cSceneDBAnimSystem::GetManager(int32_t index) { return mManagers[index].Get(); }
cIAnimManager *cSceneDBAnimSystem::GetManagerAt(int32_t index) { return mManagers[index].Get(); }

// 0x9dabf0: the first manager kept by `node` (its owner, as cIAnimManager slot 13 answers; lane 261124q).
cIAnimManager *cSceneDBAnimSystem::FindManager(nGZSceneGraph::cISceneNode *node)
{
    for (int32_t i = 0; i < ManagerCount(); ++i) {
        if (GetManagerAt(i)->GetSceneNode() == node) return GetManagerAt(i);
    }
    return nullptr;
}

void cSceneDBAnimSystem::AddManager(cIAnimManager *manager)
{
    fx::CountedRef<cIAnimManager> held(manager);
    mManagers.push_back(held);
}

// 0x9db3a0: removes a manager; with dropTimer, also takes its timer from it and removes that timer from the system when
// no other listener is left on it.
void cSceneDBAnimSystem::RemoveManagerAt(int32_t index, bool dropTimer)
{
    fx::CountedRef<cIAnimManager> manager(GetManagerAt(index));
    fx::CountedRef<cIAnimTimer> timer;
    if (dropTimer) timer.Assign(manager->Timer());
    mManagers.erase(mManagers.begin() + index);
    if (dropTimer && timer.Get()) {
        manager->SetTimer(nullptr);
        if (timer->ListenerCount() == 0) {
            int32_t timerIndex = IndexOfTimer(timer.Get());
            if (timerIndex != -1) RemoveTimerAt(timerIndex);
        }
    }
}

// 0x9dba00: the channel strategy singleton's mode.
void cSceneDBAnimSystem::SetChannelStrategyMode(uint8_t mode)
{
    static_cast<cChannelStrategyQ *>(cChannelStrategyQ::Instance())->mMode = mode;
}

// Resources. Each resource links into one list through its own words: Held (slot 60) is the next, newer-to-older,
// and PreviousLink (slot 61) the previous; flag bit 1 marks a resident resource, bit 0 a cached one.

// 0x9da9e0: makes a resource resident (first in the resident list), replacing any resource of the same key and name.
void cSceneDBAnimSystem::AddResident(cIAnimResource *resource)
{
    if (resource->FlagBit1()) return;
    fx::CountedRef<cIAnimResource> held(resource);
    fx::CountedRef<cIAnimResource> found;
    AnimKey key;
    const char *name = resource->GetName();
    resource->InstanceAndResource(&key.mInstance);
    // ORIGINAL-BUG: a key held under another name, or by AddKey with no resource, finds a null resource and
    // RemoveResource dereferences it.
    if (FindResource(&key, name, found.Address())) RemoveResource(found.Get());
    if (resource->FlagBit0()) RemoveResource(resource);
    resource->SetHeld(mResidentHead.Get());
    resource->SetPreviousLink(nullptr);
    if (!mResidentHead.Get()) {
        mResidentTail = resource;
    } else {
        mResidentHead->SetPreviousLink(resource);
    }
    mResidentHead.Assign(resource);
    mResidentBytes += resource->SizeKB();
    ++mResidentCount;
    resource->SetFlagBits(1, 1);
    const fx::CountedRef<cIAnimResource> mapped(resource);
    const std::pair<AnimKey, fx::CountedRef<cIAnimResource>> entry(key, mapped);
    InsertResource(mResources, entry);
}

// 0x9da930: a key with no resource yet, unless the key is already there.
void cSceneDBAnimSystem::AddKey(const AnimKey *key)
{
    fx::CountedRef<cIAnimResource> found;
    if (!FindResource(key, nullptr, found.Address())) {
        InsertResource(mResources, std::make_pair(*key, fx::CountedRef<cIAnimResource>()));
    }
}

// 0x9dbb00: a cached resource moves to the front of the cached list; a new one goes there and is mapped, and the least
// recently used ones are dropped while the cache is over its limit. Resident resources are left alone.
void cSceneDBAnimSystem::AddCached(cIAnimResource *resource, uint32_t)
{
    if (resource->FlagBit1()) return;
    if (resource->FlagBit0()) {
        fx::CountedRef<cIAnimResource> held(resource);
        auto *next = static_cast<cIAnimResource *>(resource->Held());
        auto *previous = resource->PreviousLink();
        if (mCachedHead.Get() == resource) {
            mCachedHead.Assign(next);
        } else {
            previous->SetHeld(next);
        }
        if (mCachedTail == resource) {
            mCachedTail = previous;
        } else {
            next->SetPreviousLink(previous);
        }
        resource->SetHeld(mCachedHead.Get());
        resource->SetPreviousLink(nullptr);
        if (!mCachedHead.Get()) {
            mCachedTail = resource;
        } else {
            mCachedHead->SetPreviousLink(resource);
        }
        mCachedHead.Assign(resource);
        return;
    }
    resource->SetHeld(mCachedHead.Get());
    resource->SetPreviousLink(nullptr);
    if (!mCachedHead.Get()) {
        mCachedTail = resource;
    } else {
        mCachedHead->SetPreviousLink(resource);
    }
    mCachedHead.Assign(resource);
    mCachedBytes += resource->SizeKB();
    ++mCachedCount;
    resource->SetFlagBits(1, 0);
    AnimKey key;
    resource->InstanceAndResource(&key.mInstance);
    {
        const fx::CountedRef<cIAnimResource> held(resource);
        const std::pair<AnimKey, fx::CountedRef<cIAnimResource>> entry(key, held);
        InsertResource(mResources, entry);
    }
    if (mCacheLimit < mCachedBytes) {
        do {
            RemoveResource(mCachedTail);
        } while (mCacheLimit < mCachedBytes);
    }
}

// 0x9db610: unlinks a resource from its list (resident or cached; neither when it is in no list), clears its flags and
// unmaps its key.
void cSceneDBAnimSystem::RemoveResource(cIAnimResource *resource)
{
    fx::CountedRef<cIAnimResource> held(resource);
    auto *next = static_cast<cIAnimResource *>(resource->Held());
    auto *previous = resource->PreviousLink();
    if (!resource->FlagBit0()) {
        if (resource->FlagBit1()) {
            if (mResidentHead.Get() == resource) {
                mResidentHead.Assign(next);
            } else {
                previous->SetHeld(next);
            }
            if (mResidentTail == resource) {
                mResidentTail = previous;
            } else {
                next->SetPreviousLink(previous);
            }
            resource->SetHeld(nullptr);
            resource->SetPreviousLink(nullptr);
            mResidentBytes -= resource->SizeKB();
            --mResidentCount;
        }
    } else {
        if (mCachedHead.Get() == resource) {
            mCachedHead.Assign(next);
        } else {
            previous->SetHeld(next);
        }
        if (mCachedTail == resource) {
            mCachedTail = previous;
        } else {
            next->SetPreviousLink(previous);
        }
        resource->SetHeld(nullptr);
        resource->SetPreviousLink(nullptr);
        mCachedBytes -= resource->SizeKB();
        --mCachedCount;
    }
    resource->SetFlagBits(0, 0);
    AnimKey key;
    resource->InstanceAndResource(&key.mInstance);
    mResources.erase(key);
}

// 0x9dac50: whether the key is mapped; *out is its resource, counted, or null when it has none or (given a name) its
// name differs, compared without case.
bool cSceneDBAnimSystem::FindResource(const AnimKey *key, const char *name, cIAnimResource **out)
{
    auto it = mResources.find(*key);
    if (it == mResources.end()) {
        *out = nullptr;
        return false;
    }
    cIAnimResource *resource = it->second.Get();
    *out = resource;
    if (resource && name && _stricmp(name, resource->GetName()) != 0) {
        *out = nullptr;
        return true;
    }
    if (resource) resource->AddRef();
    return true;
}

cIAnimResource *cSceneDBAnimSystem::CachedHead() { return mCachedHead.Get(); }
cIAnimResource *cSceneDBAnimSystem::CachedTail() { return mCachedTail; }

// 0x9dba10: the first test is against the argument, the loop's against the stored limit.
void cSceneDBAnimSystem::SetCacheLimit(uint32_t limitKB)
{
    mCacheLimit = limitKB;
    if (mCachedBytes > limitKB) {
        do {
            RemoveResource(mCachedTail);
        } while (mCachedBytes > mCacheLimit);
    }
}

// 0x9dada0
void cSceneDBAnimSystem::FlushCached()
{
    while (mCachedBytes > 0) RemoveResource(mCachedTail);
}

// 0x9dadd0
void cSceneDBAnimSystem::FlushResident()
{
    while (mResidentBytes > 0) RemoveResource(mResidentTail);
}

// Predictive history

// 0x9da770: records that next followed key. A new key's history starts with next; otherwise next moves to the front
// (shifting the entries before it), and when it was in none of the first seven the eighth drops out (counted as an
// eviction when it was set).
void cSceneDBAnimSystem::RecordPredictive(const AnimKey *key, const AnimKey *next, uint32_t, uint32_t)
{
    ++mLookups;
    auto it = mPredictive.find(*key);
    if (it == mPredictive.end()) {
        it = mPredictive.insert(std::make_pair(*key, sEmptyHistory)).first;
        it->second.mEntries[0] = *next;
        return;
    }
    AnimKey *entries = it->second.mEntries;
    AnimKeyEqual equal;
    if (equal(entries[0], *next)) return;
    // The entry next replaces: its own place among entries 1..6, else the last, whose key drops out.
    int32_t at = 1;
    while (at < PredictiveHistory::kSize - 1 && !equal(entries[at], *next)) ++at;
    uint32_t evicted = at == PredictiveHistory::kSize - 1 ? entries[at].mInstance : 0;
    for (int32_t i = at; i > 0; --i) entries[i] = entries[i - 1];
    entries[0] = *next;
    if (evicted != 0) ++mEvictions;
}

void cSceneDBAnimSystem::ErasePredictive(const AnimKey *key) { mPredictive.erase(*key); }
void cSceneDBAnimSystem::ClearPredictive() { mPredictive.clear(); }

// 0x9db870
void cSceneDBAnimSystem::ResetPredictiveStats()
{
    mLookups = 0;
    mEvictions = 0;
}

// 0x9db090: reads a predictive map written by Write (or an older version-1 one, whose keys are single words and are
// skipped), recording each stored entry after its key in turn. The magic word and the name string are not checked.
bool cSceneDBAnimSystem::Read(ifaces::cIGZIStream *stream)
{
    uint32_t magic = 0; // stream locals start at 0 (uninitialised in the original): a silent stream reads no entries
    uint32_t version = 0;
    stream->GetUint32(&magic);
    stream->GetUint32(&version);
    cRZString name;
    stream->GetGZStr(&name);
    int32_t count = 0;
    int32_t perKey = 0;
    stream->GetSint32(&count);
    stream->GetSint32(&perKey);
    AnimKey keys[2] = {};
    if (version < 2) {
        for (int32_t i = 0; i < count; ++i) {
            stream->GetUint32(&keys[0].mInstance);
            for (int32_t j = 0; j < perKey; ++j) stream->GetUint32(&keys[1].mInstance);
        }
    } else {
        for (int32_t i = 0; i < count; ++i) {
            stream->GetUint32(&keys[0].mInstance);
            stream->GetUint32(&keys[0].mResource);
            for (int32_t j = 0; j < perKey; ++j) {
                stream->GetUint32(&keys[1].mInstance);
                stream->GetUint32(&keys[1].mResource);
                RecordPredictive(&keys[0], &keys[1], 0, 0);
            }
        }
    }
    return true;
}

// 0x9db890: the magic word, version 2, the map's name, the key count and eight entries per key; each key is followed by
// its entries oldest first, so Read records them back in the same order.
bool cSceneDBAnimSystem::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(kStreamMagic);
    stream->SetUint32(kStreamVersion);
    cRZString name("cSceneDBAnimSystem_PredictiveMap");
    stream->SetGZStr(&name);
    stream->SetSint32(static_cast<int32_t>(mPredictive.size()));
    stream->SetSint32(PredictiveHistory::kSize);
    for (const auto &entry : mPredictive) {
        stream->SetUint32(entry.first.mInstance);
        stream->SetUint32(entry.first.mResource);
        for (int32_t i = PredictiveHistory::kSize - 1; i >= 0; --i) {
            stream->SetUint32(entry.second.mEntries[i].mInstance);
            stream->SetUint32(entry.second.mEntries[i].mResource);
        }
    }
    return true;
}

// 0x9daef0
int32_t cSceneDBAnimSystem::IndexOfTimer(cIAnimTimer *timer)
{
    for (uint32_t i = 0; i < mTimers.size(); ++i) {
        if (mTimers[i].Get() == timer) return static_cast<int32_t>(i);
    }
    return -1;
}

int32_t cSceneDBAnimSystem::TimerCount() { return static_cast<int32_t>(mTimers.size()); }

// 0x9daec0
int32_t cSceneDBAnimSystem::IndexOfManager(cIAnimManager *manager)
{
    for (uint32_t i = 0; i < mManagers.size(); ++i) {
        if (mManagers[i].Get() == manager) return static_cast<int32_t>(i);
    }
    return -1;
}

// 0x9db270
int32_t cSceneDBAnimSystem::ManagerCount() { return static_cast<int32_t>(mManagers.size()); }

uint32_t cSceneDBAnimSystem::CacheLimit() { return mCacheLimit; }
uint32_t cSceneDBAnimSystem::CachedBytes() { return mCachedBytes; }
uint32_t cSceneDBAnimSystem::ResidentBytes() { return mResidentBytes; }
uint32_t cSceneDBAnimSystem::CachedCount() { return mCachedCount; }
uint32_t cSceneDBAnimSystem::ResidentCount() { return mResidentCount; }

// 0x9dae00: the key's history, or the shared empty one.
const PredictiveHistory *cSceneDBAnimSystem::FindPredictive(const AnimKey *key)
{
    auto it = mPredictive.find(*key);
    if (it == mPredictive.end()) return &sEmptyHistory;
    return &it->second;
}

uint32_t cSceneDBAnimSystem::PredictiveCount() { return static_cast<uint32_t>(mPredictive.size()); }

// 0x9db280: out[n - 1] counts the keys whose history holds n entries (counted up to the first empty one); returns the
// number of keys with any.
int32_t cSceneDBAnimSystem::PredictiveHistogram(int32_t out[PredictiveHistory::kSize])
{
    for (int32_t i = 0; i < PredictiveHistory::kSize; ++i) out[i] = 0;
    for (const auto &entry : mPredictive) {
        int32_t filled = 0;
        while (filled < PredictiveHistory::kSize && entry.second.mEntries[filled].mInstance != 0) ++filled;
        if (filled > 0) ++out[filled - 1];
    }
    int32_t total = 0;
    for (int32_t i = 0; i < PredictiveHistory::kSize; ++i) total += out[i];
    return total;
}

uint32_t cSceneDBAnimSystem::Lookups() { return mLookups; }
uint32_t cSceneDBAnimSystem::Evictions() { return mEvictions; }

// 0x9db240: the Perlin noise object, created (one dimension, seed -1) on first use.
nGZNumerics::cIPerlinNoise *cSceneDBAnimSystem::GetPerlin()
{
    if (!mPerlin.Get()) {
        GZCOM()
            ->GetClassObject(kPerlinNoiseClassId, nGZNumerics::cIPerlinNoise::kIid, reinterpret_cast<void **>(mPerlin.Address()));
        // ORIGINAL-BUG: no check that the class object was made.
        mPerlin->Init(1, UINT32_MAX);
    }
    return mPerlin.Get();
}

// 0x9db390: add ecx, 0x38; jmp cRZRandom::RandomUint32Uniform.
uint32_t cSceneDBAnimSystem::RandomUint32() { return mRandom.RandomUint32Uniform(); }

// 0x9db370: the generator's double, rounded to float.
float cSceneDBAnimSystem::RandomFloat() { return static_cast<float>(mRandom.RandomDoubleUniform()); }

// Adapters

cIAnimTimer *__fastcall cSceneDBAnimSystemAdapters::GetTimer(cISceneDBAnimSystem *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] return static_cast<cSceneDBAnimSystem *>(face)->cSceneDBAnimSystem::GetTimer(index);
}
cIAnimManager *__fastcall cSceneDBAnimSystemAdapters::GetManager(cISceneDBAnimSystem *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] return static_cast<cSceneDBAnimSystem *>(face)->cSceneDBAnimSystem::GetManager(index);
}
void __fastcall cSceneDBAnimSystemAdapters::SetCacheLimit(cISceneDBAnimSystem *face, void *, uint32_t limitKB)
{
    [[msvc::forceinline_calls]] return static_cast<cSceneDBAnimSystem *>(face)->cSceneDBAnimSystem::SetCacheLimit(limitKB);
}
void __fastcall cSceneDBAnimSystemAdapters::FlushCached(cISceneDBAnimSystem *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cSceneDBAnimSystem *>(face)->cSceneDBAnimSystem::FlushCached();
}
void __fastcall cSceneDBAnimSystemAdapters::FlushResident(cISceneDBAnimSystem *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cSceneDBAnimSystem *>(face)->cSceneDBAnimSystem::FlushResident();
}
void __fastcall cSceneDBAnimSystemAdapters::ResetPredictiveStats(cISceneDBAnimSystem *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cSceneDBAnimSystem *>(face)->cSceneDBAnimSystem::ResetPredictiveStats();
}
int32_t __fastcall cSceneDBAnimSystemAdapters::ManagerCount(cISceneDBAnimSystem *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cSceneDBAnimSystem *>(face)->cSceneDBAnimSystem::ManagerCount();
}
uint32_t __fastcall cSceneDBAnimSystemAdapters::RandomUint32(cISceneDBAnimSystem *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cSceneDBAnimSystem *>(face)->cSceneDBAnimSystem::RandomUint32();
}
float __fastcall cSceneDBAnimSystemAdapters::RandomFloat(cISceneDBAnimSystem *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cSceneDBAnimSystem *>(face)->cSceneDBAnimSystem::RandomFloat();
}

} // namespace nGZSceneDBAnim
