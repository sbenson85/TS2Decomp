#pragma once
// nTSSG::cVideoBroadcastManager (lane 261123i, the VB cluster's first half): the scene side's TV and radio stations. It
// keeps the broadcast channels by name (key Crc24(name) | 0xff000000), reads their settings from the resource segments
// (ReadSettings: the keys of group 0xce8b45b7), tunes receivers (a TV set's id) to one channel at a time, and steps the
// channels on its timer message (0xc4895b8, the channel's name as the message's string). Its +0x10 face is the image's
// one cIGZFileNameToResKeyConverter: the loose-file segment asks it to name its files.
//
// RTTI 0x109f030, 0x54 bytes, built /O2 (tools/flagprofile.py: speed). Faces (RTTI order):
//   +0x00 rz::cRZUnknown (the image's vtable 0xdb35f4, 6 slots; QI 0x2adab0, slot 3 the deleting destructor 0x2a9ea0)
//   +0x08 cIVideoBroadcastManager (0xdb3610, 9 slots)
//   +0x0c cIGZMessageTarget2 (0xdb3638, 4 slots)
//   +0x10 cIGZFileNameToResKeyConverter (0xdb364c, 6 slots)
// The secondary faces' slots 0-2 are the compiler's adjustor thunks (0x2adaf9, 0x2adb01, 0x2adb09: never hooked).
// Creation: the factory 0x2ab880 (cdecl: new 0x54, this constructor, the +8 face); its class id is 0x6c4f4a1a (0x2ab8e0).
//
// The channel (cVideoBroadcastChannel, vtable 0xdbea3c, 0x3bc000-0x3be1ff) is the cluster's second half
// (src/sg/cVideoBroadcastChannel.h, lane 261124e).
#include "gz/cIGZFileNameToResKeyConverter.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "rz/RZUnknownBase.h"
#include "sg/cVideoBroadcastChannel.h"
#include "ts/cTSFamilyRelationshipArray.h" // cRZAutoRefCount
#include "ts/nTSSGNHoodOccupantManager.h"  // SGCountedRef, SGString

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include "rz/MessageIdSet.h"

class cIGZFile;

namespace nTSSG {

// The manager's own face (iid 0x4c4f4a15). Receivers are the ids a channel keeps them under (its map at +0x8c).
class cIVideoBroadcastManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4c4f4a15;
    // 3, 0x2ac040 (2852 B): once, keeps the sound renderer, listens for the timer message, loads the channels from the
    // ini files and the settings resources; false without a persist system.
    virtual bool Initialize() = 0;
    // 4, 0x2acb70: a resource segment's keys of the settings group (0xce8b45b7) read into channels (ReadBroadcastSettings);
    // true when the segment has any key, false for none or no segment.
    virtual bool ReadSettings(cIGZUnknown *segment) = 0;
    // 5, 0x2adca0: when initialised, every channel stopped and closed, the timer message no longer listened for, the
    // two services dropped; true.
    virtual bool Shutdown() = 0;
    // 6, 0x2a9fc0: the receiver tuned to the named channel ("tvstation_none": detached, slot 7, and true): taken off
    // the first other channel that has it, then added (the answer); false for an unknown name.
    virtual bool TuneReceiver(uint32_t receiver, const char *name) = 0;
    // 7, 0x2adbe0: the receiver taken off the first channel that has it; false when none has.
    virtual bool DetachReceiver(uint32_t receiver) = 0;
    // 8, 0x2abf40: whether a channel has this name.
    virtual bool HasChannel(const char *name) = 0;
};

class cVideoBroadcastManager : public rz::cRZUnknown,
                               public cIVideoBroadcastManager,
                               public cIGZMessageTarget2,
                               public cIGZFileNameToResKeyConverter {
public:
    static constexpr uint32_t kSize = 0x54;
    static constexpr uint32_t kVTable = 0xdb35f4;          // the image's tables (the tests relate ours to them)
    static constexpr uint32_t kManagerVTable = 0xdb3610;
    static constexpr uint32_t kMessageVTable = 0xdb3638;
    static constexpr uint32_t kConverterVTable = 0xdb364c;
    static constexpr uint32_t kClassId = 0x6c4f4a1a;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;
    static constexpr uint32_t kTimerMessage = 0xc4895b8;   // the one message listened for: a channel's tick
    static constexpr uint32_t kSettingsGroup = 0xce8b45b7; // ReadSettings' resource group
    static constexpr uint32_t kStringIid = 0x89b7dc8;      // cIGZString

    // 0x2a9ca0: count 0, not initialised, no services, the message set holding the timer message, no channels, the
    // empty settings string, the three flags 0 (+0x53 as the allocator left it).
    cVideoBroadcastManager();
    // 0x2a9db0: the members in reverse (the string, the channels released, the set, +0x1c, +0x18); no Shutdown.
    // Primary slot 3, 0x2a9ea0: the deleting destructor (sized delete 0x54 with flag 1).
    ~cVideoBroadcastManager() override;
    cVideoBroadcastManager(const cVideoBroadcastManager &) = delete;
    cVideoBroadcastManager &operator=(const cVideoBroadcastManager &) = delete;

    // 0x2ab880 (cdecl): new 0x54 (null tested), the constructor, the +8 face.
    static cIVideoBroadcastManager *__cdecl Create();
    // 0x2ab8e0 (cdecl): the class id.
    static uint32_t __cdecl ClassId();

    // ---- cIGZUnknown (the secondary faces' entries are adjustor thunks) ----
    // 0x2adab0: the message face for 0x452294aa, the converter face for 0x489b753d, the manager face for 0x4c4f4a15
    // (counted through slot 1 after it is written; `out` not tested), cRZUnknown's answer for the rest.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override;  // cRZUnknown's (folded)
    uint32_t Release() override; // cRZUnknown's (folded)

    // ---- cIVideoBroadcastManager (+8) ----
    // 0x2ac040: true at once when initialised. Else mSoundRenderer becomes the sound renderer (service 0x23cecba0,
    // iid 0x106077d2; none without a framework), the message target subscribed to mMessageIds (0x1c0458), and false
    // without a persist system. Then the channels ini "Broadcast.ini" under each directory of the user option
    // 0xade2e3ba, and every "*.ini" file (case-insensitive) in "Games/INI/" under each directory of the game movies
    // option (defaults only), last directory first, are loaded (LoadBroadcastChannels, when the file exists); then
    // every key the persist system lists for kSettingsGroup (its slot 35) is read as settings (ReadBroadcastSettings),
    // in order, and the manager is initialised: true.
    bool Initialize() override;
    bool ReadSettings(cIGZUnknown *segment) override;
    bool Shutdown() override;
    bool TuneReceiver(uint32_t receiver, const char *name) override;
    bool DetachReceiver(uint32_t receiver) override;
    bool HasChannel(const char *name) override;

    // ---- cIGZMessageTarget2 (+0xc) ----
    // 0x2ab4a0: the timer message's channel (its name, the message's string) stepped: playing, advanced; ended or
    // stopping (its bytes +0x31 / +0x94), the receivers told and the channel stopped; else started. False for an
    // unknown channel; true otherwise and for other messages.
    bool DoMessage(void *message) override;

    // ---- cIGZFileNameToResKeyConverter (+0x10) ----
    // 3 (the image's folded 0x1f6b00): whether the segment's slot 12 answers non-zero.
    bool IsResourceFileName(const cIGZString *name, cIGZUnknown *segment) override;
    // 4, 0x2ab5e0 (lane 261124a): the key a broadcast file name stands for. The segment's slot 12 gives its
    // extension map (null: false); the name's extension gives the type (the map's GetTypeForExtension; false when it
    // has none). The instance is the CRC24 of the lowercased name part | 0xff000000, the resource its CRC32. The
    // group: for kMediaType the directory group of mSettingsPath (GroupOfDirectory), inverted with +0x52, the type
    // becoming kMediaType50 with +0x50 or else kMediaType51 with +0x51; for kSettingsType the settings group, the type
    // kSettingsType50 with +0x50; else the CRC32. True.
    bool KeyFromFileName(const cIGZString *name, cGZPersistResourceKey *key, cIGZUnknown *segment) override;
    // 5 (the image's folded 0x147110): false, nothing written.
    bool FileNameFromKey(const cGZPersistResourceKey *key, cIGZString *out, cIGZString *extension, cIGZUnknown *segment) override;

    // ---- members (__thiscall on the object) ----
    // 0x2ab8f0: the channel with this key, or null (counted while looked at; not counted for the caller).
    cVideoBroadcastChannel *FindChannel(uint32_t key);
    // 0x2adb20: every channel, first to last: stopped when playing, closed, its entry erased.
    void ClearChannels();

    // 0x2ab9c0 (the path taken by value in the image, which destroys it; ret 0x20): the CRC24 | 0xff000000 of the
    // path's last directory name, lowercased with its separators made '\\' (0x1c0f3b); 0 when no separator precedes it.
    uint32_t GroupOfDirectory(const cRZString &path);

    // 0x2aa120 (ret 8): a folder of broadcast files as a resource segment. The folder's separators made '\\'; false
    // when it lists nothing (a DirectoryScan) or there is no persist system; true when a segment of the resource
    // manager already has that path. Else a new loose-file segment (class 0xa079ce1b, its directory-files face) that
    // names its files through this manager's converter face, its flags +0xb1, +0xb0 and +0x7a set, "ini" mapped to
    // kSettingsType and "movie" / "avi" to kMediaType; mSettingsPath becomes the folder and mUserFolder `userData`;
    // the segment given the path and the resource manager's segment cache (its slot 47), then initialised, opened
    // for reading and added to the resource manager (the answer, false when either step fails). `userData`: the
    // folder is under the user's directory (option 0xcce43221), not the game's (0xeceb24ed).
    __declspec(noinline) bool AddBroadcastFolder(const cRZString &directory, bool userData);

    // 0x2aa5f0 (ret 4): the channels ini at `path` (a cRZIniFile). Its own directory added as a folder first; then for
    // each value of the [Broadcasts] keys, a section name (trimmed, lowercased): mGamesChannels from its "IsGames",
    // its "Folder" added under each of the game's then the user's movie directories, mHasCommercials from whether
    // its "CommercialFolder" is set, and that folder added the same way.
    __declspec(noinline) void LoadBroadcastChannels(const cRZString &path);
    // Inline twice in 0x2aa5f0: `folder` appended to each of the game's movie directories (app option 0xeceb24ed),
    // first to last, each added as a game folder; then the same under the user's (0xcce43221) as user folders.
    void AddFolderUnderMovieDirectories(const cRZString &folder);

    // 0x2acc80 (ret 4): one settings resource (ReadSettings' key) read as an ini of channels. Nothing when the resource
    // cannot be opened as a file (OpenSettingsFile). Else for each value of its [Broadcasts] keys a section name
    // (trimmed, lowercased) whose key Crc24 | 0xff000000 has no channel yet (HasChannel, through the +8 face): a new
    // channel named after it, counted while built, given "Folder"'s directory group and its complement as the show
    // groups and that folder under the user's movie directory made and added as a user folder (when set), the same
    // for "CommercialFolder" as the commercial groups (mHasCommercials from whether it is set), "File" as the file
    // instance (FileInstanceOf), "IsGames" == 1 as sequential, "CommercialInterval" and "DontRestart" == 1; kept in
    // the map when it prepares (AddChannel). The file is released at the end in either case.
    __declspec(noinline) void ReadBroadcastSettings(const cGZPersistResourceKey *key);
    // 0x2abd30 (stdcall, ret 8): the settings resource as a file. The resource manager's segment with the key (false
    // for none, or no persist system), its record opened for reading, its serial-record face wrapped in a record file
    // (class 0x0a32c0da, counted for the caller: `out`); false when the wrapper cannot be made (the record closed).
    static bool __stdcall OpenSettingsFile(const cGZPersistResourceKey *key, cIGZFile **out);
    // 0x2abbd0 (the name taken by value in the image, which destroys it; ret 0x20, `this` unused): the "File" value's
    // instance, Crc24 | 0xff000000 of the name part of the lowercased value as a cRZFileName.
    uint32_t FileInstanceOf(const cRZString &name);
    // 0x2a9ec0 (ret 4): the channel kept under its key (counted; an entry made when there is none; nothing for the
    // channel already there, or a null one).
    void AddChannel(cVideoBroadcastChannel *channel);

    static constexpr uint32_t kGameMoviesOption = 0xeceb24ed; // "Movies/" under the game's resource directories
    static constexpr uint32_t kUserMoviesOption = 0xcce43221; // "Movies/" under the user's directory

    static uint32_t KeyOf(const char *name);

    // KeyFromFileName's resource types (the file's type from its extension, and what it becomes with the flags).
    static constexpr uint32_t kMediaType = 0xce8b3fb8;
    static constexpr uint32_t kMediaType50 = 0xce8b3fc2;
    static constexpr uint32_t kMediaType51 = 0xce8b3fbc;
    static constexpr uint32_t kSettingsType = 0xae8b3fac;
    static constexpr uint32_t kSettingsType50 = 0x6e8b4354;

    // +0x00 cRZUnknown (vtable, count at +4); +0x08, +0x0c, +0x10 the interface vtables.
    uint8_t mInitialized = 0;                                           // +0x14
    uint8_t mPadding15[3];
    SGCountedRef mService18;                                                   // +0x18 not set here (Shutdown drops it first)
    SGCountedRef mSoundRenderer; // +0x1c the sound renderer (framework service 0x23cecba0, iid 0x106077d2), set by Initialize
    MessageIdSet mMessageIds;                                     // +0x20 the timer message
    std::map<uint32_t, cRZAutoRefCount<cVideoBroadcastChannel>> mChannels; // +0x28 by key
    SGString mSettingsPath;                                             // +0x30 KeyFromFileName's base name
    // Set per channel section by LoadBroadcastChannels (0x2aa5f0) and per folder by AddBroadcastFolder; KeyFromFileName
    // reads them for the files the segment of that folder names.
    uint8_t mGamesChannels = 0;  // +0x50 the section's "IsGames" == 1: the games types (kMediaType50, kSettingsType50)
    uint8_t mHasCommercials = 0; // +0x51 the section's "CommercialFolder" nonempty: kMediaType51
    uint8_t mUserFolder = 0;     // +0x52 the folder is under the user's directory: the media group inverted
    uint8_t mPadding53;
};
static_assert(sizeof(cVideoBroadcastManager) == cVideoBroadcastManager::kSize, "new 0x54 in 0x2ab880");
static_assert(offsetof(cVideoBroadcastManager, mInitialized) == 0x14);
static_assert(offsetof(cVideoBroadcastManager, mService18) == 0x18);
static_assert(offsetof(cVideoBroadcastManager, mMessageIds) == 0x20);
static_assert(offsetof(cVideoBroadcastManager, mChannels) == 0x28);
static_assert(offsetof(cVideoBroadcastManager, mSettingsPath) == 0x30);
static_assert(offsetof(cVideoBroadcastManager, mGamesChannels) == 0x50);
static_assert(offsetof(cVideoBroadcastManager, mUserFolder) == 0x52);

// The RVA hooks' entry points (src/hook/tables/VideoBroadcast.cpp): the class's members called qualified, `this` the
// face the image's body takes.
struct cVideoBroadcastManagerAdapters {
    using Self = cVideoBroadcastManager;
    static Self *__fastcall Construct(Self *memory, void *);                                        // 0x2a9ca0
    static void __fastcall Destruct(Self *self, void *);                                            // 0x2a9db0
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                 // 0x2a9ea0
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);           // 0x2adab0
    static cVideoBroadcastChannel *__fastcall FindChannel(Self *self, void *, uint32_t key);        // 0x2ab8f0
    static void __fastcall ClearChannels(Self *self, void *);                                       // 0x2adb20
    static bool __fastcall ReadSettings(cIVideoBroadcastManager *face, void *, cIGZUnknown *segment); // 0x2acb70
    static bool __fastcall Initialize(cIVideoBroadcastManager *face, void *);                       // 0x2ac040
    static bool __fastcall Shutdown(cIVideoBroadcastManager *face, void *);                         // 0x2adca0
    static bool __fastcall TuneReceiver(cIVideoBroadcastManager *face, void *, uint32_t receiver, const char *name); // 0x2a9fc0
    static bool __fastcall DetachReceiver(cIVideoBroadcastManager *face, void *, uint32_t receiver); // 0x2adbe0
    static bool __fastcall HasChannel(cIVideoBroadcastManager *face, void *, const char *name);     // 0x2abf40
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);              // 0x2ab4a0
    static bool __fastcall KeyFromFileName(cIGZFileNameToResKeyConverter *face, void *, const cIGZString *name,
                                           cGZPersistResourceKey *key, cIGZUnknown *segment);             // 0x2ab5e0
    // The image's caller hands over a cRZString by value (0x20 bytes on the stack), destroyed here.
    struct StringByValue {
        uint32_t words[sizeof(cRZString) / 4];
    };
    static uint32_t __fastcall GroupOfDirectory(Self *self, void *, StringByValue path);             // 0x2ab9c0
    static bool __fastcall AddBroadcastFolder(Self *self, void *, const cRZString *directory, bool userData); // 0x2aa120
    static void __fastcall LoadBroadcastChannels(Self *self, void *, const cRZString *path);         // 0x2aa5f0
    static void __fastcall ReadBroadcastSettings(Self *self, void *, const cGZPersistResourceKey *key);     // 0x2acc80
};

} // namespace nTSSG
