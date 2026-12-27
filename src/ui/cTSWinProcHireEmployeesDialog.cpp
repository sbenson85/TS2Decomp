// The dialog that hires employees for a business (src/ui/cTSWinProcHireEmployeesDialog.h).
#include "ui/cTSWinProcHireEmployeesDialog.h"

#include "game/vtable.h"
#include "gz/GZCOM.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinGen.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ui/BusinessUIHelpers.h"
#include "ui/NeighborLookup.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/VacationDialogParts.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSUIWinListBox.h"
#include "ui/cTSWinProcSimlessLotValueUI.h"
#include "ui/cTSWinProcTutorialProgressDialog.h"
#include "ui/cTSWinSceneGraph.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcHireEmployeesDialog_Constructor=??0cTSWinProcHireEmployeesDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcHireEmployeesDialog_Destructor=??1cTSWinProcHireEmployeesDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcHireEmployeesDialog_vftable=??_7cTSWinProcHireEmployeesDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcHireEmployeesDialog_objectdialog_vftable=??_7cTSWinProcHireEmployeesDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcHireEmployeesDialog_face_vftable=??_7cTSWinProcHireEmployeesDialog@@6BcITSWinProcHireEmployeesDialog@@@")

namespace {

using cTSUIWinListBoxAdapters::ParseColorProperty;

constexpr int32_t kCommandButtonClick = 0x287259f6;
constexpr int32_t kCommandListSelection = 0x1949781a;
constexpr int32_t kNoRow = -1;

constexpr uint32_t kBadgeScript = 0xabba4004;

constexpr uint32_t kDefaultBackground = 0xff6da5b6;
constexpr uint32_t kDefaultRowHeight = 20;
constexpr uint32_t kScrollbarWhenNeeded = 3;
constexpr uint32_t kIconColumn = 0;
constexpr uint32_t kNameColumn = 1;

constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kHireTextTable = 0xd8;
constexpr uint16_t kSeveralHaveJobs = 0x2c;
constexpr uint16_t kOneHasJob = 0x2d; // with a place for the name
constexpr uint16_t kJobTextTable = 0x88;
constexpr uint16_t kNoJob = 8;

constexpr uint32_t kAnswerArgument = 0; // of the target: how many can be hired, and then whether the array is the answer
constexpr uint32_t kAccepted = 0xffffffff;

// The dialog primitive's operand: which local holds the lot's number.
constexpr size_t kLotLocalByte = 0xf;
constexpr int kLocalMissing = 0x7c; // what the original throws

uint32_t ColorProperty(cTSUIPropertyTable &properties, const char *key)
{
    uint32_t color = kDefaultBackground;
    ParseColorProperty(&properties, nullptr, key, &color);
    return color;
}

bool HasJob(const cRZAutoRefCount<cITSNeighbor> &neighbor) { return business_ui::HasJob(neighbor.Get()); }

} // namespace

cITSWinProcHireEmployeesDialog *__cdecl cTSWinProcHireEmployeesDialog::Create() { return new cTSWinProcHireEmployeesDialog; }

cTSWinProcHireEmployeesDialog::cTSWinProcHireEmployeesDialog() {}

cTSWinProcHireEmployeesDialog::~cTSWinProcHireEmployeesDialog() noexcept {}

bool cTSWinProcHireEmployeesDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcHireEmployeesDialog::kIid) {
        *ppv = static_cast<cITSWinProcHireEmployeesDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- the script's side -----------------------------------------------------------------------------------------------

void cTSWinProcHireEmployeesDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = As<ifaces::cTSObject>(target);
}

cTSObject *cTSWinProcHireEmployeesDialog::GetTarget() { return As<cTSObject>(mTarget); }

void cTSWinProcHireEmployeesDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    if (!mTarget) return;
    mState = kIdle;
    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectTable *const objects = globals ? globals->GetObjectTable() : nullptr;
    if (!object || !objects) return;
    mStackObject = As<ifaces::cTSObject>(objects->FindObject(object->GetObjectId()));

    auto *const frame = As<ifaces::cTSTreeStackElem>(object);
    const int32_t lotLocal = static_cast<const uint8_t *>(parameters)[kLotLocalByte];
    if (frame->GetLocalCount() < lotLocal + 1) throw kLocalMissing;
    GZCOM()->GetClassObject(cITSBusinessObject::kClassId, cITSBusinessObject::kIid, mBusiness.AsPPVoid());
    if (mBusiness) mBusiness->Load(static_cast<int16_t>(frame->GetLocal(lotLocal)));
    mJobCount = static_cast<int16_t>(mTarget->GetArgument(kAnswerArgument));
}

cRZString &cTSWinProcHireEmployeesDialog::GetName()
{
    static cRZString name;
    return name;
}

int32_t cTSWinProcHireEmployeesDialog::GetLotNumber() const { return mBusiness ? mBusiness->GetLotNumber() : 0; }

bool cTSWinProcHireEmployeesDialog::LoadWindow()
{
    if (mWindow) return false;
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (!LoadUIScript(kScriptInstance, nullptr, nullptr, controls.AsOut(), true)) return false;
    if (!controls) return false;
    controls->SetOwnsWindows(false);
    auto *const window = As<ifaces::cIGZWin>(controls->GetWindowAt(0));
    if (!window) return false;
    if (auto *const parent = As<ifaces::cIGZWin>(window->GetParent())) parent->RemoveChild(window);
    cRZAutoRefCount<cIGZWinGen> host;
    return window->QueryInterface(cIGZWinGen::kIID, host.AsPPVoid()) && host->SetWinProc(this);
}

bool cTSWinProcHireEmployeesDialog::Show()
{
    LoadWindow();
    ServiceQueryHolder windows{};
    if (mWindow && !mShowing) windows.QueryWithIdsA();
    auto *const manager = static_cast<ifaces::cIGZWinMgr *>(windows.mObject);
    if (!manager) {
        mShowing = false;
        return false;
    }
    mShowing = true;
    mState = kOpen;
    vacation_ui::CenterInMainWindow(manager, mWindow.Get());
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar) toolbar->PushPause();
    manager->DoModal(mWindow.Get());
    mWindow->Teardown();
    if (toolbar) toolbar->PopPause();
    mShowing = false;
    windows.ReleaseObject();
    return true;
}

void cTSWinProcHireEmployeesDialog::Accept()
{
    Cancel();
    mState = kClosed;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcHireEmployeesDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindow = window;
    if (!mWindow || !cRZWinProc4::OnGenMessage5(window, message) || !CreateBadgeGrid()) return false;
    nhood_preview::GetChildCaption(mWindow.Get(), kWageText, &mWageFormat);
    nhood_preview::GetChildCaption(mWindow.Get(), kJobText, &mJobFormat);
    nhood_preview::GetChildCaption(mWindow.Get(), kNoBadgesText, &mNoBadgesFormat);
    nhood_preview::GetChildCaption(mWindow.Get(), kJobsLeftText, &mJobsLeftFormat);
    if (!AttachSkillBars() || !SetUpList()) return false;
    ListCandidates();
    UpdateButtons();
    UpdateJobsLeft();
    return true;
}

bool cTSWinProcHireEmployeesDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindow = nullptr;
    mStackObject = nullptr;
    mList = nullptr;
    mSkills.Detach();
    mSelected = nullptr;
    mCandidateIds.clear();
    mHired.clear();
    if (mBusiness) mBusiness->Unload();
    return cRZWinProc4::OnGenMessage6(window, message);
}

bool cTSWinProcHireEmployeesDialog::CreateBadgeGrid()
{
    if (!mWindow) return false;
    cRZAutoRefCount<cIGZWinGen> host;
    if (!mWindow->GetChildInterfaceRecursive(kBadgesHost, cIGZWinGen::kIID, host.AsPPVoid())) return false;
    mBadges = new cTSWinProcBadgeGrid;
    mBadges->Attach(As<ifaces::cIGZWinGen>(host.Get()), kBadgeScript);
    return true;
}

bool cTSWinProcHireEmployeesDialog::AttachSkillBars()
{
    if (!mWindow) return false;
    mSkills.Attach(mWindow.Get(), kSkillBars, cTSUISkillsCtrl::kHorizontal);
    return true;
}

void cTSWinProcHireEmployeesDialog::LoadColors(cTSUIPropertyTable &properties)
{
    ParseColorProperty(&properties, nullptr, "kListBoxTextColorNormal", &mTextColors[0]);
    ParseColorProperty(&properties, nullptr, "kListBoxTextColorSelected", &mTextColors[1]);
    ParseColorProperty(&properties, nullptr, "kListBoxTextColorHighlited", &mTextColors[2]);
    ParseColorProperty(&properties, nullptr, "kListBoxTextColorDisabled", &mTextColors[3]);
    ParseColorProperty(&properties, nullptr, "kListBoxTextColorMarked", &mHiredTextColor);
}

bool cTSWinProcHireEmployeesDialog::SetUpList()
{
    if (!mWindow) return false;
    if (!mWindow->GetChildInterfaceRecursive(kSimList, cITSWinListBox::kIid, mList.AsPPVoid())) return false;
    cTSUIPropertyTable properties;
    if (!properties.LoadFromChild(As<cIGZWin>(mWindow.Get()), kPropertyHost)) return false;

    vacation_ui::LoadPropertyImage(properties, "kListBoxIconHired", mHiredIcon);
    cRZAutoRefCount<cIGZUnknown> font;
    vacation_ui::LoadListFont(properties, font);
    mList->SetFont(As<cIGZFont>(font.Get()));
    const uint32_t rowHeight = properties.GetNumber("kListBoxRowHeight", false);
    mList->SetRowHeight(rowHeight != 0 ? rowHeight : kDefaultRowHeight);
    mList->SetVisibleRowCount(static_cast<uint32_t>(mList->AsIGZWin()->GetHeight()) / mList->GetRowHeight());
    mList->SetTransparentBackground(true);
    cRZAutoRefCount<cIGZLegacyImage> container;
    vacation_ui::LoadPropertyImage(properties, "kListBoxScrollbarContainer", container);
    cRZAutoRefCount<cIGZLegacyImage> thumb;
    vacation_ui::LoadPropertyImage(properties, "kListBoxScrollbarThumb", thumb);
    mList->SetScrollbar(true, false, nullptr, container.Get(), thumb.Get(), kScrollbarWhenNeeded);
    mList->SetSelectedBgColor(ColorProperty(properties, "kListBoxSelectedRowColor"), true);
    mList->SetNormalBgColor(ColorProperty(properties, "kListBoxBgColorNormal"), true);
    mList->SetHoverBgColor(ColorProperty(properties, "kListBoxBgColorHighlited"), true);
    mList->SetDisabledBgColor(ColorProperty(properties, "kListBoxBgColorDisabled"), true);
    LoadColors(properties);

    uint32_t iconWidth = 1;
    if (mHiredIcon) iconWidth = properties.GetNumber("kListBoxIconGutter", false) + mHiredIcon->GetWidth();
    mList->AddColumn(iconWidth);
    mList->AddColumn(static_cast<uint32_t>(mList->AsIGZWin()->GetWidth()) - iconWidth);
    mList->AddSortCriterion(kNameColumn, true, cTSWinSimListBox::CompareNeighborsByName);
    return true;
}

void cTSWinProcHireEmployeesDialog::LoadCandidates()
{
    mCandidateIds.clear();
    if (!mStackObject) return;
    if (const TSObjectWordArray *const offered = As<cTSObject>(mStackObject)->GetCinematicTarget(0))
        mCandidateIds.assign(offered->begin(), offered->end());
}

void cTSWinProcHireEmployeesDialog::ListCandidates()
{
    if (!mList) return;
    LoadCandidates();
    mList->ClearRows(true);
    for (const int32_t id : mCandidateIds) {
        cITSNeighbor *const neighbor = NeighborById(id);
        if (!neighbor) continue;
        mList->AddImageRow(nullptr, 0, static_cast<uint32_t>(id), false);
        cRZString name;
        neighbor->BuildDisplayName(&name);
        mList->AddTextCellWithColors(mList->GetRowCount() - 1, &name, mTextColors, nullptr, 0);
    }
    if (mList->GetRowCount() == 0) return;
    mList->Sort();
    mList->SelectRow(static_cast<int32_t>(mList->GetTopRow()), true, true, false);
}

void cTSWinProcHireEmployeesDialog::MarkSelectedRow()
{
    const int32_t row = mList->GetFirstSelectedRow();
    if (row == kNoRow) return;
    if (IsSelectedHired()) {
        const uint32_t colors[4] = {mHiredTextColor, mTextColors[1], mTextColors[2], mTextColors[3]};
        mList->SetRowTextColors(static_cast<uint32_t>(row), colors);
        mList->SetCellImage(static_cast<uint32_t>(row), kIconColumn, mHiredIcon.Get());
    } else {
        mList->SetRowTextColors(static_cast<uint32_t>(row), mTextColors);
        mList->SetCellImage(static_cast<uint32_t>(row), kIconColumn, nullptr);
    }
}

bool cTSWinProcHireEmployeesDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kCommandListSelection) {
        uint32_t neighborId = 0;
        if (static_cast<uint32_t>(message->param2) == kSimList) {
            const int32_t row = mList->GetFirstSelectedRow();
            if (row != kNoRow) mList->GetRowKey(static_cast<uint32_t>(row), &neighborId);
        }
        Select(static_cast<int32_t>(neighborId));
        return true;
    }
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    return cRZWinProc4::OnCommand(window, message);
}

bool cTSWinProcHireEmployeesDialog::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    switch (static_cast<uint32_t>(message->param2)) {
    case kHireButton: return Hire();
    case kDismissButton: return Dismiss();
    case kAcceptButton: return AcceptHired();
    case kCancelButton: return Cancel();
    default: return false;
    }
}

// ---- hiring ----------------------------------------------------------------------------------------------------------

void cTSWinProcHireEmployeesDialog::OnHiredChanged()
{
    UpdateJob();
    UpdateButtons();
    UpdateJobsLeft();
    MarkSelectedRow();
}

bool cTSWinProcHireEmployeesDialog::Hire()
{
    if (mSelected) mHired.insert(mSelected);
    OnHiredChanged();
    return true;
}

bool cTSWinProcHireEmployeesDialog::Dismiss()
{
    if (mSelected) mHired.erase(mSelected);
    OnHiredChanged();
    return true;
}

int32_t cTSWinProcHireEmployeesDialog::CountHiredWithJob() const
{
    return static_cast<int32_t>(std::count_if(mHired.begin(), mHired.end(), HasJob));
}

bool cTSWinProcHireEmployeesDialog::AcceptHired()
{
    const int32_t withJob = CountHiredWithJob();
    if (withJob != 0) {
        cRZString question;
        if (withJob == 1) {
            cRZString name;
            (*std::find_if(mHired.begin(), mHired.end(), HasJob))->BuildDisplayName(&name);
            question.Sprintf(vacation_ui::TableText(kHireTextTable, kOneHasJob, kTextGroup).ToChar(), name.ToChar());
        } else {
            question = *vacation_ui::TableText(kHireTextTable, kSeveralHaveJobs, kTextGroup).AsInterface();
        }
        if (business_ui::AskYesOrNo(&question) != cGZWinMsgBox::kButtonYes) return false;
    }

    TSObjectWordArray *const answer = mStackObject ? As<cTSObject>(mStackObject)->GetCinematicTarget(0) : nullptr;
    if (GetLotNumber() != 0 && answer) {
        answer->clear();
        for (const auto &neighbor : mHired) answer->push_back(static_cast<int16_t>(neighbor->GetId()));
        As<cTSObject>(mTarget)->SetArgument(kAnswerArgument, kAccepted);
    }
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

bool cTSWinProcHireEmployeesDialog::Cancel()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    mState = kCommandB;
    return true;
}

// ---- the selected Sim ------------------------------------------------------------------------------------------------

void cTSWinProcHireEmployeesDialog::Select(int32_t neighborId)
{
    if (mSelected && static_cast<int16_t>(mSelected->GetId()) == neighborId) return;
    mSelected = NeighborById(neighborId);
    if (!mWindow) return;
    UpdateName();
    UpdateWage();
    UpdateJob();
    UpdatePortrait();
    UpdateBadges();
    UpdateSkills();
    UpdateButtons();
}

bool cTSWinProcHireEmployeesDialog::IsSelectedHired() const { return mSelected && mHired.count(mSelected) != 0; }

bool cTSWinProcHireEmployeesDialog::GetSelectedName(cIGZString *name) const
{
    return mSelected && mSelected->BuildDisplayName(name);
}

int32_t cTSWinProcHireEmployeesDialog::GetSelectedWage() const
{
    return mSelected ? business_ui::FairWageOfNeighbor(mSelected.Get()) : 0;
}

void cTSWinProcHireEmployeesDialog::UpdateName()
{
    cRZString name;
    GetSelectedName(&name);
    ui_text::SetChildCaption(mWindow.Get(), kNameText, &name);
}

void cTSWinProcHireEmployeesDialog::UpdateWage()
{
    cRZString text;
    text.Sprintf(mWageFormat.ToChar(), UIMakeMoneyString(GetSelectedWage())->ToChar());
    ui_text::SetChildCaption(mWindow.Get(), kWageText, &text);
}

void cTSWinProcHireEmployeesDialog::UpdateJob()
{
    cRZString title;
    if (mSelected && !business_ui::GetJobTitle(mSelected.Get(), &title))
        title = *vacation_ui::TableText(kJobTextTable, kNoJob, kTextGroup).AsInterface();
    cRZString text;
    if (!title.IsEmpty()) text.Sprintf(mJobFormat.ToChar(), title.ToChar());
    ui_text::SetChildCaption(mWindow.Get(), kJobText, &text);
}

void cTSWinProcHireEmployeesDialog::UpdatePortrait()
{
    if (!mSelected) return;
    cRZAutoRefCount<ifaces::cIGZWin> frame;
    if (mWindow->GetChildInterface(kPortraitFrame, cIGZWin::kIid, frame.AsPPVoid())) frame->Hide();
    vacation_ui::ShowPortrait(mWindow.Get(), mSelected->GetPersonDataId());
}

void cTSWinProcHireEmployeesDialog::UpdateBadges()
{
    bool none = true;
    if (mBadges && mSelected) {
        BadgeList badges;
        CollectBadgesOf(mSelected.Get(), &badges, true);
        mBadges->SetBadges(&badges);
        none = badges.empty();
    }
    if (none) {
        cRZString name;
        GetSelectedName(&name);
        cRZString text;
        text.Sprintf(mNoBadgesFormat.ToChar(), name.ToChar());
        ui_text::SetChildCaption(mWindow.Get(), kNoBadgesText, &text);
    }
    SetChildFlagNotify(mWindow.Get(), kNoBadgesText, none, 0);
}

void cTSWinProcHireEmployeesDialog::UpdateSkills()
{
    if (mSelected) {
        mSkills.ShowNeighbor(mSelected.Get());
    } else {
        mSkills.Clear();
    }
}

void cTSWinProcHireEmployeesDialog::UpdateButtons()
{
    const bool hired = IsSelectedHired();
    const bool jobLeft = mJobCount < 0 || static_cast<int32_t>(mHired.size()) < mJobCount;
    SetWindowEnabled(mWindow.Get(), kHireButton, jobLeft);
    SetChildFlagNotify(mWindow.Get(), kHireButton, !hired, 0);
    SetChildFlagNotify(mWindow.Get(), kDismissButton, hired, 0);
    SetWindowEnabled(mWindow.Get(), kAcceptButton, !mHired.empty());
}

void cTSWinProcHireEmployeesDialog::UpdateJobsLeft()
{
    cRZString text;
    text.Sprintf(mJobsLeftFormat.ToChar(),
                 FormatIntegerLocalized(mJobCount - static_cast<int32_t>(mHired.size()))->ToChar());
    ui_text::SetChildCaption(mWindow.Get(), kJobsLeftText, &text);
}
