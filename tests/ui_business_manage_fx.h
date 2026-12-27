#pragma once
// The window about a business, for tests/ui_business_manage.cpp: its children, the business's records, the cells of its two
// grids, and stand-ins for the owner's rewards dialog and the customers' popup, which have tests of their own.
#include "ui_business_fx.h"

#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/cRZStopwatch.h"
#include "ts/TSNeighborhoodHelpers.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSBusinessInfo.h"
#include "ui/BusinessUIHelpers.h"
#include "ui/cTSWinProcBuildBusinessPanel.h"
#include "ui/cTSWinProcBusinessRewards.h"
#include "ui/cTSWinProcCustomerGrid.h"
#include "ui/cTSWinProcCustomerPopup.h"
#include "ui/cTSWinProcEmployeePanel.h"
#include "ui/cTSWinProcManageBusiness.h"
#include "ui/cTSWinProcSimThumbnail.h"

namespace vacdlg {

constexpr uint32_t kGradientBarIid = 0x8cb60e2d;
constexpr uint32_t kCustomerScript = 0xabba8005, kEmployeeScript = 0xabba8004;

// ---- the business ----------------------------------------------------------------------------------------------------

struct ExpenseReport : Obj {
    int32_t metrics[3]; // income, expenses, profit
    ExpenseReport(const std::string &label, int32_t income, int32_t expenses, int32_t profit)
        : Obj(label), metrics{income, expenses, profit}
    {
        On<11, 1>([this](const uint32_t *a) { return a[0] < 3 ? static_cast<uint32_t>(metrics[a[0]]) : 0x77777777u; });
    }
};

struct BusinessInfo : Obj {
    BusinessSummary summary;
    std::vector<int16_t> employeeIds, customerIds;
    std::map<int16_t, BusinessPair> employees;
    std::map<int16_t, BusinessRecord> customers;
    std::vector<BusinessDayEntry> days; // today first
    int32_t least = 0, most = 0, sum = 0;
    explicit BusinessInfo(const std::string &label) : Obj(label)
    {
        On<16, 0>([this](const uint32_t *) { return U(&summary); });
        On<17, 0>([this](const uint32_t *) { return U(&summary); });
        On<19, 1>([this](const uint32_t *a) { return a[0] < days.size() ? U(&days[a[0]]) : 0u; });
        On<23, 1>([this](const uint32_t *a) { return List(a[0], customerIds); });
        On<25, 1>([this](const uint32_t *a) { return Of(customers, a[0]); });
        On<29, 1>([this](const uint32_t *a) { return List(a[0], employeeIds); });
        On<30, 1>([this](const uint32_t *a) { return Of(employees, a[0]); });
        On<35, 2>([this](const uint32_t *a) { return Metric("least", least, a); });
        On<36, 2>([this](const uint32_t *a) { return Metric("most", most, a); });
        On<37, 2>([this](const uint32_t *a) { return Metric("sum", sum, a); });
    }
    uint32_t Metric(const char *what, int32_t value, const uint32_t *a)
    {
        if (a[0] != 2) std::abort(); // the profit
        // Over fewer days the numbers are others.
        if (a[1] != 0xffffffffu) value = value / 2 - 100 * static_cast<int32_t>(a[1]);
        Log(name + " " + what + " of " + N(static_cast<int32_t>(a[1])) + " days");
        return static_cast<uint32_t>(value);
    }
    static uint32_t List(uint32_t out, const std::vector<int16_t> &ids)
    {
        auto &list = *reinterpret_cast<BusinessPersonIdVector *>(out);
        for (int16_t id : ids) list.push_back(id);
        return 0;
    }
    template <class T> static uint32_t Of(std::map<int16_t, T> &map, uint32_t id)
    {
        const auto found = map.find(static_cast<int16_t>(id));
        return found != map.end() ? U(&found->second) : 0u;
    }
};

// ---- the windows -----------------------------------------------------------------------------------------------------

// The parts of a thumbnail's window.
struct Cell {
    CaptionWin window;
    Bitmap picture;
    Button away, onLot;
    Win popupArea, onLotMark, followedMark;
    std::vector<std::unique_ptr<Win>> stars;
    Cell(const std::string &name, bool customer)
        : window(name, 0x99), picture(name + ".picture", cTSWinProcSimThumbnail::kPicture),
          away(name + ".away", cTSWinProcSimThumbnail::kAwayButton), onLot(name + ".onLot", cTSWinProcSimThumbnail::kOnLotButton),
          popupArea(name + ".area", cTSWinProcSimThumbnail::kPopupArea),
          onLotMark(name + ".onLotMark", cTSWinProcSimThumbnail::kOnLotMark),
          followedMark(name + ".followed", cTSWinProcSimThumbnail::kFollowedMark)
    {
        window.width = 40, window.height = 44, window.flags = 1;
        window.children = {&picture, &away, &onLot, &popupArea, &onLotMark, &followedMark};
        popupArea.On<130, 1>([this](const uint32_t *a) {
            Log(popupArea.name + ".RemoveMessageHook(" + (a[0] ? "hook" : "null") + ")");
            return true;
        });
        const auto hook = popupArea.on[129];
        popupArea.On<129, 1>([this, hook](const uint32_t *a) {
            filter = reinterpret_cast<void *>(a[0]);
            return hook(a) != 0;
        });
        if (!customer) return;
        for (uint32_t row : {0u, 0xf000u}) {
            for (uint32_t star = 1; star <= 5; ++star) {
                stars.push_back(std::make_unique<Win>(name + (row ? ".good" : ".bad") + N(star), row | star));
                window.children.push_back(stars.back().get());
            }
        }
    }
    void *filter = nullptr; // the grid's face that looks at the area's messages
};

// The windows of a grid: cTSWinProcGrid's own children.
struct GridParts {
    Win container, area, prev, next;
    explicit GridParts(const std::string &name)
        : container(name + ".container", 0x1000), area(name + ".thumbs", 0x1006), prev(name + ".prev", 0x1004),
          next(name + ".next", 0x1005)
    {
        container.width = 100;
        area.left = 5, area.top = 6, area.width = 90, area.height = 60;
        container.children = {&area, &prev, &next};
    }
};

struct RankPage {
    Win page{"rankPage", cTSWinProcManageBusiness::kRankPage};
    CaptionWin rank{"rank", cTSWinProcManageBusiness::kRankText, "rank %s"},
        value{"value", cTSWinProcManageBusiness::kValueText, "value %s"},
        stars{"stars", cTSWinProcManageBusiness::kStarsText, "stars %s"},
        nextRank{"nextRank", cTSWinProcManageBusiness::kNextRankText, "next %s"},
        rankName{"rankName", cTSWinProcManageBusiness::kRankNameText, "name %s, a format too long for the buffer"};
    Win flag2{"flag2", cTSWinProcManageBusiness::kGoodReviewMark}, flag4{"flag4", cTSWinProcManageBusiness::kBadReviewMark},
        highest{"highest", cTSWinProcManageBusiness::kHighestRankText};
    RankPage() { page.children = {&rank, &value, &stars, &nextRank, &rankName, &flag2, &flag4, &highest}; }
};

struct FinancesPage {
    Win page{"financesPage", cTSWinProcManageBusiness::kFinancesPage};
    std::vector<std::unique_ptr<Win>> bars;
    std::vector<std::unique_ptr<Button>> buttons;
    CaptionWin total{"total", cTSWinProcManageBusiness::kTotalProfitText},
        top{"rangeTop", cTSWinProcManageBusiness::kRangeTopText}, bottom{"rangeBottom", cTSWinProcManageBusiness::kRangeBottomText};
    FinancesPage()
    {
        page.children = {&total, &top, &bottom};
        for (uint32_t day = 0; day < 6; ++day) {
            bars.push_back(std::make_unique<Win>("dayBar" + N(day), cTSWinProcManageBusiness::kProfitBars | day));
            buttons.push_back(std::make_unique<Button>("dayButton" + N(day), cTSWinProcManageBusiness::kProfitBarButtons | day));
            page.children.push_back(bars.back().get());
            page.children.push_back(buttons.back().get());
        }
    }
};

struct EmployeesPage {
    using P = cTSWinProcEmployeePanel;
    Win page{"employeesPage", cTSWinProcManageBusiness::kEmployeesPage};
    CaptionWin name{"name", P::kNameText, "nobody"}, wage{"wage", P::kWageText, "wage %s, %s"}, job{"job", P::kJobText, "job"},
        status{"status", P::kStatusText, "status %s"}, noBadges{"noBadges", P::kNoBadgesText, "no badges for %s"};
    Win gridHost{"employeeGrid", P::kGridHost}, noEmployees{"noEmployees", P::kNoEmployeesText}, info{"info", P::kInfoPage},
        skills{"skills", P::kSkillsPage}, badges{"badges", P::kBadgesPage};
    Button infoButton{"infoButton", P::kInfoButton}, skillsButton{"skillsButton", P::kSkillsButton},
        badgesButton{"badgesButton", P::kBadgesButton};
    Win charisma{"charismaBar", P::kSkillsPage + 9}, last{"lastBar", P::kSkillsPage + 18};
    GridParts grid{"employees"};
    EmployeesPage()
    {
        page.children = {&name, &wage, &job, &status, &noBadges, &gridHost, &noEmployees, &info, &skills, &badges, &infoButton,
                         &skillsButton, &badgesButton};
        skills.children = {&charisma, &last};
        gridHost.children = {&grid.container};
        gridHost.parent = &page;
        page.parent = nullptr;
    }
};

struct CustomersPage {
    Win page{"customersPage", cTSWinProcManageBusiness::kCustomersPage}, noCustomers{"noCustomers", 0x100a}, host{"customersHost", 0x6};
    GridParts grid{"customers"};
    CustomersPage()
    {
        page.children = {&noCustomers, &grid.container};
        page.parent = &host;
    }
};

struct PricesPage {
    using P = cTSWinProcBuildBusinessPanel;
    Win page{"pricesPage", cTSWinProcManageBusiness::kPricesPage};
    CaptionWin profit{"profit", P::kProfitText, "profit %s"}, loss{"loss", P::kLossText, "loss %s"};
    Button forSale{"forSale", P::kForSaleButton}, priceTags{"priceTags", P::kPriceTagsButton};
    std::vector<std::unique_ptr<Button>> levels;
    std::vector<std::unique_ptr<Win>> names;
    PricesPage()
    {
        page.children = {&profit, &loss, &forSale, &priceTags};
        for (uint32_t level = 1; level <= 7; ++level) {
            levels.push_back(std::make_unique<Button>("level" + N(level), P::kLevelButton + level));
            page.children.push_back(levels.back().get());
            for (uint32_t kind : {P::kLevelName, P::kLevelPicture}) {
                names.push_back(std::make_unique<Win>((kind == P::kLevelName ? "levelName" : "levelPicture") + N(level), kind + level));
                page.children.push_back(names.back().get());
            }
        }
    }
};

// ---- the world -------------------------------------------------------------------------------------------------------

struct ManageWorld;
inline ManageWorld *gManage = nullptr;

struct ManageWorld : BusinessWorld {
    using M = cTSWinProcManageBusiness;
    Win window{"manage", 0x42}, plain{"plain", 0x43}, summary{"summary", M::kSummary}, pagesHost{"pagesHost", M::kPagesHost};
    CaptionWin summaryRank{"summaryRank", M::kSummaryRank, "Rank %s"}, summaryValue{"summaryValue", M::kSummaryValue, "Value %s"},
        summaryProfit{"summaryProfit", M::kSummaryProfit, "Profit %s"};
    Button hostButton{"hostButton", M::kPagesHostButton}, rewardsButton{"rewardsButton", M::kRewardsButton};
    std::vector<std::unique_ptr<Button>> pageButtons;
    Control animation{"animation", M::kMoneyAnimation, cITSWinAnimatedBMP::kIid};
    bool animationRuns = false;
    RankPage rank;
    FinancesPage finances;
    EmployeesPage employees;
    CustomersPage customers;
    PricesPage prices;
    BusinessInfo info{"info"};
    std::vector<std::unique_ptr<Cell>> gridCells;
    std::function<void(Cell &)> tweakCell = [](Cell &) {};
    Buffer cellMask{"cellMask", 32, 36};
    std::vector<WindowMessage> posted;
    Obj cursors{"cursors"}, lots{"lots"}, tools{"tools"}, tool{"tool"}, constants{"rankConstants"}, levels{"levelConstants"},
        rewardsWindow{"rewardsWindow"};
    Obj *lotsObj = &lots, *toolsObj = &tools, *toolObj = &tool, *currentLotObj = &lot, *ownLotObj = &lot;
    int32_t panelMode = 2, priceView = 0, priceLevel = 4;
    int32_t lotType = 0, ownerOfLot = 0x1234, highestRank = 7;
    uint32_t toolClass = 0;
    bool cheats = false, slot37 = false, slot69 = false, levelConstantsThere = true, popupLoads = true, hasInfo = true;
    LotTransitionInfo transition{};
    float wholesale = 0.8f;
    uint64_t ticks = 1000;
    uint16_t controllerAnswers[2] = {6, 12};
    bool controllerThere = true;

    explicit ManageWorld(difftest::Context &ctx) : BusinessWorld(ctx)
    {
        gManage = this;
        propertyHost = M::kProperties;
        WireWindows();
        WireServices();

        // One customer list, one employee list; what they are is the scenario's.
        business.loaded = true;
        business.info = &info;
        business.ownerId = 11;
        info.summary = {3, 4, 0, 0.7f, 2};
        info.least = -1200, info.most = 2300, info.sum = 5151;
        for (uint16_t entry = 0; entry < 24; ++entry) {
            Text_(kTextGroup, 0xd9, entry, "rank name " + N(entry));
            Text_(kTextGroup, 0xdc, entry, "wage level " + N(entry));
            Text_(kTextGroup, 0xde, entry, "status of him " + N(entry));
            Text_(kTextGroup, 0xe3, entry, "status of her " + N(entry));
        }
        Text_(kTextGroup, 0xdb, 0x21, "%s = %s - %s, which is too long for the buffer");
        for (int32_t day = 0; day < 4; ++day) AddDay(1000 + 300 * day, 400 * day, 1000 - 100 * day);
        gLog.clear();
    }
    ~ManageWorld() { gManage = nullptr; }

    void AddDay(int32_t income, int32_t expenses, int32_t profit)
    {
        difftest::NotCounted quiet;
        auto &report = Make<ExpenseReport>("day" + N(static_cast<int32_t>(info.days.size())), income, expenses, profit);
        info.days.emplace_back().mReport = report.As<nTSBusiness::cIExpenseReport>();
        report.refs = 0; // what is counted is what the window holds
    }

    // An employee and a customer, on the lot or not.
    Sim &AddEmployee(int16_t id, const std::string &first, int32_t wageLevel, uint16_t wage, bool onLot)
    {
        Sim &sim = AddSim(id, first, "Worker");
        sim.onLot = onLot;
        sim.Set(0xc4, wage);
        sim.Set(0xc6, static_cast<uint16_t>(id % 3 + 1));
        sim.Set(9, static_cast<uint16_t>(100 * id));
        sim.Set(18, static_cast<uint16_t>(0xff00 + id));
        sim.neighbor.On<24, 0>([&sim](const uint32_t *) { return !sim.neighbor.isWoman; });
        sim.person.On<36, 0>([&sim](const uint32_t *) { return sim.neighbor.isWoman ? 0u : 1u; });
        difftest::NotCounted quiet;
        // The grid compares the neighbour's second id with the ids of its thumbnails.
        sim.neighbor.secondId = 0xbeef0000u | static_cast<uint16_t>(id);
        info.employeeIds.push_back(id);
        info.employees[id] = {wageLevel, wage + 10};
        return sim;
    }
    Sim &AddCustomer(int16_t id, const std::string &first, int32_t stars, bool onLot)
    {
        Sim &sim = AddSim(id, first, "Buyer");
        sim.onLot = onLot;
        difftest::NotCounted quiet;
        info.customerIds.push_back(id);
        info.customers[id].mLoyaltyStars = stars;
        return sim;
    }

    // The slots the dialogs' windows do without; flag 1 is the visible state, 2 the enabled one.
    void Extend(Win &w_)
    {
        Win *const w = &w_;
        w->flags |= 2;
        w->On<6, 0>([this](const uint32_t *) { return U(&winMgr); });
        w->On<10, 0>([this](const uint32_t *) { return U(&main); });
        w->On<21, 1>([w](const uint32_t *a) {
            Win *const child = reinterpret_cast<Obj *>(a[0])->win;
            Log(w->name + ".DestroyWindow(" + child->name + ")");
            child->parent = nullptr;
            if (child->proc) CallSlot<bool>(std::exchange(child->proc, nullptr), 7, child, nullptr);
            return 1u;
        });
        w->On<60, 1>([w](const uint32_t *a) {
            w->width = static_cast<int32_t>(a[0]);
            return Log(w->name + ".SetWidth(" + N(w->width) + ")"), 0u;
        });
        w->On<62, 2>([w](const uint32_t *a) {
            w->width = static_cast<int32_t>(a[0]), w->height = static_cast<int32_t>(a[1]);
            return Log(w->name + ".SetSize(" + N(w->width) + "," + N(w->height) + ")"), 0u;
        });
        w->On<63, 1>([w](const uint32_t *) { return Log(w->name + ".SetArea"), 0u; });
        w->On<84, 1>([w](const uint32_t *a) {
            const bool shown = (a[0] & 0xff) != 0;
            w->flags = shown ? w->flags | 1 : w->flags & ~1u;
            return Log(w->name + ".SetVisible(" + N(shown) + ")"), 0u;
        });
        w->On<85, 0>([w](const uint32_t *) { return w->flags &= ~1u, Log(w->name + ".Hide"), 0u; });
        w->On<88, 0>([w](const uint32_t *) { return (w->flags & 2) != 0; });
    }
    void Watch(Win &w)
    {
        Extend(w);
        WatchWindow(w);
    }
    void Watch(Button &button)
    {
        watched.push_back(&button);
        Watch(button.window);
        button.On<5, 2>([&button](const uint32_t *a) {
            button.isOn = (a[1] & 0xff) != 0;
            return Log(button.name + ".SetStyle(" + N(a[0]) + "," + N(button.isOn) + ")"), true;
        });
    }
    void WatchTree(Win &w)
    {
        Watch(w);
        for (Obj *child : w.children) {
            if (child == child->win) WatchTree(*child->win);
        }
    }

    // The cell the grid's UI script makes.
    Win *MakeCell(Win *parent, bool customer)
    {
        difftest::NotCounted quiet;
        const std::string label = (customer ? "customer" : "employee") + N(static_cast<int32_t>(gridCells.size()));
        gridCells.push_back(std::make_unique<Cell>(label, customer));
        Cell &cell = *gridCells.back();
        cell.picture.image = &cellMask;
        WatchTree(cell.window);
        WatchControl(cell.picture);
        Extend(cell.picture.window);
        Watch(cell.away);
        Watch(cell.onLot);
        cell.window.parent = parent;
        cell.popupArea.screen[0] += static_cast<int32_t>(gridCells.size());
        tweakCell(cell);
        return &cell.window;
    }

private:
    void WireWindows();
    void WireServices();
};

inline void ManageWorld::WireWindows()
{
    difftest::NotCounted quiet;
    window.children = {&summary, &pagesHost, &hostButton, &rewardsButton, &animation};
    summary.children = {&summaryRank, &summaryValue, &summaryProfit};
    pagesHost.children = {&rank.page, &finances.page, &employees.page, &customers.page, &prices.page};
    for (uint32_t page = 1; page <= 5; ++page) {
        pageButtons.push_back(std::make_unique<Button>("pageButton" + N(page), M::kPageButtons + page));
        window.children.push_back(pageButtons.back().get());
        Watch(*pageButtons.back());
    }
    WatchTree(window);
    Watch(plain);
    Watch(customers.host);
    WatchControl(animation);
    for (Button *button : {&hostButton, &rewardsButton, &employees.infoButton, &employees.skillsButton, &employees.badgesButton,
                           &prices.forSale, &prices.priceTags})
        Watch(*button);
    for (const auto &button : finances.buttons) Watch(*button);
    for (const auto &button : prices.levels) Watch(*button);
    window.flags = pagesHost.flags = summary.flags = summaryRank.flags = 3;
    window.width = 260;
    main.width = 1000;
    animation.Get<21>(animationRuns);
    animation.On<16, 0>([](const uint32_t *) { return Log("animation.Start"), 0u; });
    watched.push_back(&cellMask);
    watched.push_back(&info);
}

inline void ManageWorld::WireServices()
{
    classes[cITSWinProcFillBar::kClassId] = [this] {
        difftest::NotCounted quiet;
        FillBar &bar = Make<FillBar>("profitBar" + N(barCount++));
        bar.faces[kGradientBarIid] = &bar;
        return &bar;
    };
    winMgr.On<13, 2>([this](const uint32_t *a) {
        const auto *words = reinterpret_cast<const uint32_t *>(a[1]);
        Log("winMgr.Post(" + NameOf(a[0]) + "," + X(words[0]) + "," + X(words[1]) + "," + X(words[2]) + "," + X(words[3]) + ")");
        difftest::NotCounted quiet;
        WindowMessage message = Message(words[0], words[1], words[2]);
        message.param3 = words[3];
        posted.push_back(message);
        return 1u;
    });
    winMgr.On<33, 0>([this](const uint32_t *) { return U(&cursors); });
    cursors.On<12, 1>([](const uint32_t *) { return 1u; });
    cursors.On<13, 0>([](const uint32_t *) { return 1u; });
    const Handler otherServices = framework.on[5];
    framework.On<5, 3>([this, otherServices](const uint32_t *a) {
        if (a[0] != cGZMessageServer2::kServiceId) return (otherServices(a) & 0xff) != 0;
        ++messageServer.refs;
        Put(a[2], &messageServer);
        return true;
    });
    watched.push_back(&messageServer);
    cells.Set(0x10f519c, &messageServer); // GetCachedMessageServer's
    messageServer.On<4, 2>([](const uint32_t *a) {
        void *const message = reinterpret_cast<void *>(a[0]);
        Log("messages.Post(" + X(CallSlot<uint32_t>(message, 4)) + "," +
            (CallSlot<bool>(message, 8) ? X(CallSlot<uint32_t>(message, 9)) : "-") + "," + N(a[1] & 0xff) + ")");
        return true;
    });

    messageServer.On<5, 2>([](const uint32_t *a) { return Log("messages.Add(" + X(a[1]) + ")"), true; });
    messageServer.On<6, 2>([](const uint32_t *a) { return Log("messages.Remove(" + X(a[1]) + ")"), true; });

    toolbar.Get<23>(panelMode);
    toolbar.On<25, 2>([this](const uint32_t *a) {
        panelMode = static_cast<int32_t>(a[0]);
        return Log("toolbar.SetPanelMode(" + N(panelMode) + "," + N(a[1] & 0xff) + ")"), 0u;
    });
    toolbar.GetObj<36>(toolsObj);
    toolbar.On<63, 1>([this](const uint32_t *a) {
        priceView = static_cast<int32_t>(a[0]);
        return Log("toolbar.ShowPrices(" + N(priceView) + ")"), 0u;
    });
    toolbar.Get<64>(priceView);
    toolbar.Get<66>(priceLevel);
    toolbar.On<67, 1>([this](const uint32_t *a) {
        priceLevel = static_cast<int32_t>(a[0]);
        return Log("toolbar.SetPriceLevel(" + N(priceLevel) + ")"), 0u;
    });
    tools.On<5, 0>([this](const uint32_t *) { return U(toolObj); });
    tool.Get<15>(toolClass);

    globals.GetObj<7>(lotsObj);
    globals.Get<31>(cheats);
    objects.Get<37>(slot37);
    objects.Get<69>(slot69);
    gameState.GetObj<9>(currentLotObj);
    gameState.On<28, 1>([this](const uint32_t *a) {
        std::memcpy(reinterpret_cast<void *>(a[0]), &transition, sizeof transition);
        return 1u;
    });
    lots.On<18, 1>([this](const uint32_t *a) {
        Log("lots.Find(" + N(static_cast<int32_t>(a[0])) + ")");
        return U(ownLotObj);
    });
    lot.Get<32>(lotType);
    lot.Get<33>(ownerOfLot);

    // The behaviour constants of the ranks (0x157) and of the price levels (0x158).
    for (Obj *table : {&constants, &levels}) {
        table->faces[0x5b267c89] = table;
        watched.push_back(table);
    }
    constants.On<11, 1>([this](const uint32_t *a) {
        return 0x5a5a0000u | static_cast<uint16_t>(a[0] == 0x12 ? highestRank : 0x77);
    });
    levels.On<11, 1>([](const uint32_t *a) { // -15 to 45, in steps of ten
        return 0x5a5a0000u | static_cast<uint16_t>(static_cast<int32_t>(a[0]) * 10 - 15);
    });
    services.On<72, 3>([this](const uint32_t *a) {
        const auto *key = reinterpret_cast<const uint32_t *>(a[0]);
        Log("services.GetResource(" + X(key[0]) + "," + X(key[1]) + "," + X(key[2]) + "," + X(key[3]) + ")");
        if (key[2] == 0x157) return constants.Query(a[1], a[2]);
        if (key[2] == 0x158 && levelConstantsThere) return levels.Query(a[1], a[2]);
        Put(a[2], nullptr);
        return false;
    });
    tuningFloats = {{4, 250.0f}, {5, 1.5f}};
    cells.Set(0x10db010, 0u); // the price levels are not read yet

    controller.On<19, 1>([this](const uint32_t *a) {
        return a[0] < 2 ? 0x7e570000u | controllerAnswers[a[0]] : 0x6666u;
    });
    static uint32_t controllerId;
    controllerId = 0x321;
    controller.Get<47>(controllerId);
    controller.On<89, 0>([this](const uint32_t *) { return U(&controller.person); });

    portraitWidth = 32;
    // The clock: a tick is a millisecond.
    cells.Set(cRZStopwatch::kOverheadRva, 0u);
    cells.Set(cRZStopwatch::kOverheadRva + 4, 0u);
    cells.Set(cRZStopwatch::kScalesRva + 2 * 4, 0x3f800000u);
}

// ---- stand-ins -------------------------------------------------------------------------------------------------------

// The owner's rewards dialog: it is loaded, runs, and is asked for its window.
struct FakeRewards {
    void **vtable;
    int refs;
    uint8_t rest[cTSWinProcBusinessRewards::kSize - 8];

    static uint32_t __fastcall AddRef(FakeRewards *self) { return static_cast<uint32_t>(++self->refs); }
    static uint32_t __fastcall Release(FakeRewards *self)
    {
        if (--self->refs > 0) return static_cast<uint32_t>(self->refs);
        Log("rewards gone");
        ::operator delete(self, sizeof *self);
        return 0;
    }
    static bool __fastcall LoadDialog(void *, void *, int32_t neighborId)
    {
        return Log("rewards.LoadDialog(" + N(neighborId) + ")"), true;
    }
    static uint32_t __fastcall ShowModal(void *)
    {
        Log("rewards.ShowModal");
        gWorld->modal();
        return 1;
    }
    static void *__fastcall GetWindow(void *) { return &gManage->rewardsWindow; }
    static void *__fastcall Construct(void *memory)
    {
        static void *table[29] = {};
        table[1] = reinterpret_cast<void *>(&AddRef);
        table[2] = reinterpret_cast<void *>(&Release);
        table[26] = reinterpret_cast<void *>(&LoadDialog);
        table[27] = reinterpret_cast<void *>(&ShowModal);
        table[28] = reinterpret_cast<void *>(&GetWindow);
        auto *const self = static_cast<FakeRewards *>(memory);
        self->vtable = table;
        self->refs = 0;
        return memory;
    }
};
static_assert(sizeof(FakeRewards) == cTSWinProcBusinessRewards::kSize);

// The customers' popup, as its grid sees it: the +0x90 face, and the popup's own at +8.
struct FakePopup {
    uint32_t main[2];
    void **popup;
    uint8_t rest[0x90 - 12];
    void **face;
    int refs;

    static FakePopup &Of(void *self) { return *reinterpret_cast<FakePopup *>(static_cast<uint8_t *>(self) - 0x90); }
    static uint32_t __fastcall AddRef(void *self) { return static_cast<uint32_t>(++Of(self).refs); }
    static uint32_t __fastcall Release(void *self)
    {
        if (--Of(self).refs > 0) return static_cast<uint32_t>(Of(self).refs);
        Log("popup gone");
        ::operator delete(&Of(self), sizeof(FakePopup));
        return 0;
    }
    static void *__fastcall GetPopup(void *self) { return &Of(self).popup; }

    static bool __fastcall LoadWindow(void *) { return Log("popup.LoadWindow"), gManage->popupLoads; }
    static bool __fastcall DestroyWindow(void *) { return Log("popup.DestroyWindow"), true; }
    static void __fastcall Hide(void *) { Log("popup.Hide"); }
    static void __fastcall Show(void *) { Log("popup.Show"); }
    static void __fastcall SetAvoidRect(void *, void *, const int32_t *rect)
    {
        Log("popup.SetAvoidRect(" + N(rect[0]) + "," + N(rect[1]) + "," + N(rect[2]) + "," + N(rect[3]) + ")");
    }
    static void __fastcall RequestShow(void *, void *, void *window, uint32_t delay)
    {
        Log("popup.RequestShow(" + NameOf(U(window)) + "," + N(delay) + ")");
    }
    static void __fastcall SnapToAnchor(void *, void *, void *window) { Log("popup.SnapToAnchor(" + NameOf(U(window)) + ")"); }

    static void *__fastcall Construct(void *memory, void *, uint32_t script)
    {
        static void *face[] = {nullptr, reinterpret_cast<void *>(&AddRef), reinterpret_cast<void *>(&Release),
                               reinterpret_cast<void *>(&GetPopup)};
        static void *popup[21] = {};
        popup[3] = reinterpret_cast<void *>(&LoadWindow);
        popup[4] = reinterpret_cast<void *>(&DestroyWindow);
        popup[5] = reinterpret_cast<void *>(&Hide);
        popup[6] = reinterpret_cast<void *>(&Show);
        popup[10] = reinterpret_cast<void *>(&SetAvoidRect);
        popup[16] = reinterpret_cast<void *>(&RequestShow);
        popup[20] = reinterpret_cast<void *>(&SnapToAnchor);
        Log("popup made, script " + X(script));
        auto *const self = static_cast<FakePopup *>(memory);
        self->popup = popup;
        self->face = face;
        self->refs = 0;
        return memory;
    }
};
static_assert(sizeof(FakePopup) == cTSWinProcCustomerPopup::kSize && offsetof(FakePopup, face) == 0x90);

// The UI scripts of the thumbnails.
inline bool __cdecl StandLoadCell(uint32_t instance, cIGZUnknown *parent, cIGZWinProc *proc, cIGZScriptableControlSet **out,
                                  bool screenSized)
{
    Log("LoadUIScript(" + X(instance) + "," + NameOf(U(parent)) + "," + (out ? "out" : "null") + "," + N(screenSized) + ")");
    if (!gWorld->scriptsLoad) return false;
    Win *const window = gManage->MakeCell(reinterpret_cast<Obj *>(parent)->win, instance == kCustomerScript);
    window->proc = proc;
    CallSlot<bool>(proc, 6, window, nullptr);
    // An employee's thumbnail stays behind in the original (0x6f1f97), with what it holds.
    return gWorld->scriptsReport || instance == kEmployeeScript;
}

inline bool __cdecl StandGetLotBusinessInfo(cITSBusinessInfo **out, uint32_t lotNumber)
{
    Log("GetLotBusinessInfo(" + N(static_cast<int32_t>(lotNumber)) + ")");
    BusinessInfo *const info = gManage->hasInfo ? &gManage->info : nullptr;
    if (info) ++info->refs;
    *out = reinterpret_cast<cITSBusinessInfo *>(info);
    return info != nullptr;
}
inline float __cdecl StandWholesaleFactor() { return gManage->wholesale; }

inline int32_t __cdecl StandCounter(uint64_t *out)
{
    *out = gManage ? gManage->ticks : 1;
    return 1;
}
inline void StandOurCounter(uint64_t *out) { StandCounter(out); }

struct ManageStands : BusinessStands {
    shape::StandIn loadCell{0xb41b50, &LoadUIScript, &StandLoadCell};
    shape::StandIn lotInfo{0x54c930, &GetLotBusinessInfo, &StandGetLotBusinessInfo};
    shape::StandIn wholesale{0x54c810, &WholesaleFactor, &StandWholesaleFactor};
    shape::StandIn rewards{0x77c6b4, const_cast<uint8_t *>(&cTSWinProcBusinessRewards_Constructor), &FakeRewards::Construct};
    shape::StandIn popup{0x6f0bfe, const_cast<uint8_t *>(&cTSWinProcCustomerPopup_Constructor), &FakePopup::Construct};
    shape::CodePatch counter{0x1c95c4, shape::CodeOf(&StandCounter)};
    ManageStands() { cRZStopwatch::sPerformanceCounterOverride = &StandOurCounter; }
    ~ManageStands() { cRZStopwatch::sPerformanceCounterOverride = nullptr; }
};

} // namespace vacdlg
