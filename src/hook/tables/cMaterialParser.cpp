#include "hook/hooks.h"
#include "sg/cMaterialParser.h"

// nGZSceneGraph::cMaterialParser (lanes RH, 261202a; src/sg/cMaterialParser.h). The class is real C++ since lane 261202a:
// the constructor 0xacec90 and the destructor 0xacf040 are hooked to the compiler's, and the scene graph system that makes
// the parser is ours, so every live parser carries our tables. The image's other bodies (the deleting destructor, the
// overrides) and its faces' thunks are reached only through the image's tables and are trapped (src/hook/trap_table.cpp).
namespace {

const HookSpec kHooks[] = {
    {"nGZSceneGraph_cMaterialParser_Construct", 0xacec90, 32, 0x11855479, const_cast<uint8_t *>(&AN_cMaterialParser_Constructor)},
    {"nGZSceneGraph_cMaterialParser_Destruct", 0xacf040, 32, 0x11b591c2, const_cast<uint8_t *>(&AN_cMaterialParser_Destructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
