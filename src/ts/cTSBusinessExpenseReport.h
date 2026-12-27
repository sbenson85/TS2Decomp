#pragma once
#include "gz/cIGZSerializable.h"
#include "ts/cTSBusinessInfo.h" // cIExpenseReport
#include "ts/cTSExpenseReport.h"

#include <cstddef>
#include <cstdint>

namespace nTSBusiness {

// nTSBusiness::cExpenseReport (0x50 bytes, the game's vtables 0xdce8d8 at +0, 0xdce908 at +0x30 and 0xdce94c at +0x34): what a
// business took in and paid out on a day, by category, and the least and the most it had come to as the day went on.
// cTSBusinessInfo keeps one for each day and saves them. COM class 0x50aa5f56, made only by the factory Create. Lane 261226g.
// RVAs are 1.18.0.187.
class cExpenseReport : public cTSExpenseReport, public cIExpenseReport, public cIGZSerializable {
public:
    static constexpr uint32_t kVTable = 0xdce8d8; // the game's
    static constexpr uint32_t kReportVTable = 0xdce908;
    static constexpr uint32_t kSerialVTable = 0xdce94c;
    static constexpr uint32_t kClassId = 0x50aa5f56;
    static constexpr uint16_t kWriteVersion = 1;

    enum Metric : uint32_t {
        kIncome,
        kExpense,
        kProfit,
        kMetricCount,
    };

    static cIExpenseReport *__cdecl Create(); // 0x50cc80: the COM factory, a new one, not counted

    cExpenseReport();
    ~cExpenseReport() noexcept override = default; // +0 slot 10, 0x50cb70 (the scalar deleting destructor)

    bool QueryInterface(uint32_t riid, void **out) override;            // slot 0, 0x50ce10
    uint32_t AddRef() override { return cTSExpenseReport::AddRef(); }   // slot 1, folded
    uint32_t Release() override { return cTSExpenseReport::Release(); } // slot 2, folded

    // cITSExpenseReport (the faces at +0 and +0x30)
    void Add(uint32_t category, int32_t amount) override;                               // slot 3, 0x50cf90
    int32_t Get(uint32_t category) override { return cTSExpenseReport::Get(category); } // slot 4, 0x50cdd0
    void Set(uint32_t category, int32_t amount) override;                               // slot 5, 0x50cf60
    void Clear() override;                                                              // slot 6, 0x50cbb0
    cITSExpenseReport *CopyFrom(cITSExpenseReport *other) override                      // slot 7, 0x50cb60
    {
        return cTSExpenseReport::CopyFrom(other);
    }
    int32_t GetIncome() override { return cTSExpenseReport::GetIncome(); }   // slot 8, 0x50cdf0
    int32_t GetExpense() override { return cTSExpenseReport::GetExpense(); } // slot 9, 0x50cde0

    // cIExpenseReport (face at +0x30)
    bool IsEmpty() override { return mMin[kIncome] > mMax[kIncome]; } // slot 10, 0x50ce00
    int32_t GetMetric(uint32_t metric) override;                      // slot 11, 0x50cd40
    int32_t GetMinMetric(uint32_t metric) override;                   // slot 12, 0x50cdb0
    int32_t GetMaxMetric(uint32_t metric) override;                   // slot 13, 0x50cd90
    void Merge(cIExpenseReport &other) override;                      // slot 15, 0x50cbf0
    void Merge(cIExpenseReport *other) override;                      // slot 14, 0x50cc60

    // cIGZSerializable (face at +0x34)
    bool Write(ifaces::cIGZOStream *stream) override;   // slot 3, 0x50d000
    bool Read(ifaces::cIGZIStream *stream) override;    // slot 4, 0x50ce70
    uint32_t GetGZCLSID() override { return kClassId; } // slot 5, 0x50cd30

    int32_t mMin[kMetricCount]; // +0x38
    int32_t mMax[kMetricCount]; // +0x44

private:
    void UpdateExtremes(); // 0x50cfc0: takes in what the metrics have come to
};

} // namespace nTSBusiness

static_assert(offsetof(nTSBusiness::cExpenseReport, mMin) == 0x38);
static_assert(offsetof(nTSBusiness::cExpenseReport, mMax) == 0x44);
static_assert(sizeof(nTSBusiness::cExpenseReport) == 0x50);
