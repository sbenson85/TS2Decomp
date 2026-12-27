#include "hook/hooks.h"
#include "gz/cGZDBReadRecord.h"

namespace {

using A = cGZDBReadRecordAdapters;

const HookSpec kHooks[] = {
    {"cGZDBReadRecordPackedFile_Construct", 0x9a6de0, 32, 0x7a1e0300, const_cast<uint8_t *>(&cGZDBReadRecordPackedFile_Constructor)},
    {"cGZDBReadRecordPackedFile_DeletingDestructor", 0x9a78e0, 32, 0x55ae9e07, reinterpret_cast<void *>(&A::FileDeletingDestructor)},
    {"cGZDBReadRecordPackedFile_GetFieldVoid", 0x9abc70, 32, 0x377e3bb6, reinterpret_cast<void *>(&A::FileGetFieldVoid)},
    {"cGZDBReadRecordPackedFile_SetFieldVoid", 0x9afdf0, 29, 0x208de305, reinterpret_cast<void *>(&A::FileSetFieldVoid)},
    {"cGZDBRecordPackedFile_Seek", 0x9afa20, 32, 0xe58c105f, reinterpret_cast<void *>(&A::FileSeekAbsolute)},
    {"cGZDBReadRecordPackedFile_SeekRelative", 0x9afb10, 32, 0x62f5304d, reinterpret_cast<void *>(&A::FileSeekRelative)},
    {"cGZDBReadRecordPackedFile_vf62", 0x9a9ff0, 32, 0xbc5a86d4, reinterpret_cast<void *>(&A::FileInvalidate)},
    {"cGZDBReadRecordPackedFile_vf64", 0x9af120, 32, 0xb19a839b, reinterpret_cast<void *>(&A::FileReadSource)},
    {"cGZDBReadRecordPackedFile_vf65", 0x9ae500, 32, 0x30f88c0c, reinterpret_cast<void *>(&A::FileReadBuffered)},
    {"cGZDBReadRecordPackedFile_vf66", 0x9a8050, 32, 0x9ed125db, reinterpret_cast<void *>(&A::FileCachedRemaining)},
    {"cGZDBReadRecordRAM_Construct", 0x9a6e60, 32, 0x6a759fea, const_cast<uint8_t *>(&cGZDBReadRecordRAM_Constructor)},
    {"cGZDBReadRecordRAM_DeletingDestructor", 0x9a7950, 32, 0x3c2f8000, reinterpret_cast<void *>(&A::RAMDeletingDestructor)},
    {"cGZDBReadRecordRAM_GetFieldVoid", 0x9abd20, 32, 0x142de4a2, reinterpret_cast<void *>(&A::RAMGetFieldVoid)},
    {"cGZDBReadRecordRAM_SetFieldVoid", 0x9afe20, 32, 0x261b8620, reinterpret_cast<void *>(&A::RAMSetFieldVoid)},
    {"cGZDBReadRecordRAM_SeekRelative", 0x9afb50, 32, 0x3482850a, reinterpret_cast<void *>(&A::RAMSeekRelative)},
    {"cGZDBReadRecordRAM_vf62", 0x9aa020, 32, 0x8d5e3617, reinterpret_cast<void *>(&A::RAMInvalidate)},
};
REGISTER_HOOKS(kHooks);

} // namespace
