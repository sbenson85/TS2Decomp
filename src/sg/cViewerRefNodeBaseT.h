#pragma once
// nGZSceneGraph::cViewerRefNodeBaseT: the viewer base's node level (slots 87-122 of cIViewerRefNodeBase) and the
// renderable slots both viewer classes change, over cRenderableNodeT (sg/SGRenderableTemplates.h). The game instantiates
// it for cViewerRefNode (lane TZ, sg/cViewerRefNode.h; Impl cViewerRefNodeImpl, at node+0xc) and cViewerRefNodeRecursive
// (lane VF, sg/cViewerRefNodeRecursive.h; Impl cViewerRefNodeRecursiveImpl, whose viewer base sits at Impl+4 behind its
// own vtable). `Impl` derives from cViewerRefNodeBaseImpl; the slots reach the base's members through it.
//
// The game's copies for cViewerRefNode: 0xa69340 (91), 0xa65550 (104), 0xa69680 (103) and the forwarders listed in
// db/status/cViewerRefNode.jsonl; for cViewerRefNodeRecursive: db/status/cViewerRefNodeRecursive.jsonl.
#include "sg/SGRenderableTemplates.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cTransformNode.h" // node_family's iterators
#include "sg/cViewerRefNodeBaseImpl.h"

#include <cstdint>

namespace nGZSceneGraph {

template <class Interface, class Impl, class Traits>
class cViewerRefNodeBaseT : public cRenderableNodeT<Interface, Impl, Traits> {
protected:
    // The viewer base's part of the Impl (the Recursive's is at Impl+4).
    cViewerRefNodeBaseImpl &Base() { return this->mImpl; }

public:
    enum : uint32_t { kViewerFlag = 8, kUnboundedFlag = 0xb };

    // The level's constructor: flag 8 set and flag 0xb cleared, after the renderable node's.
    cViewerRefNodeBaseT()
    {
        Base().SetFlag(kViewerFlag, true);
        Base().SetFlag(kUnboundedFlag, false);
    }

    // 43 / 44 (the composition family's iterators, on the Impl's composition part).
    void *MakeIterator43(void *out, uint32_t a, const void *filter) override
    {
        return node_family::BuildIterator43(static_cast<cCompositionTreeNodeImpl *>(&Base()), out, this, a, filter);
    }
    void *MakeIterator44(void *out, uint32_t a, const void *filter) override
    {
        return node_family::BuildIterator44(static_cast<cCompositionTreeNodeImpl *>(&Base()), out, this, a, filter);
    }
    // 60: the renderable Impl's SetWorldTransform.
    void OnContentChanged(const cRigidTransform *transform, const cLimitTransform *limits, uint32_t count) override
    {
        Base().SetWorldTransform(transform, limits, count);
    }
    // 70 / 73-75: the held bound node's; 71 / 72 go to the Impl through the bounded template.
    bool IsEverywhere() override { return Base().IsEverywhere(); }
    bool IntersectsBound(nGZCompGeom::cIBound *bound, const AffineTransform3 *boundFrame) override
    {
        return Base().IntersectsBound(bound, boundFrame);
    }
    bool IntersectsLinear(nGZCompGeom::cILinear3 *linear) override { return Base().IntersectsLinear(linear); }
    bool FirstHitLinear(float *t, nGZCompGeom::cILinear3 *linear) override { return Base().FirstHitLinear(t, linear); }
    // 82: the cull walk (the base Impl's CullAndDraw).
    void Draw(void *viewer, uint32_t planeMask) override
    {
        Base().CullAndDraw(this, static_cast<cViewerView *>(viewer), planeMask);
    }

    // ---- the viewer base level (87-122) ----
    uint8_t GetLayerTagMatch() override { return Base().mLayerTagMatch; }
    uint32_t GetDetailLimit() override { return Base().mDetailLimit; }
    uint32_t GetDrawFrame() override { return Base().mDrawFrame; }
    void SetDrawFrame(uint32_t value) override { Base().mDrawFrame = value; }
    // 91: the clear description stored (the base Impl's +0xcc..+0xe8).
    void SetClearInfo(const cViewerClearInfo *info) override
    {
        cViewerRefNodeBaseImpl &b = Base();
        b.mClearFlags = info->mFlags;
        for (int i = 0; i < 4; ++i) b.mClearColor[i] = info->mColor[i];
        b.mClearDepth = info->mDepth;
        b.mClearStencil = info->mStencil;
    }
    void SetExplicitTexture(cIGZUnknown *texture, cIGZUnknown *textureDepth, float scale) override { Base().SetExplicit(texture, textureDepth, scale); }
    void SetTextures(uint32_t count, cIGZUnknown *const *textures, cIGZUnknown *textureDepth, float scale) override
    {
        Base().SetTextures(count, textures, textureDepth, scale);
    }
    void SetTexture(uint32_t id) override { Base().SetTexture(id); }
    void SetTextureByName(const char *name, cIGZUnknown *texture) override { Base().SetTextureByName(name, texture); }
    void SetSurfaces(cIGZUnknown *color, cIGZUnknown *depth) override { Base().SetSurfaces(color, depth); }
    void SetRenderType(uint32_t value) override { Base().mRenderType = value; }
    void SetLayerTagMatch(uint32_t value) override { Base().mLayerTagMatch = static_cast<uint8_t>(value); }
    void SetStrategyState(cIGZUnknown *ref) override { Base().SetStrategyState(ref); }
    void SetRenderStrategy(cIGZUnknown *ref) override { Base().SetRenderStrategy(ref); }
    void SetBoundAndPlane(cIBoundedNode *bound, const float *plane, uint32_t flags) override
    {
        Base().SetBoundAndPlane(this, bound, plane, flags);
    }
    void SetBound(cIBoundedNode *bound) override { Base().SetBound(this, bound); }
    // 103: the +0x70 reference, counted (nothing when it is the same).
    void SetVisibilityFilter(cIGZUnknown *ref) override
    {
        cIGZUnknown *const old = Base().mVisibilityFilter;
        if (ref == old) return;
        if (ref) ref->AddRef();
        Base().mVisibilityFilter = ref;
        if (old) old->Release();
    }
    // 104: slot 91's description read back.
    void GetClearInfo(cViewerClearInfo *out) override
    {
        cViewerRefNodeBaseImpl &b = Base();
        out->mFlags = b.mClearFlags;
        for (int i = 0; i < 4; ++i) out->mColor[i] = b.mClearColor[i];
        out->mDepth = b.mClearDepth;
        out->mStencil = b.mClearStencil;
    }
    uint32_t GetTextureCount() override { return Base().GetTextureCount(); }
    cIGZUnknown *GetTexture(int32_t index) override { return Base().GetTextureN(index); }
    cIGZUnknown *GetTextureDepthSurface() override { return Base().GetTextureDepthSurface(); }
    uint32_t GetTextureHandle() override { return Base().mTextureHandle; }
    cIGZUnknown *GetHandleTexture() override { return Base().GetHandleTexture(); }
    cViewerTargetSize *GetTargetSize(cViewerTargetSize *out) override
    {
        Base().GetTargetSize(out);
        return out;
    }
    cIGZUnknown *GetColorSurface() override { return Base().GetColorSurface(); }
    cIGZUnknown *GetDepthSurface() override { return Base().GetDepthSurface(); }
    bool IsDeviceViewMode() override { return Base().IsDeviceViewMode(); }
    bool UsesDeviceTargets() override { return Base().UsesDeviceTargets(); }
    uint32_t GetRenderType() override { return Base().mRenderType; }
    cIGZUnknown *GetStrategyState() override { return Base().mStrategyState; }
    cIDisplayListRenderStrategy *GetRenderStrategy() override
    {
        return reinterpret_cast<cIDisplayListRenderStrategy *>(Base().mRenderStrategy);
    }
    cIBoundedNode *GetBound() override { return Base().mBound; }
    float *GetPlane() override { return Base().mPlane; }
    uint32_t GetPlaneFlags() override { return Base().mPlaneFlags; }
    cIGZUnknown *GetFrameCacheHolder() override { return Base().mEvent74; }
    // 122: the +0x70 reference (the interface's name for it is older than this reading).
    cIGZUnknown *GetVisibilityFilter() override { return Base().mVisibilityFilter; }
};

} // namespace nGZSceneGraph
