#include "hook/hooks.h"
#include "ts/cTSPersistDBSegmentInfo.h"

namespace {

using A = cTSPersistDBSegmentInfoAdapters;

// Not hooked: the folded slots 1-6, 8, 13 and 19 of the primary vtable and slots 1, 2 of the +4 vtable (0x1dab20,
// 0x1e3970, 0x145770, 0x147780, 0x1c6e40, 0x1e0950, 0x1dff70, 0x149c60, 0x1e5370, 0x1dab28, 0x1e3978): other classes
// share their bytes.
const HookSpec kHooks[] = {
    {"cTSPersistDBSegmentInfo_Create", 0x1df210, 32, 0x4c5c8837, reinterpret_cast<void *>(&cTSPersistDBSegmentInfo::Create)},
    {"cTSPersistDBSegmentInfo_DeletingDestructor", 0x1da210, 32, 0x9a8bdca1, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSPersistDBSegmentInfo_vf4_3", 0x1da04b, 8, 0x7e21a55c, reinterpret_cast<void *>(&A::DeletingDestructorThunk)},
    {"cTSPersistDBSegmentInfo_QueryInterface", 0x1e2e10, 32, 0xc2d208bd, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSPersistDBSegmentInfo_QueryInterface_4", 0x1e2e48, 8, 0xe6089138, reinterpret_cast<void *>(&A::QueryInterfaceThunk)},
    {"cTSPersistDBSegmentInfo_vf7", 0x1e0540, 5, 0x47eaa867, reinterpret_cast<void *>(&A::GetGroup)},
    {"cTSPersistDBSegmentInfo_vf9", 0x1dcc40, 17, 0x3d3c83c2, reinterpret_cast<void *>(&A::TestFlags)},
    {"cTSPersistDBSegmentInfo_SetFromFilePath", 0x1e0a60, 32, 0x7a038bbb, reinterpret_cast<void *>(&A::SetFromFilePath)},
    {"cTSPersistDBSegmentInfo_vf11", 0x1e0c20, 32, 0x30d2b97f, reinterpret_cast<void *>(&A::SetFromText)},
    {"cTSPersistDBSegmentInfo_SetInfo", 0x1e0bd0, 32, 0x8383ec51, reinterpret_cast<void *>(&A::SetInfo)},
    {"cTSPersistDBSegmentInfo_SetPath", 0x1e4f40, 32, 0xff7449d4, reinterpret_cast<void *>(&A::SetPath)},
    {"cTSPersistDBSegmentInfo_vf15", 0x1e4f20, 30, 0x4efb91a5, reinterpret_cast<void *>(&A::SetPathFromString)},
    {"cTSPersistDBSegmentInfo_SetFolderAndName", 0x1e5090, 32, 0xadadc698, reinterpret_cast<void *>(&A::SetFolderAndName)},
    {"cTSPersistDBSegmentInfo_vf17", 0x1e4dc0, 9, 0x35f5fd8f, reinterpret_cast<void *>(&A::SetName)},
    {"cTSPersistDBSegmentInfo_vf18", 0x1e4db0, 9, 0x5e9eac7b, reinterpret_cast<void *>(&A::AssignName)},
    {"cTSPersistDBSegmentInfo_vf20", 0x1e5250, 12, 0x221e953a, reinterpret_cast<void *>(&A::SetGroup)},
    {"cTSPersistDBSegmentInfo_vf21", 0x1e4d70, 32, 0x0451039c, reinterpret_cast<void *>(&A::ChangeFlags)},
    {"cTSPersistDBSegmentInfo_UpdateGroupFromFolder", 0x1e52f0, 32, 0x258f3a68, reinterpret_cast<void *>(&A::UpdateGroupFromFolder)},
    {"cTSPersistDBSegmentInfo_FindExpansionPathIndex", 0xb391b0, 32, 0x974698d7, reinterpret_cast<void *>(&cTSPersistDBSegmentInfo::FindExpansionPathIndex)},
    {"cTSPersistDBSegmentInfo_IsBaseOrUserDataPath", 0xb394d0, 32, 0xafc4e20e, reinterpret_cast<void *>(&cTSPersistDBSegmentInfo::IsBaseOrUserDataPath)},
};
REGISTER_HOOKS(kHooks);

} // namespace
