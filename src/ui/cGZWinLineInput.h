#pragma once
#include <cstddef>
#include <cstdint>

#include "game/vtable.h"
#include "ui/cIGZWinLineInput.h"
#include "gz/cGZWin.h"
#include "rz/cRZString.h"

class cIGZFont;

// cGZWinLineInput: single-line text input control with optional background fill, outline/bevel border, selection
// highlight, caret drawing, horizontal scrolling, and sound feedback (RVAs 1.18.0.187). Created by
// cGZWinLineInput::Create (0x95db2d, COM class 0x21335c5a) and cGZWinCtrlMgr::CreateLineInput (0x94b895).
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xe583b8, 173 slots), cIGZWinLineInput at +0xf8 (vtable 0xe58670, 38 slots).
// Size 0x17c (the deleting destructor frees 0x17c bytes).
class cGZWinLineInput : public cGZWin, public cIGZWinLineInput {
public:
    static constexpr uint32_t kVTable = 0xe583b8;          // cGZWin face
    static constexpr uint32_t kLineInputVTable = 0xe58670; // cIGZWinLineInput face at +0xf8
    static constexpr uint32_t kSize = 0x17c;
    static constexpr uint32_t kClassId = 0x21335c5a;

    static constexpr uint32_t kTextColorCount = 3;
    static constexpr uint32_t kBorderColorCount = 4;
    static constexpr uint32_t kSoundCount = 3;
    static constexpr uint32_t kUnsetColor = 0xdeadbeef;
    static constexpr uint32_t kFontDefaultColor = 0x08000000;

    static constexpr uint32_t kOutlineNone = 0;
    static constexpr uint32_t kOutlineFlat = 1;
    static constexpr uint32_t kOutline3d = 2;
    static constexpr uint32_t kOutline3dEx = 3;

    static constexpr uint32_t kDefaultFontId = 0x68963c4c;
    static constexpr uint32_t kDefaultBackgroundColorId = 0xa8963fb2;
    static constexpr uint32_t kDefaultDisabledColorId = 0x08963fb9;
    static constexpr uint32_t kDefaultHilitedColorId = 0x28963fbc;
    static constexpr uint32_t kDefaultHighlightFillColorId = 0x88963fb4;

    static constexpr uint32_t kNotifyTextChanged = 0xa871112f;
    static constexpr uint32_t kNotifyEnterPressed = 0xa8711130;
    static constexpr uint32_t kSoundEventType = 5;
    static constexpr uint32_t kSoundEventIid = 0x5b523ba4; // cIGZSndEventStd

    static const void *OwnVTable();
    static const void *OwnLineInputVTable();

    static cIGZWinLineInput *__cdecl Create(); // 0x95db2d: COM class 0x21335c5a factory

    explicit cGZWinLineInput(bool editable); // 0x95d9dd
    ~cGZWinLineInput() noexcept override;    // 0x95dac5 (deleting: slot 170, 0x95dafa)
    cGZWinLineInput(const cGZWinLineInput &) = delete;
    cGZWinLineInput &operator=(const cGZWinLineInput &) = delete;

    // cIGZUnknown, shared by both faces (the compiler emits the +0xf8 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x95e9e7 (thunk 0x95ea15)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded 0x15e520; thunk 0x5c51e5)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619; thunk 0x5c6ab7)

    // cGZWin overrides.
    bool Activate() override;                                                      // 4, 0x95e843
    bool Teardown() override;                                                      // 5, 0x95ee1d
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // 64, 0x95ea20
    uint32_t SetFlag(uint32_t mask, uint32_t value) override;                      // 83, 0x95eb14
    bool Draw() override;                                                          // 101, 0x95e1fb
    bool OnKeyChar(uint8_t ch) override;                                           // 150, 0x95dc65
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;                     // 151, 0x95dd27
    bool OnFocusGained(ifaces::cIGZWin *previous) override;                        // 153, 0x95e1e1
    bool OnFocusLost(ifaces::cIGZWin *next) override;                              // 154, 0x95e0bf
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override;                // 155, 0x95e0cc
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;                  // 157, 0x95e1b7
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override;                // 159, 0x95e182

    // cIGZWinLineInput (face at +0xf8).
    ifaces::cIGZWin *GetWindow() override
    {
        return reinterpret_cast<ifaces::cIGZWin *>(static_cast<cGZWin *>(this));
    }                                                                               // 3 (folded 0x5b8509)
    bool SetFont(cIGZFont *font) override;                                          // 4, 0x95eb79
    bool SetColor(uint32_t index, uint32_t color) override;                         // 5, 0x95ebcc
    bool SetNormalColor(uint32_t color) override;                                   // 6, 0x95ebbc
    bool GetColor(uint32_t index, uint32_t *color) override;                        // 7, 0x95e704
    bool ResetColor(uint32_t index) override;                                       // 8, 0x95db1c
    bool SetFilled(bool filled) override;                                           // 9, 0x95eafa
    bool IsFilled() override { return mFilled; }                                    // 10 (folded 0x3736c0)
    bool SetOutlineStyle(uint32_t style) override { mOutlineStyle = style; return true; } // 11 (folded 0x1f0e60)
    bool GetOutlineStyle(uint32_t *style) override;                                 // 12, 0x95e804
    bool SetPrimaryBorderColor(uint32_t color) override;                            // 13, 0x95ecab
    bool SetBorderColor(uint32_t index, uint32_t color) override;                   // 14, 0x95ecb9
    bool GetBorderColor(uint32_t index, uint32_t *color) override;                  // 15, 0x95e7d6
    bool SetOutlined(bool outlined) override;                                       // 16, 0x95ec96
    bool SetHighlightFillColor(uint32_t color) override;                            // 17, 0x95ec6a
    bool GetHighlightFillColor(uint32_t *color) override;                           // 18, 0x95e75f
    bool SetHighlightFillAlpha(float alpha) override;                               // 19, 0x95ec2d
    bool GetHighlightFillAlpha(float *alpha) override;                              // 20, 0x95e751
    uint32_t GetText(cIGZString *out) override;                                     // 21, 0x95e82c
    bool SetTextFromChars(const char *text) override;                               // 22, 0x95ed6d
    bool SetText(const cIGZString *text) override;                                  // 23, 0x95edb0
    bool SetTextRef(const cIGZString &text) override;                               // 24, 0x95ed68
    bool SetCaretPosition(uint32_t position) override;                              // 25, 0x95ea9c
    bool GetCaretPosition(int32_t *position) override
    {
        *position = static_cast<int32_t>(mCaretPos);
        return true;
    }                                                                               // 26 (folded 0x95acd6)
    bool IsEditable() override { return mEditable; }                                // 27 (folded 0x95e9e3)
    bool SetEditable(uint32_t editable) override;                                   // 28, 0x95eab5
    bool SetCharLimit(uint32_t limit) override { mCharLimit = limit; return true; } // 29 (folded 0x95ea90)
    bool GetCharLimit(int32_t *limit) override;                                     // 30, 0x95e6f6
    bool SetSelection(int32_t start, int32_t length) override;                      // 31, 0x95ecfb
    bool GetSelection(int32_t *start, int32_t *length) override;                    // 32, 0x95e812
    bool SetGutterRect(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // 33, 0x95ebfe
    bool GetGutterRect(int8_t *left, int8_t *top, int8_t *right, int8_t *bottom) override; // 34, 0x95e728
    bool GetSizeLimits(int32_t *limits) override;                                   // 35, 0x95e77d
    bool SetSound(int32_t index, uint32_t soundId) override;                        // 36, 0x95ed4e
    bool PlaySound(int32_t index) override;                                         // 37, 0x95e68b

    // Non-virtual internal helpers.
    bool InsertChar(char ch, uint32_t pos);                                         // 0x95e99c
    bool EraseChars(uint32_t oneBasedPos, uint32_t count);                          // 0x95db56
    uint32_t HitTestCharIndex(int32_t x);                                           // 0x95db92
    bool EnsureCaretVisible();                                                      // 0x95ee3d
    void DrawTextSegment(int32_t x, int32_t y, uint32_t start, uint32_t count, int32_t colorIndex); // 0x95ef0e
    void DrawOutline();                                                             // 0x95efe4
    void NotifyTextChanged();                                                       // 0x95f099
    void NotifyEnterPressed();                                                      // 0x95f0bd

    int32_t mEncoding;                          // +0x0fc text encoding (set from RZText::DefaultEncoding in Activate)
    uint32_t mCaretPos;                         // +0x100 caret byte offset in mText
    uint32_t mSelAnchor;                        // +0x104 selection anchor offset
    uint32_t mSelCaret;                         // +0x108 selection moving-end offset
    uint32_t mScrollOffset;                     // +0x10c first visible character byte offset
    cRZString mText;                            // +0x110 current input text
    bool mSuppressChangeNotify;                 // +0x130 reentrancy guard for SetText -> NotifyTextChanged
    cIGZFont *mFont;                            // +0x134 counted font (AddRef/Release in SetFont)
    uint32_t mLineHeight;                       // +0x138 cached font line height (1 when mFont is null)
    uint32_t mTextColors[kTextColorCount];      // +0x13c [0]=normal (0), [1]=disabled (0), [2]=hilited (0xffffffff at ctor; kUnsetColor when reset)
    uint32_t mOutlineStyle;                     // +0x148 0=none, 1=flat, 2=3d, 3=3dEx
    uint32_t mBorderColors[kBorderColorCount];  // +0x14c RGB border colors (0=LT, 1=RB, 2=LTinside, 3=RBinside)
    uint32_t mHighlightFillColor;               // +0x15c RGB selection highlight fill color (kUnsetColor at ctor)
    float mHighlightFillAlpha;                  // +0x160 selection highlight alpha in [0, 1] (1.0f at ctor)
    bool mFilled;                               // +0x164 whether Draw fills the background
    bool mEditable;                             // +0x165 whether user input edits the text
    uint32_t mCharLimit;                        // +0x168 max byte length (0xffffffff = unlimited)
    int8_t mGutterLeft;                         // +0x16c inner left margin (2 at ctor)
    int8_t mGutterTop;                          // +0x16d inner top margin (0 at ctor)
    int8_t mGutterRight;                        // +0x16e inner right margin (2 at ctor)
    int8_t mGutterBottom;                       // +0x16f inner bottom margin (0 at ctor)
    uint32_t mSoundIds[kSoundCount];            // +0x170 sound event ids [0]=invalid char, [1]=char limit, [2]=slot 2
};

static_assert(offsetof(cGZWinLineInput, mEncoding) == 0xfc, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mCaretPos) == 0x100, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mSelAnchor) == 0x104, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mSelCaret) == 0x108, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mScrollOffset) == 0x10c, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mText) == 0x110, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mSuppressChangeNotify) == 0x130, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mFont) == 0x134, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mLineHeight) == 0x138, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mTextColors) == 0x13c, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mOutlineStyle) == 0x148, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mBorderColors) == 0x14c, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mHighlightFillColor) == 0x15c, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mHighlightFillAlpha) == 0x160, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mFilled) == 0x164, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mEditable) == 0x165, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mCharLimit) == 0x168, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mGutterLeft) == 0x16c, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mGutterTop) == 0x16d, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mGutterRight) == 0x16e, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mGutterBottom) == 0x16f, "cGZWinLineInput layout");
static_assert(offsetof(cGZWinLineInput, mSoundIds) == 0x170, "cGZWinLineInput layout");
static_assert(sizeof(cGZWinLineInput) == cGZWinLineInput::kSize, "cGZWinLineInput: 0x17c bytes");

// Our tables' addresses as link-time constants (cGZWinLineInput.size.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cGZWinLineInput_vftable;
extern "C" const OwnedVTable ts2_cGZWinLineInput_cIGZWinLineInput_vftable;
inline const void *cGZWinLineInput::OwnVTable() { return &ts2_cGZWinLineInput_vftable; }
inline const void *cGZWinLineInput::OwnLineInputVTable() { return &ts2_cGZWinLineInput_cIGZWinLineInput_vftable; }
// The constructor under a C name, for test stand-ins over callers that build line inputs with `new`.
extern "C" const uint8_t cGZWinLineInput_Constructor;
