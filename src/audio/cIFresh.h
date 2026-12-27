#pragma once
// The interfaces of the Freshness adaptive-music engine (lane 261223r; names are the image's RTTI, slot orders its
// vtables, slot names tentative, from what the bodies do). RVAs 1.18.0.187.
//
// A score (cFreshScore) is a grid of cells read from a text; a cell (cFreshCell) is one sound with its rules: how likely it
// starts, how loud, where, how its pitch varies. A player (cFreshPlayer) keeps a position in the grid (two sliders move it)
// and, on certain beats of its clock, starts cells near that position at random until enough voices play. Each cell of the
// grid has a cell player (cFreshCellPlayer), which owns the sound. A dimension player (cFreshDimensionPlayer) mixes the
// cells of several players.
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cFreshCell;
class cIGZString;
class cRZString;
struct cGZPersistResourceKey;

namespace fresh {

// A cell's settings (iid 0x1dd9c9de): a getter (3 to 22) and a setter (23 to 42, always true) for each, in the same order.
// The settings are described at cFreshCell's members.
class cIFreshCell : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x1dd9c9de;
    virtual uint32_t GetSoundId() = 0;                  // 3
    virtual cRZString *GetName() = 0;                   // 4
    virtual bool GetUnidentified2c() = 0;               // 5
    virtual int32_t GetVolume() = 0;                    // 6
    virtual int32_t GetPositionX() = 0;                 // 7
    virtual int32_t GetPositionZ() = 0;                 // 8
    virtual bool HasRandomVolume() = 0;                 // 9
    virtual bool HasRandomPosition() = 0;               // 10
    virtual int32_t GetFadeInTime() = 0;                // 11
    virtual int32_t GetFadeOutTime() = 0;               // 12
    virtual int32_t GetUnidentified48() = 0;            // 13
    virtual int32_t GetChance() = 0;                    // 14
    virtual bool GetUnidentified50() = 0;               // 15
    virtual int32_t GetLoopBeats() = 0;                 // 16
    virtual int32_t GetUnidentified58() = 0;            // 17
    virtual bool IsLooping() = 0;                       // 18
    virtual int32_t GetMinSemitones() = 0;              // 19
    virtual int32_t GetMaxSemitones() = 0;              // 20
    virtual int32_t GetGroup() = 0;                     // 21
    virtual bool GetUnidentified6c() = 0;               // 22
    virtual bool SetSoundId(uint32_t id) = 0;           // 23
    virtual bool SetName(const cIGZString &name) = 0;   // 24
    virtual bool SetUnidentified2c(bool value) = 0;     // 25
    virtual bool SetVolume(int32_t volume) = 0;         // 26
    virtual bool SetPositionX(int32_t x) = 0;           // 27
    virtual bool SetPositionZ(int32_t z) = 0;           // 28
    virtual bool SetRandomVolume(bool random) = 0;      // 29
    virtual bool SetRandomPosition(bool random) = 0;    // 30
    virtual bool SetFadeInTime(int32_t ms) = 0;         // 31
    virtual bool SetFadeOutTime(int32_t ms) = 0;        // 32
    virtual bool SetUnidentified48(int32_t value) = 0;  // 33
    virtual bool SetChance(int32_t chance) = 0;         // 34
    virtual bool SetUnidentified50(bool value) = 0;     // 35
    virtual bool SetLoopBeats(int32_t beats) = 0;       // 36
    virtual bool SetUnidentified58(int32_t value) = 0;  // 37
    virtual bool SetLooping(bool looping) = 0;          // 38
    virtual bool SetMinSemitones(int32_t semitones) = 0; // 39
    virtual bool SetMaxSemitones(int32_t semitones) = 0; // 40
    virtual bool SetGroup(int32_t group) = 0;           // 41
    virtual bool SetUnidentified6c(bool value) = 0;     // 42
};

// A score. It answers no iid but cIGZUnknown's. Its implementer's deleting destructor is slot 4.
class cIFreshScore : public cIGZUnknown {
public:
    // Null where the score has none. The players pass 0 for `unused`.
    virtual cFreshCell *GetCell(int32_t row, int32_t column, uint32_t unused) = 0; // 3
};

// Somebody else's sound system, which plays the cells in place of the game's. Each call names the sound by the owner the
// system was given with and the cell (cTSAudioAmbienceSystem takes the cell's address as the sound's id).
class cIExternalSoundSystem : public cIGZUnknown {
public:
    virtual bool StartSound(void *owner, const char *name, uint64_t id, cFreshCell *cell, bool relative, bool looping,
                            float fadeInTime) = 0;                                                    // 3
    virtual bool StopSound(void *owner, cFreshCell *cell, float fadeOutTime) = 0;                     // 4
    virtual bool SetSoundPosition(void *owner, cFreshCell *cell, float x, float y, float z) = 0;      // 5
    virtual bool SetSoundVolume(void *owner, cFreshCell *cell, float volume) = 0;                     // 6: 1 is full
    virtual bool SetSoundPitch(void *owner, cFreshCell *cell, float ratio) = 0;                       // 7
    virtual bool SetSoundDistances(void *owner, cFreshCell *cell, float minimum, float maximum) = 0;  // 8
    virtual bool IsSoundPlaying(void *owner, cFreshCell *cell) = 0;                                   // 9
};

// What plays one cell (iid 0x5dd9d787).
class cIFreshCellPlayer : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x5dd9d787;
    virtual cFreshCell *GetCell() = 0;                                                       // 3
    virtual bool SetCell(cFreshCell *cell) = 0;                                              // 4
    virtual bool Play() = 0;                                                                 // 5
    virtual void Update() = 0;                                                               // 6: once a beat
    virtual bool Stop() = 0;                                                                 // 7: fades out if the cell does
    virtual bool ReleaseSound() = 0;                                                         // 8
    virtual bool SetVolume(int32_t volume) = 0;                                              // 9: 0x400 is full
    virtual bool IsPlaying() = 0;                                                            // 10: not when fading out
    virtual bool IsActive() = 0;                                                             // 11
    virtual bool IsBlocked() = 0;                                                            // 12
    virtual void SetBlocked(bool blocked) = 0;                                               // 13
    virtual void PlaceByCell() = 0;                                                          // 14
    virtual bool SetRelative(bool relative) = 0;                                             // 15
    virtual bool SetPosition(int32_t x, int32_t y, int32_t z) = 0;                           // 16
    virtual bool SetDistances(uint32_t minimum, uint32_t maximum) = 0;                       // 17
    virtual void SetExternalSoundSystem(cIExternalSoundSystem *system, void *owner) = 0;     // 18
    virtual bool IsRelative() = 0;                                                           // 19
    virtual int32_t GetPositionX() = 0;                                                      // 20
    virtual int32_t GetPositionY() = 0;                                                      // 21
    virtual int32_t GetPositionZ() = 0;                                                      // 22
};

// A player of scores (iid 0xdc1cf595; classes 0x3c1cf59e cFreshPlayer and 0xbdda72dd cFreshDimensionPlayer). The `id`
// arguments name one of a dimension player's players; cFreshPlayer ignores them.
class cIFreshPlayer : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xdc1cf595;
    virtual bool LoadResource(const cGZPersistResourceKey &key) = 0;                         // 3
    virtual bool Prepare() = 0;                                                              // 4
    virtual bool LoadFile(const cIGZString &path, uint32_t id) = 0;                           // 5
    virtual cIFreshScore *GetScore(uint32_t id) = 0;                                          // 6
    virtual bool Unload() = 0;                                                               // 7
    virtual bool Play() = 0;                                                                 // 8
    virtual bool IsPlaying() = 0;                                                            // 9
    virtual bool Stop() = 0;                                                                 // 10
    virtual bool SetVolume(int32_t volume) = 0;                                              // 11: 0x400 is full
    virtual bool FadeVolume(int32_t duration, int32_t volume, bool stopAfter) = 0;           // 12
    virtual bool SetRowSlider(int32_t permille) = 0;                                         // 13
    virtual bool SetColumnSlider(int32_t permille) = 0;                                      // 14
    // A third value beside the row and the column (cFreshPlayer +0x34, 1 at first): 0xb11372 stores it as it is, slot 20
    // reads it back, and it chooses no cells. The one user in the game, the ambience manager, sets the row and the column
    // only; nothing but the tests and the dimension player's forwarding calls slots 15 and 20.
    virtual bool SetUnidentifiedThirdSlider(int32_t value) = 0;                              // 15
    virtual bool SetIntensity(int32_t percent) = 0;                                          // 16
    virtual bool SetTempo(int32_t beatsPerMinute) = 0;                                       // 17
    virtual int32_t GetRow() = 0;                                                            // 18
    virtual int32_t GetColumn() = 0;                                                         // 19
    virtual int32_t GetUnidentifiedThirdSlider() = 0;                                        // 20
    virtual bool SetHold(bool hold) = 0;                                                     // 21: starts and stops no cells
    virtual int32_t GetFirstRow() = 0;                                                       // 22
    virtual int32_t GetLastRow() = 0;                                                        // 23
    virtual int32_t GetFirstColumn() = 0;                                                    // 24
    virtual int32_t GetLastColumn() = 0;                                                     // 25
    virtual cIFreshCellPlayer *GetCellPlayer(int32_t row, int32_t column, uint32_t id) = 0;   // 26
    virtual bool SetSeed(uint32_t seed) = 0;                                                 // 27
    virtual bool SetRelative(bool relative) = 0;                                             // 28
    virtual bool SetDistances(uint32_t minimum, uint32_t maximum) = 0;                       // 29
    // The places a cell can start at: a 3 x 3 grid (cFreshPlacementGrid.h).
    virtual bool SetGridLastColumn(uint32_t column) = 0;                                     // 30
    virtual bool SetGridLastRow(uint32_t row) = 0;                                           // 31
    virtual bool SetGridPointEnabled(uint32_t column, uint32_t row, bool enabled) = 0;       // 32
    virtual bool SetGridPointPosition(uint32_t column, uint32_t row, int32_t x, int32_t y, int32_t z) = 0; // 33
    virtual void SetResourceKey(const cGZPersistResourceKey &key) = 0;                       // 34
    virtual cGZPersistResourceKey *GetResourceKey() = 0;                                     // 35
    virtual void SetExternalSoundSystem(cIExternalSoundSystem *system, void *owner) = 0;     // 36
};

// A dimension player's own interface (iid 0xddda72f1).
class cIFreshDimensionPlayer : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xddda72f1;
    virtual cIFreshPlayer *AsPlayer() = 0;                       // 3
    virtual bool SetPlayerEnabled(uint32_t id, bool enabled) = 0; // 4
};

} // namespace fresh
