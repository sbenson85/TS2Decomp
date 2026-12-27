#include "hook/hooks.h"
#include "sg/cCompositedTextureUpdateStrategy.h"

namespace {

using nTSSG::cCompositedTextureUpdateStrategy;
using A = nTSSG::cCompositedTextureUpdateStrategyAdapters;

// lane 261113h (row LT3b)
const HookSpec kHooks[] = {
    {"nTSSG_cCompositedTextureUpdateStrategy_Construct", 0xbaa4e0, 32, 0xc5bbc9c8, reinterpret_cast<void *>(&A::Construct)},
    {"nTSSG_cCompositedTextureUpdateStrategy_Destruct", 0xbaa5d0, 32, 0x1fac9504, reinterpret_cast<void *>(&A::Destruct)},
    {"nTSSG_cCompositedTextureUpdateStrategy_DeletingDestruct", 0xbaa6b0, 32, 0xd1d7fc15,
     reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"nTSSG_cCompositedTextureUpdateStrategy_LoadLayers", 0xbacff0, 32, 0x84a79ca6,
     MemberAddress(&cCompositedTextureUpdateStrategy::LoadLayers)},
    {"nTSSG_cCompositedTextureUpdateStrategy_LoadLayerImage", 0xbad340, 32, 0xa06698f4,
     reinterpret_cast<void *>(&cCompositedTextureUpdateStrategy::LoadLayerImage)},
    {"nTSSG_cCompositedTextureUpdateStrategy_ReleaseImages", 0xbad590, 20, 0xabeb9c4f,
     MemberAddress(&cCompositedTextureUpdateStrategy::ReleaseImages)},
    {"nTSSG_cCompositedTextureUpdateStrategy_Describe", 0xbad5b0, 32, 0xd2f8ddca,
     MemberAddress(&cCompositedTextureUpdateStrategy::Describe)},
    {"nTSSG_cCompositedTextureUpdateStrategy_Composite", 0xbad630, 32, 0x9f3fe675,
     MemberAddress(&cCompositedTextureUpdateStrategy::Composite)},
};
REGISTER_HOOKS(kHooks);

} // namespace
