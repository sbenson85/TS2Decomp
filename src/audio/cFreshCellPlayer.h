#pragma once
// cFreshCellPlayer (RTTI name): plays one cell of a Freshness score: makes its sound, starts it, and lets it go when it has
// ended, been stopped or faded out. 0x50 bytes, vtable 0xe7fb80 (23 slots), /O1 (cFreshCellPlayer.size.cpp). RVAs
// 1.18.0.187. Lane 261223r. See audio/cIFresh.h for the engine.
//
// A cFreshPlayer makes one for each cell of its score. The factory 0xb0e0f9 is registered for class 0xbdd9d7a5, which
// nothing in the image asks for.
//
// The sound comes from the sound manager, or, when the player was given an external sound system, from that one.
#include "audio/cFreshCell.h"
#include "audio/cIFresh.h"
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"

#include <cstddef>
#include <cstdint>

class cFreshPlayer;
class cIGZSnd;

class cFreshCellPlayer : public fresh::cIFreshCellPlayer {
public:
    static constexpr uint32_t kVTable = 0xe7fb80; // the game's

    enum State : int32_t { kIdle = 0, kPlaying = 2, kFadingOut = 3 };

    cFreshCellPlayer();                              // 0xb0e28e: without a player (Create)
    explicit cFreshCellPlayer(cFreshPlayer *player); // 0xb0e23b
    ~cFreshCellPlayer(); // 0xb0e358 (not virtual: the player deletes its cell players by this type)
    cFreshCellPlayer(const cFreshCellPlayer &) = delete;
    cFreshCellPlayer &operator=(const cFreshCellPlayer &) = delete;

    static cIGZUnknown *__cdecl Create(); // 0xb0e0f9

    // ---- cIGZUnknown ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0xb0f013
    uint32_t AddRef() override { return ++mRefCount; }       // folded 0x148fb0
    uint32_t Release() override;                             // 0xb0f086

    // ---- cIFreshCellPlayer ----
    cFreshCell *GetCell() override { return mCell; }              // folded 0x149d00
    bool SetCell(cFreshCell *cell) override;                      // 0xb0f0c9
    bool Play() override;                                         // 0xb0f274: false when it plays already or has no sound
    void Update() override;                                       // 0xb0fa4d
    bool Stop() override;                                         // 0xb0f947
    bool ReleaseSound() override;                                 // 0xb0e625
    bool SetVolume(int32_t volume) override;                      // 0xb0f22b
    bool IsPlaying() override { return mState == kPlaying; }      // folded 0x61e327
    bool IsActive() override { return mState != kIdle; }          // folded 0x16e800
    bool IsBlocked() override { return mBlocked; }                // folded 0x3736d0
    void SetBlocked(bool blocked) override { mBlocked = blocked; } // folded 0x9784e9
    void PlaceByCell() override;                                  // 0xb0e3e1: puts the sound where the cell says
    bool SetRelative(bool relative) override;                     // 0xb0f144
    bool SetPosition(int32_t x, int32_t y, int32_t z) override;   // 0xb0f0aa
    bool SetDistances(uint32_t minimum, uint32_t maximum) override; // 0xb0f162
    void SetExternalSoundSystem(fresh::cIExternalSoundSystem *system, void *owner) override; // 0xb0f0e7
    bool IsRelative() override { return mRelative; }              // folded 0x5b3960
    int32_t GetPositionX() override { return mX; }                // folded 0x1457d0
    int32_t GetPositionY() override { return mY; }                // folded 0x147800
    int32_t GetPositionZ() override { return mZ; }                // folded 0x1694c0

    uint32_t mRefCount = 0;         // +0x04
    cFreshPlayer *mPlayer;          // +0x08: not counted
    cIGZSnd *mSound = nullptr;      // +0x0c: a counted reference
    int32_t mState = kIdle;         // +0x10
    cFreshCell *mCell = nullptr;    // +0x14: the score's, not counted
    int32_t mLoopBeatsLeft = 0;     // +0x18: until the loop ends (DEVIATION(init): 0xb0e23b leaves it, +0x20 and +0x28)
    bool mUnidentified1c = false;   // +0x1c: cleared by 0xb0e23b and written by 0xb0e28e; no method reads it
    bool mStopRequested = false;    // +0x1d: a looping cell goes with the next beat
    int32_t mRandomVolume = 0;      // +0x20: 0x400 less the part the cell's random volume takes off
    int32_t mVolume = 0x400;        // +0x24
    int32_t mSoundVolume = 0;       // +0x28: all the volumes together
    bool mHasPosition = false;      // +0x2c
    bool mRelative = true;          // +0x2d: the position is relative to the listener
    int32_t mX = 0;                 // +0x30
    int32_t mY = 0;                 // +0x34
    int32_t mZ = 100;               // +0x38
    uint32_t mMinDistance = 1000;   // +0x3c
    uint32_t mMaxDistance = 100;    // +0x40
    cRZAutoRefCount<fresh::cIExternalSoundSystem> mExternalSystem; // +0x44
    void *mExternalOwner = nullptr; // +0x48: what the external system knows the player by
    bool mBlocked = false;          // +0x4c: never plays

private:
    bool HasSoundId(const cIGZString &name) const;  // 0xb0e587: eight hexadecimal digits in a row
    uint32_t DrawRandom();                          // 0xb0e61a: from the player's generator
    void ComputeSoundVolume();                      // 0xb0fb0d
    bool PlayExternal(cFreshCell *cell);            // 0xb0f63c
    bool StopExternal(cFreshCell *cell);            // 0xb0f9f9

    bool MakeSound();
    void DrawVolume();
    bool DrawSemitones(int32_t &semitones);
    bool IsExternalSoundOver();
    void LetExternalSoundGo();
    void FadeSound(int32_t from, int32_t to, int32_t ms);
};
static_assert(sizeof(cFreshCellPlayer) == 0x50, "cFreshCellPlayer size");
static_assert(offsetof(cFreshCellPlayer, mSound) == 0xc && offsetof(cFreshCellPlayer, mCell) == 0x14
                  && offsetof(cFreshCellPlayer, mStopRequested) == 0x1d && offsetof(cFreshCellPlayer, mRandomVolume) == 0x20
                  && offsetof(cFreshCellPlayer, mHasPosition) == 0x2c && offsetof(cFreshCellPlayer, mX) == 0x30
                  && offsetof(cFreshCellPlayer, mMinDistance) == 0x3c && offsetof(cFreshCellPlayer, mExternalSystem) == 0x44
                  && offsetof(cFreshCellPlayer, mBlocked) == 0x4c,
              "cFreshCellPlayer layout");

// The engine's debug settings: nothing in the image writes them (all 0).
TS2_OWNED_STATIC(bool, 10fab78);    // the side PlaceByCell picks is the one below
TS2_OWNED_STATIC(bool, 10fab79);    // every cell gets a random position
TS2_OWNED_STATIC(int32_t, 10fab7c); // that side: 0 +z, 1 -z, 2 -x, 3 +x
// How many cells were started so far; nothing reads it.
TS2_OWNED_STATIC(int32_t, 10fab80);
