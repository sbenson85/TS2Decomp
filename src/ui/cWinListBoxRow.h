#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "game/owned.h"
#include "gz/cGZWin.h"
#include "rz/cRZString.h"

class cIGZBuffer;
class cIGZFont;

// cWinListBoxRow: a single row inside cTSWinListBox (RVAs 1.18.0.187).
// Single face: cGZWin at +0 (vtable 0xe88ae8, 173 slots), size 0x130.
// Constructed directly by cTSWinListBox (0xb67ea0, 0xb680f0); no COM factory.
class cWinListBoxRow : public cGZWin {
public:
    static constexpr uint32_t kVTable = 0xe88ae8;
    static constexpr uint32_t kSize = 0x130;
    static const void *OwnVTable();

    // Parent notification messages posted by OnMouseDown (0xb68d00) and OnMouseDownR (0xb68d30).
    static constexpr uint32_t kMsgRowClick = 0x7d850941u;
    static constexpr uint32_t kClickLeft = 0x3d850945u;
    static constexpr uint32_t kClickRight = 0x9d91ee6du;

    // Buffer lock flags used by Draw (0xb68f00).
    static constexpr uint32_t kLockFill = 0x8001u;
    static constexpr uint32_t kLockBlt = 0x8010u;

    // Text alignment values stored in Cell::mAlignment.
    static constexpr uint32_t kAlignLeft = 0u;
    static constexpr uint32_t kAlignRight = 1u;
    static constexpr uint32_t kAlignCenter = 2u;

    // A single column cell in the row (0x68 bytes; default ctor 0xb67280, copy ctor 0xb67150, dtor 0xb675e0).
    struct Cell {
        Cell();                                // 0xb67280
        Cell(const Cell &other);               // 0xb67150
        Cell &operator=(const Cell &) = delete;
        ~Cell() noexcept;                      // 0xb675e0: releases mImage if non-null, then destroys both strings

        cRZString mText;           // +0x00 clipped display text (0x20 bytes)
        cRZString mUnidentified20; // +0x20 full unclipped text (used for re-clipping on resize and default sorting)
        cIGZBuffer *mImage;        // +0x40 counted cell icon/image buffer (null for text cells)
        uint32_t mUnidentified44;  // +0x44 per-cell user/sort data passed to custom sort comparators
        bool mFourStateImage;      // +0x48 true when mImage is a 4-frame horizontal strip indexed by GetVisualState()
        cIGZFont *mFont;           // +0x4c uncounted font used when mImage is null
        uint32_t mColumnWidth;     // +0x50 width of this column in pixels
        uint32_t mTextColors[4];   // +0x54 0x00rrggbb text colours indexed by visual state (0..3)
        uint32_t mAlignment;       // +0x64 kAlignLeft (0), kAlignRight (1), or kAlignCenter (2)
    };

    explicit cWinListBoxRow(uint32_t rowParam); // 0xb670a0
    ~cWinListBoxRow() noexcept override;        // 0xb675c0 (deleting: slot 170, 0xb67a90)
    cWinListBoxRow(const cWinListBoxRow &) = delete;
    cWinListBoxRow &operator=(const cWinListBoxRow &) = delete;

    // Non-virtual helper (0xb69610): returns 3 if mDisabled, else 1 if mSelected, else 2 if mHovered, else 0.
    uint32_t GetVisualState() const;

    // Non-virtual row/cell helpers called by cTSWinListBox (defined in src/ui/cTSWinListBox.cpp).
    bool AddTextCell(const cIGZString *text, uint32_t cellData, cIGZFont *font, uint32_t alignment, uint32_t colWidth,
                     const uint32_t *textColors);                                                    // 0xb67b60
    bool AddImageCell(cIGZBuffer *image, uint32_t cellData, uint32_t alignment, uint32_t colWidth,
                      bool fourStateImage);                                                          // 0xb67d20
    uint32_t GetCellCount() const;                                                                   // 0xb693b0
    bool GetCellText(uint32_t column, cIGZString *outText) const;                                    // 0xb69640
    bool GetCellImage(uint32_t column, cIGZBuffer **outImage) const;                                 // 0xb69490
    bool GetCellData(uint32_t column, uint32_t *outData) const;                                      // 0xb69690
    bool SetCellText(uint32_t column, const cIGZString *text);                                       // 0xb6a620
    bool SetCellImage(uint32_t column, cIGZBuffer *image);                                           // 0xb6a2c0
    bool SetCellData(uint32_t column, uint32_t data);                                                // 0xb6a810
    bool SetColumnWidth(uint32_t column, uint32_t width);                                            // 0xb69c10
    void SetSelected(bool selected);                                                                 // 0xb6a3c0
    bool IsSelected() const;                                                                         // 0xb69580
    void SetEnabled(bool enabled);                                                                   // 0xb6a2a0
    void SetTextColors(const uint32_t *colors);                                                      // 0xb69f70
    void SetSelectedBgColor(uint32_t color, bool enabled);                                           // 0xb6a400
    void SetHoverBgColor(uint32_t color, bool enabled);                                              // 0xb69ed0
    void SetNormalBgColor(uint32_t color, bool enabled);                                             // 0xb69f10
    void SetDisabledBgColor(uint32_t color, bool enabled);                                           // 0xb69e90
    uint32_t GetRowKey() const { return mRowKey; }                                                  // 0x1cc660 (folded)

    // Clip `text` to fit `maxWidth` using `font` and the ellipsis string from cIGZWinCtrlMgr (0xb687f0).
    static cRZString __stdcall ClipCellText(cIGZFont *font, const cRZString &text, uint32_t maxWidth);

    // cGZWin overrides (+0).
    bool Activate() override;                                                     // slot 4, 0xb69700
    bool Teardown() override;                                                     // slot 5, 0xb6aaa0
    bool Draw() override;                                                         // slot 101, 0xb68f00
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;                    // slot 151, 0xb68ce0
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override;               // slot 155, 0xb68d00
    bool OnMouseDownR(int32_t x, int32_t y, uint32_t keys) override;              // slot 156, 0xb68d30
    bool OnMouseWheel(int32_t x, int32_t y, uint32_t keys, int32_t delta) override; // slot 160, 0xb68dd0
    bool OnMouseEnter(uint32_t keys) override;                                    // slot 162, 0xb68d60
    bool OnMouseExit(uint32_t keys) override;                                     // slot 163, 0xb68d80

    // Fields past cGZWin (+0..+0xf7).
    std::vector<Cell> mCells;        // +0xf8 columns in left-to-right order
    bool mSelected;                  // +0x104 state 1
    bool mHovered;                   // +0x105 state 2 (toggled by OnMouseEnter/OnMouseExit)
    bool mDisabled;                  // +0x106 state 3 (highest priority)
    bool mDrawSelectedBg;            // +0x107 fill with GetNativeBackgroundColor() when mSelected
    bool mDrawHoveredBg;             // +0x108 fill with mHoverBgColor when mHovered
    bool mDrawNormalBg;              // +0x109 inset top/bottom by 1 px and fill with mNormalBgColor when not otherwise filled
    bool mDrawDisabledBg;            // +0x10a fill with mDisabledBgColor when mDisabled
    uint32_t mHoverBgColor;          // +0x10c 0xffrrggbb (default 0xff000000)
    uint32_t mDisabledBgColor;       // +0x110 0xffrrggbb (default 0xff000000)
    uint32_t mNormalBgColor;         // +0x114 0xffrrggbb (default 0xff000000)
    // The widths of the cells so far: AddTextCell (0xb67b60) and AddImageCell (0xb67d20) add to it, and refuse a cell
    // that would go past the row.
    uint32_t mCellsWidth;            // +0x118
    // The list box's key of the row (GetRowKey).
    uint32_t mRowKey;                // +0x11c
    // Unused: set to 0xff000000 by 0xb670a0 and read by none of the class's 35 functions; each cell keeps text colours
    // of its own.
    uint32_t mUnidentifiedColors[4]; // +0x120
};

static_assert(sizeof(cWinListBoxRow::Cell) == 0x68, "cWinListBoxRow::Cell is 0x68 bytes");
static_assert(offsetof(cWinListBoxRow::Cell, mText) == 0x00, "Cell::mText");
static_assert(offsetof(cWinListBoxRow::Cell, mUnidentified20) == 0x20, "Cell::mUnidentified20");
static_assert(offsetof(cWinListBoxRow::Cell, mImage) == 0x40, "Cell::mImage");
static_assert(offsetof(cWinListBoxRow::Cell, mFourStateImage) == 0x48, "Cell::mFourStateImage");
static_assert(offsetof(cWinListBoxRow::Cell, mFont) == 0x4c, "Cell::mFont");
static_assert(offsetof(cWinListBoxRow::Cell, mColumnWidth) == 0x50, "Cell::mColumnWidth");
static_assert(offsetof(cWinListBoxRow::Cell, mTextColors) == 0x54, "Cell::mTextColors");
static_assert(offsetof(cWinListBoxRow::Cell, mAlignment) == 0x64, "Cell::mAlignment");

static_assert(offsetof(cWinListBoxRow, mCells) == 0xf8, "cWinListBoxRow::mCells");
static_assert(offsetof(cWinListBoxRow, mSelected) == 0x104, "cWinListBoxRow::mSelected");
static_assert(offsetof(cWinListBoxRow, mHovered) == 0x105, "cWinListBoxRow::mHovered");
static_assert(offsetof(cWinListBoxRow, mDisabled) == 0x106, "cWinListBoxRow::mDisabled");
static_assert(offsetof(cWinListBoxRow, mDrawSelectedBg) == 0x107, "cWinListBoxRow::mDrawSelectedBg");
static_assert(offsetof(cWinListBoxRow, mDrawHoveredBg) == 0x108, "cWinListBoxRow::mDrawHoveredBg");
static_assert(offsetof(cWinListBoxRow, mDrawNormalBg) == 0x109, "cWinListBoxRow::mDrawNormalBg");
static_assert(offsetof(cWinListBoxRow, mDrawDisabledBg) == 0x10a, "cWinListBoxRow::mDrawDisabledBg");
static_assert(offsetof(cWinListBoxRow, mHoverBgColor) == 0x10c, "cWinListBoxRow::mHoverBgColor");
static_assert(offsetof(cWinListBoxRow, mDisabledBgColor) == 0x110, "cWinListBoxRow::mDisabledBgColor");
static_assert(offsetof(cWinListBoxRow, mNormalBgColor) == 0x114, "cWinListBoxRow::mNormalBgColor");
static_assert(offsetof(cWinListBoxRow, mCellsWidth) == 0x118, "cWinListBoxRow::mCellsWidth");
static_assert(offsetof(cWinListBoxRow, mRowKey) == 0x11c, "cWinListBoxRow::mRowKey");
static_assert(offsetof(cWinListBoxRow, mUnidentifiedColors) == 0x120, "cWinListBoxRow::mUnidentifiedColors");
static_assert(sizeof(cWinListBoxRow) == cWinListBoxRow::kSize, "cWinListBoxRow is 0x130 bytes");

extern "C" const OwnedVTable ts2_cWinListBoxRow_vftable;
inline const void *cWinListBoxRow::OwnVTable() { return &ts2_cWinListBoxRow_vftable; }
