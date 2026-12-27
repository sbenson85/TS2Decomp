#include "gz/CommandParser.h" // cError_Constructor
#include "hook/hooks.h"
#include "rz/RZFixedAllocator.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/cRZRefCount.h"

namespace {

// Overloads and varargs need explicit types; the 4-, 5- and 6-byte helpers are not hooked.
const HookSpec kHooks[] = {
    {"FUN_a0142080", 0x142080, 32, 0xc8a3da4a, MemberAddress(&RZUnknownSlot::Assign)},
    {"FUN_a01d099e", 0x1d099e, 32, 0x2a68e958, const_cast<uint8_t *>(&cError_Constructor)},
    {"FUN_a01be23b", 0x1be23b, 32, 0xb558b36b, MemberAddress(&rz::cRZFastFixedAllocator2Common::FreeRing)},
    {"FUN_a01b9052", 0x1b9052, 13, 0xdcc0a811, reinterpret_cast<void *>(&cRZUnknownAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
