#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cNotificationHelp1.h"
#include "ts/cTSPerson.h"
#include "ui/ZodiacSigns.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSWinProcReputationDialog.h"
#include "ui/cTSWinProcSimBioPopup.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcPanelPersonality (iid 0x67e17d05, no slots of its own): the +0x14 face, by which the panel is known.
class cITSWinProcPanelPersonality : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x67e17d05;
};

// cTSWinProcPanelPersonality (0x23c bytes; class 0x37e17d03; RVAs 1.18.0.187): the live mode panel with the selected
// Sim's personality: a bar for each of the five traits, the star sign they make, the body shape, and buttons for the
// biography and the reputation. With testing cheats on, the player can drag the traits.
//   +0x00 cRZWinProc4 (the game's vtable 0xde60ac, 25 slots)
//   +0x08 cITSWinProcUCPSubPanel (0xde6114, 16 slots)
//   +0x14 cITSWinProcPanelPersonality (0xde6158, 3 slots)
//   +0x18 cIGZMessageTarget2 (0xde6168, 4 slots)
class cTSWinProcPanelPersonality : public cTSWinProcUCPSubPanel,
                                   public cITSWinProcPanelPersonality,
                                   public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x23c;
    static constexpr uint32_t kClassId = 0x37e17d03;
    static constexpr uint32_t kOriginalVTable = 0xde60ac;
    static constexpr uint32_t kOriginalFaceVTable = 0xde6114;
    static constexpr uint32_t kOriginalPanelVTable = 0xde6158;
    static constexpr uint32_t kOriginalTargetVTable = 0xde6168;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;

    enum Control : uint32_t {
        kOutgoingBar = 0x1001,
        kNiceBar = 0x1002,
        kActiveBar = 0x1003,
        kNeatBar = 0x1004,
        kPlayfulBar = 0x1005,
        kSignPicture = 0x1006,
        kSignButton = 0x1007, // the sign's name is its tooltip
        kFitnessBar = 0x1008,
        kFitMark = 0x1009,
        kNormalMark = 0x100a,
        kFatMark = 0x100b,
        kBiographyButton = 0x100d,
        kReputationButton = 0x100e,
        kInheritedBar = 0xaa, // in a trait's bar
        // The background without the wants and fears beside the
        // panel, and with them (slot 10).
        kWantsHiddenBackground = 0xa001,
        kWantsShownBackground = 0xa002,
    };
    static constexpr int kTraits = 5;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnPanelVTable();
    static const void *OwnTargetVTable();

    cTSWinProcPanelPersonality();                    // 0x65c4b3
    ~cTSWinProcPanelPersonality() noexcept override; // 0x65c604 (deleting: 0x65c737)
    cTSWinProcPanelPersonality(const cTSWinProcPanelPersonality &) = delete;
    cTSWinProcPanelPersonality &operator=(const cTSWinProcPanelPersonality &) = delete;

    static cITSWinProcPanelPersonality *__cdecl Create(); // 0x65cb09: a new panel's +0x14 face
    static uint32_t __cdecl GetClassId();                 // 0x65cb49

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x65cb63
    uint32_t AddRef() override { return cTSWinProcUCPSubPanel::AddRef(); }
    uint32_t Release() override { return cTSWinProcUCPSubPanel::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x65cab8
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x65cfa2: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x65d215: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x65d1d4

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel4() override;                 // slot 4, 0x65d2be: shows the Sim that is selected now
    void SetWantsShown(uint32_t look) override;         // slot 10, 0x65cbcf

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // slot 3, 0x65c9f1: the Sim is deleted

    bool AttachTraitBar(ifaces::cIGZWin *window, uint32_t control, uint32_t index); // 0x65c759
    void ShowBiography();   // 0x65cc1b
    void ShowReputation();  // 0x65cd62
    void HideBiography();   // 0x65cb4f
    bool UpdateBodyShape(); // 0x65d2fe: false without a window or a Sim
    // 0x65d3d1: the traits the player has changed are stored, and shown with the star sign. False as above.
    bool UpdateTraits();
    // 0x65ceb7: person data `traitData` in bar `index`, and `inheritedData` in the bar inside it. Whether the player had
    // changed it.
    bool UpdateTrait(uint32_t index, uint32_t traitData, uint32_t inheritedData);

    nRZSTD::cNotificationHelp1 mWindowMessages;                 // +0x1c
    MessageIdSet mMessageIds;                                   // +0x28
    cRZAutoRefCount<cITSWinProcStepFillBar> mTraitBars[kTraits]; // +0x30
    cRZAutoRefCount<cITSWinProcStepFillBar> mInheritedBars[kTraits]; // +0x44
    cRZAutoRefCount<cITSWinProcStepFillBar> mFitnessBar;        // +0x58
    cRZAutoRefCount<cITSPerson> mPerson;                        // +0x5c
    cRZAutoRefCount<cITSWinProcSimBioPopup> mBiography;         // +0x60: made when first shown
    cRZAutoRefCount<cITSWinProcReputationDialog> mReputation;   // +0x64: the same
    ZodiacSigns mSigns;                                         // +0x68

private:
    cIGZWin *PanelWindow() { return static_cast<cIGZWin *>(GetSecond()); }
    ifaces::cIGZWin *PanelWindowArg() { return static_cast<ifaces::cIGZWin *>(GetSecond()); }
    int16_t PersonData(uint32_t index) { return static_cast<int16_t>(mPerson->GetPersonData(index, 1)); }
    void AttachFitnessBar();
    void DisableReputation();
};
static_assert(sizeof(cTSWinProcPanelPersonality) == cTSWinProcPanelPersonality::kSize, "size");
static_assert(offsetof(cTSWinProcPanelPersonality, mWindowMessages) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcPanelPersonality, mMessageIds) == 0x28, "layout");
static_assert(offsetof(cTSWinProcPanelPersonality, mTraitBars) == 0x30, "layout");
static_assert(offsetof(cTSWinProcPanelPersonality, mInheritedBars) == 0x44, "layout");
static_assert(offsetof(cTSWinProcPanelPersonality, mFitnessBar) == 0x58, "layout");
static_assert(offsetof(cTSWinProcPanelPersonality, mPerson) == 0x5c, "layout");
static_assert(offsetof(cTSWinProcPanelPersonality, mBiography) == 0x60, "layout");
static_assert(offsetof(cTSWinProcPanelPersonality, mReputation) == 0x64, "layout");
static_assert(offsetof(cTSWinProcPanelPersonality, mSigns) == 0x68, "layout");

extern "C" const uint8_t cTSWinProcPanelPersonality_Constructor; // 0x65c4b3
extern "C" const uint8_t cTSWinProcPanelPersonality_Destructor;  // 0x65c604

extern "C" const OwnedVTable ts2_cTSWinProcPanelPersonality_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelPersonality_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelPersonality_panel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelPersonality_target_vftable;
inline const void *cTSWinProcPanelPersonality::OwnVTable() { return &ts2_cTSWinProcPanelPersonality_vftable; }
inline const void *cTSWinProcPanelPersonality::OwnFaceVTable() { return &ts2_cTSWinProcPanelPersonality_face_vftable; }
inline const void *cTSWinProcPanelPersonality::OwnPanelVTable() { return &ts2_cTSWinProcPanelPersonality_panel_vftable; }
inline const void *cTSWinProcPanelPersonality::OwnTargetVTable() { return &ts2_cTSWinProcPanelPersonality_target_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcPanelsPersonalityRelationships.cpp): each runs the member qualified.
struct cTSWinProcPanelPersonalityAdapters {
    using Self = cTSWinProcPanelPersonality;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    // 0x65d2be: the +8 face's slot is a thunk to it.
    static void __fastcall UnidentifiedPanel4(Self *self);
    static void __fastcall SetWantsShown(cITSWinProcUCPSubPanel *face, void *, uint32_t look);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
    static bool __fastcall AttachTraitBar(Self *self, void *, ifaces::cIGZWin *window, uint32_t control, uint32_t index);
    static void __fastcall ShowBiography(Self *self);
    static void __fastcall ShowReputation(Self *self);
    static void __fastcall HideBiography(Self *self);
    static bool __fastcall UpdateBodyShape(Self *self);
    static bool __fastcall UpdateTraits(Self *self);
    static bool __fastcall UpdateTrait(Self *self, void *, uint32_t index, uint32_t traitData, uint32_t inheritedData);
};
