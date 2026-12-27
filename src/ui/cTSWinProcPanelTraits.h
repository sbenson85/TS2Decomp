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
#include "ui/cTSUITraitsCtrl.h"
#include "ui/cTSWinProcSimBioPopup.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcPanelTraits (iid 0x114a8768, no slots of its own): the +0x14 face, by which the panel is known.
class cITSWinProcPanelTraits : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x114a8768;
};

// cTSWinProcPanelTraits (0x224 bytes; RVAs 1.18.0.187): the first page of cTSWinProcPanelPetology, the selected pet's
// personality: its five traits, the star sign and a button for the biography.
//   +0x00 cRZWinProc4 (the game's vtable 0xdfdbc4, 25 slots)
//   +0x08 cITSWinProcUCPSubPanel (0xdfdc2c, 16 slots)
//   +0x14 cITSWinProcPanelTraits (0xdfdc70, 3 slots)
//   +0x18 cIGZMessageTarget2 (0xdfdc80, 4 slots)
class cTSWinProcPanelTraits : public cTSWinProcUCPSubPanel, public cITSWinProcPanelTraits, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x224;
    static constexpr uint32_t kOriginalVTable = 0xdfdbc4;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfdc2c;
    static constexpr uint32_t kOriginalPanelVTable = 0xdfdc70;
    static constexpr uint32_t kOriginalTargetVTable = 0xdfdc80;

    enum Control : uint32_t {
        kFirstTrait = 0x1000,
        kSignPicture = 0x1006,
        kSignButton = 0x1007, // the sign's name is its tooltip
        kBiographyButton = 0x100d,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnPanelVTable();
    static const void *OwnTargetVTable();

    cTSWinProcPanelTraits();                    // 0x78bc6c
    ~cTSWinProcPanelTraits() noexcept override; // 0x78bd31 (deleting: 0x78bdd5)
    cTSWinProcPanelTraits(const cTSWinProcPanelTraits &) = delete;
    cTSWinProcPanelTraits &operator=(const cTSWinProcPanelTraits &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x78bf44
    uint32_t AddRef() override { return cTSWinProcUCPSubPanel::AddRef(); }
    uint32_t Release() override { return cTSWinProcUCPSubPanel::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x78beac
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x78c22e: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x78c2c0: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x78c29c

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel4() override; // slot 4, 0x78bef8: shows the pet that is selected now

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // slot 3, 0x78bdf7: the pet is deleted

    void ShowTraits();    // 0x78bf38
    void UpdateSign();    // 0x78c102
    void ShowBiography(); // 0x78bfb0
    void HideBiography(); // 0x78bee4

    nRZSTD::cNotificationHelp1 mWindowMessages;         // +0x1c
    MessageIdSet mMessageIds;                           // +0x28
    cTSUITraitsCtrl mTraits;                            // +0x30
    cRZAutoRefCount<cITSPerson> mPerson;                // +0x48
    cRZAutoRefCount<cITSWinProcSimBioPopup> mBiography; // +0x4c: made when first shown
    ZodiacSigns mSigns;                                 // +0x50

private:
    cIGZWin *PanelWindow() { return static_cast<cIGZWin *>(GetSecond()); }
    ifaces::cIGZWin *PanelWindowArg() { return static_cast<ifaces::cIGZWin *>(GetSecond()); }
};
static_assert(sizeof(cTSWinProcPanelTraits) == cTSWinProcPanelTraits::kSize, "size");
static_assert(offsetof(cTSWinProcPanelTraits, mWindowMessages) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcPanelTraits, mMessageIds) == 0x28, "layout");
static_assert(offsetof(cTSWinProcPanelTraits, mTraits) == 0x30, "layout");
static_assert(offsetof(cTSWinProcPanelTraits, mPerson) == 0x48, "layout");
static_assert(offsetof(cTSWinProcPanelTraits, mBiography) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcPanelTraits, mSigns) == 0x50, "layout");

extern "C" const uint8_t cTSWinProcPanelTraits_Constructor; // 0x78bc6c
extern "C" const uint8_t cTSWinProcPanelTraits_Destructor;  // 0x78bd31

extern "C" const OwnedVTable ts2_cTSWinProcPanelTraits_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelTraits_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelTraits_panel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelTraits_target_vftable;
inline const void *cTSWinProcPanelTraits::OwnVTable() { return &ts2_cTSWinProcPanelTraits_vftable; }
inline const void *cTSWinProcPanelTraits::OwnFaceVTable() { return &ts2_cTSWinProcPanelTraits_face_vftable; }
inline const void *cTSWinProcPanelTraits::OwnPanelVTable() { return &ts2_cTSWinProcPanelTraits_panel_vftable; }
inline const void *cTSWinProcPanelTraits::OwnTargetVTable() { return &ts2_cTSWinProcPanelTraits_target_vftable; }
