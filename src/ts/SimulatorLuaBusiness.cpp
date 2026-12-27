#include "ts/SimulatorLuaBusiness.h"

#include "game/vtable.h" // As: views what the globals give as the hand-written interfaces
#include "gz/cGZLua5Internals.h" // ThreadOf
#include "ts/SimulatorLuaHelpers.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSPersistContext.h"
#include "ts/cTSGameStateController.h" // kBusinessPersistContextId
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSSimulator.h" // MakeBusinessInfoKey

using nGZLua5::ThreadOf;

namespace nTSSimulatorLua {

namespace {

// cITSBusinessInfo::GetSumMetric.
constexpr uint32_t kIncome = 0;
constexpr uint32_t kExpenses = 1;
constexpr uint32_t kProfit = 2;

const char kNoSuchCustomer[] = "No customer data found for %d!";
const char kNoSuchEmployee[] = "No employee data found for %d!";
const char kCustomerGone[] = "Customer data for neighbor %d is no longer valid!";
const char kEmployeeGone[] = "EmployeeData data for neighbor %d is no longer valid!";
const char kBadObjectIndex[] = "Index %d out of range [0-%d] for used object GUID.";
const char kBadServiceIndex[] = "Index %d out of range [0-%d] for used service id.";

int PushCustomer(lua_State *state, cITSBusinessInfo *business, BusinessRecord *customer, int32_t id)
{
    using CustomerData = cTSLuaBusinessInfo::cTSLuaCustomerData;
    return nTSLua::PushNewObject(new CustomerData(business, customer, id), CustomerData::kClassName, state);
}

int PushEmployee(lua_State *state, cITSBusinessInfo *business, BusinessPair *employee, int32_t id)
{
    using EmployeeData = cTSLuaBusinessInfo::cTSLuaEmployeeData;
    return nTSLua::PushNewObject(new EmployeeData(business, employee, id), EmployeeData::kClassName, state);
}

int PushProfitAndLoss(lua_State *state, cITSBusinessInfo *business, BusinessDayEntry *period)
{
    using ProfitAndLossData = cTSLuaBusinessInfo::cTSLuaProfitandLossData;
    return nTSLua::PushNewObject(new ProfitAndLossData(period, business), ProfitAndLossData::kClassName, state);
}

int PushIds(lua_State *state, cITSBusinessInfo *business, void (cITSBusinessInfo::*get)(BusinessPersonIdVector *))
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    BusinessPersonIdVector ids;
    (business->*get)(&ids);
    int32_t key = 0;
    for (const int16_t id : ids) SetNumber(thread, table, ++key, id);
    return 1;
}

// An index into a customer's list of what it used; a script error when it is none.
int32_t CheckedUsedIndex(cIGZLua5Thread *thread, int32_t index, const char *format)
{
    LuaAssert(thread, index >= 0 && index < BusinessRecord::kUsedCount, format, index, BusinessRecord::kUsedCount);
    return index;
}

} // namespace

bool cTSLuaBusinessInfo::Init(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t lotId = thread->ToUnsigned(1);
    auto *const lot = static_cast<cITSLotInfo *>(NeighborhoodGroup()->QueryByKey(static_cast<int32_t>(lotId)));
    LuaAssert(thread, lot != nullptr, kNoSuchLot, lotId);
    const PersistKey key = MakeBusinessInfoKey(As<ifaces::cITSLotInfo>(lot));
    cITSPersistContext *const context = GameState()->GetPersistContext(cTSGameStateController::kBusinessPersistContextId);
    LuaAssert(thread, context != nullptr, "Persist context does not exist. Contact an SE.");
    context->GetResource(&key, cITSBusinessInfo::kInterfaceId, mBusiness.AsPPVoid());
    LuaAssert(thread, static_cast<bool>(mBusiness), "BusinessInfo does not exist for this lot: %d. You need to create it.", lotId);
    return true;
}

int cTSLuaBusinessInfo::PushSummary(lua_State *state, int32_t BusinessSummary::*field) const
{
    ThreadOf(state)->PushNumber(mBusiness->GetSummaryMutable()->*field);
    return 1;
}

int cTSLuaBusinessInfo::StoreSummary(lua_State *state, int32_t BusinessSummary::*field)
{
    const int32_t value = ThreadOf(state)->ToInteger(1);
    mBusiness->GetSummaryMutable()->*field = value;
    mBusiness->SetDirty(true);
    return 0;
}

int cTSLuaBusinessInfo::GetRank(lua_State *state) { return PushSummary(state, &BusinessSummary::mRank); }

int cTSLuaBusinessInfo::SetRank(lua_State *state) { return StoreSummary(state, &BusinessSummary::mRank); }

int cTSLuaBusinessInfo::GetHighestRank(lua_State *state) { return PushSummary(state, &BusinessSummary::mHighestRank); }

int cTSLuaBusinessInfo::SetHighestRank(lua_State *state) { return StoreSummary(state, &BusinessSummary::mHighestRank); }

int cTSLuaBusinessInfo::GetRemoteIncomeDecay(lua_State *state) { return PushSummary(state, &BusinessSummary::mRemoteIncomeDecay); }

int cTSLuaBusinessInfo::SetRemoteIncomeDecay(lua_State *state) { return StoreSummary(state, &BusinessSummary::mRemoteIncomeDecay); }

int cTSLuaBusinessInfo::GetWholesaleMultiplier(lua_State *state)
{
    ThreadOf(state)->PushNumber(mBusiness->GetSummaryMutable()->mWholesaleMultiplier);
    return 1;
}

int cTSLuaBusinessInfo::SetWholesaleMultiplier(lua_State *state)
{
    const auto factor = static_cast<float>(ThreadOf(state)->ToNumber(1));
    mBusiness->GetSummaryMutable()->mWholesaleMultiplier = factor;
    mBusiness->SetDirty(true);
    return 0;
}

int cTSLuaBusinessInfo::GetFlags(lua_State *state)
{
    ThreadOf(state)->PushNumber(mBusiness->GetSummaryMutable()->mFlags);
    return 1;
}

int cTSLuaBusinessInfo::SetFlags(lua_State *state)
{
    const int32_t flags = ThreadOf(state)->ToInteger(1);
    mBusiness->GetSummaryMutable()->mFlags = static_cast<uint32_t>(flags);
    mBusiness->SetDirty(true);
    return 0;
}

int cTSLuaBusinessInfo::GetCurrentProfitAndLoss(lua_State *state)
{
    return PushProfitAndLoss(state, mBusiness.Get(), mBusiness->GetCurrentDay());
}

int cTSLuaBusinessInfo::GetAllProfitAndLoss(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    const auto count = static_cast<int32_t>(mBusiness->GetDayCount());
    for (int32_t i = 0; i < count; ++i) {
        thread->PushNumber(i + 1);
        PushProfitAndLoss(state, mBusiness.Get(), mBusiness->GetDayMutable(i));
        thread->RawSet(table);
    }
    return 1;
}

int cTSLuaBusinessInfo::GetTotalProfit(lua_State *state)
{
    ThreadOf(state)->PushNumber(mBusiness->GetSumMetric(kProfit, cTSBusinessInfo::kAllDays));
    return 1;
}

int cTSLuaBusinessInfo::GetTotals(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const auto hours = static_cast<int32_t>(mBusiness->GetTotalDays(cTSBusinessInfo::kAllDays));
    const int32_t income = mBusiness->GetSumMetric(kIncome, cTSBusinessInfo::kAllDays);
    const int32_t expenses = mBusiness->GetSumMetric(kExpenses, cTSBusinessInfo::kAllDays);
    thread->PushNumber(income - expenses);
    thread->PushNumber(income);
    thread->PushNumber(expenses);
    thread->PushNumber(hours);
    return 4;
}

int cTSLuaBusinessInfo::GetAllCustomers(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    BusinessPersonIdVector ids;
    mBusiness->GetRecordIds(&ids);
    for (const int16_t id : ids) {
        thread->PushNumber(id);
        PushCustomer(state, mBusiness.Get(), mBusiness->FindRecordMutable(id), id);
        thread->RawSet(table);
    }
    return 1;
}

int cTSLuaBusinessInfo::GetCustomerIds(lua_State *state) { return PushIds(state, mBusiness.Get(), &cITSBusinessInfo::GetRecordIds); }

int cTSLuaBusinessInfo::GetCustomer(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const auto id = static_cast<int32_t>(thread->ToUnsigned(1));
    BusinessRecord *const customer = mBusiness->FindRecordMutable(static_cast<int16_t>(id));
    LuaAssert(thread, customer != nullptr, kNoSuchCustomer, id);
    return PushCustomer(state, mBusiness.Get(), customer, id);
}

int cTSLuaBusinessInfo::IsCustomer(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushBoolean(mBusiness->HasRecord(static_cast<int16_t>(thread->ToUnsigned(1))));
    return 1;
}

int cTSLuaBusinessInfo::AddCustomer(lua_State *state)
{
    const auto id = static_cast<int32_t>(ThreadOf(state)->ToUnsigned(1));
    return PushCustomer(state, mBusiness.Get(), mBusiness->GetOrAddRecord(static_cast<int16_t>(id)), id);
}

int cTSLuaBusinessInfo::RemoveCustomer(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushBoolean(mBusiness->RemoveRecord(static_cast<int16_t>(thread->ToUnsigned(1))));
    return 1;
}

int cTSLuaBusinessInfo::GetAllEmployees(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    BusinessPersonIdVector ids;
    mBusiness->GetPairIds(&ids);
    for (const int16_t id : ids) {
        thread->PushNumber(id);
        PushEmployee(state, mBusiness.Get(), mBusiness->FindPairMutable(id), id);
        thread->RawSet(table);
    }
    return 1;
}

int cTSLuaBusinessInfo::GetEmployeeIds(lua_State *state) { return PushIds(state, mBusiness.Get(), &cITSBusinessInfo::GetPairIds); }

int cTSLuaBusinessInfo::GetEmployee(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const auto id = static_cast<int32_t>(thread->ToUnsigned(1));
    BusinessPair *const employee = mBusiness->FindPairMutable(static_cast<int16_t>(id));
    LuaAssert(thread, employee != nullptr, kNoSuchEmployee, id);
    return PushEmployee(state, mBusiness.Get(), employee, id);
}

int cTSLuaBusinessInfo::IsEmployee(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushBoolean(mBusiness->HasPair(static_cast<int16_t>(thread->ToUnsigned(1))));
    return 1;
}

int cTSLuaBusinessInfo::AddEmployee(lua_State *state)
{
    const auto id = static_cast<int32_t>(ThreadOf(state)->ToUnsigned(1));
    return PushEmployee(state, mBusiness.Get(), mBusiness->GetOrAddPair(static_cast<int16_t>(id)), id);
}

int cTSLuaBusinessInfo::RemoveEmployee(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushBoolean(mBusiness->RemovePair(static_cast<int16_t>(thread->ToUnsigned(1))));
    return 1;
}

int __cdecl cTSLuaBusinessInfo::cTSLuaCustomerData::RefuseNew(lua_State *state)
{
    ThreadOf(state)->Error("Cannot directly create a CustomerData--use BusinessInfo class to access this wrapped class.");
    return 0;
}

BusinessRecord &cTSLuaBusinessInfo::cTSLuaCustomerData::Customer(cIGZLua5Thread *thread)
{
    // DEVIATION(ub-fix): the original asks whether there is a customer with this id and then uses the one it was made with (0x564089),
    // which is gone when the customer was removed and added again.
    mCustomer = mBusiness->FindRecordMutable(static_cast<int16_t>(mId));
    LuaAssert(thread, mCustomer != nullptr, kCustomerGone, mId);
    return *mCustomer;
}

int cTSLuaBusinessInfo::cTSLuaCustomerData::GetId(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    Customer(thread);
    thread->PushNumber(mId);
    return 1;
}

int cTSLuaBusinessInfo::cTSLuaCustomerData::GetLoyalty(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushNumber(Customer(thread).mLoyalty);
    return 1;
}

int cTSLuaBusinessInfo::cTSLuaCustomerData::SetLoyalty(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t loyalty = thread->ToInteger(1);
    Customer(thread).mLoyalty = loyalty;
    mBusiness->SetDirty(true);
    return 0;
}

int cTSLuaBusinessInfo::cTSLuaCustomerData::GetLoyaltyStars(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushNumber(Customer(thread).mLoyaltyStars);
    return 1;
}

int cTSLuaBusinessInfo::cTSLuaCustomerData::SetLoyaltyStars(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t stars = thread->ToInteger(1);
    Customer(thread).mLoyaltyStars = stars;
    mBusiness->SetDirty(true);
    return 0;
}

int cTSLuaBusinessInfo::cTSLuaCustomerData::SetUsedObjectGuid(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t index = thread->ToInteger(1);
    const int32_t guid = thread->ToInteger(2);
    BusinessRecord &customer = Customer(thread);
    customer.mUsedObjectGuids[CheckedUsedIndex(thread, index, kBadObjectIndex)] = guid;
    mBusiness->SetDirty(true);
    return 0;
}

int cTSLuaBusinessInfo::cTSLuaCustomerData::GetUsedObjectGuid(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t index = thread->ToInteger(1);
    const BusinessRecord &customer = Customer(thread);
    thread->PushNumber(customer.mUsedObjectGuids[CheckedUsedIndex(thread, index, kBadObjectIndex)]);
    return 1;
}

int cTSLuaBusinessInfo::cTSLuaCustomerData::SetUsedServiceId(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t index = thread->ToInteger(1);
    const int32_t service = thread->ToInteger(2);
    BusinessRecord &customer = Customer(thread);
    customer.mUsedServiceIds[CheckedUsedIndex(thread, index, kBadServiceIndex)] = service;
    mBusiness->SetDirty(true);
    return 0;
}

int cTSLuaBusinessInfo::cTSLuaCustomerData::GetUsedServiceId(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t index = thread->ToInteger(1);
    const BusinessRecord &customer = Customer(thread);
    thread->PushNumber(customer.mUsedServiceIds[CheckedUsedIndex(thread, index, kBadServiceIndex)]);
    return 1;
}

void cTSLuaBusinessInfo::cTSLuaCustomerData::AddUsed(UsedList &used, int32_t &next, int32_t value)
{
    used[next] = value;
    next = (next + 1) % BusinessRecord::kUsedCount;
    mBusiness->SetDirty(true);
}

int cTSLuaBusinessInfo::cTSLuaCustomerData::AddUsedObjectGuid(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t guid = thread->ToInteger(1);
    BusinessRecord &customer = Customer(thread);
    AddUsed(customer.mUsedObjectGuids, customer.mNextObjectGuid, guid);
    return 0;
}

int cTSLuaBusinessInfo::cTSLuaCustomerData::AddUsedServiceId(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t service = thread->ToInteger(1);
    BusinessRecord &customer = Customer(thread);
    AddUsed(customer.mUsedServiceIds, customer.mNextServiceId, service);
    return 0;
}

int cTSLuaBusinessInfo::cTSLuaCustomerData::PushUsed(lua_State *state, const UsedList &used, int32_t next) const
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    int32_t index = next;
    for (int32_t key = 1; key <= BusinessRecord::kUsedCount; ++key) {
        index = index == 0 ? BusinessRecord::kUsedCount - 1 : index - 1;
        SetNumber(thread, table, key, used[index]);
    }
    return 1;
}

int cTSLuaBusinessInfo::cTSLuaCustomerData::GetUsedObjectGuids(lua_State *state)
{
    const BusinessRecord &customer = Customer(ThreadOf(state));
    return PushUsed(state, customer.mUsedObjectGuids, customer.mNextObjectGuid);
}

int cTSLuaBusinessInfo::cTSLuaCustomerData::GetUsedServiceIds(lua_State *state)
{
    const BusinessRecord &customer = Customer(ThreadOf(state));
    return PushUsed(state, customer.mUsedServiceIds, customer.mNextServiceId);
}

int __cdecl cTSLuaBusinessInfo::cTSLuaEmployeeData::RefuseNew(lua_State *state)
{
    ThreadOf(state)->Error("Cannot directly create a EmployeeData--use BusinessInfo class to access this wrapped class.");
    return 0;
}

BusinessPair &cTSLuaBusinessInfo::cTSLuaEmployeeData::Employee(cIGZLua5Thread *thread)
{
    // DEVIATION(ub-fix): 0x56287c, as a customer's data.
    mEmployee = mBusiness->FindPairMutable(static_cast<int16_t>(mId));
    LuaAssert(thread, mEmployee != nullptr, kEmployeeGone, mId);
    return *mEmployee;
}

int cTSLuaBusinessInfo::cTSLuaEmployeeData::GetId(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    Employee(thread);
    thread->PushNumber(mId);
    return 1;
}

int cTSLuaBusinessInfo::cTSLuaEmployeeData::GetWageLevel(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushNumber(Employee(thread).mWageLevel);
    return 1;
}

int cTSLuaBusinessInfo::cTSLuaEmployeeData::SetWageLevel(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t level = thread->ToInteger(1);
    Employee(thread).mWageLevel = level;
    mBusiness->SetDirty(true);
    return 0;
}

int cTSLuaBusinessInfo::cTSLuaEmployeeData::GetFairWage(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushNumber(Employee(thread).mFairWage);
    return 1;
}

int cTSLuaBusinessInfo::cTSLuaEmployeeData::SetFairWage(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t wage = thread->ToInteger(1);
    Employee(thread).mFairWage = wage;
    mBusiness->SetDirty(true);
    return 0;
}

int __cdecl cTSLuaBusinessInfo::cTSLuaProfitandLossData::RefuseNew(lua_State *state)
{
    ThreadOf(state)->Error("Cannot directly create a ProfitAndLossData--use BusinessInfo class to access this wrapped class.");
    return 0;
}

int cTSLuaBusinessInfo::cTSLuaProfitandLossData::GetHoursInPeriod(lua_State *state)
{
    ThreadOf(state)->PushNumber(mPeriod->mDaySpan);
    return 1;
}

int cTSLuaBusinessInfo::cTSLuaProfitandLossData::SetHoursInPeriod(lua_State *state)
{
    mPeriod->mDaySpan = static_cast<uint32_t>(ThreadOf(state)->ToInteger(1));
    mBusiness->SetDirty(true);
    return 0;
}

int cTSLuaBusinessInfo::cTSLuaProfitandLossData::GetAmount(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushNumber(mPeriod->mReport->Get(thread->ToUnsigned(1)));
    return 1;
}

int cTSLuaBusinessInfo::cTSLuaProfitandLossData::SetAmount(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t category = thread->ToUnsigned(1);
    const uint32_t amount = thread->ToUnsigned(2);
    mPeriod->mReport->Set(category, static_cast<int32_t>(amount));
    mBusiness->SetDirty(true);
    return 0;
}

int cTSLuaBusinessInfo::cTSLuaProfitandLossData::SpendAmount(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t category = thread->ToUnsigned(1);
    const uint32_t amount = thread->ToUnsigned(2);
    mPeriod->mReport->Add(category, static_cast<int32_t>(amount));
    mBusiness->SetDirty(true);
    return 0;
}

int cTSLuaBusinessInfo::cTSLuaProfitandLossData::RefundAmount(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t category = thread->ToUnsigned(1);
    const uint32_t amount = thread->ToUnsigned(2);
    mPeriod->mReport->Add(category, static_cast<int32_t>(0 - amount));
    mBusiness->SetDirty(true);
    return 0;
}

int cTSLuaBusinessInfo::cTSLuaProfitandLossData::GetTotalIncome(lua_State *state)
{
    ThreadOf(state)->PushNumber(mPeriod->mReport->GetIncome());
    return 1;
}

int cTSLuaBusinessInfo::cTSLuaProfitandLossData::GetTotalExpenses(lua_State *state)
{
    ThreadOf(state)->PushNumber(mPeriod->mReport->GetExpense());
    return 1;
}

} // namespace nTSSimulatorLua
