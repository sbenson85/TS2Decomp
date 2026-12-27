// cTSWinProcPanelJob (src/ui/cTSWinProcPanelJob.h): the panel itself, its skills and badges. The pages are in
// cTSWinProcPanelJobPages.size.cpp and, for a student, cTSWinProcPanelJobStudies.size.cpp. Built /O1 as the game's.
#include "ui/cTSWinProcPanelJob.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZMessage2Standard.h"
#include "misc/UtilitiesD.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "ts/cTSNeighborManager.h"
#include "ui/ChildWindows.h"
#include "ui/HoverProxies.h"
#include "ui/PanelJobParts.h"
#include "ui/cIGZWinGen.h"
#include "ui/cITSWinAnimatedBMP.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUICommandManager.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"
#include "ui/cTSWinProcBusinessRewards.h"

#pragma comment(linker, "/alternatename:_cTSWinProcPanelJob_Constructor=??0cTSWinProcPanelJob@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPanelJob_Destructor=??1cTSWinProcPanelJob@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelJob_vftable=??_7cTSWinProcPanelJob@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelJob_face_vftable=??_7cTSWinProcPanelJob@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelJob_panel_vftable=??_7cTSWinProcPanelJob@@6BcITSWinProcPanelJob@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelJob_target_vftable=??_7cTSWinProcPanelJob@@6BcIGZMessageTarget2@@@")

using panel_job::FindDescendant;
using panel_job::WindowOf;

namespace {

using Panel = cTSWinProcPanelJob;

// Game messages; data 1 is the object id of the Sim they are about.
constexpr uint32_t kMsgObjectDeleted = 0x82;
constexpr uint32_t kMsgBadgesChanged = 0x90896788;
// The interface's messages, which cTSUIBridge sends when something about the selected Sim has changed.
constexpr uint32_t kMsgCareerChanged = 0x3abe58e6;
constexpr uint32_t kMsgSkillsChanged = 0x3abd2aba;

// Commands (param1) of the panel's windows; param2 is the window's id.
constexpr uint32_t kMouseEntered = 0x1000;
constexpr uint32_t kMouseLeft = 0x2000;
constexpr uint32_t kButtonClicked = 0x287259f6;
constexpr uint32_t kBarChanged = 0x2c43a897;

// Person data.
constexpr uint32_t kNeighborIdData = 0x1f;
constexpr uint32_t kAgeData = 0x3a;
constexpr int16_t kToddler = 1, kChild = 2; // of kAgeData
constexpr uint32_t kPensionData = 0x7b;

constexpr uint16_t kGraduatedFlag = 0x40; // of cITSPerson::GetPersonDataAD

// The skills in the order of their bars: the person data with the points, and the constant of a career that says how many
// its next level needs.
struct Skill {
    uint32_t mData, mNeededConstant;
};
constexpr Skill kSkillTable[Panel::kSkillCount] = {{10, 0x1004}, {12, 0x1005}, {11, 0x1007}, {17, 0x1006},
                                                   {18, 0x1009}, {15, 0x1008}, {9, 0x100b}};
constexpr int32_t kMostSkillPoints = 1000;
constexpr int32_t kSkillStep = 10;
constexpr uint32_t kNeededMark = 5; // in a skill's bar

// In kBadges.
constexpr uint32_t kTooYoungForBadges = 0xf0aeab42;
constexpr uint32_t kNoBadgesYet = 0xf0aeab43;
constexpr uint32_t kBadgeGridScript = 0xabba4550;

constexpr uint32_t kDescriptionDelay = 500; // milliseconds

cITSUIBridge *Bridge()
{
    cITSGlobals *const globals = TSGlobals();
    return globals ? static_cast<cITSUIBridge *>(globals->GetUIBridge()) : nullptr;
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPanelJob::cTSWinProcPanelJob()
{
    mWindowMessages.mIds.insert(kMsgCareerChanged);
    mWindowMessages.mIds.insert(kMsgSkillsChanged);
    mMessageIds.insert(kMsgObjectDeleted);
    mMessageIds.insert(kMsgBadgesChanged);
}

cTSWinProcPanelJob::~cTSWinProcPanelJob() noexcept {}

cITSWinProcPanelJob *__cdecl cTSWinProcPanelJob::Create() { return new cTSWinProcPanelJob; }

bool cTSWinProcPanelJob::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kMessageTargetIid) *ppv = static_cast<cIGZMessageTarget2 *>(this);
    else if (riid == cITSWinProcPanelJob::kIid) *ppv = static_cast<cITSWinProcPanelJob *>(this);
    else return cTSWinProcUCPSubPanel::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcPanelJob::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcUCPSubPanel::OnGenMessage5(window, message) || !PanelWindow()) return false;
    mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.AddNotifications(this, nullptr);
    for (uint32_t i = 0; i < kSkillCount; ++i) AttachSkillBar(i);
    AttachPerformanceBar();
    hover_proxies::Install(PanelWindow());
    AttachMajorName();
    AttachBadgeGrid();
    return true;
}

void cTSWinProcPanelJob::AttachSkillBar(uint32_t index)
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!PanelWindow()->GetChildInterfaceRecursive(kFirstSkillBar + index, cIGZWinGen::kIID, host.AsPPVoid())) return;
    cRZAutoRefCount<cITSWinProcStepFillBar> &bar = mSkillBars[index];
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(cITSWinProcStepFillBar::kClassId, cITSWinProcStepFillBar::kIid,
                                                      bar.AsPPVoid())))
        return;
    bar->SetOrientation(1);
    bar->SetStyle(2);
    bar->SetMin(0);
    bar->SetMax(kMostSkillPoints);
    bar->SetStep(kSkillStep);
    bar->SetEditable(TSGlobals()->TestingCheatsEnabled());
    bar->SetHostWindow(PanelWindowArg());
    host->SetWinProc(bar->AsWinProc());
}

void cTSWinProcPanelJob::AttachPerformanceBar()
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!PanelWindow()->GetChildInterfaceRecursive(kPerformanceBar, cIGZWinGen::kIID, host.AsPPVoid())) return;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(cITSWinProcFillBar::kClassId, cITSWinProcFillBar::kIid,
                                                      mPerformanceBar.AsPPVoid())))
        return;
    mPerformanceBar->SetOrientation(0);
    mPerformanceBar->SetStyle(1);
    host->SetWinProc(mPerformanceBar->AsWinProc());
}

// Has the major's name tell the panel when the mouse enters and leaves it (OnCommand).
void cTSWinProcPanelJob::AttachMajorName()
{
    const cRZAutoRefCount<cTSUIKeyboardAndMouseRouter> router(new cTSUIKeyboardAndMouseRouter);
    router->mTarget = reinterpret_cast<cIGZMessageTarget *>(PanelWindow());
    if (ifaces::cIGZWin *const name = PanelWindow()->GetChildWindowFromIDRecursive(kMajorName)) {
        router->Attach(name);
    }
}

void cTSWinProcPanelJob::AttachBadgeGrid()
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!PanelWindow()->GetChildInterfaceRecursive(kBadges, cIGZWinGen::kIID, host.AsPPVoid())) return;
    mBadgeGrid = new cTSWinProcBadgeGrid;
    mBadgeGrid->Attach(As<ifaces::cIGZWinGen>(host.Get()), kBadgeGridScript);
}

bool cTSWinProcPanelJob::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.RemoveNotifications(this, nullptr);
    mPerson = nullptr;
    mPerformanceBar = nullptr;
    mClassBarImage = nullptr;
    mSemesterLines = nullptr;
    mSemesterLine = nullptr;
    mClassBar = nullptr;
    mOldClassBar = nullptr;
    mFailingImage = nullptr;
    mPassingImage = nullptr;
    for (cRZAutoRefCount<cITSWinProcStepFillBar> &bar : mSkillBars) bar = nullptr;
    if (mMajorDescription) {
        mMajorDescription->AsPopup()->DestroyWindow();
        mMajorDescription = nullptr;
    }
    mBadgeGrid = nullptr;
    return cTSWinProcUCPSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcPanelJob::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (message->id) {
    case kMsgSkillsChanged:
        if (IsWindowVisibleInHierarchy(PanelWindow())) UpdateSkills();
        return true;
    case kMsgCareerChanged:
        if (IsWindowVisibleInHierarchy(PanelWindow())) ShowSim(false);
        return true;
    case cITSWinAnimatedBMP::kMsgFinished:
    case cITSWinAnimatedBMP::kMsgNextFrame:
        if (message->param1 == kLevelAnimation) FinishLevelAnimation();
        return true;
    default: return cRZWinProc4::DoWinProcMessage(window, message);
    }
}

bool cTSWinProcPanelJob::DoMessage(void *message)
{
    if (!IsWindowVisibleInHierarchy(PanelWindow()) || !message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    const auto isAboutPerson = [&] {
        return static_cast<int16_t>(mPerson->GetSimObject()->GetObjectId()) == static_cast<int32_t>(standard->GetData1());
    };
    switch (standard->GetType()) {
    case kMsgObjectDeleted:
        if (mPerson && isAboutPerson()) mPerson = nullptr;
        return true;
    case kMsgBadgesChanged:
        if (mPerson && standard->HasData1() && isAboutPerson()) UpdateBadges();
        return true;
    default: return false;
    }
}

bool cTSWinProcPanelJob::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (message->param1) {
    case kMouseEntered:
        if (message->param2 == kMajorName) ShowMajorDescription();
        return true;
    case kMouseLeft:
        if (message->param2 == kMajorName) HideMajorDescription();
        return true;
    case kButtonClicked: return OnButtonClicked(window, message);
    case kBarChanged: UpdateSkills(); return true;
    default: return false;
    }
}

bool cTSWinProcPanelJob::OnButtonClicked(ifaces::cIGZWin *, WindowMessage *message)
{
    switch (message->param2) {
    case kTeenSchoolButton: ShowTeen(FindDescendant(PanelWindow(), kTeenPage), kSchoolTab, true); break;
    case kTeenJobButton: ShowTeen(FindDescendant(PanelWindow(), kTeenPage), kTeenJobTab, true); break;
    case kPensionButton: ShowPensioner(FindDescendant(PanelWindow(), kPensionerPage), kPensionTab, true); break;
    case kPensionerJobButton: ShowPensioner(FindDescendant(PanelWindow(), kPensionerPage), kPensionerJobTab, true); break;
    case kSkillsButton:
    case kBadgesButton: ShowSkillsOrBadges(message->param2); return true;
    case kBusinessRewardsButton: ShowBusinessRewards(); return true;
    default: return false;
    }
    UpdateSkills();
    return true;
}

void cTSWinProcPanelJob::ShowSkillsOrBadges(uint32_t button)
{
    const bool skills = button == kSkillsButton;
    SetChildFlagNotify(PanelWindowArg(), kSkills, skills, 0);
    SetChildFlagNotify(PanelWindowArg(), kBadges, !skills, 0);
    FindChildAndSetEnabled(PanelWindow(), kSkillsButton, skills);
    FindChildAndSetEnabled(PanelWindow(), kBadgesButton, !skills);
    if (skills) UpdateSkills();
    else UpdateBadges();
}

void cTSWinProcPanelJob::ShowBusinessRewards()
{
    if (!mPerson) return;
    const cRZAutoRefCount<cTSWinProcBusinessRewards> rewards(new cTSWinProcBusinessRewards);
    rewards->LoadDialog(PersonData(kNeighborIdData));
    rewards->ShowModal();
}

void cTSWinProcPanelJob::SetLook(uint32_t look)
{
    constexpr uint32_t kLook1[] = {0x8cb609ab, 0xd06e0e91, 0x306e0ef1};
    constexpr uint32_t kLook0[] = {0x8cb609ac, 0xd06e0e90, 0x306e0ef0};
    for (const uint32_t id : kLook1) SetChildFlagNotify(PanelWindowArg(), id, look, 0);
    for (const uint32_t id : kLook0) SetChildFlagNotify(PanelWindowArg(), id, look ^ 1, 0);
}

bool cTSWinProcPanelJob::SetShowsCustomText(bool shows)
{
    if (shows == mShowsCustomText) return false;
    mShowsCustomText = shows;
    return true;
}

bool cTSWinProcPanelJob::SetCustomText(const cIGZString &text)
{
    if (mCustomText.IsEqual(text, true)) return false;
    mCustomText.Copy(text);
    return true;
}

// ---- the major's description -----------------------------------------------------------------------------------------

void cTSWinProcPanelJob::ShowMajorDescription()
{
    if (!PanelWindow()) return;
    if (!mMajorDescription) {
        mMajorDescription = new cTSWinProcMajorDescriptionPopup;
        if (!mMajorDescription->AsPopup()->LoadWindow()) mMajorDescription = nullptr;
        if (!mMajorDescription) return;
    }
    cITSWinProcPopup *const popup = mMajorDescription->AsPopup();
    if (cIGZWin *const anchor = FindDescendant(PanelWindow(), kMajorPopupAnchor)) {
        const auto *const area = reinterpret_cast<const cGZRect *>(anchor->GetScreenAreaPtr());
        popup->SetAnchorPosition(area->left, area->bottom, anchor->GetWidth());
    }
    cIGZWin *const name = FindDescendant(PanelWindow(), kMajorName);
    if (name) popup->SetAvoidRect(name->GetScreenAreaPtr());
    popup->SetParentWindow(As<cIGZUnknown>(PanelWindow()));
    if (name) popup->RequestShow(As<ifaces::cIGZWin>(name), kDescriptionDelay);
    else popup->Show();
}

void cTSWinProcPanelJob::HideMajorDescription()
{
    if (mMajorDescription) mMajorDescription->AsPopup()->Hide();
}

// ---- the Sim ---------------------------------------------------------------------------------------------------------

void cTSWinProcPanelJob::ShowSelectedSim()
{
    cITSUIBridge *const bridge = Bridge();
    mPerson = bridge ? bridge->GetSelectedPerson() : nullptr;
    ShowSim(true);
}

bool cTSWinProcPanelJob::HasGraduated() { return (mPerson->GetPersonDataAD() & kGraduatedFlag) != 0; }

int16_t cTSWinProcPanelJob::Pension() { return PersonData(kPensionData); }

void cTSWinProcPanelJob::HideJobParts(bool performance)
{
    SetChildFlagNotify(PanelWindowArg(), kNoJob, 0, 0);
    SetChildFlagNotify(PanelWindowArg(), kFriends, 0, 0);
    SetChildFlagNotify(PanelWindowArg(), kPerformanceBar, performance, 0);
}

void cTSWinProcPanelJob::ShowSim(bool newSim)
{
    if (!mPerson) return;
    const bool youngAdult = mPerson->IsYoungAdult();
    const bool pensioner = mPerson->IsElder() && Pension() > 0;
    const bool worker = (mPerson->IsAdult() && !youngAdult) || (mPerson->IsElder() && !pensioner);
    const bool graduated = HasGraduated();
    SetChildFlagNotify(PanelWindowArg(), kToddlerPage, mPerson->IsToddler(), 0);
    SetChildFlagNotify(PanelWindowArg(), kChildPage, mPerson->IsChild(), 0);
    SetChildFlagNotify(PanelWindowArg(), kTeenPage, mPerson->IsTeen(), 0);
    SetChildFlagNotify(PanelWindowArg(), kJobPage, worker, 0);
    SetChildFlagNotify(PanelWindowArg(), kStudentPage, youngAdult && !graduated, 0);
    SetChildFlagNotify(PanelWindowArg(), kGraduatePage, youngAdult && graduated, 0);
    SetChildFlagNotify(PanelWindowArg(), kPensionerPage, pensioner, 0);

    if (youngAdult) ShowStudent(FindDescendant(PanelWindow(), graduated ? kGraduatePage : kStudentPage), newSim);
    else if (worker) ShowJob(FindDescendant(PanelWindow(), kJobPage), newSim);
    else if (mPerson->IsChild()) ShowSchool(FindDescendant(PanelWindow(), kChildPage), newSim);
    else if (mPerson->IsTeen()) ShowTeen(FindDescendant(PanelWindow(), kTeenPage), mTeenTab, newSim);
    else if (pensioner) ShowPensioner(FindDescendant(PanelWindow(), kPensionerPage), mPensionerTab, newSim);
    else if (mPerson->IsToddler()) HideJobParts(false);
    UpdateSkills();
    if (newSim) UpdateBadges();
}

// Whether the skills have to show what a next level needs: a student's major until the degree, or the job a page shows,
// while it can still be promoted.
bool cTSWinProcPanelJob::ShowsNeededSkills()
{
    if (mPerson->IsYoungAdult() && mPerson->GetMajorObjectInfo()) return !HasGraduated();
    if (!mPerson->HasLinkedObjectInfo()) return false;
    const auto level = static_cast<int16_t>(mPerson->GetPersonLinkFlag());
    if (level >= mPerson->GetLinkedFemaleTextOffset()) return false;
    if (mPerson->IsTeen()) return mTeenTab == kTeenJobTab;
    if (mPerson->IsElder() && Pension() > 0) return mPensionerTab == kPensionerJobTab;
    return true;
}

void cTSWinProcPanelJob::UpdateSkills()
{
    if (!mPerson || !mPerson->IsHuman() || PersonData(kAgeData) <= kToddler) return;
    const bool showsNeeded = ShowsNeededSkills();
    for (uint32_t i = 0; i < kSkillCount; ++i) {
        cITSWinProcStepFillBar *const bar = mSkillBars[i].Get();
        if (!bar) continue;
        if (bar->IsChanged()) mPerson->SetPersonData(kSkillTable[i].mData, bar->GetValue(), 1);
        bar->SetValue(PersonData(kSkillTable[i].mData), false, false);
        bar->SetChanged(false);
        cIGZWin *const host = FindDescendant(PanelWindow(), kFirstSkillBar + i);
        cIGZWin *const mark = host ? As<cIGZWin>(host->GetChildWindowFromID(kNeededMark)) : nullptr;
        if (!mark) continue;
        if (showsNeeded) ShowNeededSkill(i, host, mark);
        else mark->Hide();
    }
}

// Puts the mark at the last step the next level needs; hides it when that is off the bar, as for no points at all.
void cTSWinProcPanelJob::ShowNeededSkill(uint32_t index, cIGZWin *host, cIGZWin *mark)
{
    cITSWinProcStepFillBar *const bar = mSkillBars[index].Get();
    const uint32_t constant = kSkillTable[index].mNeededConstant;
    const bool student = mPerson->IsYoungAdult() && mPerson->GetMajorObjectInfo();
    const int16_t needed =
        student ? mPerson->GetMajorConstantForKey(constant) : mPerson->GetNextLinkedConstant(constant);
    const int32_t stepWidth = host->GetWidth() / bar->GetStep();
    const int32_t steps = needed / (bar->GetMax() / bar->GetStep());
    const int32_t x = (steps - 1) * stepWidth;
    if (x < 0 || x > host->GetWidth() - stepWidth) {
        mark->Hide();
        return;
    }
    mark->MoveTo(x, mark->GetTop());
    mark->SetVisible(1);
}

void cTSWinProcPanelJob::UpdateBadges()
{
    if (!mBadgeGrid || !IsChildVisible(PanelWindow(), kBadges)) return;
    cITSPerson *const person = Bridge()->GetSelectedPerson();
    if (!person) return;
    const auto neighborId = static_cast<int16_t>(person->GetPersonData(kNeighborIdData, 1));
    auto *const neighbor = static_cast<cITSNeighbor *>(As<cITSNeighborManager>(TSGlobals()->GetNeighborManager())->GetNeighbor(neighborId, 1));
    if (!neighbor) return;
    const bool tooYoung = static_cast<int16_t>(person->GetPersonData(kAgeData, 1)) <= kChild && !person->IsYoungAdult();
    BadgeList badges;
    if (!tooYoung) CollectBadgesOf(neighbor, &badges, true);
    if (ifaces::cIGZWin *const window = PanelWindow()->GetChildWindowFromIDRecursive(kBadges)) {
        SetChildFlagNotify(window, kTooYoungForBadges, tooYoung, 0);
        SetChildFlagNotify(window, kNoBadgesYet, !tooYoung && badges.empty(), 0);
    }
    mBadgeGrid->SetBadges(&badges);
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcPanelJobAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnButtonClicked(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButtonClicked(window, message);
}
void __fastcall Adapters::ShowSelectedSim(Self *self) { self->Self::ShowSelectedSim(); }
void __fastcall Adapters::SetLook(cITSWinProcUCPSubPanel *face, void *, uint32_t look)
{
    static_cast<Self *>(face)->Self::SetLook(look);
}
bool __fastcall Adapters::SetShowsCustomText(cITSWinProcPanelJob *face, void *, bool shows)
{
    return static_cast<Self *>(face)->Self::SetShowsCustomText(shows);
}
bool __fastcall Adapters::SetCustomText(cITSWinProcPanelJob *face, void *, const cIGZString &text)
{
    return static_cast<Self *>(face)->Self::SetCustomText(text);
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
void __fastcall Adapters::ShowSim(Self *self, void *, bool newSim) { self->ShowSim(newSim); }
void __fastcall Adapters::ShowTeen(Self *self, void *, cIGZWin *page, int32_t tab, bool newSim)
{
    self->ShowTeen(page, tab, newSim);
}
void __fastcall Adapters::ShowPensioner(Self *self, void *, cIGZWin *page, int32_t tab, bool newSim)
{
    self->ShowPensioner(page, tab, newSim);
}
void __fastcall Adapters::ShowStudent(Self *self, void *, cIGZWin *page, bool newSim) { self->ShowStudent(page, newSim); }
void __fastcall Adapters::ShowStudies(Self *self, void *, cIGZWin *page, bool newSim) { self->ShowStudies(page, newSim); }
void __fastcall Adapters::ShowSchool(Self *self, void *, cIGZWin *page, bool newSim) { self->ShowSchool(page, newSim); }
void __fastcall Adapters::ShowJob(Self *self, void *, cIGZWin *page, bool newSim) { self->ShowJob(page, newSim); }
void __fastcall Adapters::ShowPension(Self *self, void *, cIGZWin *page, bool newSim) { self->ShowPension(page, newSim); }
void __fastcall Adapters::UpdateSkills(Self *self) { self->UpdateSkills(); }
void __fastcall Adapters::UpdateBadges(Self *self) { self->UpdateBadges(); }
void __fastcall Adapters::ShowMajorDescription(Self *self) { self->ShowMajorDescription(); }
void __fastcall Adapters::HideMajorDescription(Self *self) { self->HideMajorDescription(); }
