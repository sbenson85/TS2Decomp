#include "ts/cTSPersistSpeculativeLoader.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "gz/cGZPersistDBSerialRecord.h"
#include "ts/cPreloadedRecord.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSPersistSystem.h"
#include "rz/RZAutoRef.h"
#include "rz/RZMemory.h"
#include "rz/cRZLock.h"
#include "rz/cRZFastCompression3.h"
#include "simantics/ServiceRefVector.h"
#include "rz/Singleton_20ddfb.h"

#include <algorithm>
#include <ctime>

#include <new>
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cITSPersistSpeculativeLoader.h"
#include "ifaces/cGZDBSegmentPackedFile.h"
#include "ifaces/cGZPersistDBRecord.h"
#include "ifaces/cGZPersistDBSegment.h"
#include "ifaces/cGZPersistDBSerialRecord.h"
#include "ifaces/cIGZDBSegmentPackedFile.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cIGZCriticalSection.h"
#include "ifaces/cIGZPersistDBRecord.h"
#include "ifaces/cIGZPersistResource.h"
#include "ifaces/cIGZThreadSignal.h"
#include "ifaces/cIGZPersistDBSerialRecord.h"
#include "ifaces/cIGZPersistResourceFactory.h"
#include "ifaces/cIGZThread.h"

namespace {

using Key = cGZPersistResourceKey;
using Request = SpecLoaderRequest;
constexpr int32_t kStopwatchModeMilliseconds = 4;

// A key compare is always field by field: type, group, instance, resource.
inline bool KeyEquals(const Key &a, const Key &b)
{
    return a.type == b.type && a.group == b.group && a.instance == b.instance && a.resource == b.resource;
}

// A counted reference held in a local (the "Abandon" holder): released through slot 2 when the scope ends.
struct CountedRef {
    void *object = nullptr;
    ~CountedRef()
    {
        if (object) As<::cIGZUnknown>(object)->Release();
    }
};

// Drops a request's object: if it answers as a DB record, that record is told (slot 6, Close).
void Abandon(const SpecLoaderObjectRef &ref)
{
    CountedRef holder;
    if (ref.mObject && As<::cIGZUnknown>(ref.mObject)->QueryInterface(SpecLoader::kDBRecordIid, &holder.object))
        As<ifaces::cGZPersistDBRecord>(holder.object)->Close();
}

// The resource manager, held as the original's RZAutoRef local: released with RZAutoRef::ReleaseObject (0x1466e0).
// Never null-checked after the lookup, as in the original.
struct ResourceManagerHolder {
    RZAutoRef ref{nullptr};

    ResourceManagerHolder()
    {
        if (cIGZFrameWork *service = RZFramework()) {
            void *raw = nullptr;
            service->GetSystemService(SpecLoader::kServiceId, SpecLoader::kResourceManagerIid, &raw);
            ref.mObject = static_cast<::cIGZUnknown *>(raw);
        }
    }
    ~ResourceManagerHolder() { ref.ReleaseObject(); }
    void *Get() const { return ref.mObject; }
    ResourceManagerHolder(const ResourceManagerHolder &) = delete;
    ResourceManagerHolder &operator=(const ResourceManagerHolder &) = delete;
};

// Releases the object a holder has and clears the holder first: `if (p) { field = 0; p->Release(); }`.
inline void ResetHolder(void *&field)
{
    if (void *old = field) {
        field = nullptr;
        As<::cIGZUnknown>(old)->Release();
    }
}

// `request.object = p` without the self check: AddRef the new object, store it, release the old one.
inline void AssignObject(SpecLoaderObjectRef &target, void *p)
{
    if (p != target.mObject) {
        if (p) As<::cIGZUnknown>(p)->AddRef();
        void *old = target.mObject;
        target.mObject = p;
        if (old) As<ifaces::cIGZPersistDBRecord>(old)->Release();
    }
}

static_assert(sizeof(cPreloadedRecord) == SpecLoader::kPreloadedRecordSize, "cPreloadedRecord size");

} // namespace

// ---- Queue ----

// 0x1f79f0
SpecLoaderRequest *cTSPersistSpeculativeLoaderQueue::Find(const cGZPersistResourceKey &key)
{
    for (SpecLoaderRequest &r : mList) {
        if (KeyEquals(r.key, key)) return &r;
    }
    return nullptr;
}

// 0x1f8260
bool cTSPersistSpeculativeLoaderQueue::Contains(const cGZPersistResourceKey &key)
{
    for (SpecLoaderRequest &r : mList) {
        if (KeyEquals(r.key, key)) return true;
    }
    return false;
}

// 0x1f7de0
bool cTSPersistSpeculativeLoaderQueue::PopBack(SpecLoaderRequest &out)
{
    if (mList.empty()) return false;
    out = mList.back();
    mList.pop_back();
    return true;
}

// 0x1f7900
bool cTSPersistSpeculativeLoaderQueue::Remove(const cGZPersistResourceKey &key)
{
    for (auto it = mList.begin(); it != mList.end(); ++it) {
        if (KeyEquals(it->key, key)) {
            Abandon(it->object);
            mList.erase(it);
            return true;
        }
    }
    return false;
}

// 0x1f7ae0 (a real call from the destructors, so not inlined)
__declspec(noinline) void cTSPersistSpeculativeLoaderQueue::Clear()
{
    while (!mList.empty()) {
        Abandon(mList.front().object);
        mList.pop_front();
    }
}

// 0x1f8800
bool cTSPersistSpeculativeLoaderQueue::Insert(const SpecLoaderRequest &request)
{
    bool inserted = false;
    if (mList.empty()) {
        mList.insert(mList.end(), request);
        return true;
    }
    for (auto it = mList.begin(); it != mList.end();) {
        if (!inserted && it->priority >= request.priority) {
            it = mList.insert(it, request);
            ++it;
            inserted = true;
        }
        if (KeyEquals(it->key, request.key)) {
            if (inserted) {
                Abandon(it->object);
                it = mList.erase(it);
            } else {
                // Merge into the queued request.
                it->time = request.time;
                if (request.lifetime == 0 || (it->lifetime != 0 && it->lifetime < request.lifetime))
                    it->lifetime = request.lifetime;
                if (request.retain == 0 || (it->retain != 0 && it->retain < request.retain)) it->retain = request.retain;
                it->poolOnly = it->poolOnly && request.poolOnly;
                it->followReferences = it->followReferences || request.followReferences;
                if (it->followReferences && request.parentKey.group != 0) it->parentKey = request.parentKey;
                // ORIGINAL-BUG: `inserted` is set without advancing, so the next pass sees the node just merged into
                // with `inserted` true and erases it: a duplicate key that was not inserted before it ends with
                // neither request queued, and Insert still returns true.
                inserted = true;
            }
        } else {
            ++it;
        }
    }
    return inserted;
}

cTSPersistSpeculativeLoaderQueue::~cTSPersistSpeculativeLoaderQueue() noexcept
{
    Clear();
}

// 0x1f7710 (slot 0)
cTSPersistSpeculativeLoaderQueue *cTSPersistSpeculativeLoaderQueue::DeletingDestructor(uint32_t flags) noexcept
{
    this->cTSPersistSpeculativeLoaderQueue::~cTSPersistSpeculativeLoaderQueue();
    if (flags & 1) ::operator delete(this, sizeof(*this));
    return this;
}

cTSPersistSpeculativeLoaderPool::~cTSPersistSpeculativeLoaderPool()
{
    mList.clear();
}

// 0x1f76b0 (slot 0)
cTSPersistSpeculativeLoaderPool *cTSPersistSpeculativeLoaderPool::DeletingDestructor(uint32_t flags)
{
    this->cTSPersistSpeculativeLoaderPool::~cTSPersistSpeculativeLoaderPool();
    if (flags & 1) ::operator delete(this, sizeof(*this));
    return this;
}

// ---- Layers ----

cTSPersistSpeculativeLoaderLayer::~cTSPersistSpeculativeLoaderLayer() = default;

// 0x1f7600 (slot 0)
cTSPersistSpeculativeLoaderLayer *cTSPersistSpeculativeLoaderLayer::DeletingDestructor(uint32_t flags)
{
    this->cTSPersistSpeculativeLoaderLayer::~cTSPersistSpeculativeLoaderLayer();
    if (flags & 1) ::operator delete(this, sizeof(*this));
    return this;
}

// 0x1f7370: the physical layer's destructor (three queues, the lock, the signal, then the base layer).
void cTSPersistSpeculativeLoaderPhysicalLayer::Destruct()
{
    this->cTSPersistSpeculativeLoaderPhysicalLayer::~cTSPersistSpeculativeLoaderPhysicalLayer();
}

// 0x1f7690 (slot 0): the physical layer's destructor, then the free.
cTSPersistSpeculativeLoaderPhysicalLayer *cTSPersistSpeculativeLoaderPhysicalLayer::DeletingDestructor(uint32_t flags)
{
    this->cTSPersistSpeculativeLoaderPhysicalLayer::~cTSPersistSpeculativeLoaderPhysicalLayer();
    if (flags & 1) ::operator delete(this, sizeof(*this));
    return this;
}

// 0x1f7630 (slot 0; lane IG): the pool's destructor inlined (as 0x1f76b0 without the free), then the base's vtable.
cTSPersistSpeculativeLoaderLogicalLayer *cTSPersistSpeculativeLoaderLogicalLayer::DeletingDestructor(uint32_t flags)
{
    this->cTSPersistSpeculativeLoaderLogicalLayer::~cTSPersistSpeculativeLoaderLogicalLayer();
    if (flags & 1) ::operator delete(this, sizeof(*this));
    return this;
}

// ---- The loader ----

// 0x1f7d40
uint32_t __cdecl cTSPersistSpeculativeLoader::GetClassId()
{
    return SpecLoader::kClassId;
}

// 0x1f7da0 (slot 12)
bool cTSPersistSpeculativeLoader::GetStatistics(uint32_t *hits, uint32_t *expired, uint32_t *cancelled, uint32_t *misses)
{
    *hits = mHits;
    *expired = mExpired;
    *cancelled = mCancelled;
    *misses = mMisses;
    return true;
}

// 0x1f8300 (slot 0)
bool cTSPersistSpeculativeLoader::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case 1:
    case SpecLoader::kInterfaceId:
        *out = this;
        AddRef();
        return true;
    }
    return false;
}

// ---- Physical layer ----

// 0x1f81b0
bool cTSPersistSpeculativeLoaderPhysicalLayer::IsPending(const cGZPersistResourceKey &key)
{
    cRZLock lock(&mLock);
    return (mCurrent && KeyEquals(mCurrent->key, key)) || mPending.Contains(key) || mWaiting.Contains(key) ||
           mDone.Contains(key);
}

// 0x1f8650: merges a request for a key that is being loaded or is done, else queues it and wakes the worker.
bool cTSPersistSpeculativeLoaderPhysicalLayer::Submit(const SpecLoaderRequest &request)
{
    cRZLock lock(&mLock);
    if (mCurrent && KeyEquals(mCurrent->key, request.key)) {
        SpecLoaderRequest &current = *mCurrent;
        current.time = request.time;
        if (request.lifetime == 0 || (current.lifetime != 0 && current.lifetime < request.lifetime))
            current.lifetime = request.lifetime;
        if (request.retain == 0 || (current.retain != 0 && current.retain < request.retain))
            current.retain = request.retain;
        current.poolOnly = current.poolOnly && request.poolOnly;
        if (!current.followReferences && !request.followReferences) {
            current.followReferences = false;
        } else {
            current.followReferences = true;
            if (request.parentKey.group != 0) current.parentKey = request.parentKey;
        }
        return true; // the priority is not merged
    }
    if (SpecLoaderRequest *done = mDone.Find(request.key)) {
        done->retain = request.retain ? std::max(done->retain, request.retain) : 0;
        done->priority = std::min(done->priority, request.priority);
        done->poolOnly = done->poolOnly && request.poolOnly;
        done->lifetime = request.lifetime ? std::max(done->lifetime, request.lifetime) : 0;
        done->time = request.time;
        return true;
    }
    bool queued = mPending.Insert(request);
    As<ifaces::cIGZThreadSignal>(&mSignal)->Signal(); // wake the worker, whatever Insert said
    return queued;
}

// 0x1f8330: a finished child completes its parents: each waiting parent in the chain moves to the done queue.
void cTSPersistSpeculativeLoaderPhysicalLayer::CompleteParents(const SpecLoaderRequest &request)
{
    cGZPersistResourceKey parent = request.parentKey;
    while (parent.group != 0) {
        auto it = mWaiting.mList.begin();
        for (; it != mWaiting.mList.end(); ++it) {
            if (KeyEquals(it->key, parent)) break;
        }
        if (it == mWaiting.mList.end()) break;
        mDone.Insert(*it);
        parent = it->parentKey;
        mWaiting.mList.erase(it);
    }
}

#pragma warning(push)
#pragma warning(disable : 4701) // instanceHigh (see below)
// 0x1f89d0: reads the key list a record holds and queues each key as a child request. The caller holds the lock.
bool cTSPersistSpeculativeLoaderPhysicalLayer::QueueReferences(SpecLoaderRequest &request, void *record)
{
    CountedRef stream; // the record's stream face, released through slot 2
    request.followReferences = false;
    if (record && As<::cIGZUnknown>(record)->QueryInterface(SpecLoader::kRecordStreamIid, &stream.object)) {
        auto *serial = As<ifaces::cIGZPersistDBSerialRecord>(stream.object);
        uint32_t savedPosition = static_cast<uint32_t>(As<ifaces::cGZPersistDBSerialRecord>(stream.object)->GetPosition());
        uint32_t version = 0;
        uint32_t count;
        if (!serial->GetFieldUint32(&count)) return false;
        if ((count & 0xffff0000) == 0xffff0000) {
            version = count & 0xffff;
            if (!serial->GetFieldUint32(&count)) return false;
        }
        SpecLoaderRequest child;
        child.key = request.key;
        if (count != 0) {
            uint32_t index = 0;
            // ORIGINAL-BUG: instanceHigh is only read when version >= 1; for version 0 the children's fourth key word is
            // whatever the stack held (preserved across iterations in the original's frame).
            uint32_t instanceHigh = 0;
            do {
                uint32_t skipped, instance, type;
                if (!serial->GetFieldUint32(&skipped) ||
                    !serial->GetFieldUint32(&instance) ||
                    (version != 0 && !serial->GetFieldUint32(&instanceHigh)) ||
                    !serial->GetFieldUint32(&type))
                    return false;
                child.parentKey = cGZPersistResourceKey{};
                if (index == count - 1) child.parentKey = request.key;
                child.key.group = request.key.group;
                child.key.type = type;
                child.key.instance = instance;
                child.key.resource = instanceHigh;
                child.retain = request.retain;
                child.lifetime = request.lifetime;
                child.time = request.time;
                child.priority = request.priority;
                child.poolOnly = false;
                child.followReferences = true;
                ResetHolder(child.object.mObject);
                mPending.Insert(child);
                ++index;
                request.followReferences = true;
            } while (index < count);
        }
        As<ifaces::cIGZPersistDBSerialRecord>(stream.object)->SeekAbsolute(savedPosition);
    }
    return true;
}
#pragma warning(pop)

// 0x1f9360: the worker's step. Takes the pending requests (largest priority first) until one loads, drops expired waiting
// requests, and tells the thread to sleep when idle. Returns false once Shutdown asked to quit.
bool cTSPersistSpeculativeLoaderPhysicalLayer::Process(uint32_t now)
{
    cRZLock lock(&mLock);
    ResourceManagerHolder rm;
    SpecLoaderRequest request;
    while (mPending.PopBack(request)) {
        if (request.lifetime != 0 && now >= request.time + request.lifetime) continue; // expired, not abandoned
        mCurrent = &request;
        As<ifaces::cIGZCriticalSection>(&mLock)->Unlock();
        CountedRef segment;
        bool loaded = As<ifaces::cIGZPersistResourceManager>(rm.Get())->FindSegmentWithKey(&request.key, &segment.object) != 0;
        if (!loaded) {
            request.key.group = SpecLoader::kLocalGroup;
            ResetHolder(segment.object);
            loaded = As<ifaces::cIGZPersistResourceManager>(rm.Get())->FindSegmentWithKey(&request.key, &segment.object) != 0;
        }
        bool opened = false;
        CountedRef record;
        if (loaded) {
            CountedRef packed;
            if ((!request.followReferences || request.key.type == SpecLoader::kRawTypeA ||
                 request.key.type == SpecLoader::kRawTypeB || request.key.type == SpecLoader::kRawTypeC) &&
                As<::cIGZUnknown>(segment.object)->QueryInterface(SpecLoader::kPackedSegmentIid, &packed.object)) {
                cPreloadedRecord *raw = new cPreloadedRecord(request.key);
                raw->AddRef();
                auto *packedFile = As<ifaces::cIGZDBSegmentPackedFile>(packed.object);
                uint32_t size = packedFile->GetRecordStoredSize(&request.key);
                uint32_t uncompressedSize = As<ifaces::cIGZPersistDBSegment>(segment.object)->GetRecordSize(&request.key);
                raw->mCompressed = packedFile->IsRecordCompressed(&request.key);
                raw->mData = static_cast<uint8_t *>(RZMemory::Malloc(size));
                raw->mSize = size;
                raw->mUncompressedSize = uncompressedSize;
                uint32_t readSize = size;
                packedFile->ReadRecordData(&request.key, raw->mData, &readSize);
                if (readSize == size)
                    AssignObject(request.object, static_cast<cGZPersistDBRecord *>(raw));
                else
                    loaded = false;
                raw->Release();
            } else {
                ResetHolder(record.object);
                loaded = As<ifaces::cIGZPersistDBSegment>(segment.object)->OpenRecord(&request.key, &record.object, 1);
                if (loaded) {
                    AssignObject(request.object, record.object);
                    opened = true;
                }
            }
        }
        As<ifaces::cIGZCriticalSection>(&mLock)->Lock();
        SpecLoaderRequest *current = mCurrent;
        mCurrent = nullptr;
        bool ok = current ? loaded : false; // Shutdown or Cancel may have cleared mCurrent while unlocked
        if (!ok) {
            CompleteParents(request);
            continue;
        }
        if (!request.followReferences) {
            mDone.Insert(request);
        } else if (!opened) {
            request.followReferences = false;
            mDone.Insert(request);
            CompleteParents(request);
        } else {
            QueueReferences(request, record.object);
            if (request.followReferences) {
                mWaiting.Insert(request);
            } else {
                mDone.Insert(request);
                CompleteParents(request);
            }
        }
        break; // one load per call
    }
    for (auto it = mWaiting.mList.begin(); it != mWaiting.mList.end();) {
        if (it->lifetime == 0 || it->time + it->lifetime >= now) {
            ++it;
        } else {
            Abandon(it->object);
            it = mWaiting.mList.erase(it);
        }
    }
    if (mPending.mList.empty() && mWaiting.mList.empty()) As<ifaces::cIGZThreadSignal>(&mSignal)->Reset();
    return !mQuit;
}

// 0x1f9860
int __cdecl cTSPersistSpeculativeLoaderPhysicalLayer::ThreadMain(cTSPersistSpeculativeLoaderPhysicalLayer *layer)
{
    if (!layer) return -1;
    do {
        As<ifaces::cIGZThreadSignal>(&layer->mSignal)->Wait(-1); // wait
        if (layer->mQuit) break;
    } while (layer->Process(static_cast<uint32_t>(clock())));
    return 0;
}

// ---- Logical layer ----

// 0x1f7790
bool cTSPersistSpeculativeLoaderLogicalLayer::Cancel(const cGZPersistResourceKey &key)
{
    if (mPhysical) {
        cRZLock lock(&mPhysical->mLock);
        if (mPhysical->mCurrent && KeyEquals(mPhysical->mCurrent->key, key)) {
            mPhysical->mCurrent = nullptr;
            return true;
        }
        if (mPhysical->mPending.Remove(key) || mPhysical->mWaiting.Remove(key) || mPhysical->mDone.Remove(key))
            return true;
    }
    for (auto it = mPool.mList.begin(); it != mPool.mList.end(); ++it) {
        if (KeyEquals(it->key, key)) {
            mPool.mList.erase(it);
            return true;
        }
    }
    return false;
}

// 0x1f8d90: the main thread's step. Turns finished loads from the done queue into resources (decompressing raw records
// first), pools and caches them, queues their references, until the time budget (ms) or the item limit is reached; then
// drops expired pool entries.
bool cTSPersistSpeculativeLoaderLogicalLayer::Update(uint32_t now, uint32_t budget)
{
    if (!mPhysical) return false;
    cRZStopwatch timer;
    timer.Construct(kStopwatchModeMilliseconds);
    timer.Start();
    int32_t count = 0;
    int32_t limit = cTSPersistSpeculativeLoader::kUpdateItemLimit;
    for (;;) {
        SpecLoaderRequest request;
        cTSPersistSpeculativeLoaderPhysicalLayer *physical = mPhysical;
        bool finished;
        {
            cRZLock lock(&physical->mLock);
            bool popped = physical->mDone.PopBack(request);
            while (popped && !((request.retain != 0 || now < request.time) && request.object.mObject)) {
                // ORIGINAL-BUG: the physical layer's owner is never set, so skipped requests are never counted as expired.
                if (physical->mOwner) ++physical->mOwner->mExpired;
                popped = physical->mDone.PopBack(request);
            }
            finished = !popped;
        }
        if (finished) break;
        if (request.object.mObject) {
            CountedRef rawRecord;
            bool handled = false;
            if (As<::cIGZUnknown>(request.object.mObject)->QueryInterface(SpecLoader::kPreloadedRecordIid, &rawRecord.object) &&
                static_cast<cPreloadedRecord *>(rawRecord.object)->mCompressed != 0) {
                cPreloadedRecord *raw = static_cast<cPreloadedRecord *>(rawRecord.object);
                cPreloadedRecord *expanded = new cPreloadedRecord(request.key);
                expanded->AddRef();
                uint32_t sourceLength = raw->GetSize();
                uint32_t size = raw->mUncompressedSize;
                uint8_t *buffer = static_cast<uint8_t *>(RZMemory::Malloc(size));
                expanded->mData = buffer;
                expanded->mSize = size;
                expanded->mUncompressedSize = size;
                cRZFastCompression3 decompressor;
                uint32_t decompressedSize;
                if (decompressor.DecompressData(raw->mData, sourceLength, expanded->mData, size, &decompressedSize) &&
                    decompressedSize == size) {
                    AssignObject(request.object, static_cast<cGZPersistDBRecord *>(expanded));
                    cTSPersistSpeculativeLoaderPhysicalLayer *doneOwner = mPhysical;
                    {
                        cRZLock lock(&doneOwner->mLock);
                        doneOwner->mDone.mList.push_back(request);
                    }
                    ++limit;
                    handled = true;
                }
                expanded->Release();
            }
            CountedRef dbRecord;
            if (!handled && As<::cIGZUnknown>(request.object.mObject)->QueryInterface(SpecLoader::kDBRecordIid, &dbRecord.object)) {
                ResourceManagerHolder rm;
                CountedRef factory;
                auto *rmIface = As<::cIGZPersistResourceManager>(rm.Get());
                cIGZPersistResourceFactory *rawFactory = nullptr;
                const bool gotFactory = static_cast<uint8_t>(rmIface->FindFactoryForKey(request.key, &rawFactory)) != 0;
                factory.object = rawFactory;
                if (gotFactory) {
                    CountedRef resource;
                    if (As<ifaces::cIGZPersistResourceFactory>(factory.object)->CreateInstanceFromRecord(
                            static_cast<ifaces::cIGZPersistDBRecord *>(dbRecord.object), SpecLoader::kPersistResourceIid,
                            &resource.object, 0, 0) != 0) {
                        As<ifaces::cIGZPersistResource>(resource.object)->SetKey(&request.key);
                        AssignObject(request.object, resource.object);
                        if (request.poolOnly || request.retain) mPool.mList.push_back(request);
                        if (!request.poolOnly)
                            As<ifaces::cIGZPersistResourceManager>(rm.Get())->CacheResource(
                                static_cast<ifaces::cIGZPersistResource *>(resource.object));
                        if (request.followReferences) {
                            ServiceBlockVector references = {nullptr, nullptr, nullptr};
                            ScopedRef referenceService;
                            referenceService.mObject = nullptr;
                            if (cIGZFrameWork *service = RZFramework())
                                service->GetSystemService(SpecLoader::kReferenceServiceId, SpecLoader::kReferenceServiceIid, &referenceService.mObject);
                            if (referenceService.mObject &&
                                As<cITSCommonSystem>(referenceService.mObject)->CollectTextureKeys(
                                    static_cast<::cIGZUnknown *>(resource.object),
                                    reinterpret_cast<CommonTextureKeys *>(&references))) {
                                Key *last = static_cast<Key *>(references.mLast);
                                for (Key *key = static_cast<Key *>(references.mFirst); key != last; ++key) {
                                    RZAutoRef persistSystem{nullptr};
                                    if (cIGZFrameWork *service = RZFramework())
                                        service->GetSystemService(SpecLoader::kServiceId, SpecLoader::kPersistSystemIid, &persistSystem.mObject);
                                    As<cITSPersistSystem>(persistSystem.mObject)->QueueResourceLoad(
                                        reinterpret_cast<const cGZPersistResourceKey *>(key), 0, request.lifetime, 0, 0);
                                    persistSystem.ReleaseObject();
                                }
                            }
                            referenceService.ReleaseObject();
                            references.FreeBlock();
                        }
                    }
                }
                As<ifaces::cGZPersistDBRecord>(dbRecord.object)->Close(); // Close
            }
        }
        if (timer.Elapsed() > budget) break;
        if (++count >= limit) break;
    }
    for (auto it = mPool.mList.begin(); it != mPool.mList.end();) {
        if (it->lifetime == 0 || it->time + it->lifetime >= now)
            ++it;
        else
            it = mPool.mList.erase(it);
    }
    return true;
}

// ---- The loader ----

// 0x1f8050 (slot 3)
bool cTSPersistSpeculativeLoader::Init()
{
    mMisses = 0;
    mCancelled = 0;
    mExpired = 0;
    mHits = 0;
    mLogical.mPhysical = &mPhysical;
    As<ifaces::cIGZThread>(&mThread)->SetName("TSPersistSpecLoaderThread");
    mThread.StartRoutine(reinterpret_cast<cRZThread::Routine>(&cTSPersistSpeculativeLoaderPhysicalLayer::ThreadMain),
                         &mPhysical);
    mLogical.mOwner = this;
    return true;
}

// 0x1f8c70 (slot 4)
bool cTSPersistSpeculativeLoader::Shutdown()
{
    {
        cRZLock lock(&mPhysical.mLock);
        mPhysical.mQuit = true;
        As<ifaces::cIGZThreadSignal>(&mPhysical.mSignal)->Signal();
    }
    return As<ifaces::cIGZThread>(&mThread)->Join(-1) != 0;
}

// 0x1f8450 (slot 5)
bool cTSPersistSpeculativeLoader::Preload(const cGZPersistResourceKey &key, bool poolOnly, bool followReferences,
                                          uint32_t priority, uint32_t lifetime, uint32_t retain)
{
    {
        ResourceManagerHolder rm;
        if (As<ifaces::cIGZPersistResourceManager>(rm.Get())->IsResourceCached(&key) != 0) return true;
    }
    SpecLoaderRequest request;
    request.key = key;
    request.priority = priority;
    request.lifetime = lifetime;
    request.retain = retain;
    request.poolOnly = poolOnly;
    request.followReferences = followReferences;
    request.time = static_cast<uint32_t>(clock());
    request.parentKey = cGZPersistResourceKey{};
    for (SpecLoaderRequest &pooled : mLogical.mPool.mList) {
        if (!KeyEquals(pooled.key, request.key)) continue;
        pooled.retain = request.retain ? std::max(pooled.retain, request.retain) : 0;
        pooled.priority = std::min(pooled.priority, request.priority);
        pooled.poolOnly = pooled.poolOnly && request.poolOnly;
        pooled.lifetime = request.lifetime ? std::max(pooled.lifetime, request.lifetime) : 0;
        pooled.time = request.time;
        return true;
    }
    return mLogical.mPhysical ? mLogical.mPhysical->Submit(request) : false;
}

// 0x1f7780 (slot 6)
bool cTSPersistSpeculativeLoader::Cancel(const cGZPersistResourceKey &key)
{
    return mLogical.Cancel(key);
}

// 0x1f80b0 (slot 7)
bool cTSPersistSpeculativeLoader::IsAvailable(const cGZPersistResourceKey &key)
{
    {
        ResourceManagerHolder rm;
        if (As<ifaces::cIGZPersistResourceManager>(rm.Get())->IsResourceCached(&key) != 0) return true;
    }
    for (SpecLoaderRequest &pooled : mLogical.mPool.mList) {
        if (KeyEquals(pooled.key, key)) return true;
    }
    return false;
}

// 0x1f8170 (slot 8)
bool cTSPersistSpeculativeLoader::IsPending(const cGZPersistResourceKey &key)
{
    return mPhysical.IsPending(key) || (mLogical.mPhysical && mLogical.mPhysical->IsPending(key));
}

// 0x1f7ee0 (slot 9): hands out (once) a pooled resource, else asks the resource manager.
bool cTSPersistSpeculativeLoader::GetResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t a4,
                                              uint32_t a5, bool *fromPool)
{
    CountedRef pooled; // the pooled resource, released through slot 2 when the call ends
    bool hit = false;
    for (auto it = mLogical.mPool.mList.begin(); it != mLogical.mPool.mList.end(); ++it) {
        if (KeyEquals(it->key, key)) {
            pooled.object = it->object.mObject;
            As<::cIGZUnknown>(pooled.object)->AddRef(); // no null check
            mLogical.mPool.mList.erase(it);
            hit = true;
            break;
        }
    }
    if (fromPool) *fromPool = hit;
    bool result;
    if (hit) {
        ++mHits;
        result = As<::cIGZUnknown>(pooled.object)->QueryInterface(riid, out); // no null check
    } else {
        if (Cancel(key))
            ++mCancelled;
        else
            ++mMisses;
        ResourceManagerHolder rm;
        result = static_cast<uint8_t>(As<ifaces::cIGZPersistResourceManager>(rm.Get())->GetPrivateResource(&key, riid, out, a4, a5)) != 0;
    }
    return result;
}

// 0x1f8cf0 (slot 10): the per-tick call. The budget (ms) for the logical layer's Update follows the average frame time.
bool cTSPersistSpeculativeLoader::Update()
{
    uint32_t budget = kDefaultBudget;
    if (mFrameTimer.IsRunning()) {
        mAverageFrameTime += (static_cast<float>(mFrameTimer.Elapsed()) - mAverageFrameTime) * 0.001f;
        budget = static_cast<uint32_t>(mAverageFrameTime * 0.2f);
        if (budget < kMinBudget)
            budget = kMinBudget;
        else if (budget > kMaxBudget)
            budget = kMaxBudget;
    }
    bool result = mLogical.Update(static_cast<uint32_t>(clock()), budget);
    mFrameTimer.Restart();
    return result;
}

// 0x1f7a40 (slot 11)
void cTSPersistSpeculativeLoader::Clear()
{
    {
        cRZLock lock(&mPhysical.mLock);
        mPhysical.mPending.Clear();
        mPhysical.mWaiting.Clear();
        mPhysical.mDone.Clear();
        mPhysical.mCurrent = nullptr;
    }
    mLogical.mPool.mList.clear();
}

cTSPersistSpeculativeLoader::cTSPersistSpeculativeLoader()
    : mRefCount(0), mPhysical(), mLogical(), mThread(), mFrameTimer{},
      mAverageFrameTime(kInitialAverageFrameTime), mHits(0), mExpired(0), mCancelled(0), mMisses(0)
{
    mFrameTimer.Construct(kStopwatchModeMilliseconds);
}

// 0x1f7ba0
cTSPersistSpeculativeLoader *__cdecl cTSPersistSpeculativeLoader::Create()
{
    return new cTSPersistSpeculativeLoader();
}

// 0x1f7580 (slot 13)
cTSPersistSpeculativeLoader *cTSPersistSpeculativeLoader::DeletingDestructor(uint32_t flags)
{
    this->cTSPersistSpeculativeLoader::~cTSPersistSpeculativeLoader();
    if (flags & 1) ::operator delete(this, sizeof(*this));
    return this;
}

cTSPersistSpeculativeLoaderPhysicalLayer::~cTSPersistSpeculativeLoaderPhysicalLayer() = default;
cTSPersistSpeculativeLoader::~cTSPersistSpeculativeLoader() = default;
