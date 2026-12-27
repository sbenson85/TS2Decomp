#include "hook/hooks.h"
#include "gz/cGZPersistDBSegmentMultiPackedFiles.h"

namespace {

using A = cGZPersistDBSegmentMultiPackedFilesAdapters;

const HookSpec kHooks[] = {
    {"cGZPersistDBSegmentMultiPackedFiles_QueryInterface", 0x9b9950, 32, 0x41df9a54, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cGZPersistDBSegmentMultiPackedFiles_Shutdown", 0x9b9a60, 26, 0x51262643, reinterpret_cast<void *>(&A::Shutdown)},
    {"cGZPersistDBSegmentMultiPackedFiles_GetPath", 0x9b9630, 20, 0x76cb78b2, reinterpret_cast<void *>(&A::GetPath)},
    {"cGZPersistDBSegmentMultiPackedFiles_SetPath", 0x9b9a20, 29, 0x1897c64e, reinterpret_cast<void *>(&A::SetPath)},
    {"cGZPersistDBSegmentMultiPackedFiles_SetSegmentID", 0x9b9a50, 14, 0x22573a57, reinterpret_cast<void *>(&A::SetSegmentID)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf44", 0x9b9400, 6, 0x7788ac4f, reinterpret_cast<void *>(&A::DoGetRecordCount)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf45", 0x9b9460, 32, 0xa0f16a23, reinterpret_cast<void *>(&A::DoGetResourceKeyList)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf24_7", 0x9b9660, 10, 0x913a511f, reinterpret_cast<void *>(&A::ItemCount)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf24_8", 0x9b9650, 13, 0xab1e709e, reinterpret_cast<void *>(&A::ItemAt)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf35", 0x9b9570, 32, 0x5280835c, reinterpret_cast<void *>(&A::DoTestForRecord)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf36", 0x9b9410, 32, 0xeb722a43, reinterpret_cast<void *>(&A::DoGetRecordSize)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf37", 0x9b94b0, 32, 0x76454f46, reinterpret_cast<void *>(&A::DoOpenRecord)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf39", 0x9b93a0, 32, 0xae5ecb7a, reinterpret_cast<void *>(&A::DoCloseRecord)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf40", 0x9b9340, 32, 0xae5ecb7a, reinterpret_cast<void *>(&A::DoAbortRecord)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf42", 0x9b9510, 32, 0x76a9fcf1, reinterpret_cast<void *>(&A::DoReadRecord)},
    {"cGZPersistDBSegmentMultiPackedFiles_Close", 0x9b91b0, 32, 0x6c572825, reinterpret_cast<void *>(&A::Close)},
    {"cGZPersistDBSegmentMultiPackedFiles_Construct", 0x9b8df0, 32, 0x96f58cec, reinterpret_cast<void *>(&A::Construct)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf33", 0x9b8ef0, 32, 0x81eff32f, reinterpret_cast<void *>(&A::DeletingDestructor)},
    // 0x1fc2f0 reads as MSVC's own hash table clear (list, bucket vector, std::fill). The row predates the class
    // conversion and is kept as it was; whether library code should stay hooked is an open question.
    {"MultiPackedFilesTable_Clear", 0x1fc2f0, 32, 0xd3bef977, reinterpret_cast<void *>(&A::ClearIndex)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf24_6", 0x9b95c0, 32, 0x05b96e30, reinterpret_cast<void *>(&A::GetItem)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf24_10", 0x9b99a0, 32, 0x2aaff17d, reinterpret_cast<void *>(&A::RemoveItem)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf24_5", 0x9b92d0, 32, 0xf11aa261, reinterpret_cast<void *>(&A::SumPackedFiles)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf24_3", 0x9b9a40, 9, 0xe42fb2e6, reinterpret_cast<void *>(&A::SetPattern)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf24_0", 0x9b997f, 8, 0xef141c52, reinterpret_cast<void *>(&A::FaceQueryInterface)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf24_1", 0x9b9012, 8, 0x9a56b356, reinterpret_cast<void *>(&A::FaceAddRef)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf24_2", 0x9b9995, 8, 0x70820497, reinterpret_cast<void *>(&A::FaceRelease)},
    {"cGZPersistDBSegmentMultiPackedFiles_Open", 0x9b9670, 32, 0x604fefed, reinterpret_cast<void *>(&A::Open)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf24_4", 0x9b9230, 32, 0x1a8e1be8, reinterpret_cast<void *>(&A::AddPackedFile)},
    {"cGZPersistDBSegmentMultiPackedFiles_vf24_9", 0x9b9020, 32, 0x9400e696, reinterpret_cast<void *>(&A::AddItem)},
    {"cGZPersistDBSegmentMultiPackedFiles_Create", 0x9b30b0, 27, 0xbf679bed, reinterpret_cast<void *>(&cGZPersistDBSegmentMultiPackedFiles::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
