// The HIT manager and the HIT resource factory (lane 261223zf): the two class factories cHitManCOMDirector registers. Every object of
// the module's other classes is made by these two, so everything else runs through our vtables. (cHitMan's slot 16 is in
// cHitTrackPlayer.cpp.)
#include "audio/cHitMan.h"
#include "audio/cHitResourceFactory.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"cHitMan_Create", 0xb2a343, 25, 0x98516e25, reinterpret_cast<void *>(&cHitMan::Create)},
    {"cHitResourceFactory_Create", 0xb2a35c, 22, 0x68e6fb59, reinterpret_cast<void *>(&cHitResourceFactory::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
