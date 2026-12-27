// cHitIniFile: see cHitIniFile.h.
#include "gz/cHitIniFile.h"

#include "audio/cHitFileNameToResKeyConverter.h"
#include "audio/SoundCreatorInterfaces.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cGZRESIDtoExtensionMap.h"
#include "gz/cHitTrackPlayerServices.h"
#include "gz/cIGZDBSegmentPackedFile.h"
#include "gz/cIGZFileNameToResKeyConverter.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"

#include <new>
#include <vector>

namespace {

constexpr uint32_t kSerialRecordIid = 0xc56b8f08;   // cIGZPersistDBSerialRecord
constexpr uint32_t kRecordFileClass = 0x0a32c0da;   // cGZDBSerialRecordAsIGZFile
constexpr uint32_t kRecordFileIid = 0x8a32c0ac;     // cIGZDBSerialRecordAsIGZFile

constexpr char kConfigSection[] = "Config";
constexpr char kDataDirectoryPrefix[] = "%DataDirectory%";
constexpr uint32_t kDataDirectoryPrefixLength = sizeof(kDataDirectoryPrefix) - 1;

// The persist resource manager, counted for the length of a scope.
class ResourceManagerRef : public cRZAutoRefCount<cIGZPersistResourceManager> {
public:
    ResourceManagerRef() { QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(AsPPVoid()); }
};

cIGZPersistResourceManager *GetCachedResourceManager()
{
    return CachedService<cIGZPersistResourceManager, ts2_rva_10f51a8, kPersistResourceManagerService, kPersistResourceManagerIid>();
}

// An object of the class, in `out`. The registry's answer is the low byte only.
template <class T> bool CreateObject(uint32_t classId, uint32_t iid, cRZAutoRefCount<T> &out)
{
    return static_cast<uint8_t>(GZCOM()->GetClassObject(classId, iid, out.AsPPVoid())) != 0;
}

uint32_t ParseNumber(const cIGZString &text)
{
    return StringKeyParser::ParseNumber(text.ToChar());
}

// Takes the text up to the delimiter off the front of `text`. Without a delimiter the text stays as it is, and what is
// returned is empty.
cRZString TakeField(cRZString &text, const char *delimiter)
{
    cRZString field;
    rzini::SplitOff(text, delimiter, field);
    return field;
}

// The next field of a list; false when it is empty, or the last one: that one stays in `list`.
bool NextField(cRZString &list, const char *delimiter, cRZString &field)
{
    rzini::SplitOff(list, delimiter, field);
    return !field.IsEmpty();
}

bool Contains(const cRZString &text, const char *part)
{
    return text.Find(part, 0, true) != -1;
}

// Files whose keys lack the high half of the instance match too, unless the command line has -nolegacykeys.
bool MatchLegacyKeys()
{
    return !RZFramework()->CommandLine()->IsSwitchPresent(cRZString("nolegacykeys"));
}

} // namespace

void cHitIniFile::CheckLayout()
{
    static_assert(offsetof(cHitIniFile, mRefCount) == 0x44);
    static_assert(offsetof(cHitIniFile, mPackedGroups) == 0x48);
    static_assert(offsetof(cHitIniFile, mHashNames) == 0x50);
    static_assert(offsetof(cHitIniFile, mFileFound) == 0x51);
    static_assert(offsetof(cHitIniFile, mDataDirectory) == 0x54);
    static_assert(offsetof(cHitIniFile, mRecordFile) == 0x74);
}

// ---- construction ----------------------------------------------------------------------------------------------------

cHitIniFile::cHitIniFile()
{
    ReadDataDirectory();
}

// Without a sound system the file is taken as missing.
cHitIniFile::cHitIniFile(const cIGZString &path) : cRZIniFile(path)
{
    if (ReadDataDirectory()) mFileFound = cRZFile::PathExists(path);
}

cHitIniFile::cHitIniFile(const cGZPersistResourceKey &key)
{
    if (ReadDataDirectory()) mFileFound = cHitIniFile::LoadFromResource(key);
}

cHitIniFile::~cHitIniFile() noexcept {}

cIHitIniFile *__cdecl cHitIniFile::Create()
{
    return new cHitIniFile;
}

// False without a sound system.
bool cHitIniFile::ReadDataDirectory()
{
    SoundSystemRef soundSystem;
    if (!soundSystem.Get()) return false;
    mDataDirectory = *soundSystem->GetName();
    return true;
}

// ---- the file --------------------------------------------------------------------------------------------------------

bool cHitIniFile::GetString(const cIGZString &section, const cIGZString &key, cIGZString *out)
{
    return mFileFound && cRZIniFile::GetString(section, key, out);
}

bool cHitIniFile::ForEachKey(const cIGZString &section, KeyCallback callback, void *context)
{
    return mFileFound && cRZIniFile::ForEachKey(section, callback, context);
}

bool cHitIniFile::LoadFromResource(const cGZPersistResourceKey &key)
{
    ResourceManagerRef manager;
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    if (!manager || !manager->FindSegmentWithKey(key, segment.AsOut())) return false;

    mFileFound = false;
    cRZAutoRefCount<cIGZPersistDBRecord> record;
    if (!segment->OpenRecord(key, record.AsOut(), true)) return false;
    cRZAutoRefCount<cIGZPersistDBSerialRecord> serialRecord;
    if (!record->QueryInterface(kSerialRecordIid, serialRecord.AsPPVoid())) return false;

    CreateObject(kRecordFileClass, kRecordFileIid, mRecordFile);
    if (!mRecordFile) return false;
    mRecordFile->SetRecord(serialRecord.Get());
    mFileFound = cRZIniFile::SetFile(mRecordFile->AsFile());
    return mFileFound;
}

bool cHitIniFile::OpenPath(const cIGZString &path)
{
    cRZIniFile::SetPath(path);
    mFileFound = cRZFile::PathExists(path);
    return true;
}

// The path with %DataDirectory% replaced, and no blanks around it.
cRZString cHitIniFile::ExpandPath(const cRZString &path) const
{
    cRZString trimmed(path);
    rzini::TrimBoth(trimmed);
    if (!trimmed.StartsWith(kDataDirectoryPrefix, kDataDirectoryPrefixLength, true)) return trimmed;
    return cRZString(mDataDirectory.mString + trimmed.mString.substr(kDataDirectoryPrefixLength));
}

// ---- cIGZUnknown -----------------------------------------------------------------------------------------------------

bool cHitIniFile::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != cIHitIniFile::kIid) return false;
    *out = static_cast<cIHitIniFile *>(this);
    AddRef();
    return true;
}

uint32_t cHitIniFile::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// ---- sections --------------------------------------------------------------------------------------------------------

// BEGIN_GROUP and END_GROUP lines only divide a section for its reader.
void __cdecl cHitIniFile::CollectNumbered(const cIGZString *key, const cIGZString *value, void *values)
{
    if (key->IsEqual("BEGIN_GROUP", true) || key->IsEqual("END_GROUP", true)) return;
    (*static_cast<NumberedValues *>(values))[ParseNumber(*key)] = *value;
}

cHitIniFile::NumberedValues cHitIniFile::ReadSection(const cIGZString &section)
{
    NumberedValues values;
    ForEachKey(section, &CollectNumbered, &values);
    return values;
}

bool cHitIniFile::LoadAll()
{
    if (!mFileFound) return false;
    LoadSoundDefaults();
    LoadPackedSegments();
    LoadDirectories();
    LoadTrackFiles();
    LoadTrackResources();
    LoadTypeGroups();
    LoadDataSourceCreators();
    LoadSoundCreators();
    LoadResourceFactories();
    return true;
}

bool cHitIniFile::LoadScriptsAndCreators()
{
    if (!mFileFound) return false;
    LoadSoundDefaults();
    LoadTrackFiles();
    LoadTrackResources();
    LoadDataSourceCreators();
    LoadSoundCreators();
    return true;
}

void cHitIniFile::LoadSoundDefaults()
{
    SoundManagerRef soundManager;
    if (soundManager.Get()) {
        const cRZString section(kConfigSection);
        cRZString classId;
        if (GetString(section, cRZString("DefaultSndDataSourcePlayer2DClassId"), &classId))
            soundManager->SetDefault2DPlayerClassId(ParseNumber(classId));
        if (GetString(section, cRZString("DefaultSndDataSourcePlayer3DClassId"), &classId))
            soundManager->SetDefault3DPlayerClassId(ParseNumber(classId));
    }

    SoundSystemRef soundSystem;
    if (soundSystem.Get()) {
        for (const auto &[number, value] : ReadSection(cRZString("SndFileDefaultDataSourceClassIds"))) {
            cRZString name(value);
            const cRZString classId = TakeField(name, ",");
            soundSystem->SetNamedValue(&name, ParseNumber(classId));
        }
    }
}

void cHitIniFile::LoadTypeGroups()
{
    HitManRef hitMan;
    for (const auto &[type, value] : ReadSection(cRZString("HitManTypeGroups"))) {
        cRZString groups(value), group;
        while (NextField(groups, ",", group)) hitMan->AddTypeGroup(type, ParseNumber(group));
        hitMan->AddTypeGroup(type, ParseNumber(groups));
    }
}

void cHitIniFile::LoadResourceFactories()
{
    ResourceManagerRef manager;
    for (const auto &[type, classId] : ReadSection(cRZString("ResourceFactories")))
        if (manager) manager->RegisterFactory(ParseNumber(classId), type, nullptr);
}

// ---- segments --------------------------------------------------------------------------------------------------------

void cHitIniFile::LoadPackedSegments()
{
    for (const auto &[group, value] : ReadSection(cRZString("PackedDbSegments"))) AddPackedSegment(group, value);
}

// The directories are all made before the types are added to them, and opened after that.
bool cHitIniFile::LoadDirectories()
{
    cRZString allowed;
    if (GetString(cRZString(kConfigSection), cRZString("AllowTextAsKey"), &allowed)) mHashNames = allowed.mString == "true";

    const NumberedValues directories = ReadSection(cRZString("DBSegments"));
    const NumberedValues types = ReadSection(cRZString("DBSegmentDirectoryFiles"));
    for (const auto &[group, value] : directories) {
        if (!mPackedGroups.contains(group)) AddDirectory(group, value);
    }
    for (const auto &[group, value] : types) {
        cRZString list(value);
        if (!mPackedGroups.contains(group)) AddDirectoryTypes(group, list);
    }
    for (const auto &[group, value] : directories) {
        if (!mPackedGroups.contains(group)) OpenDirectory(group, value);
    }
    return true;
}

// value: class id;section;path
bool cHitIniFile::AddPackedSegment(uint32_t group, const cRZString &value)
{
    cRZString rest(value);
    TakeField(rest, ";"); // the class id, which ParseNumber reads from the whole value
    const cRZString groupSection = TakeField(rest, ";");
    const cRZString path = ExpandPath(rest);
    if (!cRZFile::PathExists(path)) return true;

    cRZAutoRefCount<cIGZPersistDBSegment> segment(FindSegment(path));
    if (!segment) {
        cRZAutoRefCount<cIGZDBSegmentPackedFile> package;
        if (CreateObject(ParseNumber(value), cIGZDBSegmentPackedFile::kIid, package)) {
            if (MatchLegacyKeys()) {
                package->SetMatchFlagB(true);
                package->SetMatchFlagA(true);
            }
            package->QueryInterface(cIGZPersistDBSegment::kIID, segment.AsPPVoid());
            segment->SetPath(path);
            segment->SetSegmentID(&group);
            segment->Init();
            segment->Open(true, false);
            if (ResourceManagerRef manager; manager) manager->AddSegmentToFront(segment.Get());
        }
        if (!segment) return false;
    }

    cRZAutoRefCount<cIGZDBSegmentPackedFile> package;
    segment->QueryInterface(cIGZDBSegmentPackedFile::kIid, package.AsPPVoid());
    if (package) package->SetBuffering(0x2000, 0);
    if (HitManRef hitMan; hitMan.Get()) hitMan->SetSegment(group, segment.Get());
    for (const auto &[packedGroup, unused] : ReadSection(groupSection)) mPackedGroups.insert(packedGroup);
    return true;
}

cIGZPersistDBSegment *cHitIniFile::FindSegment(const cRZString &path)
{
    cRZFileName wanted(path);
    uint32_t count = GetCachedResourceManager()->GetSegmentCount();
    std::vector<cIGZPersistDBSegment *> segments(count);
    GetCachedResourceManager()->GetSegments(segments.data(), &count);

    cIGZPersistDBSegment *found = nullptr;
    for (uint32_t i = 0; i < count && !found; ++i) {
        cRZString segmentPath;
        segments[i]->GetPath(segmentPath);
        cRZFileName name(segmentPath);
        if (wanted.CompareFullPath(&name, false) == 0) found = segments[i];
    }
    for (uint32_t i = 0; i < count; ++i) segments[i]->Release();
    return found;
}

// value: class id;path
bool cHitIniFile::AddDirectory(uint32_t group, const cRZString &value)
{
    cRZAutoRefCount<cIGZPersistDBSegmentDirectoryFiles> directory;
    if (!CreateObject(ParseNumber(value), cIGZPersistDBSegmentDirectoryFiles::kIid, directory)) return false;

    directory->SetKeyConverter(new cHitFileNameToResKeyConverter);
    if (MatchLegacyKeys()) {
        directory->SetMatchResourceZero(true);
        directory->SetMatchInstanceOnly(true);
    }
    directory->SetHexInstanceDigits(true, true);
    directory->SetHashNameInstances(mHashNames);
    if (HitManRef hitMan; hitMan.Get()) hitMan->SetSegment(group, directory->AsPersistDBSegment());
    return true;
}

// value: type:extension,type:extension,... An extension ends at a second colon.
bool cHitIniFile::AddDirectoryTypes(uint32_t group, cRZString &value)
{
    HitManRef hitMan;
    if (!hitMan.Get()) return false;
    cRZAutoRefCount<cIGZPersistDBSegmentDirectoryFiles> directory;
    if (!hitMan->QuerySegment(group, cIGZPersistDBSegmentDirectoryFiles::kIid, directory.AsPPVoid())) return false;
    cIGZPersistRESIDtoExtensionMap *const extensions = directory->GetExtensionMap();
    if (!extensions) return false;

    const auto addType = [&](cRZString &entry) {
        const uint32_t type = ParseNumber(TakeField(entry, ":"));
        if (Contains(entry, ":")) entry.mString = TakeField(entry, ":").mString;
        extensions->AddExtension(type, entry);
        hitMan->AddTypeGroup(type, group);
    };
    cRZString entry;
    while (NextField(value, ",", entry)) addType(entry);
    addType(value);
    return true;
}

// Without a HIT manager there is nothing to open. The resource manager is taken for granted, though checked at the end.
bool cHitIniFile::OpenDirectory(uint32_t group, const cRZString &value)
{
    cRZString rest(value);
    TakeField(rest, ";");
    const cRZString path = ExpandPath(rest);

    HitManRef hitMan;
    if (!hitMan.Get()) return true;
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    if (!hitMan->QuerySegment(group, cIGZPersistDBSegment::kIID, segment.AsPPVoid())) return false;

    ResourceManagerRef manager;
    segment->SetPath(path);
    segment->SetSegmentID(&group);
    cRZAutoRefCount<cIGZPersistDBSegmentDirectoryFiles> directory;
    segment->QueryInterface(cIGZPersistDBSegmentDirectoryFiles::kIid, directory.AsPPVoid());
    directory->SetGroupID(group);
    segment->SetSegmentCache(manager->GetDefaultSegment());
    if (!segment->Init() || !segment->Open(true, false)) return false;
    if (manager) manager->AddSegmentToBack(segment.Get());
    return true;
}

// ---- scripts ---------------------------------------------------------------------------------------------------------

void cHitIniFile::LoadTrackFiles()
{
    for (const auto &[number, file] : ReadSection(cRZString("TrackDataBlocks")))
        AddTrackFile(cRZString(mDataDirectory.mString + file.mString));
}

bool cHitIniFile::AddTrackFile(const cRZString &path)
{
    HitManRef hitMan;
    return hitMan.Get() && hitMan->AddTrackFile(&path);
}

void cHitIniFile::LoadTrackResources()
{
    for (const auto &[number, value] : ReadSection(cRZString("PackedTrackDataBlocks"))) AddTrackResource(value);
}

// value: type,group,instance[,high instance]
bool cHitIniFile::AddTrackResource(const cRZString &value)
{
    HitManRef hitMan;
    if (!hitMan.Get()) return false;
    cRZString rest(value);
    cGZPersistResourceKey key{};
    key.type = ParseNumber(TakeField(rest, ","));
    key.group = ParseNumber(TakeField(rest, ","));
    if (Contains(rest, ",")) {
        key.instance = ParseNumber(TakeField(rest, ","));
        key.resource = ParseNumber(rest);
    } else {
        key.instance = ParseNumber(rest);
    }
    return hitMan->AddTrackResource(&key);
}

// ---- creators --------------------------------------------------------------------------------------------------------

// Every creator is added before any is given its types.
void cHitIniFile::LoadDataSourceCreators()
{
    HitCreatorSections &sections = ts2_rva_10fae60;
    ForEachKey(cRZString("SndDataSourceCreators"), &AddDataSourceCreator, nullptr);
    for (const auto &[creatorId, section] : sections)
        ForEachKey(section, &AddDataSourceType, reinterpret_cast<void *>(creatorId));
}

// key: the section with the types; value: class id,creator id
void __cdecl cHitIniFile::AddDataSourceCreator(const cIGZString *key, const cIGZString *value, void *)
{
    HitCreatorSections &sections = ts2_rva_10fae60;
    cRZString idText(*value);
    const uint32_t classId = ParseNumber(TakeField(idText, ","));
    const uint32_t creatorId = ParseNumber(idText);
    cRZAutoRefCount<cIGZSndDataSourceCreator> creator;
    CreateObject(classId, cIGZSndDataSourceCreator::kIid, creator);
    if (SoundManagerRef soundManager; soundManager.Get()) soundManager->AddCreator2(creator.Get(), creatorId);
    sections[creatorId] = *key;
}

// The creator is taken for granted: the one AddDataSourceCreator gave the sound manager.
void __cdecl cHitIniFile::AddDataSourceType(const cIGZString *key, const cIGZString *value, void *creatorId)
{
    SoundManagerRef soundManager;
    if (!soundManager.Get()) return;
    cRZAutoRefCount<cIGZSndDataSourceCreator> creator;
    soundManager->QueryCreator2(reinterpret_cast<uint32_t>(creatorId), cIGZSndDataSourceCreator::kIid, creator.AsPPVoid());
    creator->AddType(ParseNumber(*key), value);
}

void cHitIniFile::LoadSoundCreators()
{
    for (const auto &[classId, value] : ReadSection(cRZString("SndCreators"))) {
        cRZString rest(value);
        cRZString section = TakeField(rest, ",");
        if (section.IsEmpty()) section = *rest.AsInterface();

        cRZAutoRefCount<cIGZUnknown> creator;
        if (!CreateObject(classId, cIGZSoundCreator::kIid, creator) || !creator) continue;
        SoundManagerRef soundManager;
        if (!soundManager.Get()) continue;
        soundManager->AddCreator(creator.Get());
        if (!section.IsEmpty()) ForEachKey(section, &ConfigureCreator, creator.Get());
    }
}

void __cdecl cHitIniFile::ConfigureCreator(const cIGZString *key, const cIGZString *value, void *creator)
{
    cRZAutoRefCount<cIGZSoundCreatorSoundDefRegistrar> registrar;
    static_cast<cIGZUnknown *>(creator)->QueryInterface(cIGZSoundCreatorSoundDefRegistrar::kIid, registrar.AsPPVoid());
    registrar->RegisterGroup(ParseNumber(*key), value, 0, 0);
}

// ---- the game's entry points -----------------------------------------------------------------------------------------

using Adapters = cHitIniFileAdapters;

cHitIniFile *__fastcall Adapters::Construct(void *memory, void *)
{
    return new (memory) cHitIniFile;
}

cHitIniFile *__fastcall Adapters::ConstructFromPath(void *memory, void *, const cIGZString *path)
{
    return new (memory) cHitIniFile(*path);
}

cHitIniFile *__fastcall Adapters::ConstructFromResource(void *memory, void *, const cGZPersistResourceKey *key)
{
    return new (memory) cHitIniFile(*key);
}

void __fastcall Adapters::Destruct(Self *self, void *)
{
    self->cHitIniFile::~cHitIniFile();
}

cHitIniFile *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cHitIniFile::~cHitIniFile();
    if (flags & 1) ::operator delete(self, sizeof(cHitIniFile));
    return self;
}

bool __fastcall Adapters::GetString(Self *self, void *, const cIGZString *section, const cIGZString *key, cIGZString *out)
{
    return self->cHitIniFile::GetString(*section, *key, out);
}

bool __fastcall Adapters::ForEachKey(Self *self, void *, const cIGZString *section, cRZIniFile::KeyCallback callback, void *context)
{
    return self->cHitIniFile::ForEachKey(*section, callback, context);
}

bool __fastcall Adapters::LoadFromResource(Self *self, void *, const cGZPersistResourceKey *key)
{
    return self->cHitIniFile::LoadFromResource(*key);
}

bool __fastcall Adapters::LoadScriptsAndCreators(Self *self, void *)
{
    return self->cHitIniFile::LoadScriptsAndCreators();
}

bool __fastcall Adapters::QueryInterface(cIHitIniFile *face, void *, uint32_t riid, void **out)
{
    return static_cast<Self *>(face)->cHitIniFile::QueryInterface(riid, out);
}

uint32_t __fastcall Adapters::Release(cIHitIniFile *face, void *)
{
    return static_cast<Self *>(face)->cHitIniFile::Release();
}

bool __fastcall Adapters::LoadAll(cIHitIniFile *face, void *)
{
    return static_cast<Self *>(face)->cHitIniFile::LoadAll();
}

bool __fastcall Adapters::LoadDirectories(cIHitIniFile *face, void *)
{
    return static_cast<Self *>(face)->cHitIniFile::LoadDirectories();
}

bool __fastcall Adapters::FaceForEachKey(cIHitIniFile *face, void *, const cIGZString *section, cRZIniFile::KeyCallback callback, void *context)
{
    return static_cast<Self *>(face)->cHitIniFile::ForEachKey(*section, callback, context);
}

bool __fastcall Adapters::OpenPath(cIHitIniFile *face, void *, const cIGZString *path)
{
    return static_cast<Self *>(face)->cHitIniFile::OpenPath(*path);
}

bool __fastcall Adapters::FaceGetString(cIHitIniFile *face, void *, const cIGZString *section, const cIGZString *key, cIGZString *out)
{
    return static_cast<Self *>(face)->cHitIniFile::GetString(*section, *key, out);
}

bool __fastcall Adapters::LoadPackedSegments(Self *self, void *)
{
    self->LoadPackedSegments();
    return true;
}

bool __fastcall Adapters::LoadTrackFiles(Self *self, void *)
{
    self->LoadTrackFiles();
    return true;
}

bool __fastcall Adapters::LoadTrackResources(Self *self, void *)
{
    self->LoadTrackResources();
    return true;
}

bool __fastcall Adapters::LoadTypeGroups(Self *self, void *)
{
    self->LoadTypeGroups();
    return true;
}

bool __fastcall Adapters::LoadDataSourceCreators(Self *self, void *)
{
    self->LoadDataSourceCreators();
    return true;
}

bool __fastcall Adapters::LoadSoundCreators(Self *self, void *)
{
    self->LoadSoundCreators();
    return true;
}

bool __fastcall Adapters::LoadResourceFactories(Self *self, void *)
{
    self->LoadResourceFactories();
    return true;
}

bool __fastcall Adapters::AddPackedSegment(Self *self, void *, uint32_t group, const cRZString *value)
{
    return self->AddPackedSegment(group, *value);
}

bool __fastcall Adapters::AddDirectory(Self *self, void *, uint32_t group, const cRZString *value)
{
    return self->AddDirectory(group, *value);
}

bool __fastcall Adapters::AddDirectoryTypes(Self *self, void *, uint32_t group, cRZString *value)
{
    return self->AddDirectoryTypes(group, *value);
}

bool __fastcall Adapters::OpenDirectory(Self *self, void *, uint32_t group, const cRZString *value)
{
    return self->OpenDirectory(group, *value);
}

bool __fastcall Adapters::AddTrackFile(Self *self, void *, const cRZString *path)
{
    return self->AddTrackFile(*path);
}

bool __fastcall Adapters::AddTrackResource(Self *self, void *, const cRZString *value)
{
    return self->AddTrackResource(*value);
}

cIGZPersistDBSegment *__fastcall Adapters::FindSegment(Self *self, void *, const cRZString *path)
{
    return self->FindSegment(*path);
}
