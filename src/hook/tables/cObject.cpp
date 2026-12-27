#include "hook/hooks.h"
#include "sg/cObjectClass.h"

namespace {

// nTSSG::cObject's construction (lane 261126ab): the director's creator, the constructor and destructors are ours, so
// every cObject the game makes has our vtables (whose slots reach the Bodies groups' functions, each hooked at its own
// RVA by its own table). The derived classes (cAnimatable and below, still the game's) construct and destroy their
// cObject part through the constructor and destructor hooks. The persist face's QueryInterface and GetTypeInfo and
// cIObject slot 101 are hooked for the derived classes' tables, which still hold the game's entries. Not hook points:
// the adjustor 0x263040 (slot 100), the jmp 0x26b810 (Write), Release 0x264290 (a 5-byte jmp), the shared bodies
// 0x300a0, 0x140fe0, 0x18a7a0, 0x6c6a0, 0x2582e0, 0x269bb0, and the folded 0x25b7e0, 0x25f0b0, 0x25dd60 (4 bytes).
const HookSpec kHooks[] = {
    {"nTSSG_cObject_Construct", 0x2571d0, 32, 0x52468d42, const_cast<uint8_t *>(&cObject_Constructor)},
    {"nTSSG_cObject_Destruct", 0x257b30, 32, 0x547627ab, const_cast<uint8_t *>(&cObject_Destructor)},
    {"nTSSG_cObject_DeletingDestructor", 0x257f30, 32, 0xaba06777, reinterpret_cast<void *>(&nTSSG::cObjectAdapters::DeletingDestructor)},
    {"nTSSG_cObject_Create", 0x25c6b0, 32, 0x92d8768b, reinterpret_cast<void *>(&nTSSG::cObject::Create)},
    {"nTSSG_cObject_QueryInterface", 0x2639b0, 32, 0x9e801cd0, reinterpret_cast<void *>(&nTSSG::cObjectAdapters::QueryInterface)},
    {"nTSSG_cObject_GetTypeInfo", 0x269c30, 18, 0xe1ae9a0f, reinterpret_cast<void *>(&nTSSG::cObjectAdapters::GetTypeInfo)},
    {"nTSSG_cObject_ReadState", 0x263020, 18, 0x2da50946, reinterpret_cast<void *>(&nTSSG::cObjectAdapters::ReadState)},
};
REGISTER_HOOKS(kHooks);

} // namespace
