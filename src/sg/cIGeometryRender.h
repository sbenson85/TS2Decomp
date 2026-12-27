#pragma once
// nGZSceneGraph::cIGeometryRender (lane QR, scenegraph D3 part 2): the 10-slot interface the display list draws
// dynamic geometry through (cDynamicGeometryRect is the first class on it; cTSParticlesGeometry's vtable shares its
// slot 5 body). The names are ours; what each slot does is from cDynamicGeometryRect's bodies.
//
//   slots 0-2  cIGZUnknown (the count at +4)
//   3          IsSupported(uint32_t): the rect says true to everything
//   4          GetFlags: the address of the object's flag word (+8); the display list reads it as a GeometryInfo
//   5          GetDrawInfo(uint32_t): the address of two words inside the object (+0x34 in the rect: 4, 1); the display
//              list reads it as the subset's GeometrySubset
//   6          Prepare(4 words): the rect answers 0
//   7          Begin(index, context, first): draws a strip of two primitives (the strip type 5) from vertex `first`
//   8          Render(unused, context, flag, unused): fills the context's dynamic arrays and draws; answers the
//              vertex array's span start
//   9          the deleting destructor
#include "compgeom/CompGeom.h" // BoundBox, RigidTransform3
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>

namespace nGZGraphic4 {
class cIDeviceDX;
class cIDeviceState;
class cIDynamicVertexArray;
class cIVertexDeclarationDX;
class cIVertexFormat;
} // namespace nGZGraphic4

namespace nGZSceneGraph {

// A render pass as the shader parts, the pass apply functions and the geometry slots see it (cDisplayList's Pass is the
// whole object; only the fields they use are named here).
struct cGeometryRenderContext {
    uint8_t mBefore[4];
    uint32_t mFrameNumber; // +4 (tentative): shader constant source 0x14's third word
    float mTime; // +8: the animated parts' clock
    uint8_t mBeforeViewport[0x84 - 0xc];
    uint32_t mViewport[4]; // +0x84: the viewport cApplyRenderTarget sends and EndState restores (cViewportState's +8)
    uint8_t mBeforeTargets[0x9c - 0x94];
    cIGZUnknown *mPrimarySurface; // +0x9c: the compositing target's one surface (cApplyRenderTarget kind 0)
    cIGZUnknown *mPrimaryDepth;   // +0xa0: its depth surface
    uint32_t mSurfaceCount;       // +0xa4: the render target surfaces (mSurfaces), restored by EndState
    cIGZUnknown *mSurfaces[4];    // +0xa8
    cIGZUnknown *mDepth;          // +0xb8: their depth surface
    uint8_t mBeforeSize[0xc0 - 0xbc];
    uint32_t mWidth;  // +0xc0: pixels (the half-texel offset is 0.5 / this)
    uint32_t mHeight; // +0xc4
    uint8_t mBeforeView[0xdc - 0xc8];
    AffineTransform3 mView;        // +0xdc (cDisplayList's Pass: DrawViewer's frame)
    AffineTransform3 mViewInverse; // +0x110
    float mProjection[16];         // +0x144: the projection the parts start from and EndState restores
    float mViewMatrix[16]; // +0x184: the view as a 4x4 (shader constant sources 0xa, 0xc, 0xd)
    // +0x1c4: the matrix the viewer was drawn with (cDisplayList's Pass::mMatrices[2]); shader constant source 8.
    float mViewerMatrix[16];
    uint8_t mBeforeOuter[0x284 - 0x204];
    // +0x284: the pass before this one, whose viewport cApplyRenderTarget's viewport mode 1 sends (null: this one's)
    const cGeometryRenderContext *mOuter;
    uint8_t mBeforeShader[0x28c - 0x288];
    class cShader *mShader;          // +0x28c: the shader last applied
    class cIRenderableNode *mLastNode; // +0x290: the node of the item last applied
    class cIGeometryRender *mLastGeometry; // +0x294
    uint8_t mSamePass; // +0x298: set when the previous pass's setup is reused (the constants are then left as they are)
    uint8_t mBeforeStats[7];
    uint32_t mShaderChanges;                      // +0x2a0
    uint32_t mPassCount;                          // +0x2a4
    nGZGraphic4::cIDeviceDX *mDevice;             // +0x2a8
    nGZGraphic4::cIDeviceState *mState;           // +0x2ac
    nGZGraphic4::cIDynamicVertexArray *mVertices; // +0x2b0 (used when the render flag is set)
    nGZGraphic4::cIDynamicVertexArray *mVerticesB; // +0x2b4 (flag clear)
    nGZGraphic4::cIDynamicVertexArray *mIndices;   // +0x2b8 (flag set)
    nGZGraphic4::cIDynamicVertexArray *mIndicesB;  // +0x2bc (flag clear)
};
static_assert(offsetof(cGeometryRenderContext, mTime) == 8 && offsetof(cGeometryRenderContext, mViewerMatrix) == 0x1c4 && offsetof(cGeometryRenderContext, mViewport) == 0x84);
static_assert(offsetof(cGeometryRenderContext, mPrimarySurface) == 0x9c && offsetof(cGeometryRenderContext, mDepth) == 0xb8);
static_assert(offsetof(cGeometryRenderContext, mHeight) == 0xc4 && offsetof(cGeometryRenderContext, mView) == 0xdc);
static_assert(offsetof(cGeometryRenderContext, mProjection) == 0x144 && offsetof(cGeometryRenderContext, mOuter) == 0x284);
static_assert(offsetof(cGeometryRenderContext, mShader) == 0x28c && offsetof(cGeometryRenderContext, mSamePass) == 0x298);
static_assert(offsetof(cGeometryRenderContext, mShaderChanges) == 0x2a0 && offsetof(cGeometryRenderContext, mDevice) == 0x2a8);
static_assert(offsetof(cGeometryRenderContext, mState) == 0x2ac && offsetof(cGeometryRenderContext, mIndicesB) == 0x2bc);

// What slot 4 points at, as the display list's slot 28 (0xa9e700) reads it: the subset count, the bones and their bind
// frames (rigid transforms, 0x1c bytes each).
struct GeometryInfo {
    uint32_t mSubsets;                          // +0x00
    // UNKNOWN: +0x04: no reader of this word was found (the display list and cPrintCompositionTree read only the other
    // three words), and no geometry in src/ sets it.
    uint32_t mUnidentified04;
    uint32_t mBones;                            // +0x08
    const nGZCompGeom::RigidTransform3 *mBoneFrames; // +0x0c
};

// What slot 5 points at for a subset (the builder 0xaeae00 reads the layer, the format and +0x34; slot 28 all of it).
struct GeometrySubset {
    uint32_t mWords[2];
    int32_t mLayer;                  // +0x08
    // +0x0c the display list puts the format's id (slot 3) in an item's state bits 4-10
    nGZGraphic4::cIVertexFormat *mFormat;
    uint32_t mBoneCount;             // +0x10 the bones the subset uses (0: none)
    const int32_t *mBoneIndices;     // +0x14 the first is the subset's frame for its depth
    uint32_t mBlendCount;            // +0x18 the second count the material variant is asked for
    nGZCompGeom::BoundBox mBounds;   // +0x1c
    uint8_t mFlag;                   // +0x34 the state's bit 0
    uint8_t mSubKeyFlag;             // +0x35 the sub key's bit 16
};
static_assert(offsetof(GeometrySubset, mBounds) == 0x1c && offsetof(GeometrySubset, mFlag) == 0x34 &&
                  offsetof(GeometrySubset, mSubKeyFlag) == 0x35,
              "the display list's reads");

class cIGeometryRender : public cIGZUnknown {
public:
    virtual bool IsSupported(uint32_t what) = 0;                                                    // 3
    virtual uint32_t *GetFlags() = 0;                                                               // 4
    virtual uint32_t *GetDrawInfo(uint32_t what) = 0;                                               // 5
    // Slot 5's answer for geometry whose draw info is a subset record.
    const GeometrySubset *GetSubset(uint32_t index)
    {
        return reinterpret_cast<const GeometrySubset *>(GetDrawInfo(index));
    }
    virtual uint32_t Prepare(uint32_t index, cGeometryRenderContext *context,
                             nGZGraphic4::cIVertexDeclarationDX *declaration, uint32_t flag) = 0; // 6
    virtual void Begin(uint32_t index, cGeometryRenderContext *context, uint32_t first) = 0;    // 7
    virtual uint32_t Render(uint32_t unused0, cGeometryRenderContext *context, uint8_t flag, uint32_t unused3) = 0; // 8
    virtual ~cIGeometryRender() = default;                                                          // 9
};

} // namespace nGZSceneGraph
