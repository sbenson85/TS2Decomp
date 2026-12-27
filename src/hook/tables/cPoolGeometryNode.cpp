// Hooks for nTSSG::cPoolGeometryNode (src/sg/cPoolGeometryNode.cpp), lane 261207h: the factory (0x353970, registered
// by address with the COM director) and the constructor build our class, so every node carries our vtables.
#include "hook/hooks.h"
#include "sg/cPoolGeometryNode.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cPoolGeometryNode_Construct", 0x350be0, 32, 0x43211479, reinterpret_cast<void *>(&nTSSG::cPoolGeometryNodeAdapters::Construct)},
    {"nTSSG_cPoolGeometryNode_Create", 0x353970, 32, 0xddc87c2d, reinterpret_cast<void *>(&nTSSG::cPoolGeometryNode::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
