#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cIGZWinText;
class cITSPerson;

// cITSWinProcLTAScorePopup (iid 0x34161833): the +0x90 face, by which the live panel knows the callout.
class cITSWinProcLTAScorePopup : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x34161833;

    virtual cITSWinProcPopup *AsPopup() = 0; // slot 3, folded 0x5d723b (never hooked)
};

// cTSWinProcLTAScorePopup (0xc0 bytes; RVAs 1.18.0.187): the callout over the lifetime aspiration bar: the level the
// selected Sim's lifetime score has reached, the Sim's secondary aspiration and how many aspiration benefits there are
// to choose.
//   +0x00 cTSWinProcPopup (the game's vtable 0xdf8398, 31 slots; +0x08 0xdf8418)
//   +0x90 cITSWinProcLTAScorePopup (0xdf8470, 4 slots)
//
// A real class. Its constructor is hooked for the game's cTSWinProcLivePanel, so nothing reaches the game's tables.
class cTSWinProcLTAScorePopup : public cTSWinProcPopup, public cITSWinProcLTAScorePopup {
public:
    static constexpr uint32_t kSize = 0xc0;
    static constexpr uint32_t kDefaultScript = 0x0bb4001d;
    static constexpr uint32_t kOriginalVTable = 0xdf8398;
    static constexpr uint32_t kOriginalPopupVTable = 0xdf8418;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf8470;
    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnFaceVTable();

    // The windows of the script besides callout::Control's. The header's text names the level, the introduction describes
    // it, and the name text names the secondary aspiration.
    enum Control : uint32_t {
        kAspirationFrame = 0xa005, // behind the text about the secondary aspiration, as high
        kAspirationText = 0xa009,
        kBenefitsText = 0xa00a,
        kFooterTextWithFreeTime = 0xa008, // callout::kFooterText
        // What the callout has without FreeTime, which brought the secondary aspirations and the benefits.
        kFooterTextWithoutFreeTime = 0xb008,
        kAspirationTextWithoutFreeTime = 0xb009,
    };

    explicit cTSWinProcLTAScorePopup(uint32_t scriptInstance); // 0x7598f1
    ~cTSWinProcLTAScorePopup() noexcept override;              // 0x759a4f (deleting: 0x759bd9)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x75c365
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }

    // cTSWinProcPopup
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x75d02f: attached
    uint32_t GetScriptInstance() override;                                        // slot 25, 0x759c50
    void OnBeforeShow() override;                                                 // slot 26, 0x75bbe0: fills the texts

    virtual void ShowScore(cITSPerson *person); // slot 30, 0x75c40b: the captions

    cITSWinProcPopup *AsPopup() override { return this; }

    cRZAutoRefCount<cIGZWinText> mLevelName;        // +0x94: callout::kHeaderText
    cRZAutoRefCount<cIGZWinText> mLevelDescription; // +0x98: callout::kIntroText
    cRZAutoRefCount<cIGZWinText> mAspirationName;   // +0x9c: callout::kNameText
    cRZAutoRefCount<cIGZWinText> mAspirationDescription; // +0xa0: kAspirationText
    cRZAutoRefCount<cIGZWinText> mBenefits;         // +0xa4: kBenefitsText
    uint32_t mScriptInstance;                       // +0xa8: 0 for kDefaultScript
    // DEVIATION(init): 0x7598f1 leaves the measures of the script unset, and 0x75d02f the margin of one without the frame.
    int32_t mNameGap = 0;       // +0xac: from the header's frame down to the name
    int32_t mAspirationGap = 0; // +0xb0: from the name down to the frame. Measured, never used
    int32_t mBenefitsGap = 0;   // +0xb4: from that frame down to the benefits
    int32_t mFooterGap = 0;     // +0xb8: from the benefits down to the footer's frame
    int32_t mBottomMargin = 0;  // +0xbc: below the footer's frame

private:
    void ShowSecondaryAspiration(cITSPerson *person); // 0x75c6d9
};
static_assert(sizeof(cTSWinProcLTAScorePopup) == cTSWinProcLTAScorePopup::kSize, "size");
static_assert(offsetof(cTSWinProcLTAScorePopup, mLevelName) == 0x94, "layout");
static_assert(offsetof(cTSWinProcLTAScorePopup, mBenefits) == 0xa4, "layout");
static_assert(offsetof(cTSWinProcLTAScorePopup, mScriptInstance) == 0xa8, "layout");
static_assert(offsetof(cTSWinProcLTAScorePopup, mNameGap) == 0xac, "layout");
static_assert(offsetof(cTSWinProcLTAScorePopup, mBottomMargin) == 0xbc, "layout");

extern "C" const uint8_t cTSWinProcLTAScorePopup_Constructor; // 0x7598f1
extern "C" const uint8_t cTSWinProcLTAScorePopup_Destructor;  // 0x759a4f

extern "C" const OwnedVTable ts2_cTSWinProcLTAScorePopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLTAScorePopup_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLTAScorePopup_own_vftable;
inline const void *cTSWinProcLTAScorePopup::OwnVTable() { return &ts2_cTSWinProcLTAScorePopup_vftable; }
inline const void *cTSWinProcLTAScorePopup::OwnPopupVTable() { return &ts2_cTSWinProcLTAScorePopup_popup_vftable; }
inline const void *cTSWinProcLTAScorePopup::OwnFaceVTable() { return &ts2_cTSWinProcLTAScorePopup_own_vftable; }
