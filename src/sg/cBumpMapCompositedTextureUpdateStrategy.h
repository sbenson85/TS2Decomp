#pragma once
// nTSSG's bump-map and specular-mask composited texture update strategies (lane 261124r): the two composited-texture
// strategies (sg/cCompositedTextureUpdateStrategy.h, ours) the composited-texture factories 0xbab290 / 0xbad8f0 build
// next to the diffuse one (sg/cDiffuseCompositedTextureUpdateStrategy.h). The game's classes are
// `cBumpMapCompositedTextureUpdateStrategy` (RTTI .?AVcBumpMapCompositedTextureUpdateStrategy@?A0x38c7a7fe@@, vtable
// 0xe8bb58) and `cSpecMaskCompositedTextureUpdateStrategy` (vtable 0xe8bb24) in an anonymous namespace of the TSSG
// library, both 0x58 bytes: the base and the composite image at +0x54. The game has no constructor for either (the
// factories build them inline); their deleting destructor is one folded body, 0xbaa650 (shared_vf_baa650, referenced by
// these two vtables only).
//
// The bump map composites normal maps: the first layer is taken as it is (a 24-bit normal map widened to 32 bits, any
// other format copied and relabelled 32-bit); each later layer, a normal map or a height map (made a normal map through
// the image manipulator), is blended in through its mask, an 8-bit surface sampled nearest to the composite's size. The
// specular mask takes its first layer (8-bit) as it is and ignores the rest.
//
// Ours: slots 7, 8, 9 and 11 of both classes, the deleting destructor 0xbaa650 (one adapter for both: the single-family
// audit, docs/verification.md) and the helpers 0xbad530, 0xbaaf20 and 0xbad5f0, all hooked. Slots 9 and 10 of the
// specular mask and slot 10 of the bump map are folded library bodies (shared_vf_1474a0 false, shared_vf_148260 true),
// written here but not hooked.
#include "sg/cCompositedTextureUpdateStrategy.h"

#include <cstddef>
#include <cstdint>

namespace nGZSceneGraph {
class cIImageData;
}
namespace nGZGraphic4 {
class cIImageSurface;
struct cSurfaceLock;
} // namespace nGZGraphic4

namespace nTSSG {

// cIImageData's format numbers this code knows (nGZSceneGraph::cLevelInfo::Format).
enum : int32_t {
    kFormatByte8 = 3,      // one byte a pixel (the specular mask)
    kFormatLuminance8 = 6, // one byte a pixel, a height map (made a normal map when blended)
    kFormatRgb24Normal = 9 // three bytes a pixel, a normal map (blue, green, red)
};

// 0xbad530 (cdecl): the first mip level of `image` exactly width x height, or -1 (also when it has no levels).
int32_t __cdecl FindImageLevelOfSize(nGZSceneGraph::cIImageData *image, int32_t width, int32_t height);
// 0xbaaf20 (cdecl): makes *out a new image surface (the director's class 0x3b75b71b) of width x height in the ARGB format
// of the given channel bits (the pixel formats manager's slot 6), scratch pool, loads `level` of `image` into it through
// the image manipulator and locks it into `lock`. False, the surface made but not loaded, when it cannot be created.
bool __cdecl LockImageLevelAsSurface(nGZSceneGraph::cIImageData *image, nGZGraphic4::cIImageSurface **out,
                                     nGZGraphic4::cSurfaceLock *lock, uint32_t level, uint32_t width, uint32_t height,
                                     uint32_t totalBits, uint32_t alphaBits, uint32_t redBits, uint32_t greenBits,
                                     uint32_t blueBits);
// 0xbad5f0 (thiscall on the lock; fastcall here, ecx the lock): unlocks a held lock through its surface (slot 27) and
// lets the surface go, then clears the lock's bits, pitch, row bytes and rows. A lock without a surface is left alone.
void __fastcall UnlockSurfaceLock(nGZGraphic4::cSurfaceLock *lock);

class cBumpMapCompositedTextureUpdateStrategy : public cCompositedTextureUpdateStrategy {
public:
    static constexpr uint32_t kSize = 0x58;

    cBumpMapCompositedTextureUpdateStrategy() {}
    // 0xbaa650's body: the composite image released, then the base.
    ~cBumpMapCompositedTextureUpdateStrategy() override;

    // 7 (0xbac910, ret 0xc): makes `image` a one-level 24-bit normal map of the size, every pixel flat (ff 80 80). True.
    bool InitImage(nGZSceneGraph::cIImageData *image, uint32_t width, uint32_t height) override;
    // 8 (0xbacd40, ret 0xc): a new composite image holding the layer's level of the size: a 24-bit normal map widened to
    // 32 bits (opaque), any other format copied as it is and relabelled 32-bit ARGB (SetFormat). False, the composite
    // made but empty, when the layer has no level of the size.
    bool StartComposite(uint32_t width, uint32_t height, nGZSceneGraph::cIImageData *layer) override;
    // 9 (0xbaa700, ret 0xc): blends a normal-map or height-map layer (level 0 the composite's size) into the composite
    // through its mask (the mask's level closest to the size as an 8-bit surface, sampled nearest). A height map is
    // made a normal map first (the image manipulator, the layer's entry scale the amplitude). The alpha is not used.
    // False when either image is missing, the layer's format or size is wrong, it has no level of the size, or the
    // height map's surface cannot be made.
    bool BlendLayer(nGZSceneGraph::cIImageData *layer, nGZSceneGraph::cIImageData *mask, uint8_t alpha) override;
    // 10 (shared_vf_148260, ret 4): nothing to do. True.
    bool PostProcess(nGZSceneGraph::cIImageData *mask) override;
    // 11 (0xbaaff0, ret 4): copies the composite image into the surface (a memory surface over its level 0, the image
    // manipulator's CopySurface), then lets the image go.
    void WriteSurface(nGZGraphic4::cILockableSurface *surface) override;

    nGZSceneGraph::cIImageData *mImage = nullptr; // +0x54: the composite (counted)
};
static_assert(offsetof(cBumpMapCompositedTextureUpdateStrategy, mImage) == 0x54 &&
                  sizeof(cBumpMapCompositedTextureUpdateStrategy) == cBumpMapCompositedTextureUpdateStrategy::kSize,
              "cBumpMapCompositedTextureUpdateStrategy layout");

class cSpecMaskCompositedTextureUpdateStrategy : public cCompositedTextureUpdateStrategy {
public:
    static constexpr uint32_t kSize = 0x58;

    cSpecMaskCompositedTextureUpdateStrategy() {}
    // 0xbaa650's body: the composite image released, then the base.
    ~cSpecMaskCompositedTextureUpdateStrategy() override;

    // 7 (0xbac9e0, ret 0xc): makes `image` a one-level 8-bit image of the size, all zero. True.
    bool InitImage(nGZSceneGraph::cIImageData *image, uint32_t width, uint32_t height) override;
    // 8 (0xbacf30, ret 0xc): a new 8-bit composite image of the size holding the layer's level of the size. False, the
    // composite made but not filled, when the layer is not 8-bit or has no level of the size.
    bool StartComposite(uint32_t width, uint32_t height, nGZSceneGraph::cIImageData *layer) override;
    // 9 (shared_vf_1474a0, ret 0xc): the later layers are not used. False.
    bool BlendLayer(nGZSceneGraph::cIImageData *layer, nGZSceneGraph::cIImageData *mask, uint8_t alpha) override;
    // 10 (shared_vf_148260, ret 4): nothing to do. True.
    bool PostProcess(nGZSceneGraph::cIImageData *mask) override;
    // 11 (0xbab1c0, ret 4): lets the composite image go; nothing is written to the surface.
    void WriteSurface(nGZGraphic4::cILockableSurface *surface) override;

    nGZSceneGraph::cIImageData *mImage = nullptr; // +0x54: the composite (counted)
};
static_assert(offsetof(cSpecMaskCompositedTextureUpdateStrategy, mImage) == 0x54 &&
                  sizeof(cSpecMaskCompositedTextureUpdateStrategy) == cSpecMaskCompositedTextureUpdateStrategy::kSize,
              "cSpecMaskCompositedTextureUpdateStrategy layout");

// The hooked entry points on the image's objects.
struct cBumpMapCompositedTextureUpdateStrategyAdapters {
    // 0xbaa650 (slot 6 of both vtables): the two destructors are the same code on the same layout, so the one body
    // destroys either object as the bump map (its composite image, then the base).
    static cCompositedTextureUpdateStrategy *__fastcall DeletingDestruct(cBumpMapCompositedTextureUpdateStrategy *self,
                                                                         void *, uint32_t flags);
};

} // namespace nTSSG
