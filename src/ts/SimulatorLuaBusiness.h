#pragma once
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSBusinessInfo.h"
#include "ts/cTSLuaBinding.h"

#include <cstddef>
#include <cstdint>

// The business of a lot as a simulator script can hold it: `BusinessInfo.new(lot)`, and from that its customers, its employees and its
// profit and loss by period. See SimulatorLuaPeople.h for how a script uses such a class; the names it calls the methods by are in
// cTSSimulatorLuaCommands.cpp. Every setter marks the business as changed. RVAs are 1.18.0.187.
namespace nTSSimulatorLua {

// Constructor function 0x55fbf0. People are named by their neighbour ids.
class cTSLuaBusinessInfo : public nTSLua::cTSLuaObject {
public:
    class cTSLuaCustomerData;
    class cTSLuaEmployeeData;
    class cTSLuaProfitandLossData;

    static constexpr char kClassName[] = "BusinessInfo";
    static constexpr uint32_t kOriginalVTable = 0xdd65e8;

    ~cTSLuaBusinessInfo() noexcept override {} // deleting destructor 0x55e190

    // cTSLuaObject.
    bool Init(lua_State *state) override;                                     // 0x56a3d0: lot
    bool Shutdown(lua_State *) override { mBusiness = nullptr; return true; } // folded 0x572920

    int GetRank(lua_State *state);                // 0x567340
    int SetRank(lua_State *state);                // 0x5719b0: rank
    int GetHighestRank(lua_State *state);         // 0x562e40
    int SetHighestRank(lua_State *state);         // 0x570940: rank
    int GetRemoteIncomeDecay(lua_State *state);   // 0x567380
    int SetRemoteIncomeDecay(lua_State *state);   // 0x5719f0: decay
    int GetWholesaleMultiplier(lua_State *state); // 0x569b60
    int SetWholesaleMultiplier(lua_State *state); // 0x5725c0: factor
    int GetFlags(lua_State *state);               // 0x561520
    int SetFlags(lua_State *state);               // 0x570720: flags

    int GetCurrentProfitAndLoss(lua_State *state); // 0x562020: a ProfitAndLossData
    int GetAllProfitAndLoss(lua_State *state);     // 0x5612e0: {ProfitAndLossData, ...}
    int GetTotalProfit(lua_State *state);          // 0x569250
    int GetTotals(lua_State *state);               // 0x569290: profit, income, expenses, hours

    int GetAllCustomers(lua_State *state); // 0x561020: {[neighbour id] = CustomerData, ...}
    int GetCustomerIds(lua_State *state);  // 0x5622d0: {neighbour id, ...}
    int GetCustomer(lua_State *state);     // 0x562200: neighbour id; a CustomerData
    int IsCustomer(lua_State *state);      // 0x56b360: neighbour id
    int AddCustomer(lua_State *state);     // 0x55eaa0: neighbour id; the CustomerData, new or not
    int RemoveCustomer(lua_State *state);  // 0x56fcc0: neighbour id; whether it was one

    int GetAllEmployees(lua_State *state); // 0x561180: {[neighbour id] = EmployeeData, ...}
    int GetEmployeeIds(lua_State *state);  // 0x562740: {neighbour id, ...}
    int GetEmployee(lua_State *state);     // 0x562670: neighbour id; an EmployeeData
    int IsEmployee(lua_State *state);      // 0x56b460: neighbour id
    int AddEmployee(lua_State *state);     // 0x55eb60: neighbour id; the EmployeeData, new or not
    int RemoveEmployee(lua_State *state);  // 0x56fd00: neighbour id; whether it was one

private:
    int PushSummary(lua_State *state, int32_t BusinessSummary::*field) const;
    int StoreSummary(lua_State *state, int32_t BusinessSummary::*field);

    cRZAutoRefCount<cITSBusinessInfo> mBusiness; // +8
};
static_assert(sizeof(cTSLuaBusinessInfo) == 0xc);

// What a business knows of a customer. Only a BusinessInfo makes one.
class cTSLuaBusinessInfo::cTSLuaCustomerData : public nTSLua::cTSLuaObject {
public:
    static constexpr char kClassName[] = "CustomerData";
    static constexpr uint32_t kOriginalVTable = 0xdd6580;

    cTSLuaCustomerData(cITSBusinessInfo *business, BusinessRecord *customer, int32_t id) : mBusiness(business), mCustomer(customer), mId(id) {}
    ~cTSLuaCustomerData() noexcept override {} // deleting destructor 0x55e200

    static int __cdecl RefuseNew(lua_State *state); // the constructor function 0x55fc70: a script error

    // cTSLuaObject.
    bool Init(lua_State *) override { return true; } // folded 0x148260
    bool Shutdown(lua_State *) override              // folded 0x572940
    {
        mCustomer = nullptr;
        mBusiness = nullptr;
        return true;
    }
    const char *UnidentifiedSlot10() override { return kClassName; } // 0x5731c0

    int GetId(lua_State *state);             // 0x562ec0
    int GetLoyalty(lua_State *state);        // 0x564060
    int SetLoyalty(lua_State *state);        // 0x570c70: loyalty
    int GetLoyaltyStars(lua_State *state);   // 0x5640b0
    int SetLoyaltyStars(lua_State *state);   // 0x570cd0: stars
    // The last ten objects (by GUID) and services (by id) the customer used: by index from 0, or all from the last one back.
    int SetUsedObjectGuid(lua_State *state); // 0x572300: index, GUID
    int GetUsedObjectGuid(lua_State *state); // 0x569380: index
    int AddUsedObjectGuid(lua_State *state); // 0x55efb0: GUID
    int GetUsedObjectGuids(lua_State *state); // 0x56ff40: {GUID, ...}
    int SetUsedServiceId(lua_State *state);  // 0x572390: index, id
    int GetUsedServiceId(lua_State *state);  // 0x569400: index
    int AddUsedServiceId(lua_State *state);  // 0x55f020: id
    int GetUsedServiceIds(lua_State *state); // 0x570010: {id, ...}

private:
    using UsedList = int32_t[BusinessRecord::kUsedCount];

    // The customer; a script error when it is not one any more.
    BusinessRecord &Customer(cIGZLua5Thread *thread);
    int PushUsed(lua_State *state, const UsedList &used, int32_t next) const;
    void AddUsed(UsedList &used, int32_t &next, int32_t value);

    cRZAutoRefCount<cITSBusinessInfo> mBusiness; // +0x08
    BusinessRecord *mCustomer;                   // +0x0c: the business's
    int32_t mId;                                 // +0x10
};
static_assert(sizeof(cTSLuaBusinessInfo::cTSLuaCustomerData) == 0x14);

// What a business knows of an employee. Only a BusinessInfo makes one.
class cTSLuaBusinessInfo::cTSLuaEmployeeData : public nTSLua::cTSLuaObject {
public:
    static constexpr char kClassName[] = "EmployeeData";
    static constexpr uint32_t kOriginalVTable = 0xdd65b4;

    cTSLuaEmployeeData(cITSBusinessInfo *business, BusinessPair *employee, int32_t id) : mBusiness(business), mEmployee(employee), mId(id) {}
    ~cTSLuaEmployeeData() noexcept override {} // deleting destructor 0x55e270

    static int __cdecl RefuseNew(lua_State *state); // the constructor function 0x55fc90: a script error

    // cTSLuaObject.
    bool Init(lua_State *) override { return true; } // folded 0x148260
    bool Shutdown(lua_State *) override              // folded 0x572940
    {
        mEmployee = nullptr;
        mBusiness = nullptr;
        return true;
    }
    const char *UnidentifiedSlot10() override { return kClassName; } // 0x5731d0

    int GetId(lua_State *state);        // 0x562f10
    int GetWageLevel(lua_State *state); // 0x5696a0
    int SetWageLevel(lua_State *state); // 0x572560: level
    int GetFairWage(lua_State *state);  // 0x562850
    int SetFairWage(lua_State *state);  // 0x570850: wage

private:
    // The employee; a script error when it is not one any more.
    BusinessPair &Employee(cIGZLua5Thread *thread);

    cRZAutoRefCount<cITSBusinessInfo> mBusiness; // +0x08
    BusinessPair *mEmployee;                     // +0x0c: the business's
    int32_t mId;                                 // +0x10
};
static_assert(sizeof(cTSLuaBusinessInfo::cTSLuaEmployeeData) == 0x14);

// The income and expenses of one period, by category. Only a BusinessInfo makes one, and it is good for as long as the business keeps
// that period: nothing tells when it is gone.
class cTSLuaBusinessInfo::cTSLuaProfitandLossData : public nTSLua::cTSLuaObject {
public:
    static constexpr char kClassName[] = "ProfitAndLossData";
    static constexpr uint32_t kOriginalVTable = 0xdd654c;

    cTSLuaProfitandLossData(BusinessDayEntry *period, cITSBusinessInfo *business) : mPeriod(period), mBusiness(business) {}
    ~cTSLuaProfitandLossData() noexcept override {} // deleting destructor 0x55e8c0

    static int __cdecl RefuseNew(lua_State *state); // the constructor function 0x560310: a script error

    // cTSLuaObject.
    bool Init(lua_State *) override { return true; } // folded 0x148260
    bool Shutdown(lua_State *) override              // 0x5729f0
    {
        mPeriod = nullptr;
        mBusiness = nullptr;
        return true;
    }
    const char *UnidentifiedSlot10() override { return kClassName; } // 0x5731f0

    int GetHoursInPeriod(lua_State *state); // 0x562e80
    int SetHoursInPeriod(lua_State *state); // 0x570980: hours
    int GetAmount(lua_State *state);        // 0x569650: category
    int SetAmount(lua_State *state);        // 0x572510: category, amount
    int SpendAmount(lua_State *state);      // 0x572a20: category, amount
    int RefundAmount(lua_State *state);     // 0x56d1c0: category, amount
    int GetTotalIncome(lua_State *state);   // 0x569210
    int GetTotalExpenses(lua_State *state); // 0x5691d0

private:
    BusinessDayEntry *mPeriod;                   // +0x08: the business's
    cRZAutoRefCount<cITSBusinessInfo> mBusiness; // +0x0c
};
static_assert(sizeof(cTSLuaBusinessInfo::cTSLuaProfitandLossData) == 0x10);

} // namespace nTSSimulatorLua
