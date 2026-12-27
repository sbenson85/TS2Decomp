// nGZSceneGraph::cApplyRenderTarget (lane TM, scenegraph M3a): see cApplyRenderTarget.h.
#include "sg/cApplyRenderTarget.h"

#include "game/game.h"
#include "gz/RenderStates.h"
#include "gz/cDeviceEnum.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceStateDX.h"
#include "rz/cRZStd.h"
#include "sg/SGResourceBlockers.h" // cInvalidDwordTag::IsInvalid
#include "sg/cStringPool.h"        // JenkinsHash
#include "sg/cRenderTargetTexture.h" // cIRenderTargetTexture
#include "sg/cTextureImage.h"      // cITexture

#include <cstring>

namespace nGZSceneGraph {

namespace {
using nGZGraphic4::cRenderTargetsState;
using nGZGraphic4::cViewportState;

constexpr uint8_t kRenderTargetsId = 0;
constexpr uint8_t kViewportId = 1;
// cIDeviceEnum::GetLimit's question for the device's render target count.
constexpr uint32_t kRenderTargetLimit = 1;

constexpr const char kControllersFile[] =
    "C:\\dev\\sims2remaster\\DL\\GZFrame\\SceneDB\\GZSceneGraph\\source\\GZSceneGraphShaderControllers.cpp";

// A report line in the "Shader validation" group at level 4: a cRZStd for (mode 8, kControllersFile, line), then its Report
// through the table (as the original calls it).
template <class... A> void Say(uint32_t line, const char *format, A... args)
{
    cRZStd log(8, kControllersFile, line);
    cRZStd *const report = &log;
    report->Report("Shader validation", 4, format, args...);
}

cRenderTargetsState TargetsCommand()
{
    return nGZGraphic4::cStateHeader::Make<cRenderTargetsState>(kRenderTargetsId);
}

cViewportState ViewportCommand(const uint32_t *viewport)
{
    auto command = nGZGraphic4::cStateHeader::Make<cViewportState>(kViewportId);
    std::memcpy(&command.mX, viewport, 16);
    return command;
}

void Send(nGZGraphic4::cIDeviceState *state, const void *command)
{
    state->ApplyStateCommand(command);
}

bool IsInvalid(const cTextureHandle &handle)
{
    return reinterpret_cast<const SGResourceBlockers::cInvalidDwordTag *>(&handle)->IsInvalid() != 0;
}

// The first `count` of the context's surfaces (at most the command's four: the original copies `count` words into its
// stack command, but count is the smaller of the device's render target count and the context's, both at most 4 under
// Direct3D 9), with the context's depth.
void FillContextTargets(cRenderTargetsState &command, const cGeometryRenderContext *ctx, uint32_t count)
{
    command.mDepthTarget = ctx->mDepth;
    if (count > 4) count = 4;
    for (uint32_t i = 0; i < count; ++i) command.mTargets.surface[i] = ctx->mSurfaces[i];
}
} // namespace

cIGZUnknown *__cdecl cApplyRenderTarget::Create() { return new cApplyRenderTarget; }

cApplyRenderTarget::~cApplyRenderTarget() = default;

void cApplyRenderTarget::SendTargets(const cGeometryRenderContext *ctx) const
{
    if (mKind == kTargetPrimary) {
        auto command = TargetsCommand();
        command.mDepthTarget = ctx->mPrimaryDepth;
        command.mTargets.surface[0] = ctx->mPrimarySurface;
        Send(ctx->mState, &command);
        return;
    }
    if (mKind == kTargetContext) {
        const uint32_t count = ctx->mSurfaceCount;
        auto command = TargetsCommand();
        if (mIndex == kAllSurfaces) {
            FillContextTargets(command, ctx, mMaxTargets < count ? mMaxTargets : count);
        } else {
            if (count <= mIndex) return;
            command.mTargets.surface[0] = ctx->mSurfaces[mIndex];
            command.mDepthTarget = ctx->mDepth;
        }
        Send(ctx->mState, &command);
        return;
    }
    cIGZUnknown *const texture = mTexture.Get();
    cIRenderTargetTexture *target = nullptr;
    if (texture) texture->QueryInterface(cIRenderTargetTexture::kIid, reinterpret_cast<void **>(&target));
    target->SetAsTargets(ctx->mState, static_cast<int32_t>(mIndex)); // no null check in the original
    if (target) target->Release();
}

void cApplyRenderTarget::SendViewport(const cGeometryRenderContext *ctx) const
{
    const uint32_t *viewport;
    if (mViewportMode == kViewportContext) {
        viewport = ctx->mViewport;
    } else if (mViewportMode == kViewportOuter) {
        viewport = ctx->mOuter ? ctx->mOuter->mViewport : ctx->mViewport;
    } else if (mViewportMode == kViewportUnit) {
        static constexpr uint32_t kUnit[4] = {0, 0, 0x3f800000u, 0x3f800000u};
        viewport = kUnit;
    } else {
        return;
    }
    // MinZ and MaxZ (+0x18, +0x1c) are left as the stack had them in the original; ours zero.
    auto command = ViewportCommand(viewport);
    Send(ctx->mState, &command);
}

void cApplyRenderTarget::Reset()
{
    if (!IsInvalid(mTexture)) static_cast<cITexture *>(mTexture.Get())->ReleaseResource();
}

bool cApplyRenderTarget::Init(nGZGraphic4::cIDeviceEnum *caps, const nGZSceneGraph::ShaderKey *key, bool hardware, bool report)
{
    mMaxTargets = caps->GetLimit(kRenderTargetLimit);
    const auto base = [&] { return cShaderControllerT<cIApplyRenderTarget>::Init(caps, key, hardware, report); };
    if (mKind == kTargetPrimary) {
        if (mIndex == 0) return base();
        if (report) Say(1867, "...failed -- compositing target only has one render target surface\n");
        return false;
    }
    if (mKind == kTargetContext) {
        if (mIndex <= mMaxTargets) return base();
        if (report) Say(1855, "...failed -- out of range surface index\n");
        return false;
    }
    if (IsInvalid(mTexture)) {
        if (report) Say(1879, "...failed -- render target texture handle is invalid\n");
        return false;
    }
    auto *const texture = static_cast<cITexture *>(mTexture.Get()); // no null check in the original
    cIRenderTargetTexture *target = nullptr;
    if (!texture->QueryInterface(cIRenderTargetTexture::kIid, reinterpret_cast<void **>(&target))) {
        if (report) Say(1891, "...failed -- texture handle does not identify a render target texture\n");
    } else {
        texture->Restore();
        if (!target->IsCreated()) {
            if (report) Say(1900, "...failed -- render target texture not initialized\n");
        } else {
            const uint32_t surfaces = target->GetDeviceTextureCount();
            if (mIndex == kAllSurfaces && surfaces > mMaxTargets) {
                if (report) {
                    Say(1908,
                        "...failed -- render target texture has more RT surfaces (%d) than the device supports (%d)\n",
                        surfaces, mMaxTargets);
                }
            } else if (mIndex <= surfaces) {
                // ORIGINAL-BUG: the unsigned test fails every index of -1 (all surfaces) that fits the device.
                if (target) target->Release();
                return base();
            } else if (report) {
                Say(1915, "...failed -- out of range surface index\n");
            }
        }
    }
    if (target) target->Release();
    return false;
}

uint32_t cApplyRenderTarget::GetDynamicStateFlags() { return (mRestore ? 2u : 0u) + 1u; }

void cApplyRenderTarget::Apply(cGeometryRenderContext *ctx, ShaderFrame *)
{
    SendTargets(ctx);
    SendViewport(ctx);
    if (mClearColor || mClearDepth) {
        const uint32_t flags = (mClearColor ? 1u : 0u) | (mClearDepth ? 6u : 0u);
        ctx->mDevice->Clear(flags, mColor, mZ, mStencil);
    }
}

void cApplyRenderTarget::EndState(cGeometryRenderContext *ctx)
{
    auto targets = TargetsCommand();
    const uint32_t count = ctx->mSurfaceCount;
    FillContextTargets(targets, ctx, mMaxTargets < count ? mMaxTargets : count);
    Send(ctx->mState, &targets);
    auto viewport = ViewportCommand(ctx->mViewport);
    Send(ctx->mState, &viewport);
}

void cApplyRenderTarget::SetTexture(const char *name, uint32_t index)
{
    cTextureHandle texture(name);
    mTexture.Assign(&texture);
    mIndex = index;
}

void cApplyRenderTarget::SetTarget(uint32_t kind, uint32_t index)
{
    mKind = kind;
    mIndex = index;
}

void cApplyRenderTarget::SetClearColor(bool on, const float *color)
{
    mClearColor = on;
    std::memcpy(mColor, color, sizeof mColor);
}

void cApplyRenderTarget::SetClearDepth(bool on, float z, uint32_t stencil)
{
    mClearDepth = on;
    mZ = z;
    mStencil = stencil;
}

// The parameters hashed and compared: the members from mTexture to the end of mColor.
size_t cApplyRenderTarget::ParamBytes()
{
    return offsetof(cApplyRenderTarget, mColor) + sizeof(mColor) - offsetof(cApplyRenderTarget, mTexture);
}

uint32_t cApplyRenderTarget::HashParams()
{
    return JenkinsHash(&mTexture, static_cast<uint32_t>(ParamBytes()), 0);
}

bool cApplyRenderTarget::EqualParams(cIApplyRenderTarget *other)
{
    return std::memcmp(&mTexture, &static_cast<cApplyRenderTarget *>(other)->mTexture, ParamBytes()) == 0;
}

} // namespace nGZSceneGraph
