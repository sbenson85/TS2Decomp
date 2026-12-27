#include "hook/hooks.h"
#include "hook/tables/cGZDBSerialRecordAsIGZFileAdapters.h"

namespace {

using A = cGZDBSerialRecordAsIGZFileAdapters;

const HookSpec kHooks[] = {
    {"cGZDBSerialRecordAsIGZFile_QueryInterface", 0x9adad0, 32, 0x872c2d47, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cGZDBSerialRecordAsIGZFile_Release", 0x9af990, 32, 0xce3b402f, reinterpret_cast<void *>(&A::Release)},
    {"cGZDBSerialRecordAsIGZFile_SetRecord", 0x9afcd0, 32, 0xec897e5b, reinterpret_cast<void *>(&A::SetRecord)},
    {"cGZDBSerialRecordAsIGZFile_Close", 0x9a8090, 32, 0x04a1ab98, reinterpret_cast<void *>(&A::Close)},
    {"cGZDBSerialRecordAsIGZFile_Position", 0x9ada80, 19, 0xc2c37252, reinterpret_cast<void *>(&A::Position)},
    {"cGZDBSerialRecordAsIGZFile_Length", 0x9ad730, 18, 0x0ae0c3a1, reinterpret_cast<void *>(&A::Length)},
    {"cGZDBSerialRecordAsIGZFile_SetLength", 0x9b01e0, 22, 0x559be894, reinterpret_cast<void *>(&A::SetLength)},
    {"cGZDBSerialRecordAsIGZFile_SeekToBegin", 0x9afbe0, 32, 0xb63fe668, reinterpret_cast<void *>(&A::SeekToBegin)},
    {"cGZDBSerialRecordAsIGZFile_SeekToEnd", 0x9afc10, 32, 0x418ff86e, reinterpret_cast<void *>(&A::SeekToEnd)},
    {"cGZDBSerialRecordAsIGZFile_SeekToRelativePosition", 0x9afc80, 32, 0x30fd3194, reinterpret_cast<void *>(&A::SeekToRelativePosition)},
    {"cGZDBSerialRecordAsIGZFile_SeekToPosition", 0x9afc50, 32, 0xe70980b0, reinterpret_cast<void *>(&A::SeekToPosition)},
    {"cGZDBSerialRecordAsIGZFile_Seek", 0x9af9c0, 32, 0x2bd2c473, reinterpret_cast<void *>(&A::Seek)},
    {"cGZDBSerialRecordAsIGZFile_Read", 0x9ae4e0, 19, 0xf0aef712, reinterpret_cast<void *>(&A::Read)},
    {"cGZDBSerialRecordAsIGZFile_ReadWithCount", 0x9af930, 32, 0x858335f7, reinterpret_cast<void *>(&A::ReadWithCount)},
    {"cGZDBSerialRecordAsIGZFile_Write", 0x9b1180, 22, 0xed1b8216, reinterpret_cast<void *>(&A::Write)},
    {"cGZDBSerialRecordAsIGZFile_vf6", 0x9a7b30, 32, 0x59f15211, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cGZDBSerialRecordAsIGZFile_WriteWithCount", 0x9b26b0, 32, 0x1223dcce, reinterpret_cast<void *>(&A::WriteWithCount)},
    {"cGZDBSerialRecordAsIGZFile_GetOpenModes", 0x9ac800, 32, 0x6f95d197, reinterpret_cast<void *>(&A::GetOpenModes)},
    {"cGZDBSerialRecordAsIGZFile_GetPath_1", 0x9ac870, 32, 0xad695db2, reinterpret_cast<void *>(&A::GetPath)},
};
REGISTER_HOOKS(kHooks);

} // namespace
