#pragma once
#include "game/owned.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"

#include <cstddef>
#include <cstdint>

// cTSUIDaysOfWeekCtrl (0x2c bytes; the game's vtable 0xdfc9f4 has the deleting destructor only; RVAs 1.18.0.187): a row
// of buttons with the letters of the week, where a career's work days are lit and today's has a mark. The week starts on
// Sunday or on Monday, as the game's language has it.
class cTSUIDaysOfWeekCtrl {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kOriginalVTable = 0xdfc9f4;
    static constexpr int32_t kDaysInWeek = 7;

    static const void *OwnVTable();

    cTSUIDaysOfWeekCtrl();          // 0x77f327
    virtual ~cTSUIDaysOfWeekCtrl(); // 0x77f370 (deleting: 0x77f3c5)
    cTSUIDaysOfWeekCtrl(const cTSUIDaysOfWeekCtrl &) = delete;
    cTSUIDaysOfWeekCtrl &operator=(const cTSUIDaysOfWeekCtrl &) = delete;

    // 0x77f3e4: takes the buttons `buttonsId` + 1 to + 7 and today's mark from `window`, names the days and makes the
    // window as wide as the buttons are. How many buttons there are, or -1 without a window.
    int32_t Attach(cIGZWin *window, uint32_t buttonsId, uint32_t markId);
    // 0x77f57a: the work days, a bit for each with Monday's lowest, and today, 0 for Monday; any other number for no mark.
    void SetDays(uint32_t workDays, int16_t today);

    cRZAutoRefCount<cIGZWin> mTodayMark;               // +0x04
    cRZAutoRefCount<cIGZWinBtn> mButtons[kDaysInWeek]; // +0x08: in the order they are shown
    int32_t mWidth = 0;                                // +0x24
    // +0x28. DEVIATION(init): 0x77f327 leaves it unset; Attach sets it.
    bool mStartsOnSunday = false;
};
static_assert(sizeof(cTSUIDaysOfWeekCtrl) == cTSUIDaysOfWeekCtrl::kSize, "size");
static_assert(offsetof(cTSUIDaysOfWeekCtrl, mTodayMark) == 0x04, "layout");
static_assert(offsetof(cTSUIDaysOfWeekCtrl, mButtons) == 0x08, "layout");
static_assert(offsetof(cTSUIDaysOfWeekCtrl, mWidth) == 0x24, "layout");
static_assert(offsetof(cTSUIDaysOfWeekCtrl, mStartsOnSunday) == 0x28, "layout");

extern "C" const uint8_t cTSUIDaysOfWeekCtrl_Constructor; // 0x77f327
extern "C" const uint8_t cTSUIDaysOfWeekCtrl_Destructor;  // 0x77f370

extern "C" const OwnedVTable ts2_cTSUIDaysOfWeekCtrl_vftable;
inline const void *cTSUIDaysOfWeekCtrl::OwnVTable() { return &ts2_cTSUIDaysOfWeekCtrl_vftable; }
