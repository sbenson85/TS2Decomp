#include "hook/hooks.h"
#include "rz/cRZRefCount.h"

// Standalone shape (docs/standalone-shape.md): cRZUnknown, cRZRefCount and cRZRefCountMT are real base classes; these
// entries are adapters for the old entry points (the derived classes' destructors call the destructors directly; the
// releases and deleting destructors are slot bodies that the game's vtables of many classes hold). The constructors are
// in UtilitiesC.cpp (0x1b9035) and RZFrameworkHelpers.cpp (0x1b9052), cRZUnknownMT's entries in RZSystemService.cpp.
namespace {
using UK = cRZUnknownAdapters;
using RC = cRZRefCountAdapters;
using RCMT = cRZRefCountMTAdapters;
const HookSpec kHooks[] = {
    {"cRZUnknown_Release", 0x1b94e9, 23, 0x5d225f32, reinterpret_cast<void *>(&UK::Release)},
    {"cRZUnknown_DeletingDestructor", 0x1b90f0, 31, 0x6164a914, reinterpret_cast<void *>(&UK::DeletingDestructor)},
    {"cRZUnknown_Destruct", 0x1b9096, 7, 0x025af2ea, reinterpret_cast<void *>(&UK::Destruct)},
    {"cRZRefCount_Release", 0x1b94af, 22, 0x5795594b, reinterpret_cast<void *>(&RC::Release)},
    {"cRZRefCount_DeletingDestructor", 0x1b90b2, 31, 0x42edbb44, reinterpret_cast<void *>(&RC::DeletingDestructor)},
    {"cRZRefCount_Destruct", 0x1b9088, 7, 0xcbf859e4, reinterpret_cast<void *>(&RC::Destruct)},
    {"cRZRefCountMT_Release", 0x1b94c5, 32, 0x1aec2315, reinterpret_cast<void *>(&RCMT::Release)},
    {"cRZRefCountMT_DeletingDestructor", 0x1b90d1, 31, 0x9c9bbea3, reinterpret_cast<void *>(&RCMT::DeletingDestructor)},
    {"cRZRefCountMT_Destruct", 0x1b908f, 7, 0x62ba6568, reinterpret_cast<void *>(&RCMT::Destruct)},
    {"RZAtomicAdd", 0x1bdbad, 17, 0x08e4393b, reinterpret_cast<void *>(&RZAtomicAdd)},
};
REGISTER_HOOKS(kHooks);

} // namespace
