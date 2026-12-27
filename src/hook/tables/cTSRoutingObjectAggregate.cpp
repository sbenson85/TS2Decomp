#include "hook/hooks.h"
#include "ts/cTSRoutingObjectAggregate.h"

namespace {

// The factory is the class's entry point (the COM director's AddCls stores it). Every other body is reached through the
// tables of the objects it makes, or is called by our own code (in effect through its callers,
// db/status/cTSRoutingObjectAggregate.jsonl).
const HookSpec kHooks[] = {
    {"cTSRoutingObjectAggregate_Create", 0x4602a0, 32, 0x3e364631, reinterpret_cast<void *>(&cTSRoutingObjectAggregate::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
