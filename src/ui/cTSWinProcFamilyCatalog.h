#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZStopwatch.h"
#include "ui/cITSWinProcNeighborhoodSubPanel.h"
#include "ui/cTSWinProcFamilyDescription.h"
#include "ui/cTSWinProcFamilyThumbnail.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cITSWinProcFamilyCatalog (iid 0x0c8e6ac0, 6 slots): the +0x160 face of the family catalog.
class cITSWinProcFamilyCatalog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0c8e6ac0;

    virtual cITSWinProcNeighborhoodSubPanel *AsSubPanel() = 0; // slot 3
    // Slot 4: the family each refresh selects and goes to; kNoFamily: none.
    virtual void SetFamilyToSelect(uint32_t familyId) = 0;
    virtual void HideDescription() = 0; // slot 5
};

// cTSWinProcFamilyCatalog (0x1a8 bytes; RVAs 1.18.0.187): the neighbourhood view's grid of the families without a home,
// of the kind that fits the neighbourhood (students in a university, others elsewhere). The selected one goes to the
// tool that moves families into lots; one button removes it and its Sims for good.
//   +0x000 cRZWinProc4 (the game's vtable 0xddae7c, 46 slots)
//   +0x008 cITSWinProcGrid (0xddaf38, 4 slots)
//   +0x00c cIGZMessageTarget (0xddaf4c, 4 slots)
//   +0x160 cITSWinProcFamilyCatalog (0xddaf60, 6 slots)
//   +0x164 cITSWinProcNeighborhoodSubPanel (0xddaf7c, 8 slots)
//   +0x168 cIGZMessageTarget2 (0xddafa0, 4 slots; QueryInterface does not answer it)
class cTSWinProcFamilyCatalog : public cTSWinProcGrid,
                                public cITSWinProcFamilyCatalog,
                                public cITSWinProcNeighborhoodSubPanel,
                                public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x1a8;
    static constexpr uint32_t kOriginalVTable = 0xddae7c;
    static constexpr uint32_t kOriginalGridVTable = 0xddaf38;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xddaf4c;
    static constexpr uint32_t kOriginalFaceVTable = 0xddaf60;
    static constexpr uint32_t kOriginalPanelVTable = 0xddaf7c;
    static constexpr uint32_t kOriginalMsgTarget2VTable = 0xddafa0;

    static constexpr uint32_t kNoFamily = 0xffffffff;

    // The messages it listens to (mMessageIds).
    static constexpr uint32_t kMsgFamilyCreated = 0xa5; // data 1: the family
    static constexpr uint32_t kMsgFamiliesChanged = 0xa7;
    static constexpr uint32_t kMsgDescribeFamily = 0x8dc1ba3e; // data 1: the cell; data 2: the family

    static constexpr uint32_t kSizeChanged = 0x2c8eb4a0; // the command to the window in the grid window's user data
    static constexpr uint32_t kRemoveFamilyButton = 0xc;
    static constexpr uint32_t kTrackImage = 0xa9600365;
    static constexpr uint32_t kThumbImage = 0xa9600360;
    static constexpr uint32_t kDescriptionDelayMs = 500;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();
    static const void *OwnPanelVTable();
    static const void *OwnMsgTarget2VTable();

    cTSWinProcFamilyCatalog();                    // 0x5d6d22
    ~cTSWinProcFamilyCatalog() noexcept override; // 0x5d6f24 (deleting: 0x5d716e)
    cTSWinProcFamilyCatalog(const cTSWinProcFamilyCatalog &) = delete;
    cTSWinProcFamilyCatalog &operator=(const cTSWinProcFamilyCatalog &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5d7ace
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x5d8588: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x5d8e76: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x5d8cb8
    bool OnTick(ifaces::cIGZWin *window) override;                                // slot 24, 0x5d9067

    // cTSWinProcGrid
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mFamilyIds.size()); } // slot 25 (folded 0x5d7794)
    bool PopulateCell(GridCell *cell, uint32_t index) override;                           // slot 27, 0x5d8172
    bool CreateCell(ifaces::cIGZWin *window, GridCell *cell) override;                    // slot 28, 0x5d724d
    bool OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message) override;   // slot 39, 0x5d88c5
    void OnSizeChanged() override;                                                        // slot 41, 0x5d8f96
    uint32_t GetScrollbarTrackImageId() override { return kTrackImage; }                  // slot 42 (folded 0x5d77aa)
    uint32_t GetScrollbarThumbImageId() override { return kThumbImage; }                  // slot 43 (folded 0x5d77b0)

    // cITSWinProcFamilyCatalog
    cITSWinProcNeighborhoodSubPanel *AsSubPanel() override { return this; }            // slot 3, 0x5d722c
    void SetFamilyToSelect(uint32_t familyId) override { mFamilyToSelect = familyId; } // slot 4 (folded 0x458280)
    void HideDescription() override;                                                   // slot 5, 0x5d77bc

    // cITSWinProcNeighborhoodSubPanel
    void Refresh() override;                                               // slot 3, 0x5d7c5a: lists the families
    void SetWindow(ifaces::cIGZWin *window) override { mWindow = window; } // slot 4 (0x5d813a; eax-ignored: 0x749faa)
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }        // slot 5, 0x5d77a3
    void SetShown(bool shown) override;                                    // slot 6, 0x5d8229
    bool IsShown() override;                                               // slot 7, 0x5d77d0

    // cIGZMessageTarget (+0x00c, which does nothing) and cIGZMessageTarget2
    using cTSWinProcGrid::DoMessage;
    bool DoMessage(void *message) override; // slot 3, 0x5d735b

    // 0x5d7e6a: makes this family the selected one, for the cells or, with `scrollTo`, by going to its page. Always true.
    bool SelectFamily(uint32_t familyId, bool scrollTo);
    // 0x5d8395: shows the popup for this family over the grid: once the mouse has rested on the cell, or at once when
    // there is no such cell or the popup is `pinned`, that is stays for mPinnedMs without the mouse over it.
    void ShowDescription(uint32_t familyId, uint32_t cellIndex, bool pinned);

    std::vector<int16_t, GZServiceAllocator<int16_t>> mFamilyIds; // +0x16c
    MessageIdSet mMessageIds;                                     // +0x178
    uint32_t mFamilyToSelect = kNoFamily;                         // +0x180
    uint32_t mSelected = kNoFamily;                               // +0x184. DEVIATION(init): not set by 0x5d6d22
    cRZStopwatch mPinnedTime{};                                    // +0x188
    uint32_t mPinnedMs = 0;                                       // +0x1a0
    cRZAutoRefCount<cITSWinProcFamilyDescription> mDescription;   // +0x1a4: made when first shown

private:
    // The thumbnail in a cell; null for a cell without one.
    static cRZAutoRefCount<cITSWinProcFamilyThumbnail> ThumbnailOf(const GridCell &cell);
    void ListFamilies();
    void EnableRemoveButtons(bool enabled);
    void SelectInTool(uint32_t familyId);
    void PlaceDescription();
    void RemoveSelectedFamily();
};
static_assert(sizeof(cTSWinProcFamilyCatalog) == cTSWinProcFamilyCatalog::kSize, "size");
static_assert(offsetof(cTSWinProcFamilyCatalog, mFamilyIds) == 0x16c, "layout");
static_assert(offsetof(cTSWinProcFamilyCatalog, mMessageIds) == 0x178, "layout");
static_assert(offsetof(cTSWinProcFamilyCatalog, mFamilyToSelect) == 0x180, "layout");
static_assert(offsetof(cTSWinProcFamilyCatalog, mSelected) == 0x184, "layout");
static_assert(offsetof(cTSWinProcFamilyCatalog, mPinnedTime) == 0x188, "layout");
static_assert(offsetof(cTSWinProcFamilyCatalog, mPinnedMs) == 0x1a0, "layout");
static_assert(offsetof(cTSWinProcFamilyCatalog, mDescription) == 0x1a4, "layout");

extern "C" const uint8_t cTSWinProcFamilyCatalog_Constructor; // 0x5d6d22
extern "C" const uint8_t cTSWinProcFamilyCatalog_Destructor;  // 0x5d6f24

extern "C" const OwnedVTable ts2_cTSWinProcFamilyCatalog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFamilyCatalog_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFamilyCatalog_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFamilyCatalog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFamilyCatalog_panel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFamilyCatalog_msgtarget2_vftable;
inline const void *cTSWinProcFamilyCatalog::OwnVTable() { return &ts2_cTSWinProcFamilyCatalog_vftable; }
inline const void *cTSWinProcFamilyCatalog::OwnGridVTable() { return &ts2_cTSWinProcFamilyCatalog_grid_vftable; }
inline const void *cTSWinProcFamilyCatalog::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcFamilyCatalog_msgtarget_vftable;
}
inline const void *cTSWinProcFamilyCatalog::OwnFaceVTable() { return &ts2_cTSWinProcFamilyCatalog_face_vftable; }
inline const void *cTSWinProcFamilyCatalog::OwnPanelVTable() { return &ts2_cTSWinProcFamilyCatalog_panel_vftable; }
inline const void *cTSWinProcFamilyCatalog::OwnMsgTarget2VTable()
{
    return &ts2_cTSWinProcFamilyCatalog_msgtarget2_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcFamilyCatalog.cpp): each runs the member qualified.
struct cTSWinProcFamilyCatalogAdapters {
    using Self = cTSWinProcFamilyCatalog;
    using Panel = cITSWinProcNeighborhoodSubPanel;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnTick(Self *self, void *, ifaces::cIGZWin *window);
    static bool __fastcall PopulateCell(Self *self, void *, Self::GridCell *cell, uint32_t index);
    static bool __fastcall CreateCell(Self *self, void *, ifaces::cIGZWin *window, Self::GridCell *cell);
    static bool __fastcall OnGridCommand(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message);
    static void __fastcall OnSizeChanged(Self *self);
    static Panel *__fastcall AsSubPanel(cITSWinProcFamilyCatalog *face);
    static void __fastcall HideDescription(cITSWinProcFamilyCatalog *face);
    static void __fastcall Refresh(Panel *face);
    static ifaces::cIGZWin *__fastcall GetWindow(Panel *face);
    static void __fastcall SetShown(Panel *face, void *, bool shown);
    static bool __fastcall IsShown(Panel *face);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
    static bool __fastcall SelectFamily(Self *self, void *, uint32_t familyId, bool scrollTo);
    static void __fastcall ShowDescription(Self *self, void *, uint32_t familyId, uint32_t cellIndex, bool pinned);
};
