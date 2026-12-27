#pragma once
// cFreshCell (RTTI name): one cell of a Freshness score, a sound and the rules it is played by. 0x78 bytes, vtable 0xe7fab8
// (43 slots), /O1 (cFreshCell.size.cpp). RVAs 1.18.0.187. Lane 261223r. See audio/cIFresh.h for the engine.
//
// The score's reader makes the cells (cFreshScore::Parse); the factory 0xb0e0e3 is registered for class 0x7dd9c9f2, which
// nothing in the image asks for. The players read the members directly, as the original does.
#include "audio/cIFresh.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <utility>

class cFreshCell : public fresh::cIFreshCell {
public:
    static constexpr uint32_t kVTable = 0xe7fab8; // the game's
    static constexpr int32_t kCentre = 0x200;     // positions run from 0 to 0x400
    static constexpr int32_t kNever = 0, kAlways = 20; // the ends of mChance

    cFreshCell();  // 0xb0e1d5
    ~cFreshCell(); // 0xb0e33d (not virtual: Release is the only deletion through the interface)
    cFreshCell(const cFreshCell &) = delete;
    cFreshCell &operator=(const cFreshCell &) = delete;

    static cIGZUnknown *__cdecl Create(); // 0xb0e0e3

    // ---- cIGZUnknown ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0xb0efe1
    uint32_t AddRef() override { return ++mRefCount; }       // folded 0x148fb0
    uint32_t Release() override;                             // 0xb0f062

    // ---- cIFreshCell: the getters (all folded with other classes' but slot 10, 0xb0e616) ----
    uint32_t GetSoundId() override { return mSoundId; }
    cRZString *GetName() override { return &mName; }
    bool GetUnidentified2c() override { return mUnidentified2c; }
    int32_t GetVolume() override { return mVolume; }
    int32_t GetPositionX() override { return mPositionX; }
    int32_t GetPositionZ() override { return mPositionZ; }
    bool HasRandomVolume() override { return mRandomVolume; }
    bool HasRandomPosition() override { return mRandomPosition; }
    int32_t GetFadeInTime() override { return mFadeInTime; }
    int32_t GetFadeOutTime() override { return mFadeOutTime; }
    int32_t GetUnidentified48() override { return mUnidentified48; }
    int32_t GetChance() override { return mChance; }
    bool GetUnidentified50() override { return mUnidentified50; }
    int32_t GetLoopBeats() override { return mLoopBeats; }
    int32_t GetUnidentified58() override { return mUnidentified58; }
    bool IsLooping() override { return mLooping; }
    int32_t GetMinSemitones() override { return mMinSemitones; }
    int32_t GetMaxSemitones() override { return mMaxSemitones; }
    int32_t GetGroup() override { return mGroup; }
    bool GetUnidentified6c() override { return mUnidentified6c; }

    // ---- the setters ----
    bool SetSoundId(uint32_t id) override;           // 0xb0f1ef
    bool SetName(const cIGZString &name) override;   // 0xb0f121
    bool SetUnidentified2c(bool value) override;     // 0xb0f21c
    bool SetVolume(int32_t volume) override;         // 0xb0f265
    bool SetPositionX(int32_t x) override;           // 0xb0f186
    bool SetPositionZ(int32_t z) override;           // 0xb0f195
    bool SetRandomVolume(bool random) override;      // 0xb0f256
    bool SetRandomPosition(bool random) override;    // 0xb0f177
    bool SetFadeInTime(int32_t ms) override;         // 0xb0f103
    bool SetFadeOutTime(int32_t ms) override;        // 0xb0f112
    bool SetUnidentified48(int32_t value) override;  // 0xb0f1fe
    bool SetChance(int32_t chance) override;         // 0xb0f1a4
    bool SetUnidentified50(bool value) override;     // 0xb0f0d8
    bool SetLoopBeats(int32_t beats) override;       // 0xb0f153
    bool SetUnidentified58(int32_t value) override;  // 0xb0f1b3
    bool SetLooping(bool looping) override;          // 0xb0f1e0
    bool SetMinSemitones(int32_t semitones) override; // 0xb0f1d1
    bool SetMaxSemitones(int32_t semitones) override; // 0xb0f1c2
    bool SetGroup(int32_t group) override;           // 0xb0f135
    bool SetUnidentified6c(bool value) override;     // 0xb0f20d

    // The mUnidentified members are columns of the score (cFreshScore::ReadCell) that only their getters read back: no player
    // uses them and nothing calls the getters (src/, tests/ and standalone/ searched by member and slot name; only the tests
    // do), so what the columns were for is not to be had from the game.
    uint32_t mRefCount = 0;          // +0x04
    uint32_t mSoundId = 0;           // +0x08: the hexadecimal id in the name, once played
    cRZString mName;                 // +0x0c: the sound's file name, or one that holds its id
    bool mUnidentified2c = false;    // +0x2c
    int32_t mVolume = 0x400;         // +0x30: 0x400 is full
    int32_t mPositionX = kCentre;    // +0x34: 0 to 0x400 along x
    int32_t mPositionZ = kCentre;    // +0x38: the same along z
    bool mRandomVolume = false;      // +0x3c: up to a quarter quieter
    bool mRandomPosition = false;    // +0x3d: a random side in place of the centre
    int32_t mFadeInTime = 0;         // +0x40: ms
    int32_t mFadeOutTime = 0;        // +0x44: ms
    int32_t mUnidentified48 = 0;     // +0x48
    int32_t mChance = kNever;        // +0x4c: how likely it starts, 0 to 20 (DEVIATION(init): 0xb0e1d5 leaves it unset)
    bool mUnidentified50 = false;    // +0x50
    int32_t mLoopBeats = 8;          // +0x54: a loop's length
    int32_t mUnidentified58 = 0;     // +0x58
    bool mLooping = true;            // +0x5c
    int32_t mMinSemitones = 0;       // +0x60: the pitch is changed by a random number of semitones in this range
    int32_t mMaxSemitones = 0;       // +0x64
    int32_t mGroup = 0;              // +0x68: only one cell of a group plays at a time; 0 for none
    bool mUnidentified6c = false;    // +0x6c
    using CellPlace = std::pair<int32_t, int32_t>; // column, row
    std::list<CellPlace> mConflicts; // +0x70: it does not start while one of these cells plays
};
static_assert(sizeof(cFreshCell) == 0x78, "cFreshCell size");
static_assert(offsetof(cFreshCell, mName) == 0xc && offsetof(cFreshCell, mUnidentified2c) == 0x2c
                  && offsetof(cFreshCell, mVolume) == 0x30 && offsetof(cFreshCell, mPositionZ) == 0x38
                  && offsetof(cFreshCell, mRandomVolume) == 0x3c && offsetof(cFreshCell, mRandomPosition) == 0x3d
                  && offsetof(cFreshCell, mFadeInTime) == 0x40 && offsetof(cFreshCell, mChance) == 0x4c
                  && offsetof(cFreshCell, mUnidentified50) == 0x50 && offsetof(cFreshCell, mLoopBeats) == 0x54
                  && offsetof(cFreshCell, mLooping) == 0x5c && offsetof(cFreshCell, mMinSemitones) == 0x60
                  && offsetof(cFreshCell, mGroup) == 0x68 && offsetof(cFreshCell, mUnidentified6c) == 0x6c
                  && offsetof(cFreshCell, mConflicts) == 0x70,
              "cFreshCell layout");
