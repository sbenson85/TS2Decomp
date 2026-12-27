#pragma once
#include "game/owned.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cIGZWinText;
class cITSPerson;
namespace callout {
class TextColumn;
}

// cITSWinProcInfluenceScorePopup (iid 0xee9b1f24): the +0x90 face, by which the live panel knows the callout.
class cITSWinProcInfluenceScorePopup : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xee9b1f24;

    virtual cITSWinProcPopup *AsPopup() = 0; // slot 3, folded 0x5d723b (never hooked)
};

// cTSWinProcInfluenceScorePopup (0xb8 bytes; RVAs 1.18.0.187): the callout over the influence bar: how influential the
// selected Sim is, the influence there is to spend and what the next level still takes.
//   +0x00 cTSWinProcPopup (the game's vtable 0xdf81a0, 30 slots; +0x08 0xdf821c)
//   +0x90 cITSWinProcInfluenceScorePopup (0xdf8274, 4 slots)
//
// A real class. Its constructor is hooked for the game's cTSWinProcLivePanel, so nothing reaches the game's tables.
class cTSWinProcInfluenceScorePopup : public cTSWinProcPopup, public cITSWinProcInfluenceScorePopup {
public:
    static constexpr uint32_t kSize = 0xb8;
    static constexpr uint32_t kDefaultScript = 0x49065030;
    static constexpr uint32_t kOriginalVTable = 0xdf81a0;
    static constexpr uint32_t kOriginalPopupVTable = 0xdf821c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf8274;
    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnFaceVTable();

    // The windows of the script besides callout::Control's. The name text names the Sim.
    enum Control : uint32_t {
        kLevelIcon = 0xa005, // beside the text about the level
        kLevelText = 0xa006,
        kNextLevelText = 0xa009, // what the next level still takes
        kPointsText = 0xa00a,
    };

    explicit cTSWinProcInfluenceScorePopup(uint32_t scriptInstance); // 0x7598b1
    ~cTSWinProcInfluenceScorePopup() noexcept override;              // 0x759a33 (deleting: 0x759bb7)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x75c312
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }

    // cTSWinProcPopup
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x75ce13: attached
    uint32_t GetScriptInstance() override;                                        // slot 25, 0x759c3f
    void OnBeforeShow() override;                                                 // slot 26, 0x75b2e4: fills the texts

    cITSWinProcPopup *AsPopup() override { return this; }

    // DEVIATION(init): 0x7598b1 leaves the measures of the script unset, and 0x75ce13 the margin of one without the frame.
    int32_t mIntroGap = 0;        // +0x94: from the header down to the introduction
    int32_t mIntroIconOffset = 0; // +0x98: from the introduction's top down to its icon's
    int32_t mNameGap = 0;         // +0x9c: from the header's frame down to the name
    int32_t mPointsGap = 0;       // +0xa0: from the level down to the points
    int32_t mNextLevelGap = 0;    // +0xa4: from the points down to the text about the next level
    int32_t mFooterGap = 0;       // +0xa8: from that text down to the footer's frame
    int32_t mBottomMargin = 0;    // +0xac: below the footer's frame
    uint32_t mScriptInstance;     // +0xb0: 0 for kDefaultScript

private:
    void ShowLevel(callout::TextColumn &column, cITSPerson *person);
    void ShowPoints(callout::TextColumn &column, cITSPerson *person);
    void ShowNextLevel(callout::TextColumn &column, cITSPerson *person);
};
static_assert(sizeof(cTSWinProcInfluenceScorePopup) == cTSWinProcInfluenceScorePopup::kSize, "size");
static_assert(offsetof(cTSWinProcInfluenceScorePopup, mIntroGap) == 0x94, "layout");
static_assert(offsetof(cTSWinProcInfluenceScorePopup, mPointsGap) == 0xa0, "layout");
static_assert(offsetof(cTSWinProcInfluenceScorePopup, mBottomMargin) == 0xac, "layout");
static_assert(offsetof(cTSWinProcInfluenceScorePopup, mScriptInstance) == 0xb0, "layout");

extern "C" const uint8_t cTSWinProcInfluenceScorePopup_Constructor; // 0x7598b1
extern "C" const uint8_t cTSWinProcInfluenceScorePopup_Destructor;  // 0x759a33

extern "C" const OwnedVTable ts2_cTSWinProcInfluenceScorePopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcInfluenceScorePopup_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcInfluenceScorePopup_own_vftable;
inline const void *cTSWinProcInfluenceScorePopup::OwnVTable() { return &ts2_cTSWinProcInfluenceScorePopup_vftable; }
inline const void *cTSWinProcInfluenceScorePopup::OwnPopupVTable() { return &ts2_cTSWinProcInfluenceScorePopup_popup_vftable; }
inline const void *cTSWinProcInfluenceScorePopup::OwnFaceVTable() { return &ts2_cTSWinProcInfluenceScorePopup_own_vftable; }
