#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

#include "game/owned.h"
#include "gz/cGZWin.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinScrollbar2.h"
#include "gz/cRZAutoRefCount.h"

class cIGZBuffer;
class cIGZFont;
class cIGZLegacyImage;
class cIGZString;
class cWinListBoxRow;

// Interface for cTSWinListBox (IID 0xac17ce2e, 63 slots, +0 face; original vtable 0xe88730).
class cITSWinListBox : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xac17ce2e;

    // Custom sort comparator callback stored in SortCriterion::mCompare.
    // Returns < 0 if row A precedes row B, > 0 if row B precedes row A, 0 if equal.
    using SortCompareFn = int8_t(__cdecl *)(uint32_t cellDataA, uint32_t cellDataB, uint32_t rowKeyA, uint32_t rowKeyB,
                                            bool ascending);

    virtual cIGZWin *AsIGZWin() = 0;                                                                   // 3 (folded 0x1c04e0)
    virtual bool SetVisibleRowCount(uint32_t count) = 0;                                               // 4 (0xb6a9e0)
    virtual bool SetRowHeight(uint32_t height) = 0;                                                    // 5 (0xb6a3b0)
    virtual bool SetFont(cIGZFont *font) = 0;                                                          // 6 (0xb6a160)
    virtual bool SetTransparentBackground(bool transparent) = 0;                                       // 7 (0xb6a800)
    virtual void SetBackgroundImage(cIGZBuffer *image, bool tiled) = 0;                                // 8 (0xb69f30)
    virtual void SetHorizontalMargin(int32_t margin) = 0;                                              // 9 (0xb6a740)
    virtual void SetVerticalMargin(int32_t margin) = 0;                                                // 10 (0xb6a780)
    virtual uint32_t GetVisibleRowCount() = 0;                                                         // 11 (folded 0x5ccb00)
    virtual uint32_t GetRowHeight() = 0;                                                               // 12 (folded 0x6f6de0)
    virtual bool AddColumn(uint32_t width) = 0;                                                        // 13 (0xb67ac0)
    virtual uint32_t GetColumnCount() = 0;                                                             // 14 (0xb69370)
    virtual void ClearColumns() = 0;                                                                   // 15 (0xb69840)
    virtual bool SetColumnWidth(uint32_t column, uint32_t width) = 0;                                  // 16 (0xb6a040)
    virtual uint32_t GetColumnWidth(uint32_t column) = 0;                                              // 17 (0xb69380)
    virtual bool SetColumnAlignment(uint32_t column, uint32_t alignment) = 0;                          // 18 (0xb6a010)
    virtual uint32_t GetRowCount() = 0;                                                                // 19 (0xb69530)
    virtual bool AddImageRow(cIGZBuffer *image, uint32_t cellData, uint32_t rowKey,
                             bool fourStateImage) = 0;                                                 // 20 (0xb680f0)
    virtual bool AddTextRowWithColors(const cIGZString *text, const uint32_t *textColors,
                                      cIGZFont *font, uint32_t cellData, uint32_t rowKey) = 0;         // 21 (0xb67ea0)
    virtual bool AddTextRow(const cIGZString *text, cIGZFont *font, uint32_t cellData,
                            uint32_t rowKey) = 0;                                                      // 22 (0xb67e70)
    virtual bool AddImageCell(uint32_t rowIndex, cIGZBuffer *image, uint32_t cellData,
                              bool fourStateImage) = 0;                                                // 23 (0xb68480)
    virtual bool AddTextCellWithColors(uint32_t rowIndex, const cIGZString *text,
                                       const uint32_t *textColors, cIGZFont *font,
                                       uint32_t cellData) = 0;                                         // 24 (0xb68360)
    virtual bool AddTextCell(uint32_t rowIndex, const cIGZString *text, cIGZFont *font,
                             uint32_t cellData) = 0;                                                   // 25 (0xb68330)
    virtual bool ClearRows(bool sendSelectionMessage) = 0;                                             // 26 (0xb69860)
    virtual bool RemoveRow(uint32_t rowIndex) = 0;                                                     // 27 (0xb699b0)
    virtual bool SetRowEnabled(uint32_t rowIndex, bool enabled) = 0;                                   // 28 (0xb6a380)
    virtual bool SetRowTextColors(uint32_t rowIndex, const uint32_t *colors) = 0;                      // 29 (0xb6a350)
    virtual bool GetRowKey(uint32_t rowIndex, uint32_t *outKey) = 0;                                   // 30 (0xb69540)
    virtual bool FindRowByKey(uint32_t rowKey, uint32_t *outRowIndex) = 0;                             // 31 (0xb694e0)
    virtual bool GetCellText(uint32_t rowIndex, uint32_t column, cIGZString *outText) = 0;             // 32 (0xb69410)
    virtual bool GetCellImage(uint32_t rowIndex, uint32_t column, cIGZBuffer **outImage) = 0;          // 33 (0xb693d0)
    virtual bool GetCellData(uint32_t rowIndex, uint32_t column, uint32_t *outData) = 0;               // 34 (0xb69450)
    virtual bool SetCellText(uint32_t rowIndex, uint32_t column, const cIGZString *text) = 0;          // 35 (0xb6a200)
    virtual bool SetCellImage(uint32_t rowIndex, uint32_t column, cIGZBuffer *image) = 0;              // 36 (0xb6a1c0)
    virtual bool SetCellData(uint32_t rowIndex, uint32_t column, uint32_t data) = 0;                   // 37 (0xb6a250)
    virtual void SetMultiSelect(bool enabled, bool requiresModifier) = 0;                              // 38 (0xb6a330)
    virtual void SetMaxSelections(uint32_t maxSelections) = 0;                                         // 39 (folded 0x1e4da0)
    virtual uint32_t GetMaxSelections() = 0;                                                           // 40 (folded 0x1dff80)
    virtual bool SelectRow(int32_t rowIndex, bool selected, bool sendMessage, bool playSound) = 0;     // 41 (0xb6a430)
    virtual bool IsSelectionEmpty() = 0;                                                               // 42 (0xb69760)
    virtual int32_t GetFirstSelectedRow() = 0;                                                         // 43 (0xb69590)
    virtual uint32_t GetFirstSelectedRowKey() = 0;                                                     // 44 (0xb695b0)
    virtual void ClearSelection() = 0;                                                                 // 45 (0xb68640)
    virtual void GetSelectedRows(std::vector<int32_t> &outRows) = 0;                                   // 46 (0xb695e0)
    virtual void SetDefaultTextColor(uint32_t state, uint32_t color) = 0;                              // 47 (0xb6a1a0)
    virtual void SetSelectedBgColor(uint32_t color, bool enabled) = 0;                                 // 48 (0xb6a3e0)
    virtual void SetHoverBgColor(uint32_t color, bool enabled) = 0;                                    // 49 (0xb69eb0)
    virtual void SetNormalBgColor(uint32_t color, bool enabled) = 0;                                   // 50 (0xb69ef0)
    virtual void SetDisabledBgColor(uint32_t color, bool enabled) = 0;                                 // 51 (0xb69e70)
    virtual void SetScrollbar(bool autoShow, bool alwaysShow, cIGZLegacyImage *arrowsImage,
                              cIGZLegacyImage *containerImage, cIGZLegacyImage *thumbImage,
                              int32_t padding) = 0;                                                    // 52 (0xb6a850)
    virtual bool ScrollUp() = 0;                                                                       // 53 (0xb69db0)
    virtual bool ScrollDown() = 0;                                                                     // 54 (0xb69cd0)
    virtual bool CanScrollUp() = 0;                                                                    // 55 (0xb68630)
    virtual bool CanScrollDown() = 0;                                                                  // 56 (0xb68600)
    virtual bool ScrollToRow(uint32_t rowIndex) = 0;                                                   // 57 (0xb69d50)
    virtual void SetTopRow(uint32_t topRow) = 0;                                                       // 58 (0xb6a7b0)
    virtual uint32_t GetTopRow() = 0;                                                                  // 59 (folded 0x6f6dd0)
    virtual void ClearSortCriteria() = 0;                                                              // 60 (0xb68690)
    virtual void Sort() = 0;                                                                           // 61 (0xb6aae0)
    virtual void AddSortCriterion(uint32_t column, bool ascending, SortCompareFn compareFn) = 0;       // 62 (0xb68590)
};

// cTSWinListBox: multi-column list box window (CLSID 0xac17ce2a; RVAs 1.18.0.187).
// Faces (RTTI order): cITSWinListBox at +0 (vtable 0xe88730, 63 slots), cGZWin at +4 (vtable 0xe88830, 173 slots).
// Size 0x1a4. Created only via COM factory 0xb689b0 (registered by cTSUICOMDirector).
class cTSWinListBox : public cITSWinListBox, public cGZWin {
public:
    static constexpr uint32_t kClassId = 0xac17ce2a;
    static constexpr uint32_t kVTable = 0xe88730;
    static constexpr uint32_t kWinVTable = 0xe88830;
    static constexpr uint32_t kSize = 0x1a4;

    static constexpr uint32_t kScrollbarClassId = 0x4b42da5d;
    static constexpr uint32_t kScrollbarWindowId = 0x8d2c138;
    static constexpr uint32_t kMsgScrollbarValueChanged = 0x4b42dcc7;
    static constexpr uint32_t kMsgRowClick = 0x7d850941;
    static constexpr uint32_t kClickLeft = 0x3d850945;
    static constexpr uint32_t kClickRight = 0x9d91ee6d;
    static constexpr uint32_t kClickDouble = 0x6952da1b;
    static constexpr uint32_t kNotifyLeftClick = 0x4948b334;
    static constexpr uint32_t kNotifyRightClick = 0x4948b338;
    static constexpr uint32_t kNotifyDoubleClick = 0x2952d9d6;
    static constexpr uint32_t kNotifySelectionChanged = 0x1949781a;
    static constexpr uint32_t kNotifyScrollChanged = 0x4948b32d;
    static constexpr uint32_t kDefaultFontId = 0x68963c4c;
    static constexpr uint32_t kEllipsisStringId = 0x5377be31;
    static constexpr uint32_t kLockFill = 0x8001;
    static constexpr uint32_t kLockBlt = 0x8010;

    struct ColumnInfo {
        uint32_t mWidth = 0;
        uint32_t mAlignment = 0;
    };

    struct SortCriterion {
        uint32_t mColumn = 0;
        bool mAscending = false;
        SortCompareFn mCompare = nullptr;
    };

    // Row ordering functor used by std::sort in SortRows (0xb67770).
    struct RowComparator {
        std::vector<SortCriterion> mCriteria;
        bool operator()(const cRZAutoRefCount<cWinListBoxRow> &a, const cRZAutoRefCount<cWinListBoxRow> &b) const;
    };

    static const void *OwnFaceVTable();
    static const void *OwnVTable();

    static cITSWinListBox *__cdecl Create(); // 0xb689b0: COM factory

    cTSWinListBox();                    // 0xb66da0
    ~cTSWinListBox() noexcept override; // 0xb67420 (deleting: face +4 slot 170, 0xb67a60, thunk 0xb67a4e)
    cTSWinListBox(const cTSWinListBox &) = delete;
    cTSWinListBox &operator=(const cTSWinListBox &) = delete;

    // cIGZUnknown, shared by both faces (compiler emits +4 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0xb697c0 (thunk 0xb697f5)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded 0x15e520)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619)

    // cITSWinListBox (+0 face).
    cIGZWin *AsIGZWin() override { return static_cast<cGZWin *>(this); } // 3 (folded 0x1c04e0)
    bool SetVisibleRowCount(uint32_t count) override;                    // 4, 0xb6a9e0
    bool SetRowHeight(uint32_t height) override;                         // 5, 0xb6a3b0
    bool SetFont(cIGZFont *font) override;                               // 6, 0xb6a160
    bool SetTransparentBackground(bool transparent) override;            // 7, 0xb6a800
    void SetBackgroundImage(cIGZBuffer *image, bool tiled) override;     // 8, 0xb69f30
    void SetHorizontalMargin(int32_t margin) override;                   // 9, 0xb6a740
    void SetVerticalMargin(int32_t margin) override;                     // 10, 0xb6a780
    uint32_t GetVisibleRowCount() override { return mVisibleRowCount; }  // 11 (folded 0x5ccb00)
    uint32_t GetRowHeight() override { return mRowHeight; }              // 12 (folded 0x6f6de0)
    bool AddColumn(uint32_t width) override;                             // 13, 0xb67ac0
    uint32_t GetColumnCount() override;                                  // 14, 0xb69370
    void ClearColumns() override;                                        // 15, 0xb69840
    bool SetColumnWidth(uint32_t column, uint32_t width) override;       // 16, 0xb6a040
    uint32_t GetColumnWidth(uint32_t column) override;                   // 17, 0xb69380
    bool SetColumnAlignment(uint32_t column, uint32_t alignment) override; // 18, 0xb6a010
    uint32_t GetRowCount() override;                                     // 19, 0xb69530
    bool AddImageRow(cIGZBuffer *image, uint32_t cellData, uint32_t rowKey,
                     bool fourStateImage) override;                      // 20, 0xb680f0
    bool AddTextRowWithColors(const cIGZString *text, const uint32_t *textColors,
                              cIGZFont *font, uint32_t cellData, uint32_t rowKey) override; // 21, 0xb67ea0
    bool AddTextRow(const cIGZString *text, cIGZFont *font, uint32_t cellData,
                    uint32_t rowKey) override;                           // 22, 0xb67e70
    bool AddImageCell(uint32_t rowIndex, cIGZBuffer *image, uint32_t cellData,
                      bool fourStateImage) override;                     // 23, 0xb68480
    bool AddTextCellWithColors(uint32_t rowIndex, const cIGZString *text,
                               const uint32_t *textColors, cIGZFont *font,
                               uint32_t cellData) override;              // 24, 0xb68360
    bool AddTextCell(uint32_t rowIndex, const cIGZString *text, cIGZFont *font,
                     uint32_t cellData) override;                        // 25, 0xb68330
    bool ClearRows(bool sendSelectionMessage) override;                  // 26, 0xb69860
    bool RemoveRow(uint32_t rowIndex) override;                          // 27, 0xb699b0
    bool SetRowEnabled(uint32_t rowIndex, bool enabled) override;        // 28, 0xb6a380
    bool SetRowTextColors(uint32_t rowIndex, const uint32_t *colors) override; // 29, 0xb6a350
    bool GetRowKey(uint32_t rowIndex, uint32_t *outKey) override;        // 30, 0xb69540
    bool FindRowByKey(uint32_t rowKey, uint32_t *outRowIndex) override;  // 31, 0xb694e0
    bool GetCellText(uint32_t rowIndex, uint32_t column, cIGZString *outText) override;    // 32, 0xb69410
    bool GetCellImage(uint32_t rowIndex, uint32_t column, cIGZBuffer **outImage) override; // 33, 0xb693d0
    bool GetCellData(uint32_t rowIndex, uint32_t column, uint32_t *outData) override;      // 34, 0xb69450
    bool SetCellText(uint32_t rowIndex, uint32_t column, const cIGZString *text) override; // 35, 0xb6a200
    bool SetCellImage(uint32_t rowIndex, uint32_t column, cIGZBuffer *image) override;     // 36, 0xb6a1c0
    bool SetCellData(uint32_t rowIndex, uint32_t column, uint32_t data) override;          // 37, 0xb6a250
    void SetMultiSelect(bool enabled, bool requiresModifier) override;   // 38, 0xb6a330
    void SetMaxSelections(uint32_t maxSelections) override { mMaxSelections = maxSelections; } // 39 (folded 0x1e4da0)
    uint32_t GetMaxSelections() override { return mMaxSelections; }      // 40 (folded 0x1dff80)
    bool SelectRow(int32_t rowIndex, bool selected, bool sendMessage, bool playSound) override; // 41, 0xb6a430
    bool IsSelectionEmpty() override;                                    // 42, 0xb69760
    int32_t GetFirstSelectedRow() override;                              // 43, 0xb69590
    uint32_t GetFirstSelectedRowKey() override;                          // 44, 0xb695b0
    void ClearSelection() override;                                      // 45, 0xb68640
    void GetSelectedRows(std::vector<int32_t> &outRows) override;        // 46, 0xb695e0
    void SetDefaultTextColor(uint32_t state, uint32_t color) override;   // 47, 0xb6a1a0
    void SetSelectedBgColor(uint32_t color, bool enabled) override;      // 48, 0xb6a3e0
    void SetHoverBgColor(uint32_t color, bool enabled) override;         // 49, 0xb69eb0
    void SetNormalBgColor(uint32_t color, bool enabled) override;        // 50, 0xb69ef0
    void SetDisabledBgColor(uint32_t color, bool enabled) override;      // 51, 0xb69e70
    void SetScrollbar(bool autoShow, bool alwaysShow, cIGZLegacyImage *arrowsImage,
                      cIGZLegacyImage *containerImage, cIGZLegacyImage *thumbImage,
                      int32_t padding) override;                         // 52, 0xb6a850
    bool ScrollUp() override;                                            // 53, 0xb69db0
    bool ScrollDown() override;                                          // 54, 0xb69cd0
    bool CanScrollUp() override;                                         // 55, 0xb68630
    bool CanScrollDown() override;                                       // 56, 0xb68600
    bool ScrollToRow(uint32_t rowIndex) override;                        // 57, 0xb69d50
    void SetTopRow(uint32_t topRow) override;                            // 58, 0xb6a7b0
    uint32_t GetTopRow() override { return mTopRow; }                    // 59 (folded 0x6f6dd0)
    void ClearSortCriteria() override;                                   // 60, 0xb68690
    void Sort() override;                                                // 61, 0xb6aae0
    void AddSortCriterion(uint32_t column, bool ascending, SortCompareFn compareFn) override; // 62, 0xb68590

    // cGZWin overrides (+4 face).
    bool DoMessage(cGZMessage *message) override;                                     // slot 3, 0xb686b0
    bool Activate() override;                                                         // slot 4, 0xb696e0
    bool Teardown() override;                                                         // slot 5, 0xb6aa00
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override;  // slot 64, 0xb69dd0
    bool Draw() override;                                                             // slot 101, 0xb68e00
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;                        // slot 151, 0xb68a20
    bool OnMouseWheel(int32_t x, int32_t y, uint32_t keys, int32_t delta) override;   // slot 160, 0xb68da0
    bool OnCommand(uint32_t, uint32_t) override { return true; }                      // slot 165 (folded 0x1477b0)

    // Internal helpers (0xb69720, 0xb69770, 0xb69800, 0xb69d10, 0xb6ab00, 0xb6adc0, 0xb6ae50).
    bool FindSelectedRow(int32_t rowIndex, int32_t **outSlot);                        // 0xb69720
    void PlayListBoxSound(const char *soundName);                                     // 0xb69770
    void UpdateWindowHeight();                                                        // 0xb69800
    void SetTopRowAndSync(uint32_t topRow);                                           // 0xb69d10
    void SortRows();                                                                  // 0xb6ab00
    void LayoutVisibleRows();                                                         // 0xb6adc0
    void UpdateScrollbar();                                                           // 0xb6ae50

    // Fields past cGZWin (+0x04..+0xfb).
    std::vector<cRZAutoRefCount<cWinListBoxRow>> mRows;       // +0xfc
    std::vector<ColumnInfo> mColumns;                         // +0x108
    cRZAutoRefCount<cIGZWinScrollbar2> mScrollbar;            // +0x114
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarContainerImage; // +0x118
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarArrowsImage;   // +0x11c
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarThumbImage;    // +0x120
    int32_t mScrollbarPadding;                                // +0x124
    uint32_t mVisibleRowCount;                                // +0x128
    uint32_t mTopRow;                                         // +0x12c
    uint32_t mRowHeight;                                      // +0x130
    bool mMultiSelect;                                        // +0x134
    uint32_t mMaxSelections;                                  // +0x138
    std::vector<int32_t> mSelectedRows;                       // +0x13c
    bool mMultiSelectRequiresModifier;                        // +0x148
    bool mEnableAutoScrollbar;                                // +0x149
    bool mAlwaysShowScrollbar;                                // +0x14a
    bool mTransparentBg;                                      // +0x14b
    cIGZFont *mDefaultFont;                                   // +0x14c uncounted
    cRZAutoRefCount<cIGZBuffer> mBackgroundImage;             // +0x150
    bool mBackgroundImageTiled;                               // +0x154
    int32_t mHorizontalMargin;                                // +0x158
    int32_t mVerticalMargin;                                  // +0x15c
    bool mUseSelectedBgColor;                                 // +0x160
    uint32_t mSelectedBgColor;                                // +0x164
    bool mUseHoverBgColor;                                    // +0x168
    bool mUseNormalBgColor;                                   // +0x169
    bool mUseDisabledBgColor;                                 // +0x16a
    uint32_t mHoverBgColor;                                   // +0x16c
    uint32_t mDisabledBgColor;                                // +0x170
    uint32_t mNormalBgColor;                                  // +0x174
    uint32_t mDefaultTextColors[4];                           // +0x178
    bool mLayoutDirty;                                        // +0x188
    std::vector<SortCriterion> mSortCriteria;                 // +0x18c
    bool mSortDirty;                                          // +0x198
    std::map<uint32_t, uint32_t> mKeyToRowIndex;              // +0x19c
};

static_assert(sizeof(cTSWinListBox::ColumnInfo) == 8, "cTSWinListBox::ColumnInfo is 8 bytes");
static_assert(sizeof(cTSWinListBox::SortCriterion) == 12, "cTSWinListBox::SortCriterion is 12 bytes");
static_assert(offsetof(cTSWinListBox, mRows) == 0xfc, "cTSWinListBox::mRows");
static_assert(offsetof(cTSWinListBox, mColumns) == 0x108, "cTSWinListBox::mColumns");
static_assert(offsetof(cTSWinListBox, mScrollbar) == 0x114, "cTSWinListBox::mScrollbar");
static_assert(offsetof(cTSWinListBox, mScrollbarContainerImage) == 0x118, "cTSWinListBox::mScrollbarContainerImage");
static_assert(offsetof(cTSWinListBox, mScrollbarArrowsImage) == 0x11c, "cTSWinListBox::mScrollbarArrowsImage");
static_assert(offsetof(cTSWinListBox, mScrollbarThumbImage) == 0x120, "cTSWinListBox::mScrollbarThumbImage");
static_assert(offsetof(cTSWinListBox, mScrollbarPadding) == 0x124, "cTSWinListBox::mScrollbarPadding");
static_assert(offsetof(cTSWinListBox, mVisibleRowCount) == 0x128, "cTSWinListBox::mVisibleRowCount");
static_assert(offsetof(cTSWinListBox, mTopRow) == 0x12c, "cTSWinListBox::mTopRow");
static_assert(offsetof(cTSWinListBox, mRowHeight) == 0x130, "cTSWinListBox::mRowHeight");
static_assert(offsetof(cTSWinListBox, mMultiSelect) == 0x134, "cTSWinListBox::mMultiSelect");
static_assert(offsetof(cTSWinListBox, mMaxSelections) == 0x138, "cTSWinListBox::mMaxSelections");
static_assert(offsetof(cTSWinListBox, mSelectedRows) == 0x13c, "cTSWinListBox::mSelectedRows");
static_assert(offsetof(cTSWinListBox, mMultiSelectRequiresModifier) == 0x148, "cTSWinListBox::mMultiSelectRequiresModifier");
static_assert(offsetof(cTSWinListBox, mEnableAutoScrollbar) == 0x149, "cTSWinListBox::mEnableAutoScrollbar");
static_assert(offsetof(cTSWinListBox, mAlwaysShowScrollbar) == 0x14a, "cTSWinListBox::mAlwaysShowScrollbar");
static_assert(offsetof(cTSWinListBox, mTransparentBg) == 0x14b, "cTSWinListBox::mTransparentBg");
static_assert(offsetof(cTSWinListBox, mDefaultFont) == 0x14c, "cTSWinListBox::mDefaultFont");
static_assert(offsetof(cTSWinListBox, mBackgroundImage) == 0x150, "cTSWinListBox::mBackgroundImage");
static_assert(offsetof(cTSWinListBox, mBackgroundImageTiled) == 0x154, "cTSWinListBox::mBackgroundImageTiled");
static_assert(offsetof(cTSWinListBox, mHorizontalMargin) == 0x158, "cTSWinListBox::mHorizontalMargin");
static_assert(offsetof(cTSWinListBox, mVerticalMargin) == 0x15c, "cTSWinListBox::mVerticalMargin");
static_assert(offsetof(cTSWinListBox, mUseSelectedBgColor) == 0x160, "cTSWinListBox::mUseSelectedBgColor");
static_assert(offsetof(cTSWinListBox, mSelectedBgColor) == 0x164, "cTSWinListBox::mSelectedBgColor");
static_assert(offsetof(cTSWinListBox, mUseHoverBgColor) == 0x168, "cTSWinListBox::mUseHoverBgColor");
static_assert(offsetof(cTSWinListBox, mUseNormalBgColor) == 0x169, "cTSWinListBox::mUseNormalBgColor");
static_assert(offsetof(cTSWinListBox, mUseDisabledBgColor) == 0x16a, "cTSWinListBox::mUseDisabledBgColor");
static_assert(offsetof(cTSWinListBox, mHoverBgColor) == 0x16c, "cTSWinListBox::mHoverBgColor");
static_assert(offsetof(cTSWinListBox, mDisabledBgColor) == 0x170, "cTSWinListBox::mDisabledBgColor");
static_assert(offsetof(cTSWinListBox, mNormalBgColor) == 0x174, "cTSWinListBox::mNormalBgColor");
static_assert(offsetof(cTSWinListBox, mDefaultTextColors) == 0x178, "cTSWinListBox::mDefaultTextColors");
static_assert(offsetof(cTSWinListBox, mLayoutDirty) == 0x188, "cTSWinListBox::mLayoutDirty");
static_assert(offsetof(cTSWinListBox, mSortCriteria) == 0x18c, "cTSWinListBox::mSortCriteria");
static_assert(offsetof(cTSWinListBox, mSortDirty) == 0x198, "cTSWinListBox::mSortDirty");
static_assert(offsetof(cTSWinListBox, mKeyToRowIndex) == 0x19c, "cTSWinListBox::mKeyToRowIndex");
static_assert(sizeof(cTSWinListBox) == cTSWinListBox::kSize, "cTSWinListBox is 0x1a4 bytes");

extern "C" const OwnedVTable ts2_cTSWinListBox_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinListBox_vftable;
inline const void *cTSWinListBox::OwnFaceVTable() { return &ts2_cTSWinListBox_face_vftable; }
inline const void *cTSWinListBox::OwnVTable() { return &ts2_cTSWinListBox_vftable; }
