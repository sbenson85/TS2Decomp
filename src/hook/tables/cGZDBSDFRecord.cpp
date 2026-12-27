#include "hook/hooks.h"
#include "gz/cGZDBSDFRecord.h"

namespace {

using A = cGZDBSDFRecordAdapters;

const HookSpec kHooks[] = {
    {"cGZDBSDFRecord_DeletingDestructor", 0x99eb00, 32, 0xc4c1d3ca, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cGZDBSDFRecord_QueryInterface", 0x9a2610, 32, 0x88010a45, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cGZDBSDFRecord_AddRef", 0x99f2e0, 8, 0xfec051dc, reinterpret_cast<void *>(&A::AddRef)},
    {"cGZDBSDFRecord_Release", 0x9a2780, 8, 0x918b25b7, reinterpret_cast<void *>(&A::Release)},
    {"cGZDBSDFRecord_GetSize", 0x9a1c50, 19, 0xca12e06b, reinterpret_cast<void *>(&A::GetSize)},
    {"cGZDBSDFRecord_GetFieldVoid", 0x9a1460, 32, 0xd12018e3, reinterpret_cast<void *>(&A::GetFieldVoid)},
    {"cGZDBSDFRecord_SetFieldVoid", 0x9a28d0, 32, 0x5c04c48e, reinterpret_cast<void *>(&A::SetFieldVoid)},
    {"cGZDBSDFRecord_ReadCounted", 0x9a2740, 32, 0x9452bd3e, reinterpret_cast<void *>(&A::ReadCounted)},
    {"cGZDBSDFRecord_WriteCounted", 0x9a2bd0, 32, 0x7b000bdf, reinterpret_cast<void *>(&A::WriteCounted)},
    {"cGZDBSDFRecord_GetPositionTo", 0x9a2ba0, 32, 0xaef1fc59, reinterpret_cast<void *>(&A::GetPositionTo)},
    {"cGZDBSDFRecord_SeekTo", 0x9a27e0, 32, 0x87686748, reinterpret_cast<void *>(&A::SeekTo)},
    {"cGZDBSDFRecord_Flush", 0x9a10d0, 25, 0xa43aa1e6, reinterpret_cast<void *>(&A::Flush)},
    {"cGZDBSDFRecord_GetPath", 0x9a1b00, 32, 0x89e7095e, reinterpret_cast<void *>(&A::GetPath)},
    {"cGZDBSDFRecord_GetFileName", 0x9a1a60, 32, 0x58687e81, reinterpret_cast<void *>(&A::GetFileName)},
    {"cGZDBSDFRecord_GetExtension", 0x9a13c0, 32, 0x7f118bc5, reinterpret_cast<void *>(&A::GetExtension)},
    {"cGZDBSDFRecord_OpenFile", 0x9a1c80, 32, 0xf0da01e8, reinterpret_cast<void *>(&A::OpenFile)},
    {"cGZDBSDFRecord_CloseFile", 0x99fa50, 32, 0x1729e028, reinterpret_cast<void *>(&A::CloseFile)},
    {"cGZDBSDFRecord_AbortFile", 0x99ed10, 32, 0x4a93703d, reinterpret_cast<void *>(&A::AbortFile)},
    // The serial face's slots (entered with the +4 subobject).
    {"cGZDBSDFRecord_AsPersistDBRecord", 0x99f330, 12, 0xbbbbe51c,
     reinterpret_cast<void *>(&A::AsPersistDBRecord)},
    {"cGZDBSDFRecord_SetSize", 0x9a2a40, 22, 0x220af6d1, reinterpret_cast<void *>(&A::SetSize)},
    {"cGZDBSDFRecord_GetPosition", 0x9a1b90, 19, 0x9e195382, reinterpret_cast<void *>(&A::GetPosition)},
    {"cGZDBSDFRecord_SeekAbsolute", 0x9a2820, 32, 0x717410ba, reinterpret_cast<void *>(&A::SeekAbsolute)},
    {"cGZDBSDFRecord_SeekRelative", 0x9a2860, 32, 0xd4646a39, reinterpret_cast<void *>(&A::SeekRelative)},
};
REGISTER_HOOKS(kHooks);

} // namespace
