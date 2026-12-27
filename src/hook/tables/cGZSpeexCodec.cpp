// cGZSpeexCodec (lane 261226zu): the class's COM factory. Everything else is in effect through it: only the constructor and the
// destructor name the vtables.
#include "audio/cGZSpeexCodec.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZSpeexCodec_Create", 0xb1681a, 25, 0x7223f7ef, reinterpret_cast<void *>(&cGZSpeexCodec::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
