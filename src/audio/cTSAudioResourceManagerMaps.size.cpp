// cTSAudioResourceManager's ini files and the segments they name (see cTSAudioResourceManager.h).
#include "app/AppInit.h" // GetAppOptionText, GetAppOptionList
#include "app/AppServices2.h" // DirectoryExists
#include "audio/cHitFileNameToResKeyConverter.h"
#include "audio/cTSAudioResourceManager.h"
#include "audio/cTSAudioResourceManagerLog.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cGZRESIDtoExtensionMap.h"
#include "gz/cHitIniFile.h"
#include "gz/cHitTrackPlayerServices.h" // HitManRef
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/DirectoryScan.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/StringKeyParser.h"
#include "rz/cRZFileName.h"
#include "rz/cRZStopwatch.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSString.h" // the cached resource manager's cell

using namespace audioresources;

namespace {

// The kinds of resource.
constexpr uint32_t kHitListType = 0x7b1acfcd, kSoundDataType = 0x2026960b, kSoundDefinitionType = 0x0b9eb87e;
constexpr uint32_t kIniFileType = 0xadd550a7;

constexpr uint32_t kPreloadedGroup = 0xac4e009a;

// The application's options.
constexpr uint32_t kAudioDirectoriesOption = 0xec43275c; // a list
constexpr uint32_t kLanguageDirectoryOption = 0x6cd89f8d;

constexpr uint32_t kDirectorySegmentClass = 0xa079ce1b;
constexpr uint32_t kReplacedFactory = 0x5b945038; // Init has taken it from the resource manager

constexpr uint32_t kDataDirectoryPrefixLength = 15;
constexpr char kDataDirectoryPrefix[kDataDirectoryPrefixLength + 1] = "%DataDirectory%";
constexpr uint32_t kLanguageLength = 11;
constexpr char kLanguage[kLanguageLength + 1] = "%Language%\\";
constexpr char kDirectoryTypesSection[] = "DBSegmentDirectoryFiles";

class ResourceManagerRef : public cRZAutoRefCount<cIGZPersistResourceManager> {
public:
    ResourceManagerRef() { QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(AsPPVoid()); }
};

cIGZPersistResourceManager *GetCachedResourceManager()
{
    return CachedService<cIGZPersistResourceManager, ts2_rva_10f51a8, kPersistResourceManagerService, kPersistResourceManagerIid>();
}

uint32_t ParseNumber(const cIGZString &text)
{
    return StringKeyParser::ParseNumber(text.ToChar());
}

uint32_t PathId(const cRZString &path)
{
    return StringKeyParser::Crc32(path.ToChar(), true);
}

// Takes the text up to the delimiter off the front of `text`. Without a delimiter the text stays as it is, and what is
// returned is empty.
cRZString TakeField(cRZString &text, const char *delimiter)
{
    cRZString field;
    rzini::SplitOff(text, delimiter, field);
    return field;
}

int32_t Find(const cRZString &text, const char *part)
{
    return text.Find(part, 0, true);
}

// The game's data directory, given any path below it.
cRZString GetDataDirectory(const cRZString &path)
{
    cRZString directory(path);
    rzstring::LowerCase(directory);
    directory.mString = TakeField(directory, "tsdata/").mString;
    directory.mString += "tsdata/";
    cRZFileName::NormaliseSeparators(&directory, '\\');
    return directory;
}

// The language's directory, below `parent`.
cRZString GetLanguageDirectory(const char *parent)
{
    cRZString directory;
    appinit::GetAppOptionText(kLanguageDirectoryOption, &directory, 1, 0, -1);
    rzstring::LowerCase(directory);
    TakeField(directory, parent);
    return directory;
}

} // namespace

// ---- the callbacks for a section's keys -----------------------------------------------------------------------------------

// BEGIN_GROUP and END_GROUP lines only divide a section for its reader. The last value with a number stays.
void __cdecl cTSAudioResourceManager::CollectNumbered(const cIGZString *key, const cIGZString *value, void *context)
{
    cRZString name(*key);
    rzstring::LowerCase(name);
    if (name.mString == "begin_group" || name.mString == "end_group") return;

    IniValues &values = *static_cast<IniValues *>(context);
    const uint32_t number = ParseNumber(*key);
    if (values.contains(number)) {
        // ORIGINAL-BUG: the message is logged as a format (0x22cd1a), so a '%' in the value is taken for a conversion.
        cRZString message;
        message.Sprintf("Ini file section has duplicate id %08x = %s\n", number, value->ToChar());
        Log(0x477, kProblem, message.ToChar());
    }
    values[number] = *value;
}

void __cdecl cTSAudioResourceManager::AddGroup(const cIGZString *key, const cIGZString *, void *filter)
{
    if (filter) static_cast<cTSAudioKeyFilterByTypesAndGroups *>(filter)->mGroups.insert(ParseNumber(*key));
}

void __cdecl cTSAudioResourceManager::AddProperty(const cIGZString *key, const cIGZString *value, void *properties)
{
    if (!properties) return;
    const GZServiceString name(key->ToChar());
    gz::AnyString text(*value);
    static_cast<cIGZPropertySetString *>(properties)->SetProperty(&name, &text);
}

// ---- the maps -------------------------------------------------------------------------------------------------------------

// Starts anew: which resources are sounds, sound definitions and hit lists, where they are, and their keys. The keys already
// known stay.
void cTSAudioResourceManager::BuildResourceMaps()
{
    cRZStopwatch watch;
    watch.Construct(4);
    watch.Restart();
    Log(0x2d9, kDetail, "Starting BuildResourceMaps.\n");

    mPropertySet = new cGZPropertySetString();
    mDataSourceFilter.Clear();
    mSoundDefinitionFilter.Clear();
    mHitListFilter.Clear();
    mSegments.clear();
    mHitListFilter.mTypes.insert(kHitListType);
    mDataSourceFilter.mTypes.insert(kSoundDataType);
    mSoundDefinitionFilter.mTypes.insert(kSoundDefinitionType);
    mPreloadGroups.push_back(kPreloadedGroup);

    cIGZPersistResourceKeyList iniKeys;
    if (mPersist->ListKeysOfType(&iniKeys, kIniFileType)) {
        for (const cGZPersistResourceKey &key : iniKeys) LoadIniResource(key);
    }

    std::list<GZString, GZServiceAllocator<GZString>> directories;
    appinit::GetAppOptionList(kAudioDirectoriesOption, &directories, 1, 0, -1);
    for (auto entry = directories.rbegin(); entry != directories.rend(); ++entry) {
        const cRZString directory(entry->c_str());
        DirectoryScan scan(&directory, false, false, false);
        dscan::PathList files;
        if (!scan.ListFiles(&files)) continue;
        for (const dscan::Path &file : files) {
            if (file.s.StartsWith("TSAudio", 7, true) || file.s.CompareTo("Hitlab.ini", false) == 0)
                LoadIniFile(cRZString(directory.mString + file.s.mString));
        }
    }

    for (const auto &[pathId, segment] : mSegments) {
        const cRZAutoRefCount<cIGZPersistDBSegment> held(segment);
        AddSegmentKeys(held.Get());
    }
    Log(0x316, kDetail, "Audio resource initialization took %d milliseconds.\n", watch.Elapsed());
}

void cTSAudioResourceManager::LoadKeyGroupsAndMusic(cHitIniFile &ini)
{
    const cRZString definitionGroups("TrackDefSegments");
    ini.ForEachKey(cRZString("SampleDataSegments"), &AddGroup, &mDataSourceFilter);
    ini.ForEachKey(definitionGroups, &AddGroup, &mSoundDefinitionFilter);
    ini.ForEachKey(definitionGroups, &AddGroup, &mHitListFilter);
    ini.ForEachKey(cRZString("MusicDirectories"), &AddProperty, GetPropertySet());
}

void cTSAudioResourceManager::RegisterResourceFactories(cHitIniFile &ini)
{
    IniValues classes;
    ini.ForEachKey(cRZString("ResourceFactories"), &CollectNumbered, &classes);
    for (const auto &[type, value] : classes) {
        const uint32_t classId = ParseNumber(value);
        if (classId == kReplacedFactory) continue;
        if (cIGZPersistResourceManager *const manager = GetCachedResourceManager()) manager->RegisterFactory(classId, type, nullptr);
    }
}

// An ini file in a package: its own segment is one with sounds too.
void cTSAudioResourceManager::LoadIniResource(const cGZPersistResourceKey &key)
{
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    if (!static_cast<cIGZPersistResourceManager *>(mPersist->GetResourceManager())->FindSegmentWithKey(key, segment.AsOut())) {
        Log(0x325, kProblem, "Failed to find segment containing .ini resource %08x:%08x:%08x%08x.\n", key.type, key.group,
            key.resource, key.instance);
        return;
    }
    cRZString path;
    segment->GetPath(path);
    mSegments.try_emplace(PathId(path), segment);

    const cRZString dataDirectory = GetDataDirectory(path);
    cRZString languageDirectory = GetLanguageDirectory("/tsdata/");
    cRZFileName::NormaliseSeparators(&languageDirectory, '\\');

    IniValues packages;
    cHitIniFile ini(key);
    RegisterResourceFactories(ini);
    ini.ForEachKey(cRZString("PackedDBSegments"), &CollectNumbered, &packages);
    LoadKeyGroupsAndMusic(ini);

    for (const auto &[number, value] : packages) {
        cRZString package(value);
        TakeField(package, kDataDirectoryPrefix);
        if (Find(package, kLanguage) != -1) {
            TakeField(package, kLanguage);
            package.mString = languageDirectory.mString + package.mString;
        }
        cRZFileName name(cRZString(dataDirectory.mString + package.mString));
        if (!name.Exists()) continue;

        cRZString fullPath, folder;
        const uint32_t pathId = PathId(*name.GetFullPath(&fullPath));
        if (!mPersist->OpenSegment(cIGZPersistDBSegment::kIID, segment.AsPPVoid(), 2, name.GetDrivePath(&folder), name.GetName(), 1, 1))
            Log(0x377, kProblem, "Failed to create segment for %s\n", name.GetFullPath(&fullPath)->ToChar());
        else
            mSegments.try_emplace(pathId, segment);
    }
}

void cTSAudioResourceManager::LoadIniFile(const cRZString &path)
{
    const cRZString dataDirectory = GetDataDirectory(path);
    const cRZString languageDirectory = GetLanguageDirectory("/tsdata/res/locale/");

    IniValues directories, extensions;
    cHitIniFile ini(path);
    RegisterResourceFactories(ini);
    ini.ForEachKey(cRZString("DBSegments"), &CollectNumbered, &directories);
    ini.ForEachKey(cRZString(kDirectoryTypesSection), &CollectNumbered, &extensions);
    LoadKeyGroupsAndMusic(ini);

    for (const auto &[group, value] : directories) {
        cRZString rest(value);
        TakeField(rest, ";"); // the class id
        const auto types = extensions.find(group);
        if (types == extensions.end()) {
            Log(0x3b0, kProblem, "Segment at %s has no extensions defined in section %s\n", rest.ToChar(), kDirectoryTypesSection);
            continue;
        }
        TakeField(rest, kDataDirectoryPrefix);
        cRZString directory(dataDirectory.mString + rest.mString);
        if (const int32_t language = Find(directory, kLanguage); language != -1) {
            directory.Erase(language, kLanguageLength);
            directory.Insert(language, languageDirectory);
        }
        cRZFileName::NormaliseSeparators(&directory, '\\');
        if (!as2::DirectoryExists(&directory)) continue;

        const uint32_t pathId = PathId(directory);
        if (mSegments.contains(pathId)) continue;
        cRZAutoRefCount<cIGZPersistDBSegment> segment;
        if (!CreateDirectorySegment(group, directory, types->second, cIGZPersistDBSegment::kIID, segment.AsPPVoid()))
            Log(0x3d9, kProblem, "Failed to create segment at %s\n", directory.ToChar());
        else
            mSegments[pathId] = segment;
    }
}

// ---- segments of directories ----------------------------------------------------------------------------------------------

bool cTSAudioResourceManager::CreateDirectorySegment(uint32_t group, const cRZString &directory, const cRZString &extensions,
                                                     uint32_t iid, void **out)
{
    cRZString path(directory);
    if (!as2::DirectoryExists(&path)) {
        Log(0x573, kProblem, "CreateGameDirectoryFileSegment : Skipping creation of non-existent directory file segment %s\n",
            directory.ToChar());
        return false;
    }
    if (DirectoryScan(&directory, true, false, false).mCount == 0) {
        Log(0x57a, kDetail, "CreateGameDirectoryFileSegment : Skipping creation of empty directory file segment %s\n",
            directory.ToChar());
        return false;
    }
    const ResourceManagerRef manager;
    if (!manager) {
        Log(0x581, kProblem, "No resource manager available.\n");
        return false;
    }
    const HitManRef hitMan;
    cRZAutoRefCount<cIGZPersistDBSegmentDirectoryFiles> files;
    GZCOM()->GetClassObject(kDirectorySegmentClass, cIGZPersistDBSegmentDirectoryFiles::kIid, files.AsPPVoid());
    if (!files) {
        Log(0x58e, kProblem, "Failed to create directory file segment object.\n");
        return false;
    }
    files->SetGroupID(group);
    files->SetKeyConverter(new cHitFileNameToResKeyConverter);
    files->SetMatchResourceZero(true);
    files->SetMatchInstanceOnly(true);
    files->SetHexInstanceDigits(true, true);
    files->SetHashNameInstances(true);
    if (cIGZPersistRESIDtoExtensionMap *const map = files->GetExtensionMap()) {
        cRZString list(extensions), entry;
        while (list.SplitAt(',', entry) || !entry.IsEmpty()) {
            const uint32_t type = ParseNumber(TakeField(entry, ":"));
            if (Find(entry, ":") != -1) entry.mString = TakeField(entry, ":").mString;
            map->AddExtension(type, entry);
            if (hitMan.Get()) hitMan->AddTypeGroup(type, group);
        }
    }
    if (hitMan.Get()) hitMan->SetSegment(group, files->AsPersistDBSegment());

    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    files->QueryInterface(cIGZPersistDBSegment::kIID, segment.AsPPVoid());
    segment->SetPath(directory);
    segment->SetSegmentID(&group);
    segment->SetSegmentCache(manager->GetDefaultSegment());
    if (!segment->Init()) {
        Log(0x5c6, kProblem, "Failed to initialize directory file segment at %s\n", directory.ToChar());
        return false;
    }
    if (!segment->Open(true, false)) {
        Log(0x5cc, kProblem, "Failed to open directory file segment at %s\n", directory.ToChar());
        return false;
    }
    manager->AddSegmentToBack(segment.Get());
    return !out || segment->QueryInterface(iid, out);
}
