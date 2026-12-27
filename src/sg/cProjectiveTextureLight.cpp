// nTSSG::cProjectiveTextureLight (lane 261124r): see the header.
#include "sg/cProjectiveTextureLight.h"

#include "game/original.h"
#include "sg/cTSRenderTargetTextureManager.h" // cITSRenderTargetTextureManager
#include "ts/cTSCommonSystem.h"

#include <cstring>
#include "rz/ServiceGetters.h" // GetCachedCommonSystem (0xb38f60)

#pragma comment(linker, "/alternatename:_cProjectiveTextureLight_Constructor=??0cProjectiveTextureLight@nTSSG@@QAE@XZ")

extern "C" const int cProjectiveTextureLight_Anchor = 1;

namespace nTSSG {

static_assert(sizeof(cProjectiveTextureLight) == cProjectiveTextureLight::kSize, "cProjectiveTextureLight size");
static_assert(offsetof(cProjectiveTextureLight, mTexture) == 0x4c, "cProjectiveTextureLight texture");
static_assert(offsetof(cProjectiveTextureLight, mStage0) == 0x50, "cProjectiveTextureLight stage 0");
static_assert(offsetof(cProjectiveTextureLight, mStage1) == 0x90, "cProjectiveTextureLight stage 1");
static_assert(offsetof(cProjectiveTextureLight, mFourCoordinates) == 0xd0, "cProjectiveTextureLight four coordinates");
static_assert(offsetof(cProjectiveTextureLight, mHasRenderTarget) == 0xd1, "cProjectiveTextureLight has target");
static_assert(offsetof(cProjectiveTextureLight, mRenderTarget) == 0xd4, "cProjectiveTextureLight target keys");

namespace {

// 0xb38f60 (ours, GetCachedCommonSystem): the common system.
cITSCommonSystem *CommonSystem() { return GetCachedCommonSystem(); }

cITSRenderTargetTextureManager *RenderTargets()
{
    return static_cast<cITSRenderTargetTextureManager *>(CommonSystem()->GetRenderTargetTextureManager());
}

constexpr float kIdentity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

} // namespace

// ---- the remaps ----
// Each changes rows 0 (x) and 1 (y) only, from the w row (3): x' = sx * x + ox * w, y' = oy * w - sy * y.

void __cdecl ClipToTexture(float *m)
{
    for (int i = 0; i < 4; ++i) {
        m[i] = (m[12 + i] + m[i]) * 0.5f;
        m[4 + i] = (m[12 + i] - m[4 + i]) * 0.5f;
    }
}

void __cdecl ClipToTextureRect(float *m, float u0, float v0, float u1, float v1)
{
    const float halfWidth = (u1 - u0) * 0.5f;
    const float halfHeight = (v1 - v0) * 0.5f;
    const float centreU = u0 + halfWidth;
    const float centreV = v0 + halfHeight;
    for (int i = 0; i < 4; ++i) {
        m[i] = halfWidth * m[i] + m[12 + i] * centreU;
        m[4 + i] = m[12 + i] * centreV - halfHeight * m[4 + i];
    }
}

void __cdecl ClipToTextureMiddle(float *m)
{
    for (int i = 0; i < 4; ++i) {
        m[i] = m[i] * 0.25f + m[12 + i] * 0.5f;
        m[4 + i] = m[12 + i] * 0.5f - m[4 + i] * 0.25f;
    }
}

// ---- the light ----

cProjectiveTextureLight::cProjectiveTextureLight() : mFourCoordinates(false), mHasRenderTarget(false)
{
    std::memcpy(mStage0, kIdentity, sizeof(mStage0));
    std::memcpy(mStage1, kIdentity, sizeof(mStage1));
    mRenderTarget[0] = -1;
    mRenderTarget[1] = -1;
}

cProjectiveTextureLight::~cProjectiveTextureLight()
{
    if (mHasRenderTarget) RenderTargets()->Free(mRenderTarget[0], mRenderTarget[1]);
}

void cProjectiveTextureLight::SetTransform(const float *matrix, bool fourCoordinates)
{
    std::memcpy(mStage0, matrix, sizeof(mStage0));
    float min[2];
    float max[2];
    if (mHasRenderTarget && RenderTargets()->GetUvRect(mRenderTarget[0], mRenderTarget[1], min, max))
        ClipToTextureRect(mStage0, min[0], min[1], max[0], max[1]);
    else
        ClipToTexture(mStage0);
    std::memcpy(mStage1, matrix, sizeof(mStage1));
    ClipToTextureMiddle(mStage1);
    mFourCoordinates = fourCoordinates;
}

void cProjectiveTextureLight::SetTexture(uint32_t id)
{
    const nGZSceneGraph::cTextureHandle texture(id);
    mTexture.Assign(&texture);
}

void cProjectiveTextureLight::SetRenderTarget(const int32_t *key)
{
    mHasRenderTarget = true;
    mRenderTarget[0] = key[0];
    mRenderTarget[1] = key[1];
    const nGZSceneGraph::cTextureHandle texture(RenderTargets()->GetTextureId(key[0], key[1]));
    mTexture.Assign(&texture);
}

// ORIGINAL-BUG: as cShadeLight::Clone, iid and out are ignored: the clone is never viewed as `iid` or handed out, so it
// leaks at count 0 and *out keeps whatever it held. Its texture, stages and render target stay the new light's.
void cProjectiveTextureLight::Clone(uint32_t mode, uint32_t, void **, cINodeCloneContext *)
{
    cProjectiveTextureLight *const clone = new cProjectiveTextureLight();
    mImpl.CopyTo(this, clone, mode, nullptr);
}

} // namespace nTSSG
