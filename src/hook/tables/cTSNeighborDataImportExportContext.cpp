#include "hook/hooks.h"
#include "ts/cTSNeighborDataImportExportContext.h"

namespace {

using A = cTSNeighborDataImportExportContextAdapters;

// 0x46fb80 is the factory (no db name: reached only from the cTSSimCOMDirector constructor).
// 0x46fcf0 (GetClassId) is called directly by the cTSSimCOMDirector constructor.
// All other slots are vtable-only and trapped ("in_effect": "callers").
const HookSpec kHooks[] = {
    {"cTSNeighborDataImportExportContext_Create", 0x46fb80, 32, 0x202f3ee5,
     reinterpret_cast<void *>(&cTSNeighborDataImportExportContext::Create)},
    {"cTSNeighborDataImportExportContext_GetClassId", 0x46fcf0, 6, 0x6d70dd3e, reinterpret_cast<void *>(&A::GetClassId)},
};
REGISTER_HOOKS(kHooks);

} // namespace
