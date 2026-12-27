// cTSWinProcSetMajorDialog (src/ui/cTSWinProcSetMajorDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcSetMajorDialog.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZPersistResourceManager.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZTimerService.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSPerson.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesD.h"
#include "rz/GameAllocator.h"
#include "rz/MiscHelpersA.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObjectSelector.h"
#include "ui/HoverProxies.h"
#include "ui/UINameText.h"
#include "ui/VacationDialogParts.h" // TableText
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cITSUICollegeSupport.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUICollegeMajorInfo.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcThumbnail.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSetMajorDialog_vftable=??_7cTSWinProcSetMajorDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSetMajorDialog_face_vftable=??_7cTSWinProcSetMajorDialog@@6BcITSWinProcSetMajorDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSetMajorDialog_object_vftable=??_7cTSWinProcSetMajorDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcSetMajorDialog_Constructor=??0cTSWinProcSetMajorDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSetMajorDialog_Destructor=??1cTSWinProcSetMajorDialog@@UAE@XZ")

using Window = ifaces::cIGZWin;
using Person = ifaces::cITSPerson;
using vacation_ui::TableText;

namespace {

constexpr uint32_t kWinFlagCenter = 0x2000;

// Windows of the script. The panel has the texts and pictures of the chosen major.
constexpr uint32_t kPanelWindow = 0xb000;
constexpr uint32_t kTitleText = 0xb001;
constexpr uint32_t kDescriptionText = 0xb002;
constexpr uint32_t kFirstCoursePicture = 0xb003;
constexpr uint32_t kLastCoursePicture = 0xb008;
constexpr uint32_t kFirstSkillText = 0xba06;
constexpr uint32_t kLastSkillText = 0xba09;
constexpr uint32_t kPromptWindow = 0xe000;
constexpr uint32_t kPortraitWindow = 0xf000;

constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kNamePrompts = 0xc9;
constexpr uint16_t kSkillNames = 0x88;

// Person data words. The major is the id of its object in two halves.
constexpr uint32_t kDataGender = 0x41;
constexpr uint32_t kDataMajorLow = 0xaa;
constexpr uint32_t kDataMajorHigh = 0xab;
constexpr uint16_t kFemale = 1;

uint16_t LowHalf(uint32_t guid) { return static_cast<uint16_t>(guid); }
uint16_t HighHalf(uint32_t guid) { return static_cast<uint16_t>(guid >> 16); }
uint32_t GuidOf(uint16_t low, uint16_t high) { return static_cast<uint32_t>(high) << 16 | low; }

Window *ParentOf(Window *window) { return static_cast<Window *>(window->GetParent()); }
Window *WindowOf(cIGZWinBitmap *bitmap) { return static_cast<Window *>(bitmap->GetWindow()); }

cITSUICollegeSupport *CollegeSupport()
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    return services ? static_cast<cITSUICollegeSupport *>(services->GetService8()) : nullptr;
}

// The name of a skill by the bit the majors keep it as; empty for one it does not know.
cRZString SkillName(uint32_t skill)
{
    uint16_t entry;
    switch (skill) {
    case 0x01: entry = 2; break;
    case 0x02: entry = 3; break;
    case 0x04: entry = 4; break;
    case 0x08: entry = 5; break;
    case 0x10: entry = 6; break;
    case 0x20: entry = 7; break;
    case 0x40: entry = 1; break;
    default: return {};
    }
    return TableText(kSkillNames, entry, kTextGroup).mString;
}

} // namespace

// Both are what the members do by themselves.
// DEVIATION(init): 0x6de055 leaves mLastTick, mMinimumWidth, mMajorId and mMajorGuid as the block had them; each is
// written before the game reads it.
cTSWinProcSetMajorDialog::cTSWinProcSetMajorDialog() {}

cTSWinProcSetMajorDialog::~cTSWinProcSetMajorDialog() noexcept {}

cITSWinProcSetMajorDialog *__cdecl cTSWinProcSetMajorDialog::Create() { return new cTSWinProcSetMajorDialog; }

bool cTSWinProcSetMajorDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcSetMajorDialog::kIid) {
        *ppv = static_cast<cITSWinProcSetMajorDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- The window's messages ------------------------------------------------------------------------------------------

bool cTSWinProcSetMajorDialog::DoWinProcMessage(Window *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kFocusGained) return true;
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcSetMajorDialog::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->SetFlag(kWinFlagCenter, 1);
    mPortrait = new cTSWinProcThumbnail;
    mPortrait->AttachToChild(As<::cIGZWin>(mWindow.Get()), kPortraitWindow);
    mWindow->GetChildInterfaceRecursive(kPanelWindow, ::cIGZWin::kIid, mPanel.AsPPVoid());

    cRZAutoRefCount<cIGZTimerService> timer;
    QueryServiceInto<cGZTimerService::kServiceId, cIGZTimerService::kIid>(timer.AsPPVoid());
    mTimer = timer;
    mPanelLeft.mSteps = 5;
    mPanelLeft.mMinChangeSq = 1.0f;
    mPanelLeft.mMinChange = 1.0f;
    mPanelLeft.Snap(0.0f);

    hover_proxies::Install(As<::cIGZWin>(mWindow.Get()));
    mMinimumWidth = static_cast<uint32_t>(mWindow->GetWidth());
    if (mPanel) mPanel->MoveTo(0, 0);
    return true;
}

bool cTSWinProcSetMajorDialog::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mNeighbor = nullptr;
    mPortrait = nullptr;
    mPanel = nullptr;
    mTimer = nullptr;
    return true;
}

bool cTSWinProcSetMajorDialog::OnCommand(Window *window, WindowMessage *message)
{
    return message->param1 == kCommandButtonClick && OnButtonClick(window, message);
}

bool cTSWinProcSetMajorDialog::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    const uint32_t id = message->param2;
    if (id >= kMajorButtons + kFirstMajor && id <= kMajorButtons + kLastMajor) {
        ShowMajor(id - kMajorButtons);
        return false;
    }
    if (id == kButtonAccept) return AcceptMajor();
    if (id == kButtonCancel) return CancelChoice();
    return false;
}

// Moves the panel to where its smoothed left edge is now; the window grows with it but is never narrower than it was.
bool cTSWinProcSetMajorDialog::OnTick(Window *)
{
    if (!mTimer || !mWindow || !mPanel || !mPanelMoving) return true;
    const uint32_t now = mTimer->GetTime();
    mPanelLeft.Step(now - mLastTick);
    mLastTick = now;
    mPanel->MoveTo(static_cast<int32_t>(mPanelLeft.mCurrent), mPanel->GetTop());

    const auto right = static_cast<uint32_t>(mPanel->GetRight() + ParentOf(mPanel.Get())->GetLeft());
    const uint32_t width = std::max(right, mMinimumWidth);
    if (width != static_cast<uint32_t>(mWindow->GetWidth())) mWindow->SetWidth(static_cast<int32_t>(width));
    mPanelMoving = mPanelLeft.mCurrent != mPanelLeft.mTarget;
    return true;
}

// ---- The Sim and its major ------------------------------------------------------------------------------------------

// The Sim as it is on the running lot; null when it is not there.
Person *cTSWinProcSetMajorDialog::FindPerson()
{
    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectTable *const objects = globals ? globals->GetObjectTable() : nullptr;
    return objects ? As<Person>(objects->FindObjectByHandle(mNeighbor->GetPersonDataId())) : nullptr;
}

bool cTSWinProcSetMajorDialog::AcceptMajor()
{
    if (!mWindow) return false;
    if (mNeighbor) {
        mNeighbor->SetAttribute(kDataMajorLow, LowHalf(mMajorGuid));
        mNeighbor->SetAttribute(kDataMajorHigh, HighHalf(mMajorGuid));
        if (Person *const person = FindPerson()) {
            person->SetPersonData(kDataMajorLow, LowHalf(mMajorGuid), 1);
            person->SetPersonData(kDataMajorHigh, HighHalf(mMajorGuid), 1);
            if (auto *const bridge = static_cast<cITSUIBridge *>(TSGlobals()->GetUIBridge()))
                bridge->SendCommand(cITSUIBridge::kRefreshCareer, 0, 0, false);
        }
    }
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

bool cTSWinProcSetMajorDialog::CancelChoice()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    mState = kCommandB;
    return true;
}

bool cTSWinProcSetMajorDialog::FillWindow()
{
    if (!mNeighbor || !mWindow) return true;
    if (cITSUICollegeSupport *const college = CollegeSupport()) {
        LoadMajor(*college);
        FillButtons(*college);
    }
    if (mPortrait) {
        mPortrait->SetUseSmallIcon(false);
        mPortrait->SetObjectInfo(As<cITSObjectSelector>(mNeighbor->GetPersonData()));
    }
    ShowPrompt();
    SetWindowEnabled(mWindow.Get(), kButtonAccept, mMajorId != kNoMajor);
    return true;
}

// The Sim's major now, if it has one.
void cTSWinProcSetMajorDialog::LoadMajor(cITSUICollegeSupport &college)
{
    cITSUICollegeMajorInfo *major = nullptr;
    if (cITSGlobals *const globals = TSGlobals(); globals && globals->GetObjectTable()) {
        if (Person *const person = FindPerson()) {
            major = college.GetMajorByGuid(
                GuidOf(person->GetPersonData(kDataMajorLow, 1), person->GetPersonData(kDataMajorHigh, 1)));
        } else {
            major = college.GetMajorByGuid(
                GuidOf(mNeighbor->GetAttribute(kDataMajorLow), mNeighbor->GetAttribute(kDataMajorHigh)));
        }
    }
    mMajorId = major ? static_cast<uint32_t>(major->GetMajorId()) : kNoMajor;
    mMajorGuid = major ? major->GetGuid() : 0;
}

void cTSWinProcSetMajorDialog::FillButtons(cITSUICollegeSupport &college)
{
    for (uint32_t id = kFirstMajor; id <= kLastMajor; ++id) {
        cRZAutoRefCount<cIGZWinBtn> button;
        if (!mWindow->GetChildInterfaceRecursive(kMajorButtons + id, cIGZWinBtn::kIID, button.AsPPVoid())) continue;
        if (cITSUICollegeMajorInfo *const major = college.GetMajorById(id))
            button->SetTooltip(ui_text::FormatMajorName(major->GetName()));
        if (id == mMajorId) {
            button->SetOn();
        } else {
            button->SetOff();
        }
    }
}

// Asks for the Sim's major by name: to declare one, or to change the one it has.
void cTSWinProcSetMajorDialog::ShowPrompt()
{
    auto *const label = static_cast<Window *>(mWindow->GetChildWindowFromIDRecursive(kPromptWindow));
    if (label == nullptr) return;
    const bool female = mNeighbor->GetAttribute(kDataGender) == kFemale;
    const uint16_t entry = mMajorId != kNoMajor ? (female ? 8 : 7) : (female ? 4 : 3);
    const TableText prompt(kNamePrompts, entry, kTextGroup);

    cRZString first;
    cRZString last;
    As<cITSObjectSelector>(mNeighbor->GetPersonData())->CopyCatalogName(&first);
    As<cITSObjectSelector>(mNeighbor->GetPersonData())->CopyCatalogDescription(&last);
    const cRZString fullName = *ui_text::JoinFullName(&first, &last);
    cRZString caption;
    caption.Sprintf(prompt.ToChar(), fullName.ToChar());
    label->SetCaption(&caption);
}

// ---- The panel ------------------------------------------------------------------------------------------------------

void cTSWinProcSetMajorDialog::ShowMajor(uint32_t majorId)
{
    const bool slidesOut = majorId != mMajorId || !mPanelOut;
    mMajorId = majorId;
    if (mWindow) {
        for (uint32_t id = kFirstMajor; id <= kLastMajor; ++id)
            FindChildAndSetEnabled(mWindow.Get(), kMajorButtons + id, id == majorId);
    }
    SetWindowEnabled(mWindow.Get(), kButtonAccept, true);

    if (slidesOut) ShowMajorInfo();
    if (slidesOut != mPanelOut) StartPanel(slidesOut);
}

// The chosen major in the panel. One the game does not know leaves the panel and the guid as they are.
void cTSWinProcSetMajorDialog::ShowMajorInfo()
{
    if (!mPanel) return;
    cITSUICollegeSupport *const college = CollegeSupport();
    cITSUICollegeMajorInfo *const major = college ? college->GetMajorById(mMajorId) : nullptr;
    if (major == nullptr) return;
    mMajorGuid = major->GetGuid();

    cRZAutoRefCount<cIGZWinText> title;
    if (mPanel->GetChildInterface(kTitleText, cIGZWinText::kIID, title.AsPPVoid()))
        title->SetCaption(ui_text::FormatMajorName(major->GetName()));
    cRZAutoRefCount<cIGZWinTextEdit> description;
    if (mPanel->GetChildInterface(kDescriptionText, cIGZWinTextEdit::kIID, description.AsPPVoid())) {
        description->SetText(major->GetDescription(), false);
        description->ScrollToTop();
    }
    ShowCourses(*major);
    ShowSkills(*major);
}

void cTSWinProcSetMajorDialog::ShowCourses(cITSUICollegeMajorInfo &major)
{
    for (uint32_t id = kFirstCoursePicture; id <= kLastCoursePicture; ++id) {
        cRZAutoRefCount<cIGZWinBitmap> picture;
        if (!mPanel->GetChildInterface(id, cIGZWinBitmap::kIID, picture.AsPPVoid())) continue;
        WindowOf(picture.Get())->Hide();
        cRZString name;
        cGZPersistResourceKey icon{};
        if (!major.GetCourse(id - kFirstCoursePicture, &name, &icon)) continue;

        cRZAutoRefCount<cIGZLegacyImage> image;
        if (cITSUIServiceManager *const services = GetUIServiceManager()) {
            if (auto *const thumbnails = static_cast<cITSUIThumbnailService *>(services->GetService3()))
                thumbnails->GetKeyThumbnail(&icon, cIGZBuffer::kIid, image.AsPPVoid());
        }
        picture->SetImage(image.Get());
        WindowOf(picture.Get())->SetCaption(&name);
        WindowOf(picture.Get())->SetVisible(1);
    }
}

void cTSWinProcSetMajorDialog::ShowSkills(cITSUICollegeMajorInfo &major)
{
    for (uint32_t id = kFirstSkillText; id <= kLastSkillText; ++id) {
        cRZAutoRefCount<cIGZWinText> label;
        if (!mPanel->GetChildInterface(id, cIGZWinText::kIID, label.AsPPVoid())) continue;
        label->GetWindow()->Hide();
        uint32_t skill = 0;
        if (!major.GetSkill(id - kFirstSkillText, &skill)) continue;
        const cRZString name = SkillName(skill);
        label->SetCaption(&name);
        label->GetWindow()->SetVisible(1);
    }
}

// Sets the panel on its way: out from under the buttons to the right edge of its parent, or back. OnTick moves it.
void cTSWinProcSetMajorDialog::StartPanel(bool out)
{
    if (!mTimer || !mPanel) return;
    mPanelOut = out;
    mPanelMoving = true;
    mPanelLeft.mCurrent = static_cast<float>(mPanel->GetLeft());
    const int32_t left = out ? ParentOf(mPanel.Get())->GetWidth() - mPanel->GetWidth() : 0;
    mPanelLeft.SetTarget(static_cast<float>(left));
    mLastTick = mTimer->GetTime();
}

// ---- cITSObjectDialog -----------------------------------------------------------------------------------------------

void cTSWinProcSetMajorDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = target;
}

void cTSWinProcSetMajorDialog::Bind(cITSObjectHandle *object, const void *)
{
    mState = kIdle;
    if (mTarget == nullptr || object == nullptr) return;
    if (cITSGlobals *const globals = TSGlobals()) {
        if (ifaces::cITSNeighborManager *const neighbors = globals->GetNeighborManager())
            mNeighbor = As<cITSNeighbor>(neighbors->GetNeighbor(object->GetObjectId(), 1));
    }
}

// The window comes back through OnGenMessage5.
bool cTSWinProcSetMajorDialog::LoadWindow()
{
    if (!mWindow) vacation_ui::LoadScriptWindow(kScriptInstance, static_cast<cRZWinProc4 *>(this));
    return static_cast<bool>(mWindow);
}

bool cTSWinProcSetMajorDialog::TeardownWindow()
{
    if (mWindow) mWindow->Teardown();
    return true;
}

bool cTSWinProcSetMajorDialog::Show()
{
    ServiceQueryHolder winMgrHolder{};
    if (LoadWindow() && mWindow && !mBusy) winMgrHolder.QueryWithIdsA();
    auto *const winMgr = static_cast<ifaces::cIGZWinMgr *>(winMgrHolder.mObject);
    if (winMgr == nullptr) {
        mBusy = false;
        return false;
    }
    mBusy = true;
    mState = kOpen;
    vacation_ui::CenterInMainWindow(winMgr, mWindow.Get());
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar != nullptr) toolbar->PushPause();
    FillWindow();
    winMgr->DoModal(mWindow.Get());
    TeardownWindow();
    if (toolbar != nullptr) toolbar->PopPause();
    mBusy = false;
    winMgrHolder.ReleaseObject();
    return true;
}

void cTSWinProcSetMajorDialog::Accept()
{
    CancelChoice();
    mState = kClosed;
}

cRZString &cTSWinProcSetMajorDialog::GetName()
{
    static cRZString sName;
    return sName;
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcSetMajorDialogAdapters;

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
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnTick(Self *self, void *, Window *window) { return self->Self::OnTick(window); }
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::AcceptMajor(Self *self) { return self->Self::AcceptMajor(); }
bool __fastcall Adapters::CancelChoice(Self *self) { return self->Self::CancelChoice(); }
bool __fastcall Adapters::FillWindow(Self *self) { return self->Self::FillWindow(); }
bool __fastcall Adapters::TeardownWindow(Self *self) { return self->Self::TeardownWindow(); }
bool __fastcall Adapters::LoadWindow(Self *self) { return self->Self::LoadWindow(); }
void __fastcall Adapters::ShowMajor(Self *self, void *, uint32_t majorId) { self->Self::ShowMajor(majorId); }
void __fastcall Adapters::SetTarget(Face *face, void *, cTSObject *target)
{
    static_cast<Self *>(face)->Self::SetTarget(target);
}
void __fastcall Adapters::Bind(Face *face, void *, cITSObjectHandle *object, const void *parameters)
{
    static_cast<Self *>(face)->Self::Bind(object, parameters);
}
bool __fastcall Adapters::Show(Face *face) { return static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::Accept(Face *face) { static_cast<Self *>(face)->Self::Accept(); }
void __fastcall Adapters::MarkClosed(Face *face) { static_cast<Self *>(face)->Self::MarkClosed(); }
cRZString *__fastcall Adapters::GetName(Face *face) { return &static_cast<Self *>(face)->Self::GetName(); }
