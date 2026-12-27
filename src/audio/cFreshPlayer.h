#pragma once
// cFreshPlayer (RTTI name): plays a Freshness score. 0x4158 bytes, /O1 (cFreshPlayer.size.cpp). RVAs 1.18.0.187. Lane
// 261223r. See audio/cIFresh.h for the engine.
//
// Two sliders put a window on the score's grid; only cells inside it are started. The sound system updates a playing player
// every 250 ms; each update catches up with the beats of the player's clock. Twice in a bar of eight beats (on the last beat
// and five before it) the player may stop a cell that is outside the window and start one that is inside, picked at random
// by the cells' chances; every beat counts the looping cells' beats.
//
// Faces (RTTI order): cIFreshPlayer (vtable 0xe7fcd8, 65 slots), +4 cIGZSndUpdateTarget (0xe7fde0, 4).
//
// Standalone shape (docs/standalone-shape.md): the factory 0xb0e133 (cFreshnessCOMDirector registers it for class
// 0x3c1cf59e) is hooked to Create; the constructor is reached only from it, so every player carries our tables and the slots
// need no adapters.
#include "audio/AudioInterfaces.h" // cIGZSndUpdateTarget
#include "audio/cFreshCellPlayer.h"
#include "audio/cFreshPlacementGrid.h"
#include "audio/cFreshScore.h"
#include "audio/cIFresh.h"
#include "game/owned.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

class cRZCallbackTimer;
class cRZStopwatch;

class cFreshPlayer : public fresh::cIFreshPlayer, public cIGZSndUpdateTarget {
public:
    static constexpr uint32_t kVTable = 0xe7fcd8;       // the game's
    static constexpr uint32_t kUpdateVTable = 0xe7fde0;
    static constexpr int32_t kFullVolume = 0x400;

    cFreshPlayer(); // 0xb0fb52
    cFreshPlayer(const cFreshPlayer &) = delete;
    cFreshPlayer &operator=(const cFreshPlayer &) = delete;

    static cIGZUnknown *__cdecl Create(); // 0xb0e133: the +4 face of a new player, whose QueryInterface the director asks

    // ---- cIGZUnknown (both faces) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0xb10f4a: only cIFreshPlayer, not even cIGZUnknown
    uint32_t AddRef() override { return ++mRefCount; }       // folded 0x15e520
    uint32_t Release() override;                             // 0xb10f72

    // ---- cIFreshPlayer ----
    bool LoadResource(const cGZPersistResourceKey &key) override;        // 0xb1070f
    bool Prepare() override;                                             // 0xb1096e: a cell player for every cell
    bool LoadFile(const cIGZString &path, uint32_t id) override;          // 0xb10aab
    cFreshScore *GetScore(uint32_t id) override;                          // 0xb106f0
    bool Unload() override;                                              // 0xb113b0
    bool Play() override;                                                // 0xb10c27
    bool IsPlaying() override { return mPlaying; }                       // folded 0x46a260
    bool Stop() override;                                                // 0xb1145d
    bool SetVolume(int32_t volume) override;                             // 0xb111d5
    bool FadeVolume(int32_t duration, int32_t volume, bool stopAfter) override; // 0xb0ff72
    bool SetRowSlider(int32_t permille) override;                        // 0xb112f8
    bool SetColumnSlider(int32_t permille) override;                     // 0xb1127f
    bool SetUnidentifiedThirdSlider(int32_t value) override;             // 0xb11372
    bool SetIntensity(int32_t percent) override;                         // 0xb11131
    bool SetTempo(int32_t beatsPerMinute) override;                      // 0xb1116e
    int32_t GetRow() override { return mRow; }                           // folded 0x147770
    int32_t GetColumn() override { return mColumn; }                     // folded 0x15f390
    int32_t GetUnidentifiedThirdSlider() override { return mUnidentified34; } // folded 0x147800
    bool SetHold(bool hold) override;                                    // 0xb110bb
    // The window's edges.
    int32_t GetFirstRow() override;                                      // 0xb10626
    int32_t GetLastRow() override;                                       // 0xb1064f
    int32_t GetFirstColumn() override;                                   // 0xb10619
    int32_t GetLastColumn() override;                                    // 0xb1063a
    cFreshCellPlayer *GetCellPlayer(int32_t row, int32_t column, uint32_t id) override; // 0xb1006d
    bool SetSeed(uint32_t seed) override;                                // 0xb10f94: starts over with this seed
    bool SetRelative(bool relative) override;                            // 0xb11091
    bool SetDistances(uint32_t minimum, uint32_t maximum) override;      // 0xb110d0
    bool SetGridLastColumn(uint32_t column) override;                    // 0xb110eb
    bool SetGridLastRow(uint32_t row) override;                          // 0xb11106
    bool SetGridPointEnabled(uint32_t column, uint32_t row, bool enabled) override; // 0xb11042
    bool SetGridPointPosition(uint32_t column, uint32_t row, int32_t x, int32_t y, int32_t z) override; // 0xb10fec
    void SetResourceKey(const cGZPersistResourceKey &key) override;      // 0xb110a3
    cGZPersistResourceKey *GetResourceKey() override;                    // 0xb10633
    void SetExternalSoundSystem(fresh::cIExternalSoundSystem *system, void *owner) override; // 0xb1106f

    // ---- the class's own slots ----
    virtual ~cFreshPlayer();                                             // 37: 0xb0fd2a; deleting 0xb0fd7c
    virtual bool LoadPath(const cRZString &path);                        // 38: 0xb1089e
    virtual bool LoadFromDirectory(const cRZString &directory, const cRZString &fileName); // 39: 0xb107fe
    virtual bool UseScore(cFreshScore *score, const cRZString &directory); // 40: 0xb10922: takes the score over
    virtual bool PlayAtVolume(int32_t volume);                           // 41: 0xb10c0d
    virtual void EndFade();                                              // 42: 0xb1148e: the volume stays where it is
    virtual bool ApplyVolume(int32_t volume);                            // 43: 0xb1120f
    // Slots 44 (folded: true) and 45 (+0x30), and 49, 51 and 62 have no caller but the tests (src/, tests/ and standalone/
    // searched by slot name).
    virtual bool UnidentifiedSlot44(uint32_t) { return true; }           // 44: folded 0x148260
    virtual int32_t GetUnidentified30() { return mUnidentified30; }      // 45: folded 0x1457d0
    virtual bool GetDirectory(cRZString &out);                           // 46: 0xb105fe
    virtual bool SetRadii(int32_t rowRadius, int32_t columnRadius);      // 47: 0xb11149
    virtual bool GetRadii(int32_t *rowRadius, int32_t *columnRadius);    // 48: 0xb106f6
    virtual void SetUnidentified4098(int32_t value);                     // 49: 0xb1115e
    virtual void SetSuspended(bool suspended);                           // 50: 0xb11121: the updates do nothing
    virtual void SetUnidentified6c(int32_t a, int32_t b);                // 51: 0xb11a26
    virtual bool IsInWindow(int32_t row, int32_t column);                // 52: 0xb0ff3e
    virtual bool StopNow();                                              // 53: 0xb114e5
    // A cell inside the window to start (54), or one to stop (55); false when there is none.
    virtual bool ChooseCellToStart(int32_t *row, int32_t *column, int32_t group); // 54: 0xb10081
    virtual bool ChooseCellToStop(int32_t *row, int32_t *column);        // 55: 0xb102e1
    virtual void StopCell(int32_t row, int32_t column);                  // 56: 0xb115b9
    virtual bool ToggleCell(int32_t row, int32_t column);                // 57: 0xb115fb
    // How much ChooseCellToStart wants a cell: 0 not at all; 1 its chance came up; 2 it is of the group that is wanted; 100
    // it always plays, 101 of the group.
    virtual int32_t RateCell(int32_t row, int32_t column, int32_t group); // 58: 0xb10d06
    virtual int32_t CountActiveCells();                                  // 59: 0xb10ae7
    virtual int32_t CountStoppingCells();                                // 60: 0xb10b55
    virtual int32_t CountPlayingCells();                                 // 61: 0xb10b9f
    virtual bool UnidentifiedSlot62();                                   // 62: 0xb11387
    virtual int32_t GetTargetVoices();                                   // 63: 0xb10678
    virtual int32_t GetMaxVoices();                                      // 64: 0xb10664

    // ---- cIGZSndUpdateTarget (+4) ----
    void Update(uint32_t now) override; // 0xb11657

    // The mUnidentified members are set by 0xb0fb52 and written where noted, and read only by the getter slots (searched by
    // name in src/, tests/ and standalone/; the tests dump them).
    bool mLoaded = false;             // +0x08
    uint32_t mRefCount = 0;           // +0x0c
    fresh::FreshRandom *mRandom = nullptr; // +0x10: owned
    int32_t mVolume = kFullVolume;    // +0x14
    cRZStopwatch *mStopwatch = nullptr; // +0x18: owned; the clock while playing
    cFreshScore *mScore = nullptr;    // +0x1c: owned
    bool mPlaying = false;            // +0x20
    bool mHold = false;               // +0x21
    int32_t mTempo = 0;               // +0x24: beats per minute
    int32_t mColumn = 1;              // +0x28: the window's middle
    int32_t mRow = 1;                 // +0x2c
    int32_t mUnidentified30 = 1;      // +0x30: Prepare sets it to 1 again
    int32_t mUnidentified34 = 1;      // +0x34: slots 15 and 20
    int32_t mCellsInWindow = 15;      // +0x38
    int32_t mBeat = 0;                // +0x3c: in the bar, from 1
    int32_t mTick = 1;                // +0x40: the next beat of the clock
    int32_t mFirstTick = 0;           // +0x44: the beat the clock was at 0 at
    int32_t mIntensityVoices = 0;     // +0x48: the score's; nothing reads these two
    int32_t mMaxVoices = 4;           // +0x4c
    int32_t mWindowVoices = 0;        // +0x50: the most that can play at once inside the window (DEVIATION(init): 0xb0fb52)
    int32_t mColumnRadius = 3;        // +0x54
    int32_t mRowRadius = 3;           // +0x58
    int32_t mLastStoppedRow = 0;      // +0x5c: by StopCell; it is not started again
    int32_t mLastStoppedColumn = 0;   // +0x60
    int32_t mLastStartedRow = 0;      // +0x64: nothing reads these two
    int32_t mLastStartedColumn = 0;   // +0x68
    int32_t mUnidentified6c = 1;      // +0x6c: slot 51
    int32_t mUnidentified70 = 1;      // +0x70
    cFreshCellPlayer *mCells[cFreshScore::kMaxRows][cFreshScore::kMaxColumns] = {}; // +0x74: owned
    cRZString mDirectory;             // +0x4074: where the score came from
    int32_t mIntensity = 100;         // +0x4094: percent; no cells start at 0
    int32_t mUnidentified4098 = 0;    // +0x4098: slot 49
    bool mSuspended = false;          // +0x409c
    bool mFading = false;             // +0x409d
    cRZCallbackTimer *mFadeTimer = nullptr; // +0x40a0: owned
    int32_t mFadeStep = 100;          // +0x40a4
    int32_t mFadeVolume = 0;          // +0x40a8: where the fade goes
    bool mStopAfterFade = false;      // +0x40ac (DEVIATION(init): 0xb0fb52 leaves it)
    fresh::CellRange mRange;          // +0x40b0
    fresh::PlacementGrid mGrid{static_cast<int32_t>(mRange.mMinDistance)}; // +0x40c0
    cGZPersistResourceKey mResourceKey = {}; // +0x4140
    cRZAutoRefCount<fresh::cIExternalSoundSystem> mExternalSystem; // +0x4150
    void *mExternalOwner = nullptr;   // +0x4154

private:
    static void __cdecl OnFadeTimer(void *player); // 0xb10061
    void StepFade();                               // 0xb10ea4
    int32_t TickTime(int32_t tick) const;          // 0xb0fda1: ms on the clock; -1 without a tempo
    int32_t ChanceThreshold(int32_t chance, int32_t cells) const; // 0xb106db: of rand()
    void CountWindow();                            // 0xb11a39
    bool PlaceCell(cFreshCellPlayer *cell);        // 0xb0fdc3

    bool IsChangeBeat() const;
    void PlayBeat(int32_t targetVoices, int32_t maxVoices, int32_t &wantedGroup);
    bool FindCellToStart(int32_t *row, int32_t *column, int32_t group, bool groupIsLikely, bool belowTarget);
    void StartCell(int32_t row, int32_t column);
    bool IsLeftOutside(int32_t row, int32_t column);
    bool IsGroupBusy(int32_t group);
    bool HasPlayingConflict(const cFreshCell &cell);
    template <class Visitor> void ForEachCell(Visitor visit);
};
static_assert(sizeof(cFreshPlayer) == 0x4158, "cFreshPlayer size");
static_assert(offsetof(cFreshPlayer, mLoaded) == 8 && offsetof(cFreshPlayer, mVolume) == 0x14
                  && offsetof(cFreshPlayer, mPlaying) == 0x20 && offsetof(cFreshPlayer, mCellsInWindow) == 0x38
                  && offsetof(cFreshPlayer, mWindowVoices) == 0x50 && offsetof(cFreshPlayer, mCells) == 0x74
                  && offsetof(cFreshPlayer, mDirectory) == 0x4074 && offsetof(cFreshPlayer, mSuspended) == 0x409c
                  && offsetof(cFreshPlayer, mStopAfterFade) == 0x40ac && offsetof(cFreshPlayer, mRange) == 0x40b0
                  && offsetof(cFreshPlayer, mGrid) == 0x40c0 && offsetof(cFreshPlayer, mResourceKey) == 0x4140
                  && offsetof(cFreshPlayer, mExternalOwner) == 0x4154,
              "cFreshPlayer layout");

// Guards every player (built by the image's static initialiser 634, src/app/StaticInitObjects.cpp).
TS2_OWNED_STATIC(cRZCriticalSection, 10fab88);

// Counts of the players' updates, started again every 10 seconds; nothing reads them.
struct FreshStatistics {
    int32_t mCellsStarted;   // +0 (0x10fab90)
    int32_t mNow;            // +4: the last update's time
    int32_t mUpdates;        // +8
    int32_t mBeats;          // +0xc
    int32_t mSearches;       // +0x10: for a cell to start
    int32_t mUnidentified14; // +0x14: cleared with the others (0xb11708) and never counted
};
TS2_OWNED_STATIC(FreshStatistics, 10fab90);
// When they were started: Update's static local and its guard.
TS2_OWNED_STATIC(int32_t, 10faba8);
TS2_OWNED_STATIC(int, 10fabac);
