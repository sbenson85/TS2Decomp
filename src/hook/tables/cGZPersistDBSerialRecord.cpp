#include "hook/hooks.h"
#include "gz/cGZPersistDBRecord.h"
#include "gz/cGZPersistDBSerialRecord.h"

namespace {

using A = cGZPersistDBSerialRecordAdapters;

const HookSpec kHooks[] = {
    {"cGZPersistDBSerialRecord_QueryInterface", 0x99cfa0, 32, 0xb0bb8fce, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cGZPersistDBSerialRecord_AddRef", 0x97b790, 9, 0x580d09c1, reinterpret_cast<void *>(&A::AddRef)},
    {"cGZPersistDBSerialRecord_Release", 0x99d0a0, 31, 0x219be540, reinterpret_cast<void *>(&A::Release)},
    {"cGZPersistDBSerialRecord_GetFieldUint8_1", 0x99beb0, 7, 0xf3e04623, reinterpret_cast<void *>(&A::GetFieldUint8Array)},
    {"cGZPersistDBSerialRecord_GetFieldUint8_2", 0x99bea0, 16, 0x7a8d518e, reinterpret_cast<void *>(&A::GetFieldUint8)},
    {"cGZPersistDBSerialRecord_GetFieldUint16_1", 0x99bcc0, 32, 0x3bee5dc3, reinterpret_cast<void *>(&A::GetFieldUint16Array)},
    {"cGZPersistDBSerialRecord_GetFieldUint16_2", 0x99bc80, 32, 0x00a29a77, reinterpret_cast<void *>(&A::GetFieldUint16)},
    {"cGZPersistDBSerialRecord_GetFieldUint32_1", 0x99bd60, 32, 0x6339c029, reinterpret_cast<void *>(&A::GetFieldUint32Array)},
    {"cGZPersistDBSerialRecord_GetFieldUint32_2", 0x99bd20, 32, 0xeeee68cf, reinterpret_cast<void *>(&A::GetFieldUint32)},
    {"cGZPersistDBSerialRecord_GetFieldUint64_1", 0x99be20, 32, 0x4602dfc2, reinterpret_cast<void *>(&A::GetFieldUint64Array)},
    {"cGZPersistDBSerialRecord_GetFieldUint64_2", 0x99bdc0, 32, 0x38b2b215, reinterpret_cast<void *>(&A::GetFieldUint64)},
    {"cGZPersistDBSerialRecord_GetFieldFloat32_1", 0x99bbc0, 18, 0x6e3d76cb, reinterpret_cast<void *>(&A::GetFieldFloat32Array)},
    {"cGZPersistDBSerialRecord_GetFieldFloat32_2", 0x99bbb0, 16, 0x67a2e29d, reinterpret_cast<void *>(&A::GetFieldFloat32)},
    {"cGZPersistDBSerialRecord_GetFieldFloat64_1", 0x99bbf0, 18, 0x81ff1df5, reinterpret_cast<void *>(&A::GetFieldFloat64Array)},
    {"cGZPersistDBSerialRecord_GetFieldFloat64_2", 0x99bbe0, 16, 0xfd185b66, reinterpret_cast<void *>(&A::GetFieldFloat64)},
    {"cGZPersistDBSerialRecord_GetFieldResKey", 0x99bc10, 32, 0x8c100707, reinterpret_cast<void *>(&A::GetFieldResKey)},
    {"cGZPersistDBSerialRecord_SetFieldResKey", 0x99d140, 32, 0xbc863527, reinterpret_cast<void *>(&A::SetFieldResKey)},
    {"cGZPersistDBSerialRecord_SetFieldUint8_2", 0x99d540, 20, 0x09649a29, reinterpret_cast<void *>(&A::SetFieldUint8)},
    {"cGZPersistDBSerialRecord_SetFieldUint8_1", 0x99d560, 10, 0x39573c78, reinterpret_cast<void *>(&A::SetFieldUint8Array)},
    {"cGZPersistDBSerialRecord_SetFieldUint16_2", 0x99d5c0, 32, 0x1e4449fc, reinterpret_cast<void *>(&A::SetFieldUint16)},
    {"cGZPersistDBSerialRecord_SetFieldUint16_1", 0x99d1d0, 32, 0x00570d6a, reinterpret_cast<void *>(&A::SetFieldUint16Array)},
    {"cGZPersistDBSerialRecord_SetFieldSint16_2", 0x99d190, 32, 0x1e4449fc, reinterpret_cast<void *>(&A::SetFieldSint16)},
    {"cGZPersistDBSerialRecord_SetFieldUint32_2", 0x99d2b0, 32, 0xb74a5c43, reinterpret_cast<void *>(&A::SetFieldUint32)},
    {"cGZPersistDBSerialRecord_SetFieldUint32_1", 0x99d2f0, 32, 0xfe237234, reinterpret_cast<void *>(&A::SetFieldUint32Array)},
    {"cGZPersistDBSerialRecord_SetFieldUint64_2", 0x99d600, 32, 0x69be8334, reinterpret_cast<void *>(&A::SetFieldUint64)},
    {"cGZPersistDBSerialRecord_SetFieldUint64_1", 0x99d3d0, 32, 0x7b3d5801, reinterpret_cast<void *>(&A::SetFieldUint64Array)},
    {"cGZPersistDBSerialRecord_SetFieldFloat32_2", 0x99d0c0, 20, 0x144b293a, reinterpret_cast<void *>(&A::SetFieldFloat32)},
    {"cGZPersistDBSerialRecord_SetFieldFloat32_1", 0x99d0e0, 21, 0xb9822567, reinterpret_cast<void *>(&A::SetFieldFloat32Array)},
    {"cGZPersistDBSerialRecord_SetFieldFloat64_2", 0x99d100, 20, 0x2244dfcd, reinterpret_cast<void *>(&A::SetFieldFloat64)},
    {"cGZPersistDBSerialRecord_SetFieldFloat64_1", 0x99d120, 21, 0x6414fce2, reinterpret_cast<void *>(&A::SetFieldFloat64Array)},
    {"cGZPersistDBSerialRecord_SetFieldSint64", 0x99d4d0, 32, 0x7fbf3b53, reinterpret_cast<void *>(&A::SetFieldSint64)},
    {"cGZPersistDBSerialRecord_SetFieldString", 0x99d570, 32, 0x4642bbc0, reinterpret_cast<void *>(&A::SetFieldString)},
    {"cGZPersistDBSerialRecord_GetFieldBlob", 0x99cd60, 24, 0xcf9d9fb8, reinterpret_cast<void *>(&A::GetFieldBlob)},
    {"cGZPersistDBSerialRecord_SetFieldBlob", 0x99dd40, 27, 0x1686a73e, reinterpret_cast<void *>(&A::SetFieldBlob)},
    {"cGZPersistDBSerialRecord_SetFieldStringThenOStream", 0x99b930, 22, 0x20d0127e, reinterpret_cast<void *>(&A::SetFieldStringThenOStream)},
    {"cGZPersistDBSerialRecord_GetOStream", 0x99b950, 6, 0x200aff48, reinterpret_cast<void *>(&A::GetOStream)},
    {"cGZPersistDBSerialRecord_GetFieldStringThenIStream", 0x99b910, 19, 0x6ef0972d, reinterpret_cast<void *>(&A::GetFieldStringThenIStream)},
    // The stream faces' bodies and thunks (+0x20 the output stream, +0x30 the input stream, +4 the record).
    {"cGZPersistDBSerialRecordThunks_GetVoid", 0x99cee0, 11, 0xd019d049, reinterpret_cast<void *>(&A::GetVoid)},
    {"cGZPersistDBSerialRecordThunks_SetVoid", 0x99de60, 14, 0xa575e35f, reinterpret_cast<void *>(&A::SetVoid)},
    {"cGZPersistDBSerialRecordThunks_Skip", 0x99dea0, 14, 0xef03d0c4, reinterpret_cast<void *>(&A::Skip)},
    {"cGZPersistDBSerialRecordThunks_GetGZStr", 0x99cd80, 11, 0xd903292d, reinterpret_cast<void *>(&A::GetGZStr)},
    {"cGZPersistDBSerialRecordThunks_SetGZStr", 0x99dd60, 14, 0xd2b72324, reinterpret_cast<void *>(&A::SetGZStr)},
    {"cGZPersistDBSerialRecordThunks_QueryInterface4", 0x1e2de3, 8, 0xae2670ee, reinterpret_cast<void *>(&A::QueryInterfaceRecord)},
    {"cGZPersistDBSerialRecordThunks_AddRef4", 0x1dab02, 8, 0x8403d8d3, reinterpret_cast<void *>(&A::AddRefRecord)},
    {"cGZPersistDBSerialRecordThunks_Release4", 0x1e3950, 8, 0xfacc27b6, reinterpret_cast<void *>(&A::ReleaseRecord)},
    {"cGZPersistDBSerialRecordThunks_AddRef32", 0x1dab0a, 8, 0x5beca1bb, reinterpret_cast<void *>(&A::AddRefOStream)},
    {"cGZPersistDBSerialRecordThunks_Release32", 0x1e3958, 8, 0xa3454879, reinterpret_cast<void *>(&A::ReleaseOStream)},
    {"cGZPersistDBSerialRecordThunks_QueryInterface32", 0x1e2deb, 8, 0xa7b648be, reinterpret_cast<void *>(&A::QueryInterfaceOStream)},
    {"cGZPersistDBSerialRecordThunks_AddRef48", 0x1dab12, 8, 0x9d8e8bcf, reinterpret_cast<void *>(&A::AddRefIStream)},
    {"cGZPersistDBSerialRecordThunks_Release48", 0x1e3960, 8, 0x0e18c291, reinterpret_cast<void *>(&A::ReleaseIStream)},
    {"cGZPersistDBSerialRecordThunks_QueryInterface48", 0x1e2df3, 8, 0x61d462ca, reinterpret_cast<void *>(&A::QueryInterfaceIStream)},
    {"cGZPersistDBSerialRecordThunks_GetError48", 0x1dff06, 8, 0xf45472bb, reinterpret_cast<void *>(&A::GetErrorIStream)},
    {"cGZPersistDBSerialRecordThunks_SetRZCharStr", 0x99dda0, 32, 0x37a40e34, reinterpret_cast<void *>(&A::SetRZCharStr)},
    {"cGZPersistDBSerialRecord_GetFieldString", 0x99bec0, 32, 0x1e2c8164, reinterpret_cast<void *>(&A::GetFieldString)},
    {"cGZPersistDBSerialRecord_GetFieldVariant", 0x99c280, 32, 0x0aaaa0fd, reinterpret_cast<void *>(&A::GetFieldVariant)},
    {"cGZPersistDBSerialRecord_SetFieldVariant", 0x99d660, 32, 0x4bb9063b, reinterpret_cast<void *>(&A::SetFieldVariant)},
    {"FUN_a099b7c0", 0x99b7c0, 32, 0xeb9e44db, const_cast<uint8_t *>(&cGZPersistDBSerialRecord_Constructor)},
    {"cGZPersistDBSerialRecord_ConstructNoKey", 0x99b840, 32, 0xfa5466d3,
     const_cast<uint8_t *>(&cGZPersistDBSerialRecord_ConstructorNoKey)},
    {"FUN_a01da060", 0x1da060, 32, 0x55ae9e07, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"FUN_a099b8c0", 0x99b8c0, 19, 0x49098cd4, const_cast<uint8_t *>(&cGZPersistDBRecord_Destructor)},
};
REGISTER_HOOKS(kHooks);


} // namespace
