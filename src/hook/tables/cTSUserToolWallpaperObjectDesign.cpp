#include "hook/hooks.h"
#include "ts/cTSUserToolObjectDesign.h"
#include "ts/cTSUserToolWallpaper.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolWallpaper_Create", 0x693071, 32, 0xd561916d,
     reinterpret_cast<void *>(&cTSUserToolWallpaper::Create)},
    {"cTSUserToolObjectDesign_Create", 0x6b1129, 32, 0xf8bd923a,
     reinterpret_cast<void *>(&cTSUserToolObjectDesign::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
