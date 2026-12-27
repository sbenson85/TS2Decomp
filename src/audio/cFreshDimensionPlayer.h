#pragma once
// cFreshDimensionPlayer (RTTI name): mixes the cells of several Freshness players. 0x180 bytes, /O1
// (cFreshDimensionPlayer.size.cpp). RVAs 1.18.0.187. Lane 261223r. See audio/cIFresh.h for the engine.
//
// It loads a cFreshPlayer for each score and passes the sliders on to them, but never plays them: it takes the cells in the
// windows of the players that are switched on, and every few seconds starts one of them, drawn by the cells' chances, while
// fewer than four play.
//
// Faces (RTTI order): cIFreshDimensionPlayer (vtable 0xe7fdf8, 9 slots), +4 cIFreshPlayer (0xe7fe20, 37), +8
// cIGZSndUpdateTarget (0xe7feb8, 4).
//
// Standalone shape (docs/standalone-shape.md): the factory 0xb0e10f (cFreshnessCOMDirector registers it for class
// 0xbdda72dd) is hooked to Create; the constructor is reached only from it, so every player carries our tables and the slots
// need no adapters. Nothing in the image asks for the class (0xb0e082 is the id's only use).
#include "audio/AudioInterfaces.h" // cIGZSndUpdateTarget
#include "audio/cFreshPlacementGrid.h"
#include "audio/cIFresh.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZStopwatch.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <map>

class cIGZSndSys;

class cFreshDimensionPlayer : public fresh::cIFreshDimensionPlayer, public fresh::cIFreshPlayer, public cIGZSndUpdateTarget {
public:
    static constexpr uint32_t kVTable = 0xe7fdf8;       // the game's
    static constexpr uint32_t kPlayerVTable = 0xe7fe20;
    static constexpr uint32_t kUpdateVTable = 0xe7feb8;

    cFreshDimensionPlayer(); // 0xb11e9a
    cFreshDimensionPlayer(const cFreshDimensionPlayer &) = delete;
    cFreshDimensionPlayer &operator=(const cFreshDimensionPlayer &) = delete;

    static cIGZUnknown *__cdecl Create(); // 0xb0e10f: the +4 face of a new player, whose QueryInterface the director asks

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0xb1245e
    uint32_t AddRef() override { return ++mRefCount; }       // folded 0x146a40
    uint32_t Release() override;                             // 0xb124bf

    // ---- cIFreshDimensionPlayer ----
    fresh::cIFreshPlayer *AsPlayer() override { return this; }  // folded 0x1c04e0
    bool SetPlayerEnabled(uint32_t id, bool enabled) override;   // 0xb12649: switched off, all its cells stop

    // ---- the class's own slots ----
    virtual ~cFreshDimensionPlayer();                            // 5: 0xb12091; deleting 0xb1211f
    // Slots 6 to 8 store and return two members nothing else reads. Only the tests call them (src/, tests/ and standalone/
    // searched by slot name; the game's one user of the class is the factory).
    virtual bool SetUnidentified134(int32_t value);              // 6: 0xb127f4
    virtual int32_t GetUnidentified134() { return mUnidentified134; } // 7: 0xb122e3
    virtual void SetUnidentified15c(bool value);                 // 8: 0xb1261f

    // ---- cIFreshPlayer (+4) ----
    bool LoadResource(const cGZPersistResourceKey &) override { return false; } // folded 0x18a7a0
    bool Prepare() override;                                             // 0xb122ea: finds the sound system
    bool LoadFile(const cIGZString &path, uint32_t id) override;          // 0xb12303: a new player, switched off
    fresh::cIFreshScore *GetScore(uint32_t id) override;                  // 0xb122ad: null for an unknown id
    bool Unload() override { return true; }                              // folded 0x144910
    bool Play() override;                                                // 0xb12405
    bool IsPlaying() override { return mPlaying; }                       // folded 0x1cc650
    bool Stop() override;                                                // 0xb1284b: the cells that play go on
    bool SetVolume(int32_t volume) override;                             // 0xb12730
    bool FadeVolume(int32_t duration, int32_t volume, bool stopAfter) override; // 0xb1228d: only noted
    bool SetRowSlider(int32_t permille) override;                        // 0xb127af
    bool SetColumnSlider(int32_t permille) override;                     // 0xb1276a
    bool SetUnidentifiedThirdSlider(int32_t value) override;             // 0xb12806
    bool SetIntensity(int32_t percent) override;                         // 0xb1262f
    bool SetTempo(int32_t) override { return false; }                    // folded 0x18a7a0
    int32_t GetRow() override { return mRowSlider; }                     // folded 0x6f6dd0
    int32_t GetColumn() override { return mColumnSlider; }               // folded 0x5ccb00
    int32_t GetUnidentifiedThirdSlider() override { return mUnidentified13c; } // folded 0x1dff80
    bool SetHold(bool hold) override;                                    // 0xb125c2
    int32_t GetFirstRow() override { return 0; }                         // folded 0x6c6b0, as the next three
    int32_t GetLastRow() override { return 0; }
    int32_t GetFirstColumn() override { return 0; }
    int32_t GetLastColumn() override { return 0; }
    fresh::cIFreshCellPlayer *GetCellPlayer(int32_t, int32_t, uint32_t) override { return nullptr; } // folded 0x18a5c0
    bool SetSeed(uint32_t seed) override;                                // 0xb124e6
    bool SetRelative(bool relative) override;                            // 0xb1259b
    bool SetDistances(uint32_t minimum, uint32_t maximum) override;      // 0xb125d4
    bool SetGridLastColumn(uint32_t column) override;                    // 0xb125ef
    bool SetGridLastRow(uint32_t row) override;                          // 0xb12607
    bool SetGridPointEnabled(uint32_t column, uint32_t row, bool enabled) override; // 0xb12571
    bool SetGridPointPosition(uint32_t column, uint32_t row, int32_t x, int32_t y, int32_t z) override; // 0xb12533
    void SetResourceKey(const cGZPersistResourceKey &key) override;      // 0xb125aa
    cGZPersistResourceKey *GetResourceKey() override;                    // 0xb122a6
    void SetExternalSoundSystem(fresh::cIExternalSoundSystem *, void *) override {} // folded 0x1b9a50

    // ---- cIGZSndUpdateTarget (+8) ----
    void Update(uint32_t now) override; // 0xb12878

    // The constructor zeroes the mUnidentified members; they are written only where noted, and read only by the getter slots
    // (searched by name in src/, tests/ and standalone/; the tests dump them). Every body of the class is written.
    bool mUnidentified0c = false;  // +0x0c
    int32_t mRefCount = 0;         // +0x10
    cRZAutoRefCount<cIGZSndSys> mSystem; // +0x14
    std::map<uint32_t, cRZAutoRefCount<fresh::cIFreshPlayer>> mPlayers; // +0x18: by the id each was loaded with
    // DEVIATION(ub-fix): 0xb123a2 counts the scores, which nobody else does: a player deletes its score, so the last
    // release (when the dimension player goes, 0xb120da, or an id is loaded again) deletes the score a second time.
    std::map<uint32_t, fresh::cIFreshScore *> mScores; // +0x20: the players'
    std::map<uint32_t, bool> mEnabled;                 // +0x28
    // The cells to draw from, by a running number; both are the players'.
    std::map<uint32_t, fresh::cIFreshCellPlayer *> mCellPlayers; // +0x30
    std::map<uint32_t, fresh::cIFreshCell *> mCells;   // +0x38: not cleared with the other; nothing reads it
    std::list<fresh::cIFreshCellPlayer *> mStarted;   // +0x40: the cells started here that may still play
    fresh::PlacementGrid mGrid{100};                  // +0x48
    fresh::CellRange mRange;                          // +0xc8
    cRZStopwatch mStopwatch;                          // +0xd8: since the last start of a cell
    uint32_t mStartTime = 0;     // +0xf0 (DEVIATION(init): 0xb11e9a leaves it and the next; Play sets them)
    uint32_t mLastCellTime = 0;  // +0xf4
    uint32_t mCellCount = 0;      // +0xf8
    uint32_t mTotalChance = 0;   // +0xfc: of all the cells
    int32_t mEnabledPlayers = 0; // +0x100
    uint32_t mPadding104;        // +0x104: the generator is 8-aligned
    fresh::FreshRandom mRandom;  // +0x108
    int32_t mUnidentified120 = 0;  // +0x120
    bool mPlaying = false;         // +0x124
    bool mHold = false;            // +0x125: SetHold; nothing reads it
    int32_t mVolume = 0;           // +0x128: no cells start at 0
    int32_t mColumnSlider = 0;     // +0x12c
    int32_t mRowSlider = 0;        // +0x130
    int32_t mUnidentified134 = 0;  // +0x134: slots 6 and 7
    int32_t mUnidentified138 = 0;  // +0x138
    int32_t mUnidentified13c = 0;  // +0x13c: the third slider
    int32_t mUnidentified140[5] = {}; // +0x140
    int32_t mIntensity = 0;        // +0x154: SetIntensity; nothing reads it
    int32_t mUnidentified158 = 0;  // +0x158
    bool mUnidentified15c = false; // +0x15c: slot 8
    bool mFadeWanted = false;      // +0x15d: FadeVolume; nothing reads it or +0x16c
    int32_t mUnidentified160[3] = {}; // +0x160
    bool mStopAfterFade = false;   // +0x16c
    cGZPersistResourceKey mResourceKey = {}; // +0x170

private:
    void CollectCells();                            // 0xb129ca (0xb12b42 calls it and answers true)
    void PlaceCell(fresh::cIFreshCellPlayer *cell); // 0xb12144
    void StartCell();
    void ForgetEndedCell();
};
static_assert(sizeof(cFreshDimensionPlayer) == 0x180, "cFreshDimensionPlayer size");
static_assert(offsetof(cFreshDimensionPlayer, mSystem) == 0x14 && offsetof(cFreshDimensionPlayer, mStarted) == 0x40
                  && offsetof(cFreshDimensionPlayer, mGrid) == 0x48 && offsetof(cFreshDimensionPlayer, mRange) == 0xc8
                  && offsetof(cFreshDimensionPlayer, mStopwatch) == 0xd8 && offsetof(cFreshDimensionPlayer, mCellCount) == 0xf8
                  && offsetof(cFreshDimensionPlayer, mRandom) == 0x108 && offsetof(cFreshDimensionPlayer, mPlaying) == 0x124
                  && offsetof(cFreshDimensionPlayer, mVolume) == 0x128 && offsetof(cFreshDimensionPlayer, mIntensity) == 0x154
                  && offsetof(cFreshDimensionPlayer, mStopAfterFade) == 0x16c
                  && offsetof(cFreshDimensionPlayer, mResourceKey) == 0x170,
              "cFreshDimensionPlayer layout");
