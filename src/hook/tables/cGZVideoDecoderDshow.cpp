#include "hook/hooks.h"
#include "gz/cGZVideoDecoderDshow.h"

namespace {

// The game's DirectShow players are made only here, so everything behind the two factories is unreachable and trapped.
const HookSpec kHooks[] = {
    {"cGZVideoDecoderDshow_Create", 0xc5a1d0, 27, 0x8cb935dc, reinterpret_cast<void *>(&cGZVideoDecoderDshow::Create)},
    {"cGZVideoDecoderDshowWin_Create", 0xc5a1f0, 32, 0x23e6851a, reinterpret_cast<void *>(&cGZVideoDecoderDshowWin::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
