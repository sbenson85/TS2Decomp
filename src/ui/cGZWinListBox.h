#pragma once
#include <cstddef>
#include <cstdint>
#include <list>

#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinListBox.h"
#include "ui/cIGZWinScrollbar.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"        // cGZRect
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"

class cIGZFont;
class cRZStopwatch;

// cGZWinListBox: a scrollable text list box control (and combo-box drop list when mIsDrop is true), RVAs 1.18.0.187.
// Created by cGZWinListBox::Create (0x92f7c2, COM class 0x00000598), cGZWinCtrlMgr::CreateDefaultControl (0x94af1f),
// and cGZWinCombo::vf177 (0x957628).
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xe56b70, 190 slots: cGZWin's 173 plus 17 of its own, slots 173..189),
// cIGZWinListBox at +0xf8 (vtable 0xe56e6c, 72 slots). Size 0x190 (the deleting destructor frees 0x190 bytes).
class cGZWinListBox : public cGZWin, public cIGZWinListBox {
public:
    static constexpr uint32_t kVTable = 0xe56b70;        // cGZWin face (+0)
    static constexpr uint32_t kListBoxVTable = 0xe56e6c; // cIGZWinListBox face (+0xf8)
    static constexpr uint32_t kSize = 0x190;
    static constexpr uint32_t kClassId = cIGZWinListBox::kClassID;

    static constexpr uint32_t kVScrollId = 0x4377ea2c;
    static constexpr uint32_t kHScrollId = 0x4377ea2d;
    static constexpr uint32_t kDefaultFontId = 0x68963c4c;
    static constexpr uint32_t kDropFrameImageId = 0xe8963ee5;
    static constexpr uint32_t kDefaultBackColorId = 0x28963fa8;
    static constexpr uint32_t kColorIdOutlineTopLeft = 0xa8963fad;
    static constexpr uint32_t kColorIdOutlineBottomRight = 0x08963faf;
    static constexpr uint32_t kColorIdDisabledText = 0x08963fb9;
    static constexpr uint32_t kColorIdSelectedText = 0x28963fbc;
    static constexpr uint32_t kColorIdHighlight = 0x88963fb4;

    static constexpr uint32_t kNotifySelectionChanged = 0x08710e0f;
    static constexpr uint32_t kNotifyDoubleClick = 0x08710e10;

    static constexpr uint32_t kColorCount = 6;
    static constexpr uint32_t kUnsetColor = 0xdeadbeef;

    // One entry in mItems (0x24 bytes: 0x20-byte cRZString + 4-byte item data).
    struct ListBoxItem {
        cRZString text;
        uint32_t data = 0;

        ListBoxItem() = default;
        ListBoxItem(const ListBoxItem &other) : text(other.text), data(other.data) {}
        ListBoxItem &operator=(const ListBoxItem &other)
        {
            text.mString = other.text.mString;
            data = other.data;
            return *this;
        }
    };

    static const void *OwnVTable();
    static const void *OwnListBoxVTable();

    // 0x92f7c2: COM class 0x00000598 factory (returns primary +0 face).
    static cGZWinListBox *__cdecl Create();

    explicit cGZWinListBox(bool isDrop = false); // 0x953f2f
    ~cGZWinListBox() noexcept override;          // 0x95407c (deleting: slot 170, 0x9540d5)
    cGZWinListBox(const cGZWinListBox &) = delete;
    cGZWinListBox &operator=(const cGZWinListBox &) = delete;

    // cIGZUnknown, shared by both faces (compiler emits +0xf8 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x9555e8 (thunk 0x955622)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded 0x15e520; thunk 0x5c51e5)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619; thunk 0x5c6ab7)

    // cGZWin overrides (+0).
    bool Activate() override;                                                        // 4, 0x9550f9
    bool Teardown() override;                                                        // 5, 0x956213
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // 64, 0x955b8f
    uint32_t SetFlag(uint32_t mask, uint32_t value) override;                        // 83, 0x955c5f
    bool Draw() override;                                                            // 101, 0x954840
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;                       // 151, 0x9542c2
    bool OnKeyUp(uint32_t key, uint32_t modifiers) override;                         // 152, 0x9543d5
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override;                  // 155, 0x9543fc
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;                    // 157, 0x9546e3
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override;                  // 159, 0x954585

    // cGZWinListBox's own virtual slots on the +0 face (slots 173..189).
    virtual bool RemoveElementByString(const cRZString *text);             // 173, 0x9556fe
    virtual bool OnKeyCharJump(char ch);                                   // 174, 0x9542a1
    virtual void SetDropFrameImage(cIGZLegacyImage *image);                // 175, 0x955eec
    virtual bool GetElementText(int32_t index, cIGZString *out);           // 176, 0x95503d
    virtual bool FindElementIndex(int32_t *outIndex, const cRZString *text); // 177, 0x954e74
    virtual void UpdateLineMetrics();                                      // 178, 0x9541e1
    virtual ListBoxItem *GetElementPtr(int32_t index);                     // 179, 0x954dc4
    virtual bool InsertElementRaw(int32_t position, const ListBoxItem *item); // 180, 0x955293
    virtual void UpdateVScrollbarRange();                                  // 181, 0x956025
    virtual void LayoutVScrollbar();                                       // 182, 0x955f94
    virtual bool CreateScrollbars(bool vertical, bool horizontal);         // 183, 0x9540f7
    virtual void DestroyScrollbars(bool vertical, bool horizontal);        // 184, 0x955675
    virtual bool NotifySelectionChanged();                                 // 185, 0x9564c3
    virtual bool NotifyDoubleClick();                                      // 186, 0x956463
    virtual bool NotifyDropSelection(int32_t index);                       // 187, 0x956523
    virtual bool OnSelectionChanged();                                     // 188 (folded 0x5fc185)
    virtual bool OnDoubleClick();                                          // 189, 0x9565c3

    // cIGZWinListBox (+0xf8, 72 slots).
    void *GetWindow() override { return static_cast<cGZWin *>(this); }               // 3 (folded 0x5b8509)
    bool RemoveElements(int32_t startIndex, uint32_t count) override;                // 4, 0x955732
    bool RemoveElement(const cIGZString *text) override;                             // 5, 0x9556be
    void ClearElements() override;                                                   // 6, 0x95562d
    bool AddElement(const cIGZString *text, int32_t position, uint32_t data) override; // 7, 0x955307
    bool SetElement(const cIGZString *text, int32_t index, uint32_t data) override;  // 8, 0x9554c3
    bool SetElementText(const cIGZString *text, int32_t index) override;             // 9, 0x955443
    bool FitStep1() override;                                                        // 10, 0x955a2a
    bool SetInitialSelection(int32_t index, bool notify) override;                   // 11, 0x9560ca
    bool SelectByData(uint32_t data, bool notify) override;                          // 12, 0x956152
    int32_t GetInitialSelection() override { return mSelection; }                    // 13 (folded 0x1457d0)
    uint32_t GetSelectedData() override;                                             // 14, 0x954fd0
    void SortStep1() override;                                                       // 15, 0x9561c5
    bool IsSorted() override { return mIsSorted; }                                   // 16 (folded 0x2296b0)
    void SortStep2() override;                                                       // 17, 0x95628a
    void SetDrop(bool drop) override;                                                // 18, 0x955c55
    bool IsDrop() override;                                                          // 19, 0x954dc0
    void GetContentRect(cGZRect *outRect) override;                                  // 20, 0x955060
    bool SelectPrevious() override;                                                  // 21, 0x955577
    bool SelectNext() override;                                                      // 22, 0x95554e
    bool ScrollToTop() override;                                                     // 23, 0x955b72
    bool ScrollToBottom() override;                                                  // 24, 0x955b0b
    bool PageUp() override;                                                          // 25, 0x955ad9
    bool PageDown() override;                                                        // 26, 0x955aa0
    bool IsLineVisible(int32_t line) override;                                       // 27, 0x955427
    void SetLineVisible(int32_t line) override;                                      // 28, 0x95559d
    bool SelectByFirstChar(char ch) override;                                        // 29, 0x955b2f
    void SetLineOnTop(int32_t line) override;                                        // 30, 0x955de3
    int32_t GetElementCount() override { return mElementCount; }                     // 31 (folded 0x24bde0)
    int32_t GetLineHeight() override { return mLineHeight; }                         // 32 (folded 0x1674b0)
    int32_t GetVisibleLineCount() override { return mVisibleLines; }                 // 33 (folded 0x147800)
    int32_t GetTopLine() override { return mTopLine; }                               // 34 (folded 0x1694c0)
    int32_t HitTestLine(int32_t x, int32_t y, bool clamp) override;                  // 35, 0x954ef6
    bool SetScrollbars(bool vertical, bool horizontal) override;                     // 36, 0x95428e
    bool GetScrollbars(int8_t *vertical, int8_t *horizontal) override;               // 37, 0x9541ca
    void SetBackgroundImage(cIGZLegacyImage *image) override;                        // 38, 0x955e45
    bool SetFont(uint32_t font) override;                                            // 39, 0x955d22
    bool GetFont(uint32_t *font) override;                                           // 40, 0x954e31
    void SetFontObject(cIGZUnknown *font) override;                                  // 41, 0x955cbd
    bool SetColor(uint32_t index, uint32_t color) override;                          // 42, 0x955cde
    bool GetColor(uint32_t index, uint32_t *color) override;                         // 43, 0x954dfe
    bool ResetColor(uint32_t index) override;                                        // 44, 0x954276
    void SetShowSelection(bool show) override;                                       // 45, 0x955d9a
    bool GetShowSelection() override;                                                // 46, 0x954e70
    void SetAlpha(float alpha) override;                                             // 47, 0x955da4
    bool FitStep2() override;                                                        // 48, 0x95586a
    bool FitStep3() override;                                                        // 49, 0x95598a
    bool GetElement(int32_t index, cIGZString *text, uint32_t *outData) override;    // 50, 0x955003
    bool FindElement(int32_t *outIndex, const cIGZString *text) override;            // 51, 0x954eb4
    void SetOutline(bool outline) override;                                          // 52, 0x955ed0 (eax-ignored: calls void cGZWin::Invalidate)
    bool IsOutline() override { return mOutline; }                                   // 53 (folded 0x954fb5)
    void SetSunken(bool sunken) override;                                            // 54, 0x955c39 (eax-ignored: calls void cGZWin::Invalidate)
    bool IsSunken() override;                                                        // 55, 0x954dbc
    bool SetScrollbarGutters(int32_t x, int32_t y) override;                         // 56, 0x95609b
    bool GetScrollbarGutters(int8_t *x, int8_t *y) override;                         // 57, 0x954fb9
    bool SetGutters(int32_t x, int32_t y) override;                                  // 58, 0x9561d5
    bool GetGutters(int8_t *x, int8_t *y) override;                                  // 59, 0x9550e2
    bool SetMinLineHeight(uint32_t height) override;                                 // 60, 0x955e6c
    bool SetVScrollImage(cIGZLegacyImage *image, const cGZRect *rect) override;      // 61, 0x955f19
    bool SetHScrollImage(cIGZLegacyImage *image, const cGZRect *rect) override       // 62 (folded 0x1474b0)
    {
        (void)image;
        (void)rect;
        return false;
    }
    bool SetPostNotifications(bool post) override;                                   // 63, 0x956204
    bool GetPostNotifications() override { return mPostNotifications; }              // 64 (folded 0x418a90)
    bool SetColorRGB(uint32_t index, uint32_t rgb) override;                         // 65, 0x955c07
    bool GetColorRGB(uint32_t index, uint32_t *rgb) override;                        // 66, 0x954d98
    bool ResetColorRGB(uint32_t index) override;                                     // 67 (=slot 44, 0x954276)
    void SetHighlightColor(uint32_t color) override;                                 // 68, 0x955d70
    bool GetHighlightColor(uint32_t *color) override;                                // 69, 0x954e47
    void SetOutlineColors(uint32_t first, uint32_t second) override;                 // 70, 0x955e95
    bool GetOutlineColors(uint32_t *first, uint32_t *second) override;               // 71, 0x954f6b

    // Non-virtual child-scrollbar lookup helpers.
    cIGZWinScrollbar *GetHScrollbar(); // 0x95655d
    cIGZWinScrollbar *GetVScrollbar(); // 0x956590

    std::list<ListBoxItem> mItems;     // +0x0fc (8 bytes)
    float mAlpha;                      // +0x104
    cRZAutoRefCount<cIGZFont> mFont;   // +0x108
    uint32_t mFontId;                  // +0x10c
    uint32_t mColors[kColorCount];     // +0x110..+0x127 (0:text, 1:disabled, 2:selected, 3:highlight, 4:outline1, 5:outline2)
    int32_t mSelection;                // +0x128
    int32_t mVisibleLines;             // +0x12c
    int32_t mTopLine;                  // +0x130
    int32_t mLineHeight;               // +0x134
    int32_t mMinLineHeight;            // +0x138
    bool mIsSorted;                    // +0x13c
    bool mOutline;                     // +0x13d
    bool mSunken;                      // +0x13e
    bool mIsDrop;                      // +0x13f
    bool mFitHeight;                   // +0x140
    bool mFitWidth;                    // +0x141
    cIGZLegacyImage *mDropFrameImage;  // +0x144
    cIGZLegacyImage *mBackgroundImage; // +0x148
    bool mDoubleClickPending;          // +0x14c
    int32_t mLastClickedLine;          // +0x150
    int8_t mScrollbarGutterX;          // +0x154
    int8_t mScrollbarGutterY;          // +0x155
    int8_t mGutterX;                   // +0x156
    int8_t mGutterY;                   // +0x157
    bool mVScrollbar;                  // +0x158
    bool mHScrollbar;                  // +0x159
    bool mShowSelection;               // +0x15a
    cIGZLegacyImage *mVScrollImage;    // +0x15c
    cIGZLegacyImage *mHScrollImage;    // +0x160
    cGZRect mVScrollImageRect;         // +0x164
    cGZRect mHScrollImageRect;         // +0x174
    cRZStopwatch *mDoubleClickTimer;   // +0x184
    bool mPostNotifications;           // +0x188
    bool mVScrollCaptured;             // +0x189
    int32_t mElementCount;             // +0x18c
};

static_assert(sizeof(cGZWinListBox::ListBoxItem) == 0x24, "ListBoxItem size");
static_assert(sizeof(cGZWinListBox) == cGZWinListBox::kSize, "cGZWinListBox size");
static_assert(offsetof(cGZWinListBox, mItems) == 0x0fc, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mAlpha) == 0x104, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mFont) == 0x108, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mFontId) == 0x10c, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mColors) == 0x110, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mSelection) == 0x128, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mVisibleLines) == 0x12c, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mTopLine) == 0x130, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mLineHeight) == 0x134, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mMinLineHeight) == 0x138, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mIsSorted) == 0x13c, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mOutline) == 0x13d, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mSunken) == 0x13e, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mIsDrop) == 0x13f, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mFitHeight) == 0x140, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mFitWidth) == 0x141, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mDropFrameImage) == 0x144, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mBackgroundImage) == 0x148, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mDoubleClickPending) == 0x14c, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mLastClickedLine) == 0x150, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mScrollbarGutterX) == 0x154, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mScrollbarGutterY) == 0x155, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mGutterX) == 0x156, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mGutterY) == 0x157, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mVScrollbar) == 0x158, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mHScrollbar) == 0x159, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mShowSelection) == 0x15a, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mVScrollImage) == 0x15c, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mHScrollImage) == 0x160, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mVScrollImageRect) == 0x164, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mHScrollImageRect) == 0x174, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mDoubleClickTimer) == 0x184, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mPostNotifications) == 0x188, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mVScrollCaptured) == 0x189, "cGZWinListBox layout");
static_assert(offsetof(cGZWinListBox, mElementCount) == 0x18c, "cGZWinListBox layout");

extern "C" const uint8_t cGZWinListBox_Constructor;

struct cGZWinListBoxAdapters {
    static cGZWinListBox *__fastcall Construct(void *memory, void *, uint32_t isDrop); // 0x953f2f
    static void __fastcall UpdateLineMetrics(cGZWinListBox *self, void *);             // 0x9541e1
};
