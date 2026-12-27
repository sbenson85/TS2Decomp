#include "hook/hooks.h"
#include "ts/cTSUserToolRoofPattern.h"
#include "ts/cTSUserToolUndoableRoofPattern.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolRoofPattern_Create", 0x6ab0c0, 32, 0x97b2e30f,
     reinterpret_cast<void *>(&cTSUserToolRoofPattern::Create)},
    {"cTSUserToolUndoableRoofPattern_Create", 0x6bed71, 32, 0x74f23e3e,
     reinterpret_cast<void *>(&cTSUserToolUndoableRoofPattern::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
