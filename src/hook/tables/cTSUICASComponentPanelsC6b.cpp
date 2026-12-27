#include "hook/hooks.h"
#include "ui/cTSUICASComponentGenetics.h"
#include "ui/cTSUICASComponentPersonality.h"
#include "ui/cTSUICASComponentSkinTone.h"
#include "ui/cTSUICASComponentTraits.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSUICAS_cTSUICASComponentSkinTone_Create", 0x5ff0d7, 32, 0x01000b3a, reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentSkinTone::Create)},
    {"nTSUICAS_cTSUICASComponentPersonality_Create", 0x5eda66, 32, 0x7248a3c5, reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentPersonality::Create)},
    {"nTSUICAS_cTSUICASComponentGenetics_Create", 0x5ef45e, 32, 0xd1c2540e, reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentGenetics::Create)},
    {"nTSUICAS_cTSUICASComponentTraits_Create", 0x60647b, 32, 0xd85975ef, reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentTraits::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
