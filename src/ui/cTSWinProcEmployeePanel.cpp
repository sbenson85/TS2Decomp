// The employees' page of a business's window (src/ui/cTSWinProcEmployeePanel.h).
#include "ui/cTSWinProcEmployeePanel.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinProcMgr.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ui/cIGZWinGen.h"
#include "ifaces/cITSPerson.h"
#include "misc/UtilitiesD.h"
#include "misc/UtilitiesE.h"
#include "ts/NeighborQueries.h"
#include "ts/cTSBusinessInfo.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSPerson.h"
#include "ui/BusinessUIHelpers.h"
#include "ui/NeighborLookup.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/VacationDialogParts.h"
#include "ui/cTSWinProcSimThumbnail.h"
#include "ui/cTSWinProcTutorialProgressDialog.h"
#include "ui/cTSWinSceneGraph.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcEmployeeGrid_Constructor=??0cTSWinProcEmployeeGrid@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcEmployeeGrid_vftable=??_7cTSWinProcEmployeeGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcEmployeeGrid_grid_vftable=??_7cTSWinProcEmployeeGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcEmployeeGrid_msgtarget_vftable=??_7cTSWinProcEmployeeGrid@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcEmployeeGrid_filter_vftable=??_7cTSWinProcEmployeeGrid@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcEmployeePanel_Constructor=??0cTSWinProcEmployeePanel@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcEmployeePanel_Destructor=??1cTSWinProcEmployeePanel@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcEmployeePanel_vftable=??_7cTSWinProcEmployeePanel@@6B@")

namespace {

constexpr uint32_t kThumbnailScript = 0xabba8004;
constexpr uint32_t kBadgeScript = 0xabba4004;

// The texts: the wage levels, after the entries that are something else, and how a man and a woman like the job.
constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kWageLevelTable = 0xdc;
constexpr int32_t kFairWageEntry = 9; // that of level 0; the levels go from below it to above it
constexpr uint16_t kStatusTableMale = 0xde;
constexpr uint16_t kStatusTableFemale = 0xe3;

constexpr uint32_t kJobStatus = 0xc6; // neighbour attribute and person data: an entry of the status tables

} // namespace

// ---- cTSWinProcEmployeeGrid ------------------------------------------------------------------------------------------

cTSWinProcEmployeeGrid::cTSWinProcEmployeeGrid() {}

cTSWinProcEmployeeGrid::~cTSWinProcEmployeeGrid() noexcept {}

bool cTSWinProcEmployeeGrid::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mSelected = nullptr;
    return cTSWinProcNeighborGrid::OnGenMessage6(window, message);
}

bool cTSWinProcEmployeeGrid::CreateCell(ifaces::cIGZWin *parent, GridCell *cell)
{
    // DEVIATION(leak-fix): the original does not hold the thumbnail (0x6f1f97), which stays behind when its script does not load.
    const cRZAutoRefCount<cTSWinProcSimThumbnail> thumbnail(new cTSWinProcEmployeeThumbnail);
    return LoadThumbnail(parent, cell, thumbnail.Get());
}

int32_t cTSWinProcEmployeeGrid::GetSelectedId() const
{
    return mSelected ? static_cast<int16_t>(mSelected->GetId2()) : -1;
}

bool cTSWinProcEmployeeGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cTSWinProcNeighborGrid::PopulateCell(cell, index)) return false;
    const int32_t selected = GetSelectedId();
    for (const GridCell &each : mCells) ThumbnailOf(each)->SetSelected(ThumbnailOf(each)->mNeighborId == selected);
    return true;
}

void cTSWinProcEmployeeGrid::SetNeighbors(const BusinessPersonIdVector &neighborIds)
{
    cTSWinProcNeighborGrid::SetNeighbors(neighborIds);
    if (mSelected && std::find(neighborIds.begin(), neighborIds.end(), static_cast<int16_t>(mSelected->GetId())) ==
                         neighborIds.end())
        mSelected = nullptr;
}

void cTSWinProcEmployeeGrid::SelectFirst()
{
    if (mCells.empty() || !mCells.front().mWinProc) return;
    cTSWinProcSimThumbnail *const first = ThumbnailOf(mCells.front());
    mSelected = NeighborById(first->mNeighborId);
    first->SetSelected(static_cast<bool>(mSelected));
}

void cTSWinProcEmployeeGrid::DeselectCells()
{
    for (const GridCell &cell : mCells) ThumbnailOf(cell)->SetSelected(false);
}

void cTSWinProcEmployeeGrid::OnNeighborClick(const WindowMessage *message)
{
    cTSWinProcNeighborGrid::OnNeighborClick(message);
    const int32_t clicked = message->param2;
    const auto cell = static_cast<int32_t>(message->param3); // the thumbnail's window has its cell's number for its id
    const int32_t before = GetSelectedId();
    if (cell < 0 || cell >= static_cast<int32_t>(mCells.size())) {
        mSelected = nullptr;
        DeselectCells();
    } else if (clicked == before) {
        ThumbnailOf(mCells[static_cast<size_t>(cell)])->SetSelected(true);
    } else {
        mSelected = NeighborById(clicked);
        for (const GridCell &each : mCells) ThumbnailOf(each)->SetSelected(ThumbnailOf(each)->mNeighborId == clicked);
    }
    if (GetSelectedId() != before)
        PostWindowMessage(As<cIGZWin>(mWindow->GetParent()), As<cIGZWinMgr::WinMessage>(message));
}

// ---- cTSWinProcEmployeePanel -----------------------------------------------------------------------------------------

cTSWinProcEmployeePanel::cTSWinProcEmployeePanel() {}

cTSWinProcEmployeePanel::~cTSWinProcEmployeePanel() noexcept {}

bool cTSWinProcEmployeePanel::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cRZWinProc4::OnGenMessage5(window, message)) return false;
    mWindow = window;
    return true;
}

bool cTSWinProcEmployeePanel::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mBusiness = nullptr;
    return cRZWinProc4::OnGenMessage6(window, message);
}

bool cTSWinProcEmployeePanel::Attach(cIGZWinGen *window, cITSBusinessInfo *business, int32_t lotNumber)
{
    if (!window) return false;
    window->SetWinProc(static_cast<cIGZWinProc *>(this));

    cRZAutoRefCount<cIGZWinGen> host;
    if (!mWindow->GetChildInterfaceRecursive(kGridHost, cGZWinProcMgr::kWinIid, host.AsPPVoid())) return false;
    mBusiness = business;
    nhood_preview::GetChildCaption(mWindow.Get(), kNameText, &mNoNameText);
    nhood_preview::GetChildCaption(mWindow.Get(), kWageText, &mWageFormat);
    nhood_preview::GetChildCaption(mWindow.Get(), kStatusText, &mStatusFormat);
    nhood_preview::GetChildCaption(mWindow.Get(), kNoBadgesText, &mNoBadgesFormat);
    mGrid = new cTSWinProcEmployeeGrid;
    mGrid->AttachGrid(host.Get(), lotNumber, kThumbnailScript);
    mSkills.Attach(mWindow.Get(), kSkillsPage, cTSUISkillsCtrl::kGrowsFromLeft | cTSUISkillsCtrl::kHorizontal);
    mSkills.Clear();

    if (!mWindow->GetChildInterfaceRecursive(kBadgesPage, cGZWinProcMgr::kWinIid, host.AsPPVoid())) return false;
    mBadges = new cTSWinProcBadgeGrid;
    mBadges->Attach(As<ifaces::cIGZWinGen>(host.Get()), kBadgeScript);
    Update();
    return true;
}

bool cTSWinProcEmployeePanel::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick && OnTabButton(static_cast<uint32_t>(message->param2))) return true;
    if (static_cast<uint32_t>(message->param1) == cTSWinProcSimThumbnail::kCommandNeighbor) {
        Update();
        return true;
    }
    return cRZWinProc4::OnCommand(window, message);
}

bool cTSWinProcEmployeePanel::OnTabButton(uint32_t id)
{
    switch (id) {
    case kInfoButton: SetTab(kInfoTab); return true;
    case kSkillsButton: SetTab(kSkillsTab); return true;
    case kBadgesButton: SetTab(kBadgesTab); return true;
    default: return false;
    }
}

void cTSWinProcEmployeePanel::SetTab(int32_t tab)
{
    if (mTab == tab) return;
    mTab = tab;
    UpdateTabs();
}

void cTSWinProcEmployeePanel::SetEmployees(const BusinessPersonIdVector &neighborIds)
{
    if (mGrid) {
        mGrid->SetNeighbors(neighborIds);
        if (!GetSelected()) mGrid->SelectFirst();
    }
    Update();
}

cITSNeighbor *cTSWinProcEmployeePanel::GetSelected() const { return mGrid ? mGrid->GetSelected() : nullptr; }

// ---- what is shown of the selected employee --------------------------------------------------------------------------

void cTSWinProcEmployeePanel::Update()
{
    UpdateTexts();
    UpdateSkills();
    UpdateBadges();
    UpdateTabs();
}

cRZString cTSWinProcEmployeePanel::GetNameText() const
{
    cITSNeighbor *const employee = GetSelected();
    if (!employee) return mNoNameText;
    cRZString name;
    employee->BuildDisplayName(&name);
    return name;
}

cRZString cTSWinProcEmployeePanel::GetStatusText() const
{
    cITSNeighbor *const employee = GetSelected();
    if (!employee) return cRZString();
    ifaces::cITSPerson *const person = PersonOfNeighbor(employee);
    const uint16_t status = person ? person->GetPersonData(kJobStatus, 1) : employee->GetAttribute(kJobStatus);
    const bool male = person ? person->IsMale() != 0 : employee->IsGender0() != 0;
    if (status == 0) return cRZString();
    return vacation_ui::TableText(male ? kStatusTableMale : kStatusTableFemale, status, kTextGroup).mString;
}

void cTSWinProcEmployeePanel::UpdateTexts()
{
    const cRZString name = GetNameText();
    ui_text::SetChildCaption(mWindow.Get(), kNameText, &name);

    cITSNeighbor *const employee = GetSelected();
    int32_t wage = 0;
    int32_t wageLevel = 0;
    if (employee) {
        wage = static_cast<int16_t>(business_ui::WageOfNeighbor(employee));
        const BusinessPair *const terms =
            mBusiness ? mBusiness->FindPair(static_cast<int16_t>(employee->GetId())) : nullptr;
        if (terms) wageLevel = terms->mWageLevel;
    }
    const cRZString *const money = UIMakeMoneyString(wage);
    const vacation_ui::TableText level(kWageLevelTable, static_cast<uint16_t>(kFairWageEntry + wageLevel), kTextGroup);
    cRZString wageText;
    wageText.Sprintf(mWageFormat.ToChar(), money->ToChar(), level.ToChar());
    ui_text::SetChildCaption(mWindow.Get(), kWageText, &wageText);

    cRZString job;
    if (employee) business_ui::GetJobTitle(employee, &job);
    ui_text::SetChildCaption(mWindow.Get(), kJobText, &job);

    cRZString status;
    status.Sprintf(mStatusFormat.ToChar(), GetStatusText().ToChar());
    ui_text::SetChildCaption(mWindow.Get(), kStatusText, &status);
}

void cTSWinProcEmployeePanel::UpdateSkills()
{
    cITSNeighbor *const employee = GetSelected();
    if (ifaces::cITSPerson *const person = PersonOfNeighbor(employee)) {
        mSkills.ShowPerson(person);
    } else {
        mSkills.ShowNeighbor(employee);
    }
}

void cTSWinProcEmployeePanel::UpdateBadges()
{
    if (!mBadges) return;
    BadgeList badges;
    if (cITSNeighbor *const employee = GetSelected()) CollectBadgesOf(employee, &badges, true);
    mBadges->SetBadges(&badges);
    if (badges.empty()) {
        cRZString text;
        text.Sprintf(mNoBadgesFormat.ToChar(), GetNameText().ToChar());
        ui_text::SetChildCaption(mWindow.Get(), kNoBadgesText, &text);
    }
    SetChildFlagNotify(mWindow.Get(), kNoBadgesText, badges.empty(), 0);
}

void cTSWinProcEmployeePanel::UpdateTabs()
{
    const bool any = mGrid && !mGrid->IsEmpty();
    SetChildFlagNotify(mWindow.Get(), kNoEmployeesText, !any, 0);
    SetChildFlagNotify(mWindow.Get(), kInfoButton, any, 0);
    SetChildFlagNotify(mWindow.Get(), kSkillsButton, any, 0);
    SetChildFlagNotify(mWindow.Get(), kBadgesButton, any, 0);
    if (any) {
        FindChildAndSetEnabled(mWindow.Get(), kInfoButton, mTab == kInfoTab);
        FindChildAndSetEnabled(mWindow.Get(), kSkillsButton, mTab == kSkillsTab);
        FindChildAndSetEnabled(mWindow.Get(), kBadgesButton, mTab == kBadgesTab);
    }
    SetChildFlagNotify(mWindow.Get(), kInfoPage, any && mTab == kInfoTab, 0);
    SetChildFlagNotify(mWindow.Get(), kSkillsPage, any && mTab == kSkillsTab, 0);
    SetChildFlagNotify(mWindow.Get(), kBadgesPage, any && mTab == kBadgesTab, 0);
}
