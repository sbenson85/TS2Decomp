#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ts/cTSWantInstance.h"
#include "ui/cITSWinProcWantInfoPopup.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cIGZWinBitmap;
class cIGZWinText;

// cTSWinProcWantInfoPopup (0xc0 bytes; RVAs 1.18.0.187): the callout that describes one want or fear of the selected
// Sim: what it is about with the aspiration points and the influence it is worth, a tip, and its two pictures.
//   +0x00 cTSWinProcPopup (the game's vtable 0xde68c0, 31 slots; +0x08 0xde6940)
//   +0x90 cITSWinProcWantInfoPopup (0xde6998, 7 slots)
//
// A real class. Its constructor is hooked for the game's cTSWinProcPanelWantsAndFears, so nothing reaches the game's own
// tables.
class cTSWinProcWantInfoPopup : public cTSWinProcPopup, public cITSWinProcWantInfoPopup {
public:
    static constexpr uint32_t kIID = 0x4dd5420e;
    static constexpr uint32_t kSize = 0xc0;
    static constexpr uint32_t kOriginalVTable = 0xde68c0;
    static constexpr uint32_t kOriginalPopupVTable = 0xde6940;
    static constexpr uint32_t kOriginalWantVTable = 0xde6998;

    static constexpr uint32_t kDefaultScript = 0x49064903;

    // The windows of the callout's script. The texts and lines stand below each other, in the order of their places.
    enum Control : uint32_t {
        kLevel2Mark = 0xa001, // shown for a want of the level 2
        kPicture = 0xa002,    // of the thing the want is about; its image has the shape the picture is cut to
        kIcon = 0xa003,       // the want's second icon, likewise
        kDescriptionText = 0xa004,
        kTipText = 0xa005,
        kTipFrame = 0xa006, // around the tip and all below it
        kTipLine = 0xa007,
        kFooterIcon = 0xa008, // beside the footer
        kFooterText = 0xa009, // a fixed text of the script
        kPointerAbove = 0xa01a, // the callout's pointers, of which one is shown
        kPointerAboveAlternate = 0xa01b,
        kPointerBelow = 0xa02a,
        kBodyAlternate = 0xa0ca, // the callout's two bodies, of which one is shown
        kBody = 0xa0cb,
    };

    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnWantVTable();

    explicit cTSWinProcWantInfoPopup(uint32_t scriptInstance); // 0x662a86
    ~cTSWinProcWantInfoPopup() noexcept override;              // 0x662c73 (deleting: 0x662e36)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6646a0
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cTSWinProcPopup
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x666e44: attached
    uint32_t GetScriptInstance() override;                                        // slot 25, 0x6637e2
    void OnBeforeShow() override;                                                 // slot 26, 0x663a96: fills the window
    void OnBeforeHide() override { mWant = nullptr; }                             // slot 27, 0x663a88
    void UpdateLayout() override;                                                 // slot 28, 0x664738

    virtual void ShowBackground(); // slot 30, 0x6658f8: the body and the pointer that go with the two switches

    // cITSWinProcWantInfoPopup
    cITSWinProcPopup *GetPopup() override { return this; }               // slot 3, folded 0x5d723b
    void SetWant(cITSWantInstance *want) override { mWant = want; }      // slot 4 (folded)
    void SetIsPointerBelow(bool on) override { mIsPointerBelow = on; }   // slot 5, folded 0x46de50
    void SetScoreIsEmpty(bool on) override;                              // slot 6, 0x664b77

    uint32_t mScriptInstance; // +0x94: 0 for kDefaultScript
    // DEVIATION(init): 0x662a86 leaves the six measures of the script unset, and 0x666e44 the first two and the bottom
    // margin of a script without their windows.
    uint32_t mMinDescriptionHeight = 0; // +0x98: the script's own
    int32_t mTipGap = 0;                // +0x9c: from the description down to the tip
    int32_t mBottomMargin = 0;          // +0xa0: below the footer
    int32_t mLineGap = 0;               // +0xa4: from the tip down to the line
    int32_t mFooterGap = 0;             // +0xa8: from the line down to the footer
    int32_t mFooterIconOffset = 0;      // +0xac: from the footer's top down to its icon's
    bool mIsPointerBelow = true;        // +0xb0
    bool mIsAlternate = false;          // +0xb1
    cRZAutoRefCount<cITSWantInstance> mWant;     // +0xb4: while shown
    cRZAutoRefCount<cIGZBuffer> mPictureMask;    // +0xb8
    cRZAutoRefCount<cIGZBuffer> mIconMask;       // +0xbc

private:
    ifaces::cIGZWin *Window() const { return static_cast<ifaces::cIGZWin *>(mWindow.mObject); }
    ifaces::cIGZWin *Child(uint32_t id) const;
    ifaces::cIGZWin *Descendant(uint32_t id) const;
    cRZAutoRefCount<cIGZWinText> TextControl(uint32_t id) const;
    int32_t GapBetween(uint32_t upperId, uint32_t lowerId) const;

    cRZString GetDescription();
    int32_t ShowDescription(cIGZWinText *text);
    int32_t ShowTip(cIGZWinText *text, int32_t top);
    int32_t PlaceFooter(cIGZWinText *text, int32_t top);
    void ShowPicture();
    void ShowIcon();
};

static_assert(sizeof(cTSWinProcWantInfoPopup) == cTSWinProcWantInfoPopup::kSize, "size");
static_assert(offsetof(cTSWinProcWantInfoPopup, mScriptInstance) == 0x94, "layout");
static_assert(offsetof(cTSWinProcWantInfoPopup, mMinDescriptionHeight) == 0x98, "layout");
static_assert(offsetof(cTSWinProcWantInfoPopup, mBottomMargin) == 0xa0, "layout");
static_assert(offsetof(cTSWinProcWantInfoPopup, mFooterIconOffset) == 0xac, "layout");
static_assert(offsetof(cTSWinProcWantInfoPopup, mIsPointerBelow) == 0xb0, "layout");
static_assert(offsetof(cTSWinProcWantInfoPopup, mIsAlternate) == 0xb1, "layout");
static_assert(offsetof(cTSWinProcWantInfoPopup, mWant) == 0xb4, "layout");
static_assert(offsetof(cTSWinProcWantInfoPopup, mIconMask) == 0xbc, "layout");

extern "C" const uint8_t cTSWinProcWantInfoPopup_Constructor; // 0x662a86
extern "C" const uint8_t cTSWinProcWantInfoPopup_Destructor;  // 0x662c73

extern "C" const OwnedVTable ts2_cTSWinProcWantInfoPopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcWantInfoPopup_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcWantInfoPopup_want_vftable;
inline const void *cTSWinProcWantInfoPopup::OwnVTable() { return &ts2_cTSWinProcWantInfoPopup_vftable; }
inline const void *cTSWinProcWantInfoPopup::OwnPopupVTable() { return &ts2_cTSWinProcWantInfoPopup_popup_vftable; }
inline const void *cTSWinProcWantInfoPopup::OwnWantVTable() { return &ts2_cTSWinProcWantInfoPopup_want_vftable; }
