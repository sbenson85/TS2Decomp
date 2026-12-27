#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cITSBusinessObject.h"
#include "ui/cITSWinAnimatedBMP.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSWinProcBuildBusinessPanel.h"
#include "ui/cTSWinProcBusinessRewards.h"
#include "ui/cTSWinProcCustomerGrid.h"
#include "ui/cTSWinProcEmployeePanel.h"

#include <cstddef>
#include <cstdint>

class cIGZMessage2Standard;
class cITSBusinessInfo;
class cIGZWinGen;
namespace ifaces {
class cIGZWin;
} // namespace ifaces

// cITSWinProcManageBusiness (iid 0x70889d32, 7 slots): the window about the business of a lot. The live mode's control
// panel has one docked at the right edge of the screen; the dialog about a Sim's businesses elsewhere has one inside it.
class cITSWinProcManageBusiness : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x70889d32;

    // slot 3: makes it the procedure of `window`, for the lot's business. A docked one keeps to the edge of the screen, and
    // a page's button closes the page too.
    virtual bool Attach(cIGZUnknown *window, int32_t lotNumber, bool docked) = 0;
    virtual bool IsVisible() = 0;             // slot 4
    virtual void Show(bool show) = 0;         // slot 5: stays hidden while the lot has no business
    virtual ifaces::cIGZWin *GetWindow() = 0; // slot 6: not counted
};

// cTSWinProcManageBusiness (0x180 bytes; RVAs 1.18.0.187): what the owner sees of a business: a line with the rank, the
// value or the profit, and five pages, of which one is open at most.
//   +0x00 cITSWinProcManageBusiness (vtable 0xdef468, 7 slots)
//   +0x04 cIGZMessageTarget2 (vtable 0xdef488, 4 slots)
//   +0x08 cRZWinProc4 (vtable 0xdef49c, 25 slots)
//
// Standalone shape: every instance comes from the COM factory 0x6f2701, which is hooked.
class cTSWinProcManageBusiness : public cITSWinProcManageBusiness, public cIGZMessageTarget2, public cRZWinProc4 {
public:
    static constexpr uint32_t kSize = 0x180;
    static constexpr uint32_t kOriginalVTable = 0xdef468;
    static constexpr uint32_t kOriginalTargetVTable = 0xdef488;
    static constexpr uint32_t kOriginalWinProcVTable = 0xdef49c;

    static constexpr int32_t kProfitDays = 6; // the bars of the finances' page
    static constexpr int32_t kLeastProfitRange = 1000;

    enum Page : uint32_t { // the pages' windows; 0 for none
        kNoPage = 0,
        kRankPage = 0xac01,
        kFinancesPage = 0xac02,
        kEmployeesPage = 0xac03,
        kCustomersPage = 0xac04,
        kPricesPage = 0xac05,
    };
    enum Control : uint32_t {
        kPages = 0xac00,       // with a page's number, 1 to 5
        kPageButtons = 0xab00, // likewise
        kPageCount = 5,
        kPagesHost = 0xa001,   // the player can fold it away
        kPagesHostButton = 0xa005,
        kRewardsButton = 0xa006,
        kProperties = 0x70aaa852,
        kMoneyAnimation = 0xd09981df,
        // The line, which shows one of three things; a click goes on to the next.
        kSummary = 0x308d6b6d,
        kSummaryRank = 0xa002,
        kSummaryValue = 0xa003,
        kSummaryProfit = 0xa004,
    };
    enum RankPageControl : uint32_t {
        kRankText = 0x20aa,
        kValueText = 0x30aa,
        kStarsText = 0x40aa,
        kNextRankText = 0x50aa,
        kRankNameText = 0x60aa,
        kGoodReviewMark = 0x70aa, // a positive review: BusinessSummary::mFlags has 2 but not 4
        kBadReviewMark = 0x80aa, // a negative one: the other way round
        kHighestRankText = 0xa0aa,
    };
    enum FinancesPageControl : uint32_t {
        kProfitBars = 0x1000,       // with the day's number, today 0
        kProfitBarButtons = 0x3000, // likewise: for their tooltips
        kTotalProfitText = 0x10b3,
        kRangeTopText = 0x908d7a77,
        kRangeBottomText = 0x908d7a83,
    };

    static const void *OwnVTable();
    static const void *OwnTargetVTable();
    static const void *OwnWinProcVTable();
    static cTSWinProcManageBusiness *__cdecl Create(); // 0x6f2701: the COM factory

    cTSWinProcManageBusiness();                    // 0x6f0d4b
    ~cTSWinProcManageBusiness() noexcept override; // 0x6f1126 (deleting: 0x6f147f)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6f2e28
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cITSWinProcManageBusiness
    bool Attach(cIGZUnknown *window, int32_t lotNumber, bool docked) override; // slot 3, 0x6f2af0
    bool IsVisible() override;                                                 // slot 4, 0x6f2bc8
    void Show(bool show) override;                                             // slot 5, 0x6f34f7
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }            // slot 6, folded 0x24b400

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // 0x6f2347

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6f4888: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6f4e03: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6f4c59
    bool OnTick(ifaces::cIGZWin *window) override;                                // slot 24, 0x6f4f65

    // ---- the window -------------------------------------------------------------------------------------------------
    void Load();                          // 0x6f35d4: everything, from the business; hides the window without one
    bool LoadBusiness();                  // 0x6f1e15: false without a business to show
    cITSBusinessInfo *GetBusinessInfo();  // 0x6f273c
    bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // 0x6f49e0
    void OpenRewards();                   // the owner's rewards dialog, until it is closed
    void PlayMoneyAnimation();            // 0x6f1d8e
    void UpdateSummary();                 // 0x6f41da
    void ShowNextSummary();               // 0x6f321f

    // ---- the pages --------------------------------------------------------------------------------------------------
    void ShowPage(uint32_t page);         // 0x6f193b: and brings it up to date; does nothing for kNoPage
    void HidePage(uint32_t page);         // 0x6f2185
    void ClosePage(uint32_t page);        // hides it, and no page is the current one
    void TogglePagesHost();               // 0x6f3ca3
    bool OnPageKey(uint32_t number);      // a page's button pressed by a key; false when it cannot be
    void UpdatePricesPageButton();        // 0x6f4360: the page is for live, buy and build mode

    void LoadRankFormats();               // 0x6f3811
    void CreateProfitBars();              // 0x6f3a22
    void CreateProfitBar(int32_t day, int32_t min, int32_t max);             // 0x6f3a43
    void SetProfitBar(int32_t day, int32_t min, int32_t max, int32_t value); // 0x6f1ddc
    void CreateEmployeePanel();           // 0x6f3975
    void CreateCustomerGrid();            // 0x6f3897
    void CreatePricesPanel();             // 0x6f3778

    void UpdateRankPage();                // 0x6f151d
    void UpdateFinancesPage();            // 0x6f1a61
    void UpdateEmployeesPage();           // 0x6f18b5
    void UpdateCustomersPage();           // 0x6f17ff
    void EnterPricesPage();               // 0x6f150e
    void LeavePricesPage();               // 0x6f2176

    // The formats of the line's texts.
    cRZString mSummaryRankFormat;   // +0x10
    cRZString mSummaryValueFormat;  // +0x30
    cRZString mSummaryProfitFormat; // +0x50
    alignas(8) cRZStopwatch mSinceShown; // +0x70
    int32_t mLotNumber = 0;         // +0x88
    int32_t mHighestRank = 10;      // +0x8c
    bool mDocked = true;            // +0x90
    uint32_t mPage = kNoPage;       // +0x94: the open page, or the one to open when the pages are unfolded
    cRZAutoRefCount<cITSBusinessObject> mBusiness;       // +0x98
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;            // +0x9c
    MessageIdSet mMessageIds;                            // +0xa0
    cRZAutoRefCount<cITSWinAnimatedBMP> mMoneyAnimation; // +0xa8
    cRZAutoRefCount<cTSWinProcBusinessRewards> mRewards; // +0xac
    // The formats of the rank page's texts.
    cRZString mRankFormat;     // +0xb0
    cRZString mValueFormat;    // +0xd0
    cRZString mStarsFormat;    // +0xf0
    cRZString mNextRankFormat; // +0x110
    cRZString mRankNameFormat; // +0x130
    cRZAutoRefCount<cITSWinProcFillBar> mProfitBars[kProfitDays]; // +0x150
    // From the script: whether the bars' range covers all the days the business has records of, or those shown only; and
    // what the range is a multiple of.
    bool mUseGlobalProfitRange = true;                      // +0x168
    bool mUnidentified169 = true;                           // +0x169: unused: only the constructor touches it
    uint32_t mProfitRangeStep = 1;                          // +0x16c
    cRZAutoRefCount<cTSWinProcEmployeePanel> mEmployees;    // +0x170
    cRZAutoRefCount<cTSWinProcCustomerGrid> mCustomers;     // +0x174
    cRZAutoRefCount<cTSWinProcBuildBusinessPanel> mPrices;  // +0x178

private:
    bool IsPageOpen();
    // Whether message data 1 is there and is this lot's number.
    bool IsAboutThisLot(cIGZMessage2Standard *message);
};
static_assert(sizeof(cTSWinProcManageBusiness) == cTSWinProcManageBusiness::kSize, "size");
static_assert(offsetof(cTSWinProcManageBusiness, mSummaryRankFormat) == 0x10, "layout");
static_assert(offsetof(cTSWinProcManageBusiness, mSinceShown) == 0x70, "layout");
static_assert(offsetof(cTSWinProcManageBusiness, mLotNumber) == 0x88, "layout");
static_assert(offsetof(cTSWinProcManageBusiness, mBusiness) == 0x98, "layout");
static_assert(offsetof(cTSWinProcManageBusiness, mMessageIds) == 0xa0, "layout");
static_assert(offsetof(cTSWinProcManageBusiness, mRankFormat) == 0xb0, "layout");
static_assert(offsetof(cTSWinProcManageBusiness, mProfitBars) == 0x150, "layout");
static_assert(offsetof(cTSWinProcManageBusiness, mProfitRangeStep) == 0x16c, "layout");
static_assert(offsetof(cTSWinProcManageBusiness, mPrices) == 0x178, "layout");

extern "C" const uint8_t cTSWinProcManageBusiness_Constructor; // 0x6f0d4b
extern "C" const uint8_t cTSWinProcManageBusiness_Destructor;  // 0x6f1126
extern "C" const OwnedVTable ts2_cTSWinProcManageBusiness_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcManageBusiness_target_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcManageBusiness_winproc_vftable;
inline const void *cTSWinProcManageBusiness::OwnVTable() { return &ts2_cTSWinProcManageBusiness_vftable; }
inline const void *cTSWinProcManageBusiness::OwnTargetVTable() { return &ts2_cTSWinProcManageBusiness_target_vftable; }
inline const void *cTSWinProcManageBusiness::OwnWinProcVTable() { return &ts2_cTSWinProcManageBusiness_winproc_vftable; }
