#pragma once
#include <cstddef>
#include <cstdint>
#include <list>

#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinCombo.h"
#include "ui/cIGZWinTextEdit.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"        // cGZRect
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"

class cIGZFont;

// cGZWinCombo: dropdown combo box control combining a child cGZWinTextEdit with a modal cGZWinListBox popup,
// RVAs 1.18.0.187. Created by cGZWinCombo::Create (0x92f716, COM class 0x0000059b) and cGZWinFileBrowser (0x9626fc).
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xe56fa8, 179 slots: cGZWin's 173 plus 6 of its own, slots 173..178),
// cIGZWinCombo at +0xf8 (vtable 0xe57278, 51 slots). Size 0x160 (deleting destructor frees 0x160 bytes).
class cGZWinCombo : public cGZWin, public cIGZWinCombo {
public:
    static constexpr uint32_t kVTable = 0xe56fa8;      // cGZWin face (+0)
    static constexpr uint32_t kComboVTable = 0xe57278; // cIGZWinCombo face (+0xf8)
    static constexpr uint32_t kSize = 0x160;
    static constexpr uint32_t kClassID = cIGZWinCombo::kClassID;

    static constexpr uint32_t kTextEditId = 0x53430d98;
    static constexpr uint32_t kDropListId = 0x53430d99;
    static constexpr uint32_t kDefaultFontId = 0x68963c4c;
    static constexpr uint32_t kArrowImageId = 0x68963ed8;
    static constexpr uint32_t kDefaultBackColorId = 0xa8963fb2;
    static constexpr uint32_t kDefaultArrowColorId = 0x28963f93;
    static constexpr uint32_t kColorIdOutline = 0xa8963fad;
    static constexpr uint32_t kColorIdDisabledText = 0x08963fb9;
    static constexpr uint32_t kColorIdSelectedText = 0x28963fbc;
    static constexpr uint32_t kColorIdHighlight = 0x88963fb4;

    static constexpr uint32_t kFlagAutoSizeDropWidth = 0x1;
    static constexpr uint32_t kNotifySelectionChanged = 0xe8711255;

    static constexpr uint32_t kColorCount = 6;
    static constexpr uint32_t kUnsetColor = 0xdeadbeef;

    // One entry in mItems (0x24 bytes: 0x20-byte cRZString + 4-byte item data).
    struct ComboItem {
        cRZString text;
        uint32_t data = 0;

        ComboItem() = default;
        ComboItem(const cIGZString &src, uint32_t itemData) : text(src), data(itemData) {}
        ComboItem(const ComboItem &other) : text(other.text), data(other.data) {}
        ComboItem &operator=(const ComboItem &other)
        {
            text.mString = other.text.mString;
            data = other.data;
            return *this;
        }
    };

    static const void *OwnVTable();
    static const void *OwnComboVTable();

    // 0x92f716: COM class 0x0000059b factory (returns primary +0 face).
    static cGZWinCombo *__cdecl Create();

    explicit cGZWinCombo(bool editable = true); // 0x9565cb
    ~cGZWinCombo() noexcept override;           // 0x9566b0 (deleting: slot 170, 0x9566ea)
    cGZWinCombo(const cGZWinCombo &) = delete;
    cGZWinCombo &operator=(const cGZWinCombo &) = delete;

    // cIGZUnknown, shared by both faces (compiler emits +0xf8 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x956da8 (thunk 0x956de2)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded 0x15e520; thunk 0x5c51e5)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619; thunk 0x5c6ab7)

    // cGZWin overrides (+0).
    bool DoMessage(cGZMessage *message) override;                                    // 3, 0x956738
    bool Activate() override;                                                        // 4, 0x956b72
    bool Teardown() override;                                                        // 5, 0x95747c
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // 64, 0x956efb
    uint32_t SetFlag(uint32_t mask, uint32_t value) override;                        // 83, 0x9571c4
    bool Draw() override;                                                            // 101, 0x9567fd
    void SetNativeBackgroundColor(uint32_t color) override;                          // 119, 0x957195
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;                       // 151, 0x95677c
    bool OnKeyUp(uint32_t key, uint32_t modifiers) override;                         // 152 (folded 0x93755f)
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override;                  // 155, 0x9567f0

    // cGZWinCombo's own virtual slots on the +0 face (slots 173..178).
    virtual cIGZWinTextEdit *GetTextEditChild();               // 173, 0x957a3a
    virtual bool CreateTextEdit();                             // 174, 0x9574b2
    virtual ComboItem *GetElementPtr(int32_t index);           // 175, 0x957a06
    virtual bool LayoutChildren(int32_t width, int32_t height); // 176, 0x957a6d
    virtual bool OpenDropList();                               // 177, 0x957628
    virtual bool NotifySelectionChanged();                     // 178, 0x957ae8

    // cIGZWinCombo (+0xf8, 51 slots).
    cIGZWin *GetWindow() override { return static_cast<cGZWin *>(this); }            // 3 (folded 0x5b8509)
    cIGZWinTextEdit *GetTextEdit() override { return GetOrCreateTextEdit(); }        // 4 (folded 0x2b5b00)
    cIGZWinTextEdit *GetOrCreateTextEdit() override;                                 // 5, 0x956b29
    void SetComboFlagBits(uint32_t mask) override;                                   // 6, 0x95724c
    void SetComboFlags(uint32_t flags) override;                                     // 7, 0x957264
    void ClearComboFlagBits(uint32_t mask) override;                                 // 8, 0x956721
    bool IsComboFlagSet(uint32_t mask) override { return (mComboFlags & mask) != 0; } // 9 (folded 0x938824)
    uint32_t GetComboFlags() override { return mComboFlags; }                        // 10 (folded 0x147a30)
    void SetFontObject(cIGZUnknown *font) override;                                  // 11, 0x95727f
    bool GetFont(uint32_t *font) override;                                           // 12, 0x956994
    bool SetFont(uint32_t font) override;                                            // 13, 0x9572d9
    bool SetColorRGB(uint32_t index, uint32_t rgb) override;                         // 14, 0x956fc7
    bool GetColorRGB(uint32_t index, uint32_t *rgb) override;                        // 15, 0x9568b5
    bool ResetColorRGB(uint32_t index) override;                                     // 16, 0x95670c
    bool IsEditable() override { return mEditable; }                                 // 17 (folded 0x78e3d0)
    bool SetEditable(bool editable) override;                                        // 18, 0x957159
    bool RemoveElementAt(int32_t index) override;                                    // 19, 0x956e3a
    bool RemoveElement(const cIGZString *text) override;                             // 20, 0x956e0b
    bool RemoveElements(int32_t startIndex, uint32_t count) override;                // 21, 0x956e94
    void ClearElements() override;                                                   // 22, 0x956ded
    bool AddElement(const cIGZString *text, int32_t position, uint32_t data) override; // 23, 0x956cfd
    bool SetInitialSelection(int32_t index, bool notify) override;                   // 24, 0x957352
    bool GetSelection(int32_t *outIndex, cIGZString *outText) override;              // 25, 0x956ab0
    int32_t GetInitialSelection() override { return mSelection; }                    // 26 (folded 0x149cf0)
    bool GetElementWithData(int32_t index, cIGZString *outText, uint32_t *outData) override; // 27, 0x956af3
    bool GetElement(int32_t index, cIGZString *text) override;                       // 28, 0x956aca
    bool FindElement(int32_t *outIndex, const cIGZString *text) override;            // 29, 0x956a0c
    bool FindElementByData(int32_t *outIndex, uint32_t data) override;               // 30, 0x9569e0
    bool GetElementCount(int32_t *outCount) override;                                // 31 (folded 0x95692a)
    bool SetArrowImage(cIGZLegacyImage *image, const int32_t *rect) override;        // 32, 0x957058
    bool GetArrowImage(cIGZLegacyImage **image, int32_t *rect) override;             // 33, 0x9568d4
    bool SetArrowColor(uint32_t color) override;                                     // 34, 0x957137
    bool GetArrowColor(uint32_t *color) override;                                    // 35, 0x956919
    bool SetButtonGutter(uint32_t gutter) override;                                  // 36, 0x956f93
    bool GetButtonGutter(int8_t *gutter) override;                                   // 37, 0x9568a7
    bool SetGutters(int32_t x, int32_t y) override;                                  // 38, 0x95740f
    bool GetGutters(int8_t *x, int8_t *y) override;                                  // 39, 0x956b5b
    bool GetSizeLimits(cGZRect *outLimits) override;                                 // 40, 0x956a4e
    bool SetColor(uint32_t index, uint32_t color) override;                          // 41, 0x9572b0
    bool GetColor(uint32_t index, uint32_t *color) override;                         // 42, 0x956966
    uint32_t GetColorNative(uint32_t index) override;                                // 43, 0x956949
    bool ResetColor(uint32_t index) override;                                        // 44 (=slot 16, 0x95670c)
    bool SetHighlightColor(uint32_t color) override;                                 // 45, 0x957324
    bool GetHighlightColor(uint32_t *color) override;                                // 46, 0x9569aa
    bool SetAlpha(float alpha) override;                                             // 47, 0x957335
    bool GetAlpha(float *alpha) override;                                            // 48, 0x9569bb
    bool SetOutlineColor(uint32_t color) override;                                   // 49, 0x957148
    bool GetOutlineColor(uint32_t *color) override;                                  // 50, 0x956938

    // Fields after cIGZWinCombo vptr (+0xf8).
    uint32_t mComboFlags;           // +0x0fc
    std::list<ComboItem> mItems;    // +0x100 (8 bytes; 36-byte ComboItem payload per list node)
    int32_t mSelection;             // +0x108
    bool mDropDownOpen;             // +0x10c
    int32_t mElementCount;          // +0x110
    uint32_t mFontId;               // +0x114
    cRZAutoRefCount<cIGZFont> mFont; // +0x118
    uint32_t mColors[kColorCount];  // +0x11c (0 normal, 1 disabled, 2 hilited, 3 highlight+alpha, 4 outline, 5 arrow)
    bool mEditable;                 // +0x134
    cIGZLegacyImage *mArrowImage;   // +0x138 (manual AddRef/Release)
    int32_t mArrowSrcX;             // +0x13c
    int32_t mArrowSrcY;             // +0x140
    int32_t mArrowWidth;            // +0x144
    int32_t mArrowHeight;           // +0x148
    int32_t mArrowDrawX;            // +0x14c
    int32_t mArrowDrawY;            // +0x150
    int32_t mArrowFrameX;           // +0x154
    int8_t mButtonGutter;           // +0x158
    int8_t mGutterX;                // +0x159
    int8_t mGutterY;                // +0x15a
    bool mDropWidthDirty;           // +0x15b
    int32_t mMaxItemWidth;          // +0x15c
};

static_assert(sizeof(cGZWinCombo::ComboItem) == 0x24, "cGZWinCombo::ComboItem layout");
static_assert(sizeof(cGZWinCombo) == cGZWinCombo::kSize, "cGZWinCombo size");
static_assert(offsetof(cGZWinCombo, mComboFlags) == 0x0fc, "cGZWinCombo::mComboFlags");
static_assert(offsetof(cGZWinCombo, mItems) == 0x100, "cGZWinCombo::mItems");
static_assert(offsetof(cGZWinCombo, mSelection) == 0x108, "cGZWinCombo::mSelection");
static_assert(offsetof(cGZWinCombo, mDropDownOpen) == 0x10c, "cGZWinCombo::mDropDownOpen");
static_assert(offsetof(cGZWinCombo, mElementCount) == 0x110, "cGZWinCombo::mElementCount");
static_assert(offsetof(cGZWinCombo, mFontId) == 0x114, "cGZWinCombo::mFontId");
static_assert(offsetof(cGZWinCombo, mFont) == 0x118, "cGZWinCombo::mFont");
static_assert(offsetof(cGZWinCombo, mColors) == 0x11c, "cGZWinCombo::mColors");
static_assert(offsetof(cGZWinCombo, mEditable) == 0x134, "cGZWinCombo::mEditable");
static_assert(offsetof(cGZWinCombo, mArrowImage) == 0x138, "cGZWinCombo::mArrowImage");
static_assert(offsetof(cGZWinCombo, mArrowSrcX) == 0x13c, "cGZWinCombo::mArrowSrcX");
static_assert(offsetof(cGZWinCombo, mArrowWidth) == 0x144, "cGZWinCombo::mArrowWidth");
static_assert(offsetof(cGZWinCombo, mArrowDrawX) == 0x14c, "cGZWinCombo::mArrowDrawX");
static_assert(offsetof(cGZWinCombo, mArrowFrameX) == 0x154, "cGZWinCombo::mArrowFrameX");
static_assert(offsetof(cGZWinCombo, mButtonGutter) == 0x158, "cGZWinCombo::mButtonGutter");
static_assert(offsetof(cGZWinCombo, mGutterX) == 0x159, "cGZWinCombo::mGutterX");
static_assert(offsetof(cGZWinCombo, mGutterY) == 0x15a, "cGZWinCombo::mGutterY");
static_assert(offsetof(cGZWinCombo, mDropWidthDirty) == 0x15b, "cGZWinCombo::mDropWidthDirty");
static_assert(offsetof(cGZWinCombo, mMaxItemWidth) == 0x15c, "cGZWinCombo::mMaxItemWidth");

struct cGZWinComboAdapters {
    static cGZWinCombo *__fastcall Construct(void *memory, void *, uint32_t editable);
};
