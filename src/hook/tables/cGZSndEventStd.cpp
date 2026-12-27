// cGZSndEventStd (lane 261215y, src/gz/cGZSndEventStd.h): the class operator new / delete, both constructors and the COM factory
// (every event is ours; the slots and destructors are in effect through them).
#include "gz/cGZSndEventStd.h"
#include "hook/hooks.h"

namespace {
const HookSpec kHooks[] = {
    {"cGZSndEventStd_OperatorNew", 0xb2878d, 32, 0xd59b54fc,
     reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&cGZSndEventStd::operator new))},
    {"cGZSndEventStd_OperatorDelete", 0xb287c6, 32, 0xcaf165e8,
     reinterpret_cast<void *>(static_cast<void (*)(void *, size_t)>(&cGZSndEventStd::operator delete))},
    {"cGZSndEventStd_Construct", 0xb286d4, 32, 0x1b6af7c4,
     reinterpret_cast<void *>(const_cast<uint8_t *>(&cGZSndEventStd_Constructor))},
    {"cGZSndEventStd_ConstructDefault", 0xb28731, 32, 0x89d6c403,
     reinterpret_cast<void *>(const_cast<uint8_t *>(&cGZSndEventStd_DefaultConstructor))},
    {"cGZSndEventStd_Create", 0xb28876, 32, 0x1da5532c, reinterpret_cast<void *>(&cGZSndEventStd::Create)},
};
REGISTER_HOOKS(kHooks);
} // namespace
