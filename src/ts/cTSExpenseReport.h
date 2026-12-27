#pragma once
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>

// A daily expense report (cTSExpenseReport, 0x30 bytes, vtable 0xdcb674, 11 slots): ten int32 amounts by category.
// Used by cTSSimulator (today's and the past five days' reports) and as the base of nTSBusiness::cExpenseReport.
class cITSExpenseReport : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x7a3dd334;
    static constexpr size_t kCategoryCount = 10;

    virtual void Add(uint32_t category, int32_t amount) = 0;            // slot 3 (0x499a80)
    virtual int32_t Get(uint32_t category) = 0;                         // slot 4 (0x499a10)
    virtual void Set(uint32_t category, int32_t amount) = 0;            // slot 5 (0x499a70) eax-ignored: category index scratch; 0x481846/0x4818b4 reload eax and 0x50cf60 calls 0x50cfc0 right after
    virtual void Clear() = 0;                                           // slot 6 (0x499940)
    virtual cITSExpenseReport *CopyFrom(cITSExpenseReport *other) = 0;  // slot 7 (0x4998e0)
    virtual int32_t GetIncome() = 0;                                    // slot 8 (0x499a30)
    virtual int32_t GetExpense() = 0;                                   // slot 9 (0x499a20)
};

class cTSExpenseReport : public cITSExpenseReport {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kVTable = 0xdcb674;

    cTSExpenseReport();                           // 0x499870
    virtual ~cTSExpenseReport() noexcept;         // slot 10: deleting dtor 0x499910, body 0x4998d0
    cTSExpenseReport(const cTSExpenseReport &) = delete;
    cTSExpenseReport &operator=(const cTSExpenseReport &) = delete;

    static cTSExpenseReport *__cdecl Create();    // 0x499990

    // ---- cIGZUnknown ----
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0: 0x499a40
    uint32_t AddRef() override;                              // slot 1: 0x148fb0 (shared_vf_148fb0)
    uint32_t Release() override;                             // slot 2: 0x451970 (shared_vf_451970)

    // ---- cITSExpenseReport ----
    void Add(uint32_t category, int32_t amount) override;            // slot 3: 0x499a80
    int32_t Get(uint32_t category) override;                         // slot 4: 0x499a10
    void Set(uint32_t category, int32_t amount) override;            // slot 5: 0x499a70
    void Clear() override;                                           // slot 6: 0x499940
    cITSExpenseReport *CopyFrom(cITSExpenseReport *other) override;  // slot 7: 0x4998e0
    int32_t GetIncome() override;                                    // slot 8: 0x499a30
    int32_t GetExpense() override;                                   // slot 9: 0x499a20

    uint32_t mRefCount = 0;                 // +0x04
    int32_t mCategories[kCategoryCount] = {}; // +0x08
};

static_assert(sizeof(cTSExpenseReport) == cTSExpenseReport::kSize);
static_assert(offsetof(cTSExpenseReport, mRefCount) == 0x04);
static_assert(offsetof(cTSExpenseReport, mCategories) == 0x08);

// Non-virtual adapters for RVA hooks called by nTSBusiness::cExpenseReport (still original code).
struct cTSExpenseReportAdapters {
    static cTSExpenseReport *__fastcall Construct(cTSExpenseReport *self, void *);
    static void __fastcall Destruct(cTSExpenseReport *self, void *);
    static bool __fastcall QueryInterface(cTSExpenseReport *self, void *, uint32_t riid, void **out);
    static void __fastcall Add(cTSExpenseReport *self, void *, uint32_t category, int32_t amount);
    static int32_t __fastcall Get(cTSExpenseReport *self, void *, uint32_t category);
    static void __fastcall Set(cTSExpenseReport *self, void *, uint32_t category, int32_t amount); // 0x499a70 eax-ignored: category index scratch; callers at 0x481846/0x4818b4 and 0x50cf60 never read it
    static void __fastcall Clear(cTSExpenseReport *self, void *);
    static cITSExpenseReport *__fastcall CopyFrom(cTSExpenseReport *self, void *, cITSExpenseReport *other);
    static int32_t __fastcall GetIncome(cTSExpenseReport *self, void *);
    static int32_t __fastcall GetExpense(cTSExpenseReport *self, void *);
};
