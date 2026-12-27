#include "hook/hooks.h"
#include "sg/cPrintCompositionTree.h"

namespace {

// The COM director's factory of class 0xbbf93bbe: every printer is ours from here (its other bodies are reached only
// through our objects; db/status/cPrintCompositionTree.jsonl).
const HookSpec kHooks[] = {
    {"nGZSceneGraph_cPrintCompositionTree_Create", 0xa74890, 32, 0x7671143f,
     reinterpret_cast<void *>(&nGZSceneGraph::cPrintCompositionTree::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
