#include "hook/hooks.h"
#include "ts/nTSSGNHoodAutomata.h"

namespace {

// Create (0x2b48b0) and Construct (0x2b3c60) are the switch: with them on, every cNHoodAutomata carries our vtables.
// All vtable slots and private helpers are unreachable in the original image and trapped via src/hook/trap_table.cpp.
// Slot 7 (0x2b5480) is a library tail-jump to std::basic_string<char>::assign (0x154bb0) and is never hooked.
const HookSpec kHooks[] = {
    {"nTSSG_cNHoodAutomata_Create", 0x2b48b0, 32, 0x38a8c068,
     reinterpret_cast<void *>(&nTSSG::cNHoodAutomata::Create)},
    {"nTSSG_cNHoodAutomata_Construct", 0x2b3c60, 32, 0x73b50760,
     reinterpret_cast<void *>(&nTSSG::cNHoodAutomataAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
