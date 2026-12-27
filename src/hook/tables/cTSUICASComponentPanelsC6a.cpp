// nTSUICAS::cTSUICASComponentHair, ...Clothing, ...Accessories and ...BodyOptions (src/ui/cTSUICASComponentHair.h and so
// on). The panels are reached through their factories alone; their QueryInterfaces are in tables/TSUICAS.cpp.
#include "hook/hooks.h"
#include "ui/cTSUICASComponentAccessories.h"
#include "ui/cTSUICASComponentBodyOptions.h"
#include "ui/cTSUICASComponentClothing.h"
#include "ui/cTSUICASComponentHair.h"

using namespace nTSUICAS;

namespace {

const HookSpec kHooks[] = {
    {"nTSUICAS_cTSUICASComponentHair_Create", 0x5fd75b, 32, 0x574cc15d,
     reinterpret_cast<void *>(&cTSUICASComponentHair::Create)},
    {"nTSUICAS_cTSUICASComponentClothing_Create", 0x5ec872, 32, 0xb5c6b68f,
     reinterpret_cast<void *>(&cTSUICASComponentClothing::Create)},
    {"nTSUICAS_cTSUICASComponentAccessories_Create", 0x5f0566, 32, 0x71e943e1,
     reinterpret_cast<void *>(&cTSUICASComponentAccessories::Create)},
    {"nTSUICAS_cTSUICASComponentBodyOptions_Create", 0x605d63, 32, 0xb49c4a3d,
     reinterpret_cast<void *>(&cTSUICASComponentBodyOptions::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
