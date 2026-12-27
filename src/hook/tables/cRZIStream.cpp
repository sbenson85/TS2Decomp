#include "hook/hooks.h"
#include "rz/cRZIStream.h"

namespace {

using A = cRZIStreamAdapters;

const HookSpec kHooks[] = {
    {"cRZIStream_QueryInterface", 0x1b5f48, 32, 0x3a31394e, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cRZIStream_GetSint8", 0x1b5e0f, 14, 0xffb064a5, reinterpret_cast<void *>(&A::GetSint8)},
    {"cRZIStream_GetSint16", 0x1b5c5b, 32, 0x57e8b379, reinterpret_cast<void *>(&A::GetSint16)},
    {"cRZIStream_GetSint32", 0x1b5cca, 32, 0x02a58080, reinterpret_cast<void *>(&A::GetSint32)},
    {"cRZIStream_GetFloat32", 0x1b5982, 14, 0x8ee7c8e7, reinterpret_cast<void *>(&A::GetFloat32)},
    {"cRZIStream_GetFloat64", 0x1b59c0, 14, 0x84fd5a20, reinterpret_cast<void *>(&A::GetFloat64)},
    // The constructors and the destructor are ours under their C names (the subclasses' constructors call them).
    // 0x1b4d6d is byte-identical to cRZOStream's default constructor 0x1b4f60 (db/families.jsonl).
    {"cRZIStream_ConstructDefault", 0x1b4d6d, 21, 0x571ffb0e, const_cast<uint8_t *>(&cRZIStream_Constructor)},
    {"cRZIStream_Construct", 0x1b4d82, 32, 0x350e24d2, const_cast<uint8_t *>(&cRZIStream_ConstructorOrder)},
    {"cRZIStream_Destruct", 0x1b52af, 19, 0x173c9642, const_cast<uint8_t *>(&cRZIStream_Destructor)},
    {"cRZIStream_DeletingDestructor", 0x1b578e, 31, 0x130ed218, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cRZIStream_GetSint64", 0x1b5da9, 32, 0x0a4a30aa, reinterpret_cast<void *>(&A::GetSint64)},
    {"cRZIStream_GetPackedUint32", 0x1b588e, 32, 0x15ba57f9, MemberAddress(&cRZIStream::GetPackedUint32)},
    {"cRZIStream_GetRZCharStr", 0x1b5b86, 32, 0x81839e10, reinterpret_cast<void *>(&A::GetRZCharStr)},
    {"cRZIStream_GetGZStr", 0x1b5a4d, 32, 0xd5c19e44, reinterpret_cast<void *>(&A::GetGZStr)},
    {"cRZIStream_GetGZSerializable", 0x1b59ce, 13, 0x39aecf88, reinterpret_cast<void *>(&A::GetGZSerializable)},
};
REGISTER_HOOKS(kHooks);

} // namespace
