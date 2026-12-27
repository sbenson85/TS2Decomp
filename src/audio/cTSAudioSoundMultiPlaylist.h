#pragma once
// cTSAudioSoundMultiPlaylist (COM class 0xeea5d78c): plays the lists of several playlists one after the other as if they were
// one, a radio station made of music categories (cTSAudioMusicManager::SetupStations) or of one of the player's own playlists.
// The interface is in cTSAudioSoundPlaylist.h. 0x30 bytes, /O1. RVAs are 1.18.0.187; docs/subsystems/audio.md.
//
// Faces (RTTI order): +0 cRZUnknown (vtable 0xdabd3c, 6 slots), +8 cITSAudioSoundMultiPlaylist (0xdabd58, 17 slots). The
// linker folded Init and Shutdown with cTSAudioSoundPlaylist's: the flags and the state are at the same places.
#include "audio/cTSAudioSoundPlaylist.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"

#include <cstddef>
#include <cstdint>
#include <list>

class cTSAudioSoundMultiPlaylist : public cRZUnknown, public cITSAudioSoundMultiPlaylist {
public:
    cTSAudioSoundMultiPlaylist();           // 0x234473
    ~cTSAudioSoundMultiPlaylist() override; // 0x2344ce; deleting 0x2344ee
    static cITSAudioSoundMultiPlaylist *__cdecl Create(); // 0x2345c2

    bool QueryInterface(uint32_t riid, void **out) override; // 0x234656
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    bool Init() override;                                     // folded 0x2342a0
    bool Shutdown() override;                                 // folded 0x23443a
    void SetFlags(uint32_t flags) override;                   // 0x23474d: its own and every playlist's
    void ClearFlags(uint32_t flags) override;                 // 0x234577
    bool Add(uint64_t id) override;                           // 0x23455d: to the playlist that plays
    bool Remove(uint64_t id) override;                        // 0x2346ba: from the first playlist that has it
    bool Clear() override;                                    // 0x23471c: forgets the playlists
    uint32_t GetCount() override;                             // 0x2345a0: the sounds of all playlists
    void Shuffle() override;                                  // 0x234696
    uint64_t PickSoundId() override;                          // 0x234605
    const SoundIdList *GetSoundIds() override { return nullptr; } // folded 0x6c6b0: it has no list of its own
    void Reset() override;                                    // 0x234727
    void AddPlaylist(cITSAudioSoundPlaylist *playlist) override;    // 0x23450d
    bool RemovePlaylist(cITSAudioSoundPlaylist *playlist) override; // 0x2346e8

    using PlaylistList = std::list<cRZAutoRefCount<cITSAudioSoundPlaylist>>;

    uint32_t mFlags = kLoop | kShuffle | kShuffleOnReset; // +0x0c
    bool mInitialized = false;                            // +0x10
    uint64_t mLastPicked = 0;                             // +0x18 stored, never read
    PlaylistList mPlaylists;                              // +0x20
    // +0x28 the one that plays. DEVIATION(init): 0x2344c0 starts it as null; Init sets it either way.
    PlaylistList::iterator mCurrent = mPlaylists.end();

private:
    cITSAudioSoundPlaylist *CurrentPlaylist();
};
static_assert(sizeof(cTSAudioSoundMultiPlaylist) == 0x30, "new 0x30 in Create");
static_assert(offsetof(cTSAudioSoundMultiPlaylist, mFlags) == 0x0c);
static_assert(offsetof(cTSAudioSoundMultiPlaylist, mInitialized) == 0x10);
static_assert(offsetof(cTSAudioSoundMultiPlaylist, mLastPicked) == 0x18);
static_assert(offsetof(cTSAudioSoundMultiPlaylist, mPlaylists) == 0x20);
static_assert(offsetof(cTSAudioSoundMultiPlaylist, mCurrent) == 0x28);
