#pragma once
// nGZSceneGraph::cIViewerRefNode: the viewer reference node as the display list's DrawViewer (slot 23 0xa9fb40) and
// view draw (slot 24 0xaa0920) ask it for a view. cViewerRefNode's vtable 0xe71b10 (147 slots, from the class info);
// the getters' bodies are cViewerRefNodeBaseImpl's (sg/cViewerRefNodeBaseImpl.h). Names of slots 88-120 are from
// their bodies (cViewerRefNodeBaseT 0xa69340.., tentative facts of lane 261130b).
#include "sg/SGNodeInterfaces.h"

#include <cstdint>

namespace nGZSceneGraph {

struct cViewerTargetSize;
struct cViewerRefEntry;
class cIDisplayListRenderStrategy;

// How the view's target is cleared (slot 104 fills it; the default render strategy hands it to the device's Clear):
// bit 0 of the flags clears the colour, bit 1 depth and stencil.
struct cViewerClearInfo {
    uint32_t mFlags;
    float mColor[4];
    float mDepth;
    uint32_t mStencil;
};
static_assert(sizeof(cViewerClearInfo) == 0x1c, "the default render strategy's frame");

// The viewer base's level (slots 87-122), cViewerRefNodeBaseT's: both viewer classes have it (cViewerRefNode and
// cViewerRefNodeRecursive), and the display list's DrawViewer takes it.
class cIViewerRefNodeBase : public cIRenderableNode {
public:
    // 87: how the viewer's passes match a node's layer tag (cIRenderableNode::SetLayerTag) to the viewer's own: 0 draws
    // nodes whose tag equals it, 1 those whose tag differs, 2 ignores tags (Pass::Shows; a new pass's copy is 2).
    virtual uint8_t GetLayerTagMatch() = 0;
    virtual uint32_t GetDetailLimit() = 0; // 88: the detail limit (the renderable Impl's +0x68)
    // 89 / 90: the renderable Impl's +0x6c, only stored and read back (no reader of its value is known).
    virtual uint32_t GetDrawFrame() = 0;
    virtual void SetDrawFrame(uint32_t value) = 0;
    virtual void SetClearInfo(const cViewerClearInfo *info) = 0; // 91 (slot 104 reads it back)
    // 92: one held texture to render into, with its depth surface and the scale (cViewerRefNodeBaseImpl::SetExplicit).
    virtual void SetExplicitTexture(cIGZUnknown *texture, cIGZUnknown *textureDepth, float scale) = 0;
    virtual void SetTextures(uint32_t count, cIGZUnknown *const *textures, cIGZUnknown *textureDepth, float scale) = 0; // 93
    virtual void SetTexture(uint32_t id) = 0;                            // 94: a texture-manager texture by id
    // 95: the texture of the name (`texture`, when given, added to the texture manager under it).
    virtual void SetTextureByName(const char *name, cIGZUnknown *texture) = 0;
    virtual void SetSurfaces(cIGZUnknown *color, cIGZUnknown *depth) = 0; // 96
    virtual void SetRenderType(uint32_t type) = 0;                       // 97: the word slot 115 answers (Impl +0xc4)
    virtual void SetLayerTagMatch(uint32_t) = 0; // 98: the byte GetLayerTagMatch reads (stored as a byte)
    // 99: the per-view state a render strategy keeps on the viewer (the dynamic strategy's frame state; slot 116).
    virtual void SetStrategyState(cIGZUnknown *state) = 0;
    virtual void SetRenderStrategy(cIGZUnknown *strategy) = 0; // 100: what slot 117 answers (Impl +0xa4)
    virtual void SetBoundAndPlane(cIBoundedNode *bound, const float *plane, uint32_t flags) = 0; // 101
    virtual void SetBound(cIBoundedNode *bound) = 0;                                              // 102
    // 103: the visibility query filter (Impl +0x70, counted; callers hand it a cIVisibilityQueryFilter; slot 122).
    virtual void SetVisibilityFilter(cIGZUnknown *filter) = 0;
    // 104: how to clear the view's target (the default render strategy presets the colour to 1, 0, 0, 0).
    virtual void GetClearInfo(cViewerClearInfo *out) = 0;
    // 105 0xae0e00: how many textures the view renders into (cViewerRefNodeBaseImpl::GetTextureCount).
    virtual uint32_t GetTextureCount() = 0;
    virtual cIGZUnknown *GetTexture(int32_t index) = 0;                     // 106 0xae1200
    virtual cIGZUnknown *GetTextureDepthSurface() = 0;                             // 107 0xae10f0
    virtual uint32_t GetTextureHandle() = 0;                                // 108: the texture-manager handle (+0x98)
    virtual cIGZUnknown *GetHandleTexture() = 0;                            // 109 0xae1340
    virtual cViewerTargetSize *GetTargetSize(cViewerTargetSize *out) = 0;   // 110 0xae1000
    virtual cIGZUnknown *GetColorSurface() = 0;                             // 111 0xae0bd0
    virtual cIGZUnknown *GetDepthSurface() = 0;                             // 112 0xae0b90
    virtual bool IsDeviceViewMode() = 0;                                    // 113
    virtual bool UsesDeviceTargets() = 0;                                   // 114
    // 115: the view's render type (the display list's log prints it).
    virtual uint32_t GetRenderType() = 0;
    virtual cIGZUnknown *GetStrategyState() = 0; // 116: what slot 99 set (Impl +0xa8), not counted for the caller
    // 117: the view's own render strategy, or null (the display list's is used).
    virtual cIDisplayListRenderStrategy *GetRenderStrategy() = 0;
    virtual cIBoundedNode *GetBound() = 0; // 118: the held bound node
    virtual float *GetPlane() = 0;         // 119: the plane (four floats)
    virtual uint32_t GetPlaneFlags() = 0;  // 120: the plane's flags (+0xc0)
    // 121: the holder of the view's frame cache (asked for cFrameCache::kIid). Not counted for the caller.
    virtual cIGZUnknown *GetFrameCacheHolder() = 0;
    // 122: slot 103's visibility filter (the display list keeps it in its pass, as Pass::mVisibilityFilter; the pass's
    // older name was mTextureMode, and the slot GetTextureMode before 2026-11-30). Not counted for the caller.
    virtual cIGZUnknown *GetVisibilityFilter() = 0;
};

class cIViewerRefNode : public cIViewerRefNodeBase {
public:
    // ---- cViewerRefNode's own level (slots 123-146; lane TZ, sg/cViewerRefNode.h) ----
    // A view's entries: each one a viewport, a projection and the view's placement relative to the node
    // (cViewerRefEntry, sg/cViewerRefNodeImpl.h). `index` is never range-checked.
    virtual void Render() = 0;                                                       // 123: every entry drawn
    virtual void ResizeEntries(uint32_t count) = 0;                                  // 124
    virtual void SetEntryPlacement(uint32_t index, const cRigidTransform *placement) = 0; // 125
    virtual void SetMaterialCount(uint32_t index, uint32_t count) = 0;               // 126
    virtual void SetMaterial(uint32_t index, uint32_t slot, const char *name) = 0;   // 127
    virtual void SetViewport(uint32_t index, float x, float y, float w, float h) = 0; // 128
    virtual void SetSubrect(uint32_t index, float x, float y, float w, float h) = 0; // 129
    virtual void SetFixedAspect(uint32_t index, uint8_t fixed) = 0;                  // 130
    virtual void SetPixelAspect(uint32_t index, float aspect) = 0;                   // 131
    virtual void SetPerspective(uint32_t index, float fov) = 0;                      // 132
    virtual void SetDepthRange(uint32_t index, float min, float max) = 0;            // 133
    virtual void SetNearFar(uint32_t index, float nearClip, float farClip) = 0;      // 134
    virtual void SetOffsets(uint32_t index, float x, float y) = 0;                   // 135
    virtual void SetOrtho(uint32_t index, float left, float right, float bottom, float top, float nearClip,
                          float farClip) = 0;                                         // 136
    virtual void SetProjection(uint32_t index, const float *matrix) = 0;             // 137: sixteen floats
    virtual uint32_t GetEntryCount() = 0;                                            // 138
    virtual cViewerRefEntry *GetEntry(uint32_t index) = 0;                           // 139: brought up to date first
    virtual cRigidTransform *GetView(cRigidTransform *out, uint32_t index) = 0;      // 140
    virtual float *GetViewport(float *out, uint32_t index) = 0;                      // 141: a 4x4 matrix
    virtual float *WorldToScreen(float *out, const float *point, uint32_t index) = 0; // 142
    virtual float *WorldToClip(float *out, const float *point, uint32_t index) = 0;  // 143
    virtual float *ScreenToWorld(float *out, const float *point, uint32_t index) = 0; // 144
    virtual float *ClipToWorld(float *out, const float *point, uint32_t index) = 0;  // 145
};

// cViewerRefNodeRecursive's (vtable 0xe72eac, 126 slots; lane VF, sg/cViewerRefNodeRecursive.h): the viewer base's
// level, then the materials the node's view is drawn with.
class cIViewerRefNodeRecursive : public cIViewerRefNodeBase {
public:
    virtual void SetMaterialCount(uint32_t count) = 0;               // 123
    virtual void SetMaterial(uint32_t index, const char *name) = 0;  // 124
};

} // namespace nGZSceneGraph
