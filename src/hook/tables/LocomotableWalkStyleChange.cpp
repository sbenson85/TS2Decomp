#include "hook/hooks.h"
#include "sg/LocomotableWalkStyleChange.h"

namespace {

const HookSpec kHooks[] = {
    // Shared by cLocomotable's and cPerson's primary tables (cPerson derives from cLocomotable: one family, as
    // LoadWalkStyles 0x27ec20).
    {"nTSSG_cLocomotable_ChangeWalkStyle", 0x288120, 32, 0x26cb33d0, reinterpret_cast<void *>(&nTSSG::cLocomotableWalkStyleChangeBodies::ChangeWalkStyle)},
};
REGISTER_HOOKS(kHooks);

} // namespace
