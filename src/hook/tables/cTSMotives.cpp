#include "hook/hooks.h"
#include "ts/cTSMotives.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSMotives_Construct", 0x436450, 32, 0xa3124402, reinterpret_cast<void *>(&cTSMotivesAdapters::Construct)},
    {"cTSMotives_Destruct", 0x436530, 32, 0xd7772970, reinterpret_cast<void *>(&cTSMotivesAdapters::Destruct)},
    {"cTSMotives_Create", 0x436720, 32, 0xa5d02382, reinterpret_cast<void *>(&cTSMotives::Create)},
    {"GetSimAgeName", 0x54ae80, 32, 0x2855b1d5, reinterpret_cast<void *>(&GetSimAgeName)},
};
REGISTER_HOOKS(kHooks);

} // namespace
