#pragma once
// cTSAudioMusicDirectory (lane 261224b): the tracks of one music category ("nhood", "build", ...): the game's, found by the
// category's resource group, and the player's own files in the folder of that name under the user's music folder. It keeps
// which tracks are enabled (the player's choice, saved in the folder's "settings" file) and the hit list of the enabled
// ones. The music manager builds one per category. RVAs are 1.18.0.187; docs/subsystems/audio.md.
//
// 0x80 bytes, /O1, one vtable (0xdac670, 4 slots). Standalone shape: the constructor 0x236cee is called only by
// cTSAudioMusicManager::AddDirectory and the vtable is referenced only by it and the destructor, so every directory is ours.
#include "audio/cTSAudioMusicCommon.h"
#include "audio/cTSAudioSoundPlaylist.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cGZPropertySet.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <list>

class cIGZPersistDBSegment;
class cIGZPersistResourceKeyList;

// 0x233d0a (/O1): the title of a track, from the track name string set (0x53545223 / 0x7ff20eac) of the highest option that
// has one: the string whose text, as it is or in lower case, has the track's id. Copies its text in the game's language.
__declspec(noinline) bool __cdecl FindTrackTitle(cIGZString *out, uint64_t trackId);

class cTSAudioMusicDirectory : public cIGZUnknown {
public:
    static constexpr uint32_t kVTable = 0xdac670;

    struct Track {
        uint64_t id;    // the resource's instance words
        cRZString name; // its title
        bool enabled;
    };
    using TrackList = std::list<Track, GZServiceAllocator<Track>>;

    explicit cTSAudioMusicDirectory(const cRZString &type); // 0x236cee

    // Folded bodies (0x237da7: cIGZUnknown only; 0x148fb0; 0x2386b0).
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override;
    virtual ~cTSAudioMusicDirectory() noexcept(false); // 0x236f28; slot 3 the deleting 0x237053

    bool Init() { return Load(); } // 0x237d64
    bool Shutdown();               // 0x23877d: saves the settings and lets everything go; true

    void SetTrackEnabled(uint64_t id, bool enabled); // 0x237bf4: rebuilds the hit list; nothing without the track
    bool IsTrackEnabled(uint64_t id) const;          // 0x237cfa: true for a track that is not here
    bool GetTrackName(uint64_t id, cIGZString *out) const;    // 0x237cb9
    uint64_t FindTrackId(const cIGZString *name) const;       // 0x237d27: case-sensitive; 0 when none
    const music::NameList *GetTrackNames() const { return &mTrackNames; } // 0x237d60 (4 bytes)

    // ---- the steps ----
    __declspec(noinline) bool Load();         // 0x2383aa: the hit list, the settings, the tracks
    __declspec(noinline) bool LoadSettings(); // 0x238159: true without a file
    __declspec(noinline) bool SaveSettings(); // 0x2386c5
    __declspec(noinline) bool Unload();       // 0x237a12: true
    __declspec(noinline) void ClearTrackNames(); // 0x23757b
    __declspec(noinline) bool RebuildHitList(); // 0x238276
    __declspec(noinline) bool AddSegmentTracks(cIGZPersistDBSegment *segment);          // 0x23709e
    __declspec(noinline) bool AddTracks(const cIGZPersistResourceKeyList &keys);        // 0x237111: true
    __declspec(noinline) bool AddTrack(const cGZPersistResourceKey &key);               // 0x237138

    // Opens the files of a folder as a resource segment of `group` (every extension of the comma-separated `extensions` is
    // of `type`), registers it with the resource and HIT managers, and hands out its interface `iid`.
    // Neither uses the directory.
    __declspec(noinline) bool MountFolder(uint32_t group, uint32_t type, const cRZString &folder, const cRZString &extensions,
                                          bool hashNames, uint32_t iid, void **out); // 0x2376ae
    __declspec(noinline) void UnmountGroup(uint32_t group);                          // 0x237ade

    uint32_t mRefCount = 0;                      // +0x04
    cRZString mType;                             // +0x08 the category's name
    cRZAutoRefCount<cITSAudioSoundPlaylist> mHitList; // +0x28 the enabled tracks
    // +0x2c: Unload (0x237a3e) takes its files away too, but no method fills it (src/, tests/ and standalone/ searched by
    // name: only the tests do), so the game has the user's folder alone.
    cRZString mGameFolder;
    cRZString mUserFolder;                       // +0x4c
    music::NameList mTrackNames;                 // +0x6c in alphabetical order
    TrackList mTracks;                           // +0x74
    cRZAutoRefCount<cGZPropertySetUint32> mSettings; // +0x7c whether a track is enabled, by its id's low word
};
static_assert(sizeof(cTSAudioMusicDirectory::Track) == 0x30);
static_assert(sizeof(cTSAudioMusicDirectory) == 0x80, "what its deleting destructor frees");
static_assert(offsetof(cTSAudioMusicDirectory, mType) == 0x08);
static_assert(offsetof(cTSAudioMusicDirectory, mHitList) == 0x28);
static_assert(offsetof(cTSAudioMusicDirectory, mGameFolder) == 0x2c);
static_assert(offsetof(cTSAudioMusicDirectory, mUserFolder) == 0x4c);
static_assert(offsetof(cTSAudioMusicDirectory, mTrackNames) == 0x6c);
static_assert(offsetof(cTSAudioMusicDirectory, mTracks) == 0x74);
static_assert(offsetof(cTSAudioMusicDirectory, mSettings) == 0x7c);
