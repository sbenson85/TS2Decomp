#include "hook/hooks.h"
#include "ts/cTSPersistDBSegmentDirectoryFilesT.h"

namespace {

using A = cTSPersistDBSegmentDirectoryFilesAdapters;

// cTSPersistDBSegmentDirectoryFilesT<cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>> and its
// rollback specialization (src/ts/cTSPersistDBSegmentDirectoryFilesT.h): COM factory, destructors, rollback lifecycle,
// Do* record overrides, logging, and per-type key status map.
// Folded shared_vf_* bodies shared across unrelated classes (0x1d3f80, 0x1d44f0, 0x1d3db0, 0x1d3ae0, 0x67ef90,
// 0x1d3aa0) and compiler-emitted adjustor thunks are not hooked.
const HookSpec kHooks[] = {
    {"cTSPersistDBSegmentDirectoryFilesT_Create", 0x1d2a10, 32, 0x35b07b41, reinterpret_cast<void *>(&A::Create)},
    {"cTSPersistDBSegmentDirectoryFilesT_DeletingDestructor", 0x1d2250, 32, 0x70b080cd, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSPersistDBSegmentWithRollbackDir_DeletingDestructor", 0x1d2370, 32, 0x2e2c41ac, reinterpret_cast<void *>(&A::RollbackDeletingDestructor)},
    {"cTSPersistDBSegmentWithRollbackDir_Destructor", 0x1d2010, 32, 0x2c6c1d57, reinterpret_cast<void *>(&A::RollbackDestructor)},
    {"cTSPersistDBSegmentDirectoryFilesT_QueryInterface", 0x1d3f90, 32, 0x9304a92e, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSPersistDBSegmentWithRollbackDir_QueryInterface", 0x1d4080, 32, 0xdf686223, reinterpret_cast<void *>(&A::RollbackQueryInterface)},
    {"cTSPersistDBSegmentDirectoryFilesT_Log", 0x1d3f50, 32, 0x1050c4c5, reinterpret_cast<void *>(&A::Log)},
    {"cTSPersistDBSegmentWithRollbackDir_Shutdown", 0x1d45a0, 26, 0x2045958a, reinterpret_cast<void *>(&A::Shutdown)},
    {"cTSPersistDBSegmentWithRollbackDir_Flush", 0x1d3af0, 24, 0x23b01105, reinterpret_cast<void *>(&A::Flush)},
    {"cTSPersistDBSegmentWithRollbackDir_DoTestForRecord", 0x1d39c0, 32, 0xc4efbced, reinterpret_cast<void *>(&A::DoTestForRecord)},
    {"cTSPersistDBSegmentWithRollbackDir_DoGetRecordSize", 0x1d33d0, 32, 0x4317ed63, reinterpret_cast<void *>(&A::DoGetRecordSize)},
    {"cTSPersistDBSegmentWithRollbackDir_DoOpenRecord", 0x1d36c0, 32, 0x5b880fc0, reinterpret_cast<void *>(&A::DoOpenRecord)},
    {"cTSPersistDBSegmentWithRollbackDir_DoCreateNewRecord", 0x1d3170, 32, 0x1d826d3e, reinterpret_cast<void *>(&A::DoCreateNewRecord)},
    {"cTSPersistDBSegmentWithRollbackDir_DoCloseRecord", 0x1d3100, 32, 0x17d328db, reinterpret_cast<void *>(&A::DoCloseRecord)},
    {"cTSPersistDBSegmentWithRollbackDir_DoAbortRecord", 0x1d3090, 32, 0x17d328db, reinterpret_cast<void *>(&A::DoAbortRecord)},
    {"cTSPersistDBSegmentWithRollbackDir_DoDeleteRecord", 0x1d3240, 32, 0x584e135d, reinterpret_cast<void *>(&A::DoDeleteRecord)},
    {"cTSPersistDBSegmentWithRollbackDir_DoReadRecord", 0x1d38f0, 32, 0x890eca85, reinterpret_cast<void *>(&A::DoReadRecord)},
    {"cTSPersistDBSegmentWithRollbackDir_DoWriteRecord", 0x1d3a70, 32, 0x7b42e9de, reinterpret_cast<void *>(&A::DoWriteRecord)},
    {"cTSPersistDBSegmentWithRollbackDir_DoGetResourceKeyList", 0x1d3430, 32, 0xb82c9d60, reinterpret_cast<void *>(&A::DoGetResourceKeyList)},
    {"cTSPersistDBSegmentWithRollbackDir_GetPersistDBSegment", 0x1d26c0, 18, 0x88602196, reinterpret_cast<void *>(&A::GetPersistDBSegment)},
    {"cTSPersistDBSegmentWithRollbackDir_BeginRollback", 0x1d4220, 32, 0xd373c7f5, reinterpret_cast<void *>(&A::BeginRollback)},
    {"cTSPersistDBSegmentWithRollbackDir_IsUnchanged", 0x1d2680, 27, 0xdc87569c, reinterpret_cast<void *>(&A::IsUnchanged)},
    {"cTSPersistDBSegmentWithRollbackDir_EndRollback", 0x1d27c0, 32, 0x76798fee, reinterpret_cast<void *>(&A::EndRollback)},
    {"cTSPersistDBSegmentWithRollbackDir_Rollback", 0x1d2d50, 32, 0xf8014733, reinterpret_cast<void *>(&A::Rollback)},
    {"cTSPersistDBSegmentDirectoryFilesT_GetSegmentGroup", 0x1d3b40, 15, 0x649a98d0, reinterpret_cast<void *>(&A::GetSegmentGroup)},
    {"cTSPersistDBSegmentDirectoryFilesT_MapKey", 0x1d4660, 23, 0xbb255f77, reinterpret_cast<void *>(&A::MapKey)},
    {"cTSPersistDBSegmentDirectoryFilesT_SetKeyStatus", 0x1d2580, 32, 0x8cd3ebef, reinterpret_cast<void *>(&A::SetKeyStatus)},
    {"cTSPersistDBSegmentDirectoryFilesT_GetKeyStatus", 0x1d4120, 32, 0x1a665a44, reinterpret_cast<void *>(&A::GetKeyStatus)},
};
REGISTER_HOOKS(kHooks);

} // namespace
