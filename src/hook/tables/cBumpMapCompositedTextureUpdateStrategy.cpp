#include "hook/hooks.h"
#include "sg/cBumpMapCompositedTextureUpdateStrategy.h"

namespace {

using Bump = nTSSG::cBumpMapCompositedTextureUpdateStrategy;
using Spec = nTSSG::cSpecMaskCompositedTextureUpdateStrategy;
using A = nTSSG::cBumpMapCompositedTextureUpdateStrategyAdapters;

// lane 261124r
const HookSpec kHooks[] = {
    {"AVcBumpMapCompositedTextureUpdateStrategy_A0x38c7a7fe_vf7", 0xbac910, 32, 0xd1d8f6a4,
     MemberAddress(&Bump::InitImage)},
    {"AVcBumpMapCompositedTextureUpdateStrategy_A0x38c7a7fe_vf8", 0xbacd40, 32, 0xc2eed5c6,
     MemberAddress(&Bump::StartComposite)},
    {"AVcBumpMapCompositedTextureUpdateStrategy_A0x38c7a7fe_vf9", 0xbaa700, 32, 0x15d8a3d9,
     MemberAddress(&Bump::BlendLayer)},
    {"AVcBumpMapCompositedTextureUpdateStrategy_A0x38c7a7fe_vf11", 0xbaaff0, 32, 0x6d3236c6,
     MemberAddress(&Bump::WriteSurface)},
    {"AVcSpecMaskCompositedTextureUpdateStrategy_A0x38c7a7fe_vf7", 0xbac9e0, 32, 0x582c1c8e,
     MemberAddress(&Spec::InitImage)},
    {"AVcSpecMaskCompositedTextureUpdateStrategy_A0x38c7a7fe_vf8", 0xbacf30, 32, 0x2c0eeadf,
     MemberAddress(&Spec::StartComposite)},
    {"AVcSpecMaskCompositedTextureUpdateStrategy_A0x38c7a7fe_vf11", 0xbab1c0, 24, 0x5c459398,
     MemberAddress(&Spec::WriteSurface)},
    // shared_vf_baa650: slot 6 of these two classes only (their vtables 0xe8bb24 / 0xe8bb58 are its only references in
    // the image, no calls or jumps to it), the same code on the same layout: one adapter for both.
    {"shared_vf_baa650", 0xbaa650, 32, 0x90b04584, reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"nTSSG_FindImageLevelOfSize", 0xbad530, 32, 0x82c19e00, reinterpret_cast<void *>(&nTSSG::FindImageLevelOfSize)},
    {"nTSSG_LockImageLevelAsSurface", 0xbaaf20, 32, 0xbe84cdb9,
     reinterpret_cast<void *>(&nTSSG::LockImageLevelAsSurface)},
    {"nTSSG_UnlockSurfaceLock", 0xbad5f0, 32, 0x760282de, reinterpret_cast<void *>(&nTSSG::UnlockSurfaceLock)},
};
REGISTER_HOOKS(kHooks);

} // namespace
