#include "hook/hooks.h"
#include "ts/cTSNeighborhoodDataImportExportContext.h"

namespace {

using C = cTSNeighborhoodDataImportExportContext;
using A = cTSNeighborhoodDataImportExportContextAdapters;

// 0x472040 (the constructor) and 0x473be0 (the factory, reached from the cTSSimCOMDirector constructor) have no db names.
// 0x473f20 (GetClassId) is called directly by the cTSSimCOMDirector constructor.
// All other virtual slots are vtable-only and trapped ("in_effect": "callers").
const HookSpec kHooks[] = {
    {"cTSNeighborhoodDataImportExportContext_Construct", 0x472040, 32, 0xbfb48423, reinterpret_cast<void *>(&A::Construct)},
    {"cTSNeighborhoodDataImportExportContext_Create", 0x473be0, 32, 0x6d41c5b8, reinterpret_cast<void *>(&C::Create)},
    {"cTSNeighborhoodDataImportExportContext_GetClassId", 0x473f20, 6, 0x97019b2e, reinterpret_cast<void *>(&A::GetClassId)},
};
REGISTER_HOOKS(kHooks);

} // namespace
