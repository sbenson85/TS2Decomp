#include "hook/hooks.h"
#include "gz/TiledBlit.h"

namespace {

const HookSpec kHooks[] = {
    {"TileBlit", 0x92c990, 32, 0xcd6f4604, reinterpret_cast<void *>(&TileBlit)},
    {"BlitNinePieces", 0x92c370, 32, 0xed7ad93e, reinterpret_cast<void *>(&BlitNinePieces)},
};
REGISTER_HOOKS(kHooks);

} // namespace
