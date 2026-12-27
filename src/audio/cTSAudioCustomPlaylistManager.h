#pragma once
// cTSAudioCustomPlaylistManager (lane 261224b): the player's own radio stations, by name. The music manager builds one when
// it starts; it reads them from "customstation.xml" in the user's music folder, and the custom playlist dialog of the
// options panel edits and saves them. RVAs are 1.18.0.187; docs/subsystems/audio.md.
//
// 0x18 bytes, /O1, one vtable (0xdaccc8, 10 slots). Standalone shape: the constructor 0x23a84c is called only by
// cTSAudioMusicManager::Init and the vtable is referenced only by it and the destructor 0x23a88a, so every manager is ours.
#include "audio/cTSAudioSoundPlaylist.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// A custom station: its name and what it plays.
struct CustomPlaylist {
    cRZAutoRefCount<cITSAudioSoundPlaylist> playlist;
    cRZAutoRefCount<cIGZString> name;
};
static_assert(sizeof(CustomPlaylist) == 8);

class cITSAudioCustomPlaylistManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xb4050bc9;
    using PlaylistVector = std::vector<CustomPlaylist *>;
    using SoundIdVector = std::vector<uint64_t>;

    // Playlists are handed out uncounted; names compare case-sensitively.
    virtual cITSAudioSoundPlaylist *FindPlaylist(const cIGZString *name) = 0;                         // 3: null when none
    virtual uint32_t GetCount() = 0;                                                                  // 4
    virtual const PlaylistVector *GetPlaylists() = 0;                                                 // 5
    virtual bool AddSounds(cIGZString *name, const SoundIdVector *ids, bool clearFirst) = 0;          // 6
    virtual cITSAudioSoundPlaylist *FindOrCreatePlaylist(cIGZString *name, bool clearFirst) = 0;      // 7: holds the name
    virtual bool RemovePlaylist(const cIGZString *name) = 0;                                          // 8
    virtual bool Save() = 0;                                                                          // 9
};

class cTSAudioCustomPlaylistManager : public cITSAudioCustomPlaylistManager {
public:
    static constexpr uint32_t kVTable = 0xdaccc8;

    cTSAudioCustomPlaylistManager(); // 0x23a84c: reads the file

    bool QueryInterface(uint32_t riid, void **out) override; // 0x23adc1
    uint32_t AddRef() override { return ++mRefCount; }       // folded 0x146a40
    uint32_t Release() override;                             // 0x23b028

    cITSAudioSoundPlaylist *FindPlaylist(const cIGZString *name) override;                    // 0x23aa82
    uint32_t GetCount() override { return mPlaylists.size(); }                                // folded 0x16db20
    const PlaylistVector *GetPlaylists() override { return &mPlaylists; }                     // folded 0x18ea60
    bool AddSounds(cIGZString *name, const SoundIdVector *ids, bool clearFirst) override;     // 0x23a9c1
    cITSAudioSoundPlaylist *FindOrCreatePlaylist(cIGZString *name, bool clearFirst) override; // 0x23a8f0
    bool RemovePlaylist(const cIGZString *name) override;                                     // 0x23aa34
    bool Save() override { return SaveStations(); }                                           // 0x23b06d

    __declspec(noinline) void LoadStations(); // 0x23ae14
    __declspec(noinline) bool SaveStations(); // 0x23b072: false when the file cannot be written

    PlaylistVector mPlaylists;    // +0x04
    // DEVIATION(init): <0x23a84c> the original writes neither word: its count starts as what the memory held.
    uint32_t mRefCount = 0;       // 0x10
    char *mLoadBuffer = nullptr;  // +0x14 the original's LoadStations fills it with a buffer it never uses
};
static_assert(sizeof(cTSAudioCustomPlaylistManager) == 0x18, "what its deleting destructor frees");
static_assert(offsetof(cTSAudioCustomPlaylistManager, mRefCount) == 0x10);
static_assert(offsetof(cTSAudioCustomPlaylistManager, mLoadBuffer) == 0x14);
