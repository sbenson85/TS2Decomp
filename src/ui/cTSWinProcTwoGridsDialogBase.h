#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcGrid.h"

#include <compare>
#include <cstddef>
#include <cstdint>

class cITSPerson;
class cTSWinProcInventoryGrid;
class cTSWinProcObjectGrid;

// cTSWinProcTwoGridsDialogBase (0x2c bytes; RVAs 1.18.0.187): an object dialog with two grids and a button each way
// between them: what the Sim carries, and what goes into the object. Abstract; the fridge's and the juicer's dialogs are
// derived from it.
//   +0x00 cTSWinProcBaseObjectDialog (vtable 0xe019f8, 34 slots; +0x0c cITSObjectDialog 0xe01a84, 13 slots)
class cTSWinProcTwoGridsDialogBase : public cTSWinProcBaseObjectDialog {
public:
    static constexpr uint32_t kSize = 0x2c;

    enum Control : uint32_t {
        kTakeBackButton = 0x1000,
        kPutInButton = 0x2000,
        kCarriedWindow = 0xa001, // the grids' windows
        kPutInWindow = 0xb001,
    };

    // Something the player put in: the object made for it and the Sim's inventory token it is from.
    struct Item {
        int16_t mObjectId;
        int16_t mToken;
        auto operator<=>(const Item &) const = default; // 0x6fd753
    };

    cTSWinProcTwoGridsDialogBase();                    // 0x7c7dc9
    ~cTSWinProcTwoGridsDialogBase() noexcept override; // 0x7c7e07 (deleting: 0x7c7e6b)

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x7c7e8a
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x7c7fbc: detached

    // cTSWinProcBaseDialog
    bool OnCommandId(uint32_t id) override; // slot 26, 0x7c7eaf

    virtual void PutInSelected() = 0;    // slot 31
    virtual void TakeBackSelected() = 0; // slot 32
    virtual void UpdateButtons();        // slot 33, 0x7c7f50

    cRZAutoRefCount<cTSWinProcGrid> mCarried; // +0x20
    cRZAutoRefCount<cTSWinProcGrid> mPutIn;   // +0x24
    bool mCarriedIsActive = true;             // +0x28: which of the grids has the selection

protected:
    // Makes the two grids in their windows: slot 6 of the derived dialogs (0x6fdbfa).
    bool AttachGrids(ifaces::cIGZWin *window, WindowMessage *message);

    void UpdateGrids(); // 0x7c7f99

    // The grids as AttachGrids makes them, null for one it did not (uncounted).
    cTSWinProcInventoryGrid *CarriedGrid() const; // 0x6fd825
    cTSWinProcObjectGrid *PutInGrid() const;      // 0x6fd871

    cITSPerson *GetPerson(); // 0x6fd8bd: the target as a person (uncounted), null when it is none

    static bool HasItems(cTSWinProcGrid *grid) { return grid && grid->GetItemCount() != 0; }
    static bool HasSelection(const cTSWinProcGrid *grid) { return grid && !grid->mSelectedIds.empty(); }

private:
    void SetGrids(cTSWinProcGrid *carried, cTSWinProcGrid *putIn); // 0x7c7f31
    void OnSelectionChanged(uint32_t gridWindowId); // 0x7c7edb: only one of the grids keeps a selection
};
static_assert(sizeof(cTSWinProcTwoGridsDialogBase) == cTSWinProcTwoGridsDialogBase::kSize, "size");
static_assert(offsetof(cTSWinProcTwoGridsDialogBase, mCarried) == 0x20, "layout");
static_assert(offsetof(cTSWinProcTwoGridsDialogBase, mPutIn) == 0x24, "layout");
static_assert(offsetof(cTSWinProcTwoGridsDialogBase, mCarriedIsActive) == 0x28, "layout");
