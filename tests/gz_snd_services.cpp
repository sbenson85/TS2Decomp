// Differential tests for what the sound system owns and asks (lane 261225zr): cGZSndPropertyCache (factory 0xb2234c, vtable
// 0xe81238), cGZSndInstanceCache (0xb2231d, 0xe81288), cGZSndDefaultEventHandler (0xb22307, 0xe812cc) and
// cGZSndSegmentDataSourceCreator (0xb22362, 0xe8120c).
//
// Each side's object comes from its class's factory and is driven through its own vtable with the same random calls, up to
// the Release that deletes it. The services around it are fake and log what they are asked, with random answers. Compared:
// the results, the log, the reference counts, and the blocks left on the heap.
//
// Narrowed:
// 0xb270c5: RemoveObjectValue, and RemoveGlobalValue with it (0xb2703c), never return in the original.
//   GZSndPropertyCache_RemoveValue checks ours alone.
#include "gz_snd_sources_fx.h"

#include "cas_logged_allocator.h"

#include "audio/cGZSndDefaultEventHandler.h"
#include "audio/cGZSndInstanceCache.h"
#include "audio/cGZSndPropertyCache.h"
#include "audio/cGZSndSegmentDataSourceCreator.h"
#include "gz/cGZAny.h"
#include "gz/cGZSndEventStd.h"
#include "gz/cGZSndSegmentDataSources.h"
#include "gz/cIGZPersistDBRecord.h"
#include "rz/cRZString.h"

namespace {

const vtpair::Entry kPairs[] = {
    {"cGZSndPropertyCache", cGZSndPropertyCache::kVTable, &OwnTable<cGZSndPropertyCache>},
    {"cGZSndInstanceCache", cGZSndInstanceCache::kVTable, &OwnTable<cGZSndInstanceCache>},
    {"cGZSndDefaultEventHandler", cGZSndDefaultEventHandler::kVTable, &OwnTable<cGZSndDefaultEventHandler>},
    {"cGZSndSegmentDataSourceCreator", cGZSndSegmentDataSourceCreator::kVTable, &OwnTable<cGZSndSegmentDataSourceCreator>},
};
REGISTER_VT_PAIRS(kPairs);

// Whether the object is one of its class, and its reference count.
void LogObject(void *object, uint32_t table)
{
    const auto *words = static_cast<const uint32_t *>(object);
    Log({vtpair::IsTableOf(words[0], SideNow(), table), words[1]});
}

// ---- the resource manager ----

struct Key {
    uint32_t type, group, instance, instanceHigh;
};
void LogKey(uint32_t call, const Key *key) { Log({call, key->type, key->group, key->instance, key->instanceHigh}); }

Object gProperties[4]; // the sets, by object; also the new resources
uint32_t IndexOf(Face *face) { return uint32_t(static_cast<Object *>(face->owner) - gProperties); }
uint32_t gSetCalls;    // how often a set was asked something

uint32_t __fastcall SetProperty(Face *face, void *, const uint32_t *key, const cIGZAny *value)
{
    ++gSetCalls;
    Log({0x903, IndexOf(face), *key, value->GetType(), static_cast<const gz::AnyUint32 *>(value)->mValue});
    return Bool(Roll(3) != 0);
}
uint32_t __fastcall RemoveProperty(Face *face, void *, const uint32_t *key)
{
    Log({0x904, IndexOf(face), *key});
    return Bool(Roll(2) != 0);
}
uint32_t __fastcall GetPropertyValue(Face *face, void *, const uint32_t *key, void *out)
{
    Log({0x909, IndexOf(face), *key, uint32_t(out != nullptr)});
    return Bool(Roll(3) != 0);
}
uint32_t __fastcall HasProperty(Face *face, void *, const uint32_t *key)
{
    Log({0x90a, IndexOf(face), *key});
    return Bool(Roll(2) != 0);
}
Table gPropertiesTable{S(3, &SetProperty), S(4, &RemoveProperty), S(9, &GetPropertyValue), S(10, &HasProperty)};

uint32_t Give(Face *face, void **out)
{
    ++face->owner->refs;
    *out = face;
    return Bool(true);
}
uint32_t __fastcall GetResource(Face *, void *, const Key *key, uint32_t iid, void **out, uint32_t flags, uint32_t reserved)
{
    LogKey(0xa03, key);
    Log({iid, flags, reserved, P(*out)});
    return Roll(4) ? Give(&gProperties[key->instance % 4].face, out) : Bool(false);
}
uint32_t __fastcall GetNewResource(Face *, void *, const Key *key, uint32_t iid, void **out, uint32_t flags, uint32_t reserved)
{
    LogKey(0xa07, key);
    Log({iid, flags, reserved, P(*out)});
    return Roll(4) ? Give(&gProperties[key->instance % 4].face, out) : Bool(false);
}
uint32_t __fastcall CacheResource(Face *, void *, Face *resource)
{
    Log({0xa08, IndexOf(resource)});
    return Bool(Roll(4) != 0);
}
template <uint32_t Code> uint32_t __fastcall AskKey(Face *, void *, const Key *key)
{
    LogKey(Code, key);
    return Bool(Roll(2) != 0);
}
Table gPropertyManagerTable{S(3, &GetResource), S(7, &GetNewResource), S(8, &CacheResource), S(10, &AskKey<0xa0a>), S(11, &AskKey<0xa0b>)};

// ---- the property cache ----

void *gPoster; // who posts
uint32_t gPosts;
uint32_t __fastcall PostEventObject(Face *, void *, uint32_t type, void *object, uint32_t d1, uint32_t d2, uint32_t d3, uint32_t d4)
{
    ++gPosts;
    Log({0x310, type, uint32_t(object == gPoster), d1, d2, d3, d4});
    return kDirty;
}
Table gPostingTable{S(10, &PostEventObject)};

struct PropertyCacheWorld : Services {
    Cell<void *> soundSystem{0x10fad8c};
    Cell<bool> notFound{0x10fad90};

    void SetUp()
    {
        SetUpServices(gPostingTable.slot, nullptr, nullptr, gPropertyManagerTable.slot, nullptr);
        for (Object &properties : gProperties) {
            properties.refs = 100;
            properties.face = {gPropertiesTable.slot, &properties};
        }
        *GameAddress<void *>(0x10fad8c) = nullptr;
        *GameAddress<bool>(0x10fad90) = false;
    }
    void LogState()
    {
        for (const Object &properties : gProperties) Log({uint32_t(properties.refs)});
        LogServiceRefs();
        Log({uint32_t(*GameAddress<void *>(0x10fad8c) != nullptr), uint32_t(*GameAddress<bool>(0x10fad90))});
    }
};

// ---- the default event handler ----

Object gSounds[3], gPropertyCache;
uint32_t gHandled; // calls that an event led to
struct Event : cGZSndEventStd { // on the heap: the class has a pool of its own
    static void *operator new(size_t size) { return ::operator new(size); }
    static void operator delete(void *block) { ::operator delete(block); }
};
uint32_t __fastcall SoundCall8(Face *face, void *)
{
    ++gHandled;
    Log({0x808, uint32_t(static_cast<Object *>(face->owner) - gSounds)});
    return kDirty;
}
uint32_t __fastcall SoundCall9(Face *face, void *)
{
    ++gHandled;
    Log({0x809, uint32_t(static_cast<Object *>(face->owner) - gSounds)});
    return kDirty;
}
Table gSoundTable{S(8, &SoundCall8), S(9, &SoundCall9)};
uint32_t __fastcall CreateSound(Face *, void *, uint32_t low, uint32_t high, uint32_t a, uint32_t b, uint32_t iid, void **out)
{
    Log({0x718, low, high, a, b, iid, P(*out)});
    return low % 4 ? Give(&gSounds[low % 3].face, out) : Bool(false);
}
uint32_t __fastcall PlaySoundId(Face *, void *, uint32_t low, uint32_t high)
{
    ++gHandled;
    Log({0x719, low, high});
    return kDirty;
}
Table gSoundManagerTable{S(18, &CreateSound), S(19, &PlaySoundId)};
Face *__fastcall GetPropertyCache(Face *, void *) { return &gPropertyCache.face; }
Table gCacheOwnerTable{S(43, &GetPropertyCache)};
template <uint32_t Code> uint32_t __fastcall CacheCall1(Face *, void *, uint32_t a)
{
    ++gHandled;
    Log({Code, a});
    return kDirty;
}
template <uint32_t Code> uint32_t __fastcall CacheCall2(Face *, void *, uint32_t a, uint32_t b)
{
    ++gHandled;
    Log({Code, a, b});
    return kDirty;
}
template <uint32_t Code> uint32_t __fastcall CacheCall3(Face *, void *, uint32_t a, uint32_t b, uint32_t c)
{
    ++gHandled;
    Log({Code, a, b, c});
    return kDirty;
}
Table gCacheTable{S(3, &CacheCall1<0x603>),  S(4, &CacheCall1<0x604>),  S(6, &CacheCall3<0x606>),
                  S(10, &CacheCall2<0x60a>), S(11, &CacheCall2<0x60b>), S(15, &CacheCall1<0x60f>)};

// ---- the data source creator ----

using Bytes = std::vector<uint8_t>;
void Add(Bytes &bytes, const void *data, size_t size)
{
    bytes.insert(bytes.end(), static_cast<const uint8_t *>(data), static_cast<const uint8_t *>(data) + size);
}
Bytes MakeSound()
{
    Bytes bytes;
    const uint32_t kind = Roll(4);
    const uint32_t size = 0x20;
    const uint16_t format[8] = {1, 1, 22050, 0, 0, 0, 2, 16};
    if (kind == 0) {
        Add(bytes, "XA\0", 4);
        Add(bytes, &size, 4);
        Add(bytes, format, 16);
    } else if (kind == 1) {
        const uint32_t formatSize = 16;
        Add(bytes, "RIFF\0\0\0\0WAVEfmt ", 16);
        Add(bytes, &formatSize, 4);
        Add(bytes, format, 16);
        Add(bytes, "data", 4);
        Add(bytes, &size, 4);
    } else if (kind == 2) { // what cGZSndSegmentDataSourceUTalk reads
        Add(bytes, "UTM0", 4);
        Add(bytes, &size, 4);
        Add(bytes, format, 16);
        Add(bytes, "\1\0\0\0", 4);
    }
    for (uint32_t i = 0; i < 0x200; ++i) bytes.push_back(uint8_t(gRng()));
    return bytes;
}

Object gSources[2]; // what the registry makes: the first two that are tried
Object gSegment;
bool gRecordIsSerial;
uint32_t __fastcall SourceQuery(Face *face, void *, uint32_t iid, void **out)
{
    Log({0xb00, uint32_t(face->owner == &gSources[1]), iid});
    return Give(face, out);
}
void __fastcall SourceSetStream(Face *face, void *, cIGZPersistDBSerialRecord *stream)
{
    Log({0xb03, uint32_t(face->owner == &gSources[1]), uint32_t(stream != nullptr)});
}
uint32_t __fastcall SourceIsSupported(Face *face, void *)
{
    Log({0xb0d, uint32_t(face->owner == &gSources[1])});
    return Bool(Roll(5) == 0);
}
Table gSourceTable{S(0, &SourceQuery), S(3, &SourceSetStream), S(13, &SourceIsSupported)};
uint32_t __fastcall GetClassObject(Face *, void *, uint32_t classId, uint32_t iid, void **out)
{
    Log({0xc03, classId, iid, P(*out)});
    if (Roll(4) == 0) return Bool(false);
    return Give(&gSources[classId == 0x3cec2b47].face, out);
}
Table gRegistryTable{S(3, &GetClassObject)};

struct Record : Stream {
    using Stream::Stream;
    bool QueryInterface(uint32_t riid, void **out) override
    {
        Log({0xd00, riid});
        return gRecordIsSerial && Stream::QueryInterface(riid, out);
    }
};
uint32_t __fastcall FindSegmentWithKey(Face *, void *, const Key *key, void **out)
{
    LogKey(0xa22, key);
    return Roll(4) ? Give(&gSegment.face, out) : Bool(false);
}
uint32_t __fastcall OpenRecord(Face *, void *, const Key *key, cIGZPersistDBRecord **out, uint32_t write)
{
    LogKey(0xa27, key);
    Log({write});
    if (Roll(5) == 0) return Bool(false);
    gRecordIsSerial = Roll(8) != 0;
    Record *const record = new Record(MakeSound());
    record->AddRef();
    *out = record;
    return Bool(true);
}
Table gRecordManagerTable{S(34, &FindSegmentWithKey), S(39, &OpenRecord)};

} // namespace

DIFF_TEST(GZSndPropertyCache_Run, 0xb2234c)
{
    // Also reached: 0xb26d75, 0xb26db4, 0xb26dd4, 0xb26df3, 0xb26e7d, 0xb26e92, 0xb26ef4, 0xb26f05, 0xb26f33, 0xb26f92, 0xb26ff5,
    // 0xb27027, 0xb27068, 0xb270e9, 0xb2711d, 0xb2713f, 0xb271a1.
    PropertyCacheWorld world;
    gSetCalls = gPosts = 0;
    CompareSides(ctx, 1500, [&](uint32_t) {
        world.SetUp();
        gHasSoundSystem = Roll(4) != 0;
        void *const cache = gPoster = Make(0xb2234c, &cGZSndPropertyCache::Create);
        LogObject(cache, cGZSndPropertyCache::kVTable);
        CallSlot<uint32_t>(cache, 1);
        for (uint32_t i = 0, operations = 5 + Roll(40); i < operations; ++i) {
            static const uint32_t kObjects[] = {1, 2, 0xcc3014ee, 0x80000003};
            const uint32_t object = kObjects[Roll(4)], key = gRng(), value = gRng(), operation = Roll(15);
            gz::AnyUint32 any(value);
            Log({0xffff0000 | operation});
            switch (operation) {
            case 0: LogQueries(cache, {1, 0x5d4c6b90, 0x5d4c6b91, 0}); break;
            case 1: Log({CallSlot<uint32_t>(cache, 1), CallSlot<uint32_t>(cache, 2)}); break;
            case 2: case 3: Log({CallSlot<bool>(cache, 3, object)}); break;
            case 4: Log({CallSlot<bool>(cache, 4, object)}); break;
            case 5: Log({CallSlot<bool>(cache, 5, object)}); break;
            case 6: Log({CallSlot<bool>(cache, 6, object, key, value)}); break;
            case 7: Log({CallSlot<bool>(cache, 7, object, key, &any)}); break;
            case 8: Log({CallSlot<bool>(cache, 8, object, key, &any)}); break;
            case 9: Log({CallSlot<bool>(cache, 9, object, key)}); break;
            case 10: Log({CallSlot<bool>(cache, 11, key, value)}); break;
            case 11: Log({CallSlot<bool>(cache, 12, key, &any)}); break;
            case 12: Log({CallSlot<bool>(cache, 13, key, &any)}); break;
            case 13: Log({CallSlot<bool>(cache, 14, key)}); break;
            default:
                gHasSoundSystem = true; // which isn't noticed when it wasn't there at first
                CallSlot<void>(cache, 17, key, object, value, i, operations);
                break;
            }
            LogObject(cache, cGZSndPropertyCache::kVTable);
            Log({static_cast<const uint32_t *>(cache)[4]}); // how many objects it has
            world.LogState();
        }
        Log({CallSlot<uint32_t>(cache, 2)});
        world.LogState();
    });
    fuzz::RequireOccurred(ctx, "a property set was asked", gSetCalls);
    fuzz::RequireOccurred(ctx, "an event was posted", gPosts);
}

// Ours only: the value goes, and the handlers hear of it.
DIFF_TEST(GZSndPropertyCache_RemoveValue, 0xb270b6)
{
    // Also: 0xb2703c.
    PropertyCacheWorld world;
    gOurs = true;
    gContext = &ctx;
    uint32_t removed = 0;
    for (const uint32_t seed : fuzz::Seeds(100)) {
        gRng.seed(seed);
        gLog.clear();
        world.SetUp();
        cGZSndPropertyCache *const cache = cGZSndPropertyCache::Create();
        gPoster = cache;
        cache->AddRef();
        const bool global = seed % 2 != 0;
        const uint32_t object = global ? 0xcc3014ee : 5, key = 0x1234 + seed;
        const bool result = global ? cache->RemoveGlobalValue(key) : cache->RemoveObjectValue(object, key);

        const Words log = gLog;
        std::mt19937 answers(seed); // the fakes' answers
        const bool found = answers() % 4 != 0, removes = found && answers() % 2 != 0;
        Words expected{0xa03, 0xebfee345, 0xac31543d, object, 0, 0xebb10cdd, 0, 0, 0};
        if (found) expected.insert(expected.end(), {0x904, object % 4, key});
        expected.insert(expected.end(), {0x310, 0xca232cf2, 1, key, object, 0, 0});
        if (global) expected.insert(expected.end(), {0x310, 0xca232cff, 1, key, 0, 0, 0});
        if (Differs(ctx, "the calls (expected, ours)", expected, log, seed)) return;
        if (result != (global || removes)) ctx.Fail("seed %u: %d", seed, result);
        removed += removes;
        cache->Release();
        for (const Object &properties : gProperties)
            if (properties.refs != 100) ctx.Fail("seed %u: a set has %d references", seed, properties.refs);
        ++ctx.cases;
    }
    fuzz::RequireOccurred(ctx, "a value was removed", removed);
}

DIFF_TEST(GZSndInstanceCache_Run, 0xb2231d)
{
    // Also reached: 0xb272c3, 0xb272dc, 0xb2732d, 0xb2734c, 0xb2739f, 0xb273ea, 0xb27436, 0xb27455, 0xb27470, 0xb27489, 0xb274ad,
    // 0xb274c4, 0xb27515, 0xb27541.
    using List = cIGZSndInstanceCache::InstanceList;
    const castest::LoggedAllocator service(ctx); // the lists' memory
    const GameHeap heap;
    uint32_t listed = 0, foundGroups = 0;
    CompareSides(ctx, 1500, [&](uint32_t) {
        castest::LoggedAllocator::log.clear();
        void *const cache = Make(0xb2231d, &cGZSndInstanceCache::Create);
        LogObject(cache, cGZSndInstanceCache::kVTable);
        CallSlot<uint32_t>(cache, 1);
        for (uint32_t i = 0, operations = 5 + Roll(60); i < operations; ++i) {
            const uint32_t group = Roll(5) * 0x40000001, instance = Roll(6), operation = Roll(14);
            Log({0xffff0000 | operation});
            switch (operation) {
            case 0: LogQueries(cache, {1, 0x3df613a1, 0x3df613a2, 0}); break;
            case 1: Log({CallSlot<uint32_t>(cache, 1), CallSlot<uint32_t>(cache, 2)}); break;
            case 2: Log({CallSlot<bool>(cache, 3, group)}); break;
            case 3: Log({CallSlot<bool>(cache, 4, group)}); break;
            case 4: Log({CallSlot<bool>(cache, 5, group)}); break;
            case 5: case 6: case 7: case 8: Log({CallSlot<bool>(cache, 6, group, instance)}); break;
            case 9: Log({CallSlot<bool>(cache, 7, group, instance)}); break;
            case 10: Log({CallSlot<bool>(cache, 8, group, instance)}); break;
            case 11: Log({CallSlot<List *>(cache, 9, group) != nullptr}); break;
            case 12: Log({CallSlot<bool>(cache, 10, instance)}); break;
            default: {
                uint32_t found = 0x5e5e;
                const bool ok = CallSlot<bool>(cache, 11, instance, &found);
                Log({ok, found});
                foundGroups += ok;
                break;
            }
            }
            LogObject(cache, cGZSndInstanceCache::kVTable);
            for (uint32_t each = 0; each < 5; ++each) {
                const List *const list = CallSlot<List *>(cache, 9, each * 0x40000001);
                Log({0xeeee0000 | uint32_t(list != nullptr)});
                if (!list) continue;
                gLog.insert(gLog.end(), list->begin(), list->end());
                listed += uint32_t(list->size());
            }
        }
        Log({CallSlot<uint32_t>(cache, 2), uint32_t(castest::LoggedAllocator::live.size())});
        for (const int64_t block : castest::LoggedAllocator::log) Log({uint32_t(block)});
    });
    fuzz::RequireOccurred(ctx, "a group had an instance", listed);
    fuzz::RequireOccurred(ctx, "an instance's group was found", foundGroups);
}

DIFF_TEST(GZSndDefaultEventHandler_Run, 0xb22307)
{
    // Also reached: 0xb275b1, 0xb27609, 0xb27642, 0xb27661, 0xb278e8, 0xb27920.
    Services services;
    gHandled = 0;
    CompareSides(ctx, 1500, [&](uint32_t) {
        SetUpServices(gCacheOwnerTable.slot, gSoundManagerTable.slot, nullptr, nullptr, nullptr);
        for (Object &sound : gSounds) sound.refs = 100, sound.face = {gSoundTable.slot, &sound};
        gPropertyCache.refs = 100, gPropertyCache.face = {gCacheTable.slot, &gPropertyCache};
        void *const handler = Make(0xb22307, &cGZSndDefaultEventHandler::Create);
        LogObject(handler, cGZSndDefaultEventHandler::kVTable);
        LogServiceRefs();
        CallSlot<uint32_t>(handler, 1);
        for (uint32_t i = 0; i < 12; ++i) {
            static const uint32_t kEvents[] = {1, 2, 4, 0xca3553d6, 0xca3553e7, 0xea355407, 0x0a35540c, 0x0a355411, 0x0a355417};
            if (Roll(8) == 0) {
                LogQueries(handler, {1, 0xbb523bb2, 0xbb523bb3, 0});
                Log({CallSlot<uint32_t>(handler, 1), CallSlot<uint32_t>(handler, 2)});
            }
            const uint32_t id = Roll(8) ? kEvents[Roll(9)] : Roll(2) ? Roll(8) : kEvents[Roll(9)] + 1;
            cGZSndEventStd *const event = new Event;
            event->AddRef();
            event->SetEventId(id);
            event->SetData1(Roll(5) ? gRng() : 0);
            if (Roll(2)) event->SetData2(Roll(4) ? gRng() : 0);
            if (Roll(2)) event->SetData3(gRng());
            Log({0xffff0000, id});
            Log({CallSlot<bool>(handler, 3, static_cast<cIGZUnknown *>(static_cast<cIGZSndEventStd *>(event)))});
            Log({event->Release()});
            for (const Object &sound : gSounds) Log({uint32_t(sound.refs)});
            Log({uint32_t(gPropertyCache.refs)});
            LogServiceRefs();
        }
        Log({CallSlot<uint32_t>(handler, 2)});
        LogServiceRefs();
    });
    fuzz::RequireOccurred(ctx, "an event did something", gHandled);
}

DIFF_TEST(GZSndSegmentDataSourceCreator_Run, 0xb22362)
{
    // Also reached: 0xb268ca, 0xb26909, 0xb26928, 0xb26947, 0xb26999, 0xb26c66, 0xb26c9e, 0xb26cb9.
    Services services;
    uint32_t xa = 0, wav = 0, others = 0;
    CompareSides(ctx, 3000, [&](uint32_t) {
        SetUpServices(nullptr, nullptr, nullptr, gRecordManagerTable.slot, gRegistryTable.slot);
        for (Object &source : gSources) source.refs = 100, source.face = {gSourceTable.slot, &source};
        gSegment.refs = 100;
        static Table segmentTable{};
        gSegment.face = {segmentTable.slot, &gSegment};
        void *const creator = Make(0xb22362, &cGZSndSegmentDataSourceCreator::Create);
        LogObject(creator, cGZSndSegmentDataSourceCreator::kVTable);
        LogServiceRefs();
        CallSlot<uint32_t>(creator, 1);
        for (uint32_t i = 0, operations = 3 + Roll(12); i < operations; ++i) {
            const uint32_t operation = Roll(8);
            Log({0xffff0000 | operation});
            if (operation == 0) {
                LogQueries(creator, {1, 0x9b75709e, 0x9b75709f, 0});
                Log({CallSlot<uint32_t>(creator, 1), CallSlot<uint32_t>(creator, 2)});
            } else if (operation < 4) {
                static const char *const kGroups[] = {"1", "0x2", "3", "0xffffffff", "4 "};
                cRZString text(kGroups[Roll(5)]);
                Log({CallSlot<bool>(creator, 4, Roll(6), static_cast<const cIGZString *>(&text))});
            } else if (operation == 4) {
                CallSlot<void>(creator, 5, Roll(6));
            } else {
                void *found = reinterpret_cast<void *>(uintptr_t(0x5e5e));
                const uint32_t iid = Roll(6) ? 0x3afd825f : 0x1234;
                const uint32_t low = gRng(), high = gRng();
                const bool made = CallSlot<bool>(creator, 3, low, high, 0u, 0u, iid, &found);
                Log({made});
                if (!made || found == reinterpret_cast<void *>(uintptr_t(0x5e5e))) continue;
                const uint32_t table = *static_cast<uint32_t *>(found);
                const bool isXa = vtpair::IsTable(table, cGZSndSegmentDataSourceXA::kVTable);
                const bool isWav = vtpair::IsTable(table, cGZSndSegmentWavDataSource::kVTable);
                Log({isXa, isWav, found == &gSources[0].face, found == &gSources[1].face});
                xa += isXa, wav += isWav, others += !isXa && !isWav;
                Log({CallSlot<uint32_t>(found, 2)});
            }
            for (const Object &source : gSources) Log({uint32_t(source.refs)});
            Log({uint32_t(gSegment.refs)});
            LogServiceRefs();
        }
        Log({CallSlot<uint32_t>(creator, 2)});
        LogServiceRefs();
    });
    fuzz::RequireOccurred(ctx, "an .xa source was made", xa);
    fuzz::RequireOccurred(ctx, "a .wav source was made", wav);
    fuzz::RequireOccurred(ctx, "the registry's source was taken", others);
}
