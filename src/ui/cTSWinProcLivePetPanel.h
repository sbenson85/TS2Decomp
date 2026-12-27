#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSWinProcLivePanelBase.h"
#include "ui/cTSWinProcMoodPopup.h"

#include <cstddef>
#include <cstdint>

class cRZString;

// cITSWinProcLivePetPanel (iid 0x915335b8): the +0xb8 face, by which the user control panel knows the panel. It has no
// slots of its own.
class cITSWinProcLivePetPanel : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x915335b8;
};

// cTSWinProcLivePetPanel (0x118 bytes; RVAs 1.18.0.187): the live mode panel for a pet. To what every live mode panel has it
// adds the mood bar with its callout, the days left in the pet's age, and four sub-panels.
//   +0x00 cRZWinProc4 (the game's vtable 0xde519c)
//   +0x08 cITSWinProcUCPSubPanel (0xde5220)
//   +0x14 cITSWinProcLivePanelBase (0xde5264)
//   +0x18 cIGZMessageTarget2 (0xde5278)
//   +0xb8 cITSWinProcLivePetPanel (0xde528c)
class cTSWinProcLivePetPanel : public cTSWinProcLivePanelBase, public cITSWinProcLivePetPanel {
public:
    static constexpr uint32_t kSize = 0x118;
    static constexpr uint32_t kOriginalVTable = 0xde519c;
    static constexpr uint32_t kOriginalFaceVTable = 0xde5220;
    static constexpr uint32_t kOriginalToggleVTable = 0xde5264;
    static constexpr uint32_t kOriginalTargetVTable = 0xde5278;
    static constexpr uint32_t kOriginalPanelVTable = 0xde528c;
    static constexpr uint32_t kClassId = 0x715335af;

    // The sub-panels, in the order of the row. The last tells about the pet itself, as simology does about a Sim.
    enum SubPanel : int32_t { kMotives, kRelationships, kCareer, kPetology, kSubPanelCount };

    // The parts that show the days left in an age, each with a bar. A familiar has none of them.
    enum AgePart : int32_t {
        kNoAgePart = -1,
        kKittenPart,
        kCatPart,
        kElderCatPart,
        kPuppyPart,
        kDogPart,
        kElderDogPart,
        kAgePartCount
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnToggleVTable();
    static const void *OwnTargetVTable();
    static const void *OwnPanelVTable();

    cTSWinProcLivePetPanel();                    // 0x644e56
    ~cTSWinProcLivePetPanel() noexcept override; // 0x644f4f (deleting: 0x645138)
    cTSWinProcLivePetPanel(const cTSWinProcLivePetPanel &) = delete;
    cTSWinProcLivePetPanel &operator=(const cTSWinProcLivePetPanel &) = delete;

    static cITSWinProcLivePetPanel *__cdecl Create(); // 0x645383: a new panel's +0xb8 face

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6454c7
    uint32_t AddRef() override { return cTSWinProcLivePanelBase::AddRef(); }
    uint32_t Release() override { return cTSWinProcLivePanelBase::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x64531f
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x645a00: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x6461a7: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x646055

    // cTSWinProcLivePanelBase
    void SelectPanel(int32_t index, bool layOut) override;                        // slot 25, 0x645547
    bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 26, 0x645ff7
    bool UpdateSelectedPerson() override;                                         // slot 28, 0x646465

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel4() override;              // slot 4, 0x64552a: shows the selected pet and the open sub-panel
    void UnidentifiedPanel5() override { Layout(); } // slot 5, 0x645870

    // cITSWinProcLivePanelBase
    void TogglePanel() override; // slot 3, 0x64515a

    // The panel's window ends where its last part does: the right end, or the open sub-panel.
    void Layout();

    // What the panel shows of the pet. `animate`: the bars glide there. `force`: even if the numbers are the ones shown.
    void UpdateMood(bool force, bool animate);     // 0x646308 (eax-ignored: 0x64535c and 0x646485 go on without it)
    void UpdateDaysLeft(bool force, bool animate); // 0x646b43 (eax-ignored: 0x645369 and 0x64648a set al anew): the clock too
    void UpdateAge(bool force, bool animate);      // 0x64648e (eax-ignored: 0x646cfa sets al anew)

    void ShowMoodCallout(); // 0x6456ec
    void HideMoodCallout(); // 0x6454b0

    cRZAutoRefCount<cITSWinProcFillBar> mMoodBar;                    // +0xbc
    cRZAutoRefCount<cIGZWin> mPlatinumMoodMarks[2];                  // +0xc0: a Sim's when platinum; always hidden here
    cRZAutoRefCount<cITSWinProcMoodPopup> mMoodCallout;              // +0xc8: made when first shown
    cRZAutoRefCount<cITSWinProcStepFillBar> mAgeBars[kAgePartCount]; // +0xcc
    cRZAutoRefCount<cIGZWinBtn> mAgeButton;                          // +0xe4: with the days left as its tooltip
    cRZAutoRefCount<cIGZWin> mSubPanelHost;                          // +0xe8: the sub-panels' windows are in it
    cRZAutoRefCount<cIGZWin> mPanelButtons;                          // +0xec
    cRZAutoRefCount<cIGZWin> mMoodHost;                              // +0xf0: with the mood bar
    cRZAutoRefCount<cIGZWin> mAgeParts;                              // +0xf4
    cRZAutoRefCount<cIGZWin> mLeftEnd;                               // +0xf8: never used
    cRZAutoRefCount<cIGZWin> mSubPanelFrame;                         // +0xfc: up to the right end, while a sub-panel is open
    // The right end of the panel, which has another look while a sub-panel is open.
    cRZAutoRefCount<cIGZWin> mRightEnd;                              // +0x100
    cRZAutoRefCount<cIGZWin> mOpenRightEnd;                          // +0x104
    // +0x108: the end cap while no sub-panel is open (0x645870)
    cRZAutoRefCount<cIGZWin> mClosedMark;
    // DEVIATION(init): 0x644e56 leaves the last three as they are. The first and the last are unused: nothing from
    // 0x644e56 to 0x646b43 touches them.
    uint32_t mUnidentified10C = 0;                                   // +0x10c
    int16_t mShownDaysLeft = 0;                                      // +0x110: the number shown last
    uint32_t mUnidentified114 = 0;                                   // +0x114

private:
    cIGZWin *PanelWindow() { return static_cast<cIGZWin *>(GetSecond()); }

    void AttachMoodBar();
    void AttachWindows();
    void AttachAgeBars();
    bool MakePanel(SubPanel panel); // 0x6451d8
    void RestoreState();
    void SaveState();

    void FitSubPanelHost(bool atBottom);
    void MoveSubPanelHostToBottom();

    void UpdateClock();
    AgePart GetAgePart();
    void AgeText(AgePart part, bool isFamiliar, int16_t daysPassed, int16_t daysLeft, cRZString *out);
    void PlayDayPictures(AgePart part, bool play);
};
static_assert(sizeof(cTSWinProcLivePetPanel) == cTSWinProcLivePetPanel::kSize, "size");
static_assert(offsetof(cTSWinProcLivePetPanel, mMoodBar) == 0xbc, "layout");
static_assert(offsetof(cTSWinProcLivePetPanel, mPlatinumMoodMarks) == 0xc0, "layout");
static_assert(offsetof(cTSWinProcLivePetPanel, mMoodCallout) == 0xc8, "layout");
static_assert(offsetof(cTSWinProcLivePetPanel, mAgeBars) == 0xcc, "layout");
static_assert(offsetof(cTSWinProcLivePetPanel, mAgeButton) == 0xe4, "layout");
static_assert(offsetof(cTSWinProcLivePetPanel, mSubPanelHost) == 0xe8, "layout");
static_assert(offsetof(cTSWinProcLivePetPanel, mPanelButtons) == 0xec, "layout");
static_assert(offsetof(cTSWinProcLivePetPanel, mMoodHost) == 0xf0, "layout");
static_assert(offsetof(cTSWinProcLivePetPanel, mAgeParts) == 0xf4, "layout");
static_assert(offsetof(cTSWinProcLivePetPanel, mSubPanelFrame) == 0xfc, "layout");
static_assert(offsetof(cTSWinProcLivePetPanel, mRightEnd) == 0x100, "layout");
static_assert(offsetof(cTSWinProcLivePetPanel, mOpenRightEnd) == 0x104, "layout");
static_assert(offsetof(cTSWinProcLivePetPanel, mClosedMark) == 0x108, "layout");
static_assert(offsetof(cTSWinProcLivePetPanel, mShownDaysLeft) == 0x110, "layout");

extern "C" const OwnedVTable ts2_cTSWinProcLivePetPanel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLivePetPanel_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLivePetPanel_toggle_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLivePetPanel_target_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLivePetPanel_panel_vftable;
inline const void *cTSWinProcLivePetPanel::OwnVTable() { return &ts2_cTSWinProcLivePetPanel_vftable; }
inline const void *cTSWinProcLivePetPanel::OwnFaceVTable() { return &ts2_cTSWinProcLivePetPanel_face_vftable; }
inline const void *cTSWinProcLivePetPanel::OwnToggleVTable() { return &ts2_cTSWinProcLivePetPanel_toggle_vftable; }
inline const void *cTSWinProcLivePetPanel::OwnTargetVTable() { return &ts2_cTSWinProcLivePetPanel_target_vftable; }
inline const void *cTSWinProcLivePetPanel::OwnPanelVTable() { return &ts2_cTSWinProcLivePetPanel_panel_vftable; }
