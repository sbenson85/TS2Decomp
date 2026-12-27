#include "hook/hooks.h"
#include "rz/cRZCriticalSection.h"

namespace {

using A = cRZCriticalSectionAdapters;

const HookSpec kHooks[] = {
    {"cRZCriticalSection_Construct", 0x1af64e, 32, 0x90c27f7f, const_cast<uint8_t *>(&cRZCriticalSection_Constructor)},
    {"cRZCriticalSection_Destruct", 0x1af68a, 30, 0xcdc3c0ef, const_cast<uint8_t *>(&cRZCriticalSection_Destructor)},
    {"cRZCriticalSection_DeletingDestructor", 0x1af6a8, 31, 0x046eca98, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cRZCriticalSection_Release", 0x1af6e2, 14, 0x0a6cbc9c, reinterpret_cast<void *>(&A::Release)},
    {"cRZCriticalSection_Lock", 0x1af6ce, 20, 0x5574d8d9, reinterpret_cast<void *>(&A::Lock)},
    {"cRZCriticalSection_Unlock", 0x1af715, 22, 0x04a9debe, reinterpret_cast<void *>(&A::Unlock)},
    {"cRZCriticalSection_TryLock", 0x1af6f0, 32, 0x583a1341, reinterpret_cast<void *>(&A::TryLock)},
    {"cRZCriticalSection_IsLocked", 0x1af6c7, 7, 0xec4da9d6, reinterpret_cast<void *>(&A::IsLocked)},
};
REGISTER_HOOKS(kHooks);

} // namespace
