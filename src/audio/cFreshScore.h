#pragma once
// cFreshScore (RTTI name): a Freshness score, the grid of cells a cFreshPlayer plays from. 0x4048 bytes, vtable 0xe7fb68 (5
// slots), /O1 (cFreshScore.size.cpp). RVAs 1.18.0.187. Lane 261223r. See audio/cIFresh.h for the engine.
//
// Read from a text (a file, or a resource through its cIGZFile face): "version <n>", a line that is skipped, a line with the
// settings, a line that is skipped, then a line for each cell, row by row.
//
// The players make their scores; the factory 0xb0e157 is registered for class 0x5c1cf5a3, which nothing in the image asks
// for.
#include "audio/cFreshCell.h"
#include "audio/cIFresh.h"

#include <cstddef>
#include <cstdint>

class cIGZFile;
class cRZString;

class cFreshScore : public fresh::cIFreshScore {
public:
    static constexpr uint32_t kVTable = 0xe7fb68;           // the game's
    static constexpr int32_t kMaxRows = 64, kMaxColumns = 64;

    cFreshScore();          // 0xb0e2d8
    virtual ~cFreshScore(); // 0xb0e375; deleting 0xb0e3bc (slot 4)
    cFreshScore(const cFreshScore &) = delete;
    cFreshScore &operator=(const cFreshScore &) = delete;

    static cIGZUnknown *__cdecl Create(); // 0xb0e157

    // ---- cIGZUnknown ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0xb0f045
    uint32_t AddRef() override { return ++mRefCount; }       // folded 0x148fb0
    uint32_t Release() override;                             // folded 0x72c480

    // ---- cIFreshScore ----
    cFreshCell *GetCell(int32_t row, int32_t column, uint32_t unused) override; // 0xb0e602

    // ---- non-virtual ----
    bool Load(cIGZFile *file);    // 0xb0e63e: reads the whole (open) file and closes it; false when it is empty
    bool LoadFile(cRZString path); // 0xb0e6c0: the same for the file at `path`

    // +0x38 and +0x3c are the settings line's 11th and 12th numbers (0xb0eca4), without a getter; no player reads them
    // (searched by name in src/, tests/ and standalone/; only the tests dump them).
    uint32_t mRefCount = 0;            // +0x04
    int32_t mVolume = 0x400;           // +0x08: 0x400 is full
    // +0x0c: the sliders move the player's window by whole windows (it never overlaps the last one), and the cells left
    // outside are stopped to make room for others.
    int32_t mWholeWindows = 0;
    // The voices a player aims for: a part that grows with its intensity, one with its column and one with its row.
    int32_t mIntensityVoices = 0;      // +0x10
    int32_t mMaxVoices = 4;            // +0x14: the most it goes up to, at full intensity
    int32_t mColumnVoices = 0;         // +0x18
    int32_t mRowVoices = 0;            // +0x1c
    int32_t mRowRadius = 2;            // +0x20: the player's window reaches this far each way
    int32_t mColumnRadius = 2;         // +0x24
    int32_t mRows = 4;                 // +0x28
    int32_t mColumns = 4;              // +0x2c
    int32_t mTempo = 120;              // +0x30: beats per minute
    int32_t mBeatsPerBar = 8;          // +0x34
    int32_t mUnidentified38 = 1;       // +0x38
    int32_t mUnidentified3c = 1;       // +0x3c
    int32_t mStartColumnSlider = 0;    // +0x40: permille; no score sets them
    int32_t mStartRowSlider = 0;       // +0x44
    cFreshCell *mCells[kMaxRows][kMaxColumns] = {}; // +0x48: owned

private:
    bool Parse(cRZString &text); // 0xb0e787: always true, also for a text of another kind
    void ReadSettings(const cRZString &line);
};
static_assert(sizeof(cFreshScore) == 0x4048, "cFreshScore size");
static_assert(offsetof(cFreshScore, mVolume) == 8 && offsetof(cFreshScore, mMaxVoices) == 0x14
                  && offsetof(cFreshScore, mRowRadius) == 0x20 && offsetof(cFreshScore, mRows) == 0x28
                  && offsetof(cFreshScore, mBeatsPerBar) == 0x34 && offsetof(cFreshScore, mStartColumnSlider) == 0x40
                  && offsetof(cFreshScore, mCells) == 0x48,
              "cFreshScore layout");
