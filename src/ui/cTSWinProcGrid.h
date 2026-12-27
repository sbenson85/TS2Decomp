#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinScrollbar2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <unordered_map>
#include <vector>

namespace ifaces {
class cIGZWin;
class cIGZWinGen;
}

// cITSWinProcGrid (iid 0x2c69749d, 4 slots): face at +8 of cTSWinProcGrid (game vtable 0xdf6bc4).
class cITSWinProcGrid : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x2c69749d;

    virtual void UpdateLayout() = 0; // slot 3, 0x747151
};

// cTSWinProcGrid (0x160 bytes; RVAs 1.18.0.187): paged thumbnail-grid window procedure used as the
// base for ~40 catalog, inventory, clothing, neighborhood, and picker grids.
//   +0x00 cRZWinProc4 (vtable 0xdf6b08, 46 slots)
//   +0x08 cITSWinProcGrid (vtable 0xdf6bc4, 4 slots)
//   +0x0c cIGZMessageTarget (vtable 0xdf6bd8, 4 slots)
//
// Standalone shape: constructor, destructor body, deleting destructor (shared with cTSWinProcGrid2),
// all own virtual slot bodies, and non-virtual helpers called by derived grids are hooked to ours.
// QueryInterface (0x747105) stays hooked in rz/QueryInterfaces.cpp while our vtables carry our real
// QueryInterface override. Folded shared_vf_* bodies (0x7486ac ShowCell, 0x74704a HideCell) are
// implemented as virtual overrides and never hooked.
class cTSWinProcGrid : public cRZWinProc4, public cITSWinProcGrid, public cIGZMessageTarget {
public:
    static constexpr uint32_t kSize = 0x160;
    static constexpr uint32_t kOriginalVTable = 0xdf6b08;
    static constexpr uint32_t kOriginalGridVTable = 0xdf6bc4;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdf6bd8;
    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();

    // Window messages handled or posted by cTSWinProcGrid.
    static constexpr uint32_t kMsgScrollbarChanged = 0x4b42dcc7;
    static constexpr uint32_t kMsgItemSelected = 0x71671814;
    static constexpr uint32_t kMsgSelectionChanged = 0xd1118d30;
    static constexpr uint32_t kCommandGrid = 0x287259f6;

    // Default scrollbar art resource IDs (slots 42 / 43, group 0x499db772).
    static constexpr uint32_t kDefaultTrackImageId = 0xa9590230;
    static constexpr uint32_t kDefaultThumbImageId = 0xa9590235;
    static constexpr uint32_t kScrollbarImageGroup = 0x499db772;
    static constexpr uint32_t kBufferIid = 0x20732180;

    // Behaviour / layout flags stored in mFlags (+0xa8, default 0x2f1b).
    static constexpr uint32_t kFlagAllowHorizontalResizing = 0x0001;
    static constexpr uint32_t kFlagAllowVerticalResizing = 0x0002;
    static constexpr uint32_t kFlagVerticalScrollbar = 0x0004;
    static constexpr uint32_t kFlagResizeThumbArea = 0x0008;
    static constexpr uint32_t kFlagRowMajor = 0x0010;
    static constexpr uint32_t kFlagBottomToTop = 0x0020;
    static constexpr uint32_t kFlagReverseScrollbar = 0x0040;
    static constexpr uint32_t kFlagAlternateControls = 0x0080;
    static constexpr uint32_t kFlagHideDisabledNavButtons = 0x0100;
    static constexpr uint32_t kFlagHideDisabledScrollbar = 0x0200;
    static constexpr uint32_t kFlagHideDisabledExpandButton = 0x0400;
    static constexpr uint32_t kFlagSelectionSingle = 0x0800;
    static constexpr uint32_t kFlagSelectionMulti = 0x1000;
    static constexpr uint32_t kFlagSelectionMask = 0x1800;
    static constexpr uint32_t kFlagIgnoreKeyModsOnSelection = 0x2000;
    static constexpr uint32_t kFlagHideExpandButton = 0x4000;
    static constexpr uint32_t kDefaultFlags = 0x2f1b;

    // One thumbnail cell stored in mCells (+0x10): window + winproc pair (8 bytes, CRT vector).
    struct GridCell {
        cRZAutoRefCount<ifaces::cIGZWin> mWindow;  // +0
        cRZAutoRefCount<cIGZWinProc> mWinProc;     // +4
    };
    static_assert(sizeof(GridCell) == 8, "GridCell layout");

    struct MarginPair {
        int32_t first = 0;
        int32_t second = 0;
    };
    static_assert(sizeof(MarginPair) == 8, "MarginPair layout");

    cTSWinProcGrid();                    // 0x74644d
    ~cTSWinProcGrid() noexcept override; // 0x74668e (deleting dtor 0x601ed7)

    cTSWinProcGrid(const cTSWinProcGrid &) = delete;
    cTSWinProcGrid &operator=(const cTSWinProcGrid &) = delete;

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x747105 (hooked in rz/QueryInterfaces.cpp)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 overrides
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x746d79
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x74892f
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x748c31
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x748b8a

    // cTSWinProcGrid virtuals (slots 25..45)
    virtual uint32_t GetItemCount() { return 0; }                                              // slot 25 (folded 0x6c6b0)
    virtual void SetPage(uint32_t page);                                                       // slot 26, 0x7479f0
    virtual bool PopulateCell(GridCell *, uint32_t) { return true; }                           // slot 27 (folded 0x1477b0)
    virtual bool CreateCell(ifaces::cIGZWin *, GridCell *) { return false; }                   // slot 28 (folded 0x1474b0)
    virtual void DestroyCell(GridCell *cell);                                                  // slot 29, 0x746d50
    virtual void SetCellIndex(GridCell *cell, uint32_t index);                                 // slot 30, 0x747fb5
    virtual uint32_t GetItemIndex(uint32_t itemId) { return itemId; }                          // slot 31 (folded 0x147140)
    virtual bool IsValidItemId(uint32_t itemId);                                               // slot 32, 0x746c39
    virtual int32_t GetAvailableWidth();                                                       // slot 33, 0x746f3d
    virtual void ShowCell(GridCell *cell);                                                     // slot 34 (folded 0x7486ac; never hooked)
    virtual void HideCell(GridCell *cell);                                                     // slot 35 (folded 0x74704a; never hooked)
    virtual void PrevPage();                                                                   // slot 36, 0x7470d4
    virtual void NextPage();                                                                   // slot 37, 0x7470e3
    virtual void ResetAndRefresh(bool rebuildLayout);                                          // slot 38, 0x746819
    virtual bool OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message);         // slot 39, 0x748af4
    virtual bool OnItemSelected(ifaces::cIGZWin *window, const WindowMessage *message);        // slot 40, 0x748c8f
    virtual void OnSizeChanged() {}                                                            // slot 41 (folded 0x140fe0)
    virtual uint32_t GetScrollbarTrackImageId();                                               // slot 42, 0x74703e
    virtual uint32_t GetScrollbarThumbImageId();                                               // slot 43, 0x747044
    virtual void SetExpandButtonVisible(bool visible);                                         // slot 44, 0x7467e0
    virtual void SetExpanded(uint32_t expanded, bool savePreference);                          // slot 45, 0x747ecc

    // cITSWinProcGrid (+8 face)
    void UpdateLayout() override; // slot 3, 0x747151

    // cIGZMessageTarget (+12 face)
    bool DoMessage(cGZMessage *) override { return false; } // slot 3 (folded 0x18a7a0)

    // Non-virtual helpers (many called directly by derived cTSWinProcGrid classes).
    bool HasFlags(uint32_t mask, bool all) const;                                             // 0x7467f7
    uint32_t ComputeVisibleCellCount(uint32_t layoutMode);                                    // 0x746838
    void MeasureLayoutMargins(ifaces::cIGZWin *container, uint32_t thumbAreaId, uint32_t mode); // 0x74689f
    bool BindScrollbar(ifaces::cIGZWin *root, uint32_t controlId, uint32_t iid, void **out);  // 0x746af3
    static bool __cdecl IsAlternateToolbarMode();                                             // 0x746d19
    void UpdateExpandButton(bool canExpand);                                                  // 0x746e3d
    void ScrollToFirstSelected();                                                             // 0x746ebb
    void ScrollToItemId(uint32_t itemId);                                                     // 0x746ecd
    void ScrollToIndex(uint32_t index);                                                       // 0x746ee5
    uint32_t GetWindowId() const;                                                             // 0x746fa0
    uint32_t GetFirstSelectedIndex();                                                         // 0x746fb2
    uint32_t GetFirstSelectedId() const;                                                      // 0x746fc6
    uint32_t GetFirstSelectedCellIndex();                                                     // 0x746fdf
    uint8_t GetSelectionMode() const;                                                         // 0x746ff7
    bool AttachToWindow(ifaces::cIGZWinGen *window, uint32_t scriptId);                       // 0x74705f
    bool IsIndexVisible(uint32_t index) const;                                                // 0x74708e
    bool IsItemSelected(uint32_t itemId) const;                                               // 0x7470b8
    void SetFlags(uint32_t mask, bool value);                                                 // 0x747d0e
    void SetScrollbarOrientation(int32_t orientation);                                        // 0x747d75
    bool SetItemSelected(uint32_t itemId, bool selected, bool keepExisting, bool scrollIntoView); // 0x747d8b
    void SetSelectionMode(uint32_t mode);                                                     // 0x747e1c
    bool BindStandardControls();                                                              // 0x747fce
    bool BindAlternateControls();                                                             // 0x748347
    void ClearSelection();                                                                    // 0x7486c3
    void SyncCellSelection(const GridCell *cell);                                             // 0x7486e4
    void SyncAllCellSelections();                                                             // 0x748759
    void PruneInvalidSelections();                                                            // 0x748775

    // Members (exact 0x160-byte layout; all containers use CRT std::allocator).
    std::vector<GridCell> mCells;                              // +0x10 (12 bytes)
    uint32_t mExpanded = 0;                                    // +0x1c (0 collapsed, 1 expanded)
    uint32_t mCurrentPage = 0;                                 // +0x20
    uint32_t mVisibleCellCount = 0;                            // +0x24
    uint32_t mScrollStep = 0;                                  // +0x28 (0 => mVisibleCellCount)
    int32_t mCellWidth = 0;                                    // +0x2c (not written by original ctor)
    int32_t mCellHeight = 0;                                   // +0x30 (not written by original ctor)
    int32_t mThumbMarginX[2] = {5, 5};                         // +0x34 [0] collapsed, [1] expanded
    int32_t mThumbMarginY[2] = {5, 5};                         // +0x3c [0] collapsed, [1] expanded
    uint32_t mMaxCells[2] = {1, 2};                            // +0x44 [0] collapsed, [1] expanded
    uint32_t mRows[2] = {1, 2};                                // +0x4c [0] collapsed, [1] expanded
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                  // +0x54
    cRZAutoRefCount<ifaces::cIGZWin> mThumbArea[2];            // +0x58 (0x1006/0x2006 or 0x3306/0x5506)
    cRZAutoRefCount<ifaces::cIGZWin> mHeaderWin[2];            // +0x60 (0x1007/0x2007 or 0x3307/0x5507)
    cRZAutoRefCount<ifaces::cIGZWin> mContainerWin[2];         // +0x68 (0x1000/0x2000 or 0x3300/0x5500)
    cRZAutoRefCount<ifaces::cIGZWin> mCornerWin[2];            // +0x70 (0x100a/0x200a or 0x330a/0x550a)
    uint32_t mPreferredExpanded = 0;                           // +0x78
    std::unordered_map<uint32_t, bool> mActiveCommands;        // +0x7c (32 bytes; OnCommand re-entry guard)
    uint32_t mThumbnailScriptId = 0;                           // +0x9c
    std::set<uint32_t> mSelectedIds;                           // +0xa0 (8 bytes)
    uint32_t mFlags = kDefaultFlags;                           // +0xa8
    MarginPair mGridMargins[2];                                // +0xac (first=left, second=right margin)
    MarginPair mNavButtonOffsets[2];                           // +0xbc (first=prevLeft, second=right-nextLeft)
    MarginPair mExpandBtnOffsets[2];                           // +0xcc (first=right-expandLeft)
    MarginPair mHeaderOffsets[2];                              // +0xdc (first=right-headerLeft)
    MarginPair mGridOrigin[2];                                 // +0xec (first=x, second=y)
    MarginPair mScrollbarMargins[2];                           // +0xfc (first=left, second=right margin)
    MarginPair mCornerOffsets[2];                              // +0x10c (first=right-cornerLeft)
    cRZAutoRefCount<ifaces::cIGZWin> mPrevBtn[2];              // +0x11c (0x1004/0x2004 or 0x3304/0x5504)
    cRZAutoRefCount<ifaces::cIGZWin> mNextBtn[2];              // +0x124 (0x1005/0x2005 or 0x3305/0x5505)
    cRZAutoRefCount<ifaces::cIGZWin> mMidBgWin[2];             // +0x12c (0x1002/0x2002 or 0x3302/0x5502)
    cRZAutoRefCount<ifaces::cIGZWin> mLeftBgWin[2];            // +0x134 (0x1001/0x2001 or 0x3301/0x5501)
    cRZAutoRefCount<ifaces::cIGZWin> mRightBgWin[2];           // +0x13c (0x1003/0x2003 or 0x3303/0x5503)
    cRZAutoRefCount<ifaces::cIGZWin> mHeaderParent[2];         // +0x144 (saved parent while header is detached)
    cRZAutoRefCount<ifaces::cIGZWin> mExpandBtn[2];            // +0x14c (0x1009/0x2009 or 0x3309/0x5509)
    cRZAutoRefCount<ifaces::cIGZWin> mOverlayWin;              // +0x154 (0x4000)
    cRZAutoRefCount<cIGZWinScrollbar2> mScrollbar[2];          // +0x158 (0x1008/0x2008 or 0x3308/0x5508)
};

static_assert(sizeof(cTSWinProcGrid) == cTSWinProcGrid::kSize, "cTSWinProcGrid size");
static_assert(offsetof(cTSWinProcGrid, mCells) == 0x10, "layout");
static_assert(offsetof(cTSWinProcGrid, mExpanded) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcGrid, mCurrentPage) == 0x20, "layout");
static_assert(offsetof(cTSWinProcGrid, mThumbMarginX) == 0x34, "layout");
static_assert(offsetof(cTSWinProcGrid, mRows) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcGrid, mWindow) == 0x54, "layout");
static_assert(offsetof(cTSWinProcGrid, mPreferredExpanded) == 0x78, "layout");
static_assert(offsetof(cTSWinProcGrid, mActiveCommands) == 0x7c, "layout");
static_assert(offsetof(cTSWinProcGrid, mThumbnailScriptId) == 0x9c, "layout");
static_assert(offsetof(cTSWinProcGrid, mSelectedIds) == 0xa0, "layout");
static_assert(offsetof(cTSWinProcGrid, mFlags) == 0xa8, "layout");
static_assert(offsetof(cTSWinProcGrid, mGridMargins) == 0xac, "layout");
static_assert(offsetof(cTSWinProcGrid, mGridOrigin) == 0xec, "layout");
static_assert(offsetof(cTSWinProcGrid, mPrevBtn) == 0x11c, "layout");
static_assert(offsetof(cTSWinProcGrid, mHeaderParent) == 0x144, "layout");
static_assert(offsetof(cTSWinProcGrid, mOverlayWin) == 0x154, "layout");
static_assert(offsetof(cTSWinProcGrid, mScrollbar) == 0x158, "layout");

extern "C" const uint8_t cTSWinProcGrid_Constructor; // 0x74644d
extern "C" const uint8_t cTSWinProcGrid_Destructor;  // 0x74668e

extern "C" const OwnedVTable ts2_cTSWinProcGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGrid_msgtarget_vftable;
inline const void *cTSWinProcGrid::OwnVTable() { return &ts2_cTSWinProcGrid_vftable; }
inline const void *cTSWinProcGrid::OwnGridVTable() { return &ts2_cTSWinProcGrid_grid_vftable; }
inline const void *cTSWinProcGrid::OwnMsgTargetVTable() { return &ts2_cTSWinProcGrid_msgtarget_vftable; }

// Adapters for game RVAs (this in ecx: primary or +8 face, calling member qualified).
struct cTSWinProcGridAdapters {
    using Self = cTSWinProcGrid;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                                  // 0x601ed7
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);    // 0x746d79
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);       // 0x74892f
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);       // 0x748c31
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);           // 0x748b8a
    static void __fastcall SetPage(Self *self, void *, uint32_t page);                                               // 0x7479f0
    static void __fastcall DestroyCell(Self *self, void *, Self::GridCell *cell);                                    // 0x746d50
    static void __fastcall SetCellIndex(Self *self, void *, Self::GridCell *cell, uint32_t index);                   // 0x747fb5
    static bool __fastcall IsValidItemId(Self *self, void *, uint32_t itemId);                                       // 0x746c39
    static int32_t __fastcall GetAvailableWidth(Self *self);                                                         // 0x746f3d
    static void __fastcall PrevPage(Self *self);                                                                     // 0x7470d4
    static void __fastcall NextPage(Self *self);                                                                     // 0x7470e3
    static void __fastcall ResetAndRefresh(Self *self, void *, bool rebuildLayout);                                  // 0x746819
    static bool __fastcall OnGridCommand(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message); // 0x748af4
    static bool __fastcall OnItemSelected(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message); // 0x748c8f
    static uint32_t __fastcall GetScrollbarTrackImageId(Self *self);                                                 // 0x74703e
    static uint32_t __fastcall GetScrollbarThumbImageId(Self *self);                                                 // 0x747044
    static void __fastcall SetExpandButtonVisible(Self *self, void *, bool visible);                                 // 0x7467e0
    static void __fastcall SetExpanded(Self *self, void *, uint32_t expanded, bool savePreference);                  // 0x747ecc
    static void __fastcall UpdateLayout(cITSWinProcGrid *face);                                                      // 0x747151

    // Non-virtual helper adapters (for derived game-built grids calling them directly).
    static bool __fastcall HasFlags(Self *self, void *, uint32_t mask, bool all);                                    // 0x7467f7
    static uint32_t __fastcall ComputeVisibleCellCount(Self *self, void *, uint32_t layoutMode);                     // 0x746838
    static void __fastcall MeasureLayoutMargins(Self *self, void *, ifaces::cIGZWin *container, uint32_t thumbAreaId,
                                                uint32_t mode);                                                      // 0x74689f
    static bool __fastcall BindScrollbar(Self *self, void *, ifaces::cIGZWin *root, uint32_t controlId, uint32_t iid,
                                         void **out);                                                                // 0x746af3
    static void __fastcall UpdateExpandButton(Self *self, void *, bool canExpand);                                   // 0x746e3d
    static void __fastcall ScrollToFirstSelected(Self *self);                                                        // 0x746ebb
    static void __fastcall ScrollToItemId(Self *self, void *, uint32_t itemId);                                      // 0x746ecd
    static void __fastcall ScrollToIndex(Self *self, void *, uint32_t index);                                        // 0x746ee5
    static uint32_t __fastcall GetWindowId(Self *self);                                                              // 0x746fa0
    static uint32_t __fastcall GetFirstSelectedIndex(Self *self);                                                    // 0x746fb2
    static uint32_t __fastcall GetFirstSelectedId(Self *self);                                                       // 0x746fc6
    static uint32_t __fastcall GetFirstSelectedCellIndex(Self *self);                                                // 0x746fdf
    static uint8_t __fastcall GetSelectionMode(Self *self);                                                          // 0x746ff7
    static bool __fastcall AttachToWindow(Self *self, void *, ifaces::cIGZWinGen *window, uint32_t scriptId);        // 0x74705f
    static bool __fastcall IsIndexVisible(Self *self, void *, uint32_t index);                                       // 0x74708e
    static bool __fastcall IsItemSelected(Self *self, void *, uint32_t itemId);                                      // 0x7470b8
    static void __fastcall SetFlags(Self *self, void *, uint32_t mask, bool value);                                  // 0x747d0e
    static void __fastcall SetScrollbarOrientation(Self *self, void *, int32_t orientation);                         // 0x747d75
    static bool __fastcall SetItemSelected(Self *self, void *, uint32_t itemId, bool selected, bool keepExisting,
                                           bool scrollIntoView);                                                     // 0x747d8b
    static void __fastcall SetSelectionMode(Self *self, void *, uint32_t mode);                                      // 0x747e1c
    static bool __fastcall BindStandardControls(Self *self);                                                         // 0x747fce
    static bool __fastcall BindAlternateControls(Self *self);                                                        // 0x748347
    static void __fastcall ClearSelection(Self *self);                                                               // 0x7486c3
    static void __fastcall SyncCellSelection(Self *self, void *, const Self::GridCell *cell);                        // 0x7486e4
    static void __fastcall SyncAllCellSelections(Self *self);                                                        // 0x748759
    static void __fastcall PruneInvalidSelections(Self *self);                                                       // 0x748775
};
