#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cITSWinAnimatedBMP.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSWinProcAspirationScorePopup.h"
#include "ui/cTSWinProcInfluenceScorePopup.h"
#include "ui/cTSWinProcLTAScorePopup.h"
#include "ui/cTSWinProcLivePanelBase.h"
#include "ui/cTSWinProcMoodPopup.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cTSUIKeyboardAndMouseRouter;

// The sounds of the panel, by resource key: it opens, it closes, the mood turns platinum, and it does so no longer.
TS2_OWNED_STATIC(uint32_t, 10de568);
TS2_OWNED_STATIC(uint32_t, 10de56c);
TS2_OWNED_STATIC(uint32_t, 10de654);
TS2_OWNED_STATIC(uint32_t, 10de658);

// cITSWinProcLivePanel (iid 0x77d98e47): the +0xb8 face, by which the user control panel knows the panel.
class cITSWinProcLivePanel : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x77d98e47;

    virtual void SetRewardsEnabled(bool enabled) = 0; // slot 3
    // Slot 4: which of two looks the left end has. The control panel asks for the second while the Sim chooser shows a
    // second skewer (0x674483, 0x6747c0).
    virtual void SetSecondLeftEnd(bool second) = 0;
};

// cTSWinProcLivePanel (0x2f0 bytes; RVAs 1.18.0.187): the live mode panel for a Sim. To what every live mode panel has it
// adds the bars of mood, aspiration, lifetime aspiration and influence, the days left in the Sim's age (or semester, or
// vacation), a part with the wants and fears that can be folded away, and the six sub-panels.
//   +0x00 cRZWinProc4 (the game's vtable 0xde506c)
//   +0x08 cITSWinProcUCPSubPanel (0xde50f0)
//   +0x14 cITSWinProcLivePanelBase (0xde5134)
//   +0x18 cIGZMessageTarget2 (0xde5148)
//   +0xb8 cITSWinProcLivePanel (0xde515c)
class cTSWinProcLivePanel : public cTSWinProcLivePanelBase, public cITSWinProcLivePanel {
public:
    static constexpr uint32_t kSize = 0x2f0;
    static constexpr uint32_t kOriginalVTable = 0xde506c;
    static constexpr uint32_t kOriginalFaceVTable = 0xde50f0;
    static constexpr uint32_t kOriginalToggleVTable = 0xde5134;
    static constexpr uint32_t kOriginalTargetVTable = 0xde5148;
    static constexpr uint32_t kOriginalPanelVTable = 0xde515c;
    static constexpr uint32_t kClassId = 0x77d98e46;

    // The sub-panels, in the order of the row.
    enum SubPanel : int32_t { kMotives, kRelationships, kJob, kSimology, kRewards, kSatisfaction, kSubPanelCount };

    static constexpr int32_t kInfluenceLevelCount = 5;
    // The pictures that play over an influence bar when the level changes. Growing plays kGrowStart over the old level's bar,
    // then kGrow and kGrowEnd over the new one's; shrinking plays kShrinkStart and kShrink over the old, kShrinkEnd over
    // the new.
    enum LevelAnimation : int32_t {
        kGrowEnd,
        kShrinkStart,
        kGrowStart,
        kShrinkEnd,
        kGrow,
        kShrink,
        kLevelAnimationCount
    };
    enum LevelState : int32_t {
        kLevelStill,
        kLevelGrowStarts,
        kLevelShrinkStarts,
        kLevelGrows,
        kLevelShrinks,
        kLevelGrowEnds,
        kLevelShrinkEnds,
    };
    // The frame around the wants becomes wide for more than four slots: a picture opens over it, waits for the slots, and
    // closes again over the wide frame.
    enum WantsFrame : int32_t { kNarrowFrame, kFrameOpens, kFrameIsOpen, kFrameCloses, kWideFrame };

    // The parts that show the days left in an age, each with a bar but the servo's.
    enum AgePart : int32_t {
        kNoAgePart = -1,
        kToddlerPart,
        kChildPart,
        kTeenPart,
        kAdultPart,
        kElderPart,
        kPlantToddlerPart, // of a PlantSim
        kPlantAdultPart,
        kPlantElderPart,
        kCollegeAdultPart, // with marks for having been to college
        kCollegeElderPart,
        kAgeBarCount,
        kServoPart = kAgeBarCount,
        kAgePartCount
    };
    static constexpr int32_t kYearCount = 4; // of college

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnToggleVTable();
    static const void *OwnTargetVTable();
    static const void *OwnPanelVTable();

    cTSWinProcLivePanel();                    // 0x63de93
    ~cTSWinProcLivePanel() noexcept override; // 0x63e1f7 (deleting: 0x63e8d0)
    cTSWinProcLivePanel(const cTSWinProcLivePanel &) = delete;
    cTSWinProcLivePanel &operator=(const cTSWinProcLivePanel &) = delete;

    static cITSWinProcLivePanel *__cdecl Create(); // 0x63f0fb: a new panel's +0xb8 face

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x63f2bb
    uint32_t AddRef() override { return cTSWinProcLivePanelBase::AddRef(); }
    uint32_t Release() override { return cTSWinProcLivePanelBase::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x63ede1
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x641055: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x6427ca: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x642608
    bool OnTick(ifaces::cIGZWin *window) override;                                   // slot 24, 0x644a90

    // cTSWinProcLivePanelBase
    void SelectPanel(int32_t index, bool sound) override;                         // slot 25, 0x63f372
    bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 26, 0x64248e
    bool UpdateSelectedPerson() override;                                         // slot 28, 0x642f3f

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel3() override;               // slot 3, 0x63e9c9: looks whether the screen is narrow
    void UnidentifiedPanel4() override;               // slot 4, 0x63f31e: shows the selected Sim and lays the panel out
    void UnidentifiedPanel5() override { Layout(); }  // slot 5, 0x640294
    void UnidentifiedPanel9(uint32_t shown) override; // slot 9, 0x63f292: hiding it closes the rewards

    // cITSWinProcLivePanelBase
    void TogglePanel() override; // slot 3, 0x63e91a: the wants fold away and come back with the sub-panel

    // cITSWinProcLivePanel
    void SetRewardsEnabled(bool enabled) override; // slot 3, 0x63f069
    void SetSecondLeftEnd(bool second) override;   // slot 4, 0x63fd9c

    // The parts side by side, as wide as the sub-panel and the wants need them; the panel's window ends with the last.
    void Layout();
    void ShowWantsPart(bool show); // 0x63f599
    void ShowWantsFrame(bool show); // 0x640f68: at once, as wide as its wants need it
    void AnimateWantsFrame();      // 0x640d67: a step
    void AnimateInfluenceLevel();  // 0x63fe52: a step
    void UpdateRank();             // 0x640c90
    void UpdateRewardButtons();    // 0x640a68: those of the rewards and of the satisfaction, of which one is shown

    // What the panel shows of the Sim. `animate`: the bars glide there. `force`: even if the numbers are the ones shown.
    void UpdateMood(bool force, bool animate);           // 0x642b50 (eax-ignored: 0x63eebe and 0x643123 set al anew)
    void UpdateLifetimeScore(bool animate);              // 0x642e42
    void UpdateAspirationScore(bool atOnce);             // 0x643d7c: with the marks of the aspiration
    void UpdateInfluence(bool atOnce, bool animateLevel); // 0x644646
    void UpdateDaysLeft(bool force, bool animate);       // 0x644ab7: the clock, and one of the next three
    void UpdateAge(bool force, bool animate);            // 0x643131
    void UpdateSemester(bool force);                     // 0x644069 (eax-ignored: 0x644ab7 does not look at it)
    void UpdateVacation(bool force);                     // 0x6447fd

    void ShowAspirationCallout(); // 0x63f678
    void ShowInfluenceCallout();  // 0x63f84f
    void ShowLifetimeCallout();   // 0x63fa26
    void ShowMoodCallout();       // 0x63fbfd
    void HideAspirationCallout(); // 0x63f24d
    void HideInfluenceCallout();  // 0x63f264
    void HideMoodCallout();       // 0x63f27b
    void HideLifetimeCallout();   // 0x5da174

    // 0x63ea55 (ret 0x14): builds the window of a UI script with a new `classId` as its procedure in `host` and puts it, the
    // sub-panel, in `entry`.
    bool LoadSubPanel(cIGZWin *host, uint32_t classId, uint32_t script, uint32_t windowId, PanelEntry *entry);

    cRZAutoRefCount<cITSWinProcFillBar> mAspirationBar;                          // +0xbc
    cRZAutoRefCount<cITSWinProcFillBar> mInfluenceBars[kInfluenceLevelCount];    // +0xc0: only the level's is shown
    cRZAutoRefCount<cITSWinAnimatedBMP> mLevelAnimations[kInfluenceLevelCount][kLevelAnimationCount]; // +0xd4
    // Two each: with the wants folded away, and with them shown.
    cRZAutoRefCount<cITSWinProcFillBar> mMoodBars[2];                            // +0x14c
    cRZAutoRefCount<cIGZWin> mPlatinumMoodMarks[2][2];                           // +0x154: two of each bar
    cRZAutoRefCount<cITSWinProcMoodPopup> mMoodCallout;                          // +0x164: made when first shown, as the others
    cRZAutoRefCount<cIGZWin> mPlatinumScoreMark;                                 // +0x168
    cRZAutoRefCount<cIGZBuffer> mAspirationImage;                                // +0x16c
    cRZAutoRefCount<cIGZBuffer> mPlatinumAspirationImage;                        // +0x170
    cRZAutoRefCount<cIGZBuffer> mGoldAspirationImage;                            // +0x174
    cRZAutoRefCount<cITSWinProcAspirationScorePopup> mAspirationCallout;         // +0x178
    cRZAutoRefCount<cITSWinProcInfluenceScorePopup> mInfluenceCallout;           // +0x17c
    cRZAutoRefCount<cITSWinProcLTAScorePopup> mLifetimeCallout;                  // +0x180
    cRZAutoRefCount<cITSWinProcStepFillBar> mAgeBars[kAgeBarCount];              // +0x184
    // Of a year of college, one bar for each semester; the second ones take their place once the exam is taken.
    cRZAutoRefCount<cITSWinProcStepFillBar> mSemesterBars[kYearCount][2];        // +0x1ac
    cRZAutoRefCount<cITSWinProcStepFillBar> mExamTakenBars[kYearCount][2];       // +0x1cc
    cRZAutoRefCount<cITSWinProcStepFillBar> mGraduateBar;                        // +0x1ec
    cRZAutoRefCount<cIGZWinBtn> mAgeButton;                                      // +0x1f0: with the days left as its tooltip
    cRZAutoRefCount<cIGZWinBtn> mSemesterButton;                                 // +0x1f4: the same of the hours left
    cRZAutoRefCount<cIGZWin> mLeftEnd;                                           // +0x1f8: one of the two is shown
    cRZAutoRefCount<cIGZWin> mSecondLeftEnd;                                     // +0x1fc
    cRZAutoRefCount<cIGZWin> mNarrowWantsFrame;                                  // +0x200
    cRZAutoRefCount<cIGZWin> mWideWantsFrame;                                    // +0x204
    cRZAutoRefCount<cITSWinAnimatedBMP> mWantsFrameAnimation;                    // +0x208
    cRZAutoRefCount<cIGZWin> mSubPanelFrame;                                     // +0x20c: between the parts and the right end
    // The right end of the panel, which has another look while a sub-panel is open.
    cRZAutoRefCount<cIGZWin> mRightEnd;                                          // +0x210
    cRZAutoRefCount<cIGZWin> mOpenRightEnd;                                      // +0x214
    cRZAutoRefCount<cIGZWin> mFoldedRightEnd;                                    // +0x218: the wants are folded away
    cRZAutoRefCount<cIGZWin> mFoldedOpenRightEnd;                                // +0x21c
    cRZAutoRefCount<cIGZWin> mWantsFrameEnd;                                     // +0x220
    cRZAutoRefCount<cIGZWin> mFoldedWantsPart;                                   // +0x224: in place of the wants
    // +0x228: the end cap while no sub-panel is open and the wants are not shown (0x640294)
    cRZAutoRefCount<cIGZWin> mFoldedClosedMark;
    // +0x22c: the end cap while no sub-panel is open but the wants are shown (0x640294)
    cRZAutoRefCount<cIGZWin> mClosedMark;
    cRZAutoRefCount<cIGZWin> mWantsHost;                                         // +0x230: the wants' window is in it
    cRZAutoRefCount<cIGZWin> mSubPanelHost;                                      // +0x234: the sub-panels' windows are in it
    cRZAutoRefCount<cIGZWin> mPanelButtons;                                      // +0x238
    cRZAutoRefCount<cIGZWin> mFoldedPanelButtons;                                // +0x23c
    cRZAutoRefCount<cIGZWin> mMoodHost;                                          // +0x240: with the mood bar
    cRZAutoRefCount<cIGZWin> mFoldedMoodHost;                                    // +0x244
    cRZAutoRefCount<cIGZWin> mSemesterPart;                                      // +0x248: one of these and mVacationPart
    cRZAutoRefCount<cIGZWin> mAgeParts;                                          // +0x24c
    cRZAutoRefCount<cIGZWin> mRankWindow;                                        // +0x250: found by the first tick
    bool mShowsWants = true;                                                     // +0x254
    // What TogglePanel brings back. DEVIATION(init): 0x63de93 leaves it and the others marked so as they are; the panel's
    // saved state and the first Sim shown set them before anything reads them.
    bool mShowedWants = false;                                                   // +0x255
    bool mIsScreenNarrow = false;                                                // +0x256: no room for wants and a sub-panel
    bool mIsPlatinum = false;                                                    // +0x257: DEVIATION(init)
    bool mRewardsEnabled = true;                                                 // +0x258
    bool mUsesSecondLeftEnd = false;                                             // +0x259
    int32_t mLevelState = kLevelStill;                                           // +0x25c
    int32_t mWantsFrame = kNarrowFrame;                                          // +0x260
    int32_t mInfluenceLevel = 0;                                                 // +0x264
    int32_t mShownInfluenceLevel = 0;                                            // +0x268: behind it while it is animated
    // The numbers shown last.
    int16_t mShownRank = 0;                                                      // +0x26c
    int16_t mShownDaysLeft = 0;                                                  // +0x26e: DEVIATION(init)
    int16_t mShownSemesterHours = 72;                                            // +0x270
    int16_t mShownCollegeFlags = 0;                                              // +0x272: DEVIATION(init)
    int16_t mShownSemester = 0;                                                  // +0x274: DEVIATION(init)
    cRZString mSemesterText;                                                     // +0x278
    PanelEntry mWantsPanel;                                                      // +0x298
    cRZAutoRefCount<cIGZWin> mVacationPart;                                      // +0x2a0
    cRZAutoRefCount<cITSWinProcStepFillBar> mVacationBar;                        // +0x2a4
    cRZAutoRefCount<cIGZWinBtn> mVacationButton;                                 // +0x2a8
    int16_t mShownVacationDays = 0;                                              // +0x2ac
    cRZString mVacationText;                                                     // +0x2b0
    cRZAutoRefCount<cITSWinProcFillBar> mLifetimeBar;                            // +0x2d0
    cRZAutoRefCount<cIGZWin> mLifetimeMark;                                      // +0x2d4: shown when the bar is full
    // +0x2d8: never set: only the ctor (0x63de93: null) and 0x63e1f7 (release) touch the two
    cRZAutoRefCount<cIGZUnknown> mUnidentified2D8;
    cRZAutoRefCount<cIGZUnknown> mUnidentified2DC;                               // +0x2dc
    cRZAutoRefCount<cIGZBuffer> mRisenLifetimeImage;                             // +0x2e0
    cRZAutoRefCount<cIGZBuffer> mLifetimeImage;                                  // +0x2e4
    int16_t mLifetimeScoreAtSelection = 0;                                       // +0x2e8: DEVIATION(init)
    // +0x2ec: unused: no method touches it, only the size asked of 0x63f106 tells of it. DEVIATION(init)
    uint32_t mUnidentified2EC = 0;

private:
    cIGZWin *PanelWindow() { return static_cast<cIGZWin *>(GetSecond()); }
    cIGZWin *ShownLeftEnd() { return (mUsesSecondLeftEnd ? mSecondLeftEnd : mLeftEnd).Get(); } // 0x63f144
    int32_t WantSlots();        // 0x63fde4: of the selected Sim
    bool ShowsWideWants() { return WantSlots() > 4; }
    bool IsStudent();
    bool HasPersonInfo();
    void ShowChild(uint32_t id, bool shown); // a child of the panel's window

    void AttachBars();
    void AttachInfluenceBar(int32_t level);
    void AttachMoodBar(int32_t withWants, cTSUIKeyboardAndMouseRouter &router);
    void AttachStepBars();
    void AttachWindows();
    void LoadImages();
    void RestoreState();
    void SaveState();
    void MakePanel(SubPanel panel); // 0x63ea12

    // Each answers with the part furthest right.
    cIGZWin *LayOutWithWants();
    cIGZWin *LayOutFolded();
    void ShowSubPanels();
    void FitSubPanelHost(bool atBottom);
    void StopWantsFrameAnimation();
    void OnWantSlotsChanged();
    void ShowCalloutOf(uint32_t trigger, bool show);
    bool OnCheatClick();

    cITSWinAnimatedBMP *ShownLevelAnimation(LevelAnimation animation)
    {
        return mLevelAnimations[mShownInfluenceLevel][animation].Get();
    }
    void ShowOnlyLevelBar();
    void ShowLevelAtOnce();

    bool WentToCollege(); // and is grown up; by mShownCollegeFlags
    AgePart GetAgePart();
    void AgeText(int16_t daysPassed, int16_t daysLeft, cRZString *out);
    void UpdateAgePart(AgePart part, bool animate);
    void UpdateYearBars(int32_t year, int16_t hoursInSemester, int16_t hoursLeft); // `year` from 0
    void SemesterText(int16_t hoursLeft, bool hasGraduated, cRZString *out);
    void UpdateClock();
    void UpdateJobPanel(bool isStudent);
    int32_t CalloutPointerDelta();
};
static_assert(sizeof(cTSWinProcLivePanel) == cTSWinProcLivePanel::kSize, "size");
static_assert(offsetof(cTSWinProcLivePanel, mAspirationBar) == 0xbc, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mLevelAnimations) == 0xd4, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mMoodBars) == 0x14c, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mMoodCallout) == 0x164, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mLifetimeCallout) == 0x180, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mSemesterBars) == 0x1ac, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mExamTakenBars) == 0x1cc, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mAgeButton) == 0x1f0, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mWantsFrameAnimation) == 0x208, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mWantsFrameEnd) == 0x220, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mWantsHost) == 0x230, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mRankWindow) == 0x250, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mShowsWants) == 0x254, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mUsesSecondLeftEnd) == 0x259, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mLevelState) == 0x25c, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mShownRank) == 0x26c, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mShownSemester) == 0x274, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mSemesterText) == 0x278, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mWantsPanel) == 0x298, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mShownVacationDays) == 0x2ac, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mLifetimeBar) == 0x2d0, "layout");
static_assert(offsetof(cTSWinProcLivePanel, mLifetimeScoreAtSelection) == 0x2e8, "layout");

extern "C" const OwnedVTable ts2_cTSWinProcLivePanel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLivePanel_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLivePanel_toggle_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLivePanel_target_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLivePanel_panel_vftable;
inline const void *cTSWinProcLivePanel::OwnVTable() { return &ts2_cTSWinProcLivePanel_vftable; }
inline const void *cTSWinProcLivePanel::OwnFaceVTable() { return &ts2_cTSWinProcLivePanel_face_vftable; }
inline const void *cTSWinProcLivePanel::OwnToggleVTable() { return &ts2_cTSWinProcLivePanel_toggle_vftable; }
inline const void *cTSWinProcLivePanel::OwnTargetVTable() { return &ts2_cTSWinProcLivePanel_target_vftable; }
inline const void *cTSWinProcLivePanel::OwnPanelVTable() { return &ts2_cTSWinProcLivePanel_panel_vftable; }
