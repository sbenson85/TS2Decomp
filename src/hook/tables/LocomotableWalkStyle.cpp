#include "hook/hooks.h"
#include "sg/LocomotableWalkStyle.h"

namespace {

using nTSSG::cLocomotableWalkStyleBodies;
template <typename F> void *Fn(F f) { return reinterpret_cast<void *>(f); }

const HookSpec kHooks[] = {
    {"nTSSG_cLocomotable_ParseWalkStyle", 0x27dc00, 32, 0x73ef6572, Fn(&cLocomotableWalkStyleBodies::ParseWalkStyle)},
    // primary slot 56 of cLocomotable and cPerson (one family)
    {"nTSSG_cLocomotable_LoadWalkStyles", 0x27ec20, 32, 0xab34d047, Fn(&cLocomotableWalkStyleBodies::LoadWalkStyles)},
    {"nTSSG_cLocomotable_RoutePointAt", 0x2875c0, 32, 0x360b21d3, Fn(&cLocomotableWalkStyleBodies::RoutePointAt)},
    {"nTSSG_cLocomotable_RoutePointPosition", 0x287520, 32, 0x12b6a215, Fn(&cLocomotableWalkStyleBodies::RoutePointPosition)},
};
REGISTER_HOOKS(kHooks);

} // namespace
