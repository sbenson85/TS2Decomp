#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cNotificationHelp1.h"
#include "rz/cRZString.h"
#include "ts/cTSBadge.h"
#include "ts/cTSPerson.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSWinProcBadgeGrid.h"
#include "ui/cTSWinProcMajorDescriptionPopup.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcPanelJob (iid 0x27e17d0a): the +0x14 face, by which the panel is known.
class cITSWinProcPanelJob : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x27e17d0a;

    virtual void ShowSelectedSim() = 0;       // slot 3
    virtual void SetLook(uint32_t look) = 0;  // slot 4: 1 while the wants and fears are shown
    // Slots 5 and 6: whether a student's page shows the text of slot 6 instead of what the Sim has to do this semester.
    // Both answer whether that changed anything; what is shown changes with the page.
    virtual bool SetShowsCustomText(bool shows) = 0;
    virtual bool SetCustomText(const cIGZString &text) = 0;
};

// cTSWinProcPanelJob (0xb0 bytes; RVAs 1.18.0.187): the live mode panel with the selected Sim's career. It has a page for
// each age: school for a child, school and job tabs for a teen, the studies for a young adult, the job for an adult, and
// tabs for the pension and the job for a pensioner. Beside it are the seven skills, with a mark where the next promotion
// needs them, and the talent badges, of which the player sees one at a time.
//   +0x00 cRZWinProc4 (the game's vtable 0xde5dac, 26 slots)
//   +0x08 cITSWinProcUCPSubPanel (0xde5e18, 16 slots)
//   +0x14 cITSWinProcPanelJob (0xde5e5c, 7 slots)
//   +0x18 cIGZMessageTarget2 (0xde5e7c, 4 slots)
class cTSWinProcPanelJob : public cTSWinProcUCPSubPanel, public cITSWinProcPanelJob, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0xb0;
    static constexpr uint32_t kOriginalVTable = 0xde5dac;
    static constexpr uint32_t kOriginalFaceVTable = 0xde5e18;
    static constexpr uint32_t kOriginalPanelVTable = 0xde5e5c;
    static constexpr uint32_t kOriginalTargetVTable = 0xde5e7c;
    static constexpr uint32_t kClassId = 0x77e17d08;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;

    enum Control : uint32_t {
        kToddlerPage = 0xa1,
        kChildPage = 0xa2,
        kTeenPage = 0xa3,
        kJobPage = 0xa4,
        kNoJob = 0xa5,
        kSkills = 0xa6,
        kPerformanceBar = 0xa7, // of the job or the school
        kFriends = 0xa8,        // that the next promotion needs
        kPensionerPage = 0xa9,
        kStudentPage = 0xaa,
        kGraduatePage = 0xab,
        kBadges = 0xae,
        // Of the teen's page: a page for one without a job, one for each tab, and the tabs' buttons.
        kTeenSchoolOnlyPage = 0xb1,
        kTeenSchoolPage = 0xb2,
        kTeenJobPage = 0xb3,
        kTeenSchoolButton = 0xb4,
        kTeenJobButton = 0xb5,
        // The same of the pensioner's.
        kPensionOnlyPage = 0xc1,
        kPensionPage = 0xc2,
        kPensionerJobPage = 0xc3,
        kPensionButton = 0xc4,
        kPensionerJobButton = 0xc5,
        kSkillsButton = 0x506e0940,
        kBadgesButton = 0x506e0941,
        kBusinessRewardsButton = 0x106e0919,
        kFirstSkillBar = 0x4bdeff01,
        kStudies = 0x2ea70169,          // of a student's page
        kMajorName = 0x2ea70171,        // of the studies: the description pops up over it
        kMajorPopupAnchor = 0x2ea70186, // where it does
        kLevelAnimation = 0x2ea70187,   // the college page's, while the semester changes
    };
    static constexpr int kSkillCount = 7;

    enum TeenTab : int32_t { kSchoolTab = 1, kTeenJobTab = 2 };
    enum PensionerTab : int32_t { kPensionTab = 3, kPensionerJobTab = 4 };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnPanelVTable();
    static const void *OwnTargetVTable();

    cTSWinProcPanelJob();                    // 0x6550a4
    ~cTSWinProcPanelJob() noexcept override; // 0x6551dd (deleting: 0x655352)
    cTSWinProcPanelJob(const cTSWinProcPanelJob &) = delete;
    cTSWinProcPanelJob &operator=(const cTSWinProcPanelJob &) = delete;

    static cITSWinProcPanelJob *__cdecl Create(); // 0x655682: a new panel's +0x14 face
    static uint32_t __cdecl GetClassId() { return kClassId; } // 0x6556c2

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x655ce9
    uint32_t AddRef() override { return cTSWinProcUCPSubPanel::AddRef(); }
    uint32_t Release() override { return cTSWinProcUCPSubPanel::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x655488
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x659dfb: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x65a3be: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x65a361
    virtual bool OnButtonClicked(ifaces::cIGZWin *window, WindowMessage *message);   // slot 25, 0x65a15d

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel4() override { ShowSelectedSim(); }
    void SetWantsShown(uint32_t look) override { SetLook(look); }

    // cITSWinProcPanelJob
    void ShowSelectedSim() override;                     // slot 3, 0x65a60e
    void SetLook(uint32_t look) override;                // slot 4, 0x655d5d
    bool SetShowsCustomText(bool shows) override;        // slot 5, 0x659d30
    bool SetCustomText(const cIGZString &text) override; // slot 6, 0x655e01

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // slot 3, 0x655374: the Sim is deleted, or has another badge

    // 0x65a64f: the page of the Sim's age. `newSim`, here and below: another Sim is shown, rather than news of the same.
    void ShowSim(bool newSim);
    // The pages, each in its window, which may be missing.
    void ShowTeen(cIGZWin *page, int32_t tab, bool newSim);      // 0x6599d3
    void ShowPensioner(cIGZWin *page, int32_t tab, bool newSim); // 0x657f64
    void ShowStudent(cIGZWin *page, bool newSim);                // 0x659d4b
    void ShowStudies(cIGZWin *page, bool newSim);                // 0x655e2b
    void ShowSchool(cIGZWin *page, bool newSim);                 // 0x6590eb
    void ShowJob(cIGZWin *page, bool newSim);                    // 0x6581ca
    void ShowPension(cIGZWin *page, bool newSim);                // 0x658f06
    // 0x657d17 (__stdcall): the letters of the week in the language's order, those of `days` (a bit for each, the first
    // day's lowest) as work days, and the mark on today's.
    static void __stdcall ShowWorkDays(cIGZWin *week, int32_t days, bool newSim);

    void UpdateSkills(); // 0x65a98d: a skill the player has changed is stored first
    void UpdateBadges(); // 0x65a48e: when they are what the player sees
    void ShowMajorDescription(); // 0x658d8c
    void HideMajorDescription(); // 0x6556d9

    nRZSTD::cNotificationHelp1 mWindowMessages;                    // +0x1c
    MessageIdSet mMessageIds;                                      // +0x28
    cRZAutoRefCount<cITSPerson> mPerson;                           // +0x30
    cRZAutoRefCount<cITSWinProcStepFillBar> mSkillBars[kSkillCount]; // +0x34
    cRZAutoRefCount<cITSWinProcFillBar> mPerformanceBar;           // +0x50
    // The bar with a student's class performance, as high as the semester. While the semester changes, the last one shows
    // in mOldClassBar until the animation has played.
    cRZAutoRefCount<cIGZBuffer> mClassBarImage;                    // +0x54: what mClassBar is framed from
    cRZAutoRefCount<cIGZBuffer> mSemesterLines;                    // +0x58: drawn with mSemesterLine
    cRZAutoRefCount<cIGZBuffer> mSemesterLine;                     // +0x5c
    cRZAutoRefCount<cITSWinProcStepFillBar> mClassBar;             // +0x60
    cRZAutoRefCount<cIGZBuffer> mFailingImage;                     // +0x64
    cRZAutoRefCount<cIGZBuffer> mPassingImage;                     // +0x68
    cRZAutoRefCount<cITSWinProcStepFillBar> mOldClassBar;          // +0x6c
    cRZAutoRefCount<cITSWinProcMajorDescriptionPopup> mMajorDescription; // +0x70: made when first shown
    cRZAutoRefCount<cITSWinProcBadgeGrid> mBadgeGrid;              // +0x74
    cRZString mCustomText;                                         // +0x78
    bool mShowsCustomText = false;                                 // +0x98
    int32_t mTeenTab = kSchoolTab;                                 // +0x9c
    int32_t mPensionerTab = kPensionTab;                           // +0xa0
    // What ShowStudies showed last. DEVIATION(init): 0x6550a4 leaves the first two as they are; nothing reads them before
    // the first Sim, whose page sets them.
    int32_t mShownSemester = 0;                                    // +0xa4
    int32_t mShownSemesterCount = 0;                               // +0xa8
    int16_t mShownPerformance = -1;                                // +0xac

private:
    struct Studies; // what ShowStudies tells about a student (the .cpp file)

    cIGZWin *PanelWindow() { return static_cast<cIGZWin *>(GetSecond()); }
    ifaces::cIGZWin *PanelWindowArg() { return static_cast<ifaces::cIGZWin *>(GetSecond()); }
    int16_t PersonData(uint32_t index) { return static_cast<int16_t>(mPerson->GetPersonData(index, 1)); }
    bool HasGraduated();
    int16_t Pension();
    void HideJobParts(bool performance); // of what the pages share; the performance bar stays if it is a school's

    void AttachSkillBar(uint32_t index);
    void AttachPerformanceBar();
    void AttachMajorName();
    void AttachBadgeGrid();
    void FinishLevelAnimation();
    void ShowBusinessRewards();
    void ShowSkillsOrBadges(uint32_t button);
    bool ShowsNeededSkills();
    void ShowNeededSkill(uint32_t index, cIGZWin *host, cIGZWin *mark);

    void ShowJobTitle(cIGZWin *title);
    void ShowTimeOff(cIGZWin *timeOff);
    void ShowFriends(cIGZWin *friends);
    void ShowPerformance(int32_t least, int32_t most, int16_t value, const cIGZString &tooltip);

    void ShowMajor(cIGZWin *page);
    void ShowGradePoints(cIGZWin *page);
    void ShowSemesterWork(cIGZWin *page);
    void ShowProgress(cIGZWin *page, bool newSim);
    void MoveLevelWindows(cIGZWin *page, const Studies &studies, bool newSim);
    void UpdateClassBar(cIGZWin *page, const Studies &studies, bool newSim);
    void FrameClassBar(const Studies &studies);
    void MovePassMark(cIGZWin *page, const Studies &studies);
    void DrawSemesterLines(cIGZWin *page, const Studies &studies);
};
static_assert(sizeof(cTSWinProcPanelJob) == cTSWinProcPanelJob::kSize, "size");
static_assert(offsetof(cTSWinProcPanelJob, mWindowMessages) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcPanelJob, mMessageIds) == 0x28, "layout");
static_assert(offsetof(cTSWinProcPanelJob, mPerson) == 0x30, "layout");
static_assert(offsetof(cTSWinProcPanelJob, mSkillBars) == 0x34, "layout");
static_assert(offsetof(cTSWinProcPanelJob, mPerformanceBar) == 0x50, "layout");
static_assert(offsetof(cTSWinProcPanelJob, mClassBar) == 0x60, "layout");
static_assert(offsetof(cTSWinProcPanelJob, mOldClassBar) == 0x6c, "layout");
static_assert(offsetof(cTSWinProcPanelJob, mBadgeGrid) == 0x74, "layout");
static_assert(offsetof(cTSWinProcPanelJob, mCustomText) == 0x78, "layout");
static_assert(offsetof(cTSWinProcPanelJob, mShowsCustomText) == 0x98, "layout");
static_assert(offsetof(cTSWinProcPanelJob, mTeenTab) == 0x9c, "layout");
static_assert(offsetof(cTSWinProcPanelJob, mShownPerformance) == 0xac, "layout");

extern "C" const uint8_t cTSWinProcPanelJob_Constructor; // 0x6550a4
extern "C" const uint8_t cTSWinProcPanelJob_Destructor;  // 0x6551dd

extern "C" const OwnedVTable ts2_cTSWinProcPanelJob_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelJob_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelJob_panel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelJob_target_vftable;
inline const void *cTSWinProcPanelJob::OwnVTable() { return &ts2_cTSWinProcPanelJob_vftable; }
inline const void *cTSWinProcPanelJob::OwnFaceVTable() { return &ts2_cTSWinProcPanelJob_face_vftable; }
inline const void *cTSWinProcPanelJob::OwnPanelVTable() { return &ts2_cTSWinProcPanelJob_panel_vftable; }
inline const void *cTSWinProcPanelJob::OwnTargetVTable() { return &ts2_cTSWinProcPanelJob_target_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcPanelJob.cpp): each runs the member qualified.
struct cTSWinProcPanelJobAdapters {
    using Self = cTSWinProcPanelJob;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClicked(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall ShowSelectedSim(Self *self); // the faces' slots are thunks to it
    static void __fastcall SetLook(cITSWinProcUCPSubPanel *face, void *, uint32_t look);
    static bool __fastcall SetShowsCustomText(cITSWinProcPanelJob *face, void *, bool shows);
    static bool __fastcall SetCustomText(cITSWinProcPanelJob *face, void *, const cIGZString &text);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
    static void __fastcall ShowSim(Self *self, void *, bool newSim);
    static void __fastcall ShowTeen(Self *self, void *, cIGZWin *page, int32_t tab, bool newSim);
    static void __fastcall ShowPensioner(Self *self, void *, cIGZWin *page, int32_t tab, bool newSim);
    static void __fastcall ShowStudent(Self *self, void *, cIGZWin *page, bool newSim);
    static void __fastcall ShowStudies(Self *self, void *, cIGZWin *page, bool newSim);
    static void __fastcall ShowSchool(Self *self, void *, cIGZWin *page, bool newSim);
    static void __fastcall ShowJob(Self *self, void *, cIGZWin *page, bool newSim);
    static void __fastcall ShowPension(Self *self, void *, cIGZWin *page, bool newSim);
    static void __fastcall UpdateSkills(Self *self);
    static void __fastcall UpdateBadges(Self *self);
    static void __fastcall ShowMajorDescription(Self *self);
    static void __fastcall HideMajorDescription(Self *self);
};
