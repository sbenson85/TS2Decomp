#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

// The grids of the rewards panel and the panel itself, as they know each other (RVAs 1.18.0.187).

// cITSWinProcRewardsCatalog (iid 0x2d98ee27, 9 slots): one of the panel's grids: the aspiration rewards, the career
// rewards, an inventory, the shopping cart.
class cITSWinProcRewardsCatalog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x2d98ee27;

    virtual void UpdateLayout() = 0;              // slot 3
    // slot 4: slot 10's value of the panel; every catalog ignores it (folded 0x0300a0)
    virtual void SetWantsShown(uint32_t) = 0;
    virtual void SetVisible(bool visible) = 0;    // slot 5
    virtual void SelectItem(int32_t itemId) = 0;  // slot 6: below 0 for none
    virtual bool HasAvailableItem() = 0;          // slot 7
    virtual bool IsExpanded() = 0;                // slot 8
};

// cITSWinProcPanelRewards (iid 0x0d98cf28, cTSWinProcPanelRewards's face at +0x14, 7 slots): what the user control panel
// and its own grids ask of the panel.
class cITSWinProcPanelRewards : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x0d98cf28;

    // slot 3: the same function as cITSWinProcUCPSubPanel's slot 10
    virtual void SetWantsShown(uint32_t first) = 0;
    virtual void SetEnabled(bool enabled) = 0; // slot 4, 0x66d09d
    // slot 5, 0x66c239: shows the controls of the mode. `askGrids`: those of an expanded grid when the grid is expanded.
    virtual void ShowModeControls(bool first, bool askGrids) = 0;
    virtual void RefreshModeControls() = 0; // slot 6, 0x668ac4: after the shown grid changed its size
};
