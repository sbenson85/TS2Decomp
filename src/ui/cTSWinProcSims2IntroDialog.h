#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/Singleton_20ddfb.h" // ScopedRef
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>

class cIGZScriptableControlSet;
class cRZString;
namespace ifaces {
class cIGZWin;
}

// cITSWinProcSims2IntroDialog (iid 0xcd2e93ca, 4 slots): the welcome dialog.
class cITSWinProcSims2IntroDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcd2e93ca;

    // The ids of the buttons that close it, which ShowModal answers.
    enum Button : uint32_t {
        kFirstTutorial = 0xa1, // the three that open the list of tutorials, each with another one selected
        kSecondTutorial = 0xa2,
        kThirdTutorial = 0xa3,
    };

    virtual uint32_t ShowModal() = 0; // slot 3, 0x7bbc1e: the button's id; 0 when it can't be shown
};

// The player's setting that has the dialog shown: on until the dialog's check box turns it off.
class TutorialWelcomeSetting {
public:
    TutorialWelcomeSetting();
    ~TutorialWelcomeSetting();
    TutorialWelcomeSetting(const TutorialWelcomeSetting &) = delete;
    TutorialWelcomeSetting &operator=(const TutorialWelcomeSetting &) = delete;

    bool Get() const;
    void Set(bool show) const;

private:
    ScopedRef mService{}; // the settings
};

// cTSWinProcSims2IntroDialog (0x18 bytes; RVAs 1.18.0.187): the dialog that welcomes the player to a neighbourhood and
// offers the tutorials, until its check box turns it off.
//   +0x00 cRZWinProc4 (the game's vtable 0xe00398, 25 slots)
//   +0x08 cITSWinProcSims2IntroDialog (0xe00400, 4 slots)
//
// Only cTSUIDialogManager::ShowIntroDialog makes one, so everything here is in effect through the manager's factory.
class cTSWinProcSims2IntroDialog : public cRZWinProc4, public cITSWinProcSims2IntroDialog {
public:
    static constexpr uint32_t kSize = 0x18;
    static constexpr uint32_t kOriginalVTable = 0xe00398;
    static constexpr uint32_t kOriginalFaceVTable = 0xe00400;

    static constexpr uint32_t kScript = 0x0bc00456;
    static constexpr uint32_t kWelcomeText = 0xa4;   // the script's caption is a format for the neighbourhood's name
    static constexpr uint32_t kDontShowAgain = 0xe1; // a check box

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcSims2IntroDialog();                    // 0x7bbb20
    ~cTSWinProcSims2IntroDialog() noexcept override; // 0x7bbb64 (deleting: slot 5, 0x7bbbba)
    cTSWinProcSims2IntroDialog(const cTSWinProcSims2IntroDialog &) = delete;
    cTSWinProcSims2IntroDialog &operator=(const cTSWinProcSims2IntroDialog &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7bbbd9
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7bbe55: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, folded 0x674378: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7bc056

    // cITSWinProcSims2IntroDialog
    uint32_t ShowModal() override;

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;            // +0x0c
    cRZAutoRefCount<cIGZScriptableControlSet> mControls; // +0x10: what the script built
    bool mIsRunning = false;                             // +0x14

private:
    // The parts of OnGenMessage5 (0x7bbe55, where they are inline).
    void ShowNeighborhoodName(const cRZString &name);
    void FitCheckBox();
};
static_assert(sizeof(cTSWinProcSims2IntroDialog) == cTSWinProcSims2IntroDialog::kSize, "size");
static_assert(offsetof(cTSWinProcSims2IntroDialog, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcSims2IntroDialog, mControls) == 0x10, "layout");
static_assert(offsetof(cTSWinProcSims2IntroDialog, mIsRunning) == 0x14, "layout");

extern "C" const uint8_t cTSWinProcSims2IntroDialog_Constructor; // 0x7bbb20
extern "C" const OwnedVTable ts2_cTSWinProcSims2IntroDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSims2IntroDialog_face_vftable;
inline const void *cTSWinProcSims2IntroDialog::OwnVTable() { return &ts2_cTSWinProcSims2IntroDialog_vftable; }
inline const void *cTSWinProcSims2IntroDialog::OwnFaceVTable() { return &ts2_cTSWinProcSims2IntroDialog_face_vftable; }
