#pragma once
// cTSAudioSoundPlaylist (lane 261224b): an ordered list of sound ids that hands them out one after the other, shuffled or
// looped as its flags say (a "hit list"). The audio system builds them for the music directories (class 0x7b1acfcd, through
// the COM registry) and the custom playlists (cTSAudioCustomPlaylistManager). RVAs are 1.18.0.187;
// docs/subsystems/audio.md.
//
// 0x48 bytes, /O1, two faces: +0 cRZUnknown (vtable 0xdabc94, 6 slots) and +8 cITSAudioSoundPlaylist (0xdabcb0, 15 slots).
//
// Standalone shape: the constructor 0x23413f and the destructor 0x2341a8 are also called by the game's derived class
// cTSAudioResourceSoundPlaylist (0x242edd / 0x242f26, vtables 0xdadc94 / 0xdadcb0), whose table holds most of these slot
// bodies: those RVAs are hooked through the adapters below. Two of them, Init and Shutdown, are in the unrelated
// cTSAudioSoundMultiPlaylist's table (0xdabd58) as well and stay unhooked: the original's run for the objects of the game's
// own tables.
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZRandom.h"
#include "rz/cRZRefCount.h"

#include <cstddef>
#include <cstdint>
#include <list>

// Picks the sound to play next.
class cITSAudioSoundPlaylist : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcea5d76e;
    using SoundIdList = std::list<uint64_t>;

    enum Flag : uint32_t {
        kLoop = 1,           // start again after the last sound
        kShuffle = 2,        // in a random order, drawn once by Init
        kShuffleOnReset = 4, // drawn again by every Reset
    };

    virtual bool Init() = 0;                             // 3
    virtual bool Shutdown() = 0;                         // 4
    virtual void SetFlags(uint32_t flags) = 0;           // 5: adds them
    virtual void ClearFlags(uint32_t flags) = 0;         // 6
    virtual bool Add(uint64_t id) = 0;                   // 7: at the end
    virtual bool Remove(uint64_t id) = 0;                // 8: the first one equal to it
    virtual bool Clear() = 0;                            // 9
    virtual uint32_t GetCount() = 0;                     // 10
    virtual void Shuffle() = 0;                          // 11: a new random order, from its start
    virtual uint64_t PickSoundId() = 0;                  // 12: the next id; 0 when there is none
    virtual const SoundIdList *GetSoundIds() = 0;        // 13
    virtual void Reset() = 0;                            // 14: back to the start
};

// Plays the lists of several playlists as one (class 0xeea5d78c: a radio station made of music categories).
class cITSAudioSoundMultiPlaylist : public cITSAudioSoundPlaylist {
public:
    static constexpr uint32_t kIid = 0x0ea5d78f;
    static constexpr uint32_t kClassId = 0xeea5d78c;
    virtual void AddPlaylist(cITSAudioSoundPlaylist *playlist) = 0;    // 15 (0x23450d)
    virtual bool RemovePlaylist(cITSAudioSoundPlaylist *playlist) = 0; // 16 (0x2346e8)
};

#pragma pack(push, 4) // the 64-bit member leaves the flags where they are, right behind the +8 face
class cTSAudioSoundPlaylist : public cRZUnknown, public cITSAudioSoundPlaylist {
public:
    static constexpr uint32_t kVTable = 0xdabc94;         // +0
    static constexpr uint32_t kPlaylistVTable = 0xdabcb0; // +8

    static cITSAudioSoundPlaylist *__cdecl Create(); // 0x23421a: the factory of class 0x7b1acfcd

    cTSAudioSoundPlaylist();           // 0x23413f
    ~cTSAudioSoundPlaylist() override; // 0x2341a8; deleting 0x2341c8

    bool QueryInterface(uint32_t riid, void **out) override; // 0x2342c6; +8 thunk 0x2342f1
    uint32_t AddRef() override;                              // folded cRZUnknown's
    uint32_t Release() override;

    bool Init() override;                                            // 0x2342a0
    bool Shutdown() override;                                        // 0x23443a
    void SetFlags(uint32_t flags) override;                          // 0x234430
    void ClearFlags(uint32_t flags) override;                        // 0x23420e
    bool Add(uint64_t id) override;                                  // 0x2341e7
    bool Remove(uint64_t id) override;                               // 0x2343b8
    bool Clear() override;                                           // 0x2343ff
    uint32_t GetCount() override { return mSoundIds.size(); }        // folded 0x147d00
    void Shuffle() override;                                         // 0x2342f9
    uint64_t PickSoundId() override;                                 // 0x23425d
    const SoundIdList *GetSoundIds() override { return &mSoundIds; } // folded 0x158f90
    void Reset() override;                                           // 0x234418

    uint32_t mFlags = kLoop | kShuffle | kShuffleOnReset; // +0x0c
    bool mInitialized = false;                            // +0x10
    uint32_t mPadding14;                                  // +0x14: the next is 8-aligned, as the generator
    uint64_t mLastPicked = 0;                             // +0x18
    SoundIdList mSoundIds;                                // +0x20
    SoundIdList::iterator mCurrent;                       // +0x28 the next one to pick
    uint32_t mPadding2C;                                  // +0x2c
    cRZRandom mRandom;                                    // +0x30
    uint32_t mUnused3C[3];                                // +0x3c: the rest of the game's generator (cFreshPlacementGrid.h)
};
#pragma pack(pop)
static_assert(sizeof(cTSAudioSoundPlaylist) == 0x48, "what its deleting destructor frees");
static_assert(offsetof(cTSAudioSoundPlaylist, mFlags) == 0x0c);
static_assert(offsetof(cTSAudioSoundPlaylist, mLastPicked) == 0x18);
static_assert(offsetof(cTSAudioSoundPlaylist, mSoundIds) == 0x20);
static_assert(offsetof(cTSAudioSoundPlaylist, mCurrent) == 0x28);
static_assert(offsetof(cTSAudioSoundPlaylist, mRandom) == 0x30);

// The hooks' entry points. The slot bodies take the +8 face, a cTSAudioSoundPlaylist's or the game's derived class's.
struct cTSAudioSoundPlaylistAdapters {
    using Face = cITSAudioSoundPlaylist;
    static cTSAudioSoundPlaylist *__fastcall Construct(void *memory);
    static void __fastcall Destruct(cTSAudioSoundPlaylist *self);
    static bool __fastcall QueryInterface(cTSAudioSoundPlaylist *self, void *, uint32_t riid, void **out);
    static void __fastcall SetFlags(Face *face, void *, uint32_t flags);
    static void __fastcall ClearFlags(Face *face, void *, uint32_t flags);
    static bool __fastcall Add(Face *face, void *, uint64_t id);
    static bool __fastcall Remove(Face *face, void *, uint64_t id);
    static bool __fastcall Clear(Face *face);
    static void __fastcall Shuffle(Face *face);
    static uint64_t __fastcall PickSoundId(Face *face);
    static void __fastcall Reset(Face *face);
};
