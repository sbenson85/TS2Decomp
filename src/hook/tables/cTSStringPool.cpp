#include "hook/hooks.h"
#include "ts/cTSStringPool.h"

namespace {

// cTSStringPool (lane 261215p). The +4 adjustor thunks 0xcd923a (QueryInterface) and 0xcd8fcb (DeletingDestructor)
// live in our compiler-generated vtable and stay unhooked.
const HookSpec kHooks[] = {
    {"cTSStringPool_Create", 0xcd9000, 32, 0x9e3c5b97, reinterpret_cast<void *>(&cTSStringPool::Create)},
    {"cTSStringPool_Construct", 0xcd8e20, 32, 0x4bbdbf2f, reinterpret_cast<void *>(&cTSStringPoolAdapters::Construct)},
    {"cTSStringPool_Destruct", 0xcd8f70, 32, 0x803fb6a1, reinterpret_cast<void *>(&cTSStringPoolAdapters::Destruct)},
    {"cTSStringPool_DeletingDestructor", 0xcd8fe0, 32, 0xa5aacb5a,
     reinterpret_cast<void *>(&cTSStringPoolAdapters::DeletingDestructor)},
    {"cTSStringPool_QueryInterface", 0xcd9210, 32, 0xdaeb1fca,
     reinterpret_cast<void *>(&cTSStringPoolAdapters::QueryInterface)},
    {"cTSStringPool_HasFlags", 0xcd9200, 13, 0xed4eab94, reinterpret_cast<void *>(&cTSStringPoolAdapters::HasFlags)},
    {"cTSStringPool_SetFlags", 0xcd92c0, 10, 0xa95d37a9, reinterpret_cast<void *>(&cTSStringPoolAdapters::SetFlags)},
    {"cTSStringPool_PurgeUnused", 0xcd9070, 32, 0x99c2f6da,
     reinterpret_cast<void *>(&cTSStringPoolAdapters::PurgeUnused)},
    {"cTSStringPool_Intern", 0xcd9150, 14, 0x4fb53264, reinterpret_cast<void *>(&cTSStringPoolAdapters::Intern)},
    {"cTSStringPool_ReleaseString", 0xcd9250, 32, 0x2e8ffef4,
     reinterpret_cast<void *>(&cTSStringPoolAdapters::ReleaseString)},
    {"cTSStringPool_Acquire", 0xcd9120, 32, 0x58ab7112, reinterpret_cast<void *>(&cTSStringPoolAdapters::Acquire)},
    {"cTSStringPool_AcquireEntry", 0xcd9160, 32, 0x877d4252,
     reinterpret_cast<void *>(&cTSStringPoolAdapters::AcquireEntry)},
};
REGISTER_HOOKS(kHooks);

} // namespace
