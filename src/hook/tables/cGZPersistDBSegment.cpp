#include "hook/hooks.h"
#include "gz/cGZPersistDBSegment.h"

namespace {

using A = cGZPersistDBSegmentAdapters;

const HookSpec kHooks[] = {
    {"cGZPersistDBSegment_Construct", 0x99b790, 32, 0xcd29b122, const_cast<uint8_t *>(&cGZPersistDBSegment_Constructor)},
    {"cGZPersistDBSegment_Destruct", 0x99b8e0, 32, 0x841875ad, const_cast<uint8_t *>(&cGZPersistDBSegment_Destructor)},
    {"cGZPersistDBSegment_DeletingDestructor", 0x99b990, 32, 0x841875ad, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cGZPersistDBSegment_QueryInterface", 0x99cf70, 32, 0x6622fcc0, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cGZPersistDBSegment_Release", 0x99d070, 32, 0x52830c36, reinterpret_cast<void *>(&A::Release)},
    {"cGZPersistDBSegment_Shutdown", 0x99de70, 32, 0xbf7e046d, reinterpret_cast<void *>(&A::Shutdown)},
    {"cGZPersistDBSegment_Lock", 0x99cef0, 12, 0x39371115, reinterpret_cast<void *>(&A::Lock)},
    {"cGZPersistDBSegment_Unlock", 0x99def0, 12, 0x73e1aead, reinterpret_cast<void *>(&A::Unlock)},
    {"cGZPersistDBSegment_SetSegmentCache", 0x1d4540, 32, 0xe02f4625, reinterpret_cast<void *>(&A::SetSegmentCache)},
    {"cGZPersistDBSegment_GetRecordCount", 0x99ce10, 32, 0xc989a5b6, reinterpret_cast<void *>(&A::GetRecordCount)},
    {"cGZPersistDBSegment_GetRecordSize", 0x99ce40, 32, 0x06349c2a, reinterpret_cast<void *>(&A::GetRecordSize)},
    {"cGZPersistDBSegment_GetSegmentChangeID", 0x99ceb0, 32, 0x371ccad0, reinterpret_cast<void *>(&A::GetSegmentChangeID)},
    {"cGZPersistDBSegment_GetRecordChangeID", 0x99cdd0, 32, 0x770dcce9, reinterpret_cast<void *>(&A::GetRecordChangeID)},
    {"cGZPersistDBSegment_SetNamespace", 0x99dd70, 32, 0xb874ace1, reinterpret_cast<void *>(&A::SetNamespace)},
    {"cGZPersistDBSegment_GetNamespace", 0x99cd90, 32, 0x78ebb688, reinterpret_cast<void *>(&A::GetNamespace)},
    {"cGZPersistDBSegment_Destroy", 0x99bba0, 15, 0x218b5f9d, reinterpret_cast<void *>(&A::Destroy)},
    {"cGZPersistDBSegment_DoGetRecordChangeID", 0x99bb70, 32, 0x0c9c653d, reinterpret_cast<void *>(&A::DoGetRecordChangeID)},
    {"cGZPersistDBSegment_DoGetNamespace", 0x99bb50, 31, 0x39a728c9, reinterpret_cast<void *>(&A::DoGetNamespace)},
    {"cGZPersistDBSegment_GetResourceKeyList", 0x99ce70, 32, 0xef181ec8, reinterpret_cast<void *>(&A::GetResourceKeyList)},
    {"cGZPersistDBSegment_TestForRecord", 0x99deb0, 32, 0x82936fd0, reinterpret_cast<void *>(&A::TestForRecord)},
    {"cGZPersistDBSegment_AbortRecord", 0x99ba10, 32, 0x2c4a18c9, reinterpret_cast<void *>(&A::AbortRecord)},
    {"cGZPersistDBSegment_CloseRecord", 0x99ba90, 32, 0xfe285efb, reinterpret_cast<void *>(&A::CloseRecord)},
    {"cGZPersistDBSegment_CreateNewRecord", 0x99bad0, 32, 0x585df480, reinterpret_cast<void *>(&A::CreateNewRecord)},
    {"cGZPersistDBSegment_DeleteRecord", 0x99bb10, 32, 0xa8001633, reinterpret_cast<void *>(&A::DeleteRecord)},
    {"cGZPersistDBSegment_OpenRecord", 0x99cf00, 32, 0x59d9a401, reinterpret_cast<void *>(&A::OpenRecord)},
    {"cGZPersistDBSegment_ReadRecord", 0x99d010, 32, 0xca878582, reinterpret_cast<void *>(&A::ReadRecord)},
    {"cGZPersistDBSegment_WriteRecord", 0x99df00, 32, 0x59d9a401, reinterpret_cast<void *>(&A::WriteRecord)},
};
REGISTER_HOOKS(kHooks);

} // namespace
