#pragma once
#include "game/owned.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cIGZWin;
class cITSPerson;
class cITSWantInstance;
class cRZString;
namespace callout {
class TextColumn;
}

// cITSWinProcAspirationScorePopup (iid 0x6dd54721): the +0x90 face, by which the live panel knows the callout.
class cITSWinProcAspirationScorePopup : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6dd54721;

    virtual cITSWinProcPopup *AsPopup() = 0; // slot 3, folded 0x5d723b (never hooked)
};

// cTSWinProcAspirationScorePopup (0xc0 bytes; RVAs 1.18.0.187): the callout over the aspiration bar: how the selected
// Sim does by their primary aspiration, and the Sim's lifetime want with its picture.
//   +0x00 cTSWinProcPopup (the game's vtable 0xdf80a4, 30 slots; +0x08 0xdf8120)
//   +0x90 cITSWinProcAspirationScorePopup (0xdf8178, 4 slots)
//
// A real class. Its constructor is hooked for the game's cTSWinProcLivePanel, so nothing reaches the game's tables.
class cTSWinProcAspirationScorePopup : public cTSWinProcPopup, public cITSWinProcAspirationScorePopup {
public:
    static constexpr uint32_t kSize = 0xc0;
    static constexpr uint32_t kDefaultScript = 0x4906502a;
    static constexpr uint32_t kOriginalVTable = 0xdf80a4;
    static constexpr uint32_t kOriginalPopupVTable = 0xdf8120;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf8178;
    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnFaceVTable();

    // The windows of the script besides callout::Control's. The name text names the Sim.
    enum Control : uint32_t {
        kLevelIcon = 0xa005, // beside the text about the score
        kLevelText = 0xa006,
        kWantHeading = 0xa009,
        kWantPanel = 0xa00a, // the lifetime want: the next four
        kWantPicture = 0xa00b, // its image has the shape the picture is cut to
        kWantDescription = 0xa00c,
        kWantMark = 0xa00d, // shown beside the picture for a want with an id
        kWantTip = 0xa00e,
    };

    explicit cTSWinProcAspirationScorePopup(uint32_t scriptInstance); // 0x759871
    ~cTSWinProcAspirationScorePopup() noexcept override;              // 0x759a17 (deleting: 0x759b95)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x75c2bf
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }

    // cTSWinProcPopup
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x75cb94: attached
    uint32_t GetScriptInstance() override;                                        // slot 25, 0x759c2e
    void OnBeforeShow() override;                                                 // slot 26, 0x75a5be: fills the texts

    cITSWinProcPopup *AsPopup() override { return this; }

    // DEVIATION(init): 0x759871 leaves the measures of the script unset, and 0x75cb94 the margin of one without the frame.
    int32_t mIntroGap = 0;           // +0x94: from the header down to the introduction
    int32_t mIntroIconOffset = 0;    // +0x98: from the introduction's top down to its icon's
    int32_t mNameGap = 0;            // +0x9c: from the header's frame down to the name
    int32_t mFooterGap = 0;          // +0xa0: from the want's panel down to the footer's frame
    int32_t mWantHeadingGap = 0;     // +0xa4: from the level down to the want's heading
    int32_t mWantTipGap = 0;         // +0xa8: from the want's description down to its tip
    int32_t mMinWantPanelHeight = 0; // +0xac: the script's own
    int32_t mWantPanelGap = 0;       // +0xb0: from the heading down to the want's panel
    int32_t mBottomMargin = 0;       // +0xb4: below the footer's frame
    uint32_t mScriptInstance;        // +0xb8: 0 for kDefaultScript

private:
    void ShowLevel(callout::TextColumn &column, cITSPerson *person, uint32_t aspiration);
    void ShowLifetimeWant(callout::TextColumn &column, cITSWantInstance *want, const cRZString &name);
    void ShowWantPicture(cITSWantInstance *want);
    void ShowWantTexts(cIGZWin *panel, cITSWantInstance *want);
};
static_assert(sizeof(cTSWinProcAspirationScorePopup) == cTSWinProcAspirationScorePopup::kSize, "size");
static_assert(offsetof(cTSWinProcAspirationScorePopup, mIntroGap) == 0x94, "layout");
static_assert(offsetof(cTSWinProcAspirationScorePopup, mFooterGap) == 0xa0, "layout");
static_assert(offsetof(cTSWinProcAspirationScorePopup, mMinWantPanelHeight) == 0xac, "layout");
static_assert(offsetof(cTSWinProcAspirationScorePopup, mBottomMargin) == 0xb4, "layout");
static_assert(offsetof(cTSWinProcAspirationScorePopup, mScriptInstance) == 0xb8, "layout");

extern "C" const uint8_t cTSWinProcAspirationScorePopup_Constructor; // 0x759871
extern "C" const uint8_t cTSWinProcAspirationScorePopup_Destructor;  // 0x759a17

extern "C" const OwnedVTable ts2_cTSWinProcAspirationScorePopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAspirationScorePopup_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAspirationScorePopup_own_vftable;
inline const void *cTSWinProcAspirationScorePopup::OwnVTable() { return &ts2_cTSWinProcAspirationScorePopup_vftable; }
inline const void *cTSWinProcAspirationScorePopup::OwnPopupVTable() { return &ts2_cTSWinProcAspirationScorePopup_popup_vftable; }
inline const void *cTSWinProcAspirationScorePopup::OwnFaceVTable() { return &ts2_cTSWinProcAspirationScorePopup_own_vftable; }
