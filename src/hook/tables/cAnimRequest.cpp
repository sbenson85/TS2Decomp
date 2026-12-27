#include "hook/hooks.h"
#include "sg/cAnimRequest.h"

namespace {

// nTSSG::cAnimRequest (src/sg/cAnimRequest.h): only the factory. The constructor, the destructor and every face slot
// are in effect through it (db/status/cAnimRequest.jsonl).
const HookSpec kHooks[] = {
    {"nTSSG_cAnimRequest_Create", 0x2b6380, 32, 0xdc43c31b, reinterpret_cast<void *>(&nTSSG::cAnimRequest::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
