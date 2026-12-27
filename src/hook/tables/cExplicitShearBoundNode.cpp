#include "hook/hooks.h"
#include "sg/cExplicitShearBoundNode.h"

// nTSSG::cExplicitShearBoundNode (lane 261126ad): the constructor, destructor and deleting destructor, and the two frame
// helpers. The slot bodies (71-75, 80) are reached only through the image's vtables, which only the constructor and the
// destructor install: in effect through those (sg/cExplicitShearBoundNode.h).
namespace {

using nTSSG::cExplicitShearBoundNode;

const HookSpec kHooks[] = {
    {"FUN_a03cffc0", 0x3cffc0, 32, 0x55250690, MemberAddress<&cExplicitShearBoundNode::Construct>()},
    {"FUN_a03cfff0", 0x3cfff0, 18, 0x0a290210, MemberAddress<&cExplicitShearBoundNode::Destruct>()},
    {"nTSSG_cExplicitShearBoundNode_vf79", 0x3d0010, 32, 0x1a3ca68d, MemberAddress<&cExplicitShearBoundNode::DeletingDestructor>()},
    {"FUN_a03d0030", 0x3d0030, 32, 0x8739fa23, reinterpret_cast<void *>(&cExplicitShearBoundNode::ShearFrame)},
    {"FUN_a03d00d0", 0x3d00d0, 32, 0x9c46ffbe, reinterpret_cast<void *>(&cExplicitShearBoundNode::ShearRigid)},
};
REGISTER_HOOKS(kHooks);

} // namespace
