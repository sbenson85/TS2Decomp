#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cNotificationHelp1.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cIGZWin;

// cITSWinProcReputationDialog (iid 0x74cee93b, 5 slots): the +0x90 face, through which the personality panel shows a
// Sim's reputation.
class cITSWinProcReputationDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x74cee93b;

    virtual cITSWinProcPopup *AsPopup() = 0;        // slot 3
    virtual void SetPerson(cITSPerson *person) = 0; // slot 4: shown the next time the popup is
};

// cTSWinProcReputationDialog (0xb0 bytes; RVAs 1.18.0.187): the popup with a Sim's reputation, -100 to 100, as a word for
// it and as two bars, one for a good and one for a bad reputation.
//   +0x00 cRZWinProc4 (the game's vtable 0xdfcd64, 30 slots)
//   +0x08 cITSWinProcPopup (0xdfcde0, 21 slots)
//   +0x90 cITSWinProcReputationDialog (0xdfce38, 5 slots)
class cTSWinProcReputationDialog : public cTSWinProcPopup, public cITSWinProcReputationDialog {
public:
    static constexpr uint32_t kSize = 0xb0;
    static constexpr uint32_t kOriginalVTable = 0xdfcd64;
    static constexpr uint32_t kOriginalPopupVTable = 0xdfcde0;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfce38;

    static constexpr uint32_t kScript = 0xc11f0007;
    enum Control : uint32_t {
        kTitleText = 0xa1,         // the title: entry 1 of the texts (0x780bda)
        kExplanationText = 0xa3,   // what the reputation bar is about: entry 2
        kPersonText = 0xa004,      // with the Sim's name
        kLevelText = 0xa006,       // the word for the reputation
        kGoodBar = 0x1001,
        kBadBar = 0x1002,
    };
    static constexpr uint32_t kMsgPersonChanged = 0xd566030a; // cTSUIBridge's, for its kRefreshReputation
    static constexpr uint32_t kReputationData = 0xe4;         // of a person's data

    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnFaceVTable();

    cTSWinProcReputationDialog();                    // 0x7809b2
    ~cTSWinProcReputationDialog() noexcept override; // 0x780a40 (deleting: 0x780ade)
    cTSWinProcReputationDialog(const cTSWinProcReputationDialog &) = delete;
    cTSWinProcReputationDialog &operator=(const cTSWinProcReputationDialog &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x780b4f
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x780b00
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x781017: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x7811d3: detached

    // cTSWinProcPopup
    uint32_t GetScriptInstance() override { return kScript; } // slot 25, 0x780b36
    void OnBeforeShow() override { Update(); }                // slot 26, 0x780b4a
    void OnBeforeHide() override { mPersonInfo = nullptr; }   // slot 27, 0x780b3c

    // cITSWinProcReputationDialog
    cITSWinProcPopup *AsPopup() override { return this; }     // slot 3 (folded 0x5d723b)
    void SetPerson(cITSPerson *person) override;              // slot 4, 0x780ba2

    void Update(); // 0x780bda: the texts and the bars, when there are a window and a Sim

    nRZSTD::cNotificationHelp1 mWindowMessages;      // +0x94
    cRZAutoRefCount<cITSObjectSelector> mPersonInfo; // +0xa0: the person's, while shown
    cRZAutoRefCount<cITSPerson> mPerson;             // +0xa4
    cRZAutoRefCount<cITSWinProcFillBar> mGoodBar;    // +0xa8
    cRZAutoRefCount<cITSWinProcFillBar> mBadBar;     // +0xac

private:
    cIGZWin *PopupWindow() { return static_cast<cIGZWin *>(mWindow.mObject); }
    void ShowText(uint32_t control, uint16_t entry);
    void ShowPersonText();
    void ShowLevelText(int16_t reputation);
    void ShowBars(int16_t reputation);
};
static_assert(sizeof(cTSWinProcReputationDialog) == cTSWinProcReputationDialog::kSize, "size");
static_assert(offsetof(cTSWinProcReputationDialog, mWindowMessages) == 0x94, "layout");
static_assert(offsetof(cTSWinProcReputationDialog, mPersonInfo) == 0xa0, "layout");
static_assert(offsetof(cTSWinProcReputationDialog, mPerson) == 0xa4, "layout");
static_assert(offsetof(cTSWinProcReputationDialog, mGoodBar) == 0xa8, "layout");
static_assert(offsetof(cTSWinProcReputationDialog, mBadBar) == 0xac, "layout");

extern "C" const uint8_t cTSWinProcReputationDialog_Constructor; // 0x7809b2
extern "C" const uint8_t cTSWinProcReputationDialog_Destructor;  // 0x780a40

extern "C" const OwnedVTable ts2_cTSWinProcReputationDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcReputationDialog_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcReputationDialog_face_vftable;
inline const void *cTSWinProcReputationDialog::OwnVTable() { return &ts2_cTSWinProcReputationDialog_vftable; }
inline const void *cTSWinProcReputationDialog::OwnPopupVTable() { return &ts2_cTSWinProcReputationDialog_popup_vftable; }
inline const void *cTSWinProcReputationDialog::OwnFaceVTable() { return &ts2_cTSWinProcReputationDialog_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcPanelsPersonalityRelationships.cpp): each runs the member qualified.
struct cTSWinProcReputationDialogAdapters {
    using Self = cTSWinProcReputationDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetScriptInstance(Self *self);
    static void __fastcall OnBeforeHide(Self *self);
    static void __fastcall SetPerson(cITSWinProcReputationDialog *face, void *, cITSPerson *person);
    static void __fastcall Update(Self *self);
};
