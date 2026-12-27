#include "hook/hooks.h"
#include "sg/cDiffuseCompositedTextureUpdateStrategy.h"

namespace {

using S = nTSSG::cDiffuseCompositedTextureUpdateStrategy;
using B = nTSSG::cCompositeBlocks;
using A = nTSSG::cDiffuseCompositedTextureUpdateStrategyAdapters;

// lane 261115b (row LT3b3)
const HookSpec kHooks[] = {
    {"nTSSG_cDiffuseCompositedTextureUpdateStrategy_Construct", 0xbaa570, 32, 0x84be3604,
     reinterpret_cast<void *>(&A::Construct)},
    {"nTSSG_cDiffuseCompositedTextureUpdateStrategy_DeletingDestruct", 0xbaa6d0, 32, 0xd55a8a50,
     reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"nTSSG_cDiffuseCompositedTextureUpdateStrategy_InitImage", 0xbac990, 32, 0xb4178211, MemberAddress(&S::InitImage)},
    {"nTSSG_cDiffuseCompositedTextureUpdateStrategy_StartComposite", 0xbaceb0, 32, 0xf58dd083,
     MemberAddress(&S::StartComposite)},
    {"nTSSG_cDiffuseCompositedTextureUpdateStrategy_BlendLayer", 0xbaaba0, 32, 0xde74e9bb, MemberAddress(&S::BlendLayer)},
    {"nTSSG_cDiffuseCompositedTextureUpdateStrategy_PostProcess", 0xbad4a0, 32, 0x9701f9e8, MemberAddress(&S::PostProcess)},
    {"nTSSG_cDiffuseCompositedTextureUpdateStrategy_WriteSurface", 0xbab0b0, 32, 0xfa205566,
     MemberAddress(&S::WriteSurface)},
    {"nTSSG_FindClosestLevel", 0xbaaca0, 32, 0xc8de592a, reinterpret_cast<void *>(&nTSSG::FindClosestLevel)},
    {"nTSSG_FitImage", 0xbaca30, 32, 0x02ec677a, reinterpret_cast<void *>(&nTSSG::FitImage)},
    {"nTSSG_cCompositeBlocks_Construct", 0xbaeb40, 32, 0xa233ffa0, reinterpret_cast<void *>(&A::ConstructBlocks)},
    {"nTSSG_cCompositeBlocks_Destruct", 0xbaeb90, 32, 0x89ae8afb, reinterpret_cast<void *>(&A::DestructBlocks)},
    {"nTSSG_cCompositeBlocks_Load", 0xbb3df0, 32, 0xe76639f6, MemberAddress(&B::Load)},
    {"nTSSG_cCompositeBlocks_LoadArgb32", 0xbb3fe0, 32, 0x190d4701, MemberAddress(&B::LoadArgb32)},
    {"nTSSG_cCompositeBlocks_LoadRgb24", 0xbb41f0, 32, 0xd599fbb1, MemberAddress(&B::LoadRgb24)},
    {"nTSSG_cCompositeBlocks_LoadDxt1", 0xbb4140, 32, 0x0c4c3e0e, MemberAddress(&B::LoadDxt1)},
    {"nTSSG_cCompositeBlocks_LoadDxt35", 0xbb4170, 32, 0xe4e6bab9, MemberAddress(&B::LoadDxt35)},
    {"nTSSG_cCompositeBlocks_Store", 0xbb3990, 32, 0x9ae673e8, MemberAddress(&B::Store)},
    {"nTSSG_cCompositeBlocks_StoreArgb32", 0xbb3a00, 32, 0x61de1ade, MemberAddress(&B::StoreArgb32)},
    {"nTSSG_cCompositeBlocks_StoreDxt1", 0xbb3b50, 32, 0x5a33b933, MemberAddress(&B::StoreDxt1)},
    {"nTSSG_cCompositeBlocks_EncodeNewer", 0xbb43b0, 32, 0x54e27a47, MemberAddress(&B::EncodeNewer)},
    {"nTSSG_cCompositeBlocks_DecodeStale", 0xbb46b0, 32, 0x85ece76e, MemberAddress(&B::DecodeStale)},
    {"nTSSG_cCompositeBlocks_DecodeBlock", 0xbb3370, 32, 0x42aa0de0, reinterpret_cast<void *>(&B::DecodeBlock)},
    {"nTSSG_cCompositeBlocks_FreeBlocks", 0xbb45a0, 32, 0x3b2af012, MemberAddress(&B::FreeBlocks)},
    {"nTSSG_cCompositeBlocks_BlendLayer", 0xbafc20, 32, 0x14808f60, MemberAddress(&B::BlendLayer)},
    {"nTSSG_cCompositeBlocks_ApplyMask", 0xbafcd0, 32, 0x14808f60, MemberAddress(&B::ApplyMask)},
    {"FUN_a0bb34e0", 0xbb34e0, 32, 0x1a5684a8, reinterpret_cast<void *>(&B::DecodeDxt3Block)},
    {"FUN_a0bb3850", 0xbb3850, 32, 0x1a5684a8, reinterpret_cast<void *>(&B::DecodeDxt5Colours)},
    {"FUN_a0bafd80", 0xbafd80, 32, 0x5b611c8b, MemberAddress(&B::MaskArgb32)},
    {"FUN_a0bb0250", 0xbb0250, 32, 0x30df022c, MemberAddress(&B::MaskDxt1)},
    {"FUN_a0bb05d0", 0xbb05d0, 32, 0x30df022c, MemberAddress(&B::MaskDxt3)},
    {"FUN_a0bb0950", 0xbb0950, 32, 0x30df022c, MemberAddress(&B::MaskDxt5)},
    {"FUN_a0bb1650", 0xbb1650, 32, 0x38f2b197, MemberAddress(&B::BlendDxt1)},
    {"FUN_a0bb0cd0", 0xbb0cd0, 32, 0xe780186e, MemberAddress(&B::BlendArgb32)},
    {"FUN_a0bb2190", 0xbb2190, 32, 0xef029918, MemberAddress(&B::BlendDxt3)},
    {"FUN_a0bb29b0", 0xbb29b0, 32, 0x98c528ec, MemberAddress(&B::BlendDxt5)},
    {"FUN_a0bb3b80", 0xbb3b80, 32, 0x832c5798, MemberAddress(&B::ReadImageBlock)},
    {"nTSSG_cCompositeBlocks_BlendDxt1Masked", 0xbb17f0, 32, 0xc6799838, MemberAddress(&B::BlendDxt1Masked)},
    {"nTSSG_cCompositeBlocks_BlendLayerMasked", 0xbaec80, 32, 0xb35c53c5, MemberAddress(&B::BlendLayerMasked)},
};
REGISTER_HOOKS(kHooks);

} // namespace
