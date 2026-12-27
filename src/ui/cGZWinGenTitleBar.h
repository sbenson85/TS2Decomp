#pragma once
#include <cstddef>
#include <cstdint>

#include "game/owned.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cGZWinFlatRect.h"

class cIGZBuffer;
class cIGZString;

// cIGZWinGenTitleBar (iid 0x37c86704, 6 slots): the title-bar-specific face at +0x110 of cGZWinGenTitleBar
// (vtable 0xe54ae4).
class cIGZWinGenTitleBar : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x37c86704;

    virtual bool GetDisplayCaption(cIGZString **out) = 0;                                       // slot 3, 0x9386d5
    virtual bool GetMargins(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom) = 0;  // slot 4, 0x93873a
    virtual bool GetFontInterface(uint32_t iid, void **out) = 0;                                // slot 5, 0x6279f7
};

// cGZWinGenTitleBar: the caption bar across the top of a cGZWinGen, a flat rectangle with a clipped title caption
// and close, min/max, and go-back buttons (RVAs 1.18.0.187).
//
// Faces (RTTI order): cGZWinFlatRect (+0 vtable 0xe547d8, 173 slots; +0xf8 cIGZWinFlatRect vtable 0xe54a90, 20 slots),
// cIGZWinGenTitleBar at +0x110 (vtable 0xe54ae4, 6 slots). Size 0x13c (deleting destructor 0x937d2e frees 0x13c).
class cGZWinGenTitleBar : public cGZWinFlatRect, public cIGZWinGenTitleBar {
public:
    static constexpr uint32_t kVTable = 0xe547d8;         // cGZWin face (+0)
    static constexpr uint32_t kFlatRectVTable = 0xe54a90; // cIGZWinFlatRect face (+0xf8)
    static constexpr uint32_t kTitleBarVTable = 0xe54ae4; // cIGZWinGenTitleBar face (+0x110)
    static constexpr uint32_t kSize = 0x13c;
    static const void *OwnVTable();
    static const void *OwnFlatRectVTable();
    static const void *OwnTitleBarVTable();

    // Button visibility/disabled bits in mTitleFlags (SetButtonFlags 0x93910d) and custom text colour bit.
    static constexpr uint32_t kButtonCloseVisible = 0x1;
    static constexpr uint32_t kButtonMinMaxVisible = 0x2;
    static constexpr uint32_t kButtonGoBackVisible = 0x4;
    static constexpr uint32_t kButtonCloseDisabled = 0x100;
    static constexpr uint32_t kButtonMinMaxDisabled = 0x200;
    static constexpr uint32_t kButtonGoBackDisabled = 0x400;
    static constexpr uint32_t kFlagCustomTextColor = 0x1000;

    // Button child window IDs (shared with cGZWinGen::kResultClose / kResultGoBack).
    static constexpr uint32_t kCloseButtonId = 0x42b7c353;
    static constexpr uint32_t kMinMaxButtonId = 0x42b7c354;
    static constexpr uint32_t kGoBackButtonId = 0x42b7c355;

    // Control manager resource IDs.
    static constexpr uint32_t kTitleFontId = 0xe2b14587;
    static constexpr uint32_t kButtonSheetId = 0xe2b14589;
    static constexpr uint32_t kEllipsisStringId = 0x5377be31;

    static constexpr int32_t kMargin = 4;
    static constexpr int32_t kMinWidth = 128;
    static constexpr uint32_t kFontDefaultColor = 0x08000000u;

    cGZWinGenTitleBar();                    // 0x937be9
    ~cGZWinGenTitleBar() noexcept override; // 0x937cd3 (deleting: slot 170, 0x937d2e)
    cGZWinGenTitleBar(const cGZWinGenTitleBar &) = delete;
    cGZWinGenTitleBar &operator=(const cGZWinGenTitleBar &) = delete;

    // cIGZUnknown, shared across all three faces (+0, +0xf8, +0x110).
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x938d2f (+0xf8 0x938d68, +0x110 0x938d5d)
    uint32_t AddRef() override { return cGZWin::AddRef(); }
    uint32_t Release() override { return cGZWin::Release(); }

    // cGZWin / cGZWinFlatRect overrides (+0 and +0xf8).
    bool Activate() override;                                                        // slot 4, 0x93893c
    bool Teardown() override;                                                        // slot 5, 0x939582
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // slot 64, 0x938fc0
    bool SetCaption(const cIGZString *text) override;                                // slot 90, 0x9390a5
    bool Draw() override;                                                            // slot 101, 0x938609
    bool FitToArea(const cGZRect *area) override;                                    // +0xf8 slot 17, 0x937f0d

    // cIGZWinGenTitleBar (+0x110).
    bool GetDisplayCaption(cIGZString **out) override;                                      // slot 3, 0x9386d5
    bool GetMargins(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom) override; // slot 4, 0x93873a
    bool GetFontInterface(uint32_t iid, void **out) override;                               // slot 5, folded 0x6279f7

    // Non-virtual methods called by cGZWinGen and internal helpers.
    bool GetMinSize(int32_t *minWidth, int32_t *minHeight);                                            // 0x93875a
    bool IsTitleFlagSet(uint32_t mask) const { return (mTitleFlags & mask) != 0; }                     // 0x9387ba
    bool SetButtonFlags(uint32_t flag, bool on);                                                       // 0x93910d
    bool SetFont(cIGZFont *font);                                                                      // 0x9391c9
    bool UpdateDisplayCaption();                                                                       // 0x93962a
    bool CreateButton(uint32_t buttonId, cIGZBuffer *image, cGZRect *imageRect, cIGZWinBtn **outBtn);  // 0x9399f2
    bool LayoutButtons();                                                                              // 0x93a1e9

    uint32_t mTitleFlags;                        // +0x114 kButton* and kFlagCustomTextColor bits
    cIGZFont *mFont;                             // +0x118 counted
    uint32_t mTextColor;                         // +0x11c colour when kFlagCustomTextColor is set
    cRZAutoRefCount<cRZString> mDisplayCaption;  // +0x120 clipped caption drawn in Draw()
    int32_t mCaptionX;                           // +0x124 left offset of caption in local area
    int32_t mCaptionY;                           // +0x128 top offset of caption in local area
    int32_t mCaptionRight;                       // +0x12c right limit for caption (left of leftmost visible button)
    cIGZWinBtn *mCloseButton;                    // +0x130 counted
    cIGZWinBtn *mMinMaxButton;                   // +0x134 counted
    cIGZWinBtn *mGoBackButton;                   // +0x138 counted
};
static_assert(offsetof(cGZWinGenTitleBar, mTitleFlags) == 0x114, "cGZWinGenTitleBar layout");
static_assert(offsetof(cGZWinGenTitleBar, mFont) == 0x118, "cGZWinGenTitleBar layout");
static_assert(offsetof(cGZWinGenTitleBar, mTextColor) == 0x11c, "cGZWinGenTitleBar layout");
static_assert(offsetof(cGZWinGenTitleBar, mDisplayCaption) == 0x120, "cGZWinGenTitleBar layout");
static_assert(offsetof(cGZWinGenTitleBar, mCaptionX) == 0x124, "cGZWinGenTitleBar layout");
static_assert(offsetof(cGZWinGenTitleBar, mCaptionY) == 0x128, "cGZWinGenTitleBar layout");
static_assert(offsetof(cGZWinGenTitleBar, mCaptionRight) == 0x12c, "cGZWinGenTitleBar layout");
static_assert(offsetof(cGZWinGenTitleBar, mCloseButton) == 0x130, "cGZWinGenTitleBar layout");
static_assert(offsetof(cGZWinGenTitleBar, mMinMaxButton) == 0x134, "cGZWinGenTitleBar layout");
static_assert(offsetof(cGZWinGenTitleBar, mGoBackButton) == 0x138, "cGZWinGenTitleBar layout");
static_assert(sizeof(cGZWinGenTitleBar) == cGZWinGenTitleBar::kSize, "cGZWinGenTitleBar is 0x13c bytes");

extern "C" const uint8_t cGZWinGenTitleBar_Constructor; // constructor address for caller test stand-ins
extern "C" const OwnedVTable ts2_cGZWinGenTitleBar_vftable;
extern "C" const OwnedVTable ts2_cGZWinGenTitleBar_cIGZWinFlatRect_vftable;
extern "C" const OwnedVTable ts2_cGZWinGenTitleBar_cIGZWinGenTitleBar_vftable;
inline const void *cGZWinGenTitleBar::OwnVTable() { return &ts2_cGZWinGenTitleBar_vftable; }
inline const void *cGZWinGenTitleBar::OwnFlatRectVTable() { return &ts2_cGZWinGenTitleBar_cIGZWinFlatRect_vftable; }
inline const void *cGZWinGenTitleBar::OwnTitleBarVTable() { return &ts2_cGZWinGenTitleBar_cIGZWinGenTitleBar_vftable; }
