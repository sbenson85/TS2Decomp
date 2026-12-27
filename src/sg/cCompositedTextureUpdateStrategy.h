#pragma once
// nTSSG's composited texture update strategy (lane 261113h, scenegraph row LT3b): the abstract base of the strategies that
// build a texture by stacking layer images (each with an optional mask image and a blend alpha), the season manager's
// composited textures among them. The game's class is `cCompositedTextureUpdateStrategy` in an anonymous namespace of
// the TSSG library (RTTI .?AUcCompositedTextureUpdateStrategy@?A0x38c7a7fe@@, vtable 0xe8babc, 0x54 bytes). Four
// vtables share its slots 3-5: its own (slots 7-11 pure), cDiffuseCompositedTextureUpdateStrategy's (0xe8baf0, 0x8c
// bytes, constructor 0xbaa570) and two more the factories 0xbab290 / 0xbad8f0 build inline (0xe8bb24, 0xe8bb58; their
// deleting destructor is the folded shared_vf_baa650, the image's).
//
// The layers come as two lists of resource names (cRZString, filled by the factories): the layer images and their masks
// (index for index). A name loads as "<name>_txtr" through the resource manager (class 0x1c4a276c, cIImageData), in its
// key's group or else in the fallback group 0x1c0532fa. A mask named like its layer shares the layer's image.
//
// Ours: the constructor 0xbaa4e0, the destructor body 0xbaa5d0, slot 6 (0xbaa6b0, only reached on a base object), slots
// 3-5 (0xbad5b0, 0xbad630, 0xbad590), the loader 0xbacff0 and the image loader 0xbad340, all hooked. The derived
// classes keep the image's constructors and slots 7-11 (row LT3b).
#include "rz/cRZString.h"
#include "sg/cTextureUpdateStrategy.h"
#include "simantics/cTSBehaviorTree.h" // RefPtrVector

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nGZSceneGraph {
class cIImageData;
}

namespace nTSSG {

class cCompositedTextureUpdateStrategy : public nRZSceneGraph::cTextureUpdateStrategy {
public:
    static constexpr uint32_t kSize = 0x54;
    static constexpr uint32_t kResourceService = 0x056b906e; // the framework's GetSystemService: the resource manager
    static constexpr uint32_t kResourceIid = 0x656b8efc;
    static constexpr uint32_t kFallbackGroup = 0x1c0532fa; // the group a name is looked up in when its own has nothing
    static constexpr uint32_t kDefaultSize = 0x100;        // the description's size when no layer image loaded
    static constexpr uint32_t kMinQualityBits = 0x38d1b717; // 1e-4f: the quality before the layers raise it

    // 0xbaa4e0 (thiscall, returns this): the base, empty lists, the post-process flag clear. The size and quality
    // words are left as they were (LoadLayers sets them).
    cCompositedTextureUpdateStrategy() {}
    // 0xbaa5d0: releases and frees the mask images, then the layer images, frees the alphas, the mask names, the
    // layer names (reverse member order), then the base.
    ~cCompositedTextureUpdateStrategy() override;
    cCompositedTextureUpdateStrategy(const cCompositedTextureUpdateStrategy &) = delete;
    cCompositedTextureUpdateStrategy &operator=(const cCompositedTextureUpdateStrategy &) = delete;

    bool GetDescription(uint32_t *width, uint32_t *height, uint32_t *levels, float *quality) override
    {
        return Describe(width, height, levels, quality);
    }
    void Update(nGZGraphic4::cILockableSurface *surface, uint32_t face, bool first) override
    {
        Composite(surface, face, first);
    }
    void Finish() override { ReleaseImages(); }

    // Slots 7-11, the derived classes' (pure here; names tentative, from how Composite calls them):
    // 7: makes `image` (a blank cImageData the layer had none of) a `width` x `height` layer.
    virtual bool InitImage(nGZSceneGraph::cIImageData *image, uint32_t width, uint32_t height) = 0;
    // 8: starts the composite with the first layer.
    virtual bool StartComposite(uint32_t width, uint32_t height, nGZSceneGraph::cIImageData *layer) = 0;
    // 9: blends a further layer through its mask with the layer's alpha.
    virtual bool BlendLayer(nGZSceneGraph::cIImageData *layer, nGZSceneGraph::cIImageData *mask, uint8_t alpha) = 0;
    // 10: when the post-process flag is set, runs over the first mask once every layer is in.
    virtual bool PostProcess(nGZSceneGraph::cIImageData *mask) = 0;
    // 11: writes the composite to the surface.
    virtual void WriteSurface(nGZGraphic4::cILockableSurface *surface) = 0;

    // 0xbad5b0 (slot 3, thiscall, ret 0x10): loads the layers (LoadLayers, every call: the lists grow until Finish
    // clears them) and answers their size, no mip levels, and the highest layer quality. True.
    bool Describe(uint32_t *width, uint32_t *height, uint32_t *levels, float *quality);
    // 0xbad630 (slot 4, thiscall, ret 0xc): loads the layers when none are loaded (gives up when still none), then for
    // each layer checks its image and mask cover the surface (a missing layer image is made blank, slot 7; only the
    // first layer may lack a mask) and starts (slot 8) or blends (slot 9) it; any failure ends the update there. Then
    // the post-process (slot 10) of the first mask when the flag is set (failing ends it), the write (slot 11) and
    // Finish (slot 5, through the vtable).
    void Composite(nGZGraphic4::cILockableSurface *surface, uint32_t face, bool first);
    // 0xbad590 (slot 5, thiscall): releases the loaded images, layers first, keeping the storage.
    void ReleaseImages();

    // 0xbacff0 (thiscall): appends an image cell per layer name (loaded, or null for an empty name) and then per mask
    // name (the layer's image again for a mask named as its layer, else loaded); a layer that fails to load, or a mask
    // left without an image, clears both image lists and ends it. The size starts at 0x100 x 0x100 and becomes the
    // smallest loaded width and height (signed); the quality starts at 1e-4 and rises to the highest layer quality.
    // Holds the resource manager for the duration.
    void LoadLayers();
    // 0xbad340 (__stdcall, ret 8): loads "<name>_txtr" (key class 0x1c4a276c) as a cIImageData into *out through the
    // resource manager, retrying in the fallback group when the key's own group failed. False without a manager.
    static bool __stdcall LoadLayerImage(const cRZString *name, void **out);

    std::vector<cRZString> mLayerNames; // +0x08: the layer images' resource names
    std::vector<cRZString> mMaskNames;  // +0x14: the masks' names (a mask per layer)
    std::vector<uint8_t> mAlphas;       // +0x20: each layer's blend alpha (the first layer, and layers past the end: 0xff)
    RefPtrVector mLayerImages{};        // +0x2c: counted cIImageData, a cell per layer name
    RefPtrVector mMaskImages{};         // +0x38: counted cIImageData, a cell per mask name
    int32_t mWidth;                     // +0x44
    int32_t mHeight;                    // +0x48
    float mQuality;                     // +0x4c
    bool mPostProcess = false;          // +0x50: run slot 10 on the first mask after the layers
};

static_assert(sizeof(cRZString) == 0x20, "layer names are 0x20-byte strings");
static_assert(offsetof(cCompositedTextureUpdateStrategy, mLayerNames) == 0x08 &&
                  offsetof(cCompositedTextureUpdateStrategy, mMaskNames) == 0x14 &&
                  offsetof(cCompositedTextureUpdateStrategy, mAlphas) == 0x20 &&
                  offsetof(cCompositedTextureUpdateStrategy, mLayerImages) == 0x2c &&
                  offsetof(cCompositedTextureUpdateStrategy, mMaskImages) == 0x38 &&
                  offsetof(cCompositedTextureUpdateStrategy, mWidth) == 0x44 &&
                  offsetof(cCompositedTextureUpdateStrategy, mQuality) == 0x4c &&
                  offsetof(cCompositedTextureUpdateStrategy, mPostProcess) == 0x50 &&
                  sizeof(cCompositedTextureUpdateStrategy) == cCompositedTextureUpdateStrategy::kSize,
              "cCompositedTextureUpdateStrategy layout");

// The hooked entry points on the image's objects.
struct cCompositedTextureUpdateStrategyAdapters {
    using Self = cCompositedTextureUpdateStrategy;
    static Self *__fastcall Construct(Self *self);                               // 0xbaa4e0
    static void __fastcall Destruct(Self *self);                                 // 0xbaa5d0
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags); // 0xbaa6b0 (slot 6)
};

} // namespace nTSSG
