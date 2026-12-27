#pragma once
// cTSUICASComponentPersonality: Create-a-Sim's panel of the aspiration, the personality and the attractions. RVAs are
// 1.18.0.187.
#include "game/owned.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSUICASComponent.h"
#include "ui/cTSWinProcAspirationDescription.h"

#include <cstddef>
#include <cstdint>

// The sound for each full point (100) a trait has.
TS2_OWNED_STATIC(uint32_t, 10de5ac); // ui_cas_personalityone
TS2_OWNED_STATIC(uint32_t, 10de5b0); // ui_cas_personalitytwo
TS2_OWNED_STATIC(uint32_t, 10de5b4); // ui_cas_personalitythree
TS2_OWNED_STATIC(uint32_t, 10de5b8); // ui_cas_personalityfour
TS2_OWNED_STATIC(uint32_t, 10de5bc); // ui_cas_personalityfive
TS2_OWNED_STATIC(uint32_t, 10de5c0); // ui_cas_personalitysix
TS2_OWNED_STATIC(uint32_t, 10de5c4); // ui_cas_personalityseven
TS2_OWNED_STATIC(uint32_t, 10de5c8); // ui_cas_personalityeight
TS2_OWNED_STATIC(uint32_t, 10de5cc); // ui_cas_personalitynine
TS2_OWNED_STATIC(uint32_t, 10de5d0); // ui_cas_personalityten

namespace nTSUICAS {

// What a panel of the personality is asked for: a face without functions or data of its own.
class cITSUICASComponentPersonality {
public:
    static constexpr uint32_t kIid = 0x0c6bf669;
};

// cTSUICASComponentPersonality (0x2bc bytes; vtables +0 0xddc764, +0xf8 0xddca44, +0x168 0xddca5c, +0x16c 0xddcab8). The
// COM director makes the panel through Create (src/rz/COMDirectorData.cpp has the class id).
//
// The player gives points to the five traits, up to a total; they make a star sign, and choosing a sign gives the points
// it goes with. An older Sim has an aspiration, two turn-ons and a turn-off.
class cTSUICASComponentPersonality : public cTSUICASComponent, public cITSUICASComponentPersonality {
public:
    static constexpr uint32_t kSize = 0x2bc;
    static constexpr uint32_t kOriginalVTable = 0xddc764;
    static constexpr uint32_t kOriginalHandlerVTable = 0xddca44;
    static constexpr uint32_t kOriginalComponentVTable = 0xddca5c;
    static constexpr uint32_t kOriginalFilterVTable = 0xddcab8;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();
    static cITSUICASComponent *__cdecl Create(); // 0x5eda66: the director's factory

    // The windows of the panel's script. Those of the aspirations, the signs and the traits have a number or'ed in.
    static constexpr uint32_t kAspirationButtons = 0x0cdc0000; // from 1: the aspiration's bit and one
    static constexpr uint32_t kGrowUpButton = 0x0cdc0007;
    static constexpr uint32_t kSignButtons = 0xacdc0000; // from 1, as the next
    static constexpr uint32_t kSignPictures = 0x4cdc0000;
    static constexpr uint32_t kSignName = 0x2be35d53;
    static constexpr uint32_t kTraitBars = 0x4bdeff00; // from 0
    static constexpr uint32_t kPointsLeftBar = 0x4bdeff05;
    static constexpr uint32_t kAspirationControls = 0x2da3d170; // shown for a Sim old enough to choose
    static constexpr uint32_t kGrowUpControls = 0x4da3d18b;     // and for a younger one
    static constexpr uint32_t kDescriptionAnchor = 0x1234abcc;
    static constexpr uint32_t kTraitsPageButton = 0x6fa06348;
    static constexpr uint32_t kAttractionsPageButton = 0x6fa0634e;

    static constexpr uint32_t kTraits = 5;
    static constexpr uint32_t kTurnOns = 2; // the first attractions; then the turn-off
    static constexpr uint32_t kAttractions = 3;
    static constexpr int32_t kNoAttraction = -1;

    // A command to the panel besides cITSWinProcFillBar's. param2: 3 and 4 the traits, 5 the attractions. Nothing in
    // the program sends it; DoMessage (0x5ed7ab) reads it.
    static constexpr uint32_t kShowPage = 0x0fd68111;

    cTSUICASComponentPersonality();                    // 0x5ed441
    ~cTSUICASComponentPersonality() noexcept override; // 0x5ed4e0 (deleting: slot 170, 0x5ed57e)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5ee467
    bool DoMessage(cGZMessage *message) override;            // slot 3, 0x5ed7ab

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override; // slot 3, 0x5ee0ea
    bool Shutdown() override;                    // slot 4, 0x5ee60e
    bool Update(uint32_t time) override;         // slot 5, 0x5ee444: takes the points the player has moved
    bool Open() override;                        // slot 6, 0x5ed5a0
    bool Close() override;                       // slot 7, 0x5ed77d: and the callout
    void NotifyPanels(uint32_t event) override;  // slot 8, 0x5eef91

    // The buttons' handlers.
    void OnAspirationButton(uint32_t buttonId); // 0x5edb67: chooses it and shows what it is
    void OnSignButton(uint32_t buttonId);       // 0x5edfbb: the traits become the sign's
    void OnPageButton(uint32_t buttonId);       // 0x5edd77: the page of the button, the traits' for any other id
    void OnAttractionButton(uint32_t buttonId); // 0x5eddd3: asks for the attraction in that place

    cRZAutoRefCount<cITSWinProcAspirationDescription> mDescription; // +0x290 made when it is first asked for
    cRZAutoRefCount<cITSWinProcStepFillBar> mTraitBars[kTraits];    // +0x294
    cRZAutoRefCount<cITSWinProcStepFillBar> mPointsLeftBar;         // +0x2a8
    // The attractions shown (cTSAttraction::mIndex), each in the place it was chosen for: the Sim's data has no order.
    int32_t mAttractions[kAttractions] = {kNoAttraction, kNoAttraction, kNoAttraction}; // +0x2ac
    bool mTraitsChanged = false; // +0x2b8 by the player, since the last undo step

private:
    bool IsTooYoungToChoose();      // a baby, toddler or child, whose aspiration is to grow up
    bool TakeTraits();              // 0x5ee892: from the bars; whether the Sim changed
    void ShowTrait(uint32_t trait); // the Sim's points on its bar
    void ShowStarSign();            // 0x5eefbc
    void ShowMatchingSigns();       // 0x5ee643
    void ShowSignPicture(uint32_t id, int16_t sign);
    uint32_t SignPicture(int16_t sign) const; // 0x5edaaf: the UI image, 0 for what is no sign
    void ShowDescription(int32_t aspiration, bool tooYoung);
    void StoreAttractions(); // 0x5ee4c0
    void ShowAttractions();  // 0x5eec20
    void ShowAttraction(uint32_t buttonId, uint32_t pictureId, cIGZBuffer *image, const cIGZString *name); // 0x5eea78
};
static_assert(sizeof(cTSUICASComponentPersonality) == cTSUICASComponentPersonality::kSize, "layout");
static_assert(offsetof(cTSUICASComponentPersonality, mDescription) == 0x290, "layout");
static_assert(offsetof(cTSUICASComponentPersonality, mTraitBars) == 0x294, "layout");
static_assert(offsetof(cTSUICASComponentPersonality, mPointsLeftBar) == 0x2a8, "layout");
static_assert(offsetof(cTSUICASComponentPersonality, mAttractions) == 0x2ac, "layout");
static_assert(offsetof(cTSUICASComponentPersonality, mTraitsChanged) == 0x2b8, "layout");

// The game's RVA of slot 0 (src/hook/tables/TSUICAS.cpp).
struct cTSUICASComponentPersonalityAdapters {
    static bool __fastcall QueryInterface(cTSUICASComponentPersonality *self, void *, uint32_t riid, void **ppv);
};

} // namespace nTSUICAS
