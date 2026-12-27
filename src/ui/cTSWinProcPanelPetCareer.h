#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cNotificationHelp1.h"
#include "rz/cRZString.h"
#include "ts/cTSPerson.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSUIDaysOfWeekCtrl.h"
#include "ui/cTSUILearnedBehaviorsListCtrl.h"
#include "ui/cTSWinProcLearnedBehaviorsGrid.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcPanelPetCareer (iid 0x1155d4c8, no slots of its own): the +0x14 face, by which the panel is known.
class cITSWinProcPanelPetCareer : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x1155d4c8;
};

// cTSWinProcPanelPetCareer (0xa4 bytes; class 0xf155d4c0; RVAs 1.18.0.187): the live mode's job panel for a pet: the job
// with its hours, salary, days and what it takes to be promoted, or the pension of a retired pet, or that a puppy or kitten
// is too young. What the pet has learned is shown in a grid and in a list.
//   +0x00 cRZWinProc4 (the game's vtable 0xde5fb4, 25 slots)
//   +0x08 cITSWinProcUCPSubPanel (0xde601c, 16 slots)
//   +0x14 cITSWinProcPanelPetCareer (0xde6060, 3 slots)
//   +0x18 cIGZMessageTarget2 (0xde6070, 4 slots)
class cTSWinProcPanelPetCareer : public cTSWinProcUCPSubPanel,
                                 public cITSWinProcPanelPetCareer,
                                 public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0xa4;
    static constexpr uint32_t kClassId = 0xf155d4c0;
    static constexpr uint32_t kOriginalVTable = 0xde5fb4;
    static constexpr uint32_t kOriginalFaceVTable = 0xde601c;
    static constexpr uint32_t kOriginalPanelVTable = 0xde6060;
    static constexpr uint32_t kOriginalTargetVTable = 0xde6070;

    enum Control : uint32_t {
        kTooYoung = 0xa1,
        kJobPage = 0xa4,
        kNoJob = 0xa5,
        kBehaviorGrid = 0xa6,
        kPerformanceBar = 0xa7,
        kPensionPage = 0xa9,
        kNotTooYoung = 0xd002, // everything a puppy or kitten has no use for
        kBehaviorList = 0xd0a0,
        kWorkDays = 0x47e74b6e,
        kPromotionText = 0xabcd0001,
        // In kNoJob, by who has none.
        kAdultWithoutJob = 0x71ecc381,
        kElderWithoutJob = 0x71ecc38b,
        kFamiliarWithoutJob = 0x71ecc38c,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnPanelVTable();
    static const void *OwnTargetVTable();

    cTSWinProcPanelPetCareer();                    // 0x65ac46
    ~cTSWinProcPanelPetCareer() noexcept override; // 0x65ad00 (deleting: 0x65ad8e)
    cTSWinProcPanelPetCareer(const cTSWinProcPanelPetCareer &) = delete;
    cTSWinProcPanelPetCareer &operator=(const cTSWinProcPanelPetCareer &) = delete;

    static cITSWinProcPanelPetCareer *__cdecl Create(); // 0x65aea7: a new panel's +0x14 face
    static uint32_t __cdecl GetClassId();               // 0x65aee7

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x65b2c1
    uint32_t AddRef() override { return cTSWinProcUCPSubPanel::AddRef(); }
    uint32_t Release() override { return cTSWinProcUCPSubPanel::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x65ae6f
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x65c28a: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x65c462: detached

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel4() override; // slot 4, 0x65b325 -> 0x65b0a4: shows the pet that is selected now

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // slot 3, 0x65adb0: the pet is deleted

    void ShowPet(bool isNewlySelected); // 0x65b103, which never reads the argument

    // The pages, null for one that the script does not have (src/ui/cTSWinProcPanelPetCareerPages.size.cpp).
    void ShowJob(cIGZWin *page);           // 0x65b6e9
    void ShowJobPicture(cIGZWin *page);    // 0x65b8b9
    void ShowJobTitle(cIGZWin *page);      // 0x65bad6
    void ShowHours(cIGZWin *page);         // 0x65b454
    void ShowSalary(cIGZWin *page);        // 0x65b86b
    void ShowTimeOff(cIGZWin *page);       // 0x65c0bc: the vacation days left, or where the pet is on vacation
    void ShowPerformance();                // 0x65bdd7
    void ShowWorkDays();                   // 0x65b414
    void ShowPromotion();                  // 0x65b32d: what the pet has to learn for it, and what it has learned
    void ShowPension(cIGZWin *page);       // 0x65beb0
    void ShowFormerJob(cIGZWin *page);     // 0x65bf61
    void ShowPensionAmount(cIGZWin *page); // 0x65bf12
    // 0x65aeed: the behaviours that the next promotion takes, in a sentence and as a list. False, with both left as they
    // are, when it takes none.
    bool GetPromotionTexts(cRZString &sentence, cRZString &behaviors);

    nRZSTD::cNotificationHelp1 mWindowMessages;                 // +0x1c
    MessageIdSet mMessageIds;                                   // +0x28
    cRZAutoRefCount<cITSWinProcGradientFillBar> mPerformanceBar; // +0x30
    cTSUIDaysOfWeekCtrl mWorkDays;                              // +0x34
    cRZAutoRefCount<cTSWinProcLearnedBehaviorsGrid> mBehaviorGrid; // +0x60
    cTSUILearnedBehaviorsListCtrl mBehaviorList;                // +0x64
    cRZAutoRefCount<cITSPerson> mPerson;                        // +0xa0

private:
    cIGZWin *PanelWindow() { return static_cast<cIGZWin *>(GetSecond()); }
    ifaces::cIGZWin *PanelWindowArg() { return static_cast<ifaces::cIGZWin *>(GetSecond()); }
    int16_t PersonData(uint32_t index) { return static_cast<int16_t>(mPerson->GetPersonData(index, 1)); }
    void ShowPart(Control part, bool shown);
    void AttachPerformanceBar();
};
static_assert(sizeof(cTSWinProcPanelPetCareer) == cTSWinProcPanelPetCareer::kSize, "size");
static_assert(offsetof(cTSWinProcPanelPetCareer, mWindowMessages) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcPanelPetCareer, mMessageIds) == 0x28, "layout");
static_assert(offsetof(cTSWinProcPanelPetCareer, mPerformanceBar) == 0x30, "layout");
static_assert(offsetof(cTSWinProcPanelPetCareer, mWorkDays) == 0x34, "layout");
static_assert(offsetof(cTSWinProcPanelPetCareer, mBehaviorGrid) == 0x60, "layout");
static_assert(offsetof(cTSWinProcPanelPetCareer, mBehaviorList) == 0x64, "layout");
static_assert(offsetof(cTSWinProcPanelPetCareer, mPerson) == 0xa0, "layout");

extern "C" const uint8_t cTSWinProcPanelPetCareer_Constructor; // 0x65ac46
extern "C" const uint8_t cTSWinProcPanelPetCareer_Destructor;  // 0x65ad00

extern "C" const OwnedVTable ts2_cTSWinProcPanelPetCareer_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelPetCareer_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelPetCareer_panel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelPetCareer_target_vftable;
inline const void *cTSWinProcPanelPetCareer::OwnVTable() { return &ts2_cTSWinProcPanelPetCareer_vftable; }
inline const void *cTSWinProcPanelPetCareer::OwnFaceVTable() { return &ts2_cTSWinProcPanelPetCareer_face_vftable; }
inline const void *cTSWinProcPanelPetCareer::OwnPanelVTable() { return &ts2_cTSWinProcPanelPetCareer_panel_vftable; }
inline const void *cTSWinProcPanelPetCareer::OwnTargetVTable() { return &ts2_cTSWinProcPanelPetCareer_target_vftable; }
