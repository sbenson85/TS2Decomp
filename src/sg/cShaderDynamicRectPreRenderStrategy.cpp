// nGZSceneGraph::cShaderDynamicRectPreRenderStrategy (lane 261126v): see cShaderDynamicRectPreRenderStrategy.h.
#include "sg/cShaderDynamicRectPreRenderStrategy.h"

#include "gz/cVertexFormat.h"
#include "misc/UtilitiesC.h" // AffineTransform3
#include "sg/cDynamicGeometryRect.h"
#include "sg/cIGeometryRender.h" // GeometrySubset

namespace nGZSceneGraph {

namespace {

// The variant key's third word as the rect draws it: the rect format's bits at 4-10, the frame's bits 11-14 (the pass's
// render type, cDisplayList::BuildDrawItem) and the rect's flag at bit 0; every other bit clear.
uint32_t RectState(const GeometrySubset *rect, uint32_t frameState)
{
    uint32_t state = (rect->mFormat->GetId() << 4) & 0x7f0;
    state |= frameState & 0x7800;
    state |= rect->mFlag != 0 ? 1u : 0u;
    return state;
}

const GeometrySubset *RectSubset(cDynamicGeometryRect *rect)
{
    return reinterpret_cast<const GeometrySubset *>(rect->GetDrawInfo(0));
}

} // namespace

cIGZUnknown *__cdecl cShaderDynamicRectPreRenderStrategy::Create() { return new cShaderDynamicRectPreRenderStrategy; }

uint32_t __cdecl cShaderDynamicRectPreRenderStrategy::GetClassId() { return kDirectorClassId; }

cShaderDynamicRectPreRenderStrategy::cShaderDynamicRectPreRenderStrategy()
{
    mItem.mState[0] = mItem.mState[1] = mItem.mState[2] = 0;
    mGeometry.Assign(new cDynamicGeometryRect);
}

cShaderDynamicRectPreRenderStrategy::~cShaderDynamicRectPreRenderStrategy() noexcept { mGeometry.Assign(nullptr); }

bool cShaderDynamicRectPreRenderStrategy::QueryInterface(uint32_t iid, void **out)
{
    if (out == nullptr) return false;
    if (iid == cIShaderPreRenderStrategy::kIid) {
        *out = this;
        AddRef();
        return true;
    }
    if (iid == kClassId) { // the class's own id, uncounted (IsEquivalent's test)
        *out = this;
        return true;
    }
    return cShaderComponentT::QueryInterface(iid, out);
}

uint32_t cShaderDynamicRectPreRenderStrategy::GetHash() { return ShaderHashMix(cIShaderPreRenderStrategy::kIid); }

// Every dynamic rect strategy is equivalent to every other (the answer is whether `other` is one).
bool cShaderDynamicRectPreRenderStrategy::IsEquivalent(cIGZUnknown *other)
{
    void *self;
    return other->QueryInterface(kClassId, &self);
}

ShaderFrame *cShaderDynamicRectPreRenderStrategy::MapFrame(ShaderFrame *frame, cGeometryRenderContext *)
{
    // ORIGINAL-BUG: the identity placement the mapped item points at is this function's local, so mItem.mPlacement
    // dangles into the dead stack frame once MapFrame returns, and whoever reads it gets whatever the stack holds then.
    AffineTransform3 identity{};
    identity.mMatrix[0] = identity.mMatrix[4] = identity.mMatrix[8] = 1.0f;

    const GeometrySubset *const rect = RectSubset(mGeometry.Get());
    const DrawItem *const from = reinterpret_cast<const DrawItem *>(frame);
    mItem.mMaterialIndex = from->mMaterialIndex;
    mItem.mMaterial = from->mMaterial;
    mItem.mSortKey = from->mSortKey;
    mItem.mGeometry = static_cast<cIGeometryRender *>(mGeometry.Get());
    // The sub key: the low half 0 (the rect's one subset), the high half the frame's with bit 1 (clipping) set.
    mItem.mSubKey = static_cast<uint32_t>(static_cast<uint16_t>((from->mSubKey >> 16) | 2)) << 16;
    mItem.mLayer = from->mLayer;
    mItem.mDepth = from->mDepth;
    mItem.mSubsetWord = from->mSubsetWord;
    mItem.mBlendWeights = from->mBlendWeights;
    mItem.mPlacement = &identity;
    mItem.mRecord = from->mRecord;
    mItem.mLightBlock = nullptr;
    mItem.mState[0] = mItem.mState[1] = 0;
    mItem.mState[2] = RectState(rect, from->mState[2]);
    // mMaterialName and mUserData stay as they were.
    return reinterpret_cast<ShaderFrame *>(&mItem);
}

ShaderKey *cShaderDynamicRectPreRenderStrategy::MapKey(ShaderKey *out, const ShaderKey *key)
{
    const GeometrySubset *const rect = RectSubset(mGeometry.Get());
    out->w[0] = out->w[1] = 0;
    out->w[2] = RectState(rect, key->w[2]);
    return out;
}

} // namespace nGZSceneGraph
