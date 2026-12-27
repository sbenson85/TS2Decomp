#pragma once
#include <cstddef>
#include <cstdint>

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"

// cGZWinText: the UI text label, a window drawing its caption, optionally wrapped, filled and framed (RVAs
// 1.18.0.187). The game creates labels from cGZWinCtrlMgr (0x94b7ae), the message box (0x952b74) and
// cGZWinFileBrowser.
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xe55cf4, 173 slots), cIGZWinText at +0xf8 (vtable 0xe55fac, 29 slots).
// Size 0x134 (the deleting destructor frees 0x134 bytes). The caption is cGZWin's (mCaption).
//
// Colours (mColor) are RGB words, kUnset when unset; cIGZWin slot 143 turns one into a draw colour, slot 144 back.
// Alignment (0..8): the horizontal text format is alignment / 3 (mFormat), the vertical placement alignment % 3 (top,
// centre, bottom).
class cGZWinText : public cGZWin, public cIGZWinText {
public:
    static constexpr uint32_t kVTable = 0xe55cf4;     // cGZWin face
    static constexpr uint32_t kTextVTable = 0xe55fac; // cIGZWinText face at +0xf8
    static constexpr uint32_t kSize = 0x134;
    static constexpr uint32_t kUnset = 0xdeadbeef;    // a colour not set yet
    static constexpr uint32_t kDefaultFont = 0x68963c4c; // the UI defaults' font id when the label names none
    static const void *OwnVTable();                   // ours, for both faces' pairing in the tests
    static const void *OwnTextVTable();

    cGZWinText();            // 0x949ed1
    // 0x949f68; the deleting form is slot 170 (0x949f97). Teardown, then the font is released. noexcept like the base's
    // (the cRZAutoRefCount member's destructor is noexcept(false)).
    ~cGZWinText() noexcept override;
    cGZWinText(const cGZWinText &) = delete;
    cGZWinText &operator=(const cGZWinText &) = delete;

    // cIGZUnknown, shared by both faces (the compiler emits the +0xf8 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x94a382 (thunk 0x94a3b0): cIGZWinText, else cGZWin's
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded, 0x15e520; thunk 0x5c51e5)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619; thunk 0x5c6ab7)

    // cGZWin overrides.
    bool DoMessage(cGZMessage *message) override;            // 3, 0x949ffd: mouse messages go to the parent
    bool Activate() override;                                // 4, 0x94a315: the default font when there is none
    bool Teardown() override;                                // 5, 0x94a784: the font is released
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // 64, 0x94a428
    bool SetCaption(const cIGZString *caption) override;     // 90, 0x94a4a0 (and face slot 4, thunk 0x94a4c1)
    bool Draw() override;                                    // 101, 0x94a0bb
    void SetNativeBackgroundColor(uint32_t native) override; // 119, 0x94a4cc: cGZWin's, then a redraw
    // 151 (shared 0x937545) and 152 (shared 0x93755f): the key goes on to the focus fallback window.
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;
    bool OnKeyUp(uint32_t key, uint32_t modifiers) override;

    // cIGZWinText (the face at +0xf8).
    cIGZWin *GetWindow() override { return this; }           // 3 (folded 0x5b8509)
    bool SizeToText(bool wrapToContent, bool splitLines) override; // 5, 0x94a064
    bool IsStyleSet(uint32_t mask) override { return (mTextStyle & mask) != 0; } // 6 (folded 0x9377ae)
    bool SetStyle(uint32_t mask, bool on) override;          // 7, 0x94a6ed
    bool SetColorRGB(uint32_t index, uint32_t rgb) override; // 8, 0x94a632
    bool SetColor(uint32_t index, uint32_t color) override;  // 9, 0x94a609
    bool SetTextColor(uint32_t color) override;              // 10, 0x94a5fb
    bool GetColorRGB(uint32_t index, uint32_t *rgb) override; // 11, 0x94a2d1
    bool GetColor(uint32_t index, uint32_t *color) override; // 12, 0x94a292
    bool GetTextColor(uint32_t *color) override;             // 13, 0x94a284
    bool ResetColor(uint32_t index) override;                // 14, 0x949fb9
    bool ResetTextColor() override;                          // 15, 0x949ff5
    bool SetFill(bool on) override;                          // 16, 0x94a492
    bool IsFilled() override;                                // 17, 0x94a37a
    bool SetFont(cIGZFont *font) override;                   // 18, 0x94a4e6
    bool SetFontID(uint32_t id) override;                    // 19, 0x94a576
    bool GetFontID(uint32_t *id) override;                   // 20, 0x94a23c
    bool SetAlignment(uint32_t alignment) override;          // 21, 0x94a3bb
    bool GetAlignment(uint32_t *alignment) override;         // 22, 0x94a22e
    bool SetMargins(int32_t x, int32_t y) override;          // 23, 0x94a5bd
    bool GetMargins(int8_t *x, int8_t *y) override;          // 24, 0x94a252
    bool SetExtra(int32_t a, int32_t b) override;            // 25, 0x94a6da
    bool GetExtra(int8_t *a, int8_t *b) override;            // 26, 0x94a2fe
    uint32_t SetFrame(bool on, uint32_t color) override;     // 27, 0x94a5db
    uint32_t *GetFrame(uint8_t *on, uint32_t *color) override; // 28, 0x94a269

    // cGZWin's members of the same names (the face's take other arguments).
    using cGZWin::GetAlignment;
    using cGZWin::SetStyle;

    void Layout();                                           // 0x94a7a9: places the text rect
    void Measure(cGZRect *extent, bool wrapToContent, bool splitLines); // 0x94a916: the caption's extent

    cRZAutoRefCount<cIGZFont> mFont;      // +0x0fc
    uint32_t mFontID = 0;                 // +0x100 (0: kDefaultFont)
    int8_t mMarginX = 2;                  // +0x104
    int8_t mMarginY = 2;                  // +0x105
    int8_t mExtra[2] = {0, 0};            // +0x106 (face slots 25 / 26 only)
    int32_t mTextRect[4] = {0, 0, 8, 8};  // +0x108 where the text is drawn, relative to the local area
    uint32_t mTextStyle = kStyleWrap | kStyleFill; // +0x118 the face's style bits
    uint32_t mFrameColor = 0;             // +0x11c
    uint32_t mUnused120;                  // +0x120 (no code of the class touches it)
    uint32_t mAlignment = 0;              // +0x124
    uint32_t mColor[2] = {kUnset, kUnset}; // +0x128 text and shadow colours (RGB)
    uint32_t mFormat = 0;                 // +0x130 alignment / 3, the font's horizontal format
};

static_assert(offsetof(cGZWinText, mFont) == 0xfc, "cGZWinText layout");
static_assert(offsetof(cGZWinText, mFontID) == 0x100, "cGZWinText layout");
static_assert(offsetof(cGZWinText, mMarginX) == 0x104, "cGZWinText layout");
static_assert(offsetof(cGZWinText, mExtra) == 0x106, "cGZWinText layout");
static_assert(offsetof(cGZWinText, mTextRect) == 0x108, "cGZWinText layout");
static_assert(offsetof(cGZWinText, mTextStyle) == 0x118, "cGZWinText layout");
static_assert(offsetof(cGZWinText, mFrameColor) == 0x11c, "cGZWinText layout");
static_assert(offsetof(cGZWinText, mAlignment) == 0x124, "cGZWinText layout");
static_assert(offsetof(cGZWinText, mColor) == 0x128, "cGZWinText layout");
static_assert(offsetof(cGZWinText, mFormat) == 0x130, "cGZWinText layout");
static_assert(sizeof(cGZWinText) == cGZWinText::kSize, "cGZWinText: 0x134 bytes");

// Our tables' addresses as link-time constants (cGZWinText.size.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cGZWinText_vftable;
extern "C" const OwnedVTable ts2_cGZWinText_cIGZWinText_vftable;
inline const void *cGZWinText::OwnVTable() { return &ts2_cGZWinText_vftable; }
inline const void *cGZWinText::OwnTextVTable() { return &ts2_cGZWinText_cIGZWinText_vftable; }
// The constructor under a C name, for the tests' stand-ins over the callers that build labels with `new`.
extern "C" const uint8_t cGZWinText_Constructor;

// Hook entry points (src/hook/tables/cGZWinText.cpp, the tests): each runs the body named, qualified.
struct cGZWinTextAdapters {
    static cGZWinText *__fastcall Construct(void *memory, void *);
    static void __fastcall Destruct(cGZWinText *self, void *);
    static cGZWinText *__fastcall DeletingDestructor(cGZWinText *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cGZWinText *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall DoMessage(cGZWinText *self, void *, cGZMessage *message);
    static bool __fastcall Activate(cGZWinText *self, void *);
    static bool __fastcall Teardown(cGZWinText *self, void *);
    static void __fastcall SetArea(cGZWinText *self, void *, int32_t left, int32_t top, int32_t right, int32_t bottom);
    static bool __fastcall SetCaption(cGZWinText *self, void *, const cIGZString *caption);
    static bool __fastcall Draw(cGZWinText *self, void *);
    static void __fastcall SetNativeBackgroundColor(cGZWinText *self, void *, uint32_t native);
    static void __fastcall Layout(cGZWinText *self, void *);
    static void __fastcall Measure(cGZWinText *self, void *, cGZRect *extent, bool wrapToContent, bool splitLines);

    static bool __fastcall SizeToText(cIGZWinText *face, void *, bool wrapToContent, bool splitLines);
    static bool __fastcall SetStyle(cIGZWinText *face, void *, uint32_t mask, bool on);
    static bool __fastcall SetColorRGB(cIGZWinText *face, void *, uint32_t index, uint32_t rgb);
    static bool __fastcall SetColor(cIGZWinText *face, void *, uint32_t index, uint32_t color);
    static bool __fastcall SetTextColor(cIGZWinText *face, void *, uint32_t color);
    static bool __fastcall GetColorRGB(cIGZWinText *face, void *, uint32_t index, uint32_t *rgb);
    static bool __fastcall GetColor(cIGZWinText *face, void *, uint32_t index, uint32_t *color);
    static bool __fastcall GetTextColor(cIGZWinText *face, void *, uint32_t *color);
    static bool __fastcall ResetColor(cIGZWinText *face, void *, uint32_t index);
    static bool __fastcall ResetTextColor(cIGZWinText *face, void *);
    static bool __fastcall SetFill(cIGZWinText *face, void *, bool on);
    static bool __fastcall IsFilled(cIGZWinText *face, void *);
    static bool __fastcall SetFont(cIGZWinText *face, void *, cIGZFont *font);
    static bool __fastcall SetFontID(cIGZWinText *face, void *, uint32_t id);
    static bool __fastcall GetFontID(cIGZWinText *face, void *, uint32_t *id);
    static bool __fastcall SetAlignment(cIGZWinText *face, void *, uint32_t alignment);
    static bool __fastcall GetAlignment(cIGZWinText *face, void *, uint32_t *alignment);
    static bool __fastcall SetMargins(cIGZWinText *face, void *, int32_t x, int32_t y);
    static bool __fastcall GetMargins(cIGZWinText *face, void *, int8_t *x, int8_t *y);
    static bool __fastcall SetExtra(cIGZWinText *face, void *, int32_t a, int32_t b);
    static bool __fastcall GetExtra(cIGZWinText *face, void *, int8_t *a, int8_t *b);
    static uint32_t __fastcall SetFrame(cIGZWinText *face, void *, bool on, uint32_t color);
    static uint32_t *__fastcall GetFrame(cIGZWinText *face, void *, uint8_t *on, uint32_t *color);
};
