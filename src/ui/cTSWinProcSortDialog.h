#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZString.h"
#include "ui/cTSWinProcBaseUIDialog.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcSortDialog (0x50 bytes; RVAs 1.18.0.187): a dialog in which the player orders the items of a grid: with the
// arrow keys or four buttons the selected item goes one place back or on, or to either end. Abstract:
// cTSWinProcCollectionsSortDialog and cTSWinProcProductSortDialog know the items and make the grid.
//   +0x00 cTSWinProcBaseUIDialog (the game's vtable 0xe02e5c, 39 slots)
//
// A real class. The constructors of the two dialogs are hooked, so nothing of the game's own table is reached.
class cTSWinProcSortDialog : public cTSWinProcBaseUIDialog {
public:
    static constexpr uint32_t kSize = 0x50;
    static constexpr uint32_t kOriginalVTable = 0xe02e5c;

    // Where an item goes, as nTSCASCore::cTSBinCatalog::MoveBinAt takes it.
    enum Direction : uint32_t { kBack = 0, kOn = 1, kToFront = 2, kToEnd = 3 };

    // The windows of the dialogs' script.
    enum Control : uint32_t {
        kProductsTitle = 0x10000001, // its caption can be the collection's name (ShowTitle)
        kCollectionsTitle = 0x10000002,
        kItemName = 0x10000003,
        kCancelButton = 0x100000a1,
        kAcceptButton = 0x100000a2,
        kGrid = 0x100000a3,
        kBackButton = 0x100000c1,
        kOnButton = 0x100000c2,
        kToFrontButton = 0x100000c3,
        kToEndButton = 0x100000c4,
    };

    static const void *OwnVTable();

    cTSWinProcSortDialog();                    // 0x7d8e62
    ~cTSWinProcSortDialog() noexcept override; // 0x7d8eac (deleting: 0x7d8f77)

    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x7d8fe0
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x7d921b: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x7d9349: detached
    bool OnKeyDown(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 15, 0x7d93a2
    bool OnCommandId(uint32_t id) override;                                         // slot 26, 0x7d9014
    void FillDialog() override;                                                // slot 30, 0x7d9170: shows the selection

    virtual bool GetSelectedName(cIGZString *name) = 0;                // slot 31: false, with nothing written, for none
    virtual uint32_t MoveItem(uint32_t index, uint32_t direction) = 0; // slot 32: the item's new index
    virtual bool GetTitle(cIGZString *) { return false; }              // slot 33, folded 0x18a7a0
    virtual void UpdateButtons();                                      // slot 34, 0x7d90b5
    virtual void ShowSelectedName();                                   // slot 35, 0x7d9186
    // slot 36, 0x7d9111: nothing in the class or its two dialogs calls it
    virtual void ShowTitle();
    virtual void OnSelectionChanged();                                 // slot 37, 0x7d90b0
    virtual void MoveSelected(uint32_t direction);                     // slot 38, 0x7d906d

    cRZAutoRefCount<cTSWinProcGrid> mGrid;             // +0x14: the derived class makes it
    cRZAutoRefCount<ifaces::cIGZWin> mTitleWindow;     // +0x18
    cRZAutoRefCount<ifaces::cIGZWin> mItemName;        // +0x1c
    cRZAutoRefCount<ifaces::cIGZWin> mBackButton;      // +0x20
    cRZAutoRefCount<ifaces::cIGZWin> mOnButton;        // +0x24
    cRZAutoRefCount<ifaces::cIGZWin> mToFrontButton;   // +0x28
    cRZAutoRefCount<ifaces::cIGZWin> mToEndButton;     // +0x2c
    cRZString mScriptTitle;                            // +0x30: the title window's caption in the script; only written

protected:
    ifaces::cIGZWin *Window() const { return static_cast<ifaces::cIGZWin *>(mWindow.mObject); }
    uint32_t GetSelectedIndex() const; // 0x7d9005: -1 with none selected, or without a grid

private:
    bool CanMoveBack() const; // 0x7d8f96
    bool CanMoveOn() const;   // 0x7d8fb4
};
static_assert(sizeof(cTSWinProcSortDialog) == cTSWinProcSortDialog::kSize, "size");
static_assert(offsetof(cTSWinProcSortDialog, mGrid) == 0x14, "layout");
static_assert(offsetof(cTSWinProcSortDialog, mItemName) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcSortDialog, mToEndButton) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcSortDialog, mScriptTitle) == 0x30, "layout");

extern "C" const OwnedVTable ts2_cTSWinProcSortDialog_vftable;
inline const void *cTSWinProcSortDialog::OwnVTable() { return &ts2_cTSWinProcSortDialog_vftable; }
