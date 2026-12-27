// The window about a Sim's business (src/ui/cTSWinProcManageBusiness.h).
#include "ui/cTSWinProcManageBusiness.h"

#include "game/vtable.h"
#include "gz/GZCOM.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinProcMgr.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZWin.h"
#include "ui/cIGZWinGen.h"
#include "misc/UtilitiesD.h"
#include "rz/MiscHelpersA.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "rz/cRZMessage2Standard.h"
#include "simantics/BconTable.h"
#include "simantics/cEdithObjectModule.h"
#include "simantics/cTSBehaviorConstants.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBusinessInfo.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSObject.h"
#include "ui/BusinessUIHelpers.h"
#include "ui/ChildWindows.h"
#include "ui/GZWinHelpers.h"
#include "ui/LivePanelHelpers.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/VacationDialogParts.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcSimlessLotValueUI.h"
#include "ui/cTSWinProcTutorialProgressDialog.h"
#include "ui/cTSWinProcVacationBenefitsDialog.h" // FindControllerObject
#include "ui/cTSWinSceneGraph.h"

#include <algorithm>
#include <cstdlib>

#pragma comment(linker, "/alternatename:_cTSWinProcManageBusiness_Constructor=??0cTSWinProcManageBusiness@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcManageBusiness_Destructor=??1cTSWinProcManageBusiness@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcManageBusiness_vftable=??_7cTSWinProcManageBusiness@@6BcITSWinProcManageBusiness@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcManageBusiness_target_vftable=??_7cTSWinProcManageBusiness@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcManageBusiness_winproc_vftable=??_7cTSWinProcManageBusiness@@6BcRZWinProc4@@@")

namespace {

enum Message : uint32_t {
    kMsgLotModified = 0x88,
    // the game went to live mode or Create-a-Sim (cTSUIModeLive 0x619a89, cTSUIModeCAS 0x6195a1); closes the prices'
    // page
    kMsgModeEntered = 0x8b,
    kMsgLotBusinessOpened = 0xf0597bec,      // data 1 the lot
    kMsgLotBusinessClosed = 0xf0597bf3,      // data 1 the lot
    kMsgBusinessChanged = 0xb089e740,        // data 1 the lot
    // Data 1 the neighbour. Nothing in the program sends it (DoMessage, 0x6f2347, reads it).
    kMsgOwnerEarnedMoney = 0x50c9188a,
    kMsgPageKey = 0x3099b5f2,                // data 1 the page's number
    kMsgPagesKey = 0x3099b7db,
    kMsgPanelModeChanged = 0x4c3220e7,       // data 1 the mode
};

constexpr int32_t kCommandButtonClick = 0x287259f6;
constexpr uint32_t kWindowVisible = 1;        // window flags
constexpr int32_t kStopwatchMilliseconds = 4; // a cRZStopwatch mode

constexpr uint32_t kThumbnailScript = 0xabba8005;
constexpr uint32_t kGradientBarIid = 0x8cb60e2d; // cTSWinProcGradientFillBar, with the slots of cITSWinProcFillBar

constexpr char kUseGlobalProfitRangeKey[] = "kUseGlobalProfitRange";
constexpr char kProfitRangeStepKey[] = "kProfitRangeStep";

constexpr uint32_t kBusinessConstants = 0x157;
constexpr int32_t kHighestRankConstant = 0x12;
constexpr char kRankValuesTree[] = "CT - Shop Rank Values";

constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kRankNameTable = 0xd9;
constexpr int32_t kFirstRankName = 6; // the entry of rank 0
constexpr uint16_t kFinancesTable = 0xdb;
constexpr uint16_t kDayTooltip = 0x21;

constexpr uint32_t kAllDays = 0xffffffff;

// nTSBusiness::cIExpenseReport's metrics.
constexpr uint32_t kIncome = 0;
constexpr uint32_t kExpenses = 1;
constexpr uint32_t kProfit = 2;

// Bits of BusinessSummary::mFlags.
constexpr uint32_t kSummaryFlag2 = 2;
constexpr uint32_t kSummaryFlag4 = 4;

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

cIEdithObjectModule *ObjectModule() { return As<cIEdithObjectModule>(TSGlobals()->GetObjectTable()); }

// The modes with the live mode's control panel on the screen.
bool IsLotMode(int32_t mode)
{
    return mode == cITSMainToolbar::kLiveMode || mode == cITSMainToolbar::kBuyMode ||
           mode == cITSMainToolbar::kBuildMode || mode == cITSMainToolbar::kRewardMode;
}

ifaces::cIGZWin *FindChild(ifaces::cIGZWin *window, uint32_t id)
{
    return static_cast<ifaces::cIGZWin *>(window->GetChildWindowFromID(id));
}

ifaces::cIGZWin *FindInTree(ifaces::cIGZWin *window, uint32_t id)
{
    return static_cast<ifaces::cIGZWin *>(window->GetChildWindowFromIDRecursive(id));
}

cRZAutoRefCount<cIGZWinGen> PageWindow(ifaces::cIGZWin *window, uint32_t page)
{
    cRZAutoRefCount<cIGZWinGen> found;
    window->GetChildInterfaceRecursive(page, cGZWinProcMgr::kWinIid, found.AsPPVoid());
    return found;
}

cRZAutoRefCount<cIGZWinBtn> FindButton(ifaces::cIGZWin *window, uint32_t id)
{
    cRZAutoRefCount<cIGZWinBtn> button;
    window->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.AsPPVoid());
    return button;
}

void SetFormattedCaption(ifaces::cIGZWin *window, uint32_t id, const cRZString &format, const char *value)
{
    cRZString text;
    text.Sprintf(format.ToChar(), value);
    ui_text::SetChildCaption(window, id, &text);
}

} // namespace

cTSWinProcManageBusiness *__cdecl cTSWinProcManageBusiness::Create() { return new cTSWinProcManageBusiness; }

cTSWinProcManageBusiness::cTSWinProcManageBusiness()
{
    mSinceShown.Construct(kStopwatchMilliseconds);
    for (const uint32_t id : {kMsgLotBusinessOpened, kMsgLotBusinessClosed, kMsgBusinessChanged, kMsgOwnerEarnedMoney,
                              kMsgLotModified, kMsgModeEntered, kMsgPageKey, kMsgPagesKey, kMsgPanelModeChanged})
        mMessageIds.insert(id);
}

cTSWinProcManageBusiness::~cTSWinProcManageBusiness() noexcept {}

bool cTSWinProcManageBusiness::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcManageBusiness::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcManageBusiness *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcManageBusiness::Attach(cIGZUnknown *window, int32_t lotNumber, bool docked)
{
    mLotNumber = lotNumber;
    mDocked = docked;
    if (!window) return false;
    cRZAutoRefCount<cIGZWinGen> generic;
    if (!window->QueryInterface(cGZWinProcMgr::kWinIid, generic.AsPPVoid())) return false;
    if (!generic->SetWinProc(static_cast<cIGZWinProc *>(this))) return false;
    Load();
    return true;
}

bool cTSWinProcManageBusiness::IsVisible() { return mWindow && mWindow->IsVisible(); }

void cTSWinProcManageBusiness::Show(bool show)
{
    if (!mWindow) return;
    mWindow->Hide();
    mSinceShown.Stop();
    if (!mBusiness) return;
    if (!show) {
        HidePage(mPage);
        return;
    }
    if (mDocked) mWindow->MoveTo(As<ifaces::cIGZWin>(mWindow->GetMainWindow())->GetWidth() - mWindow->GetWidth(), 0);
    mWindow->SetVisible(true);
    mSinceShown.Restart();
    UpdateSummary();
    if (IsChildVisible(As<cIGZWin>(mWindow.Get()), kPagesHost)) ShowPage(mPage);
}

bool cTSWinProcManageBusiness::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    mMessageIds.AddNotifications(this, nullptr);
    mWindow = window;
    SetStopwatchMode(&mSinceShown, kStopwatchMilliseconds);
    mWindow->SetFlag(cGZWin::kFlagTimerWindow, true);
    mWindow->GetChildInterfaceRecursive(kMoneyAnimation, cITSWinAnimatedBMP::kIid, mMoneyAnimation.AsPPVoid());
    mRewards = nullptr;
    return cRZWinProc4::OnGenMessage5(window, message);
}

bool cTSWinProcManageBusiness::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mMessageIds.RemoveNotifications(this, nullptr);
    if (mRewards) {
        ServiceCallWithHeld(mRewards->GetWindow(), 0);
        mRewards = nullptr;
    }
    mWindow = nullptr;
    mBusiness = nullptr;
    for (auto &bar : mProfitBars) bar = nullptr;
    mCustomers = nullptr;
    mEmployees = nullptr;
    mPrices = nullptr;
    return cRZWinProc4::OnGenMessage6(window, message);
}

void cTSWinProcManageBusiness::Load()
{
    if (!mWindow) return;
    cTSUIPropertyTable properties;
    if (properties.LoadFromChild(As<cIGZWin>(mWindow.Get()), kProperties)) {
        if (properties.Has(kUseGlobalProfitRangeKey)) mUseGlobalProfitRange = properties.GetBool(kUseGlobalProfitRangeKey);
        if (properties.Has(kProfitRangeStepKey))
            mProfitRangeStep = std::max(1u, properties.GetNumber(kProfitRangeStepKey, false));
    }

    if (LoadBusiness()) {
        cRZAutoRefCount<cITSBehaviorConstants> constants;
        if (GetBconTable(kBusinessConstants, cITSBehaviorConstants::kIid, constants.AsPPVoid()))
            mHighestRank = constants->GetConstant(kHighestRankConstant);
        // The captions are the formats until the first texts take their place.
        if (mSummaryRankFormat.IsEmpty()) {
            ifaces::cIGZWin *const summary = FindChild(mWindow.Get(), kSummary);
            nhood_preview::GetChildCaption(summary, kSummaryRank, &mSummaryRankFormat);
            nhood_preview::GetChildCaption(summary, kSummaryValue, &mSummaryValueFormat);
            nhood_preview::GetChildCaption(summary, kSummaryProfit, &mSummaryProfitFormat);
        }
        LoadRankFormats();
        CreateProfitBars();
        CreateEmployeePanel();
        CreateCustomerGrid();
        CreatePricesPanel();
        if (!mDocked) ShowPage(kRankPage);
    }
    Show(static_cast<bool>(mBusiness));
}

bool cTSWinProcManageBusiness::LoadBusiness()
{
    mBusiness = nullptr;
    auto *const state = As<cITSGameStateController>(GetGameStateController());
    LotTransitionInfo transition = {};
    state->GetLotTransitionInfo(&transition);
    // On a community lot the docked window stays away, but for the testing cheats.
    if (mDocked && state->CurrentLot()->GetLotType() != 0 && !transition.mUnidentified01 &&
        !(TSGlobals()->TestingCheatsEnabled() && ObjectModule()->UnidentifiedSlot37()))
        return false;

    GZCOM()->GetClassObject(cITSBusinessObject::kClassId, cITSBusinessObject::kIid, mBusiness.AsPPVoid());
    if (!mBusiness->Load(mLotNumber)) mBusiness = nullptr;
    return static_cast<bool>(mBusiness);
}

cITSBusinessInfo *cTSWinProcManageBusiness::GetBusinessInfo() { return mBusiness ? mBusiness->GetBusinessInfo() : nullptr; }

bool cTSWinProcManageBusiness::OnTick(ifaces::cIGZWin *window)
{
    if (mWindow->IsVisible() && IsChildVisible(As<cIGZWin>(mWindow.Get()), kPagesHost)) UpdatePricesPageButton();
    return cRZWinProc4::OnTick(window);
}

// ---- messages and buttons --------------------------------------------------------------------------------------------

bool cTSWinProcManageBusiness::IsAboutThisLot(cIGZMessage2Standard *message)
{
    return message->HasData1() && static_cast<int32_t>(message->GetData1()) == mLotNumber;
}

bool cTSWinProcManageBusiness::IsPageOpen()
{
    auto *const window = As<cIGZWin>(mWindow.Get());
    return mPage != kNoPage && IsChildVisible(window, kPagesHost) && IsChildVisible(window, mPage);
}

bool cTSWinProcManageBusiness::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;

    const uint32_t type = standard->GetType();
    switch (type) {
    case kMsgPanelModeChanged: {
        const bool show = IsLotMode(static_cast<int32_t>(standard->GetData1()));
        if (mWindow->IsVisible() != show) Show(show);
        return true;
    }
    case kMsgLotModified:
    case kMsgBusinessChanged:
        if (type == kMsgBusinessChanged && !IsAboutThisLot(standard.Get())) return false;
        if (!mWindow->IsVisible()) return false;
        UpdateSummary();
        if (IsPageOpen()) ShowPage(mPage);
        return true;
    case kMsgLotBusinessOpened:
        if (!IsAboutThisLot(standard.Get())) return false;
        Load();
        mWindow->Invalidate();
        return true;
    case kMsgLotBusinessClosed:
        if (!IsAboutThisLot(standard.Get())) return false;
        mBusiness = nullptr;
        mWindow->Hide();
        return true;
    case kMsgOwnerEarnedMoney:
        if (standard->HasData1() && standard->HasData2() && standard->HasData3() && mBusiness &&
            mBusiness->GetOwnerId() == static_cast<int32_t>(standard->GetData1()))
            PlayMoneyAnimation();
        return false;
    case kMsgModeEntered:
        if (mPage == kPricesPage) ClosePage(kPricesPage);
        return false;
    case kMsgPageKey:
        return standard->HasData1() && OnPageKey(standard->GetData1());
    case kMsgPagesKey:
        TogglePagesHost();
        return true;
    default:
        return false;
    }
}

bool cTSWinProcManageBusiness::OnPageKey(uint32_t number)
{
    ifaces::cIGZWin *const pages = FindChild(mWindow.Get(), kPagesHost);
    if (!pages || !pages->IsVisible()) return false;
    const cRZAutoRefCount<cIGZWinBtn> button = FindButton(mWindow.Get(), kPageButtons | number);
    if (!button || !button->GetWindow()->IsEnabled()) return false;
    button->SetStyle(cIGZWinBtn::kStyleOn, !button->IsOn());
    if (button->IsOn()) {
        ShowPage(kPages | number);
    } else {
        ClosePage(kPages | number);
    }
    return true;
}

void cTSWinProcManageBusiness::PlayMoneyAnimation()
{
    if (mMoneyAnimation && !mMoneyAnimation->IsRunning()) mMoneyAnimation->Start();
}

bool cTSWinProcManageBusiness::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    return cRZWinProc4::OnCommand(window, message);
}

bool cTSWinProcManageBusiness::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    if (mWindow && !mWindow->IsVisible()) return false;
    const auto id = static_cast<uint32_t>(message->param2);
    switch (id) {
    case kSummaryRank:
    case kSummaryValue:
    case kSummaryProfit:
        ShowNextSummary();
        return false;
    case kPagesHostButton:
        TogglePagesHost();
        return true;
    case kRewardsButton:
        OpenRewards();
        return true;
    }

    if ((id & kPageButtons) != kPageButtons) return false;
    const cRZAutoRefCount<cIGZWinBtn> button = FindButton(mWindow.Get(), id);
    if (!button) return false;
    const uint32_t page = (id & ~kPageButtons) | kPages;
    if (mDocked && !button->IsOn()) {
        ClosePage(page);
    } else {
        ShowPage(page);
    }
    return true;
}

void cTSWinProcManageBusiness::OpenRewards()
{
    auto *const lots = static_cast<cITSNeighborhoodGroupData *>(TSGlobals()->GetUnidentified34());
    auto *const lot = static_cast<cITSLotInfo *>(lots->QueryByKey(mLotNumber));
    // cITSLotInfo's slot 33 is the neighbour who owns the lot.
    if (!lot || lot->GetUnidentified4C() == 0) return;
    mRewards = new cTSWinProcBusinessRewards;
    mRewards->LoadDialog(lot->GetUnidentified4C());
    mRewards->ShowModal();

    const cRZAutoRefCount<cRZMessage2Standard> changed(new cRZMessage2Standard);
    changed->SetType(kMsgBusinessChanged);
    changed->SetData1(static_cast<uint32_t>(mLotNumber));
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(changed.Get(), false);
}

// ---- the line --------------------------------------------------------------------------------------------------------

void cTSWinProcManageBusiness::UpdateSummary()
{
    if (!mWindow || !mBusiness) return;
    cITSBusinessInfo *const business = GetBusinessInfo();
    ifaces::cIGZWin *const summary = FindChild(mWindow.Get(), kSummary);
    if (!summary || !business) return;

    auto *const line = As<cIGZWin>(summary);
    if (IsChildVisible(line, kSummaryRank))
        SetFormattedCaption(summary, kSummaryRank, mSummaryRankFormat,
                            FormatIntegerLocalized(business->GetSummary()->mRank)->ToChar());
    if (IsChildVisible(line, kSummaryValue))
        SetFormattedCaption(summary, kSummaryValue, mSummaryValueFormat,
                            UIMakeMoneyString(business_ui::ComputeBusinessValue(business))->ToChar());
    if (IsChildVisible(line, kSummaryProfit))
        SetFormattedCaption(summary, kSummaryProfit, mSummaryProfitFormat,
                            UIMakeMoneyString(business->GetSumMetric(kProfit, kAllDays))->ToChar());
}

void cTSWinProcManageBusiness::ShowNextSummary()
{
    ifaces::cIGZWin *const summary = FindChild(mWindow.Get(), kSummary);
    if (!summary) return;
    uint32_t shown = 0;
    for (uint32_t id = kSummaryRank; id <= kSummaryProfit; ++id) {
        if (IsChildVisible(As<cIGZWin>(summary), id)) shown = id;
        SetChildFlagNotify(summary, id, 0, 0);
    }
    if (shown == 0) return;
    SetChildFlagNotify(summary, shown == kSummaryProfit ? kSummaryRank : shown + 1, 1, 0);
    UpdateSummary();
}

// ---- the pages -------------------------------------------------------------------------------------------------------

void cTSWinProcManageBusiness::ShowPage(uint32_t page)
{
    if (page == kNoPage) return;
    if (mPage != page) HidePage(mPage);
    mPage = page;
    GZWinEnableOnlyInRange(mWindow.Get(), kPageButtons + 1, kPageCount, kPageButtons + (page - kPages));
    for (uint32_t each = kPages + 1; each <= kPages + kPageCount; ++each)
        SetChildFlagNotify(mWindow.Get(), each, each == page, 0);
    switch (page) {
    case kRankPage: UpdateRankPage(); break;
    case kFinancesPage: UpdateFinancesPage(); break;
    case kEmployeesPage: UpdateEmployeesPage(); break;
    case kCustomersPage: UpdateCustomersPage(); break;
    case kPricesPage: EnterPricesPage(); break;
    }
}

void cTSWinProcManageBusiness::HidePage(uint32_t page)
{
    if (page == kNoPage) return;
    FindChildAndSetEnabled(mWindow.Get(), kPageButtons + (page - kPages), false);
    for (uint32_t each = kPages + 1; each <= kPages + kPageCount; ++each) SetChildFlagNotify(mWindow.Get(), each, 0, 0);
    if (page == kPricesPage) LeavePricesPage();
}

void cTSWinProcManageBusiness::ClosePage(uint32_t page)
{
    HidePage(page);
    mPage = kNoPage;
}

void cTSWinProcManageBusiness::TogglePagesHost()
{
    ifaces::cIGZWin *const pages = FindChild(mWindow.Get(), kPagesHost);
    if (!pages) return;
    pages->SetFlag(kWindowVisible, !pages->IsVisible());
    if (pages->IsVisible()) {
        ShowPage(mPage);
    } else {
        HidePage(mPage);
    }
    FindChildAndSetEnabled(mWindow.Get(), kPagesHostButton, pages->IsVisible());
}

void cTSWinProcManageBusiness::UpdatePricesPageButton()
{
    const bool possible = IsLotMode(Toolbar()->PanelMode()) && !ObjectModule()->HasUnidentified1A44Entries();
    SetWindowEnabled(mWindow.Get(), kPageButtons + (kPricesPage - kPages), possible);
    if (!possible && mPage == kPricesPage) ClosePage(kPricesPage);
}

// ---- the rank's page -------------------------------------------------------------------------------------------------

void cTSWinProcManageBusiness::LoadRankFormats()
{
    ifaces::cIGZWin *const page = FindInTree(mWindow.Get(), kRankPage);
    if (!page || !mRankFormat.IsEmpty()) return;
    nhood_preview::GetChildCaption(page, kRankText, &mRankFormat);
    nhood_preview::GetChildCaption(page, kValueText, &mValueFormat);
    nhood_preview::GetChildCaption(page, kStarsText, &mStarsFormat);
    nhood_preview::GetChildCaption(page, kNextRankText, &mNextRankFormat);
    nhood_preview::GetChildCaption(page, kRankNameText, &mRankNameFormat);
}

void cTSWinProcManageBusiness::UpdateRankPage()
{
    ifaces::cIGZWin *const page = FindInTree(mWindow.Get(), kRankPage);
    cITSBusinessInfo *const business = GetBusinessInfo();
    if (!page || !business) return;

    if (auto *const controller = As<cTSObject>(FindControllerObject())) {
        uint16_t args[4] = {static_cast<uint16_t>(mLotNumber), 0, 0, 0};
        controller->RunTreeByName(As<ifaces::TreeOwner>(controller->GetTreeOwner()), controller->GetObjectId(),
                                  kRankValuesTree, args, 0, 0, 0);
        const int16_t nextRank = controller->GetArgument(0);
        const int16_t stars = controller->GetArgument(1);
        SetFormattedCaption(page, kStarsText, mStarsFormat, FormatIntegerLocalized(stars)->ToChar());
        SetFormattedCaption(page, kNextRankText, mNextRankFormat, FormatIntegerLocalized(nextRank)->ToChar());
    }

    const BusinessSummary &summary = *business->GetSummary();
    SetFormattedCaption(page, kRankText, mRankFormat, FormatIntegerLocalized(summary.mRank)->ToChar());
    SetFormattedCaption(page, kValueText, mValueFormat,
                        UIMakeMoneyString(business_ui::ComputeBusinessValue(business))->ToChar());
    const vacation_ui::TableText rankName(kRankNameTable, static_cast<uint16_t>(summary.mRank + kFirstRankName), kTextGroup);
    SetFormattedCaption(page, kRankNameText, mRankNameFormat, rankName.ToChar());

    const bool flag2 = (summary.mFlags & kSummaryFlag2) != 0;
    const bool flag4 = (summary.mFlags & kSummaryFlag4) != 0;
    SetChildFlagNotify(page, kGoodReviewMark, flag2 && !flag4, 0);
    SetChildFlagNotify(page, kBadReviewMark, flag4 && !flag2, 0);
    SetChildFlagNotify(page, kNextRankText, summary.mRank != mHighestRank, 0);
    SetChildFlagNotify(page, kHighestRankText, summary.mRank == mHighestRank, 0);
}

// ---- the finances' page ----------------------------------------------------------------------------------------------

void cTSWinProcManageBusiness::CreateProfitBars()
{
    for (int32_t day = 0; day < kProfitDays; ++day) CreateProfitBar(day, -kLeastProfitRange, kLeastProfitRange);
}

void cTSWinProcManageBusiness::CreateProfitBar(int32_t day, int32_t min, int32_t max)
{
    ifaces::cIGZWin *const page = FindInTree(mWindow.Get(), kFinancesPage);
    if (!page) return;
    const cRZAutoRefCount<cIGZWinGen> host = PageWindow(page, kProfitBars | static_cast<uint32_t>(day));
    if (!host) return;
    cRZAutoRefCount<cITSWinProcFillBar> &bar = mProfitBars[day];
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(cITSWinProcFillBar::kClassId, kGradientBarIid, bar.AsPPVoid())))
        return;
    bar->SetOrientation(cITSWinProcFillBar::kVertical);
    bar->SetMin(min);
    bar->SetMax(max);
    bar->SetEditable(false);
    host->SetWinProc(bar->AsWinProc());
    bar->SetValue(0, false, false);
    bar->SetChanged(false);
}

void cTSWinProcManageBusiness::SetProfitBar(int32_t day, int32_t min, int32_t max, int32_t value)
{
    cITSWinProcFillBar *const bar = mProfitBars[day].Get();
    if (!bar) return;
    bar->SetMin(min);
    bar->SetMax(max);
    bar->SetValue(value, false, false);
}

void cTSWinProcManageBusiness::UpdateFinancesPage()
{
    cITSBusinessInfo *const business = GetBusinessInfo();
    if (!business) return;

    // The bars go from -range to range.
    const uint32_t days = mUseGlobalProfitRange ? kAllDays : kProfitDays;
    const int32_t least = business->GetMinMetric(kProfit, days);
    const int32_t most = business->GetMaxMetric(kProfit, days);
    int32_t range = kLeastProfitRange;
    if (least <= most) range = std::max({range, std::abs(least), std::abs(most)});
    const auto step = static_cast<int32_t>(mProfitRangeStep);
    if (step > 1 && range % step != 0) range = (range / step + 1) * step;

    ifaces::cIGZWin *const page = FindInTree(mWindow.Get(), kFinancesPage);
    for (int32_t day = 0; day < kProfitDays; ++day) {
        const BusinessDayEntry *const entry = business->GetDay(day);
        if (!entry) break;
        const int32_t profit = entry->mReport->GetMetric(kProfit);
        SetProfitBar(day, -range, range, profit);
        if (!page) continue;
        if (const auto button = FindButton(page, kProfitBarButtons | static_cast<uint32_t>(day))) {
            // UIMakeMoneyString has one buffer.
            const cRZString profitText = *UIMakeMoneyString(profit);
            const cRZString incomeText = *UIMakeMoneyString(entry->mReport->GetMetric(kIncome));
            const cRZString expensesText = *UIMakeMoneyString(entry->mReport->GetMetric(kExpenses));
            const vacation_ui::TableText format(kFinancesTable, kDayTooltip, kTextGroup);
            cRZString tooltip;
            tooltip.Sprintf(format.ToChar(), profitText.ToChar(), incomeText.ToChar(), expensesText.ToChar());
            button->SetTooltip(&tooltip);
        }
    }
    if (!page) return;
    ui_text::SetChildCaption(page, kTotalProfitText, UIMakeMoneyString(business->GetSumMetric(kProfit, kAllDays)));
    ui_text::SetChildCaption(page, kRangeTopText, UIMakeMoneyString(range));
    ui_text::SetChildCaption(page, kRangeBottomText, UIMakeMoneyString(-range));
}

// ---- the pages of the employees, the customers and the prices --------------------------------------------------------

void cTSWinProcManageBusiness::CreateEmployeePanel()
{
    const cRZAutoRefCount<cIGZWinGen> page = PageWindow(mWindow.Get(), kEmployeesPage);
    if (!page) return;
    mEmployees = new cTSWinProcEmployeePanel;
    mEmployees->Attach(page.Get(), GetBusinessInfo(), mLotNumber);
}

void cTSWinProcManageBusiness::UpdateEmployeesPage()
{
    cITSBusinessInfo *const business = GetBusinessInfo();
    if (!mEmployees || !business) return;
    BusinessPersonIdVector ids;
    business->GetPairIds(&ids);
    std::stable_sort(ids.begin(), ids.end(), business_ui::IsShownBefore);
    mEmployees->SetEmployees(ids);
}

void cTSWinProcManageBusiness::CreateCustomerGrid()
{
    const cRZAutoRefCount<cIGZWinGen> page = PageWindow(mWindow.Get(), kCustomersPage);
    if (!page) return;
    mCustomers = new cTSWinProcCustomerGrid;
    mCustomers->AttachGrid(page.Get(), mLotNumber, kThumbnailScript);
}

void cTSWinProcManageBusiness::UpdateCustomersPage()
{
    constexpr uint32_t kNoCustomersText = 0x100a;
    cITSBusinessInfo *const business = GetBusinessInfo();
    if (!mCustomers || !business) return;
    BusinessPersonIdVector ids;
    business->GetRecordIds(&ids);
    std::stable_sort(ids.begin(), ids.end(), business_ui::IsShownBefore);
    mCustomers->SetNeighbors(ids);
    SetChildFlagNotify(mCustomers->mWindow.Get(), kNoCustomersText, ids.empty(), 0);
}

void cTSWinProcManageBusiness::CreatePricesPanel()
{
    const cRZAutoRefCount<cIGZWinGen> page = PageWindow(mWindow.Get(), kPricesPage);
    if (!page) return;
    mPrices = new cTSWinProcBuildBusinessPanel;
    mPrices->Attach(page.Get(), mLotNumber);
}

void cTSWinProcManageBusiness::EnterPricesPage()
{
    if (mPrices) mPrices->Enter();
}

void cTSWinProcManageBusiness::LeavePricesPage()
{
    if (mPrices) mPrices->Leave();
}
