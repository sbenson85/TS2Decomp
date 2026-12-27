#include "hook/hooks.h"
#include "ts/cTSFamilyDataImportExportContext.h"

namespace {

using A = cTSFamilyDataImportExportContextAdapters;

// 0x470bf0 is the factory (no db name: reached only from the cTSSimCOMDirector constructor).
// 0x470d30 (GetClassId) is called directly by the cTSSimCOMDirector constructor.
// All other slots are vtable-only and trapped ("in_effect": "callers").
const HookSpec kHooks[] = {
    {"cTSFamilyDataImportExportContext_Create", 0x470bf0, 32, 0xe67b5f98,
     reinterpret_cast<void *>(&cTSFamilyDataImportExportContext::Create)},
    {"cTSFamilyDataImportExportContext_GetClassId", 0x470d30, 6, 0x3d52228b,
     reinterpret_cast<void *>(&A::GetClassId)},
};
REGISTER_HOOKS(kHooks);

} // namespace
