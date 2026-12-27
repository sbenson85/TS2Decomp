#pragma once
#include <cstddef>
#include <cstdint>

#include "game/vtable.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinSpinner.h"
#include "gz/cGZWin.h"
#include "rz/cRZStopwatch.h"

class cIGZFont;

// cGZWinSpinner: a numeric up/down spinner control with optional digits box (RVAs 1.18.0.187). Created by
// cGZWinCtrlMgr::CreateSpinner (0x94bc1b) and cGZWinSpinner::Create (0x95c851, COM class 0x612ce0c4).
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xe5806c, 173 slots), cIGZWinSpinner at +0xf8 (vtable 0xe58324, 35 slots).
// Size 0x190 (the deleting destructor frees 0x190 bytes).
//
// When mImage is set, the sprite sheet is a 4-column x 2-row grid (columns: disabled, normal, pressed, hover; rows:
// up button, down button) starting at (mImageOriginX, mImageOriginY) with cell size (mButtonWidth, mButtonHeight).
// Without an image, DrawDefault draws two beveled buttons with GZWinDrawBevel.
class cGZWinSpinner : public cGZWin, public cIGZWinSpinner {
public:
    static constexpr uint32_t kVTable = 0xe5806c;        // cGZWin face
    static constexpr uint32_t kSpinnerVTable = 0xe58324; // cIGZWinSpinner face at +0xf8
    static constexpr uint32_t kSize = 0x190;
    static constexpr uint32_t kClassId = 0x612ce0c4;
    static constexpr uint32_t kDigitsNone = 0;
    static constexpr uint32_t kDigitsLeft = 1;
    static constexpr uint32_t kDigitsRight = 2;
    static constexpr uint32_t kDefaultFontId = 0x68963c4c;
    static constexpr uint32_t kDefaultImageId = 0x68963ed6;
    static constexpr uint32_t kNotifyValueChanged = 0x682876c9;
    static constexpr uint32_t kUnsetColor = 0xdeadbeef;
    static constexpr uint32_t kFontDefaultColor = 0x08000000;
    static constexpr uint32_t kInitialRepeatDelayMs = 400;
    static constexpr uint32_t kMinRepeatDelayMs = 50;
    static constexpr uint32_t kRepeatDelayStepMs = 50;
    static const void *OwnVTable();
    static const void *OwnSpinnerVTable();

    static cIGZWinSpinner *__cdecl Create(); // 0x95c851: COM class 0x612ce0c4 factory

    cGZWinSpinner();                      // 0x95c6d1
    ~cGZWinSpinner() noexcept override;   // 0x95c7d3 (deleting: slot 170, 0x95c81c)
    cGZWinSpinner(const cGZWinSpinner &) = delete;
    cGZWinSpinner &operator=(const cGZWinSpinner &) = delete;

    // cIGZUnknown, shared by both faces (the compiler emits the +0xf8 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x95d021 (thunk 0x95d04e)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded 0x15e520; thunk 0x5c51e5)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619; thunk 0x5c6ab7)

    // cGZWin overrides.
    bool Activate() override;                                              // 4, 0x95cf42 (tail 0x95cf5e)
    bool Teardown() override;                                              // 5, 0x95d4c8
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // 64, 0x95d059
    bool Draw() override;                                                  // 101, 0x95ca14
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;             // 151, 0x95c892
    bool OnKeyUp(uint32_t key, uint32_t modifiers) override;               // 152 (folded 0x93755f)
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override;        // 155, 0x95c90f
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;          // 157, 0x95c9e2
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override;        // 159, 0x95c989
    bool OnCaptureChanged(ifaces::cIGZWin *oldCapture, ifaces::cIGZWin *newCapture) override; // 161, 0x95c878

    // cIGZWinSpinner (the face at +0xf8).
    void *GetWindow() override { return static_cast<cGZWin *>(this); }     // 3 (folded 0x5b8509)
    bool SetDigits(uint32_t side) override;                                // 4, 0x95d3f4
    bool GetDigits(uint32_t *side) override { *side = mDigitsSide; return true; } // 5 (folded 0x95acd6)
    bool SetFlag(uint32_t mask, bool on) override;                         // 6, 0x95d94f (thunk 0x95d3e9)
    bool IsFlagSet(uint32_t mask) override { return (mSpinnerFlags & mask) != 0; } // 7 (0x936a5c; thunk 0x95b544)
    int32_t GetValue() override { return mValue; }                         // 8 (folded 0x1674b0)
    bool SetValue(int32_t value) override;                                 // 9, 0x95d46e
    bool SetRange(int32_t low, int32_t high) override;                     // 10, 0x95d347
    bool GetRange(int32_t *low, int32_t *high) override;                   // 11, 0x95ce64
    bool SetStepSize(int32_t step) override { mStepSize = step; return true; } // 12 (folded 0x435250)
    bool GetStepSize(int32_t *step) override;                              // 13, 0x95cefa
    bool SetImage(cIGZLegacyImage *image, const int32_t *rect) override;   // 14, 0x95d2e6
    bool SetImageOnly(cIGZLegacyImage *image) override;                    // 15, 0x95d1a0
    bool GetImage(cIGZLegacyImage **image) override { *image = mImage; return true; } // 16 (folded 0x94f5e9)
    bool SetImageRect(const int32_t *rect) override;                       // 17, 0x95d1cb
    bool GetImageRect(int32_t *rect) override;                             // 18, 0x95cdde
    bool SetFont(cIGZFont *font) override;                                 // 19, 0x95d1f3
    bool SetFontId(uint32_t fontId) override;                              // 20, 0x95d28e
    bool GetFontId(uint32_t *fontId) override;                             // 21, 0x95ce3f
    bool SetColorRGB(uint32_t index, uint32_t rgb) override;               // 22, 0x95d269
    bool SetColor(uint32_t index, uint32_t color) override;                // 23, 0x95d232
    bool GetColorRGB(uint32_t index, uint32_t *rgb) override;              // 24, 0x95ce20
    bool GetColor(uint32_t index, uint32_t *color) override;               // 25, 0x95cdf2
    bool ClearColor(uint32_t index) override;                              // 26, 0x95c83e
    bool SetAlign(uint32_t align) override;                                // 27, 0x95d434
    bool GetAlign(uint32_t *align) override;                               // 28, 0x95cf08
    bool SetGutters(int32_t x, int32_t y) override;                        // 29, 0x95d2c8
    bool GetGutters(uint8_t *x, uint8_t *y) override;                      // 30, 0x95ce4d
    bool SetOutlineColors(uint32_t left, uint32_t top, uint32_t right, uint32_t bottom) override; // 31, 0x95d37e
    bool GetOutlineColors(uint32_t *left, uint32_t *top, uint32_t *right, uint32_t *bottom) override; // 32, 0x95ce91
    bool SetOutlineColorRGB(uint32_t side, const uint32_t *rgb) override;  // 33, 0x95d35a
    bool GetOutlineColorRGB(uint32_t side, uint32_t *rgb) override;        // 34, 0x95ce7b

    // Non-virtual internal helpers.
    void UpdateImageMetrics();                              // 0x95d4f5
    bool HitTest(int32_t *outButton, int32_t x, int32_t y); // 0x95d56b
    void DrawDefault(int32_t offsetX);                      // 0x95d5ea
    void DrawImage(int32_t offsetX);                        // 0x95d69a
    void UpdateArea();                                      // 0x95d869
    bool FormatCaption();                                   // 0x95d8a0

    // 8-byte aligned cRZStopwatch storage (our cRZStopwatch is pack(4), while the original aligns its 64-bit fields
    // to 8 bytes, placing mRepeatTimer at +0x108 with 4 bytes of padding at +0x104).
    union RepeatTimerStorage {
        uint64_t align;
        cRZStopwatch timer;
        RepeatTimerStorage() noexcept {}
        ~RepeatTimerStorage() noexcept {}
    };

    uint32_t mSpinnerFlags;          // +0x0fc kFlag* mask (kFlagAutoNumber at construction)
    uint32_t mDigitsSide;            // +0x100 0 = none, 1 = left, 2 = right
    RepeatTimerStorage mRepeatTimer; // +0x108 mode-4 stopwatch for auto-repeat while button held
    uint32_t mRepeatDelayMs;         // +0x120 auto-repeat interval in ms (400 -> 50 in steps of 50)
    int32_t mPressedButton;          // +0x124 0 = none, 1 = up, 2 = down
    int32_t mHoverButton;            // +0x128 0 = none, 1 = up, 2 = down
    int32_t mMinValue;               // +0x12c minimum clamped value
    int32_t mMaxValue;               // +0x130 maximum clamped value
    int32_t mValue;                  // +0x134 current value
    int32_t mStepSize;               // +0x138 step per click/key/repeat (1 at construction)
    cIGZFont *mFont;                 // +0x13c counted font object (released in Teardown and ~cGZWinSpinner)
    uint32_t mFontId;                // +0x140 font id (0x68963c4c at construction)
    int16_t mFontLineHeight;         // +0x144 cached mFont->GetLineHeight(0, 0)
    uint8_t mAlignment;              // +0x146 0 = left, 1 = center, 2 = right (2 at construction)
    uint32_t mTextColors[3];         // +0x148 RGB colors: normal, hover, disabled (0xdeadbeef = font default)
    cIGZLegacyImage *mImage;         // +0x154 counted 4x2 arrow sprite sheet (released in Teardown and ~cGZWinSpinner)
    int32_t mImageRect[4];           // +0x158 custom source rect when kFlagUseImageRect is set
    uint16_t mImageOriginX;          // +0x168 top-left X of sprite sheet (from image rect)
    uint16_t mImageOriginY;          // +0x16a top-left Y of sprite sheet (from image rect)
    int32_t mButtonWidth;            // +0x16c width of one arrow button
    int32_t mButtonHeight;           // +0x170 height of one arrow button
    uint8_t mGutterX;                // +0x174 horizontal gutter (4 at construction)
    uint8_t mGutterY;                // +0x175 vertical gutter (1 at construction)
    uint32_t mOutlineColors[4];      // +0x178 outline RGB colors: left, top, right, bottom
    uint16_t mMaxButtonWidth;        // +0x188 max default button width when digits are shown (16 at construction)
    uint16_t mMinButtonWidth;        // +0x18a min default button width (8 at construction)
    // Bevel colour that DrawDefault (0x95d5ea) hands to GZWinDrawBevel. Never set: the ctor (0x95c6d1) leaves +0x18c as
    // it was and nothing in cGZWinSpinner writes it. DEVIATION(init): zero here.
    uint32_t mBevelColor = 0;        // +0x18c
};
static_assert(offsetof(cGZWinSpinner, mSpinnerFlags) == 0xfc, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mDigitsSide) == 0x100, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mRepeatTimer) == 0x108, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mRepeatDelayMs) == 0x120, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mPressedButton) == 0x124, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mHoverButton) == 0x128, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mMinValue) == 0x12c, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mMaxValue) == 0x130, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mValue) == 0x134, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mStepSize) == 0x138, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mFont) == 0x13c, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mFontId) == 0x140, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mFontLineHeight) == 0x144, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mAlignment) == 0x146, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mTextColors) == 0x148, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mImage) == 0x154, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mImageRect) == 0x158, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mImageOriginX) == 0x168, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mImageOriginY) == 0x16a, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mButtonWidth) == 0x16c, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mButtonHeight) == 0x170, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mGutterX) == 0x174, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mGutterY) == 0x175, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mOutlineColors) == 0x178, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mMaxButtonWidth) == 0x188, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mMinButtonWidth) == 0x18a, "cGZWinSpinner layout");
static_assert(offsetof(cGZWinSpinner, mBevelColor) == 0x18c, "cGZWinSpinner layout");
static_assert(sizeof(cGZWinSpinner) == cGZWinSpinner::kSize, "cGZWinSpinner: 0x190 bytes");

// Our tables' addresses as link-time constants (cGZWinSpinner.size.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cGZWinSpinner_vftable;
extern "C" const OwnedVTable ts2_cGZWinSpinner_cIGZWinSpinner_vftable;
inline const void *cGZWinSpinner::OwnVTable() { return &ts2_cGZWinSpinner_vftable; }
inline const void *cGZWinSpinner::OwnSpinnerVTable() { return &ts2_cGZWinSpinner_cIGZWinSpinner_vftable; }
// The constructor under a C name, for test stand-ins over callers that build spinners with `new`.
extern "C" const uint8_t cGZWinSpinner_Constructor;
