// Differential tests for cTSObjectFileRef (src/ts/cTSObjectFileRef.h): the factory 0x1f2a00, the constructor and the
// deleting destructor, every slot of the table 0xda6d14, the listing (0x1f3440) and the directory cache's Forget,
// Startup and Shutdown (0x1f3ca0, 0x1f3b70, 0x1f42b0).
//
// The world: a fake persist system (0x10faf6c) with its resource manager, package groups of 0-3 fake segments (a
// packed-file kind face or none, a path of each shape the game's segments answer or none, writable or not, a key list,
// records created as the record interface, the serial one, neither, or not at all), a table of records the manager
// opens (each answering the record interface, the serial one, neither, or failing to open, with a header, data and a
// name, some padded, empty or failing), the COM director (0x10c9390: records of class 0x2b70a71b, the string pool of
// class 0xf074e038), a fake string pool (0x10cc140) whose entries outlive both sides (one text, one address, so the
// pooled handles and the name map's hash agree), and a set of files behind cRZFile::PathExists (0x1c1242), PathDelete
// (0x1c2e25) and PathCreateOrTouch (0x1c116e), stood in for on both sides. The fakes model the producers
// the game uses here: cGZPersistResourceManager (OpenRecord, GetCachedKeyList, ForgetResource), the packed-file
// segments (cGZDBSegmentPackedFile: GetResourceKeyList applies the filter), cTSPersistDBRecord and cTSStringPool.
//
// Each run builds the same world for the original object (made by the original factory) and ours (cTSObjectFileRef::
// Create) and runs one random program of slot calls through the cITSObjectFileRef interface: results, out parameters
// (sentinel-filled), the object's fields after every call, the log of every mutating call into a fake, and at the end
// the directory cache's listings, the string pool's counts (after the program, after the release and after the cache
// is deleted), every record's and segment's reference count and contents, and the file set. Pure getters (GetKey,
// GetData, GetSize, GetSegmentPath, IsSegmentWritable, ...) are not logged: how often a getter is asked is not
// behaviour (docs/verification.md, narrowing); their effects are all in the compared state.
#include "difftest.h"
#include "game/game.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceKeyFilter.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/PathFileOps.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"
#include "code_patch.h"
#include "ts/cITSPersistDBRecord.h"
#include "ts/cTSDirectoryCache.h"
#include "ts/cTSObjectFileRef.h"
#include "vt_pairs.h"

#include <windows.h>

#include <algorithm>
#include <climits>
#include <cstring>
#include <deque>
#include <map>
#include <new>
#include <random>
#include <set>
#include <string>
#include <tuple>
#include <vector>

namespace {

using Key = cGZPersistResourceKey;
using Bytes = std::vector<uint8_t>;

constexpr uint32_t kITSRecordIid = 0x3b2271c0;
constexpr uint32_t kSerialRecordIid = 0xc56b8f08;
constexpr uint32_t kKindFaceIid = 0x3b2271bb;
constexpr uint32_t kRecordClass = 0x2b70a71b;
constexpr uint32_t kListedTypes[] = {0x42484156, 0x42434f4e, 0x4f424a44, 0x53545223, 0x54544142};
constexpr uint32_t kOtherType = 0x12345678;

uint32_t Fnv(const void *data, size_t size)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < size; ++i) h = (h ^ static_cast<const uint8_t *>(data)[i]) * 16777619u;
    return h;
}
uint32_t FnvText(const char *text)
{
    return text ? Fnv(text, std::strlen(text)) : 0;
}
std::string Hex(uint32_t v)
{
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, "%x", v);
    return buffer;
}

// ---- the log ----
enum Event : uint32_t {
    evDelete = 1, evCreateFile, evReleaseSegs, evFind, evAddPackage, evMgrForget, evMgrKeyList, evMgrOpen, evSegQI,
    evSegAutoOpen, evSegClose, evSegFlush, evSegKeyList, evSegCreate, evSegCloseRec, evSegDelete, evRecQI, evRecSetKey,
    evRecSetKey2, evRecClose, evRecSetHeader, evRecSetPos, evRecResize, evRecSetName, evSerGet, evSerSet, evCom, evIntern,
    evRelStr, evAcquire, evSetFlags, evPurge, evSegsForGroup, evCount
};
std::vector<uint32_t> gLog;
void Ev(uint32_t a, uint32_t b = 0, uint32_t c = 0, uint32_t d = 0)
{
    gLog.insert(gLog.end(), {a, b, c, d});
}

// ---- the allocator service (0x10c95d4): the key and segment vectors of both sides allocate through it ----
void *__fastcall AllocatorAlloc(void *, void *, uint32_t size)
{
    return HeapAlloc(GetProcessHeap(), 0, size ? size : 1);
}
void __fastcall AllocatorFree(void *, void *, void *block)
{
    HeapFree(GetProcessHeap(), 0, block);
}

// ---- the string pool (cTSStringPool: unique counted copies; entries stay at count 0, as with flag 1) ----
struct PoolEntry {
    std::string text;
    int32_t count = 0;
};
std::deque<PoolEntry> gPoolEntries; // never shrinks: the same text has the same address on both sides
struct FakePool {
    void **vt;
} gPool;
int32_t gPoolRefs;
uint32_t gPoolFlags;

PoolEntry &PoolFind(const char *text)
{
    for (PoolEntry &entry : gPoolEntries)
        if (entry.text == text) return entry;
    gPoolEntries.push_back(PoolEntry{text, 0});
    return gPoolEntries.back();
}
PoolEntry *PoolByAddress(const char *pooled)
{
    for (PoolEntry &entry : gPoolEntries)
        if (entry.text.c_str() == pooled) return &entry;
    return nullptr;
}
uint32_t __fastcall PoolAddRef(FakePool *, void *)
{
    return ++gPoolRefs;
}
uint32_t __fastcall PoolRelease(FakePool *, void *)
{
    return --gPoolRefs;
}
bool __fastcall PoolHasFlags(FakePool *, void *, uint32_t flags)
{
    return (gPoolFlags & flags) == flags;
}
void __fastcall PoolSetFlags(FakePool *, void *, uint32_t flags)
{
    Ev(evSetFlags, flags, static_cast<uint32_t>(gPoolRefs)); // the reference count orders it against AddRef
    gPoolFlags = flags;
}
void __fastcall PoolPurge(FakePool *, void *)
{
    Ev(evPurge, static_cast<uint32_t>(gPoolRefs)); // the reference count orders it against Release
}
const char *__fastcall PoolIntern(FakePool *, void *, const char *text)
{
    PoolEntry &entry = PoolFind(text);
    ++entry.count;
    Ev(evIntern, FnvText(text), entry.count);
    return entry.text.c_str();
}
void __fastcall PoolReleaseString(FakePool *, void *, const char *pooled)
{
    PoolEntry *entry = PoolByAddress(pooled);
    if (!entry) {
        Ev(evRelStr, 0xbad);
        return;
    }
    --entry->count;
    Ev(evRelStr, FnvText(pooled), static_cast<uint32_t>(entry->count));
}
cTSPooledString *__fastcall PoolAcquire(FakePool *self, void *, cTSPooledString *result, const char *text)
{
    PoolEntry &entry = PoolFind(text);
    ++entry.count;
    Ev(evAcquire, FnvText(text), entry.count);
    return new (result) cTSPooledString(entry.text.c_str(), reinterpret_cast<cITSStringPool *>(self), &entry.count);
}
std::string DumpPool()
{
    std::map<std::string, int32_t> counts;
    for (const PoolEntry &entry : gPoolEntries)
        if (entry.count) counts[entry.text] = entry.count;
    std::string out = "P";
    for (const auto &c : counts) out += "'" + c.first + "'=" + std::to_string(c.second) + ",";
    return out + " refs" + std::to_string(gPoolRefs) + " flags" + std::to_string(gPoolFlags);
}

// ---- records (cTSPersistDBRecord: the db face at +0, the record face at +4, the serial face at +8) ----
struct Rec {
    void *vtDb, *vtIts, *vtSerial;
    uint32_t id;
    int32_t refs;
    bool its, serial;  // the faces it answers
    bool nameFails;    // GetName answers false
    Key key;
    uint32_t header, position;
    Bytes raw;         // header, then data
    std::string name;
    Bytes serialOut;   // what SetFieldVoid wrote
    int closed;
};
std::deque<Rec> gRecs;
void *gRecDbVT[64], *gRecItsVT[64], *gRecSerialVT[64];

Rec *NewRec(bool its, bool serial)
{
    gRecs.emplace_back();
    Rec &r = gRecs.back();
    r.vtDb = gRecDbVT;
    r.vtIts = gRecItsVT;
    r.vtSerial = gRecSerialVT;
    r.id = static_cast<uint32_t>(gRecs.size());
    r.refs = 1;
    r.its = its;
    r.serial = serial;
    r.nameFails = false;
    r.key = Key{};
    r.header = r.position = 0;
    r.closed = 0;
    return &r;
}
cITSPersistDBRecord *ItsFace(Rec *r)
{
    return reinterpret_cast<cITSPersistDBRecord *>(&r->vtIts);
}
template <int Face> Rec *RecOf(void *face)
{
    return reinterpret_cast<Rec *>(static_cast<void **>(face) - Face);
}
uint32_t RecIdOfIts(const void *face)
{
    for (Rec &r : gRecs)
        if (&r.vtIts == face) return r.id;
    return face == reinterpret_cast<void *>(0x1234) ? 0x51 : 0xbad;
}
template <int Face> bool __fastcall RecQI(void *face, void *, uint32_t iid, void **out)
{
    Rec *r = RecOf<Face>(face);
    Ev(evRecQI, r->id, iid);
    if (iid == kITSRecordIid && r->its) {
        *out = &r->vtIts;
    } else if (iid == kSerialRecordIid && r->serial) {
        *out = &r->vtSerial;
    } else {
        return false;
    }
    ++r->refs;
    return true;
}
template <int Face> uint32_t __fastcall RecAddRef(void *face, void *)
{
    return static_cast<uint32_t>(++RecOf<Face>(face)->refs);
}
template <int Face> uint32_t __fastcall RecRelease(void *face, void *)
{
    return static_cast<uint32_t>(--RecOf<Face>(face)->refs);
}
template <int Face> const Key *__fastcall RecGetKey(void *face, void *)
{
    return &RecOf<Face>(face)->key;
}
template <int Face> void __fastcall RecSetKey(void *face, void *, const Key *key)
{
    Rec *r = RecOf<Face>(face);
    Ev(evRecSetKey, r->id, key->type, key->group);
    Ev(evRecSetKey2, key->instance, key->resource);
    r->key = *key;
}
bool __fastcall RecClose(void *face, void *)
{
    Rec *r = RecOf<0>(face);
    Ev(evRecClose, r->id);
    ++r->closed;
    return true;
}
uint8_t *__fastcall RecGetData(void *face, void *)
{
    Rec *r = RecOf<1>(face);
    return r->raw.data() + r->header;
}
uint32_t __fastcall RecGetDataSize(void *face, void *)
{
    Rec *r = RecOf<1>(face);
    return r->raw.size() > r->header ? static_cast<uint32_t>(r->raw.size()) - r->header : 0;
}
uint32_t __fastcall RecGetHeaderSize(void *face, void *)
{
    return RecOf<1>(face)->header;
}
void __fastcall RecSetHeaderSize(void *face, void *, uint32_t size)
{
    Rec *r = RecOf<1>(face);
    Ev(evRecSetHeader, r->id, size);
    r->header = size;
}
uint32_t __fastcall RecSetDataPosition(void *face, void *, uint32_t position)
{
    Rec *r = RecOf<1>(face);
    Ev(evRecSetPos, r->id, position);
    r->position = position;
    return position;
}
bool __fastcall RecResize(void *face, void *, uint32_t size)
{
    Rec *r = RecOf<1>(face);
    Ev(evRecResize, r->id, size);
    // cTSPersistDBRecord::Resize (src/ts/cTSPersistDBRecord.cpp, via Reserve) leaves new bytes as they were; 0xcd
    // stands in for that garbage, so a caller that relies on cleared bytes without clearing them shows.
    r->raw.resize(r->header + size, static_cast<uint8_t>(0xcd));
    return true;
}
bool __fastcall RecSetName(void *face, void *, const cIGZString *name)
{
    Rec *r = RecOf<1>(face);
    r->name = name->ToChar();
    Ev(evRecSetName, r->id, FnvText(r->name.c_str()));
    return true;
}
bool __fastcall RecGetName(void *face, void *, cIGZString *out)
{
    Rec *r = RecOf<1>(face);
    if (r->nameFails) return false;
    out->FromChar(r->name.c_str(), static_cast<uint32_t>(r->name.size()));
    return true;
}
bool __fastcall SerialGetField(void *face, void *, void *dst, uint32_t size)
{
    Rec *r = RecOf<2>(face);
    Ev(evSerGet, r->id, size);
    const size_t left = r->raw.size() > r->position ? r->raw.size() - r->position : 0;
    const size_t n = std::min<size_t>(size, left);
    if (n) std::memcpy(dst, r->raw.data() + r->position, n);
    r->position += static_cast<uint32_t>(n);
    return true;
}
bool __fastcall SerialSetField(void *face, void *, const void *src, uint32_t size)
{
    Rec *r = RecOf<2>(face);
    Ev(evSerSet, r->id, size, Fnv(src, size));
    r->serialOut.insert(r->serialOut.end(), static_cast<const uint8_t *>(src), static_cast<const uint8_t *>(src) + size);
    return true;
}
uint32_t __fastcall SerialGetSize(void *face, void *)
{
    return static_cast<uint32_t>(RecOf<2>(face)->raw.size());
}

// ---- the world's description, built once per seed and instantiated for each side ----
struct SegSpec {
    bool hasKind = false;
    uint32_t kind = 0;
    bool hasPath = false;
    std::string path;
    bool writable = false;
    std::vector<Key> keys;
    bool keyListFails = false;
    int create = 1; // CreateNewRecord: 0 fails, 1 record face, 2 serial, 3 neither
};
struct GroupSpec {
    uint32_t id;
    std::string name;
    std::vector<SegSpec> segs;
    int findSeg; // the segment FindSegment answers for the group's keys, -1 none
};
struct RecSpec {
    int faces; // 0 fails to open, 1 record face, 2 serial, 3 neither
    uint32_t header;
    Bytes raw;
    std::string name;
    bool nameFails;
};
using RecIndex = std::tuple<uint32_t, uint32_t, uint32_t>; // type, group, instance & 0xffff
struct Spec {
    std::vector<GroupSpec> groups;
    std::map<RecIndex, RecSpec> records;
    std::vector<Key> cachedKeys;
    bool cachedFails = false;
    std::set<std::string> files;
};

// ---- segments ----
struct Seg {
    void *vt, *vtKind;
    uint32_t id;
    int32_t refs, kindRefs;
    const SegSpec *spec;
};
std::deque<Seg> gSegs;
std::vector<std::vector<Seg *>> gGroupSegs;
const Spec *gSpec;
std::set<std::string> gFiles;
void *gSegVT[64], *gKindVT[64];

Seg *SegOf(void *p)
{
    return static_cast<Seg *>(p);
}
const GroupSpec *GroupById(uint32_t id, size_t *index = nullptr)
{
    for (size_t i = 0; i < gSpec->groups.size(); ++i)
        if (gSpec->groups[i].id == id) {
            if (index) *index = i;
            return &gSpec->groups[i];
        }
    return nullptr;
}
bool __fastcall SegQI(void *self, void *, uint32_t iid, void **out)
{
    Seg *s = SegOf(self);
    Ev(evSegQI, s->id, iid);
    if (iid != kKindFaceIid || !s->spec->hasKind) return false;
    *out = &s->vtKind;
    ++s->kindRefs;
    return true;
}
uint32_t __fastcall SegAddRef(void *self, void *)
{
    return static_cast<uint32_t>(++SegOf(self)->refs);
}
uint32_t __fastcall SegRelease(void *self, void *)
{
    return static_cast<uint32_t>(--SegOf(self)->refs);
}
bool __fastcall SegAutoOpen(void *self, void *, bool read, bool write)
{
    Ev(evSegAutoOpen, SegOf(self)->id, read, write);
    return true;
}
uint8_t __fastcall SegClose(void *self, void *)
{
    Ev(evSegClose, SegOf(self)->id);
    return 1;
}
uint8_t __fastcall SegFlush(void *self, void *)
{
    Ev(evSegFlush, SegOf(self)->id);
    return 1;
}
// cGZDBSegmentPackedFile::GetResourceKeyList: appends the keys the filter includes (all without one), answers how many.
uint32_t AppendKeys(const std::vector<Key> &keys, cIGZPersistResourceKeyList *list, cIGZPersistResourceKeyFilter *filter)
{
    uint32_t added = 0;
    for (const Key &key : keys) {
        if (filter && !filter->IsKeyIncluded(reinterpret_cast<const uint32_t *>(&key))) continue;
        list->push_back(key);
        ++added;
    }
    return added;
}
uint32_t __fastcall SegKeyList(void *self, void *, cIGZPersistResourceKeyList *list, cIGZPersistResourceKeyFilter *filter)
{
    Seg *s = SegOf(self);
    Ev(evSegKeyList, s->id, filter != nullptr);
    if (s->spec->keyListFails) return 0;
    return AppendKeys(s->spec->keys, list, filter);
}
bool __fastcall SegCreate(void *self, void *, const Key *key, void **out)
{
    Seg *s = SegOf(self);
    Ev(evSegCreate, s->id, key->type, key->group);
    Ev(evSegCreate, key->instance, key->resource);
    if (s->spec->create == 0) return false;
    Rec *r = NewRec(s->spec->create == 1, s->spec->create == 2);
    r->key = *key;
    *out = &r->vtDb;
    return true;
}
bool __fastcall SegCloseRecord(void *self, void *, void *record)
{
    Rec *r = RecOf<0>(record);
    Ev(evSegCloseRec, SegOf(self)->id, r->id, Fnv(r->raw.data(), r->raw.size()));
    Ev(evSegCloseRec, Fnv(r->serialOut.data(), r->serialOut.size()), static_cast<uint32_t>(r->raw.size()));
    return true;
}
bool __fastcall SegDeleteRecord(void *self, void *, const Key *key)
{
    Ev(evSegDelete, SegOf(self)->id, key->type, key->group);
    Ev(evSegDelete, key->instance, key->resource);
    return true;
}
uint32_t __fastcall KindAddRef(void *face, void *)
{
    return static_cast<uint32_t>(++reinterpret_cast<Seg *>(static_cast<void **>(face) - 1)->kindRefs);
}
uint32_t __fastcall KindRelease(void *face, void *)
{
    return static_cast<uint32_t>(--reinterpret_cast<Seg *>(static_cast<void **>(face) - 1)->kindRefs);
}
uint32_t __fastcall KindGetKind(void *face, void *)
{
    return reinterpret_cast<Seg *>(static_cast<void **>(face) - 1)->spec->kind;
}

// ---- the persist system and its resource manager ----
struct Plain {
    void *vt;
} gPersist, gManager, gFramework;
void *gPersistVT[64], *gManagerVT[64], *gFrameworkVT[64], *gDirectorVT[64];

void *__fastcall PersistGetManager(Plain *, void *)
{
    return &gManager;
}
uint32_t __fastcall PersistGroupForPath(Plain *, void *, const cIGZString *path)
{
    for (const GroupSpec &group : gSpec->groups)
        if (_stricmp(group.name.c_str(), path->ToChar()) == 0) return group.id;
    return 0x7000 | (FnvText(path->ToChar()) & 0xff);
}
uint32_t __fastcall PersistPackedFileGroup(Plain *, void *, uint32_t group)
{
    return group ^ 0x5a5a0000;
}
uint8_t __fastcall PersistReleaseSegments(Plain *, void *, const cIGZString *path, uint32_t flag)
{
    Ev(evReleaseSegs, FnvText(path->ToChar()), flag);
    return 1;
}
uint8_t __fastcall PersistIsWritable(Plain *, void *, void *segment)
{
    return SegOf(segment)->spec->writable;
}
uint8_t __fastcall PersistSegmentPath(Plain *, void *, void *segment, cIGZString *path)
{
    const SegSpec *spec = SegOf(segment)->spec;
    if (!spec->hasPath) return 0;
    path->FromChar(spec->path.c_str(), static_cast<uint32_t>(spec->path.size()));
    return 1;
}
uint8_t __fastcall PersistFindSegment(Plain *, void *, const uint32_t *key, uint32_t iid, void **out)
{
    Ev(evFind, key[0], key[1], key[2]);
    Ev(evFind, key[3], iid);
    size_t index;
    const GroupSpec *group = GroupById(key[1], &index);
    if (!group || group->findSeg < 0) return 0;
    Seg *s = gGroupSegs[index][static_cast<size_t>(group->findSeg)];
    ++s->refs;
    *out = s;
    return 1;
}
uint8_t __fastcall PersistAddPackage(Plain *, void *, cIGZString *path)
{
    Ev(evAddPackage, FnvText(path->ToChar()));
    return 1;
}
using SegmentList = std::vector<cRZAutoRefCount<cIGZPersistDBSegment>, GZServiceAllocator<cRZAutoRefCount<cIGZPersistDBSegment>>>;
void __fastcall PersistSegmentsForGroup(Plain *, void *, uint32_t group, SegmentList *out)
{
    Ev(evSegsForGroup, group);
    size_t index;
    if (!GroupById(group, &index)) return;
    for (Seg *s : gGroupSegs[index]) out->emplace_back(reinterpret_cast<cIGZPersistDBSegment *>(s));
}
uint8_t __fastcall ManagerForget(Plain *, void *, const Key *key)
{
    Ev(evMgrForget, key->type, key->group, key->instance);
    return 1;
}
uint32_t __fastcall ManagerCachedKeys(Plain *, void *, cIGZPersistResourceKeyList *list, cIGZPersistResourceKeyFilter *filter)
{
    Ev(evMgrKeyList, filter != nullptr);
    if (gSpec->cachedFails) return 0;
    return AppendKeys(gSpec->cachedKeys, list, filter);
}
uint8_t __fastcall ManagerOpen(Plain *, void *, const Key *key, void **out, uint32_t write)
{
    Ev(evMgrOpen, key->type, key->group, key->instance);
    Ev(evMgrOpen, key->resource, write);
    const auto found = gSpec->records.find(RecIndex{key->type, key->group, key->instance & 0xffff});
    if (found == gSpec->records.end() || found->second.faces == 0) return 0;
    const RecSpec &spec = found->second;
    Rec *r = NewRec(spec.faces == 1, spec.faces == 2);
    r->key = *key;
    r->header = spec.header;
    r->raw = spec.raw;
    r->name = spec.name;
    r->nameFails = spec.nameFails;
    *out = &r->vtDb;
    return 1;
}

// ---- the COM director's framework ----
bool __fastcall FrameworkGetClassObject(Plain *, void *, uint32_t classId, uint32_t iid, void **out)
{
    Ev(evCom, classId, iid);
    if (classId == kRecordClass) {
        Rec *r = NewRec(true, false);
        *out = iid == kITSRecordIid ? &r->vtIts : &r->vtDb;
        return true;
    }
    if (classId == cITSStringPool::kClassId) {
        ++gPoolRefs;
        *out = &gPool;
        return true;
    }
    return false;
}
void *__fastcall DirectorFramework(void *, void *)
{
    return &gFramework;
}

// ---- the file system ----
bool __cdecl StandPathExists(const cIGZString &path)
{
    return gFiles.count(path.ToChar()) != 0;
}
bool __cdecl StandPathDelete(const cIGZString *path)
{
    Ev(evDelete, FnvText(path->ToChar()));
    return gFiles.erase(path->ToChar()) != 0;
}
bool __cdecl StandCreateFile(const cIGZString *path, bool truncate)
{
    Ev(evCreateFile, FnvText(path->ToChar()), truncate);
    gFiles.insert(path->ToChar());
    return true;
}

template <typename T> void *P(T fn)
{
    return reinterpret_cast<void *>(fn);
}

// Installs the fakes for the life of the object and restores every cell afterwards.
class Fixture {
public:
    explicit Fixture(difftest::Context &ctx)
        : mCtx(ctx), mExists(0x1c1242, &cRZFile::PathExists, &StandPathExists),
          mDelete(0x1c2e25, &PathDelete, &StandPathDelete),
          mCreate(0x1c116e, &PathCreateOrTouch, &StandCreateFile)
    {
        mAllocatorVT[3] = P(&AllocatorAlloc);
        mAllocatorVT[4] = P(&AllocatorFree);
        mAllocator = mAllocatorVT;
        static void *poolVT[16];
        poolVT[1] = P(&PoolAddRef);
        poolVT[2] = P(&PoolRelease);
        poolVT[3] = P(&PoolHasFlags);
        poolVT[4] = P(&PoolSetFlags);
        poolVT[5] = P(&PoolPurge);
        poolVT[6] = P(&PoolIntern);
        poolVT[7] = P(&PoolReleaseString);
        poolVT[8] = P(&PoolAcquire);
        gPool.vt = poolVT;
        for (void **vt : {gRecDbVT, gRecItsVT, gRecSerialVT}) (void)vt;
        gRecDbVT[0] = P(&RecQI<0>);
        gRecDbVT[1] = P(&RecAddRef<0>);
        gRecDbVT[2] = P(&RecRelease<0>);
        gRecDbVT[3] = P(&RecGetKey<0>);
        gRecDbVT[4] = P(&RecSetKey<0>);
        gRecDbVT[6] = P(&RecClose);
        gRecItsVT[0] = P(&RecQI<1>);
        gRecItsVT[1] = P(&RecAddRef<1>);
        gRecItsVT[2] = P(&RecRelease<1>);
        gRecItsVT[9] = P(&RecGetData);
        gRecItsVT[10] = P(&RecGetDataSize);
        gRecItsVT[12] = P(&RecGetHeaderSize);
        gRecItsVT[13] = P(&RecSetHeaderSize);
        gRecItsVT[16] = P(&RecSetDataPosition);
        gRecItsVT[21] = P(&RecResize);
        gRecItsVT[22] = P(&RecSetName);
        gRecItsVT[23] = P(&RecGetName);
        gRecItsVT[24] = P(&RecGetKey<1>);
        gRecItsVT[25] = P(&RecSetKey<1>);
        gRecSerialVT[0] = P(&RecQI<2>);
        gRecSerialVT[1] = P(&RecAddRef<2>);
        gRecSerialVT[2] = P(&RecRelease<2>);
        gRecSerialVT[27] = P(&SerialGetField);
        gRecSerialVT[51] = P(&SerialSetField);
        gRecSerialVT[52] = P(&SerialGetSize);
        gSegVT[0] = P(&SegQI);
        gSegVT[1] = P(&SegAddRef);
        gSegVT[2] = P(&SegRelease);
        gSegVT[6] = P(&SegAutoOpen);
        gSegVT[9] = P(&SegClose);
        gSegVT[10] = P(&SegFlush);
        gSegVT[19] = P(&SegKeyList);
        gSegVT[23] = P(&SegCreate);
        gSegVT[24] = P(&SegCloseRecord);
        gSegVT[26] = P(&SegDeleteRecord);
        gKindVT[1] = P(&KindAddRef);
        gKindVT[2] = P(&KindRelease);
        gKindVT[6] = P(&KindGetKind);
        gPersistVT[3] = P(&PersistGetManager);
        gPersistVT[11] = P(&PersistGroupForPath);
        gPersistVT[14] = P(&PersistPackedFileGroup);
        gPersistVT[25] = P(&PersistReleaseSegments);
        gPersistVT[28] = P(&PersistIsWritable);
        gPersistVT[31] = P(&PersistSegmentPath);
        gPersistVT[34] = P(&PersistFindSegment);
        gPersistVT[46] = P(&PersistAddPackage);
        gPersistVT[48] = P(&PersistSegmentsForGroup);
        gManagerVT[10] = P(&ManagerForget);
        gManagerVT[16] = P(&ManagerCachedKeys);
        gManagerVT[39] = P(&ManagerOpen);
        gFrameworkVT[3] = P(&FrameworkGetClassObject);
        gDirectorVT[12] = P(&DirectorFramework);
        gPersist.vt = gPersistVT;
        gManager.vt = gManagerVT;
        gFramework.vt = gFrameworkVT;

        Save(0x10c95d4, &mAllocator);
        Save(0x10c95d8, reinterpret_cast<void *>(static_cast<intptr_t>(INT_MIN)));
        Save(0x10c9390, gDirectorVT);
        Save(0x10c93f4, reinterpret_cast<void *>(static_cast<intptr_t>(INT32_MIN)));
        Save(0x10faf6c, &gPersist);
        Save(0x10cc13c, nullptr);
        Save(0x10cc140, &gPool);
    }
    Fixture(const Fixture &) = delete;
    Fixture &operator=(const Fixture &) = delete;
    ~Fixture()
    {
        for (auto it = mSaved.rbegin(); it != mSaved.rend(); ++it) *mCtx.image.At<void *>(it->first) = it->second;
    }

private:
    void Save(uint32_t rva, void *value)
    {
        mSaved.emplace_back(rva, *mCtx.image.At<void *>(rva));
        *mCtx.image.At<void *>(rva) = value;
    }
    difftest::Context &mCtx;
    shape::StandIn mExists, mDelete, mCreate;
    void *mAllocatorVT[8] = {};
    void *mAllocator = nullptr;
    std::vector<std::pair<uint32_t, void *>> mSaved;
};

// Resets the fakes to the world of `spec` for one side.
void Instantiate(const Spec &spec)
{
    gSpec = &spec;
    gLog.clear();
    gLog.reserve(1 << 14);
    gRecs.clear();
    gSegs.clear();
    gGroupSegs.assign(spec.groups.size(), {});
    for (size_t g = 0; g < spec.groups.size(); ++g)
        for (const SegSpec &segSpec : spec.groups[g].segs) {
            gSegs.push_back(Seg{gSegVT, gKindVT, static_cast<uint32_t>(gSegs.size() + 1), 0, 0, &segSpec});
            gGroupSegs[g].push_back(&gSegs.back());
        }
    gFiles = spec.files;
    for (PoolEntry &entry : gPoolEntries) entry.count = 0;
    gPoolRefs = 1;
    gPoolFlags = 1;
}

std::string DumpLog()
{
    std::string out = "E";
    for (uint32_t word : gLog) out += Hex(word) + ",";
    return out;
}

std::string DumpWorld()
{
    std::string out = "R";
    for (const Rec &r : gRecs) {
        out += std::to_string(r.id) + ":" + std::to_string(r.refs) + "/" + std::to_string(r.closed) + " " + Hex(r.key.type) + "." +
               Hex(r.key.group) + "." + Hex(r.key.instance) + "." + Hex(r.key.resource) + " h" + Hex(r.header) + " p" +
               Hex(r.position) + " d" + Hex(Fnv(r.raw.data(), r.raw.size())) + "/" + Hex(static_cast<uint32_t>(r.raw.size())) +
               " s" + Hex(Fnv(r.serialOut.data(), r.serialOut.size())) + " n'" + r.name + "';";
    }
    out += " S";
    for (const Seg &s : gSegs) out += std::to_string(s.id) + ":" + std::to_string(s.refs) + "/" + std::to_string(s.kindRefs) + ",";
    out += " F";
    for (const std::string &file : gFiles) out += file + ";";
    return out;
}

// A pooled handle as text, with a mark when it is not a handle on the fake pool's entry.
std::string HandleText(const cTSPooledString &handle)
{
    struct Raw {
        const char *text;
        void *pool;
        int32_t *count;
    } raw;
    std::memcpy(&raw, &handle, sizeof raw);
    PoolEntry *entry = PoolByAddress(raw.text);
    std::string out = entry ? "'" + entry->text + "'" : "?";
    if (raw.pool != &gPool || !entry || raw.count != &entry->count) out += "!";
    return out;
}

std::string DumpCache(cTSDirectoryCache *cache)
{
    std::string out = "C";
    std::map<uint32_t, const cTSDirectoryCache::Listing *> groups;
    for (const auto &g : cache->mListings) groups[g.first] = &g.second;
    for (const auto &g : groups) {
        out += "[" + Hex(g.first);
        std::map<uint32_t, const cTSDirectoryCache::TypeEntry *> types;
        for (const auto &t : *g.second) types[t.first] = &t.second;
        for (const auto &t : types) {
            out += " " + Hex(t.first) + "{";
            std::map<uint16_t, std::string> byInstance;
            for (const auto &e : t.second->mNameByInstance) byInstance[e.first] = HandleText(e.second);
            for (const auto &e : byInstance) out += Hex(e.first) + "=" + e.second + ",";
            out += "|";
            std::map<std::string, uint16_t> byName;
            for (const auto &e : t.second->mInstanceByName) byName[HandleText(e.first)] = e.second;
            for (const auto &e : byName) out += e.first + "=" + Hex(e.second) + ",";
            out += "}";
        }
        out += "]";
    }
    return out;
}

// The object's fields (not its table word), read as the layout both sides share: the original's object is not ours.
struct ObjectFields {
    uint32_t tableWord;
    uint32_t group;
    const char *name;
    uint16_t bits;
    uint16_t refs;
};
static_assert(sizeof(ObjectFields) == sizeof(cTSObjectFileRef));
std::string DumpObject(const cITSObjectFileRef *object)
{
    ObjectFields fields;
    std::memcpy(&fields, object, sizeof fields);
    // bits 5-13: unused, and the original's factory leaves them as the allocation had them (mask 0xffff3fe8)
    const uint32_t bits = fields.bits & ~0x3fe0u;
    PoolEntry *entry = fields.name ? PoolByAddress(fields.name) : nullptr;
    return " o" + Hex(fields.group) + "," +
           (fields.name ? entry ? "'" + entry->text + "'" : std::string("?") : std::string("-")) + "," + Hex(bits) + "," +
           Hex(fields.refs);
}

// ---- the world generator ----
using Rng = std::mt19937;

uint32_t Pick(Rng &rng, uint32_t n)
{
    return static_cast<uint32_t>(rng() % n);
}
std::string SegmentPath(Rng &rng, const std::string &name, bool *hasPath)
{
    *hasPath = true;
    switch (Pick(rng, 12)) {
    case 0: return "C:\\Games\\" + name + ".package";
    case 1: return "C:\\Games\\" + name + "\\";
    case 2: return "C:\\Games\\" + name + "\\*";
    case 3: return "C:/Games/" + name;
    case 4: return name + ".a.b";
    case 5: return "C:\\A+B\\" + name + ".package";
    case 6: return "";
    case 7: return "C:\\Games\\" + name + "/";
    // GetPath puts '+' before the segment path and GetFileName keeps its second '+' token: paths with a '+' of their
    // own (a folder suffix on the second token, a doubled leading '+', a "\*" folder) reach every step of that.
    case 8: return "C:\\Games\\" + name + "+inner\\";
    case 9: return "+C:\\Games\\" + name + ".package+x";
    case 10: return "C:\\Games+" + name + "\\*";
    default: *hasPath = false; return "";
    }
}
uint32_t AnyType(Rng &rng)
{
    const uint32_t i = Pick(rng, 7);
    return i < 5 ? kListedTypes[i] : kOtherType;
}
uint32_t AnyInstance(Rng &rng)
{
    switch (Pick(rng, 4)) {
    case 0: return 0xffff0000u | Pick(rng, 6);
    case 1: return 0x00010000u | Pick(rng, 6);
    default: return Pick(rng, 6);
    }
}
const char *const kNames[] = {"Dup", "Dup1", "Dup2", "Name1", "Name3", "Pad2", "", "Missing", "Dup3"};

std::string RecordName(Rng &rng, uint32_t instance)
{
    switch (Pick(rng, 9)) {
    case 0: return "Dup";
    case 1: return "Dup1";
    case 2: return "Dup2";
    case 3: return " Pad" + std::to_string(instance) + "\t ";
    case 4: return "";
    case 5: return "   ";
    case 6: return std::string(0x48, 'L') + std::to_string(instance);
    default: return "Name" + std::to_string(instance);
    }
}

Spec MakeSpec(Rng &rng)
{
    Spec spec;
    const uint32_t groupCount = 2 + Pick(rng, 3);
    for (uint32_t g = 0; g < groupCount; ++g) {
        GroupSpec group;
        group.id = 0x1000 + g;
        group.name = "pkg" + std::to_string(g);
        const uint32_t segs = g == 0 ? 1 + Pick(rng, 3) : Pick(rng, 4);
        for (uint32_t s = 0; s < segs; ++s) {
            SegSpec seg;
            seg.hasKind = Pick(rng, 10) < 7;
            seg.kind = Pick(rng, 8);
            seg.path = SegmentPath(rng, group.name, &seg.hasPath);
            seg.writable = Pick(rng, 3) != 0;
            const uint32_t keys = Pick(rng, 8);
            for (uint32_t k = 0; k < keys; ++k) {
                const uint32_t keyGroup = Pick(rng, 5) == 0 ? 0x1000 + Pick(rng, 4) : group.id;
                seg.keys.push_back(Key{AnyType(rng), keyGroup, AnyInstance(rng), Pick(rng, 2)});
            }
            seg.keyListFails = Pick(rng, 10) == 0;
            const uint32_t create = Pick(rng, 10);
            seg.create = create == 0 ? 0 : create < 6 ? 1 : create < 9 ? 2 : 3;
            group.segs.push_back(seg);
        }
        group.findSeg = group.segs.empty() || Pick(rng, 6) == 0 ? -1 : static_cast<int>(Pick(rng, static_cast<uint32_t>(group.segs.size())));
        spec.groups.push_back(group);
    }
    for (const GroupSpec &group : spec.groups)
        for (uint32_t t = 0; t < 7; ++t) {
            const uint32_t type = t < 5 ? kListedTypes[t] : t == 5 ? kOtherType : 0;
            for (uint32_t instance = 0; instance < 6; ++instance) {
                if (Pick(rng, 4) == 0) continue;
                RecSpec rec;
                const uint32_t faces = Pick(rng, 10);
                rec.faces = faces == 0 ? 0 : faces < 6 ? 1 : faces < 9 ? 2 : 3;
                rec.header = Pick(rng, 3) == 0 ? Pick(rng, 9) : 0;
                const uint32_t size = rec.header + (Pick(rng, 4) == 0 ? Pick(rng, 0x40) : 0x40 + Pick(rng, 0x40));
                for (uint32_t i = 0; i < size; ++i) rec.raw.push_back(static_cast<uint8_t>(rng()));
                rec.name = RecordName(rng, instance);
                rec.nameFails = Pick(rng, 10) == 0;
                spec.records[RecIndex{type, group.id, instance}] = rec;
            }
        }
    const uint32_t cached = Pick(rng, 8);
    for (uint32_t k = 0; k < cached; ++k)
        spec.cachedKeys.push_back(Key{AnyType(rng), 0x1000 + Pick(rng, 5), AnyInstance(rng), Pick(rng, 2)});
    spec.cachedFails = Pick(rng, 6) == 0;
    for (uint32_t g = 0; g < 5; ++g)
        if (Pick(rng, 2)) spec.files.insert("C:\\Games\\pkg" + std::to_string(g) + ".package");
    if (Pick(rng, 2)) spec.files.insert("D:/x/pkg1.dat");
    return spec;
}

// ---- one program of slot calls ----
// The slots, by table 0xda6d14 index: 0 QueryInterface 0x1f40d0, 1 AddRef 0x1f24c0, 2 Release 0x1f4100,
// 3 CreatePackageFile 0x1f24e0, 4 DeletePackageFile 0x1f2670, 5 Open 0x1f3fa0, 6 BindFile 0x1f3d40, 7 Reopen 0x1f4220,
// 8 Close 0x1f42f0, 9 HasWritableSegment 0x1f4440, 10 GetPackedFileKind 0x1f3350, 12 GetPath 0x1f3030,
// 13 GetFileName 0x1f2d70, 14 GetDisplayName 0x1f38b0, 15 SetName 0x1f4090, 16 IsOpen 0x1f4430,
// 17 GetPackedFileGroup 0x1f3420, 18 OpenRecordByKey 0x1f2a60, 19 OpenRecord 0x1f2c20, 20 GetResourceName 0x1f3390,
// 21 OpenRecordByName 0x1f2c60, 22 GetInstanceForName 0x1f3240, 23 GetRecordName 0x1f3360,
// 24 GetRecordInstance 0x1f3220, 25 GetRecordType 0x1f3b50, 26 MakeUniqueName 0x1f28f0, 27 AddRecord 0x1f2150,
// 28 CommitRecord 0x1f4560, 29 DeleteRecord 0x1f4120, 30 CommitRecordAs 0x1f4230, 31 deleting destructor 0x1f20e0.
using Str = cRZString;

std::string AnyPath(Rng &rng)
{
    switch (Pick(rng, 7)) {
    case 0: return "D:/x/pkg1.dat";
    case 1: return "new5";
    default: return "C:\\Games\\pkg" + std::to_string(Pick(rng, 5)) + ".package";
    }
}
uint32_t AnyGroup(Rng &rng)
{
    return Pick(rng, 8) == 0 ? 0x7777 : 0x1000 + Pick(rng, 5);
}
uint32_t AnyMode(Rng &rng)
{
    const uint32_t modes[] = {0, 1, 2, 3, 4, 0x13, 0xffff};
    return modes[Pick(rng, 7)];
}
uint32_t AnyOpType(Rng &rng)
{
    return Pick(rng, 9) == 0 ? 0 : AnyType(rng);
}
// A name to look up: mostly one a listing holds (records' names trimmed), sometimes untrimmed, empty or absent.
std::string LookupName(Rng &rng)
{
    const std::string instance = std::to_string(Pick(rng, 6));
    switch (Pick(rng, 6)) {
    case 0: return "Name" + instance;
    case 1: return "Pad" + instance;
    case 2: return Pick(rng, 2) ? "Dup" : "Dup1";
    case 3: return std::string(0x48, 'L') + instance;
    case 4: return RecordName(rng, Pick(rng, 6));
    default: return kNames[Pick(rng, 9)];
    }
}
uint32_t AnyOpInstance(Rng &rng)
{
    const uint32_t i = Pick(rng, 8);
    return i < 6 ? i : i == 6 ? 0xffff0003u : 0x12345u;
}

// The coverage of the programs: the result classes each op reached, the events the fakes logged.
struct Coverage {
    std::set<std::pair<int, std::string>> results;
    std::set<uint32_t> events;
};

constexpr int kOps = 29;

// Runs one program on `object`; `rng` drives the program (seeded alike for both sides).
std::string RunProgram(cITSObjectFileRef *object, Rng &rng, int length, Coverage *coverage)
{
    std::string out;
    std::vector<Rec *> held; // records the program holds a reference on
    auto callerRecord = [&](bool allowNull) -> Rec * {
        if (allowNull && Pick(rng, 20) == 0) return nullptr;
        if (!held.empty() && Pick(rng, 2)) return held[Pick(rng, static_cast<uint32_t>(held.size()))];
        Rec *r = NewRec(true, Pick(rng, 2) != 0);
        r->key = Key{AnyType(rng), 0x1000 + Pick(rng, 4), Pick(rng, 6), Pick(rng, 2)};
        r->header = Pick(rng, 2) ? 0x40 : 0;
        const uint32_t size = r->header + Pick(rng, 0x50);
        for (uint32_t i = 0; i < size; ++i) r->raw.push_back(static_cast<uint8_t>(rng()));
        r->name = kNames[Pick(rng, 9)];
        r->nameFails = Pick(rng, 5) == 0;
        held.push_back(r);
        return r;
    };
    auto record = [&](bool ok, cITSPersistDBRecord *rec) {
        const uint32_t id = RecIdOfIts(rec);
        if (ok && id != 0x51 && id != 0xbad) held.push_back(&gRecs[id - 1]);
        return " r" + Hex(id);
    };
    for (int step = 0; step < length; ++step) {
        const int op = step == 0 ? (Pick(rng, 2) ? 2 : 3) : static_cast<int>(Pick(rng, kOps));
        std::string result;
        cRZString text;
        text.mString = "junk";
        cITSPersistDBRecord *rec = reinterpret_cast<cITSPersistDBRecord *>(0x1234);
        uint16_t instance16 = 0xbeef;
        uint32_t word = 0xdeadbeef;
        switch (op) {
        case 0: { Str path(AnyPath(rng)); result = Hex(object->CreatePackageFile(&path)); break; }
        case 1: { Str path(AnyPath(rng)); result = Hex(object->DeletePackageFile(&path)); break; }
        case 2: { const uint32_t g = AnyGroup(rng); result = Hex(object->Open(g, AnyMode(rng))); break; }
        case 3: { Str path(AnyPath(rng)); result = Hex(object->BindFile(&path, AnyMode(rng))); break; }
        case 4: result = Hex(object->Reopen()); break;
        case 5: result = Hex(object->Close(Pick(rng, 2) != 0)); break;
        case 6: result = Hex(object->HasWritableSegment()); break;
        case 7: result = Hex(object->GetPackedFileKind()); break;
        case 8: result = Hex(object->GetGroup()); break;
        case 9: result = Hex(object->GetPath(&text)); result += "'" + text.mString + "'"; break;
        case 10: object->GetFileName(&text); result = "'" + text.mString + "'"; break;
        case 11: result = Hex(object->GetDisplayName(&text)); result += "'" + text.mString + "'"; break;
        case 12: { Str name(kNames[Pick(rng, 9)]); object->SetName(&name); break; }
        case 13: result = Hex(object->IsOpen()); break;
        case 14: result = Hex(object->GetPackedFileGroup()); break;
        case 15: {
            const Key key{AnyType(rng), AnyGroup(rng), AnyOpInstance(rng), Pick(rng, 2)};
            const bool ok = object->OpenRecordByKey(&key, &rec);
            result = Hex(ok) + record(ok, rec);
            break;
        }
        case 16: {
            const uint32_t type = AnyOpType(rng);
            const bool ok = object->OpenRecord(type, AnyOpInstance(rng), &rec);
            result = Hex(ok) + record(ok, rec);
            break;
        }
        case 17: {
            const uint32_t type = AnyOpType(rng);
            result = Hex(object->GetResourceName(type, AnyOpInstance(rng), &text));
            result += "'" + text.mString + "'";
            break;
        }
        case 18: {
            const uint32_t type = AnyOpType(rng);
            Str name(LookupName(rng));
            const bool ok = object->OpenRecordByName(type, &name, &rec);
            result = Hex(ok) + record(ok, rec);
            break;
        }
        case 19: {
            const uint32_t type = AnyOpType(rng);
            Str name(LookupName(rng));
            result = Hex(object->GetInstanceForName(type, &name, &instance16));
            result += " i" + Hex(instance16);
            break;
        }
        case 20: object->GetRecordName(ItsFace(callerRecord(false)), &text); result = "'" + text.mString + "'"; break;
        case 21: object->GetRecordInstance(ItsFace(callerRecord(false)), &instance16); result = Hex(instance16); break;
        case 22: object->GetRecordType(ItsFace(callerRecord(false)), &word); result = Hex(word); break;
        case 23: {
            const uint32_t type = AnyOpType(rng);
            Str name(Pick(rng, 2) ? std::string(kNames[Pick(rng, 4)]) : RecordName(rng, Pick(rng, 6)));
            object->MakeUniqueName(type, &name);
            result = "'" + name.mString + "'";
            break;
        }
        case 24: case 27: {
            Rec *r = callerRecord(true);
            const uint32_t type = AnyOpType(rng);
            const uint32_t instance = AnyOpInstance(rng);
            Str name(Pick(rng, 4) ? std::string(kNames[Pick(rng, 9)]) : std::string(0x50, 'N'));
            const uint32_t flags = Pick(rng, 3);
            cITSPersistDBRecord *face = r ? ItsFace(r) : nullptr;
            result = Hex(op == 24 ? object->AddRecord(face, type, instance, &name, flags)
                                  : object->CommitRecordAs(face, type, instance, &name, flags));
            break;
        }
        case 25: result = Hex(object->CommitRecord(ItsFace(callerRecord(false)))); break;
        case 26: result = Hex(object->DeleteRecord(ItsFace(callerRecord(false)))); break;
        default: {
            void *face = reinterpret_cast<void *>(0x5678);
            const uint32_t iids[] = {cITSObjectFileRef::kIid, 1, 0x12345, 0xeb54e472};
            const bool ok = object->QueryInterface(iids[Pick(rng, 4)], &face);
            result = Hex(ok) + (face == object ? " self" : face == reinterpret_cast<void *>(0x5678) ? " sentinel" : " other");
            result += " a" + Hex(object->AddRef());
            result += " r" + Hex(object->Release());
            if (ok) result += " r" + Hex(object->Release());
            break;
        }
        }
        if (coverage) coverage->results.insert({op, result});
        out += std::to_string(op) + ":" + result + DumpObject(object) + "\n";
    }
    for (Rec *r : held) ItsFace(r)->Release();
    return out;
}

// One side: the world, the object (made by `create`), the program, everything observable.
template <typename Create>
std::string RunSide(const Spec &spec, uint32_t seed, int length, Create &&create, Coverage *coverage)
{
    Instantiate(spec);
    auto *cache = new cTSDirectoryCache;
    DirectoryCache() = cache;
    cITSObjectFileRef *object = create();
    std::string out = "init" + DumpObject(object) + "\n";
    object->AddRef();
    Rng rng(seed);
    out += RunProgram(object, rng, length, coverage);
    out += DumpCache(cache) + "\n" + DumpPool() + "\n";
    out += "release " + Hex(object->Release()) + "\n";
    out += DumpPool() + "\n" + DumpWorld() + "\n";
    delete cache;
    DirectoryCache() = nullptr;
    out += DumpPool() + "\n" + DumpLog();
    if (coverage)
        for (size_t i = 0; i < gLog.size(); i += 4) coverage->events.insert(gLog[i]);
    return out;
}

void Report(difftest::Context &ctx, const char *what, uint32_t seed, const std::string &original, const std::string &ours)
{
    ++ctx.cases;
    if (original == ours) return;
    size_t at = 0;
    while (at < original.size() && at < ours.size() && original[at] == ours[at]) ++at;
    const size_t from = at > 60 ? at - 60 : 0;
    ctx.Fail("%s seed %u differs at %zu:\n  original: %s\n  ours:     %s", what, seed, at, original.substr(from, 240).c_str(),
             ours.substr(from, 240).c_str());
}

using CreateFn = cITSObjectFileRef *(__cdecl *)();

} // namespace

// The factory, constructor, QueryInterface, AddRef, Release and the deleting destructor, with and without a name.
DIFF_TEST(ObjectFileRef_Lifecycle, 0x1f2a00)
{
    Fixture fixture(ctx);
    Rng specRng(7);
    const Spec spec = MakeSpec(specRng);
    for (int withName = 0; withName < 3; ++withName) {
        std::string sides[2];
        for (int side = 0; side < 2; ++side) {
            Instantiate(spec);
            cITSObjectFileRef *object = side == 0 ? ctx.Original<CreateFn>(0x1f2a00)() : cTSObjectFileRef::Create();
            std::string &out = sides[side];
            uint32_t words[4];
            std::memcpy(words, object, sizeof words);
            out += vtpair::Same(uint32_t(uintptr_t(GameAddress(cTSObjectFileRef::kVTable))), words[0]) ? "vt " : "vt? ";
            out += Hex(words[1]) + " " + Hex(words[2]) + " " + Hex(words[3] & ~0x3fe0u) + "\n"; // bits 5-13 unused (DumpObject)
            for (uint32_t iid : {cITSObjectFileRef::kIid, 1u, 0u, 0xeb54e472u, kITSRecordIid}) {
                void *face = reinterpret_cast<void *>(0x5678);
                const bool ok = object->QueryInterface(iid, &face);
                out += Hex(ok) + (face == object ? " self" : face == reinterpret_cast<void *>(0x5678) ? " sentinel" : " other") +
                       DumpObject(object) + "\n";
            }
            out += "a" + Hex(object->AddRef());
            out += " a" + Hex(object->AddRef());
            out += " r" + Hex(object->Release()) + "\n";
            if (withName) {
                Str name(withName == 1 ? "Name1" : "");
                object->SetName(&name);
                Str again("Dup");
                if (withName == 2) object->SetName(&again);
                if (withName == 2) *ctx.image.At<void *>(0x10cc140) = nullptr; // no pool at destruction: the name is kept
            }
            while (true) {
                uint16_t refs;
                std::memcpy(&refs, reinterpret_cast<uint8_t *>(object) + 0xe, 2);
                if (refs > 1) {
                    out += "r" + Hex(object->Release()) + DumpObject(object) + ",";
                    continue;
                }
                shape::DeleteRecorder deletes;
                deletes.Begin();
                const uint32_t last = object->Release();
                deletes.End();
                out += "last " + Hex(last) + (deletes.Deleted(object) ? " deleted" : " kept") + " n" + std::to_string(deletes.Count());
                deletes.Release();
                break;
            }
            *ctx.image.At<void *>(0x10cc140) = &gPool;
            out += "\n" + DumpPool() + "\n" + DumpLog();
        }
        Report(ctx, "lifecycle", static_cast<uint32_t>(withName), sides[0], sides[1]);
    }
}

// Random programs over every slot (0x1f24e0 ... 0x1f4560), the listing 0x1f3440 and Forget 0x1f3ca0.
DIFF_TEST(ObjectFileRef_Programs, 0x1f3440)
{
    Fixture fixture(ctx);
    Coverage coverage;
    for (uint32_t seed = 1; seed <= 400; ++seed) {
        Rng specRng(seed * 7919u);
        const Spec spec = MakeSpec(specRng);
        const int length = 10 + static_cast<int>(seed % 50);
        const std::string original =
            RunSide(spec, seed, length, [&] { return ctx.Original<CreateFn>(0x1f2a00)(); }, &coverage);
        const std::string ours = RunSide(spec, seed, length, [] { return cTSObjectFileRef::Create(); }, nullptr);
        Report(ctx, "program", seed, original, ours);
    }
    // Every op reached more than one result (each has a branch on what the world answers), and every fake was reached.
    for (int op = 0; op < kOps; ++op) {
        int distinct = 0;
        for (const auto &r : coverage.results) distinct += r.first == op;
        const bool fixed = op == 12 || op == 5; // SetName answers nothing, Close always 0
        if (distinct < (fixed ? 1 : 2)) ctx.Fail("op %d reached %d result(s)", op, distinct);
    }
    for (uint32_t ev = 1; ev < evCount; ++ev)
        if (ev != evSetFlags && ev != evPurge && !coverage.events.count(ev)) ctx.Fail("event %u never logged", ev);
}

// The cache's start-up and shut-down: the pool from the COM director with flag 1, a filled cache deleted.
DIFF_TEST(DirectoryCache_StartupShutdown, 0x1f3b70)
{
    Fixture fixture(ctx);
    Rng specRng(3);
    const Spec spec = MakeSpec(specRng);
    std::string sides[2];
    for (int side = 0; side < 2; ++side) {
        Instantiate(spec);
        gPoolRefs = 0;
        gPoolFlags = 0;
        ObjectStringPool() = nullptr;
        if (side == 0) ctx.Original<void(__cdecl *)()>(0x1f3b70)();
        else cTSDirectoryCache::Startup();
        std::string &out = sides[side];
        cTSDirectoryCache *cache = DirectoryCache();
        out += cache ? "cache " : "none ";
        if (cache) {
            uint32_t vt;
            std::memcpy(&vt, cache, 4);
            out += vtpair::Same(uint32_t(uintptr_t(GameAddress(cTSDirectoryCache::kVTable))), vt) ? "vt " : "vt? ";
            out += std::to_string(cache->mListings.size()) + " ";
            // A filled listing, so the shut-down's delete drops pooled handles.
            cTSDirectoryCache::TypeEntry &entry = cache->mListings[0x1000][kListedTypes[0]];
            cITSStringPool *pool = ObjectStringPool();
            const cTSPooledString name = pool->Acquire("Dup");
            entry.mNameByInstance[3] = name;
            entry.mInstanceByName[name] = 3;
            cache->mListings[0x1001];
        }
        out += (ObjectStringPool() == reinterpret_cast<cITSStringPool *>(&gPool) ? "pool " : "pool? ") + DumpPool() + "\n";
        if (side == 0) ctx.Original<void(__cdecl *)()>(0x1f42b0)();
        else cTSDirectoryCache::Shutdown();
        out += (DirectoryCache() ? "cache " : "none ") + std::string(ObjectStringPool() ? "pool " : "nopool ") + DumpPool() + "\n" + DumpLog();
        DirectoryCache() = nullptr;
    }
    Report(ctx, "startup", 0, sides[0], sides[1]);

    // Shutdown with no cache (Startup never ran, or ran out of memory): the null delete is skipped, the pool is still
    // purged and released.
    for (int side = 0; side < 2; ++side) {
        Instantiate(spec);
        DirectoryCache() = nullptr;
        ObjectStringPool() = reinterpret_cast<cITSStringPool *>(&gPool);
        gPoolRefs = 1;
        if (side == 0) ctx.Original<void(__cdecl *)()>(0x1f42b0)();
        else cTSDirectoryCache::Shutdown();
        sides[side] = (DirectoryCache() ? "cache " : "none ") + std::string(ObjectStringPool() ? "pool " : "nopool ") +
                      DumpPool() + "\n" + DumpLog();
    }
    ObjectStringPool() = reinterpret_cast<cITSStringPool *>(&gPool);
    Report(ctx, "shutdown without a cache", 0, sides[0], sides[1]);
}

// Forget (0x1f3ca0) on a filled cache: the group asked for, a group not there, the last group.
DIFF_TEST(DirectoryCache_Forget, 0x1f3ca0)
{
    Fixture fixture(ctx);
    Rng specRng(5);
    const Spec spec = MakeSpec(specRng);
    for (uint32_t group : {0x1000u, 0x1001u, 0x7777u}) {
        std::string sides[2];
        for (int side = 0; side < 2; ++side) {
            Instantiate(spec);
            auto *cache = new cTSDirectoryCache;
            for (uint32_t g : {0x1000u, 0x1001u, 0x1002u}) {
                const cTSPooledString name = ObjectStringPool()->Acquire(("G" + Hex(g)).c_str());
                cache->mListings[g][kListedTypes[g & 3]].mNameByInstance[uint16_t(g)] = name;
                cache->mListings[g][kListedTypes[g & 3]].mInstanceByName[name] = uint16_t(g);
            }
            const bool result = side == 0 ? ctx.Original<bool(__thiscall *)(cTSDirectoryCache *, uint32_t)>(0x1f3ca0)(cache, group)
                                          : cache->Forget(group);
            const bool again = side == 0 ? ctx.Original<bool(__thiscall *)(cTSDirectoryCache *, uint32_t)>(0x1f3ca0)(cache, 0x1002)
                                         : cache->Forget(0x1002);
            sides[side] = Hex(result) + Hex(again) + " " + DumpCache(cache) + " " + DumpPool() + " " + DumpLog();
            delete cache;
            sides[side] += " " + DumpPool();
        }
        Report(ctx, "forget", group, sides[0], sides[1]);
    }
}
