#include "gz/RenderStates.h"

#include <new>

// The render states (src/gz/RenderStates.h): the destructor, CloneInto and the three out-of-line copy constructors. A
// copy takes the head (id and size), the stage or sampler number and the state's fields; padding is not copied.

namespace nGZGraphic4 {

__declspec(noinline) cStateHeader::~cStateHeader() {}

void cAlphaBlendState::CloneInto(void *dest) const
{
    ::new (dest) cAlphaBlendState(*this);
}

void cAlphaTestFunction::CloneInto(void *dest) const
{
    ::new (dest) cAlphaTestFunction(*this);
}

void cAlphaTestState::CloneInto(void *dest) const
{
    ::new (dest) cAlphaTestState(*this);
}

void cClippingState::CloneInto(void *dest) const
{
    ::new (dest) cClippingState(*this);
}

void cColorScalarState::CloneInto(void *dest) const
{
    ::new (dest) cColorScalarState(*this);
}

void cColorWriteEnableState::CloneInto(void *dest) const
{
    ::new (dest) cColorWriteEnableState(*this);
}

void cCullModeState::CloneInto(void *dest) const
{
    ::new (dest) cCullModeState(*this);
}

void cDepthTestFunction::CloneInto(void *dest) const
{
    ::new (dest) cDepthTestFunction(*this);
}

void cDepthTestState::CloneInto(void *dest) const
{
    ::new (dest) cDepthTestState(*this);
}

void cFFLightingState::CloneInto(void *dest) const
{
    ::new (dest) cFFLightingState(*this);
}

void cFillModeState::CloneInto(void *dest) const
{
    ::new (dest) cFillModeState(*this);
}

void cShadingState::CloneInto(void *dest) const
{
    ::new (dest) cShadingState(*this);
}

void cSpecularAddState::CloneInto(void *dest) const
{
    ::new (dest) cSpecularAddState(*this);
}

void cStencilOperationState::CloneInto(void *dest) const
{
    ::new (dest) cStencilOperationState(*this);
}

void cTexCoordInterpolationState::CloneInto(void *dest) const
{
    ::new (dest) cTexCoordInterpolationState(*this);
}

void cDepthRangeState::CloneInto(void *dest) const
{
    ::new (dest) cDepthRangeState(*this);
}

void cFFPerVertexColorState::CloneInto(void *dest) const
{
    ::new (dest) cFFPerVertexColorState(*this);
}

void cFFTextureCoordsSourceState::CloneInto(void *dest) const
{
    ::new (dest) cFFTextureCoordsSourceState(*this);
}

void cFFTextureTransformTypeState::CloneInto(void *dest) const
{
    ::new (dest) cFFTextureTransformTypeState(*this);
}

void cStencilState::CloneInto(void *dest) const
{
    ::new (dest) cStencilState(*this);
}

void cTextureAddressingState::CloneInto(void *dest) const
{
    ::new (dest) cTextureAddressingState(*this);
}

void cStencilFunctionState::CloneInto(void *dest) const
{
    ::new (dest) cStencilFunctionState(*this);
}

void cTextureFilterState::CloneInto(void *dest) const
{
    ::new (dest) cTextureFilterState(*this);
}

void cTextureMipFilterState::CloneInto(void *dest) const
{
    ::new (dest) cTextureMipFilterState(*this);
}

void cFFEnabledLights::CloneInto(void *dest) const
{
    ::new (dest) cFFEnabledLights(*this);
}

void cTextureBlendState::CloneInto(void *dest) const
{
    ::new (dest) cTextureBlendState(*this);
}

void cRenderTargetsState::CloneInto(void *dest) const
{
    ::new (dest) cRenderTargetsState(*this);
}

void cScissorTestState::CloneInto(void *dest) const
{
    ::new (dest) cScissorTestState(*this);
}

void cViewportState::CloneInto(void *dest) const
{
    ::new (dest) cViewportState(*this);
}

void cFogState::CloneInto(void *dest) const
{
    ::new (dest) cFogState(*this);
}

void cFFMaterial::CloneInto(void *dest) const
{
    ::new (dest) cFFMaterial(*this);
}

void cFFTextureMatrixState::CloneInto(void *dest) const
{
    ::new (dest) cFFTextureMatrixState(*this);
}

void cFFLight::CloneInto(void *dest) const
{
    ::new (dest) cFFLight(*this);
}

cTextureBlendState::cTextureBlendState(const cTextureBlendState &other)
    : cTextureStageStateHeader(other),
      mResultArg(other.mResultArg),
      mColorOp(other.mColorOp),
      mColorArg1(other.mColorArg1),
      mColorArg2(other.mColorArg2),
      mColorArg0(other.mColorArg0),
      mAlphaOp(other.mAlphaOp),
      mAlphaArg1(other.mAlphaArg1),
      mAlphaArg2(other.mAlphaArg2),
      mAlphaArg0(other.mAlphaArg0)
{
}

cFogState::cFogState(const cFogState &other)
    : cStateHeader(other),
      mEnabled(other.mEnabled),
      mRangeFog(other.mRangeFog),
      mTableFog(other.mTableFog),
      mMode(other.mMode),
      mColor(other.mColor),
      mStart(other.mStart),
      mEnd(other.mEnd),
      mDensity(other.mDensity)
{
}

cFFLight::cFFLight(const cFFLight &other)
    : cStateHeader(other),
      mIndex(other.mIndex),
      mKind(other.mKind),
      mPosition(other.mPosition),
      mDirection(other.mDirection),
      mDiffuse(other.mDiffuse),
      mSpecular(other.mSpecular),
      mAttenuation0(other.mAttenuation0),
      mAttenuation1(other.mAttenuation1),
      mAttenuation2(other.mAttenuation2),
      mTheta(other.mTheta),
      mPhi(other.mPhi),
      mRange(other.mRange)
{
}

} // namespace nGZGraphic4
