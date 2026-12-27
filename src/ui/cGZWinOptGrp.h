#pragma once
#include <cstddef>
#include <cstdint>

#include "game/vtable.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinOptGrp.h"
#include "gz/cGZWin.h"
#include "gz/cRZAutoRefCount.h"

class cIGZFont;

// Intermediate face base so cIGZWinOptGrp::IsFlagSet (slot 4, mOptGrpFlags) does not override cGZWin::IsFlagSet
// (slot 82, mFlags), which shares the exact same C++ signature.
class cGZWinOptGrpFaceBase : public cIGZWinOptGrp {
public:
    bool IsFlagSet(uint32_t mask) override; // slot 4 (thunk 0x95b544 -> 0x936a5c)
};

// cGZWinOptGrp: an option-group (radio-button group) control with optional caption label, background image/fill,
// four-sided outline, and automatic/manual child layout (RVAs 1.18.0.187). Created by cGZWinOptGrp::Create (0x95b2b2,
// COM class 0xa1336cc1), cGZWinCtrlMgr::CreateOptionGroup (0x94b95e), and cGZWinCtrlMgr::CreateDefaultControl
// (0x94af1f, kTypeOptionGroup).
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xe57d14, 173 slots), cIGZWinOptGrp at +0xf8 (vtable 0xe57fcc, 38 slots).
// Size 0x14c (the deleting destructor frees 0x14c bytes).
class cGZWinOptGrp : public cGZWin, public cGZWinOptGrpFaceBase {
public:
    static constexpr uint32_t kVTable = 0xe57d14;       // cGZWin face
    static constexpr uint32_t kOptGrpVTable = 0xe57fcc; // cIGZWinOptGrp face at +0xf8
    static constexpr uint32_t kSize = 0x14c;
    static constexpr uint32_t kClassId = 0xa1336cc1;

    static constexpr uint32_t kAutofillAutomatic = 0;
    static constexpr uint32_t kAutofillManual = 1;
    static constexpr uint32_t kDefaultAutofillSize = 0x80;

    static constexpr uint32_t kCaptionLabelId = 0x02e3a3e5;
    static constexpr uint32_t kControlTypeText = 0x48963e33;
    static constexpr uint32_t kControlTypeButton = 0xa8963e4b;
    static constexpr uint32_t kPrimaryFontId = 0xc8963c5c;
    static constexpr uint32_t kFallbackFontId = 0x68963c4c;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kNotifySelectionChanged = 0x88710f1c;

    static constexpr uint32_t kColorCount = 9;
    static constexpr uint32_t kUnsetColor = 0x00ff00ff; // original .data constant at 0x1062244 (read-only)

    // Internal flag bits in mOptGrpFlags (+0xfc), alongside cIGZWinOptGrp::kFlag* (0x1..0x8).
    static constexpr uint32_t kFlagCustomLabelNormalColor = 0x00100000;
    static constexpr uint32_t kFlagCustomLabelDisabledColor = 0x00400000;
    static constexpr uint32_t kFlagCustomButtonNormalColor = 0x01000000;
    static constexpr uint32_t kFlagCustomButtonHilitedColor = 0x02000000;
    static constexpr uint32_t kFlagCustomButtonDisabledColor = 0x04000000;

    static const void *OwnVTable();
    static const void *OwnOptGrpVTable();

    static cIGZWinOptGrp *__cdecl Create(); // 0x95b2b2: COM class 0xa1336cc1 factory

    cGZWinOptGrp();                    // 0x95b137
    ~cGZWinOptGrp() noexcept override; // 0x95b1d5 (deleting: slot 170, 0x95b213)
    cGZWinOptGrp(const cGZWinOptGrp &) = delete;
    cGZWinOptGrp &operator=(const cGZWinOptGrp &) = delete;

    // cIGZUnknown, shared by both faces (the compiler emits the +0xf8 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x95b829 (thunk 0x95b861)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded 0x15e520; thunk 0x5c51e5)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619; thunk 0x5c6ab7)

    // cGZWin overrides.
    bool Activate() override;                                                     // 4, 0x95b59e
    bool Teardown() override;                                                     // 5, 0x95bcc3
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // 64, 0x95b86c
    uint32_t SetFlag(uint32_t mask, uint32_t value) override;                     // 83, 0x95ba91
    bool SetCaption(const cIGZString *text) override;                             // 90, 0x95b9d9
    bool Draw() override;                                                         // 101, 0x95b2fb
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;                    // 151 (folded 0x937545)
    bool OnKeyUp(uint32_t key, uint32_t modifiers) override;                      // 152 (folded 0x93755f)
    bool OnCommand(uint32_t commandId, uint32_t param) override;                  // 165, 0x95b2d9

    // cIGZWinOptGrp (the face at +0xf8; slot 4 IsFlagSet is provided by cGZWinOptGrpFaceBase).
    ifaces::cIGZWin *GetWindow() override
    {
        return reinterpret_cast<ifaces::cIGZWin *>(static_cast<cGZWin *>(this));
    } // 3 (folded 0x5b8509)
    bool SetFlag(uint32_t mask, bool on) override;                                // 5, 0x95c4d1 (thunk 0x95bbc8)
    bool SetGutters(int32_t x, int32_t y) override;                               // 6, 0x95bb00
    bool GetGutters(int32_t *x, int32_t *y) override;                             // 7, 0x95b4e5
    bool SetLabelFont(cIGZFont *font) override;                                   // 8, 0x95bb1b
    bool SetButtonFont(cIGZFont *font) override;                                  // 9, 0x95b963
    bool GetLabelFontId(uint32_t *fontId) override;                               // 10, 0x95b4fe
    bool SetLabelFontId(uint32_t fontId) override;                                // 11, 0x95bb95
    bool GetButtonFontId(uint32_t *fontId) override;                              // 12, 0x95b453
    bool SetButtonFontId(uint32_t fontId) override;                               // 13, 0x95b9a6
    bool SetColor(uint32_t index, uint32_t color) override;                       // 14, 0x95bad9
    bool GetColor(uint32_t index, uint32_t *native) override;                     // 15, 0x95b4b2
    bool GetColorRGB(uint32_t index, uint32_t *rgb) override;                     // 16, 0x95b48e
    bool GetColorRGBValue(uint32_t index, uint32_t *rgb) override;                // 17, 0x95b461
    bool SetColorRGB(uint32_t index, uint32_t rgb) override;                      // 18, 0x95ba37
    bool SetColorRGBValue(uint32_t index, uint32_t rgb) override;                 // 19, 0x95ba22
    bool ResetColor(uint32_t index) override;                                     // 20, 0x95b269
    int32_t GetInitialSelection() override { return static_cast<int32_t>(mSelection); } // 21 (folded 0x148ba0)
    bool SetInitialSelection(uint32_t index) override;                            // 22, 0x95bc1c
    bool AddOption(int32_t first, const cRZString *label, int32_t second, cIGZLegacyImage *image,
                   const int32_t *rect) override;                                 // 23, 0x95b61e
    bool RemoveOption(int32_t optionId) override;                                 // 24, 0x95b759
    bool MoveOption(int32_t first, int32_t x, int32_t y) override;                // 25, 0x95b7a7
    bool SetOptionSize(int32_t first, int32_t x, int32_t y) override;             // 26, 0x95b7e8
    bool GetOption(int32_t first, cIGZWinOptionItem **option) override;           // 27, 0x95b526
    bool SetBackImage(cIGZLegacyImage *image) override;                           // 28, 0x95b93a
    bool SetOutlineColors(uint32_t first, uint32_t second, uint32_t third, uint32_t fourth) override; // 29, 0x95bbd3
    bool GetOutlineColors(uint32_t *first, uint32_t *second, uint32_t *third, uint32_t *fourth) override; // 30, 0x95b54f
    bool SetUnidentified100(uint32_t value) override { mUnidentified100 = value; return true; } // 31 (folded 0x1eefc0)
    bool SizeToFit() override;                                                    // 32, 0x95b235
    bool UnidentifiedSlot33(uint32_t /*arg*/) override { return false; }          // 33 (folded 0x18a7a0)
    bool UnidentifiedSlot34(uint32_t /*arg*/) override { return false; }          // 34 (folded 0x18a7a0)
    bool GetSizeLimits(int32_t *limits) override;                                 // 35, 0x95b50c
    void SetAutofill(uint32_t type, uint32_t size) override;                      // 36, 0x95b920
    bool GetAutofill(uint32_t *type, uint32_t *size) override;                    // 37, 0x95b43c

    // Non-virtual internal helpers and VisitChildren callbacks.
    bool IsOptGrpFlagSet(uint32_t mask) const { return (mOptGrpFlags & mask) != 0; }
    bool EnsureButtonFont();                             // 0x95bd09
    bool EnsureLabelFont();                              // 0x95bdcf
    bool CreateCaptionLabel();                           // 0x95be7e
    bool ComputeAutomaticSizeLimits(int32_t *limits);    // 0x95c08e
    bool ComputeManualSizeLimits(int32_t *limits);       // 0x95c298
    bool LayoutChildren(int32_t width, int32_t height);  // 0x95c34c
    void ApplyButtonColors();                            // 0x95c53b
    bool UpdateButtonColorFlags();                       // 0x95c563
    bool UpdateLabelColorFlags();                        // 0x95c5d7
    bool ApplyLabelColors();                             // 0x95c63d

    static bool __cdecl ApplyButtonColorsCallback(cIGZWin *parent, uint32_t childId, void *face,
                                                  void *userData); // 0x95bf81
    static bool __cdecl SetChildFontCallback(cIGZWin *parent, uint32_t childId, void *face,
                                             void *userData);      // 0x95c060
    static bool __cdecl SetChildEnabledCallback(cIGZWin *parent, uint32_t childId, void *face,
                                                void *userData);   // 0x95c06e

    uint32_t mOptGrpFlags;        // +0x0fc kFlag* mask (0xb at construction: maincaption|itemcaption|outline)
    // Unused: cleared by the ctor (0x95b137) and set by cIGZWinOptGrp slot 31 (folded 0x1eefc0); nothing in
    // cGZWinOptGrp reads it.
    uint32_t mUnidentified100;    // +0x100
    uint32_t mAutofillType;       // +0x104 0 = automatic, 1 = manual
    uint32_t mAutofillSize;       // +0x108 automatic column height limit (0x80 at construction)
    uint8_t mGutterX;             // +0x10c horizontal gutter (4 at construction)
    uint8_t mGutterY;             // +0x10d vertical gutter (4 at construction)
    uint32_t mSelection;          // +0x110 currently selected option window id
    cIGZLegacyImage *mBackImage;  // +0x114 counted background image (released in Teardown)
    uint32_t mLabelFontId;        // +0x118 font id for the caption label
    uint32_t mButtonFontId;       // +0x11c font id for option buttons
    cRZAutoRefCount<cIGZFont> mLabelFont;  // +0x120 counted label font (cleared in Teardown, released by member dtor)
    cRZAutoRefCount<cIGZFont> mButtonFont; // +0x124 counted button font (cleared in Teardown, released by member dtor)
    uint32_t mColors[kColorCount]; // +0x128 RGB colors: 0..1 label, 2..4 button (kUnsetColor), 5..8 outline (0)
};

static_assert(offsetof(cGZWinOptGrp, mOptGrpFlags) == 0xfc, "cGZWinOptGrp layout");
static_assert(offsetof(cGZWinOptGrp, mUnidentified100) == 0x100, "cGZWinOptGrp layout");
static_assert(offsetof(cGZWinOptGrp, mAutofillType) == 0x104, "cGZWinOptGrp layout");
static_assert(offsetof(cGZWinOptGrp, mAutofillSize) == 0x108, "cGZWinOptGrp layout");
static_assert(offsetof(cGZWinOptGrp, mGutterX) == 0x10c, "cGZWinOptGrp layout");
static_assert(offsetof(cGZWinOptGrp, mGutterY) == 0x10d, "cGZWinOptGrp layout");
static_assert(offsetof(cGZWinOptGrp, mSelection) == 0x110, "cGZWinOptGrp layout");
static_assert(offsetof(cGZWinOptGrp, mBackImage) == 0x114, "cGZWinOptGrp layout");
static_assert(offsetof(cGZWinOptGrp, mLabelFontId) == 0x118, "cGZWinOptGrp layout");
static_assert(offsetof(cGZWinOptGrp, mButtonFontId) == 0x11c, "cGZWinOptGrp layout");
static_assert(offsetof(cGZWinOptGrp, mLabelFont) == 0x120, "cGZWinOptGrp layout");
static_assert(offsetof(cGZWinOptGrp, mButtonFont) == 0x124, "cGZWinOptGrp layout");
static_assert(offsetof(cGZWinOptGrp, mColors) == 0x128, "cGZWinOptGrp layout");
static_assert(sizeof(cGZWinOptGrp) == cGZWinOptGrp::kSize, "cGZWinOptGrp: 0x14c bytes");

// Our tables' addresses as link-time constants (cGZWinOptGrp.size.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cGZWinOptGrp_vftable;
extern "C" const OwnedVTable ts2_cGZWinOptGrp_cIGZWinOptGrp_vftable;
inline const void *cGZWinOptGrp::OwnVTable() { return &ts2_cGZWinOptGrp_vftable; }
inline const void *cGZWinOptGrp::OwnOptGrpVTable() { return &ts2_cGZWinOptGrp_cIGZWinOptGrp_vftable; }
// The constructor under a C name, for test stand-ins over callers that build option groups with `new`.
extern "C" const uint8_t cGZWinOptGrp_Constructor;
