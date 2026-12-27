// A business: the money of its days, the old days rolled together, its customers and employees, and its record.
#include "areas.h"
#include "fakes.h"

#include "rz/cRZString.h"
#include "ts/cTSBusinessExpenseReport.h"
#include "ts/cTSBusinessInfo.h"

#include <climits>
#include <string>
#include <vector>

namespace golden {
namespace {

using Report = nTSBusiness::cExpenseReport;

struct World {
    World() { world.AddClass<nTSBusiness::cIExpenseReport>(Report::kClassId, &Report::Create); }
    ModelWorld world;
};

// Categories 1, 2, 8 and 9 are income (entered negative), 0 and 3 to 6 are expenses.
void Trade(cTSBusinessInfo &business, int32_t income, int32_t expense)
{
    business.GetCurrentDay()->mReport->Add(1, -income);
    business.GetCurrentDay()->mReport->Add(3, expense);
}

void IncomeAndExpense(Test &t)
{
    World w;
    const Counted<Report> report = Hold(static_cast<Report *>(Report::Create()));
    t.Equal("nothing entered", report->IsEmpty(), true);
    for (uint32_t category = 0; category < 10; ++category) report->Set(category, static_cast<int32_t>(1u << category));
    t.Equal("income", report->GetIncome(), -(2 + 4 + 256 + 512));
    t.Equal("expense", report->GetExpense(), 1 + 8 + 16 + 32 + 64);
    t.Equal("profit", report->GetMetric(Report::kProfit), -774 - 121);
    t.Equal("an unknown metric", report->GetMetric(3), 0);
    t.Equal("not empty", report->IsEmpty(), false);
    report->Clear();
    t.Equal("cleared", report->GetIncome(), 0);
    t.Equal("empty again", report->IsEmpty(), true);
}

void Extremes(Test &t)
{
    World w;
    const Counted<Report> report = Hold(static_cast<Report *>(Report::Create()));
    report->Add(1, -100);
    report->Add(3, 40);
    report->Add(3, 200);
    report->Add(1, -500);
    t.Equal("the lowest profit seen", report->GetMinMetric(Report::kProfit), -140);
    t.Equal("the highest", report->GetMaxMetric(Report::kProfit), 360);
    t.Equal("the lowest expense", report->GetMinMetric(Report::kExpense), 0);
    t.Equal("the highest income", report->GetMaxMetric(Report::kIncome), 600);
    t.Equal("beyond the metrics", report->GetMinMetric(3), INT32_MAX);
    const Counted<Report> other = Hold(static_cast<Report *>(Report::Create()));
    other->Add(3, 1000);
    report->Merge(other.get());
    t.Equal("merged expense", report->GetExpense(), 1240);
    t.Equal("merged profit", report->GetMetric(Report::kProfit), -640);
    t.Equal("merged lowest", report->GetMinMetric(Report::kProfit), -1000);
    report->Merge(static_cast<nTSBusiness::cIExpenseReport *>(nullptr));
    t.Equal("merging nothing", report->GetExpense(), 1240);
}

void DaysRollUp(Test &t)
{
    World w;
    const Counted<cTSBusinessInfo> business = Hold(cTSBusinessInfo::Create());
    t.Equal("a new business's days", business->GetDayCount(), 1u);
    for (int day = 1; day <= 12; ++day) {
        Trade(*business, day * 100, day * 10);
        business->StartNewDay();
    }
    t.Equal("kept apart", business->GetDayCount(), 7u);
    t.Equal("all days", business->GetTotalDays(cTSBusinessInfo::kAllDays), 13u);
    t.Equal("the last three", business->GetTotalDays(3), 3u);
    t.Equal("the rolled entry is not counted by a limit", business->GetTotalDays(100), 6u);
    t.Equal("the oldest entry's span", business->GetDay(6)->mDaySpan, 7u);
    t.Equal("no day before the oldest", business->GetDay(7) == nullptr, true);
    t.Equal("no day after today", business->GetDay(-1) == nullptr, true);
    t.Equal("all the profit", business->GetSumMetric(Report::kProfit, cTSBusinessInfo::kAllDays), 90 * 78);
    t.Equal("yesterday and today", business->GetSumMetric(Report::kIncome, 2), 1200);
    t.Equal("the best day's income", business->GetMaxMetric(Report::kIncome, 100), 1200);
    t.Equal("the best ever is the days rolled together", business->GetMaxMetric(Report::kIncome, cTSBusinessInfo::kAllDays), 2800);
    t.Equal("the least income ever", business->GetMinMetric(Report::kIncome, cTSBusinessInfo::kAllDays), 100);
}

void CustomersAndStaff(Test &t)
{
    World w;
    const Counted<cTSBusinessInfo> business = Hold(cTSBusinessInfo::Create());
    business->SetDirty(0);
    t.Equal("unknown customer", business->HasRecord(5), false);
    t.Equal("found nothing", business->FindRecord(5) == nullptr, true);
    t.Equal("looking changes nothing", business->IsDirty(), 0);
    business->GetOrAddRecord(5)->mLoyalty = 40;
    business->GetOrAddRecord(5)->mLoyalty += 2;
    business->GetOrAddRecord(-3);
    t.Equal("added", business->IsDirty(), 1);
    t.Equal("kept", business->FindRecord(5)->mLoyalty, 42);
    BusinessPersonIdVector ids;
    business->GetRecordIds(&ids);
    t.Equal("in id order", ids.size() == 2 && ids[0] == -3 && ids[1] == 5, true);
    business->GetOrAddPair(9)->mWageLevel = 2;
    t.Equal("an employee", business->HasPair(9), true);
    t.Equal("not a customer", business->HasRecord(9), false);
    t.Equal("let go", business->RemovePair(9), true);
    t.Equal("twice", business->RemovePair(9), false);
    t.Equal("customer gone", business->RemoveRecord(5), true);
    t.Equal("twice", business->RemoveRecord(5), false);
}

void UnknownPeopleArePruned(Test &t)
{
    World w;
    const Counted<cTSBusinessInfo> business = Hold(cTSBusinessInfo::Create());
    for (const int16_t id : std::initializer_list<int16_t>{1, 2, 3, -1}) business->GetOrAddRecord(id);
    for (const int16_t id : std::initializer_list<int16_t>{2, 4}) business->GetOrAddPair(id);
    const std::vector<uint32_t> known = {2, 3, 0xffffffff};
    business->PruneUnknownIds(&known);
    BusinessPersonIdVector records, pairs;
    business->GetRecordIds(&records);
    business->GetPairIds(&pairs);
    t.Equal("customers left", records.size(), size_t{3});
    t.Equal("a negative id is matched sign-extended", business->HasRecord(-1), true);
    t.Equal("a stranger is gone", business->HasRecord(1), false);
    t.Equal("employees left", pairs.size(), size_t{1});
}

void Fill(cTSBusinessInfo &business)
{
    BusinessSummary &summary = *business.GetSummaryMutable();
    summary = {4, 5, 3, 1.5f, 6};
    BusinessRecord &record = *business.GetOrAddRecord(7);
    record.mLoyalty = 250;
    record.mUsedObjectGuids[9] = 1111;
    record.mUsedServiceIds[0] = 2222;
    record.mNextObjectGuid = 3;
    record.mNextServiceId = 4;
    record.mLoyaltyStars = 2;
    *business.GetOrAddPair(8) = {3, 900};
    for (int day = 1; day <= 9; ++day) {
        Trade(business, day, 2 * day);
        business.StartNewDay();
    }
}

std::string Described(cTSBusinessInfo &b)
{
    std::string s = std::to_string(b.GetSummary()->mRank) + " " + std::to_string(b.GetSummary()->mHighestRank) + " " +
                    std::to_string(b.GetSummary()->mWholesaleMultiplier) + " " +
                    std::to_string(b.GetDayCount()) + " " + std::to_string(b.GetTotalDays(cTSBusinessInfo::kAllDays));
    for (const uint32_t metric : {Report::kIncome, Report::kExpense, Report::kProfit})
        for (const uint32_t days : {1u, 4u, cTSBusinessInfo::kAllDays})
            s += " " + std::to_string(b.GetSumMetric(metric, days)) + "/" +
                 std::to_string(b.GetMinMetric(metric, days)) + "/" + std::to_string(b.GetMaxMetric(metric, days));
    const BusinessRecord *const record = b.FindRecord(7);
    const BusinessPair *const pair = b.FindPair(8);
    if (record && pair)
        s += " " + std::to_string(record->mLoyalty) + " " + std::to_string(record->mUsedObjectGuids[9]) + " " +
             std::to_string(record->mUsedServiceIds[0]) + " " + std::to_string(record->mLoyaltyStars) + " " +
             std::to_string(pair->mFairWage);
    return s;
}

void ThroughItsRecordAndOn(Test &t)
{
    World w;
    const Counted<cTSBusinessInfo> business = Hold(cTSBusinessInfo::Create()), loaded = Hold(cTSBusinessInfo::Create());
    Fill(*business);
    const Bytes bytes = Saved(*business);
    if (!t.True("Read", Load(*loaded, bytes))) return;
    t.Equal("all it keeps", Described(*loaded), Described(*business));
    t.Equal("saved", loaded->IsDirty(), 0);
    t.True("the same record again", Saved(*loaded) == bytes);
    for (cTSBusinessInfo *each : {business.get(), loaded.get()}) {
        for (int day = 0; day < 10; ++day) {
            Trade(*each, 1000 - day * 7, day * 13);
            each->StartNewDay();
        }
    }
    t.Equal("both go on the same", Described(*loaded), Described(*business));
    t.True("and save the same", Saved(*loaded) == Saved(*business));
    t.Equal("the days in all", loaded->GetTotalDays(cTSBusinessInfo::kAllDays), 20u);
}

void RecordsWithTooManyUsedThings(Test &t)
{
    World w;
    cRZSerializableStream out(1);
    ifaces::cIGZOStream *const stream = As<ifaces::cIGZOStream>(out.GetOStream());
    stream->SetUint32(3);
    for (const int32_t v : {1, 2, 0}) stream->SetSint32(v); // rank, highest, decay
    stream->SetFloat32(2.0f);
    stream->SetUint32(0);
    stream->SetSint32(1); // one customer with twelve used objects and no services
    stream->SetSint16(3);
    stream->SetSint32(55);
    stream->SetSint32(12);
    for (int32_t i = 0; i < 12; ++i) stream->SetSint32(100 + i);
    stream->SetSint32(0);
    for (const int32_t v : {1, 2, 3, 0, 0}) stream->SetSint32(v); // cursors, stars, no employees, no days
    const Bytes bytes(out.GetData(), out.GetData() + out.GetDataSize());
    const Counted<cTSBusinessInfo> business = Hold(cTSBusinessInfo::Create());
    if (!t.True("Read", Load(*business, bytes))) return;
    const BusinessRecord *const record = business->FindRecord(3);
    if (!t.True("the customer", record != nullptr)) return;
    t.Equal("the last kept", record->mUsedObjectGuids[9], 109);
    t.Equal("the rest skipped in step", record->mLoyaltyStars, 3);
    t.Equal("the cursor", record->mNextObjectGuid, 1);
}

void OldestRecords(Test &t)
{
    World w;
    cRZSerializableStream out(1);
    ifaces::cIGZOStream *const stream = As<ifaces::cIGZOStream>(out.GetOStream());
    stream->SetUint32(1); // the sizes say how much of each structure is there
    stream->SetSint32(8); // summary: rank and highest rank only
    stream->SetSint32(3);
    stream->SetSint32(4);
    stream->SetSint32(1);
    stream->SetSint32(4); // a record of one word
    stream->SetSint16(2);
    stream->SetSint32(77);
    stream->SetSint32(0);
    stream->SetSint32(8);
    stream->SetSint32(2); // two days of three metrics
    stream->SetSint32(3);
    for (const int32_t v : {1, 30, 40, 50}) stream->SetSint32(v);
    for (const int32_t v : {1, 60, 70, 80}) stream->SetSint32(v);
    const Bytes bytes(out.GetData(), out.GetData() + out.GetDataSize());
    const Counted<cTSBusinessInfo> business = Hold(cTSBusinessInfo::Create());
    if (!t.True("Read", Load(*business, bytes))) return;
    t.Equal("rank", business->GetSummary()->mRank, 3);
    t.Equal("highest", business->GetSummary()->mHighestRank, 4);
    t.Equal("a multiplier it did not have", business->GetSummary()->mWholesaleMultiplier, 1.0f);
    t.Equal("the loyalty", business->FindRecord(2)->mLoyalty, 77);
    t.Equal("two days", business->GetDayCount(), 2u);
    t.Equal("yesterday's category 1", business->GetDay(1)->mReport->Get(1), 40);
    t.Equal("today's category 2", business->GetDay(0)->mReport->Get(2), 80);
}

void TheReportsRecord(Test &t)
{
    World w;
    const Counted<Report> report = Hold(static_cast<Report *>(Report::Create())),
                          loaded = Hold(static_cast<Report *>(Report::Create()));
    report->Add(1, -900);
    report->Add(6, 350);
    report->Add(1, 800);
    const Bytes bytes = Saved(*report);
    if (!t.True("Read", Load(*loaded, bytes))) return;
    for (uint32_t metric = 0; metric < 3; ++metric) {
        const std::string name = "metric " + std::to_string(metric);
        t.Equal(name, loaded->GetMetric(metric), report->GetMetric(metric));
        t.Equal(name + " lowest", loaded->GetMinMetric(metric), report->GetMinMetric(metric));
        t.Equal(name + " highest", loaded->GetMaxMetric(metric), report->GetMaxMetric(metric));
    }
    t.Equal("the profit's highest", loaded->GetMaxMetric(Report::kProfit), 900);
    const Counted<cTSExpenseReport> plain = Hold(cTSExpenseReport::Create());
    plain->CopyFrom(static_cast<cTSExpenseReport *>(loaded.get()));
    t.Equal("copied to a plain report", plain->GetExpense(), 350);
}

} // namespace

Area BusinessTests()
{
    return {"businesses",
            {{"income and expense", &IncomeAndExpense},
             {"a report's extremes and merge", &Extremes},
             {"old days rolled together", &DaysRollUp},
             {"customers and staff", &CustomersAndStaff},
             {"unknown people pruned", &UnknownPeopleArePruned},
             {"a business through its record and on", &ThroughItsRecordAndOn},
             {"a customer with too many used things", &RecordsWithTooManyUsedThings},
             {"the oldest business records", &OldestRecords},
             {"a report through its record", &TheReportsRecord}}};
}

} // namespace golden
