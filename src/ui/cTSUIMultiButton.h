#pragma once
#include "game/owned.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ifaces {
class cIGZWin;
} // namespace ifaces

// cTSUIMultiButton (0x10 bytes, the game's vtable 0xe0361c; RVAs 1.18.0.187): some buttons in one place that act as one
// button with several looks. One of them is visible at a time.
class cTSUIMultiButton {
public:
    static constexpr uint32_t kSize = 0x10;
    static constexpr uint32_t kOriginalVTable = 0xe0361c;
    static const void *OwnVTable();

    cTSUIMultiButton();                   // 0x7dc581
    virtual ~cTSUIMultiButton() noexcept; // slot 0, 0x7dc59a (deleting: 0x7d45fa, the season button's too)
    cTSUIMultiButton(const cTSUIMultiButton &) = delete;
    cTSUIMultiButton &operator=(const cTSUIMultiButton &) = delete;

    // 0x7dc6c4: takes the buttons `firstId` to `lastId` of `window` that are there and shows `shownId`, or the first
    // button for 0. How many buttons there are, -1 without a window.
    int32_t Attach(ifaces::cIGZWin *window, uint32_t firstId, uint32_t lastId, uint32_t shownId);
    void Detach() { mButtons.clear(); }

    bool GetButtonId(uint32_t index, uint32_t *id); // 0x7dc5a8: false past the last button
    int8_t IndexOfButton(uint32_t id);              // 0x7dc5dc: -1 for none
    bool GetOnButtonId(uint32_t *id);               // 0x7dc61c: the first button that is on; false for none
    bool GetShownButtonId(uint32_t *id);            // 0x7dc66b: the first visible button; false for none
    bool IsOn();                                    // 0x7dc7a7
    // 0x7dc7b3: turns the shown button on or off, the others off. False when none is shown.
    bool SetOn(bool on);
    // 0x7dc821: shows button `id` and hides the others; it is on when one of them was. True.
    bool Show(uint32_t id);

    std::vector<cRZAutoRefCount<cIGZWinBtn>> mButtons; // +0x04
};
static_assert(sizeof(cTSUIMultiButton) == cTSUIMultiButton::kSize, "size");
static_assert(offsetof(cTSUIMultiButton, mButtons) == 4, "layout");

// cTSUISeasonMultiButton (0x10 bytes, vtable 0xe029a8): a button for each season, 0 to 3 as the weather numbers them.
class cTSUISeasonMultiButton : public cTSUIMultiButton {
public:
    static constexpr uint32_t kOriginalVTable = 0xe029a8;
    static constexpr uint32_t kSeasonCount = 4;
    static constexpr uint32_t kNoSeason = kSeasonCount;
    static constexpr uint32_t kFirstButton = 0xa000;
    static const void *OwnVTable();

    cTSUISeasonMultiButton(); // 0x7d44fe

    int32_t Attach(ifaces::cIGZWin *window); // 0x7dc8c7
    // 0x7dc8df: the buttons `firstId` to `lastId` in place of the usual ids, and always the first one shown.
    // The last argument is ignored; the only caller (0x7d8517) gives 0.
    int32_t AttachRange(ifaces::cIGZWin *window, uint32_t firstId, uint32_t lastId, uint32_t ignored);
    uint32_t GetSeason();                    // 0x7dc88f: the season shown, kNoSeason for none
    bool SetSeason(uint32_t season);         // 0x7dc8f5: false past the last season or without its button
};
static_assert(sizeof(cTSUISeasonMultiButton) == cTSUIMultiButton::kSize, "size");

extern "C" const uint8_t cTSUIMultiButton_Constructor;       // 0x7dc581
extern "C" const uint8_t cTSUIMultiButton_Destructor;        // 0x7dc59a
extern "C" const uint8_t cTSUISeasonMultiButton_Constructor; // 0x7d44fe

extern "C" const OwnedVTable ts2_cTSUIMultiButton_vftable;
extern "C" const OwnedVTable ts2_cTSUISeasonMultiButton_vftable;
inline const void *cTSUIMultiButton::OwnVTable() { return &ts2_cTSUIMultiButton_vftable; }
inline const void *cTSUISeasonMultiButton::OwnVTable() { return &ts2_cTSUISeasonMultiButton_vftable; }

struct cTSUIMultiButtonAdapters {
    static cTSUIMultiButton *__fastcall DeletingDestructor(cTSUIMultiButton *self, void *, uint32_t flags); // 0x7d45fa
};
