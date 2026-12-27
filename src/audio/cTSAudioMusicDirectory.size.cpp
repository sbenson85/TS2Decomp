// cTSAudioMusicDirectory (lane 261224b, src/audio/cTSAudioMusicDirectory.h): a music category's tracks.
#include "audio/cTSAudioMusicDirectory.h"

#include "app/AppInit.h"        // GetAppOptionText, HighestOptionBit, IsOptionSet
#include "app/AppServices2.h"   // DirectoryExists
#include "app/SpecialFolders.h" // folders::EnsureDirectory
#include "audio/cTSAudioResourceManager.h"
#include "audio/cTSAudioSoundInstanceServices.h" // GetCachedAudioResourceManager
#include "gz/cGZAny.h"
#include "gz/cGZPropertySetSerializer.h"
#include "gz/cGZRESIDtoExtensionMap.h"
#include "gz/cHitTrackPlayerServices.h" // GetCachedHitMan, GetCachedSoundManager
#include "gz/cIGZFileNameToResKeyConverter.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/RZFileStreams.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZIniFile.h" // rzini::SplitOff
#include "ts/cTSPersistSystem.h"
#include "ts/cTSStringSet.h"

#include <algorithm>

namespace {

using music::GroupOf;

constexpr char kFile[] = R"(C:\dev\sims2remaster\DL\TS\TSAudioD\source\TSAudioMusicDirectory.cpp)";

template <class... Args> void Log(uint32_t line, uint32_t level, const char *format, Args... args)
{
    music::Report(kFile, ts2_rva_ff5f18, line, level, format, args...);
}

constexpr uint32_t kUserMusicFolderOption = 0xeceb26f2;
constexpr uint32_t kHitListClass = 0x7b1acfcd;
constexpr uint32_t kSoundFileType = 0x2026960b; // the resource type of the game's MP3 / WAV sounds
constexpr uint32_t kDirectorySegmentClass = 0xa079ce1b, kKeyConverterClass = 0x4df25a9d;
constexpr uint32_t kSoundCreatorKey = 0xdc1f73db; // the sound manager's creator of data sources from resources

constexpr uint32_t kStringSetType = 0x53545223, kTrackNamesGroup = 0x7ff20eac;
constexpr int32_t kOwnLanguage = 0, kGameLanguage = -1;

cITSPersistSystem *PersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

using ResourceManagerRef = cRZAutoRefCount<cIGZPersistResourceManager>;
void GetResourceManager(ResourceManagerRef &out)
{
    QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(out.AsPPVoid());
}

cRZString SettingsPath(const cRZString &folder)
{
    cRZString path(folder);
    path += "settings";
    return path;
}

} // namespace

bool __cdecl FindTrackTitle(cIGZString *out, uint64_t trackId)
{
    const uint32_t group = music::LowWord(trackId), word = music::HighWord(trackId);
    cITSPersistSystem *const persist = PersistSystem();
    for (int32_t option = static_cast<int32_t>(appinit::HighestOptionBit()); option >= 0; --option) {
        if (!static_cast<uint8_t>(appinit::IsOptionSet(option))) continue;
        const uint32_t key[4] = {kStringSetType, kTrackNamesGroup, static_cast<uint32_t>(option), 0};
        cRZAutoRefCount<cITSStringSet> names;
        if (!static_cast<uint8_t>(persist->GetResource(key, cITSStringSet::kIid, names.AsPPVoid(), 0, 0))) continue;
        for (int32_t i = 1; i <= static_cast<int32_t>(names->GetStringCount(kOwnLanguage)); ++i) {
            cRZString text(*names->GetString(i, kOwnLanguage));
            for (const bool lower : {false, true}) {
                if (lower) rzstring::LowerCase(text);
                // An id without a word stands for the group alone.
                if (group != GroupOf(text.ToChar()) || (word != 0 && word != music::WordOf(text.ToChar()))) continue;
                out->Copy(*names->GetString(i, kGameLanguage));
                return true;
            }
        }
    }
    return false;
}

cTSAudioMusicDirectory::cTSAudioMusicDirectory(const cRZString &type) : mType(type) {}

cTSAudioMusicDirectory::~cTSAudioMusicDirectory() noexcept(false) = default;

bool cTSAudioMusicDirectory::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1) return false;
    *out = this;
    AddRef();
    return true;
}

// The last one destroys it: 0x237053, 0x236f28 (the members in reverse order).
uint32_t cTSAudioMusicDirectory::Release()
{
    const uint32_t left = --mRefCount;
    if (left == 0) delete this;
    return left;
}

bool cTSAudioMusicDirectory::Load()
{
    cRZAutoRefCount<cIGZPersistDBSegment> userFiles;
    cRZAutoRefCount<cITSAudioSoundPlaylist> hitList;
    GZCOM()->GetClassObject(kHitListClass, cITSAudioSoundPlaylist::kIid, hitList.AsPPVoid());
    if (!hitList) {
        Log(0x1e9, 2, "Failed to instantiate hitlist.\n");
        return false;
    }
    if (!hitList->Init()) {
        Log(0x1ef, 2, "Failed to initialize hitlist.\n");
        return false;
    }
    mHitList.Assign(hitList.Get());

    appinit::GetAppOptionText(kUserMusicFolderOption, &mUserFolder, 1, 0, -1);
    mUserFolder.mString += mType.mString;
    mUserFolder += "/";
    folders::EnsureDirectory(&mUserFolder);
    LoadSettings();

    // The game's tracks: the group after the category's when it has any, else the category's own. The player's files go
    // to the same one.
    cRZString category(mType);
    rzstring::LowerCase(category);
    uint32_t group = GroupOf(category.ToChar());
    cIGZPersistResourceKeyList keys;
    PersistSystem()->ListKeysOfType(&keys, group + 1);
    if (keys.empty()) PersistSystem()->ListKeysOfType(&keys, group);
    else ++group;
    AddTracks(keys);

    if (MountFolder(group, kSoundFileType, mUserFolder, cRZString("mp3,wav"), true, cIGZPersistDBSegment::kIID,
                    userFiles.AsPPVoid())) {
        AddSegmentTracks(userFiles.Get());
        GetCachedAudioResourceManager()->PostSegmentAdded(userFiles.Get());
    } else {
        Log(0x221, 2, "Failed to mount user content directory (%s) as playlist source.\n", mUserFolder.ToChar());
    }
    RebuildHitList();
    Log(0x22b, 5, "%s playlist rebuilt.\n", mType.ToChar());
    return true;
}

bool cTSAudioMusicDirectory::LoadSettings()
{
    mSettings.Assign(new cGZPropertySetUint32);
    const cRZString path = SettingsPath(mUserFolder);
    if (!cRZFile::PathExists(path)) return true;
    cGZPropertySetSerializerBinaryT<cKeyUint32Traits> serializer;
    cRZIFStream file(path, true, 1);
    return serializer.Read(&file, mSettings.Get());
}

bool cTSAudioMusicDirectory::SaveSettings()
{
    if (!mSettings) return false;
    const cRZString path = SettingsPath(mUserFolder);
    cGZPropertySetSerializerBinaryT<cKeyUint32Traits> serializer;
    cRZOFStream file(path, true, 1, false, false);
    return serializer.Write(&file, mSettings.Get(), true);
}

bool cTSAudioMusicDirectory::Shutdown()
{
    SaveSettings();
    Unload();
    return true;
}

// ORIGINAL-BUG: <0x237a12> the groups taken away are those of the folders' paths, while Load files the player's sounds under
// the category's group: they stay registered.
bool cTSAudioMusicDirectory::Unload()
{
    if (mHitList) {
        mHitList->Shutdown();
        mHitList.Assign(nullptr);
    }
    mTracks.clear();
    ClearTrackNames();
    if (as2::DirectoryExists(&mGameFolder)) UnmountGroup(GroupOf(mGameFolder.ToChar()));
    if (as2::DirectoryExists(&mUserFolder)) UnmountGroup(GroupOf(mUserFolder.ToChar()));
    Log(0x247, 5, "%s playlist destroyed.\n", mType.ToChar());
    return true;
}

void cTSAudioMusicDirectory::ClearTrackNames() { mTrackNames.clear(); }

bool cTSAudioMusicDirectory::RebuildHitList()
{
    if (!mHitList) return false;
    mHitList->Clear();
    Log(0x26d, 5, "%s rebuilding hitlist.\n", mType.ToChar());
    uint32_t count = 0;
    for (const Track &track : mTracks) {
        if (track.enabled) mHitList->Add(track.id);
        else Log(0x27a, 5, "%s::%s skipped because it's disabled.\n", mType.ToChar(), track.name.ToChar());
        ++count; // the skipped ones too
    }
    music::Report(kFile, ts2_rva_ff5f10, 0x27e, 5, "%d items added to hitlist %s.\n", count, mType.ToChar());
    return true;
}

bool cTSAudioMusicDirectory::AddSegmentTracks(cIGZPersistDBSegment *segment)
{
    if (!segment) return false;
    cIGZPersistResourceKeyList keys;
    segment->GetResourceKeyList(&keys, nullptr);
    return AddTracks(keys);
}

bool cTSAudioMusicDirectory::AddTracks(const cIGZPersistResourceKeyList &keys)
{
    for (const cGZPersistResourceKey &key : keys) AddTrack(key);
    return true;
}

// The title is the one of the track name strings, else the file's name (or the id, for a track in a package).
bool cTSAudioMusicDirectory::AddTrack(const cGZPersistResourceKey &key)
{
    const uint64_t id = static_cast<uint64_t>(key.resource) << 32 | key.instance;
    ResourceManagerRef resources;
    GetResourceManager(resources);
    if (!resources) {
        Log(0x16a, 2, "No resource manager available.\n");
        return false;
    }
    cRZString fileName;
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    if (resources->FindSegmentWithKey(key, segment.AsOut())) {
        cRZAutoRefCount<cIGZPersistDBSegmentDirectoryFiles> folder;
        if (segment->QueryInterface(cIGZPersistDBSegmentDirectoryFiles::kIid, folder.AsPPVoid())) {
            cRZString file;
            if (folder->GetFileName(&key, &file)) fileName.mString = cRZFileName(file).GetNameSplit()->mString;
        } else {
            fileName.Sprintf("0x%llx", id);
        }
    }
    if (std::any_of(mTracks.begin(), mTracks.end(), [id](const Track &track) { return track.id == id; })) return false;

    cRZString title;
    if (!FindTrackTitle(&title, id)) {
        Log(0x198, 5, "No string for 0x%llx.\n", id);
        title.mString = fileName.mString;
    } else if (title.IsEmpty()) {
        return false;
    }

    bool enabled = true;
    if (mSettings) {
        const uint32_t word = music::LowWord(id);
        if (mSettings->HasProperty(&word)) {
            gz::AnyBoolean saved(false);
            if (mSettings->GetPropertyValue(&word, &saved)) enabled = saved.mValue;
        } else {
            gz::AnyBoolean chosen(true);
            mSettings->SetProperty(&word, &chosen);
        }
    }
    mTracks.push_back({id, title, enabled});

    const cRZAutoRefCount<cIGZString> name(new cRZString(title));
    const auto next = std::find_if(mTrackNames.begin(), mTrackNames.end(), [&name](const cRZAutoRefCount<cIGZString> &other) {
        return other->CompareTo(*name.Get(), true) > 0;
    });
    mTrackNames.insert(next, name);
    Log(0x1d1, 5, "Added track %s\n", title.ToChar());
    return true;
}

bool cTSAudioMusicDirectory::MountFolder(uint32_t group, uint32_t type, const cRZString &folder, const cRZString &extensions,
                                         bool hashNames, uint32_t iid, void **out)
{
    cRZString path(folder);
    if (path.IsEmpty()) path.Sprintf("./");
    if (!rzstring::EndsWith(path, "/", 1, true) && !rzstring::EndsWith(path, "\\", 1, true)) path += "/";

    cRZAutoRefCount<cIGZPersistDBSegmentDirectoryFiles> files;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(kDirectorySegmentClass, cIGZPersistDBSegmentDirectoryFiles::kIid,
                                                      files.AsPPVoid()))) {
        Log(0xe4, 2, "GetClassObject failed to create cIGZPersistDBSegmentDirectoryFiles.\n");
        return false;
    }
    files->SetHexInstanceDigits(true, true);
    files->SetHashNameInstances(hashNames);
    cRZAutoRefCount<cIGZFileNameToResKeyConverter> converter;
    GZCOM()->GetClassObject(kKeyConverterClass, cIGZFileNameToResKeyConverter::kIid, converter.AsPPVoid());
    files->SetKeyConverter(converter.Get());

    cIGZPersistRESIDtoExtensionMap *const map = files->GetExtensionMap();
    cRZString rest(extensions), extension;
    for (rzini::SplitOff(rest, ",", extension); !extension.IsEmpty(); rzini::SplitOff(rest, ",", extension))
        map->AddExtension(type, extension);
    map->AddExtension(type, rest);

    if (!files->Init()) {
        Log(0x109, 2, "Failed to initialize directory files segment (%s).\n", path.ToChar());
        return false;
    }
    files->SetPath(path);
    files->SetGroupID(group);
    if (!files->Open(true, true)) {
        Log(0x112, 2, "Failed to open directory files segment (%s).\n", path.ToChar());
        return false;
    }

    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    files->QueryInterface(cIGZPersistDBSegment::kIID, segment.AsPPVoid());
    ResourceManagerRef resources;
    GetResourceManager(resources);
    if (resources) resources->AddSegment(segment.Get());
    const cRZAutoRefCount<cIHitMan> hitMan(GetCachedHitMan());
    if (hitMan) hitMan->SetSegment(group, segment.Get());
    return files->QueryInterface(iid, out);
}

void cTSAudioMusicDirectory::UnmountGroup(uint32_t group)
{
    cRZAutoRefCount<cIGZSndDataSourceCreator> creator;
    if (GetCachedSoundManager()->QueryCreator2(kSoundCreatorKey, cIGZSndDataSourceCreator::kIid, creator.AsPPVoid()))
        creator->ForgetGroup(group);
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    const cRZAutoRefCount<cIHitMan> hitMan(GetCachedHitMan());
    if (hitMan) {
        hitMan->QuerySegment(group, cIGZPersistDBSegment::kIID, segment.AsPPVoid());
        hitMan->RemoveSegment(group);
    }
    if (!segment) return;
    ResourceManagerRef resources;
    GetResourceManager(resources);
    if (resources) resources->RemoveSegment(segment.Get());
}

void cTSAudioMusicDirectory::SetTrackEnabled(uint64_t id, bool enabled)
{
    for (Track &track : mTracks) {
        if (track.id != id) continue;
        if (mSettings) {
            const uint32_t word = music::LowWord(id);
            gz::AnyBoolean chosen(enabled);
            mSettings->SetProperty(&word, &chosen);
        }
        track.enabled = enabled;
        RebuildHitList();
        return;
    }
}

bool cTSAudioMusicDirectory::IsTrackEnabled(uint64_t id) const
{
    for (const Track &track : mTracks)
        if (track.id == id) return track.enabled;
    return true;
}

bool cTSAudioMusicDirectory::GetTrackName(uint64_t id, cIGZString *out) const
{
    for (const Track &track : mTracks) {
        if (track.id != id) continue;
        out->Copy(track.name);
        return true;
    }
    return false;
}

uint64_t cTSAudioMusicDirectory::FindTrackId(const cIGZString *name) const
{
    for (const Track &track : mTracks)
        if (name->CompareTo(track.name, true) == 0) return track.id;
    return 0;
}
