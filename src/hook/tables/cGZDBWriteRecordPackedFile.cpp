#include "hook/hooks.h"
#include "gz/cGZDBWriteRecordPackedFile.h"

namespace {

using A = cGZDBWriteRecordPackedFileAdapters;

const HookSpec kHooks[] = {
    {"cGZDBWriteRecordPackedFile_Construct", 0x9a70f0, 32, 0x27d15ca0, const_cast<uint8_t *>(&cGZDBWriteRecordPackedFile_Constructor)},
    {"cGZDBWriteRecordPackedFile_DeletingDestructor", 0x9a7b80, 32, 0x6f3ea86b, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cGZDBWriteRecordPackedFile_GetFieldVoid", 0x9abd70, 32, 0xf038fa65, reinterpret_cast<void *>(&A::GetFieldVoid)},
    {"cGZDBWriteRecordPackedFile_SetFieldVoid", 0x9afe70, 32, 0xfddb5d91, reinterpret_cast<void *>(&A::SetFieldVoid)},
    {"cGZDBWriteRecordPackedFile_GetSize", 0x9acb80, 32, 0x827ec226, reinterpret_cast<void *>(&A::GetSize)},
    {"cGZDBWriteRecordPackedFile_SetSize", 0x9b0360, 32, 0xd00e3c8d, reinterpret_cast<void *>(&A::SetSize)},
    {"cGZDBWriteRecordPackedFile_GetPosition", 0x9ac910, 32, 0x2355a108, reinterpret_cast<void *>(&A::GetPosition)},
    {"cGZDBWriteRecordPackedFile_SeekAbsolute", 0x9afac0, 32, 0xe1e5f6e0, reinterpret_cast<void *>(&A::SeekAbsolute)},
    {"cGZDBWriteRecordPackedFile_SeekRelative", 0x9afb90, 32, 0x8cf661ae, reinterpret_cast<void *>(&A::SeekRelative)},
    {"cGZDBWriteRecordPackedFile_Close", 0x9aa070, 32, 0x14c8b8f3, reinterpret_cast<void *>(&A::Invalidate)},
    {"cGZDBWriteRecordPackedFile_FlushToSegment", 0x9b2550, 32, 0x7385ce0e, reinterpret_cast<void *>(&A::FlushToSegment)},
};
REGISTER_HOOKS(kHooks);

} // namespace
