#pragma once
#include "game/owned.h"
#include "gz/cGZScriptableControlSet.h"
#include "rz/GameAllocator.h"
#include "ts/cTSAttractionManager.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>
#include <list>

// The dialog that asks for one of a Sim's turn-ons or its turn-off: a grid (cTSWinProcSelectTurnOnOffDialog) of thumbnails,
// one per attraction. RVAs are 1.18.0.187.

// cTSWinProcTurnOnOffDialogThumbnail (0x10 bytes, game vtable 0xdf8490, 30 slots): an attraction's picture with a button over
// it. A click tells the parent window which attraction was picked.
class cTSWinProcTurnOnOffDialogThumbnail : public cRZWinProc4 {
public:
    static constexpr uint32_t kSize = 0x10;
    static constexpr uint32_t kOriginalVTable = 0xdf8490;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    // What the parent window is told of a click: param2 the attraction (cTSAttraction::mIndex).
    static constexpr uint32_t kCommandAttractionPicked = 0x8fa83d99;
    static constexpr int32_t kNoAttraction = -1;

    static const void *OwnVTable();

    cTSWinProcTurnOnOffDialogThumbnail();                    // 0x75d408
    ~cTSWinProcTurnOnOffDialogThumbnail() noexcept override; // 0x75d465 (deleting destructor 0x75d4d1)
    cTSWinProcTurnOnOffDialogThumbnail(const cTSWinProcTurnOnOffDialogThumbnail &) = delete;
    cTSWinProcTurnOnOffDialogThumbnail &operator=(const cTSWinProcTurnOnOffDialogThumbnail &) = delete;

    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x75db4d
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x75dc3b
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x62d007)

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x75dbb1
    virtual ifaces::cIGZWin *GetWindow() { return mWindow.Get(); }               // slot 26 (folded 0x46390)
    virtual void SetAttraction(int32_t attraction);                              // slot 27, 0x75d6bd
    virtual int32_t GetAttraction() { return mAttraction; }                      // slot 28 (folded 0x145770)
    virtual void SetSelected(bool selected);                                     // slot 29, 0x75d8c0: its button stays down

    cRZAutoRefCount<ifaces::cIGZWin> mWindow; // +0x08
    int32_t mAttraction = kNoAttraction;      // +0x0c: cTSAttraction::mIndex

private:
    void ShowPicture(const cTSAttraction *attraction);
    void ShowName(const cTSAttraction *attraction);
};

static_assert(sizeof(cTSWinProcTurnOnOffDialogThumbnail) == cTSWinProcTurnOnOffDialogThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcTurnOnOffDialogThumbnail, mWindow) == 0x08, "layout");
static_assert(offsetof(cTSWinProcTurnOnOffDialogThumbnail, mAttraction) == 0x0c, "layout");

// cTSWinProcSelectTurnOnOffDialog (0x170 bytes): the dialog.
//   +0x000 cTSWinProcGrid (game vtables 0xdf850c, 49 slots; +0x08 0xdf85d4; +0x0c 0xdf85e8)
class cTSWinProcSelectTurnOnOffDialog : public cTSWinProcGrid {
public:
    static constexpr uint32_t kSize = 0x170;
    static constexpr uint32_t kOriginalVTable = 0xdf850c;
    static constexpr uint32_t kOriginalGridVTable = 0xdf85d4;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdf85e8;
    static constexpr int32_t kNoAttraction = cTSWinProcTurnOnOffDialogThumbnail::kNoAttraction;

    static constexpr uint32_t kAcceptButton = 0x4c6ca66d;
    static constexpr uint32_t kCancelButton = 0x2c6ca64e;

    using Taken = std::list<int32_t, GZServiceAllocator<int32_t>>;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcSelectTurnOnOffDialog();                    // 0x75d3c7
    ~cTSWinProcSelectTurnOnOffDialog() noexcept override; // 0x75d43b (deleting destructor 0x75d4af)
    cTSWinProcSelectTurnOnOffDialog(const cTSWinProcSelectTurnOnOffDialog &) = delete;
    cTSWinProcSelectTurnOnOffDialog &operator=(const cTSWinProcSelectTurnOnOffDialog &) = delete;

    // cTSWinProcGrid
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;                 // slot 13, 0x75dbdf
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mAttractions.size()); }   // slot 25 (folded 0x669e54)
    bool PopulateCell(GridCell *cell, uint32_t index) override;                               // slot 27, 0x75d8da
    bool CreateCell(ifaces::cIGZWin *window, GridCell *cell) override;                        // slot 28, 0x75d4f0
    void SetCellIndex(GridCell *, uint32_t) override {}                                       // slot 30 (folded 0x1b9a50)
    bool OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message) override;       // slot 39, 0x75db77

    // slot 46, 0x75d931: runs the dialog until it is closed. `current` is offered first; of the others, those not `taken`.
    // False when it could not be shown.
    virtual bool Run(int32_t current, const Taken *taken);
    // slot 47 (folded 0x75d5f7): the attraction picked, kNoAttraction when the dialog was cancelled.
    virtual int32_t GetSelected() { return mSelected; }
    // slot 48, 0x75d5fe: makes the dialog's window, this its procedure.
    virtual bool LoadWindow(cIGZScriptableControlSet **controls);

    int32_t mSelected = kNoAttraction;   // +0x160
    cTSAttractionPtrVector mAttractions; // +0x164: the ones offered

private:
    void CenterWindow(ifaces::cIGZWin *mainWindow);
    void ChooseAttractions(int32_t current, const Taken &taken);
};

static_assert(sizeof(cTSWinProcSelectTurnOnOffDialog) == cTSWinProcSelectTurnOnOffDialog::kSize, "size");
static_assert(offsetof(cTSWinProcSelectTurnOnOffDialog, mSelected) == 0x160, "layout");
static_assert(offsetof(cTSWinProcSelectTurnOnOffDialog, mAttractions) == 0x164, "layout");

extern "C" const uint8_t cTSWinProcSelectTurnOnOffDialog_Constructor;    // 0x75d3c7
extern "C" const uint8_t cTSWinProcSelectTurnOnOffDialog_Destructor;     // 0x75d43b
extern "C" const uint8_t cTSWinProcTurnOnOffDialogThumbnail_Constructor; // 0x75d408
extern "C" const uint8_t cTSWinProcTurnOnOffDialogThumbnail_Destructor;  // 0x75d465

extern "C" const OwnedVTable ts2_cTSWinProcSelectTurnOnOffDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSelectTurnOnOffDialog_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSelectTurnOnOffDialog_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcTurnOnOffDialogThumbnail_vftable;
inline const void *cTSWinProcSelectTurnOnOffDialog::OwnVTable()
{
    return &ts2_cTSWinProcSelectTurnOnOffDialog_vftable;
}
inline const void *cTSWinProcSelectTurnOnOffDialog::OwnGridVTable()
{
    return &ts2_cTSWinProcSelectTurnOnOffDialog_grid_vftable;
}
inline const void *cTSWinProcSelectTurnOnOffDialog::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcSelectTurnOnOffDialog_msgtarget_vftable;
}
inline const void *cTSWinProcTurnOnOffDialogThumbnail::OwnVTable()
{
    return &ts2_cTSWinProcTurnOnOffDialogThumbnail_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcDeferredWidgets.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcSelectTurnOnOffDialogAdapters {
    using Self = cTSWinProcSelectTurnOnOffDialog;
    using GridCell = cTSWinProcGrid::GridCell;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall PopulateCell(Self *self, void *, GridCell *cell, uint32_t index);
    static bool __fastcall CreateCell(Self *self, void *, ifaces::cIGZWin *window, GridCell *cell);
    static bool __fastcall OnGridCommand(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message);
    static bool __fastcall Run(Self *self, void *, int32_t current, const Self::Taken *taken);
    static bool __fastcall LoadWindow(Self *self, void *, cIGZScriptableControlSet **controls);
};

struct cTSWinProcTurnOnOffDialogThumbnailAdapters {
    using Self = cTSWinProcTurnOnOffDialogThumbnail;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetAttraction(Self *self, void *, int32_t attraction);
    static void __fastcall SetSelected(Self *self, void *, bool selected);
};
