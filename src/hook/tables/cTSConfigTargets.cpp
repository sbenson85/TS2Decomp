#include "hook/hooks.h"
#include "ts/cTSConfigTargets.h"

namespace {

const HookSpec kHooks[] = {
    // The class: its only maker (the change manager's slot 15, 0xcd6a10) runs this constructor, which builds ours (the
    // destructors and every slot of both tables are in effect through it).
    {"cTSConfigTargets_Construct", 0xcd5770, 32, 0x0c656aaa,
     reinterpret_cast<void *>(&cTSConfigTargetsAdapters::Construct)},
    // Invalidate (13 bytes, the CRC over all of them): also called by the change manager's OnEvent 0xcd6980.
    {"cTSConfigTargets_Invalidate", 0xcd6b30, 13, 0x4fdd3c0e,
     reinterpret_cast<void *>(&cTSConfigTargetsAdapters::Invalidate)},
};
REGISTER_HOOKS(kHooks);

} // namespace
