// Differential tests for the business of a lot as a simulator script can hold it (src/ts/SimulatorLuaBusiness.cpp). How the two sides run
// and what the fakes answer: ts_simulator_lua_town.h. A function is called as a script calls it, by the name the library gives it. The
// business is a real one (cTSBusinessInfo, tested by ts_business_info.cpp) on both sides, its reports of income and expenses are fakes; what
// a script leaves in it is logged after each script.
//
// Narrowings: what is not compared, or not run (each is also in the rows' notes, db/status/SimulatorLuaBusinessInventory.jsonl):
// - the methods of CustomerData and EmployeeData but getId: not run for one who was removed and then added again: they ask whether there is
//   one with the id and then use the record the instance was made with, which is freed (0x564089, 0x5640d9, 0x5693d2, 0x569452, 0x56ff8a,
//   0x57005a, 0x570ca9, 0x570d09, 0x57236d, 0x5723fd, 0x55efe9, 0x55f059; 0x56287c, 0x5696cc, 0x57088c, 0x57259c; DEVIATION(ub-fix)): only
//   ours is, by RemovedAndAddedAgain;
// - ProfitAndLossData: not run for a period the business has dropped, which neither side can tell (0x562e92 reads through the period).
//
// Functions under test (0x56d210 gives the methods their names in Lua):
// - cTSLuaBusinessInfo: the deleting destructor 0x55e190, AddCustomer 0x55eaa0, AddEmployee 0x55eb60, new 0x55fbf0, GetAllCustomers 0x561020,
//   GetAllEmployees 0x561180, GetAllProfitAndLoss 0x5612e0, GetFlags 0x561520, GetCurrentProfitAndLoss 0x562020, GetCustomer 0x562200,
//   GetCustomerIds 0x5622d0, GetEmployee 0x562670, GetEmployeeIds 0x562740, GetHighestRank 0x562e40, GetRank 0x567340,
//   GetRemoteIncomeDecay 0x567380, GetTotalProfit 0x569250, GetTotals 0x569290, GetWholesaleMultiplier 0x569b60, Init 0x56a3d0,
//   IsCustomer 0x56b360, IsEmployee 0x56b460, RemoveCustomer 0x56fcc0, RemoveEmployee 0x56fd00, SetFlags 0x570720, SetHighestRank 0x570940,
//   SetRank 0x5719b0, SetRemoteIncomeDecay 0x5719f0, SetWholesaleMultiplier 0x5725c0
// - cTSLuaCustomerData: the deleting destructor 0x55e200, AddUsedObjectGuid 0x55efb0, AddUsedServiceId 0x55f020, RefuseNew 0x55fc70,
//   GetId 0x562ec0, GetLoyalty 0x564060, GetLoyaltyStars 0x5640b0, GetUsedObjectGuid 0x569380, GetUsedServiceId 0x569400,
//   GetUsedObjectGuids 0x56ff40, GetUsedServiceIds 0x570010, SetLoyalty 0x570c70, SetLoyaltyStars 0x570cd0, SetUsedObjectGuid 0x572300,
//   SetUsedServiceId 0x572390, UnidentifiedSlot10 0x5731c0
// - cTSLuaEmployeeData: the deleting destructor 0x55e270, RefuseNew 0x55fc90, GetFairWage 0x562850, GetId 0x562f10, GetWageLevel 0x5696a0,
//   SetFairWage 0x570850, SetWageLevel 0x572560, UnidentifiedSlot10 0x5731d0
// - cTSLuaProfitandLossData: the deleting destructor 0x55e8c0, RefuseNew 0x560310, GetHoursInPeriod 0x562e80, GetTotalExpenses 0x5691d0,
//   GetTotalIncome 0x569210, GetAmount 0x569650, RefundAmount 0x56d1c0, SetHoursInPeriod 0x570980, SetAmount 0x572510, Shutdown 0x5729f0,
//   SpendAmount 0x572a20, UnidentifiedSlot10 0x5731f0
#include "ts_simulator_lua_town.h"

#include "ts/cTSBusinessInfo.h"

namespace {

using namespace luatown;

const vtpair::Entry kBusinessPairs[] = {
    {"cTSLuaBusinessInfo", nTSSimulatorLua::cTSLuaBusinessInfo::kOriginalVTable, &OwnTable<nTSSimulatorLua::cTSLuaBusinessInfo>},
    {"cTSLuaCustomerData", nTSSimulatorLua::cTSLuaBusinessInfo::cTSLuaCustomerData::kOriginalVTable,
     [] {
         static const nTSSimulatorLua::cTSLuaBusinessInfo::cTSLuaCustomerData object(nullptr, nullptr, 0);
         return TableOf(&object);
     }},
    {"cTSLuaEmployeeData", nTSSimulatorLua::cTSLuaBusinessInfo::cTSLuaEmployeeData::kOriginalVTable,
     [] {
         static const nTSSimulatorLua::cTSLuaBusinessInfo::cTSLuaEmployeeData object(nullptr, nullptr, 0);
         return TableOf(&object);
     }},
    {"cTSLuaProfitandLossData", nTSSimulatorLua::cTSLuaBusinessInfo::cTSLuaProfitandLossData::kOriginalVTable,
     [] {
         static const nTSSimulatorLua::cTSLuaBusinessInfo::cTSLuaProfitandLossData object(nullptr, nullptr);
         return TableOf(&object);
     }},
};
const vtpair::Registrar kBusinessRegistrar{kBusinessPairs, std::size(kBusinessPairs)};

// The income and expenses of a period: an amount above 0 is income, one below an expense.
struct Report final : nTSBusiness::cIExpenseReport {
    int number = 0;
    uint32_t count = 0;
    std::map<uint32_t, int32_t> amounts;

    int32_t Total(int sign) const
    {
        int32_t total = 0;
        for (const auto &[category, amount] : amounts)
            if (amount * sign > 0) total += amount * sign;
        return total;
    }
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++count; }
    uint32_t Release() override
    {
        const uint32_t left = --count;
        if (left == 0) delete this;
        return left;
    }
    void Add(uint32_t category, int32_t amount) override { Log("report %d: %x += %d", number, category, amount), amounts[category] += amount; }
    int32_t Get(uint32_t category) override { return Log("report %d: %x?", number, category), amounts.count(category) ? amounts[category] : -7; }
    void Set(uint32_t category, int32_t amount) override { Log("report %d: %x = %d", number, category, amount), amounts[category] = amount; }
    void Clear() override { amounts.clear(); }
    cITSExpenseReport *CopyFrom(cITSExpenseReport *) override { return this; }
    int32_t GetIncome() override { return Total(1); }
    int32_t GetExpense() override { return Total(-1); }
    bool IsEmpty() override { return false; }
    int32_t GetMetric(uint32_t metric) override { return metric == 0 ? Total(1) : metric == 1 ? Total(-1) : Total(1) - Total(-1) + 100000; }
    int32_t GetMinMetric(uint32_t) override { return 0; }
    int32_t GetMaxMetric(uint32_t) override { return 0; }
    void Merge(cIExpenseReport &) override {}
    void Merge(cIExpenseReport *) override {}
};

struct ReportCom : Com {
    int made = 0;
    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **out) override
    {
        if (classId != nTSBusiness::cIExpenseReport::kClassId) return Com::GetClassObject(classId, iid, out);
        auto *const report = new Report;
        report->number = ++made;
        report->AddRef();
        *out = static_cast<nTSBusiness::cIExpenseReport *>(report);
        return 1;
    }
};

// The persist context of the businesses.
struct Businesses : FakeObject {
    Businesses();
    std::map<uint32_t, cRZAutoRefCount<cITSBusinessInfo>> byLot;
};
Businesses::Businesses() : FakeObject(nullptr)
{
    static const SlotTable<17> slots{On(3, [](Businesses *self, const PersistKey *key, uint32_t iid, void **out) {
        Log("business %x %x %x %x as %x", key->mWords[0], key->mWords[1], key->mWords[2], key->mWords[3], iid);
        const auto found = self->byLot.find(key->mWords[2]);
        if (found == self->byLot.end()) return Junk8(false);
        found->second->AddRef();
        *out = found->second.Get();
        return Junk8(true);
    })};
    table = slots.slots;
}

// A town with one lot, 10, that has a business, and one, -11, that has none.
class BusinessTown {
public:
    explicit BusinessTown(difftest::Context &ctx) : town(ctx)
    {
        gCom = &com;
        Hood &hood = town.AddHood(nullptr);
        town.AddLot(hood, 10).persist.group = 0xa1;
        town.AddLot(hood, -11).persist.group = 0xa2;
        businesses.byLot[10] = business = cTSBusinessInfo::Create();
        town.businesses = businesses.As<cITSPersistContext>();
    }
    // Runs a script, and logs what it left in the business.
    void Run(ScriptRunner &scripts, const char *script)
    {
        business->SetDirty(false);
        scripts.Run(script);
        const difftest::NotCounted quiet;
        const BusinessSummary &summary = *business->GetSummaryMutable();
        Log("dirty %d; %d %d %d %a %x", business->IsDirty(), summary.mRank, summary.mHighestRank, summary.mRemoteIncomeDecay, summary.mWholesaleMultiplier, summary.mFlags);
        for (int id = -40; id < 100; ++id) {
            if (const BusinessRecord *const customer = business->FindRecordMutable(int16_t(id))) {
                std::string used;
                for (const int32_t guid : customer->mUsedObjectGuids) used += " " + std::to_string(guid);
                used += " |";
                for (const int32_t service : customer->mUsedServiceIds) used += " " + std::to_string(service);
                Log("customer %d: %d %d;%s; next %d %d", id, customer->mLoyalty, customer->mLoyaltyStars, used.c_str(), customer->mNextObjectGuid, customer->mNextServiceId);
            }
            if (const BusinessPair *const employee = business->FindPairMutable(int16_t(id))) Log("employee %d: %d %d", id, employee->mWageLevel, employee->mFairWage);
        }
    }
    void LogReferences() const { Log("the business is held %u times", business->GetRefCount()); }

    ReportCom com;
    Town town;
    cITSBusinessInfo *business = nullptr;

private:
    Businesses businesses;
};

DIFF_TEST(SimulatorLua_BusinessInfo, 0x56a3d0)
{
    World world(ctx);
    Compare(world, "business", [&](World &) {
        BusinessTown places(ctx);
        {
            ScriptRunner scripts(places.town);
            const auto run = [&](const char *script) { places.Run(scripts, script); };
            run("b = BusinessInfo.new(10) log(describe(b))");
            run("BusinessInfo.new(-11)"); // has no business
            run("BusinessInfo.new(99)");  // no lot
            run("log(b:getRank(), b:getHighestRank(), b:getRemoteIncomeDecay(), b:getWholesaleMultiplier(), b:getBusinessFlags())");
            run("log(b:setRank(3.9))");
            run("log(b:setHighestRank(-8))");
            run("log(b:setRemoteIncomeDecay(70000))");
            run("log(b:setWholesaleMultiplier(0.1))");
            run("log(b:setBusinessFlags(-2))");
            run("log(b:getRank(), b:getHighestRank(), b:getRemoteIncomeDecay(), b:getWholesaleMultiplier(), b:getBusinessFlags())");
            run("log(getmetatable(b) ~= nil, b:isCustomer(4), b:isEmployee(4))");
            run("shutdown(b)");
            places.LogReferences();
            places.town.businesses = nullptr;
            run("BusinessInfo.new(10)");
        }
        places.LogReferences();
    });
}

DIFF_TEST(SimulatorLua_BusinessCustomers, 0x55eaa0)
{
    World world(ctx);
    Compare(world, "customers", [&](World &) {
        BusinessTown places(ctx);
        {
            ScriptRunner scripts(places.town);
            const auto run = [&](const char *script) { places.Run(scripts, script); };
            run("b = BusinessInfo.new(10) show(b:getCustomerIds()) show(b:getAllCustomerData())");
            run("c = b:addCustomer(65540) log(c:getId(), c:getLoyalty(), c:getLoyaltyStars())"); // neighbour 4
            run("log(describe(c, 20))");
            run("log(b:isCustomer(4), b:isCustomer(65540), b:isCustomer(5), b:isEmployee(4))");
            run("log(c:setLoyalty(-70000))");
            run("log(c:setLoyaltyStars(5.5), c:getLoyalty(), c:getLoyaltyStars())");
            run("d = b:addCustomer(4) log(d:getId(), d:getLoyalty())"); // the same one
            run("e = b:addCustomer(-3) b:addCustomer(9):setLoyalty(90) log(e:getId())");
            run("log(b:getCustomerDataById(9):getLoyalty(), b:getCustomerDataById(65540):getId())");
            run("b:getCustomerDataById(5)");
            run("b:getCustomerDataById(65541)");
            run("show(b:getCustomerIds()) for id, data in b:getAllCustomerData() do log(id, data:getId(), data:getLoyalty()) end");
            // What it used.
            run("log(c.kNumUsedObjectGUIDs, c.kNumUsedServiceIds) show(c:returnUsedObjectGUIDs()) show(c:returnUsedServiceIds())");
            run("log(c:setUsedObjectGUID(0, 100), c:setUsedObjectGUID(9, -109))");
            run("log(c:setUsedServiceId(0, 200), c:setUsedServiceId(9, -209))");
            run("log(c:getUsedObjectGUID(0), c:getUsedObjectGUID(9), c:getUsedObjectGUID(5), c:getUsedServiceId(0), c:getUsedServiceId(9), c:getUsedServiceId(5))");
            for (const char *const call : {"setUsedObjectGUID(-1, 1)", "setUsedObjectGUID(10, 1)", "getUsedObjectGUID(-1)", "getUsedObjectGUID(10)", "setUsedServiceId(-1, 1)",
                                           "setUsedServiceId(10, 1)", "getUsedServiceId(-1)", "getUsedServiceId(10)"})
                run((std::string("c:") + call).c_str());
            run("log(c:addUsedObjectGUID(301))");
            run("log(c:addUsedServiceId(401))");
            run("show(c:returnUsedObjectGUIDs()) show(c:returnUsedServiceIds())");
            run("for i = 2, 10 do c:addUsedObjectGUID(300 + i) end for i = 2, 12 do c:addUsedServiceId(400 + i) end");
            run("show(c:returnUsedObjectGUIDs()) show(c:returnUsedServiceIds())");
            // One who is gone.
            run("log(b:removeCustomer(65540), b:removeCustomer(4), b:isCustomer(4))");
            for (const char *const call : {"getId()", "getLoyalty()", "setLoyalty(1)", "getLoyaltyStars()", "setLoyaltyStars(1)", "setUsedObjectGUID(0, 1)", "getUsedObjectGUID(0)",
                                           "getUsedObjectGUID(10)", "setUsedServiceId(0, 1)", "getUsedServiceId(0)", "addUsedObjectGUID(1)", "returnUsedObjectGUIDs()",
                                           "addUsedServiceId(1)", "returnUsedServiceIds()"})
                run((std::string("c:") + call).c_str());
            run("b:addCustomer(4) log(c:getId())"); // (the id is its own)
            run("CustomerData.new(1)");
            run("shutdown(e)");
            places.LogReferences();
        }
        places.LogReferences();
    });
}

DIFF_TEST(SimulatorLua_BusinessEmployees, 0x55eb60)
{
    World world(ctx);
    Compare(world, "employees", [&](World &) {
        BusinessTown places(ctx);
        {
            ScriptRunner scripts(places.town);
            const auto run = [&](const char *script) { places.Run(scripts, script); };
            run("b = BusinessInfo.new(10) show(b:getEmployeeIds()) show(b:getAllEmployeeData())");
            run("e = b:addEmployee(65540) log(e:getId(), e:getWageLevel(), e:getFairWage())"); // neighbour 4
            run("log(describe(e, 20))");
            run("log(b:isEmployee(4), b:isEmployee(65540), b:isEmployee(5), b:isCustomer(4))");
            run("log(e:setWageLevel(-6.5))");
            run("log(e:setFairWage(70000), e:getWageLevel(), e:getFairWage())");
            run("log(b:addEmployee(4):getFairWage()) f = b:addEmployee(-3) b:addEmployee(9):setWageLevel(90) log(f:getId())");
            run("log(b:getEmployeeDataById(9):getWageLevel(), b:getEmployeeDataById(65540):getId())");
            run("b:getEmployeeDataById(5)");
            run("b:getEmployeeDataById(65541)");
            run("show(b:getEmployeeIds()) for id, data in b:getAllEmployeeData() do log(id, data:getId(), data:getWageLevel()) end");
            run("log(b:removeEmployee(65540), b:removeEmployee(4), b:isEmployee(4))");
            for (const char *const call : {"getId()", "getWageLevel()", "setWageLevel(1)", "getFairWage()", "setFairWage(1)"})
                run((std::string("e:") + call).c_str());
            run("b:addEmployee(4) log(e:getId())"); // (the id is its own)
            run("EmployeeData.new(1)");
            run("shutdown(f)");
            places.LogReferences();
        }
        places.LogReferences();
    });
}

DIFF_TEST(SimulatorLua_BusinessProfitAndLoss, 0x562020)
{
    World world(ctx);
    Compare(world, "profit and loss", [&](World &) {
        BusinessTown places(ctx);
        cITSBusinessInfo *const business = places.business;
        business->StartNewDay();
        business->StartNewDay();
        const auto today = static_cast<Report *>(business->GetDayMutable(0)->mReport.Get());
        today->amounts = {{1, 50}, {2, -20}, {0x80000003, 7}};
        static_cast<Report *>(business->GetDayMutable(2)->mReport.Get())->amounts = {{1, 1000}, {5, -3000}};
        business->GetDayMutable(0)->mDaySpan = 5;
        business->GetDayMutable(1)->mDaySpan = 24;
        business->GetDayMutable(2)->mDaySpan = 0x80000000;
        {
            ScriptRunner scripts(places.town);
            const auto run = [&](const char *script) { places.Run(scripts, script); };
            run("b = BusinessInfo.new(10) log(b:getTotalProfit()) log(b:getTotals())");
            run("p = b:getCurrentPnLData() log(describe(p, 16))");
            run("log(p:getHoursInPeriod(), p:getTotalIncome(), p:getTotalExpenses())");
            run("log(p:getAmount(1), p:getAmount(2), p:getAmount(-2147483645), p:getAmount(9))");
            run("log(p:setAmount(9, -90))");
            run("log(p:spendAmount(1, 8))");
            run("log(p:refundAmount(1, 3), p:refundAmount(2, -4))");
            run("log(p:setHoursInPeriod(-6), p:getHoursInPeriod())");
            run("for i, data in b:getAllPnLData() do log(i, data:getHoursInPeriod(), data:getTotalIncome(), data:getTotalExpenses()) end");
            run("log(b:getTotals())");
            run("ProfitAndLossData.new(1)");
            run("shutdown(p)");
            places.LogReferences();
        }
        places.LogReferences();
    });
}

// Ours alone: a customer or employee who was removed and added again is the new one (the original uses the freed record).
DIFF_TEST(SimulatorLua_RemovedAndAddedAgain, 0x562ec0)
{
    World world(ctx);
    world.Begin(Side::Ours);
    {
        BusinessTown places(ctx);
        ScriptRunner scripts(places.town);
        places.Run(scripts, "b = BusinessInfo.new(10) c = b:addCustomer(4) c:setLoyalty(5) b:removeCustomer(4) b:addCustomer(4):setLoyalty(6) log(c:getLoyalty())");
        places.Run(scripts, "e = b:addEmployee(7) e:setFairWage(8) b:removeEmployee(7) b:addEmployee(7):setFairWage(9) log(e:getFairWage())");
    }
    ++ctx.cases;
    for (const char *const line : {"log [6]", "log [9]"})
        if (std::find(gLog.begin(), gLog.end(), line) == gLog.end()) ctx.Fail("no '%s' of one added again", line);
}

} // namespace
