#pragma once
#include <cstddef>
#include <cstdint>

#include "game/vtable.h"
#include "ui/cIGZLegacyImage.h"
#include "gz/cGZWin.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZCallbackTimer.h"
#include "rz/cRZString.h"

// cGZWinBtn: the UI push button / check box / radio button / image button (RVAs 1.18.0.187). The game creates buttons
// from cGZWinCtrlMgr's factory slots (0x94adbe / 0x94af1f), cGZWinFileBrowser (0x9626fc), cGZWinCombo, and the
// cTSWinBtn / cTSWinTextLabel subclasses' constructors (0x6287d0 / 0x62a640), which call ours.
//
// Faces (RTTI order, the button face first unlike the other controls): cIGZWinBtn at +0 (vtable 0xe53e14, 53 slots:
// cIGZWinBtn's 51 plus NotifyToggled and NotifyClicked), cGZWin at +4 (vtable 0xe53eec, 173 slots). Size 0x1ec (the
// deleting destructor frees 0x1ec bytes). The button's id and caption are cGZWin's (mID, mCaption).
//
// Style bits (mButtonStyle) are cIGZWinBtn::kStyle*. Button types (mType): 1 plain, 2 / 3 image with four states,
// 4 image with eight states (check box), 0 none. Notifications go to the focus fallback window (cGZWin's user data)
// through cIGZWin slot 168.
class cGZWinBtn : public cIGZWinBtn, public cGZWin {
public:
    static constexpr uint32_t kVTable = 0xe53e14;          // cIGZWinBtn face
    static constexpr uint32_t kWinVTable = 0xe53eec;       // cGZWin face at +4
    static constexpr uint32_t kSize = 0x1ec;
    static constexpr uint32_t kTimerMessage = 0xc7ec278e;  // the flash timer's tick (DoMessage)
    static constexpr int32_t kUnsetColor = 0x8000000;
    static const void *OwnVTable();                        // ours, for both faces' pairing in the tests
    static const void *OwnWinVTable();

    // 0x93536f: style 0x6a0, flag 0x800 cleared through our SetFlag, background 0xffc0c0c0, colours unset.
    cGZWinBtn();
    // 0x935495; the deleting form is 0x62a667 (cIGZWin slot 170 reaches it through the thunk 0x62a65f). Teardown and
    // the timer, then the members. noexcept like the base's (the cRZAutoRefCount members' destructors are noexcept(false)).
    ~cGZWinBtn() noexcept override;
    cGZWinBtn(const cGZWinBtn &) = delete;
    cGZWinBtn &operator=(const cGZWinBtn &) = delete;

    // cIGZUnknown, shared by both faces (the compiler emits the +4 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x93603e: cIGZWinBtn, else cGZWin's
    uint32_t AddRef() override { return cGZWin::AddRef(); }
    uint32_t Release() override { return cGZWin::Release(); }

    // cIGZWinBtn (the face at +0).
    cIGZWin *GetWindow() override { return this; }           // 3
    bool IsStyleSet(uint32_t mask) override { return Style(mask); } // 4, 0x935b92 (jumps to 0x936a5c)
    bool SetStyle(uint32_t mask, uint32_t on) override;      // 5, 0x9360a6: SetStyleBits
    bool SetOn() override;                                   // 6, 0x9366a7
    bool SetOff() override;                                  // 7, 0x93669d
    bool IsOn() override;                                    // 8, 0x936036
    bool SetOnState(uint32_t on) override;                   // 9, 0x93620f
    bool IsChecked() override { return IsOn(); }             // 10 (the same body, 0x936036)
    uint32_t GetType() override { return mType; }            // 11
    bool SetImage(uint32_t type, cIGZLegacyImage *image, const int32_t *rect) override; // 12, 0x93648e
    bool SetType(uint32_t type) override;                    // 13, 0x9360d0
    int32_t GetImageWidth() override;                        // 14, 0x935cae
    int32_t GetImageHeight() override;                       // 15, 0x935ca1
    bool GetImageRect(int32_t *rect) override;               // 16, 0x935c8a
    bool SetImageResource(cIGZLegacyImage *image) override;  // 17, 0x9360ab
    bool GetImage(cIGZLegacyImage **image) override;         // 18, 0x935b97
    bool SetFont(cIGZFont *font) override;                   // 19, 0x936278
    bool SetFontID(uint32_t id) override;                    // 20, 0x93638e
    bool GetFontID(uint32_t *id) override;                   // 21, 0x935c11
    bool SetColorRGB(uint32_t index, uint32_t rgb) override; // 22, 0x936354
    bool SetColor(uint32_t index, int32_t color) override;   // 23, 0x93632c
    bool GetColorRGB(uint32_t index, uint32_t *rgb) override; // 24, 0x935be3
    bool GetColor(uint32_t index, int32_t *color) override;  // 25, 0x935bc1
    bool ResetColor(uint32_t index) override;                // 26, 0x93556d
    bool SetAlignment(uint32_t alignment) override;          // 27, 0x9361b1
    bool GetAlignment(uint32_t *alignment) override;         // 28, 0x935bb0
    bool SetMargins(uint8_t left, uint8_t top, uint8_t right, uint8_t bottom) override; // 29, 0x9363f7
    bool SetMargins2(uint32_t horizontal, uint32_t vertical) override; // 30, 0x9363df
    bool GetMargins(uint32_t *left, uint32_t *top, uint32_t *right, uint32_t *bottom) override; // 31, 0x935c2a
    bool GetMargins2(uint32_t *left, uint32_t *top) override; // 32, 0x935c63
    bool SizeToFit() override;                               // 33, 0x93563a
    bool GetSizeLimits(int32_t *limits) override;            // 34, 0x935cbb
    bool SetTooltip(const cIGZString *text) override;        // 35, 0x9365f2
    bool GetTooltip(cIGZString *text) override;              // 36, 0x935f1c
    bool ClearTooltip() override;                            // 37, 0x935580
    bool SetTooltipFlags(uint32_t flags) override;           // 38, 0x9365e3
    bool GetTooltipFlags(uint32_t *flags) override;          // 39, 0x935f0b
    bool SetTooltipOffset(int16_t x, int16_t y) override;    // 40, 0x9365c6
    bool GetTooltipOffset(int32_t *x, int32_t *y) override;  // 41, 0x935eec
    bool SetTooltipColor(uint32_t index, uint8_t r, uint8_t g, uint8_t b) override;    // 42, 0x93659d
    bool GetTooltipColor(uint32_t index, uint8_t *r, uint8_t *g, uint8_t *b) override; // 43, 0x935eb5
    bool Flash(int32_t count, uint32_t interval) override;   // 44, 0x93567b
    bool SetSound(uint32_t index, uint32_t sound) override;  // 45, 0x93647a
    uint32_t GetSound(uint32_t index) override;              // 46, 0x935ea7
    uint32_t SetButtonID(uint32_t id) override;              // 47, 0x93644a
    uint32_t GetButtonID() override;                         // 48, 0x935c82
    bool SetCaption(const cIGZString *caption) override;     // 49, 0x93613c (and cIGZWin slot 90, thunk 0x628f0e)
    cIGZString *GetButtonCaption() override;                 // 50, 0x935ba8
    // The class's own slots (51, 52 of the +0 table): the toggled / clicked command to the focus fallback window.
    virtual bool NotifyToggled();                            // 51, 0x93550a
    virtual bool NotifyClicked();                            // 52, 0x935541

    // cGZWin overrides (the face at +4).
    bool DoMessage(cGZMessage *message) override;            // 3, 0x9355bd: the flash timer's tick
    bool Activate() override;                                // 4, 0x935f35: the default font, image and sounds
    bool Teardown() override;                                // 5, 0x936640
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // 64, 0x936060
    uint32_t SetFlag(uint32_t mask, uint32_t value) override; // 83, 0x93621d: a relayout when enabled changes
    void SetKey(uint32_t key) override;                      // 92, 0x936452: the caption set again
    bool Draw() override;                                    // 101, 0x935b5f
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override; // 151, 0x93571b
    bool OnKeyUp(uint32_t key, uint32_t modifiers) override;   // 152, 0x935797
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override;  // 155, 0x9357ef
    bool OnMouseDownR(int32_t x, int32_t y, uint32_t keys) override; // 156, 0x935883
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;    // 157, 0x9359f1
    bool OnMouseUpR(int32_t x, int32_t y, uint32_t keys) override;   // 158, 0x935a9b
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override;  // 159, 0x93596f
    bool OnCaptureChanged(ifaces::cIGZWin *oldCapture, ifaces::cIGZWin *newCapture) override; // 161, 0x9356e2
    bool OnMouseEnter(uint32_t keys) override;                       // 162, 0x935921
    bool OnMouseExit(uint32_t keys) override;                        // 163, 0x935950

    // cGZWin's members of the same names (the face's take other arguments).
    using cGZWin::GetAlignment;
    using cGZWin::SetStyle;

    bool SetStyleBits(uint32_t mask, uint32_t on);           // 0x936f94: `on`'s low byte; posts the change
    bool HideTooltip();                                      // 0x936a6c
    bool Layout(int32_t width, int32_t height);              // 0x936aa8: the image state and the text rect
    void PlayEffect(uint32_t index);                         // 0x936f30: sound `index` (mSound)
    void ToggleOnClick();                                    // inlined in the mouse handlers: a click's toggle
    bool ShowTooltip();                                      // 0x9370a2
    void UpdateTextExtent();                                 // 0x93723e: the caption's size (mTextWidth, mTextHeight)
    void PlaceText(const int32_t *rect);                     // 0x9371b4: the caption's place in `rect`
    bool DrawImage();                                        // 0x9366b1
    bool DrawBevel();                                        // 0x9367b9
    void DrawCaption();                                      // 0x936894
    // 0x936a35: the flash timer's callback (`data` is the button); posts kTimerMessage to the button through the
    // window manager.
    static void __cdecl FlashTick(void *data);

    bool Style(uint32_t mask) const { return (mButtonStyle & mask) != 0; } // 0x936a5c, inlined

    uint32_t mButtonStyle = 0;            // +0x0fc cIGZWinBtn::kStyle* bits
    cRZString mName;                      // +0x100 (not read by the class's own code)
    int16_t mTextX = 0;                   // +0x120 caption position in the local area
    int16_t mTextY = 0;                   // +0x122
    int16_t mTextWidth = 0;               // +0x124 caption extent (UpdateTextExtent)
    int16_t mTextHeight = 0;              // +0x126
    uint32_t mAlignment = 0;              // +0x128 0 centre, 1 left, 2 right
    uint16_t mTextFormat;                 // +0x12c the font's format for the alignment: 1, 0, 2 (set by SetAlignment;
                                          // the constructor leaves it unset, as the original does)
    uint8_t mMargin[4] = {0, 0, 0, 0};    // +0x12e left, top, right, bottom
    cRZAutoRefCount<cIGZFont> mFont;      // +0x134
    uint32_t mFontID = 0;                 // +0x138 (0: the default font)
    int32_t mColor[6];                    // +0x13c text colour pairs: normal, mouse over, disabled; kUnsetColor = unset
    uint32_t mSound[3];                   // +0x154 pressed, released, clicked
    uint32_t mType = 0;                   // +0x160
    uint32_t mImageMode = 0;              // +0x164 0 none, 1 four states, 2 eight states (set by SetImage)
    int32_t mImageRect[4] = {0, 0, 0, 0}; // +0x168 one state's source rect
    int32_t mImageX = 0;                  // +0x178 the current state's source left
    int32_t mImageOffsetX = 0;            // +0x17c image position in the local area
    int32_t mImageOffsetY = 0;            // +0x180
    cRZAutoRefCount<cIGZLegacyImage> mImage; // +0x184
    cRZString mTooltip;                   // +0x188
    uint32_t mTooltipID = 0;              // +0x1a8 the tooltip window's id for this tooltip
    uint32_t mTooltipFlags = 0;           // +0x1ac
    int16_t mTooltipX = 0;                // +0x1b0
    int16_t mTooltipY = 0;                // +0x1b2
    uint32_t mTooltipColor[3];            // +0x1b4
    int32_t mFlashCount = 0;              // +0x1c0 flash ticks left (-1 forever); Layout shows the lit state on odd counts
    cRZCallbackTimer mTimer;              // +0x1c4 the flash timer
};

static_assert(offsetof(cGZWinBtn, mButtonStyle) == 0xfc, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mName) == 0x100, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mTextX) == 0x120, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mTextWidth) == 0x124, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mAlignment) == 0x128, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mTextFormat) == 0x12c, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mMargin) == 0x12e, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mFont) == 0x134, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mFontID) == 0x138, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mColor) == 0x13c, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mSound) == 0x154, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mType) == 0x160, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mImageRect) == 0x168, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mImageX) == 0x178, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mImage) == 0x184, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mTooltip) == 0x188, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mTooltipID) == 0x1a8, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mTooltipX) == 0x1b0, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mTooltipColor) == 0x1b4, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mFlashCount) == 0x1c0, "cGZWinBtn layout");
static_assert(offsetof(cGZWinBtn, mTimer) == 0x1c4, "cGZWinBtn layout");
static_assert(sizeof(cGZWinBtn) == cGZWinBtn::kSize, "cGZWinBtn: 0x1ec bytes");

// Our tables' addresses as link-time constants (cGZWinBtn.size.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cGZWinBtn_vftable;
extern "C" const OwnedVTable ts2_cGZWinBtn_cGZWin_vftable;
inline const void *cGZWinBtn::OwnVTable() { return &ts2_cGZWinBtn_vftable; }
inline const void *cGZWinBtn::OwnWinVTable() { return &ts2_cGZWinBtn_cGZWin_vftable; }
// The constructor under a C name, for the tests' stand-ins over the callers that build buttons with `new`.
extern "C" const uint8_t cGZWinBtn_Constructor;

// Hook entry points (src/hook/tables/cGZWinBtn.cpp, the tests): each runs the body named, qualified. The button face
// is at +0, so its entries take the object; the cGZWin face's take that face (this = object + 4).
struct cGZWinBtnAdapters {
    static cGZWinBtn *__fastcall Construct(void *memory, void *);
    static void __fastcall Destruct(cGZWinBtn *self, void *);
    static cGZWinBtn *__fastcall DeletingDestructor(cGZWinBtn *self, void *, uint32_t flags);

    static bool __fastcall QueryInterface(cGZWinBtn *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall IsStyleSet(cGZWinBtn *self, void *, uint32_t mask);
    static bool __fastcall SetStyle(cGZWinBtn *self, void *, uint32_t mask, uint32_t on);
    static bool __fastcall SetOn(cGZWinBtn *self, void *);
    static bool __fastcall SetOff(cGZWinBtn *self, void *);
    static bool __fastcall IsOn(cGZWinBtn *self, void *);
    static bool __fastcall SetOnState(cGZWinBtn *self, void *, uint32_t on);
    static bool __fastcall SetImage(cGZWinBtn *self, void *, uint32_t type, cIGZLegacyImage *image, const int32_t *rect);
    static bool __fastcall SetType(cGZWinBtn *self, void *, uint32_t type);
    static int32_t __fastcall GetImageWidth(cGZWinBtn *self, void *);
    static int32_t __fastcall GetImageHeight(cGZWinBtn *self, void *);
    static bool __fastcall GetImageRect(cGZWinBtn *self, void *, int32_t *rect);
    static bool __fastcall SetImageResource(cGZWinBtn *self, void *, cIGZLegacyImage *image);
    static bool __fastcall GetImage(cGZWinBtn *self, void *, cIGZLegacyImage **image);
    static bool __fastcall SetFont(cGZWinBtn *self, void *, cIGZFont *font);
    static bool __fastcall SetFontID(cGZWinBtn *self, void *, uint32_t id);
    static bool __fastcall GetFontID(cGZWinBtn *self, void *, uint32_t *id);
    static bool __fastcall SetColorRGB(cGZWinBtn *self, void *, uint32_t index, uint32_t rgb);
    static bool __fastcall SetColor(cGZWinBtn *self, void *, uint32_t index, int32_t color);
    static bool __fastcall GetColorRGB(cGZWinBtn *self, void *, uint32_t index, uint32_t *rgb);
    static bool __fastcall GetColor(cGZWinBtn *self, void *, uint32_t index, int32_t *color);
    static bool __fastcall ResetColor(cGZWinBtn *self, void *, uint32_t index);
    static bool __fastcall SetAlignment(cGZWinBtn *self, void *, uint32_t alignment);
    static bool __fastcall GetAlignment(cGZWinBtn *self, void *, uint32_t *alignment);
    static bool __fastcall SetMargins(cGZWinBtn *self, void *, uint8_t left, uint8_t top, uint8_t right, uint8_t bottom);
    static bool __fastcall SetMargins2(cGZWinBtn *self, void *, uint32_t horizontal, uint32_t vertical);
    static bool __fastcall GetMargins(cGZWinBtn *self, void *, uint32_t *left, uint32_t *top, uint32_t *right,
                                      uint32_t *bottom);
    static bool __fastcall GetMargins2(cGZWinBtn *self, void *, uint32_t *left, uint32_t *top);
    static bool __fastcall SizeToFit(cGZWinBtn *self, void *);
    static bool __fastcall GetSizeLimits(cGZWinBtn *self, void *, int32_t *limits);
    static bool __fastcall SetTooltip(cGZWinBtn *self, void *, const cIGZString *text);
    static bool __fastcall GetTooltip(cGZWinBtn *self, void *, cIGZString *text);
    static bool __fastcall ClearTooltip(cGZWinBtn *self, void *);
    static bool __fastcall SetTooltipFlags(cGZWinBtn *self, void *, uint32_t flags);
    static bool __fastcall GetTooltipFlags(cGZWinBtn *self, void *, uint32_t *flags);
    static bool __fastcall SetTooltipOffset(cGZWinBtn *self, void *, int16_t x, int16_t y);
    static bool __fastcall GetTooltipOffset(cGZWinBtn *self, void *, int32_t *x, int32_t *y);
    static bool __fastcall SetTooltipColor(cGZWinBtn *self, void *, uint32_t index, uint8_t r, uint8_t g, uint8_t b);
    static bool __fastcall GetTooltipColor(cGZWinBtn *self, void *, uint32_t index, uint8_t *r, uint8_t *g, uint8_t *b);
    static bool __fastcall Flash(cGZWinBtn *self, void *, int32_t count, uint32_t interval);
    static bool __fastcall SetSound(cGZWinBtn *self, void *, uint32_t index, uint32_t sound);
    static uint32_t __fastcall GetSound(cGZWinBtn *self, void *, uint32_t index);
    static uint32_t __fastcall SetButtonID(cGZWinBtn *self, void *, uint32_t id);
    static uint32_t __fastcall GetButtonID(cGZWinBtn *self, void *);
    static bool __fastcall SetCaption(cGZWinBtn *self, void *, const cIGZString *caption);
    static cIGZString *__fastcall GetButtonCaption(cGZWinBtn *self, void *);
    static bool __fastcall NotifyToggled(cGZWinBtn *self, void *);
    static bool __fastcall NotifyClicked(cGZWinBtn *self, void *);

    static bool __fastcall SetStyleBits(cGZWinBtn *self, void *, uint32_t mask, uint32_t on);
    static bool __fastcall HideTooltip(cGZWinBtn *self, void *);
    static bool __fastcall Layout(cGZWinBtn *self, void *, int32_t width, int32_t height);
    static void __fastcall PlayEffect(cGZWinBtn *self, void *, uint32_t index);
    static bool __fastcall ShowTooltip(cGZWinBtn *self, void *);
    static void __fastcall UpdateTextExtent(cGZWinBtn *self, void *);
    static void __fastcall PlaceText(cGZWinBtn *self, void *, const int32_t *rect);
    static bool __fastcall DrawImage(cGZWinBtn *self, void *);
    static bool __fastcall DrawBevel(cGZWinBtn *self, void *);
    static void __fastcall DrawCaption(cGZWinBtn *self, void *);

    static bool __fastcall DoMessage(cGZWin *face, void *, cGZMessage *message);
    static bool __fastcall Activate(cGZWin *face, void *);
    static bool __fastcall Teardown(cGZWin *face, void *);
    static void __fastcall SetArea(cGZWin *face, void *, int32_t left, int32_t top, int32_t right, int32_t bottom);
    static uint32_t __fastcall SetFlag(cGZWin *face, void *, uint32_t mask, uint32_t value);
    static void __fastcall SetKey(cGZWin *face, void *, uint32_t key);
    static bool __fastcall Draw(cGZWin *face, void *);
    static bool __fastcall OnKeyDown(cGZWin *face, void *, uint32_t key, uint32_t modifiers);
    static bool __fastcall OnKeyUp(cGZWin *face, void *, uint32_t key, uint32_t modifiers);
    static bool __fastcall OnMouseDown(cGZWin *face, void *, int32_t x, int32_t y, uint32_t keys);
    static bool __fastcall OnMouseDownR(cGZWin *face, void *, int32_t x, int32_t y, uint32_t keys);
    static bool __fastcall OnMouseUp(cGZWin *face, void *, int32_t x, int32_t y, uint32_t keys);
    static bool __fastcall OnMouseUpR(cGZWin *face, void *, int32_t x, int32_t y, uint32_t keys);
    static bool __fastcall OnMouseMove(cGZWin *face, void *, int32_t x, int32_t y, uint32_t keys);
    static bool __fastcall OnCaptureChanged(cGZWin *face, void *, ifaces::cIGZWin *oldCapture, ifaces::cIGZWin *newCapture);
    static bool __fastcall OnMouseEnter(cGZWin *face, void *, uint32_t keys);
    static bool __fastcall OnMouseExit(cGZWin *face, void *, uint32_t keys);
    // 0x628ebc: the cGZWin face's slot 78, the game's thunk onto GetID (the game's derived tables still hold it).
    static uint32_t __fastcall GetButtonIDFromWin(cGZWin *face, void *);
};
