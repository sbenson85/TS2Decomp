#include "hook/hooks.h"
#include "ts/cTSPersistDBSegmentT.h"

namespace {

using A = cTSPersistDBSegmentPackedFileAdapters;

// cTSPersistDBSegmentT<cTSPersistDBSegmentWithRollbackT<cGZDBSegmentPackedFile>> (src/ts/cTSPersistDBSegmentT.h):
// COM factory, deleting destructor, rollback overrides, key-translation slots, and per-type key status map.
// Folded bodies shared with unrelated classes (0x1d3da0, 0x1d4530) and compiler-emitted adjustor thunks are not hooked,
// except 0x1d46b3/0x1d46f3 which remain hooked as pre-existing entries (db/functions.jsonl marks thunk:false).
const HookSpec kHooks[] = {
    {"cTSPersistDBSegmentT_Create", 0x1d2b60, 32, 0x55e3893f, reinterpret_cast<void *>(&A::Create)},
    {"cTSPersistDBSegmentT_DeletingDestructor", 0x1d22b0, 32, 0xbe8aeeba, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSPersistDBSegmentT_QueryInterface", 0x1d4000, 32, 0xaeec9a36, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSPersistDBSegmentT_Shutdown", 0x1d4570, 32, 0xa12b7a52, reinterpret_cast<void *>(&A::Shutdown)},
    {"cTSPersistDBSegmentWithRollbackT_Compact", 0x1d29f0, 23, 0xeadc16bf, reinterpret_cast<void *>(&A::Compact)},
    {"cTSPersistDBSegmentT_Open", 0x1d3ee0, 32, 0xbee620be, reinterpret_cast<void *>(&A::Open)},
    {"cTSPersistDBSegmentWithRollbackT_Close", 0x1d26f0, 12, 0x467a1808, reinterpret_cast<void *>(&A::Close)},
    {"cTSPersistDBSegmentWithRollbackT_Flush", 0x1d3b10, 26, 0x7a2b47a1, reinterpret_cast<void *>(&A::Flush)},
    {"cTSPersistDBSegmentT_CloseRecord", 0x1d2700, 32, 0x79bf86a0, reinterpret_cast<void *>(&A::CloseRecord)},
    {"cTSPersistDBSegmentWithRollbackT_BeginRollback", 0x1d44d0, 28, 0x7fb99c97, reinterpret_cast<void *>(&A::BeginRollback)},
    {"cTSPersistDBSegmentWithRollbackT_IsUnchanged", 0x1d26a0, 27, 0x959d8adf, reinterpret_cast<void *>(&A::IsUnchanged)},
    {"cTSPersistDBSegmentWithRollbackT_EndRollback", 0x1d29c0, 32, 0x11ff215a, reinterpret_cast<void *>(&A::EndRollback)},
    {"cTSPersistDBSegmentWithRollbackT_Rollback", 0x1d2f30, 32, 0x01b5cc53, reinterpret_cast<void *>(&A::Rollback)},
    {"cTSPersistDBSegmentT_AddOnLoadKeyTranslation", 0x1d24b0, 32, 0x12f579cf, reinterpret_cast<void *>(&A::AddOnLoadKeyTranslation)},
    {"cTSPersistDBSegmentT_AddForSaveKeyTranslation", 0x1d2440, 32, 0x12f579cf, reinterpret_cast<void *>(&A::AddForSaveKeyTranslation)},
    {"cTSPersistDBSegmentT_TranslateKey", 0x1d45e0, 32, 0x5d97705c, reinterpret_cast<void *>(&A::TranslateKey)},
    {"cTSPersistDBSegmentT_MapKeyOnLoad", 0x1d4680, 32, 0x93f0796c, reinterpret_cast<void *>(&A::MapKeyOnLoad)},
    {"cTSPersistDBSegmentT_MapKeyForSave", 0x1d46c0, 32, 0xc751672a, reinterpret_cast<void *>(&A::MapKeyForSave)},
    {"cTSPersistDBSegmentT_MapKeyOnLoad_4", 0x1d46b3, 8, 0xd1d6610a, reinterpret_cast<void *>(&A::MapKeyOnLoadNamespace)},
    {"cTSPersistDBSegmentT_MapKeyForSave_4", 0x1d46f3, 8, 0xd1d6610a, reinterpret_cast<void *>(&A::MapKeyForSaveNamespace)},
    {"cTSPersistDBSegmentT_SetKeyStatus", 0x1d2600, 32, 0xbf932b77, reinterpret_cast<void *>(&A::SetKeyStatus)},
    {"cTSPersistDBSegmentT_GetKeyStatus", 0x1d4170, 32, 0xf70e44cf, reinterpret_cast<void *>(&A::GetKeyStatus)},
    {"cTSPersistDBSegmentWithRollbackT_Destructor", 0x1d20b0, 28, 0x399f5195, reinterpret_cast<void *>(&A::RollbackBaseDestructor)},
    {"cTSPersistDBSegmentWithRollbackT_DeletingDestructor", 0x1d23a0, 32, 0xfcfd2f4c, reinterpret_cast<void *>(&A::RollbackBaseDeletingDestructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
