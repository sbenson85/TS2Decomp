#include "hook/hooks.h"
#include "ts/cTSExpenseReport.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSExpenseReport_Construct", 0x499870, 32, 0xd3778998, reinterpret_cast<void *>(&cTSExpenseReportAdapters::Construct)},
    {"cTSExpenseReport_Destruct", 0x4998d0, 7, 0x43381920, reinterpret_cast<void *>(&cTSExpenseReportAdapters::Destruct)},
    {"cTSExpenseReport_Create", 0x499990, 32, 0xc70de975, reinterpret_cast<void *>(&cTSExpenseReport::Create)},
    {"cTSExpenseReport_QueryInterface", 0x499a40, 32, 0x041fdba3, reinterpret_cast<void *>(&cTSExpenseReportAdapters::QueryInterface)},
    {"cTSExpenseReport_Add", 0x499a80, 17, 0x915162c0, reinterpret_cast<void *>(&cTSExpenseReportAdapters::Add)},
    {"cTSExpenseReport_Get", 0x499a10, 11, 0x52ecb92d, reinterpret_cast<void *>(&cTSExpenseReportAdapters::Get)},
    {"cTSExpenseReport_Set", 0x499a70, 15, 0x1ee2f78c, reinterpret_cast<void *>(&cTSExpenseReportAdapters::Set)}, // eax-ignored: category index scratch; 0x481846/0x4818b4 reload eax and 0x50cf60 calls 0x50cfc0 right after
    {"cTSExpenseReport_Clear", 0x499940, 32, 0xa1e38dae, reinterpret_cast<void *>(&cTSExpenseReportAdapters::Clear)},
    {"cTSExpenseReport_CopyFrom", 0x4998e0, 32, 0xa488ec63, reinterpret_cast<void *>(&cTSExpenseReportAdapters::CopyFrom)},
    {"cTSExpenseReport_GetIncome", 0x499a30, 15, 0x67b2810f, reinterpret_cast<void *>(&cTSExpenseReportAdapters::GetIncome)},
    {"cTSExpenseReport_GetExpense", 0x499a20, 16, 0xa24cb1d8, reinterpret_cast<void *>(&cTSExpenseReportAdapters::GetExpense)},
};
REGISTER_HOOKS(kHooks);

} // namespace
