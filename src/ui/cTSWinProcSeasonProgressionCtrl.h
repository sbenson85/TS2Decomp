#pragma once
#include "game/owned.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSUIMultiButton.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcSeasonProgressionCtrl (0x64 bytes, the game's vtable 0xe029b0; RVAs 1.18.0.187): the season wheel of the live
// mode panels. It has a quarter for each of the year's four seasons; the current quarter is lit, shows how far the season
// has come and says in its tooltip how many days are left.
class cTSWinProcSeasonProgressionCtrl : public cRZWinProc4 {
public:
    static constexpr uint32_t kSize = 0x64;
    static constexpr uint32_t kOriginalVTable = 0xe029b0;
    static constexpr uint32_t kQuadrantCount = 4;
    static constexpr int32_t kEndlessSeason = -1;  // days added to a season that never ends
    static constexpr int8_t kNoProgress = -1;      // UpdateProgressImage: hides the image

    // The children, one for each quadrant from these ids on.
    enum Control : uint32_t { kSeasonButtons = 0xb000, kProgressImages = 0xc000, kTooltipButtons = 0xd001 };

    static const void *OwnVTable();

    cTSWinProcSeasonProgressionCtrl();                    // 0x7d4516
    ~cTSWinProcSeasonProgressionCtrl() noexcept override; // 0x7d458c (deleting: 0x7d4619)

    // 0x7d4638: becomes the procedure of the wheel's window (which hands over the window, slot 6). 0, or -1 when there is no
    // window or it does not take it.
    int32_t Attach(ifaces::cIGZWin *window);
    bool Refresh(); // 0x7d465a: everything, from the weather and the neighbourhood; false without either

    bool SetQuadrant(uint32_t quadrant);                // 0x7d4c2e: lights the quarter; false past the last
    bool SetSeason(uint32_t quadrant, uint32_t season); // 0x7d4bf4: the season a quarter shows; false past the last
    // 0x7d4b48: how far the season in `quadrant` has come: `daysLeft` of its own days and `daysAdded` more
    // (kEndlessSeason: it stays at the start). False for numbers that do not go with the season's length.
    bool SetDaysLeft(uint32_t quadrant, int32_t daysLeft, int32_t daysAdded);
    bool SetProgress(uint32_t quadrant, uint8_t percent);         // 0x7d4b25
    bool UpdateProgressImages();                                  // 0x7d4c62: false when a quarter has no image
    bool UpdateProgressImage(uint32_t quadrant, int8_t percent);  // 0x7d4c9c
    // 0x7d47be: the tooltips; numbers as for SetDaysLeft.
    void UpdateTooltips(uint32_t quadrant, int32_t daysLeft, int32_t daysAdded);

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7d4dc0
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7d4e6e
    // Slot 13, 0x7d4e52: false (the original tells command 0x287259f6 from the others only to answer false to both).
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                    // +0x08
    cTSUISeasonMultiButton mSeasonButtons[kQuadrantCount];       // +0x0c
    uint32_t mQuadrant = 0;                                      // +0x4c
    uint8_t mPercent = 0;                                        // +0x50: how far the season has come
    cRZAutoRefCount<cIGZWinBtn> mTooltipButtons[kQuadrantCount]; // +0x54
};
static_assert(sizeof(cTSWinProcSeasonProgressionCtrl) == cTSWinProcSeasonProgressionCtrl::kSize, "size");
static_assert(offsetof(cTSWinProcSeasonProgressionCtrl, mSeasonButtons) == 0xc, "layout");
static_assert(offsetof(cTSWinProcSeasonProgressionCtrl, mQuadrant) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcSeasonProgressionCtrl, mTooltipButtons) == 0x54, "layout");

extern "C" const uint8_t cTSWinProcSeasonProgressionCtrl_Constructor; // 0x7d4516
extern "C" const uint8_t cTSWinProcSeasonProgressionCtrl_Destructor;  // 0x7d458c

extern "C" const OwnedVTable ts2_cTSWinProcSeasonProgressionCtrl_vftable;
inline const void *cTSWinProcSeasonProgressionCtrl::OwnVTable()
{
    return &ts2_cTSWinProcSeasonProgressionCtrl_vftable;
}

// The game's slot RVAs (src/hook/tables/cTSUIBridgeLivePanelBase.cpp).
struct cTSWinProcSeasonProgressionCtrlAdapters {
    using Self = cTSWinProcSeasonProgressionCtrl;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
};
