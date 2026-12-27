#include "ts/cTSObjectFileRef.h"

#include "game/vtable.h"
#include "gz/cGZPersistResourceKeyFilterByGroup.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZString.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSPersistDBSegment.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/PathFileOps.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "rz/cTSIniFile.h"
#include "ts/cITSPersistDBRecord.h"
#include "ts/cITSStringPool.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace {

constexpr uint32_t kITSSegmentIid = 0x3b2271bb;      // the segment's face that knows its packed-file kind
constexpr uint32_t kITSRecordIid = 0x3b2271c0;       // cITSPersistDBRecord
constexpr uint32_t kSerialRecordIid = 0xc56b8f08;    // cIGZPersistDBSerialRecord
constexpr uint32_t kRecordClass = 0x2b70a71b;        // cTSPersistDBRecord, a record held in memory
constexpr uint32_t kWritableSegmentIid = 0x656b8f0c; // what FindSegment asks the segment holding a key for

constexpr int32_t kNotFound = -0x62;
constexpr int32_t kNotWritable = -0x60;
constexpr int32_t kNoSegment = -0x5e;

// A record's name sits in front of its data, in a 0x40-byte field (cut, not terminated, when longer).
constexpr uint32_t kNameFieldSize = 0x40;

// The types whose records carry names worth listing (behaviour, constants, object definitions, text lists, tree
// tables); records of other types are listed only from the 0xffff0000 instance range.
constexpr uint32_t kListedTypes[] = {0x42484156, 0x42434f4e, 0x4f424a44, 0x53545223, 0x54544142};

using SegmentList = std::vector<cRZAutoRefCount<cIGZPersistDBSegment>, GZServiceAllocator<cRZAutoRefCount<cIGZPersistDBSegment>>>;

ifaces::cITSPersistSystem *PersistSystem()
{
    return CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

cIGZPersistResourceManager *ResourceManager(ifaces::cITSPersistSystem *persist)
{
    return As<cIGZPersistResourceManager>(persist->GetResourceManager());
}

ifaces::cIGZPersistDBSegment *AsSegment(cIGZPersistDBSegment *segment)
{
    return As<ifaces::cIGZPersistDBSegment>(segment);
}

// The file name of `path` (no drive, folder or extension): what the persist system names a package's group by.
cRZString PackageName(const cIGZString &path)
{
    cRZString name;
    const cRZString full(path.Data(), path.Strlen());
    cRZFileName::SplitInto(&full, nullptr, nullptr, &name, nullptr);
    return name;
}

// A folder segment's path ends in a separator, or in a separator and "*": drops them.
void TrimFolderSuffix(cRZString &path)
{
    if (rzstring::EndsWith(path, "/", 1, true) || rzstring::EndsWith(path, "\\", 1, true))
        path.Erase(path.Strlen() - 1, 0xffffffffu);
    else if (rzstring::EndsWith(path, "*", 1, true))
        path.Erase(path.Strlen() - 2, 0xffffffffu);
}

// The packed-file kind of the segment, when it has the face that knows it.
bool SegmentKind(cIGZPersistDBSegment *segment, uint32_t *kind)
{
    cRZAutoRefCount<cIGZUnknown> face;
    if (!segment->QueryInterface(kITSSegmentIid, face.AsPPVoid())) return false;
    *kind = As<ifaces::cITSPersistDBSegment>(face.Get())->GetKind();
    return true;
}

} // namespace

cITSObjectFileRef *__cdecl cTSObjectFileRef::Create()
{
    return new cTSObjectFileRef;
}

cTSObjectFileRef::cTSObjectFileRef() : mOpen(0), mMode(4), mUnused(0), mKind(0)
{
}

cTSObjectFileRef::~cTSObjectFileRef()
{
    if (mName && ObjectStringPool()) ObjectStringPool()->ReleaseString(mName);
}

bool cTSObjectFileRef::QueryInterface(uint32_t riid, void **out)
{
    if (riid != cITSObjectFileRef::kIid && riid != 1) return false;
    *out = static_cast<cITSObjectFileRef *>(this);
    AddRef();
    return true;
}

uint32_t cTSObjectFileRef::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSObjectFileRef::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

int32_t cTSObjectFileRef::CreatePackageFile(cIGZString *path)
{
    const bool existed = cRZFile::PathExists(*path);
    if (!existed) PathCreateOrTouch(path, false); // creates the empty file
    ifaces::cITSPersistSystem *persist = PersistSystem();
    persist->AddPackageFile(path);
    cRZString name = PackageName(*path);
    DirectoryCache()->Forget(persist->GetGroupIdForPath(&name));
    return existed ? -1 : 0;
}

int32_t cTSObjectFileRef::DeletePackageFile(cIGZString *path)
{
    if (!cRZFile::PathExists(*path)) return kNotFound;
    ifaces::cITSPersistSystem *persist = PersistSystem();
    persist->AddPackageFile(path);

    cIGZPersistResourceKeyList keys;
    cRZString name = PackageName(*path);
    cRZAutoRefCount<cIGZPersistResourceKeyFilter> filter(
        new cGZPersistResourceKeyFilterByGroup(persist->GetGroupIdForPath(&name)));
    if (ResourceManager(persist)->GetCachedKeyList(&keys, filter.Get()))
        for (const cGZPersistResourceKey &key : keys) ResourceManager(persist)->ForgetResource(key);

    persist->ReleaseSegmentsForFile(&name, 0);
    if (cRZFile::PathExists(*path)) PathDelete(path);
    DirectoryCache()->Forget(persist->GetGroupIdForPath(&name));
    return 0;
}

int32_t cTSObjectFileRef::Open(uint32_t group, uint32_t mode)
{
    mGroup = group;
    mMode = mode & 0xf;
    SegmentList segments;
    PersistSystem()->GetSegmentsForGroup(mGroup, &segments);
    if (segments.empty()) return kNotFound;
    for (const auto &segment : segments) {
        uint32_t kind;
        if (SegmentKind(segment.Get(), &kind)) mKind = kind & 3;
    }
    mOpen = 1;
    return 0;
}

int32_t cTSObjectFileRef::BindFile(cIGZString *path, uint32_t mode)
{
    const cRZString name = PackageName(*path);
    ifaces::cITSPersistSystem *persist = PersistSystem();
    mGroup = persist->GetGroupIdForPath(const_cast<cRZString *>(&name));
    bool found = false;
    mMode = mode & 0xf;
    SegmentList segments;
    persist->GetSegmentsForGroup(mGroup, &segments);
    if (segments.empty()) {
        if (mode & kModeCreate) CreatePackageFile(path);
    } else {
        found = true;
        for (const auto &segment : segments) {
            uint32_t kind;
            if (SegmentKind(segment.Get(), &kind)) mKind = kind & 3;
        }
    }
    // Mode bits 0-1 (create, or open regardless) make a reference to a package that has no segments yet.
    if ((mode & 3) == 0 && !found) return kNotFound;
    mOpen = 1;
    return 0;
}

int32_t cTSObjectFileRef::Reopen()
{
    return Open(mGroup, 0);
}

int32_t cTSObjectFileRef::Close(bool purge)
{
    ifaces::cITSPersistSystem *persist = PersistSystem();
    mOpen = 0;
    SegmentList segments;
    persist->GetSegmentsForGroup(mGroup, &segments);
    for (const auto &entry : segments) {
        const cRZAutoRefCount<cIGZPersistDBSegment> segment(entry.Get());
        if (!purge) {
            segment->Flush();
            continue;
        }
        cIGZPersistResourceKeyList keys;
        if (segment->GetResourceKeyList(&keys, nullptr))
            for (const cGZPersistResourceKey &key : keys) ResourceManager(persist)->ForgetResource(key);
        segment->Close();
        segment->AutoOpen(true, true);
    }
    return 0;
}

bool cTSObjectFileRef::HasWritableSegment()
{
    ifaces::cITSPersistSystem *persist = PersistSystem();
    SegmentList segments;
    persist->GetSegmentsForGroup(mGroup, &segments);
    for (const auto &segment : segments)
        if (persist->IsSegmentWritable(AsSegment(segment.Get()))) return true;
    return false;
}

uint32_t cTSObjectFileRef::GetPackedFileKind()
{
    return mKind;
}

uint32_t cTSObjectFileRef::GetGroup()
{
    return mGroup;
}

int32_t cTSObjectFileRef::GetPath(cIGZString *out)
{
    ifaces::cITSPersistSystem *persist = PersistSystem();
    out->Erase(0, 0xffffffffu);
    SegmentList segments;
    persist->GetSegmentsForGroup(mGroup, &segments);
    for (const auto &segment : segments) {
        cRZString path;
        if (persist->GetSegmentPath(AsSegment(segment.Get()), &path)) {
            out->Append(cRZString("+"));
            out->Append(path);
            return 0;
        }
    }
    return kNotFound;
}

void cTSObjectFileRef::GetFileName(cIGZString *out)
{
    cRZString path;
    GetPath(&path);
    if (!path.StartsWith("+", 1, true)) {
        out->Copy(path);
        return;
    }
    // "+<path>": the path, as its first '+'-delimited token (asked for twice, as the original does).
    cRZString file;
    auto *tokens = reinterpret_cast<cRZStringTokenizer *>(&path);
    tokens->NextToken('+', &file);
    tokens->NextToken('+', &file);
    TrimFolderSuffix(file);
    cRZString drive, folder, name, joined;
    cRZFileName::SplitInto(&file, &drive, &folder, &name, nullptr);
    JoinPath(&joined, &drive, &folder, &name, nullptr);
    out->Copy(joined);
}

int32_t cTSObjectFileRef::GetDisplayName(cIGZString *out)
{
    if (mName) {
        out->FromChar(mName);
        return 0;
    }
    ifaces::cITSPersistSystem *persist = PersistSystem();
    SegmentList segments;
    persist->GetSegmentsForGroup(mGroup, &segments);
    for (const auto &segment : segments) {
        cRZString path;
        if (!persist->GetSegmentPath(AsSegment(segment.Get()), &path)) continue;
        TrimFolderSuffix(path);
        cRZString name;
        cRZFileName::SplitInto(&path, nullptr, nullptr, &name, nullptr);
        const int32_t dot = name.Find(".", 0, true);
        if (dot == -1)
            out->Copy(name);
        else
            out->FromChar(name.Data(), static_cast<uint32_t>(dot));
        return 0;
    }
    return kNotFound;
}

void cTSObjectFileRef::SetName(cIGZString *name)
{
    cITSStringPool *pool = ObjectStringPool();
    if (mName) pool->ReleaseString(mName);
    mName = pool->Intern(name->ToChar());
}

bool cTSObjectFileRef::IsOpen()
{
    return mOpen;
}

uint32_t cTSObjectFileRef::GetPackedFileGroup()
{
    return PersistSystem()->GetPackedFileGroup(mGroup);
}

// The header of a record answered to the game covers the name field (or less, for a shorter record), and reading
// starts at the data.
static void PositionAtData(cITSPersistDBRecord *record)
{
    record->SetHeaderSize(std::min(record->GetHeaderSize() + record->GetDataSize(), kNameFieldSize));
    record->SetDataPosition(0);
}

bool cTSObjectFileRef::OpenRecordByKey(const cGZPersistResourceKey *key, cITSPersistDBRecord **out)
{
    cRZAutoRefCount<cIGZPersistDBRecord> record;
    if (!ResourceManager(PersistSystem())->OpenRecord(*key, record.AsOut(), 0))
        return false;
    if (void *face = nullptr; record->QueryInterface(kITSRecordIid, &face)) {
        *out = static_cast<cITSPersistDBRecord *>(face);
        PositionAtData(*out);
        return true;
    }
    // A serial record (a package's record read through its segment): copied into a record held in memory.
    cRZAutoRefCount<cIGZPersistDBSerialRecord> serial;
    if (!record->QueryInterface(kSerialRecordIid, serial.AsPPVoid())) return false;
    const uint32_t size = serial->GetSize();
    // ORIGINAL-BUG: the class object is not checked; a failed GetClassObject leaves *out null and Resize faults. The
    // record class is the persist code's own, registered for the game's whole run.
    GZCOM()->GetClassObject(kRecordClass, kITSRecordIid, out);
    (*out)->Resize(size);
    serial->GetFieldVoid((*out)->GetData(), size);
    (*out)->SetKey(record->GetKey());
    PositionAtData(*out);
    record->Close();
    return true;
}

bool cTSObjectFileRef::OpenRecord(uint32_t type, uint32_t instance, cITSPersistDBRecord **out)
{
    const cGZPersistResourceKey key{type, mGroup, instance & 0xffff, 0};
    return OpenRecordByKey(&key, out);
}

bool cTSObjectFileRef::GetResourceName(uint32_t type, uint32_t instance, cIGZString *out)
{
    cTSDirectoryCache::Listing *listing = GetListing();
    const auto entry = listing->find(type);
    if (entry == listing->end()) return false;
    const auto name = entry->second.mNameByInstance.find(static_cast<uint16_t>(instance));
    if (name == entry->second.mNameByInstance.end() || !name->second.Text()) return false;
    out->FromChar(name->second.Text());
    return true;
}

// The instance the package's listing has under `name` for `type`.
static bool FindInstance(cTSDirectoryCache::Listing *listing, uint32_t type, const cIGZString &name, uint16_t *instance)
{
    const auto entry = listing->find(type);
    if (entry == listing->end()) return false;
    const cTSPooledString key = ObjectStringPool()->Acquire(name.ToChar());
    const auto found = entry->second.mInstanceByName.find(key);
    if (found == entry->second.mInstanceByName.end()) return false;
    *instance = found->second;
    return true;
}

bool cTSObjectFileRef::OpenRecordByName(uint32_t type, cIGZString *name, cITSPersistDBRecord **out)
{
    uint16_t instance;
    if (!FindInstance(GetListing(), type, *name, &instance)) return false;
    return OpenRecord(type, instance, out);
}

bool cTSObjectFileRef::GetInstanceForName(uint32_t type, cIGZString *name, uint16_t *out)
{
    if (!name->Strlen()) return false;
    return FindInstance(GetListing(), type, *name, out);
}

void cTSObjectFileRef::GetRecordName(cITSPersistDBRecord *record, cIGZString *out)
{
    if (!record->GetName(out)) out->Erase(0, 0xffffffffu);
}

void cTSObjectFileRef::GetRecordInstance(cITSPersistDBRecord *record, uint16_t *out)
{
    *out = static_cast<uint16_t>(record->GetKey().instance);
}

void cTSObjectFileRef::GetRecordType(cITSPersistDBRecord *record, uint32_t *out)
{
    *out = record->GetKey().type;
}

void cTSObjectFileRef::MakeUniqueName(uint32_t type, cIGZString *name)
{
    cRZAutoRefCount<cITSPersistDBRecord> record;
    if (!OpenRecordByName(type, name, record.AsOut())) return;
    const cRZString base(name->Data(), name->Strlen());
    int32_t suffix = 1;
    do {
        name->Sprintf("%s%d", base.ToChar(), suffix++);
        // AsOut releases the previous name's record before the next open.
    } while (OpenRecordByName(type, name, record.AsOut()));
}

int32_t cTSObjectFileRef::AddRecord(cITSPersistDBRecord *record, uint32_t type, uint32_t instance, cIGZString *name,
                                    uint32_t)
{
    if (!record || !HasWritableSegment()) return kNotWritable;
    int32_t result = kNoSegment;
    if (HasWritableSegment()) { // asked again, as the original does (the answer cannot have changed)
        cGZPersistResourceKey key = record->GetKey();
        if (type) key.type = type;
        key.group = mGroup;
        key.instance = instance & 0xffff;
        record->SetKey(key);
        record->SetName(*name);
    }
    // ORIGINAL-BUG: the record is rekeyed to its own type when `type` is 0, but written under type 0.
    const cGZPersistResourceKey key{type, mGroup, instance & 0xffff, 0};
    ifaces::cITSPersistSystem *persist = PersistSystem();
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    persist->FindSegment(&key, kWritableSegmentIid, segment.AsPPVoid());
    if (!segment.Get() || !persist->IsSegmentWritable(AsSegment(segment.Get()))) return result;

    segment->DeleteRecord(key);
    ResourceManager(persist)->ForgetResource(key);
    cRZAutoRefCount<cIGZPersistDBRecord> written;
    if (!segment->CreateNewRecord(key, written.AsOut())) {
        result = kNotWritable;
    } else {
        const uint32_t nameLength = std::min(name->Strlen(), kNameFieldSize);
        cRZAutoRefCount<cITSPersistDBRecord> its;
        if (written->QueryInterface(kITSRecordIid, its.AsPPVoid())) {
            its->Resize(record->GetDataSize() + kNameFieldSize);
            std::memset(its->GetData(), 0, kNameFieldSize);
            std::memcpy(its->GetData(), name->ToChar(), nameLength);
            std::memcpy(its->GetData() + kNameFieldSize, record->GetData(), record->GetDataSize());
        } else {
            cRZAutoRefCount<cIGZPersistDBSerialRecord> serial;
            if (written->QueryInterface(kSerialRecordIid, serial.AsPPVoid())) {
                char field[kNameFieldSize] = {};
                std::memcpy(field, name->ToChar(), nameLength);
                serial->SetFieldVoid(field, kNameFieldSize);
                serial->SetFieldVoid(record->GetData(), record->GetDataSize());
            }
        }
        segment->CloseRecord(written.Get());
        DirectoryCache()->Forget(mGroup);
        result = 0;
    }
    segment->Flush();
    return result;
}

int32_t cTSObjectFileRef::CommitRecord(cITSPersistDBRecord *record)
{
    cRZString name;
    GetRecordName(record, &name);
    const cGZPersistResourceKey &key = record->GetKey();
    return AddRecord(record, key.type, key.instance, &name, 1);
}

int32_t cTSObjectFileRef::DeleteRecord(cITSPersistDBRecord *record)
{
    if (!HasWritableSegment()) return kNotWritable;
    const cGZPersistResourceKey key = record->GetKey();
    ifaces::cITSPersistSystem *persist = PersistSystem();
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    if (!persist->FindSegment(&key, kWritableSegmentIid, segment.AsPPVoid())) return kNotFound;
    if (!persist->IsSegmentWritable(AsSegment(segment.Get()))) return kNotWritable;
    segment->DeleteRecord(key);
    ResourceManager(persist)->ForgetResource(key);
    DirectoryCache()->Forget(mGroup);
    segment->Flush();
    return 0;
}

int32_t cTSObjectFileRef::CommitRecordAs(cITSPersistDBRecord *record, uint32_t type, uint32_t instance,
                                         cIGZString *name, uint32_t)
{
    if (!record || !HasWritableSegment()) return kNotWritable;
    cGZPersistResourceKey key = record->GetKey();
    if (type) key.type = type;
    key.group = mGroup;
    key.instance = instance & 0xffff;
    record->SetKey(key);
    record->SetName(*name);
    return CommitRecord(record);
}

cTSDirectoryCache::Listing *cTSObjectFileRef::GetListing()
{
    auto &listings = DirectoryCache()->mListings;
    const auto cached = listings.find(mGroup);
    if (cached != listings.end()) return &cached->second;

    cIGZPersistResourceKeyList keys;
    const cRZAutoRefCount<cIGZPersistResourceKeyFilter> filter(new cGZPersistResourceKeyFilterByGroup(mGroup));
    SegmentList segments;
    PersistSystem()->GetSegmentsForGroup(mGroup, &segments);
    for (const auto &segment : segments) segment->GetResourceKeyList(&keys, filter.Get());

    cTSDirectoryCache::Listing &listing = listings[mGroup];
    for (const cGZPersistResourceKey &key : keys) {
        const bool listedType = std::find(std::begin(kListedTypes), std::end(kListedTypes), key.type) !=
                                std::end(kListedTypes);
        const uint32_t range = key.instance & 0xffff0000;
        if (!(listedType && range == 0) && range != 0xffff0000) continue;

        cTSDirectoryCache::TypeEntry &entry = listing[key.type];
        cRZAutoRefCount<cITSPersistDBRecord> record;
        if (!OpenRecord(key.type, key.instance & 0xffff, record.AsOut()))
            continue;
        cRZString name;
        if (record->GetName(&name)) rzini::TrimBoth(name);
        if (!name.Strlen()) continue;
        const cTSPooledString pooled = ObjectStringPool()->Acquire(name.ToChar());
        const auto instance = static_cast<uint16_t>(key.instance);
        entry.mNameByInstance[instance] = pooled;
        entry.mInstanceByName[pooled] = instance;
    }
    return &listing;
}

