#include "hook/hooks.h"
#include "rz/cRZNullStreams.h"

namespace {

using A = cRZNullStreamAdapters;

const HookSpec kHooks[] = {
    {"cRZNullIStream_Skip", 0x1b672b, 9, 0x3f8a61be, reinterpret_cast<void *>(&A::Skip)},
    {"cRZNullIStream_GetVoid", 0x1b5f33, 9, 0x933f2eb2, reinterpret_cast<void *>(&A::GetVoid)},
    {"FUN_a01b52c2", 0x1b52c2, 11, 0xaa2cf9a6, const_cast<uint8_t *>(&cRZNullIStream_Destructor)},
    {"cRZNullIStream_vf21", 0x1b57ad, 31, 0xd8cb05e6, reinterpret_cast<void *>(&A::DeletingDestructorI)},
    {"FUN_a01b4da6", 0x1b4da6, 24, 0x8578336e, const_cast<uint8_t *>(&cRZNullIStream_Constructor)},
    {"FUN_a01b4dbe", 0x1b4dbe, 20, 0x9287c2f1, const_cast<uint8_t *>(&cRZNullOStream_Constructor)},
    {"FUN_a01b52cd", 0x1b52cd, 11, 0xde342467, const_cast<uint8_t *>(&cRZNullOStream_Destructor)},
    {"cRZNullOStream_vf21", 0x1b57cc, 31, 0x89773c41, reinterpret_cast<void *>(&A::DeletingDestructorO)},
};
REGISTER_HOOKS(kHooks);

} // namespace
