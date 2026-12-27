// Hooks for nTSSG::cFenceGeometryNode (src/sg/cFenceGeometryNode.cpp), lane 261211e: the factory (0x347930) and the
// constructor build our class, so every node carries our vtables. Lane 261211n: with the segment builders ours, every
// other member is reached only through our own vtables and calls; those are retired behind the constructor hook
// (db/status/cFenceGeometryNode.jsonl).
#include "hook/hooks.h"
#include "sg/cFenceGeometryNode.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cFenceGeometryNode_Construct", 0x340c80, 32, 0xbcbceead, reinterpret_cast<void *>(&nTSSG::cFenceGeometryNodeAdapters::Construct)},
    {"nTSSG_cFenceGeometryNode_Create", 0x347930, 32, 0x819c6259, reinterpret_cast<void *>(&nTSSG::cFenceGeometryNode::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
