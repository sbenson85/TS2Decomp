// cTSAudioResourceManager: see cTSAudioResourceManager.h. The ini files and the segments are in
// cTSAudioResourceManagerMaps.size.cpp.
#include "audio/cTSAudioResourceManager.h"

#include "app/ReportFinish.h" // cRZVersion
#include "audio/cTSAudioEvent.h"
#include "audio/cTSAudioResourceManagerLog.h"
#include "audio/cTSAudioResourceMemory.h"
#include "gz/cGZPropertySet.h"
#include "gz/cGZSndSegmentDataSources.h"
#include "gz/cHitTrackPlayerServices.h" // GetCachedSoundSystem
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZSndEventStd.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZStopwatch.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSString.h" // the cached resource manager's cell

#include <algorithm>
#include <new>

using namespace audioresources;

namespace {

// The resource ids: instance | resource << 32.
uint64_t IdOf(uint32_t instance, uint32_t resource) { return uint64_t(resource) << 32 | instance; }
uint64_t IdOf(const cGZPersistResourceKey &key) { return IdOf(key.instance, key.resource); }

constexpr uint32_t kPersistSystemService = 0x056b906e, kPersistSystemIid = 0x9af5e924;
constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kSerialRecordIid = 0xc56b8f08;
constexpr uint32_t kSoundEventClass = 0xcbc79579;
constexpr uint32_t kSegmentMessage = 0x2df90c05; // tells of a new segment, its object

// The kinds of resource (the HIT manager's factory makes both), and a factory of the game's that is not to make them.
constexpr uint32_t kHitListType = 0x7b1acfcd, kSoundDefinitionType = 0x0b9eb87e;
constexpr uint32_t kHitResourceFactory = 0xeea60a40;
constexpr uint32_t kReplacedFactory = 0x5b945038;

// The sound system's events this class sends itself.
constexpr uint32_t kSegmentAddedEvent = 0x4e078a57; // its object is the segment
constexpr uint32_t kStartPreloadingEvent = 0x0dfd2843;
constexpr uint32_t kBuildMapsEvent = 0xace5f9ea;
constexpr uint32_t kShutdownEvent = 0xace5f9f1;

// The classes of the registry that read sounds: the first is asked before our two, the second after them.
constexpr uint32_t kFirstDataSourceClass = 0x6d4df5bf, kLastDataSourceClass = 0x3cec2b47;

constexpr uint32_t kUpdatePeriod = 20;         // milliseconds
constexpr uint32_t kPreloadMemory = 384;       // megabytes: with less nothing is preloaded
constexpr uint32_t kPreloadMilliseconds = 4000; // the longest that an update preloads

constexpr char kAlreadyCachedFormat[] = "Attempted to cache resource already present. %s\n";
constexpr char kRecordFailFormat[] = "OpenDBRecord failed for key %08x:%08x:%08x\n";

cIGZPersistResourceManager *GetCachedResourceManager()
{
    return CachedService<cIGZPersistResourceManager, ts2_rva_10f51a8, kPersistResourceManagerService, kPersistResourceManagerIid>();
}

cIGZFrameWork *CachedFramework()
{
    void *&framework = CachedFrameworkService();
    if (!framework) framework = RZFramework();
    return static_cast<cIGZFrameWork *>(framework);
}

// An object of the class, in `out`. The registry's answer is the low byte only.
template <class T> bool CreateObject(uint32_t classId, uint32_t iid, cRZAutoRefCount<T> &out)
{
    return static_cast<uint8_t>(GZCOM()->GetClassObject(classId, iid, out.AsPPVoid())) != 0;
}

} // namespace

// ---- cTSAudioKeyFilterByTypesAndGroups ----

cTSAudioKeyFilterByTypesAndGroups::~cTSAudioKeyFilterByTypesAndGroups() = default;

bool cTSAudioKeyFilterByTypesAndGroups::IsKeyIncluded(const uint32_t *key)
{
    return mTypes.contains(key[0]) && mGroups.contains(key[1]);
}

void cTSAudioKeyFilterByTypesAndGroups::Clear()
{
    mTypes.clear();
    mGroups.clear();
}

// ---- construction ----

// The property set is value-initialized: the original clears its memory first.
cTSAudioResourceManager::cTSAudioResourceManager()
    : rz::cRZSystemService(kServiceId, kPriority), mInitialized(false), mPreloadStarted(false), mUnused5C(0),
      mPreloadState(kPreloadIdle), mSoundDefinitionsLoaded(0), mHitListsLoaded(0), mDataSourcesLoaded(0),
      mPropertySet(new cGZPropertySetString())
{
    mMessageIds.insert(kSegmentMessage);
}

cTSAudioResourceManager::~cTSAudioResourceManager() noexcept = default;

cTSAudioResourceManager *__cdecl cTSAudioResourceManager::Create() { return new cTSAudioResourceManager; }

cTSAudioResourceManager *__fastcall cTSAudioResourceManagerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSAudioResourceManager;
}

// ---- cIGZUnknown ----

bool cTSAudioResourceManager::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kMessageTargetIid) *out = static_cast<cIGZMessageTarget2 *>(this);
    else if (riid == kIid) *out = static_cast<cITSAudioResourceManager *>(this);
    else return rz::cRZSystemService::QueryInterface(riid, out);
    AddRef();
    return true;
}

uint32_t cTSAudioResourceManager::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cTSAudioResourceManager::Release() { return rz::cRZSystemService::Release(); }

// ---- cITSAudioResourceManager ----

// Without a sound system or a persist system it stays uninitialized, but registered with the framework.
bool cTSAudioResourceManager::Init()
{
    if (mInitialized) return true;
    if (cIGZFrameWork *const framework = CachedFramework()) framework->AddSystemService(this);
    cIGZSndSys *const soundSystem = GetCachedSoundSystem();
    if (!soundSystem) return false;
    cRZAutoRefCount<cITSPersistSystem> persist;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kPersistSystemService, kPersistSystemIid, persist.AsPPVoid());
    if (!persist) return false;
    mPersist = persist;
    GetPersistResourceManager()->UnregisterFactory(kReplacedFactory);
    GetPersistResourceManager()->RegisterFactory(kHitResourceFactory, kHitListType, nullptr);
    GetPersistResourceManager()->RegisterFactory(kHitResourceFactory, kSoundDefinitionType, nullptr);
    soundSystem->AddEventHandler(this);
    soundSystem->AddUpdateTarget(this, kUpdatePeriod);
    soundSystem->SendEvent(kBuildMapsEvent, 0, 0, 0, 0);
    mMessageIds.AddNotifications(this, nullptr);
    mInitialized = true;
    return true;
}

bool cTSAudioResourceManager::Shutdown()
{
    if (!mInitialized) return true;
    mInitialized = false;
    mMessageIds.RemoveNotifications(this, nullptr);
    if (cIGZFrameWork *const framework = CachedFramework()) framework->RemoveSystemService(this);
    cIGZSndSys *const soundSystem = GetCachedSoundSystem();
    if (!soundSystem) return false;
    soundSystem->RemoveUpdateTarget(this);
    soundSystem->SendEvent(kShutdownEvent, 0, 0, 0, 0);
    soundSystem->RemoveEventHandler(this);
    mSegments.clear();
    mPersist = nullptr;
    return true;
}

bool cTSAudioResourceManager::StartPreloading()
{
    if (!mInitialized) return false;
    if (mPreloadStarted) return true;
    cIGZSndSys *const soundSystem = GetCachedSoundSystem();
    if (!soundSystem) return false;
    soundSystem->PostEvent(kStartPreloadingEvent, 0, 0, 0, 0);
    mPreloadStarted = true;
    return true;
}

bool cTSAudioResourceManager::ClearInitialized()
{
    if (!mInitialized) return false;
    mInitialized = false;
    return true;
}

// The segment comes back to HandleEvent.
void cTSAudioResourceManager::PostSegmentAdded(cIGZUnknown *segment)
{
    if (!GetCachedSoundSystem() || !segment) return;
    cRZAutoRefCount<cITSAudioEvent> event;
    CreateObject(kSoundEventClass, cITSAudioEvent::kIid, event);
    if (!event) return;
    cRZAutoRefCount<cIGZUnknown> unknown;
    segment->QueryInterface(kUnknownIid, unknown.AsPPVoid());
    event->SetEventId(kSegmentAddedEvent);
    event->AsMessage()->SetIGZUnknown(unknown.Get());
    GetCachedSoundSystem()->DispatchEvent(event.Get());
}

// ORIGINAL-BUG: the persist system is used unchecked (0x22cb12, 0x22c9a4, 0x22bec2); there is none before Init and after
// Shutdown, which keep the key maps.
cIGZPersistResourceManager *cTSAudioResourceManager::GetPersistResourceManager() const
{
    return static_cast<cIGZPersistResourceManager *>(mPersist->GetResourceManager());
}

namespace {

// The resource half of an id that has none: that of the first key with the instance.
uint32_t FindResource(const AudioKeyMap &keys, uint32_t instance)
{
    for (const auto &[id, key] : keys) {
        if (key.instance == instance) return key.resource;
    }
    return 0;
}

const cGZPersistResourceKey *FindKey(const AudioKeyMap &keys, uint32_t instance, uint32_t &resource)
{
    if (!resource) resource = FindResource(keys, instance);
    const auto found = keys.find(IdOf(instance, resource));
    return found == keys.end() ? nullptr : &found->second;
}

} // namespace

// The resource with the id from the cache, else from the persist system. An id without its resource half takes any.
bool cTSAudioResourceManager::GetCached(AudioCache &cache, const AudioKeyMap &keys, uint64_t id, uint32_t iid, void **out,
                                        const LookupLog &log)
{
    if (!mPreloadStarted) StartPreloading();
    if (const auto cached = cache.find(id); cached != cache.end() && cached->second->QueryInterface(iid, out)) return true;

    const uint32_t instance = static_cast<uint32_t>(id);
    uint32_t resource = static_cast<uint32_t>(id >> 32);
    const cGZPersistResourceKey *const key = FindKey(keys, instance, resource);
    if (!key) {
        Log(log.missingLine, kDetail, log.missingFormat, instance, resource);
        return false;
    }
    if (static_cast<uint8_t>(GetPersistResourceManager()->GetResource(*key, iid, out, 0, 0))) return true;
    Log(log.failedLine, kDetail, log.failedFormat, key->type, key->group, key->instance);
    return false;
}

bool cTSAudioResourceManager::GetSoundDefinition(uint64_t id, uint32_t iid, void **out)
{
    return GetCached(mSoundDefinitions, mSoundDefinitionKeys, id, iid, out,
                     {0x149, "cTSAudioResourceManager::GetSoundDefinition failed to find key for %llx\n", 0x144,
                      "cTSAudioResourceManager::GetSoundDefinition failed for key %08x:%08x:%08x\n"});
}

bool cTSAudioResourceManager::GetHitList(uint64_t id, uint32_t iid, void **out)
{
    return GetCached(mHitLists, mHitListKeys, id, iid, out,
                     {0x186, "cTSAudioResourceManager::GetHitList failed to find key for %llx\n", 0x181,
                      "cTSAudioResourceManager::GetHitList failed for key %08x:%08x:%08x\n"});
}

// The sound with the id, from its buffer when it is preloaded, else from its segment, as a data source.
bool cTSAudioResourceManager::OpenDecoder(uint64_t id, void **out)
{
    if (const auto cached = mDataSources.find(id); cached != mDataSources.end()) {
        const cRZAutoRefCount<cTSAudioResourceMemoryBuffer> buffer(static_cast<cTSAudioResourceMemoryBuffer *>(cached->second.Get()));
        const cRZAutoRefCount<cGZPersistDBSerialRecord> record(new cTSAudioResourceMemorySerialRecord(buffer.Get()));
        cRZAutoRefCount<cIGZPersistDBSerialRecord> stream;
        record->QueryInterface(kSerialRecordIid, stream.AsPPVoid());
        return CreateDecoder(stream.Get(), out);
    }

    const uint32_t instance = static_cast<uint32_t>(id);
    uint32_t resource = static_cast<uint32_t>(id >> 32);
    const cGZPersistResourceKey *const key = FindKey(mDataSourceKeys, instance, resource);
    if (!key) {
        Log(0x1cc, kDetail, "Data source invalid for resource id %llx\n", instance, resource);
        return false;
    }
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    if (GetPersistResourceManager()->FindSegmentWithKey(*key, segment.AsOut())) {
        cRZAutoRefCount<cIGZPersistDBRecord> record;
        if (!segment->OpenRecord(*key, record.AsOut(), 1)) {
            Log(0x1bb, kDetail, kRecordFailFormat, key->type, key->group, key->instance);
            return false;
        }
        cRZAutoRefCount<cIGZPersistDBSerialRecord> stream;
        if (record->QueryInterface(kSerialRecordIid, stream.AsPPVoid())) return CreateDecoder(stream.Get(), out);
        record->Close();
    }
    Log(0x1c8, kDetail, "Data source invalid for key %08x:%08x:%08x\n", key->type, key->group, key->instance);
    return false;
}

// The first data source that supports the stream.
bool cTSAudioResourceManager::CreateDecoder(cIGZPersistDBSerialRecord *stream, void **out)
{
    using gzsnd::cIGZSndDataSource;
    cRZAutoRefCount<cIGZSndDataSource> source;
    const auto supports = [&] {
        source->SetStream(stream);
        if (source->IsSupported()) return true;
        source->SetStream(nullptr);
        return false;
    };
    const auto find = [&] {
        if (CreateObject(kFirstDataSourceClass, cIGZSndDataSource::kIid, source)) {
            stream->SeekAbsolute(0);
            if (supports()) return true;
        }
        stream->SeekAbsolute(0);
        source = new cGZSndSegmentDataSourceXA;
        if (supports()) return true;
        stream->SeekAbsolute(0);
        source = new cGZSndSegmentWavDataSource;
        if (supports()) return true;
        if (!CreateObject(kLastDataSourceClass, cIGZSndDataSource::kIid, source)) return false;
        stream->SeekAbsolute(0);
        return supports();
    };
    if (!find()) return false;
    *out = source.Get();
    source->AddRef();
    return true;
}

// ---- cIGZSndEventHandler ----

bool cTSAudioResourceManager::HandleEvent(cIGZUnknown *unknown)
{
    auto *const event = static_cast<cIGZSndEventStd *>(unknown);
    if (!event) return false;
    switch (event->GetEventId()) {
    case kStartPreloadingEvent: {
        const appbase::cRZVersion version;
        uint32_t total = 0, available = 0;
        version.GetMemory(&total, &available);
        mPreloadState = total >= kPreloadMemory ? kPreloadBegin : kPreloadIdle;
        return true;
    }
    case kSegmentAddedEvent:
        if (cIGZUnknown *const object = event->AsMessage()->GetIGZUnknown()) {
            cRZAutoRefCount<cIGZPersistDBSegment> segment;
            if (object->QueryInterface(cIGZPersistDBSegment::kIID, segment.AsPPVoid())) AddSegmentKeys(segment.Get());
        }
        return true;
    case kBuildMapsEvent:
        BuildResourceMaps();
        return true;
    case kShutdownEvent:
        return true;
    default:
        return false;
    }
}

// ---- cIGZSndUpdateTarget ----

void cTSAudioResourceManager::Update(uint32_t)
{
    switch (mPreloadState) {
    case kPreloadBegin:
        Log(0x274, kDetail, "Begin idle preloading.\n");
        mPreloadState = kSoundDefinitionsBegin;
        break;
    case kPreloadEnd:
        Log(0x279, kDetail, "End idle preloading.\n");
        mPreloadState = kPreloadIdle;
        break;
    case kSoundDefinitionsBegin: // 0x22bb4c
        mPreloadCursor = mSoundDefinitionPreload.begin();
        mSoundDefinitionsLoaded = 0;
        mPreloadState = kSoundDefinitions;
        break;
    case kSoundDefinitions: // 0x22bcba
        PreloadPass(mSoundDefinitionPreload, kHitListsBegin, [this](const cGZPersistResourceKey *key) { PreloadSoundDefinition(key); });
        break;
    case kHitListsBegin: // 0x22bb2f
        mPreloadCursor = mHitListPreload.begin();
        mHitListsLoaded = 0;
        mPreloadState = kHitLists;
        break;
    case kHitLists: // 0x22bc1d
        PreloadPass(mHitListPreload, kDataSourcesBegin, [this](const cGZPersistResourceKey *key) { PreloadHitList(key); });
        break;
    case kDataSourcesBegin: // 0x22bb12
        mPreloadCursor = mDataSourcePreload.begin();
        mDataSourcesLoaded = 0;
        mPreloadState = kDataSources;
        break;
    case kDataSources: // 0x22bb70
        PreloadPass(mDataSourcePreload, kPreloadEnd, [this](const cGZPersistResourceKey *key) {
            if (IsPreloadGroup(key)) PreloadDataSource(key);
        });
        break;
    default: break;
    }
}

// Goes on from the cursor for as long as an update may take. At the end the list is emptied.
template <class PreloadKey>
void cTSAudioResourceManager::PreloadPass(AudioKeyList &list, PreloadState nextState, PreloadKey preloadKey)
{
    cRZStopwatch watch;
    watch.Construct(3);
    watch.Start();
    while (watch.Elapsed() < kPreloadMilliseconds && mPreloadCursor != list.end()) {
        preloadKey(&*mPreloadCursor);
        ++mPreloadCursor;
    }
    if (mPreloadCursor == list.end()) {
        list.clear();
        mPreloadState = nextState;
    }
}

// ---- cIGZMessageTarget2 ----

// A message of the message server about a new segment goes on to HandleEvent, by way of the sound system.
bool cTSAudioResourceManager::DoMessage(void *message)
{
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid()) ||
        standard->GetType() != kSegmentMessage)
        return false;
    if (!GetCachedSoundSystem()) return true;
    cRZAutoRefCount<cITSAudioEvent> event;
    CreateObject(kSoundEventClass, cITSAudioEvent::kIid, event);
    if (event) {
        event->SetEventId(kSegmentAddedEvent);
        cIGZMessage2Standard *const eventMessage = event->AsMessage();
        eventMessage->SetIGZUnknown(standard->GetIGZUnknown());
        GetCachedSoundSystem()->DispatchEvent(event.Get());
    }
    return true;
}

// ---- keys ----

void cTSAudioResourceManager::AddSegmentKeys(cIGZPersistDBSegment *segment)
{
    if (!segment) return;
    cIGZPersistResourceKeyList keys;
    segment->GetResourceKeyList(&keys, nullptr);
    const cGZPersistResourceKey *const first = keys.data(), *const last = first + keys.size();
    RegisterKeys(first, last, &mDataSourceFilter, &mDataSourceKeys, &mDataSourcePreload);
    RegisterKeys(first, last, &mHitListFilter, &mHitListKeys, &mHitListPreload);
    RegisterKeys(first, last, &mSoundDefinitionFilter, &mSoundDefinitionKeys, &mSoundDefinitionPreload);
}

// The first key with an id stays. Two resources with an id and different names are reported.
void cTSAudioResourceManager::RegisterKeys(const cGZPersistResourceKey *first, const cGZPersistResourceKey *last,
                                           cIGZPersistResourceKeyFilter *filter, AudioKeyMap *keys, AudioKeyList *preload)
{
    for (const cGZPersistResourceKey *key = first; key != last; ++key) {
        if (!filter->IsKeyIncluded(&key->type)) continue;
        const auto [entry, added] = keys->try_emplace(IdOf(*key), *key);
        if (added) {
            preload->push_back(*key);
            continue;
        }
        cRZString name, existing;
        if (GetKeyName(key, &name) && GetKeyName(&entry->second, &existing) && name.mString != existing.mString)
            Log(0x438, kProblem, "Namespace collision found %s with existing %s\n", name.ToChar(), existing.ToChar());
    }
}

// The name of the resource's file; without one the key as text, and false.
bool cTSAudioResourceManager::GetKeyName(const cGZPersistResourceKey *key, cIGZString *out)
{
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    if (GetCachedResourceManager()->FindSegmentWithKey(*key, segment.AsOut())) {
        cRZAutoRefCount<cIGZPersistDBSegmentDirectoryFiles> directory;
        if (segment->QueryInterface(cIGZPersistDBSegmentDirectoryFiles::kIid, directory.AsPPVoid()))
            return directory->GetFileName(key, out);
    }
    out->Sprintf("%08x:%08x:%08x", key->type, key->group, key->instance);
    return false;
}

// ---- preloading ----

void cTSAudioResourceManager::LogKeyName(uint32_t line, const char *format, const cGZPersistResourceKey *key)
{
    cRZString name;
    GetKeyName(key, &name);
    Log(line, kProblem, format, name.ToChar());
}

bool cTSAudioResourceManager::Preload(AudioCache &cache, uint32_t &loaded, const cGZPersistResourceKey *key, uint32_t cachedLine,
                                      uint32_t failedLine)
{
    const uint64_t id = IdOf(*key);
    if (cache.contains(id)) {
        LogKeyName(cachedLine, kAlreadyCachedFormat, key);
        return false;
    }
    AudioRef resource;
    if (!static_cast<uint8_t>(GetCachedResourceManager()->GetResource(*key, kUnknownIid, resource.AsPPVoid(), 0, 0))) {
        LogKeyName(failedLine, "Failed to cache resource. %s\n", key);
        return false;
    }
    cache[id] = resource;
    ++loaded;
    return true;
}

bool cTSAudioResourceManager::PreloadSoundDefinition(const cGZPersistResourceKey *key)
{
    return Preload(mSoundDefinitions, mSoundDefinitionsLoaded, key, 0x4bb, 0x4c4);
}

bool cTSAudioResourceManager::PreloadHitList(const cGZPersistResourceKey *key)
{
    return Preload(mHitLists, mHitListsLoaded, key, 0x4f4, 0x4fd);
}

bool cTSAudioResourceManager::PreloadDataSource(const cGZPersistResourceKey *key)
{
    const uint64_t id = IdOf(*key);
    if (mDataSources.contains(id)) {
        LogKeyName(0x53e, kAlreadyCachedFormat, key);
        return false;
    }
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    if (!GetCachedResourceManager()->FindSegmentWithKey(*key, segment.AsOut())) {
        Log(0x545, kDetail, "FindDBSegment failed for key %08x:%08x:%08x\n", key->type, key->group, key->instance);
        return false;
    }
    cRZAutoRefCount<cIGZPersistDBRecord> record;
    if (!segment->OpenRecord(*key, record.AsOut(), 1)) {
        Log(0x54c, kDetail, kRecordFailFormat, key->type, key->group, key->instance);
        return false;
    }
    const cRZAutoRefCount<cTSAudioResourceMemoryBuffer> buffer(new cTSAudioResourceMemoryBuffer);
    buffer->Load(record.Get());
    record->Close();
    AudioRef unknown;
    buffer->QueryInterface(kUnknownIid, unknown.AsPPVoid());
    mDataSources[id] = unknown;
    ++mDataSourcesLoaded;
    return true;
}

bool cTSAudioResourceManager::IsPreloadGroup(const cGZPersistResourceKey *key) const
{
    return std::ranges::find(mPreloadGroups, key->group) != mPreloadGroups.end();
}
