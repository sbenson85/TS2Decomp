#include "hook/hooks.h"
#include "sg/cTextureUpdateStrategy.h"

namespace {

// The texture manager makes our strategies (src/sg/cTextureManager.cpp); the plain strategy's Update is hooked because
// the video strategy's Update (0x405130, still the game's) calls it directly. The constructor and destructor are hooked
// because the game's derived strategies (terrain paint, video, text) call them as their base part.
const HookSpec kHooks[] = {
    {"nRZSceneGraph_cTextureUpdateStrategy_Update", 0xaed030, 32, 0xd3851b36,
     MemberAddress(&nRZSceneGraph::cTextureUpdateStrategy::FillWhite)},
    {"nRZSceneGraph_cTextureUpdateStrategy_Construct", 0xaebd30, 16, 0x9ecf5574,
     const_cast<uint8_t *>(&cTextureUpdateStrategy_Constructor)},
    {"nRZSceneGraph_cTextureUpdateStrategy_Destruct", 0xaebd40, 7, 0x3d7febd3,
     reinterpret_cast<void *>(&nRZSceneGraph::cTextureUpdateStrategy::Destruct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
