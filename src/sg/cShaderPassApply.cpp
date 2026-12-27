// The eight pass apply functions (0xaa44d0, 0xaa3d70, 0xaa3e90, 0xaa3f70, 0xaa40a0, 0xaa4180, 0xaa42b0, 0xaa43a0): one
// body, the three choices Setup makes for a pass as template arguments. See src/sg/cShader.h.
#include "sg/cShader.h"

#include "game/game.h"
#include "gz/RenderStates.h"
#include "gz/cDeviceStateDX.h"
#include "gz/cShaderProgramsDX.h"
#include "gz/cStateBlockDX.h"
#include "gz/cVertexFormat.h"
#include "sg/cIGeometryRender.h"
#include "sg/cShaderDynamicRectPreRenderStrategy.h"

#include <cstdint>
#include <cstring>

namespace nGZSceneGraph {

using nGZGraphic4::cClippingState;
using nGZGraphic4::cIDeviceState;

namespace {

constexpr uint8_t kClippingId = 3;
constexpr uint32_t kNoDraw = 0xffffffff; // *out when the geometry has nothing to draw

void ApplyAll(const ShaderPartVec &parts, cGeometryRenderContext *ctx, ShaderFrame *frame)
{
    for (cIShaderComponent **p = parts.mBegin; p != parts.mEnd; ++p) (*p)->Apply(ctx, frame);
}

} // namespace

template <bool kPreprocess, bool kHardware, bool kMapped>
void ShaderPass::Apply(cGeometryRenderContext *ctx, ShaderFrame *frame, uint32_t *out, uint32_t flag)
{
    if constexpr (kMapped) frame = mStrategy->MapFrame(frame, ctx);
    if constexpr (kPreprocess) {
        ctx->mState->SetVertexShader(mPreprocessProgram);
        ApplyAll(mPreprocessControllers, ctx, frame);
        *out = frame->mGeometry->Prepare(frame->mSubset, ctx,
                                         mPreprocessDeclaration, mHardwareVertexProcessing);
    }
    if (*out == kNoDraw) return;
    if (static_cast<uint8_t>(flag) || mAlwaysApplyStateBlock) ctx->mState->ApplyStateBlock(mStateBlock);
    auto clipping = nGZGraphic4::cStateHeader::Make<cClippingState>(kClippingId);
    clipping.mEnabled = static_cast<uint8_t>(((frame->mDrawFlags >> 1) & 1) | mClipAlways | mHardwareVertexProcessing);
    ctx->mState->ApplyStateCommand(&clipping);
    ApplyAll(mDynamicControllers, ctx, frame);
    if constexpr (kHardware)
        *out = frame->mGeometry->Render(frame->mSubset, ctx, mHardwareVertexProcessing, mWholeVertexFormat);
    else
        frame->mGeometry->Begin(frame->mSubset, ctx, *out);
}

template void ShaderPass::Apply<false, false, false>(cGeometryRenderContext *, ShaderFrame *, uint32_t *, uint32_t);
template void ShaderPass::Apply<true, false, false>(cGeometryRenderContext *, ShaderFrame *, uint32_t *, uint32_t);
template void ShaderPass::Apply<false, true, false>(cGeometryRenderContext *, ShaderFrame *, uint32_t *, uint32_t);
template void ShaderPass::Apply<true, true, false>(cGeometryRenderContext *, ShaderFrame *, uint32_t *, uint32_t);
template void ShaderPass::Apply<false, false, true>(cGeometryRenderContext *, ShaderFrame *, uint32_t *, uint32_t);
template void ShaderPass::Apply<true, false, true>(cGeometryRenderContext *, ShaderFrame *, uint32_t *, uint32_t);
template void ShaderPass::Apply<false, true, true>(cGeometryRenderContext *, ShaderFrame *, uint32_t *, uint32_t);
template void ShaderPass::Apply<true, true, true>(cGeometryRenderContext *, ShaderFrame *, uint32_t *, uint32_t);

namespace {
template <typename T> ShaderPass::ApplyFn AsApplyFn(T pmf)
{
    static_assert(sizeof(T) == sizeof(ShaderPass::ApplyFn), "single-inheritance members only");
    ShaderPass::ApplyFn fn;
    std::memcpy(&fn, &pmf, sizeof(fn));
    return fn;
}
} // namespace

ShaderPass::ApplyFn ShaderPass::ApplyFor(uint32_t index)
{
    switch (index) {
    case 0: return AsApplyFn(&ShaderPass::Apply<false, false, false>); // 0xaa44d0
    case 1: return AsApplyFn(&ShaderPass::Apply<true, false, false>);  // 0xaa3d70
    case 2: return AsApplyFn(&ShaderPass::Apply<false, true, false>);  // 0xaa3e90
    case 3: return AsApplyFn(&ShaderPass::Apply<true, true, false>);   // 0xaa3f70
    case 4: return AsApplyFn(&ShaderPass::Apply<false, false, true>);  // 0xaa40a0
    case 5: return AsApplyFn(&ShaderPass::Apply<true, false, true>);   // 0xaa4180
    case 6: return AsApplyFn(&ShaderPass::Apply<false, true, true>);   // 0xaa42b0
    default: return AsApplyFn(&ShaderPass::Apply<true, true, true>);   // 0xaa43a0
    }
}

} // namespace nGZSceneGraph
