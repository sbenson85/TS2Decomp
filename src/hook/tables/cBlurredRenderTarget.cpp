#include "hook/hooks.h"
#include "sg/cBlurredRenderTarget.h"

namespace {

using A = nTSSG::cBlurredRenderTargetAdapters;

// The constructor (its only caller, nTSSG::cShadow's 0x354790, is ours and calls ours). The slots are ours through the
// vtable it sets (db/status/cBlurredRenderTarget.jsonl).
const HookSpec kHooks[] = {
    {"cBlurredRenderTarget_Construct", 0x3c9ed0, 32, 0x6124c076, reinterpret_cast<void *>(&A::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
