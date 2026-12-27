#include "hook/hooks.h"
#include "rz/cRZSerializableStream.h"

namespace {

using A = cRZSerializableStreamAdapters;

// Release (0x9cbed8) is a jmp thunk to the shared stream release and is not hooked; its subobject
// thunks (0x9cbedd, 0x9cbee5) are, and reach our Release.
const HookSpec kHooks[] = {
    {"cRZSerializableStream_Construct", 0x9cbcf3, 32, 0x0e1beae9, const_cast<uint8_t *>(&cRZSerializableStream_Constructor)},
    {"cRZSerializableStream_Destruct", 0x9cbd43, 32, 0x67b3a878, const_cast<uint8_t *>(&cRZSerializableStream_Destructor)},
    {"cRZSerializableStream_vf21", 0x9cbd79, 31, 0xa83a5869, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cRZSerializableStream_QueryInterface", 0x9cbe22, 32, 0xff7c51ea, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cRZSerializableStream_SetVoid", 0x9cbeed, 32, 0x8e1436c7, reinterpret_cast<void *>(&A::SetVoid)},
    {"cRZSerializableStream_vf22", 0x9cbdee, 32, 0x2e4bd243, reinterpret_cast<void *>(&A::SetByteOrder)},
    {"cRZSerializableStream_vf23", 0x9cbf2f, 32, 0xa57530ae, reinterpret_cast<void *>(&A::Reset)},
    {"cRZSerializableStream_Remaining", 0x9cbff6, 7, 0xda0f0617, MemberAddress<&cRZSerializableStream::Remaining>()},
    {"cRZSerializableStream_Reserve", 0x9cbffd, 32, 0x611a710c, MemberAddress<&cRZSerializableStream::Reserve>()},
    {"cRZSerializableStream_Grow", 0x9cc050, 32, 0xa987edb6, MemberAddress<&cRZSerializableStream::Grow>()},
    {"cRZSerializableStream_Skip", 0x9cbf71, 32, 0xc95cba53, reinterpret_cast<void *>(&A::Skip)},
    {"cRZSerializableStream_GetVoid", 0x9cbda0, 32, 0x5105136e, reinterpret_cast<void *>(&A::GetVoid)},
    {"cRZSerializableStream_Write", 0x9cbfab, 32, 0xdc8af557, reinterpret_cast<void *>(&A::Write)},
    {"cRZSerializableStream_Read", 0x9cbe85, 32, 0x027a9423, reinterpret_cast<void *>(&A::Read)},
    {"cRZSerializableStream_vf16_0", 0x9cbe75, 8, 0x72b7d684, reinterpret_cast<void *>(&A::QueryInterfaceIS)},
    {"cRZSerializableStream_vf32_0", 0x9cbe7d, 8, 0x43520167, reinterpret_cast<void *>(&A::QueryInterfaceSS)},
    {"cRZSerializableStream_vf16_2", 0x9cbedd, 8, 0x9cd186fa, reinterpret_cast<void *>(&A::ReleaseIS)},
    {"cRZSerializableStream_vf32_2", 0x9cbee5, 8, 0x0d06fe27, reinterpret_cast<void *>(&A::ReleaseSS)},
    {"cRZSerializableStream_vf16_21", 0x9cbd71, 8, 0x08bc19a1, reinterpret_cast<void *>(&A::DeletingDestructorIS)},
    {"cRZSerializableStream_vf16_22", 0x9cbe12, 8, 0xa134117d, reinterpret_cast<void *>(&A::SetByteOrderIS)},
    {"cRZSerializableStream_vf32_8", 0x9cbe1a, 8, 0x30e369a0, reinterpret_cast<void *>(&A::SetByteOrderSS)},
    {"cRZSerializableStream_vf16_23", 0x9cbf61, 8, 0x5b248e69, reinterpret_cast<void *>(&A::ResetIS)},
    {"cRZSerializableStream_vf32_9", 0x9cbf69, 8, 0xf1d501b7, reinterpret_cast<void *>(&A::ResetSS)},
};
REGISTER_HOOKS(kHooks);

} // namespace
