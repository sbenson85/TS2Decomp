#include "ts/cTSExpenseReport.h"

#include <new>

cTSExpenseReport::cTSExpenseReport() = default;

cTSExpenseReport::~cTSExpenseReport() noexcept = default;

cTSExpenseReport *__cdecl cTSExpenseReport::Create()
{
    return new (std::nothrow) cTSExpenseReport;
}

bool cTSExpenseReport::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1u && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSExpenseReport::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSExpenseReport::Release()
{
    if (mRefCount <= 1u) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

void cTSExpenseReport::Add(uint32_t category, int32_t amount)
{
    mCategories[category] += amount;
}

int32_t cTSExpenseReport::Get(uint32_t category)
{
    return mCategories[category];
}

void cTSExpenseReport::Set(uint32_t category, int32_t amount)
{
    mCategories[category] = amount;
}

void cTSExpenseReport::Clear()
{
    for (int32_t &amount : mCategories) amount = 0;
}

cITSExpenseReport *cTSExpenseReport::CopyFrom(cITSExpenseReport *other)
{
    for (uint32_t i = 0; i < kCategoryCount; ++i) mCategories[i] = other->Get(i);
    return this;
}

int32_t cTSExpenseReport::GetIncome()
{
    return -(mCategories[9] + mCategories[8] + mCategories[2] + mCategories[1]);
}

int32_t cTSExpenseReport::GetExpense()
{
    return mCategories[6] + mCategories[5] + mCategories[4] + mCategories[3] + mCategories[0];
}

// ---- hook adapters (for nTSBusiness::cExpenseReport's direct calls) -----------------------------------------------

cTSExpenseReport *__fastcall cTSExpenseReportAdapters::Construct(cTSExpenseReport *self, void *)
{
    return new (self) cTSExpenseReport();
}

void __fastcall cTSExpenseReportAdapters::Destruct(cTSExpenseReport *self, void *)
{
    self->cTSExpenseReport::~cTSExpenseReport();
}

bool __fastcall cTSExpenseReportAdapters::QueryInterface(cTSExpenseReport *self, void *, uint32_t riid, void **out)
{
    return self->cTSExpenseReport::QueryInterface(riid, out);
}

void __fastcall cTSExpenseReportAdapters::Add(cTSExpenseReport *self, void *, uint32_t category, int32_t amount)
{
    self->cTSExpenseReport::Add(category, amount);
}

int32_t __fastcall cTSExpenseReportAdapters::Get(cTSExpenseReport *self, void *, uint32_t category)
{
    return self->cTSExpenseReport::Get(category);
}

void __fastcall cTSExpenseReportAdapters::Set(cTSExpenseReport *self, void *, uint32_t category, int32_t amount)
{
    self->cTSExpenseReport::Set(category, amount);
}

void __fastcall cTSExpenseReportAdapters::Clear(cTSExpenseReport *self, void *)
{
    self->cTSExpenseReport::Clear();
}

cITSExpenseReport *__fastcall cTSExpenseReportAdapters::CopyFrom(cTSExpenseReport *self, void *,
                                                                 cITSExpenseReport *other)
{
    return self->cTSExpenseReport::CopyFrom(other);
}

int32_t __fastcall cTSExpenseReportAdapters::GetIncome(cTSExpenseReport *self, void *)
{
    return self->cTSExpenseReport::GetIncome();
}

int32_t __fastcall cTSExpenseReportAdapters::GetExpense(cTSExpenseReport *self, void *)
{
    return self->cTSExpenseReport::GetExpense();
}
