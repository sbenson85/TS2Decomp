// nTSSG::cVideoBroadcastManager (lane 261123i): creation, the interfaces, the channel map and the timer message.
#include "sg/cVideoBroadcastManager.h"

#include "app/AppDebugger.h" // AllocateListNodes, ListHeader, DestroyStringListNodes
#include "app/AppInit.h"     // GetAppOptionText, GetAppOptionList
#include "app/AppServices2.h" // DirectoryExists
#include "app/SpecialFolders.h" // EnsureDirectory
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cGZAny.h" // GZString
#include "gz/cGZDBSegmentDirectoryFiles.h" // DirKeyVector, cGZPersistResourceKey
#include "gz/cIGZFile.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "gz/cIGZString.h"
#include "gz/cGZRESIDtoExtensionMap.h" // cIGZPersistRESIDtoExtensionMap
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZDBSerialRecordAsIGZFile.h"
#include "ifaces/cIGZPersistDBRecord.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cITSPersistSystem.h"
#include "misc/UtilitiesC.h"    // MessageIdSet
#include "rz/DirectoryScan.h"
#include "rz/Singleton_20ddfb.h" // RZFramework, ScopedRef
#include "rz/cRZFile.h"          // PathExists
#include "rz/MiscHelpersB.h"    // MessageIdSet
#include "rz/ServiceGetters.h"  // CachedServiceGetter (the persist system)
#include "rz/StaticGetters.h"   // GZCOM
#include "rz/StringKeyParser.h" // Crc24, Crc32, ParseNumber, cRZStringHelpers
#include "rz/cGZAllocatorService.h" // FreeThroughAllocatorService
#include "rz/cRZFileName.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZStringSub.h"
#include "ts/CountedRef.h"

#include <cstring>
#include <list>
#include <new>
#include <string>

namespace nTSSG {

namespace {

constexpr uint32_t kUserDirectoryOption = 0xade2e3ba; // the user's directory (a text option, read here as a list)
constexpr uint32_t kSoundRendererClass = 0x23cecba0;  // the sound renderer service Initialize keeps at +0x1c
constexpr uint32_t kSoundRendererIid = 0x106077d2;

// A cRZString on the stack, as the image's bodies keep them: built inline (the vtable word, the text, count 0) or by
// one of the class's constructors, destroyed (0x141193) at the end of its scope.
struct LocalString {
    union {
        cRZString s;
    };
    struct Raw {};
    explicit LocalString(Raw) {} // for a builder that constructs into raw memory (cRZStringSub::Mid)
    LocalString() { s.Construct(); }
    LocalString(const char *data, uint32_t length)
    {
        ::new (&s) cRZString(data, length);
    }
    explicit LocalString(const cRZString &from) : LocalString(from.mString.data(), static_cast<uint32_t>(from.mString.size())) {}
    LocalString(const cRZString &from, uint32_t start, uint32_t count) { s.Construct(from, start, count); }
    LocalString(const LocalString &) = delete;
    LocalString &operator=(const LocalString &) = delete;
    ~LocalString() { s.Destruct(); }
};

// The directories of an app option: GetAppOptionList (0x1d0c60) fills a std::list<std::string> whose nodes (0x20
// bytes: next, prev, the text) come from the allocator service (0x1e7190); the nodes and the sentinel are freed at
// the end of the scope (0x1d5ea0, 0x197100).
struct OptionDirectories {
    struct Node {
        Node *mNext;
        Node *mPrev;
        GZString mText;
    };
    static_assert(sizeof(Node) == 0x20, "a std::list<std::string> node");
    appdebugger::ListHeader list{nullptr, 0};
    OptionDirectories()
    {
        Node *const sentinel = static_cast<Node *>(appdebugger::AllocateListNodes(1, 0));
        sentinel->mNext = sentinel;
        sentinel->mPrev = sentinel;
        list.mHead = sentinel;
    }
    explicit OptionDirectories(uint32_t option) : OptionDirectories() { Read(option, 1); }
    // The option's directories in place of the list's (slot 5 empties it first), the overrides skipped when
    // `defaultsOnly`.
    void Read(uint32_t option, uint32_t defaultsOnly)
    {
        appinit::GetAppOptionList(option, &list, 1, defaultsOnly,
                                 0xffffffffu);
    }
    OptionDirectories(const OptionDirectories &) = delete;
    OptionDirectories &operator=(const OptionDirectories &) = delete;
    ~OptionDirectories()
    {
        appdebugger::DestroyStringListNodes(&list, list.mHead);
        FreeThroughAllocatorService(list.mHead, 1);
    }
    const Node *End() const { return static_cast<const Node *>(list.mHead); }
    const Node *First() const { return End()->mNext; }
};

// The [Broadcasts] keys' values, in file order (the image's callback 0x2abf70 does the same into its list).
void __cdecl CollectBroadcastName(const cIGZString *, const cIGZString *value, void *context)
{
    static_cast<std::list<std::string> *>(context)->emplace_back(value->Data(), value->Strlen());
}

// The value of (section, key) in `out` (left as it was when the ini has none).
void ReadIniString(cRZIniFile *ini, const cRZString &section, const char *key, uint32_t keyLength, LocalString &out)
{
    // Called directly (the reader is the caller's own cRZIniFile), like the original.
    ini->cRZIniFile::GetString(*section.AsInterface(), *LocalString(key, keyLength).s.AsInterface(), out.s.AsInterface());
}

using ChannelRef = cRZAutoRefCount<cVideoBroadcastChannel>;

// A DirectoryScan in the frame, as the image builds it inline (0x1c48da: not "." or ".."; destroyed by 0x1c49eb), made
// through the class's hooked entry points.
struct LocalScan {
    alignas(::DirectoryScan) uint8_t bytes[sizeof(::DirectoryScan)];
    ::DirectoryScan *scan;
    LocalScan(const cRZString &directory, bool scanNow)
        : scan(DirectoryScanAdapters::Construct(bytes, nullptr, &directory, scanNow, false, false)) {}
    LocalScan(const LocalScan &) = delete;
    LocalScan &operator=(const LocalScan &) = delete;
    ~LocalScan() { DirectoryScanAdapters::Destruct(scan, nullptr); }
};

// The persist system service (0x10faf6c's cache), null before it exists.
void *PersistSystem()
{
    return CachedServiceGetter<ts2_rva_10faf6c, cVideoBroadcastChannel::kPersistId, cVideoBroadcastChannel::kPersistIid>();
}

// The persist system's resource manager (its slot 3, not counted), asked for at each use as the image does.
ifaces::cIGZPersistResourceManager *Resources(void *persist)
{
    return reinterpret_cast<ifaces::cIGZPersistResourceManager *>(As<ifaces::cITSPersistSystem>(persist)->GetResourceManager());
}

constexpr uint32_t kDirectoryFilesClass = 0xa079ce1b; // the loose-file segment (cGZDBSegmentDirectoryFiles)
constexpr uint32_t kDirectoryFilesIid = 0x856c8cf7;   // its cIGZPersistDBSegmentDirectoryFiles face
constexpr uint32_t kSegmentIid = 0x656b8f0c;          // cIGZPersistDBSegment (the +4 face)

constexpr uint32_t kSerialRecordIid = 0xc56b8f08; // cIGZPersistDBSerialRecord
constexpr uint32_t kRecordFileClass = 0x0a32c0da; // cGZDBSerialRecordAsIGZFile
constexpr uint32_t kRecordFileIid = 0x8a32c0ac;
constexpr uint32_t kOpenRead = 1;                 // the segment's OpenRecord mode

// A counted slot as the void** a QueryInterface or factory fills.
template <class T> struct AdoptOut {
    fx::CountedRef<T> &ref;
    void *raw = nullptr;
    ~AdoptOut() { ref.Adopt(static_cast<T *>(raw)); }
    operator void **() { return &raw; }
};
template <class T> AdoptOut<T> Out(fx::CountedRef<T> &ref) { return {ref}; }

// A settings folder under the user's movie directory: the joined path made (EnsureDirectory), then the same path,
// joined again, added as a user folder. Inline twice in 0x2acc80.
void AddUnderUserMovies(cVideoBroadcastManager &manager, const cRZString &userMovies, const cRZString &folder)
{
    {
        const std::string joined = userMovies.mString + folder.mString;
        LocalString path(joined.data(), static_cast<uint32_t>(joined.size()));
        folders::EnsureDirectory(&path.s);
    }
    const std::string joined = userMovies.mString + folder.mString;
    manager.AddBroadcastFolder(LocalString(joined.data(), static_cast<uint32_t>(joined.size())).s, true);
}

} // namespace

cVideoBroadcastManager::cVideoBroadcastManager()
{
    mMessageIds.insert(kTimerMessage);
}

// The members go in reverse order (the settings string, the channels, the set, +0x1c, +0x18), then cRZUnknown.
cVideoBroadcastManager::~cVideoBroadcastManager() = default;

cIVideoBroadcastManager *__cdecl cVideoBroadcastManager::Create()
{
    return new (std::nothrow) cVideoBroadcastManager;
}

uint32_t __cdecl cVideoBroadcastManager::ClassId()
{
    return kClassId;
}

uint32_t cVideoBroadcastManager::KeyOf(const char *name)
{
    return StringKeyParser::Crc24(name, 0) | 0xff000000u;
}

bool cVideoBroadcastManager::QueryInterface(uint32_t riid, void **out)
{
    void *face;
    if (riid == kMessageTargetIid) {
        face = static_cast<cIGZMessageTarget2 *>(this);
    } else if (riid == cIGZFileNameToResKeyConverter::kIid) {
        face = static_cast<cIGZFileNameToResKeyConverter *>(this);
    } else if (riid == cIVideoBroadcastManager::kIid) {
        face = static_cast<cIVideoBroadcastManager *>(this);
    } else {
        return rz::cRZUnknown::QueryInterface(riid, out);
    }
    *out = face;
    AddRef();
    return true;
}

uint32_t cVideoBroadcastManager::AddRef()
{
    return rz::cRZUnknown::AddRef();
}

uint32_t cVideoBroadcastManager::Release()
{
    return rz::cRZUnknown::Release();
}

bool cVideoBroadcastManager::Initialize()
{
    if (mInitialized) return true;
    ScopedRef renderer{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kSoundRendererClass, kSoundRendererIid, &renderer.mObject);
    if (static_cast<cIGZUnknown *>(renderer.mObject) != mSoundRenderer.mObject) {
        cIGZUnknown *const fresh = static_cast<cIGZUnknown *>(renderer.mObject);
        cIGZUnknown *const old = mSoundRenderer.mObject;
        if (fresh) fresh->AddRef();
        mSoundRenderer.mObject = fresh;
        if (old) old->Release();
    }
    mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this),
                              nullptr);
    bool result = false;
    if (void *const persist = PersistSystem()) {
        using Node = OptionDirectories::Node;
        LocalString path;
        OptionDirectories dirs;
        // The user's directories, last first: "Broadcast.ini" in each (the one string reused).
        dirs.Read(kUserDirectoryOption, 0);
        for (const Node *node = dirs.End(); node != dirs.First();) {
            node = node->mPrev;
            path.s.mString.assign(node->mText.c_str());
            path.s.mString = path.s.mString + "Broadcast.ini";
            if (cRZFile::PathExists(*path.s.AsInterface())) LoadBroadcastChannels(path.s);
        }
        // The game's movie directories (defaults only), last first: every .ini file in "Games/INI/" under each.
        dirs.Read(kGameMoviesOption, 1);
        for (const Node *node = dirs.End(); node != dirs.First();) {
            node = node->mPrev;
            const char *const text = node->mText.c_str();
            const LocalString base(text, static_cast<uint32_t>(std::strlen(text)));
            const std::string joined = base.s.mString + "Games/INI/";
            LocalString directory(joined.data(), static_cast<uint32_t>(joined.size()));
            if (!as2::DirectoryExists(&directory.s)) continue;
            const LocalScan scan(directory.s, false);
            dscan::PathList files;
            if (!scan.scan->ListFiles(&files)) continue;
            for (const dscan::Path &entry : files) {
                cRZFileName name(entry.s);
                LocalString extension(*name.GetExtensionSplit());
                reinterpret_cast<cRZStringHelpers *>(&extension.s)->LowerCase();
                if (extension.s.CompareTo(".ini", 0xffffffffu, true) != 0) continue;
                const std::string full = directory.s.mString + entry.s.mString;
                const LocalString file(full.data(), static_cast<uint32_t>(full.size()));
                if (cRZFile::PathExists(*file.s.AsInterface())) LoadBroadcastChannels(file.s);
            }
        }
        // The settings resources the persist system knows, in its order.
        DirKeyVector keys;
        As<ifaces::cITSPersistSystem>(persist)->ListKeysOfType(&keys, kSettingsGroup);
        for (const cGZPersistResourceKey &key : keys) ReadBroadcastSettings(&key);
        result = true;
        mInitialized = 1;
    }
    renderer.ReleaseObject();
    return result;
}

bool cVideoBroadcastManager::ReadSettings(cIGZUnknown *segment)
{
    if (!segment) return false;
    DirKeyVector keys;
    As<ifaces::cIGZPersistDBSegment>(segment)->GetResourceKeyList(&keys, nullptr);
    const bool any = !keys.empty();
    for (const cGZPersistResourceKey &key : keys) {
        if (key.group != kSettingsGroup) continue;
        ReadBroadcastSettings(&key);
    }
    return any;
}

bool cVideoBroadcastManager::Shutdown()
{
    if (mInitialized) {
        ClearChannels();
        mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this),
                nullptr);
        mService18.Reset();
        mSoundRenderer.Reset();
        mInitialized = 0;
    }
    return true;
}

bool cVideoBroadcastManager::TuneReceiver(uint32_t receiver, const char *name)
{
    if (std::strcmp(name, "tvstation_none") == 0) {
        DetachReceiver(receiver); // through the vtable (slot 7)
        return true;
    }
    const ChannelRef target(FindChannel(KeyOf(name)));
    if (!target.Get()) return false;
    for (auto it = mChannels.begin(); it != mChannels.end(); ++it) {
        const ChannelRef other(it->second.Get());
        if (other.Get() != target.Get() && other->HasReceiver(receiver)) {
            other->RemoveReceiver(receiver);
            break;
        }
    }
    return target->AddReceiver(receiver);
}

bool cVideoBroadcastManager::DetachReceiver(uint32_t receiver)
{
    for (auto it = mChannels.begin(); it != mChannels.end(); ++it) {
        const ChannelRef other(it->second.Get());
        if (other->HasReceiver(receiver)) {
            other->RemoveReceiver(receiver);
            return true;
        }
    }
    return false;
}

bool cVideoBroadcastManager::HasChannel(const char *name)
{
    return FindChannel(KeyOf(name)) != nullptr;
}

bool cVideoBroadcastManager::DoMessage(void *message)
{
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid());
    // ORIGINAL-BUG: the answer is not tested; a message without the standard face is called through null.
    if (standard->GetType() != kTimerMessage) return true;
    cRZAutoRefCount<cIGZString> text;
    standard->GetString(kStringIid, text.AsPPVoid());
    // ORIGINAL-BUG: the string is not tested either.
    const ChannelRef ch(FindChannel(KeyOf(text->ToChar())));
    if (!ch.Get()) return false;
    if (ch->IsPlaying()) {
        ch->Advance();
    } else if (ch->HasEnded() || ch->IsStopping()) {
        ch->StopReceivers();
        ch->Stop();
    } else {
        ch->Start();
    }
    return true;
}

bool cVideoBroadcastManager::IsResourceFileName(const cIGZString *, cIGZUnknown *segment)
{
    return static_cast<::cIGZPersistDBSegmentDirectoryFiles *>(segment)->GetExtensionMap() != nullptr;
}

bool cVideoBroadcastManager::KeyFromFileName(const cIGZString *name, cGZPersistResourceKey *key, cIGZUnknown *segment)
{
    cIGZPersistRESIDtoExtensionMap *const extensions =
        static_cast<::cIGZPersistDBSegmentDirectoryFiles *>(segment)->GetExtensionMap();
    if (!extensions) return false;
    const uint32_t length = name->Strlen();
    const char *const data = name->Data();
    cRZFileName file{LocalString(data, length).s};
    LocalString stem(*file.GetNameSplit());
    LocalString extension(*file.GetExtensionSplit());
    reinterpret_cast<cRZStringHelpers *>(&stem.s)->LowerCase();
    uint32_t type;
    if (!extensions->GetTypeForExtension(*extension.s.AsInterface(), &type)) return false;
    const uint32_t crc = StringKeyParser::Crc32(stem.s.ToChar(), 1);
    const uint32_t instance = StringKeyParser::Crc24(stem.s.ToChar(), 0) | 0xff000000u;
    // A lowercased copy of the settings path that nothing reads (it only allocates and frees).
    LocalString unused(mSettingsPath.mString, 0, ~0u);
    reinterpret_cast<cRZStringHelpers *>(&unused.s)->LowerCase();
    uint32_t group;
    if (type == kMediaType) {
        const uint32_t directory = GroupOfDirectory(LocalString(mSettingsPath.mString, 0, ~0u).s);
        group = mUserFolder ? ~directory : directory;
        if (mGamesChannels) {
            type = kMediaType50;
        } else if (mHasCommercials) {
            type = kMediaType51;
        }
    } else if (type == kSettingsType) {
        group = kSettingsGroup;
        if (mGamesChannels) type = kSettingsType50;
    } else {
        group = crc;
    }
    key->type = type;
    key->resource = crc;
    key->group = group;
    key->instance = instance;
    return true;
}

uint32_t cVideoBroadcastManager::GroupOfDirectory(const cRZString &path)
{
    LocalString text(path.mString.data(), static_cast<uint32_t>(path.mString.size()));
    reinterpret_cast<cRZStringHelpers *>(&text.s)->LowerCase();
    cRZFileName::NormaliseSeparators(&text.s, '\\');
    // Never taken: NormaliseSeparators leaves a trailing '\\' (the directory part of the unlowered path otherwise).
    if (!reinterpret_cast<cRZStringHelpers *>(&text.s)->EndsWith("\\", 1, 1)) {
        cRZFileName file(path);
        text.s.mString = file.GetDirectory()->mString;
    }
    const uint32_t length = text.s.Strlen();
    const int32_t separator = text.s.RFind("\\", length - 2, true);
    if (separator == -1) return 0;
    {
        LocalString last{LocalString::Raw{}};
        Sub(text.s).Mid(&last.s, uint32_t(separator) + 1, length - uint32_t(separator) - 2);
        text.s.mString = last.s.mString;
    }
    return StringKeyParser::Crc24(text.s.ToChar(), 0) | 0xff000000u;
}

bool cVideoBroadcastManager::AddBroadcastFolder(const cRZString &directory, bool userData)
{
    LocalString folder(directory);
    cRZFileName::NormaliseSeparators(&folder.s, '\\');
    const LocalScan listing(folder.s, true);
    if (listing.scan->mCount == 0) return false;
    void *const persist = PersistSystem();
    if (!persist) return false;

    // A segment already on this folder.
    const uint32_t count = Resources(persist)->GetSegmentCount();
    for (uint32_t i = 0; i < count; ++i) {
        ifaces::cIGZPersistDBSegment *const segment = Resources(persist)->GetSegmentAt(i);
        if (!segment) continue;
        LocalString path;
        segment->GetPath(path.s.AsInterface());
        if (path.s.mString == folder.s.mString) return true;
    }

    cRZAutoRefCount<::cIGZPersistDBSegmentDirectoryFiles> files;
    GZCOM()->GetClassObject(kDirectoryFilesClass, kDirectoryFilesIid, files.AsPPVoid());
    if (!files.Get()) return false;
    files->SetKeyConverter(static_cast<cIGZFileNameToResKeyConverter *>(this));
    files->SetMatchResourceZero(true);
    files->SetMatchInstanceOnly(true);
    files->SetHashNameInstances(true);
    if (cIGZPersistRESIDtoExtensionMap *const extensions = files->GetExtensionMap()) {
        extensions->AddExtension(kSettingsType, *LocalString("ini", 3).s.AsInterface());
        extensions->AddExtension(kMediaType, *LocalString("movie", 5).s.AsInterface());
        extensions->AddExtension(kMediaType, *LocalString("avi", 3).s.AsInterface());
    }

    cRZAutoRefCount<ifaces::cIGZPersistDBSegment> segment;
    files->QueryInterface(kSegmentIid, segment.AsPPVoid());
    mSettingsPath.mString.mString = folder.s.mString;
    mUserFolder = userData;
    // ORIGINAL-BUG: the QueryInterface answer is not tested; an object without the segment face is called through null.
    segment->SetPath(folder.s.AsInterface());
    segment->SetSegmentCache(Resources(persist)->GetDefaultSegment()); // slot 47: the manager's +0x84, its segment cache
    if (!segment->Init() || !segment->Open(1, 0)) return false;
    Resources(persist)->AddSegment(segment.Get());
    return true;
}

void cVideoBroadcastManager::LoadBroadcastChannels(const cRZString &path)
{
    cRZIniFile settings(*path.AsInterface());
    cRZFileName file(path);
    LocalString drive{LocalString::Raw{}};
    file.GetDrivePath(&drive.s);
    AddBroadcastFolder(drive.s, false);

    std::list<std::string> names;
    settings.ForEachKey(*LocalString("Broadcasts", 10).s.AsInterface(), &CollectBroadcastName, &names);
    for (const std::string &name : names) {
        LocalString section(name.data(), static_cast<uint32_t>(name.size()));
        reinterpret_cast<cRZIniStringHelpers *>(&section.s)->TrimBoth();
        reinterpret_cast<cRZStringHelpers *>(&section.s)->LowerCase();

        LocalString games;
        ReadIniString(&settings, section.s, "IsGames", 7, games);
        mGamesChannels = StringKeyParser::ParseNumber(games.s.ToChar()) == 1;

        LocalString folder;
        ReadIniString(&settings, section.s, "Folder", 6, folder);
        if (!folder.s.mString.empty()) AddFolderUnderMovieDirectories(folder.s);

        LocalString commercials;
        ReadIniString(&settings, section.s, "CommercialFolder", 16, commercials);
        mHasCommercials = !commercials.s.mString.empty();
        if (mHasCommercials) AddFolderUnderMovieDirectories(commercials.s);
    }
}

void cVideoBroadcastManager::AddFolderUnderMovieDirectories(const cRZString &folder)
{
    const OptionDirectories game(kGameMoviesOption);
    for (const OptionDirectories::Node *node = game.First(); node != game.End(); node = node->mNext) {
        const std::string joined = node->mText.c_str() + folder.mString;
        AddBroadcastFolder(LocalString(joined.data(), static_cast<uint32_t>(joined.size())).s, false);
    }
    const OptionDirectories user(kUserMoviesOption);
    for (const OptionDirectories::Node *node = user.First(); node != user.End(); node = node->mNext) {
        const std::string joined = node->mText.c_str() + folder.mString;
        AddBroadcastFolder(LocalString(joined.data(), static_cast<uint32_t>(joined.size())).s, true);
    }
}

void cVideoBroadcastManager::ReadBroadcastSettings(const cGZPersistResourceKey *key)
{
    cIGZFile *file = nullptr;
    if (OpenSettingsFile(key, &file)) {
        cRZIniFile settings(file); // read from the open file
        std::list<std::string> names;
        settings.ForEachKey(*LocalString("Broadcasts", 10).s.AsInterface(), &CollectBroadcastName, &names);
        LocalString userMovies;
        appinit::GetAppOptionText(kUserMoviesOption, &userMovies.s, 1, 1,
                                 0xffffffffu);
        // ORIGINAL-BUG: one string takes every section's "Folder" and "CommercialFolder" and is kept across sections, so
        // a section without the key reads the value last read (another section's folder, or its own Folder as its
        // CommercialFolder).
        LocalString folder;
        for (const std::string &name : names) {
            LocalString section(name.data(), static_cast<uint32_t>(name.size()));
            reinterpret_cast<cRZIniStringHelpers *>(&section.s)->TrimBoth();
            reinterpret_cast<cRZStringHelpers *>(&section.s)->LowerCase();
            const uint32_t channelKey = KeyOf(section.s.ToChar());
            if (static_cast<cIVideoBroadcastManager *>(this)->HasChannel(section.s.ToChar())) continue;

            // ORIGINAL-BUG: the allocation is not tested; a failed one is called through null.
            const ChannelRef ch(new (std::nothrow) cVideoBroadcastChannel);
            ch->SetKey(channelKey);
            ch->SetName(*section.s.AsInterface());

            ReadIniString(&settings, section.s, "Folder", 6, folder);
            if (!folder.s.mString.empty()) {
                const uint32_t group = GroupOfDirectory(LocalString(folder.s).s);
                ch->SetShowGroups(group, ~group);
                AddUnderUserMovies(*this, userMovies.s, folder.s);
            }
            ReadIniString(&settings, section.s, "CommercialFolder", 16, folder);
            mHasCommercials = !folder.s.mString.empty();
            if (mHasCommercials) {
                const uint32_t group = GroupOfDirectory(LocalString(folder.s).s);
                ch->SetCommercialGroup(group);
                ch->SetCommercialGroupAlt(~group);
                AddUnderUserMovies(*this, userMovies.s, folder.s);
            }

            LocalString fileName;
            ReadIniString(&settings, section.s, "File", 4, fileName);
            ch->SetFileInstance(FileInstanceOf(LocalString(fileName.s).s));
            LocalString games;
            ReadIniString(&settings, section.s, "IsGames", 7, games);
            ch->SetSequential(StringKeyParser::ParseNumber(games.s.ToChar()) == 1);
            LocalString interval;
            ReadIniString(&settings, section.s, "CommercialInterval", 18, interval);
            ch->SetCommercialInterval(StringKeyParser::ParseNumber(interval.s.ToChar()));
            LocalString dontRestart;
            ReadIniString(&settings, section.s, "DontRestart", 11, dontRestart);
            ch->SetDontRestart(StringKeyParser::ParseNumber(dontRestart.s.ToChar()) == 1);
            if (ch->Prepare()) AddChannel(ch.Get());
        }
    }
    if (file) file->Release();
}

bool __stdcall cVideoBroadcastManager::OpenSettingsFile(const cGZPersistResourceKey *key, cIGZFile **out)
{
    void *const persist = PersistSystem();
    if (!persist) return false;
    ifaces::cIGZPersistResourceManager *const resources = Resources(persist);
    const auto *const resourceKey = reinterpret_cast<const ::cGZPersistResourceKey *>(key);
    fx::CountedRef<cIGZUnknown> segment;
    if (!resources->FindSegmentWithKey(resourceKey, Out(segment))) return false;
    fx::CountedRef<cIGZUnknown> record;
    if (As<ifaces::cIGZPersistDBSegment>(segment.Get())->OpenRecord(resourceKey, Out(record), kOpenRead)) {
        fx::CountedRef<cIGZUnknown> serial;
        record->QueryInterface(kSerialRecordIid, Out(serial));
        fx::CountedRef<cIGZUnknown> wrapper;
        cIGZCOM *const com = GZCOM();
        wrapper.Reset();
        com->GetClassObject(kRecordFileClass, kRecordFileIid, Out(wrapper));
        if (wrapper.Get()) {
            wrapper->AddRef();
            auto *const asFile = As<ifaces::cIGZDBSerialRecordAsIGZFile>(wrapper.Get());
            asFile->SetRecord(serial.Get());
            *out = reinterpret_cast<cIGZFile *>(asFile->AsFile()); // the slot interface's view of the same face
            return true;
        }
        serial.Reset();
    }
    // ORIGINAL-BUG: the record is closed also when OpenRecord failed and left it null (a null call).
    As<ifaces::cIGZPersistDBRecord>(record.Get())->Close();
    return false;
}

uint32_t cVideoBroadcastManager::FileInstanceOf(const cRZString &name)
{
    LocalString lower(name);
    reinterpret_cast<cRZStringHelpers *>(&lower.s)->LowerCase();
    cRZFileName file(lower.s);
    return StringKeyParser::Crc24(file.mName.AsInterface()->ToChar(), 0) | 0xff000000u;
}

void cVideoBroadcastManager::AddChannel(cVideoBroadcastChannel *channel)
{
    if (!channel) return;
    mChannels[channel->mKey].Assign(channel);
}

bool cVideoBroadcastManager::FileNameFromKey(const cGZPersistResourceKey *, cIGZString *, cIGZString *, cIGZUnknown *)
{
    return false;
}

cVideoBroadcastChannel *cVideoBroadcastManager::FindChannel(uint32_t key)
{
    const auto found = mChannels.find(key);
    if (found == mChannels.end()) return nullptr;
    const ChannelRef held(found->second.Get());
    return held.Get();
}

void cVideoBroadcastManager::ClearChannels()
{
    while (!mChannels.empty()) {
        const auto first = mChannels.begin();
        const ChannelRef ch(first->second.Get());
        if (ch->IsPlaying()) ch->Stop();
        ch->Close();
        mChannels.erase(first);
    }
}

// ---- adapters ----

using Self = cVideoBroadcastManager;
using Adapters = cVideoBroadcastManagerAdapters;

Self *__fastcall Adapters::Construct(Self *memory, void *)
{
    return ::new (memory) Self;
}

void __fastcall Adapters::Destruct(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
}

Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}

cVideoBroadcastChannel *__fastcall Adapters::FindChannel(Self *self, void *, uint32_t key)
{
    [[msvc::forceinline_calls]] return self->Self::FindChannel(key);
}

void __fastcall Adapters::ClearChannels(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::ClearChannels();
}

bool __fastcall Adapters::ReadSettings(cIVideoBroadcastManager *face, void *, cIGZUnknown *segment)
{
    __assume(face != nullptr);
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::ReadSettings(segment);
}

bool __fastcall Adapters::Shutdown(cIVideoBroadcastManager *face, void *)
{
    __assume(face != nullptr);
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::Shutdown();
}

bool __fastcall Adapters::Initialize(cIVideoBroadcastManager *face, void *)
{
    __assume(face != nullptr);
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::Initialize();
}

bool __fastcall Adapters::TuneReceiver(cIVideoBroadcastManager *face, void *, uint32_t receiver, const char *name)
{
    __assume(face != nullptr);
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::TuneReceiver(receiver, name);
}

bool __fastcall Adapters::DetachReceiver(cIVideoBroadcastManager *face, void *, uint32_t receiver)
{
    __assume(face != nullptr);
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::DetachReceiver(receiver);
}

bool __fastcall Adapters::HasChannel(cIVideoBroadcastManager *face, void *, const char *name)
{
    __assume(face != nullptr);
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::HasChannel(name);
}

bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    __assume(face != nullptr);
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::DoMessage(message);
}

bool __fastcall Adapters::KeyFromFileName(cIGZFileNameToResKeyConverter *face, void *, const cIGZString *name,
                                          cGZPersistResourceKey *key, cIGZUnknown *segment)
{
    __assume(face != nullptr);
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::KeyFromFileName(name, key, segment);
}

uint32_t __fastcall Adapters::GroupOfDirectory(Self *self, void *, StringByValue path)
{
    cRZString &text = *reinterpret_cast<cRZString *>(&path);
    const uint32_t group = self->GroupOfDirectory(text);
    text.Destruct();
    return group;
}

bool __fastcall Adapters::AddBroadcastFolder(Self *self, void *, const cRZString *directory, bool userData)
{
    [[msvc::forceinline_calls]] return self->Self::AddBroadcastFolder(*directory, userData);
}

void __fastcall Adapters::LoadBroadcastChannels(Self *self, void *, const cRZString *path)
{
    [[msvc::forceinline_calls]] self->Self::LoadBroadcastChannels(*path);
}

void __fastcall Adapters::ReadBroadcastSettings(Self *self, void *, const cGZPersistResourceKey *key)
{
    [[msvc::forceinline_calls]] self->Self::ReadBroadcastSettings(key);
}

} // namespace nTSSG
