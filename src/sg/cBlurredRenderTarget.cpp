// nTSSG::cBlurredRenderTarget (lane 261124l): see cBlurredRenderTarget.h.
#include "sg/cBlurredRenderTarget.h"

#include "gz/GraphicServices.h"
#include "gz/RenderStates.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceStateDX.h"
#include "gz/cDraw2D.h"
#include "gz/cIGZBuffer.h" // cGZRect
#include "gz/cIGZCOM.h"
#include "gz/cTextureDX.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZString.h"
#include "sg/cDisplayList.h"
#include "sg/cTSRenderTargetTextureManager.h" // cITSRenderTargetTextureManager
#include "sg/cRenderTargetTexture.h"
#include "sg/cShader.h"
#include "sg/cTextureImage.h"

#include <cstring>
#include <new>

namespace nTSSG {

namespace {

using nGZGraphic4::cIDraw2D;
using nGZSceneGraph::cIRenderTargetTexture;
using nGZSceneGraph::cTextureHandle;

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kRenderTargetClass = 0x2b96cc2b; // nGZSceneGraph::cRenderTargetTexture's COM class
constexpr uint32_t kTextureFlags = 5;               // the texture manager's Add flags for both targets
constexpr uint8_t kViewportId = 1, kDepthRangeId = 2;
constexpr uint32_t kClearAll = 0xffff;
// The colour both targets are made with and the pass is cleared to (the game's .data 0x100f304).
constexpr float kClearColour[4] = {0.0f, 1.0f, 1.0f, 1.0f};
// The targets' formats: no colour bits given, 8 alpha bits, no stencil, one colour target, no flags.
constexpr int32_t kFormatBits = 0, kAlphaBits = 8, kStencilBits = 0;
constexpr uint32_t kTargets = 1, kCreateFlags = 0;
constexpr float kClipDepth = 0.5f;

void Apply(nGZGraphic4::cIDeviceState *state, const void *command)
{
    state->ApplyStateCommand(command);
}

// A counted local (released at scope end).
template <class T> struct Held {
    T *p = nullptr;
    Held() = default;
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
    ~Held()
    {
        if (p) p->Release();
    }
    void **Out() { return reinterpret_cast<void **>(&p); }
};

cIRenderTargetTexture *NewRenderTarget(Held<cIRenderTargetTexture> &out)
{
    cIGZCOM *const director = GZCOM();
    director->GetClassObject(kRenderTargetClass, cIRenderTargetTexture::kIid, out.Out()); // receiver: the director
    return out.p;
}

// The brush drawn into the render target (already set as the device's targets) over (x, y) .. (x + w, y + h).
void FillWithBrush(cIDraw2D *draw2d, cBlurBrush *brush, int32_t x, int32_t y, int32_t width, int32_t height)
{
    const cGZRect clip{0, 0, width, height};
    draw2d->PushClip(x, y, &clip, false, kClipDepth);
    draw2d->SetMaterial(brush);
    draw2d->FillRect(0, 0, width, height);
    draw2d->SetMaterial(nullptr);
    draw2d->PopClip();
}

void SetAsDeviceTargets(cIRenderTargetTexture *target)
{
    target->SetAsTargets(nGZGraphic4::GetCurrentDeviceCached()->GetStateConst(), 0);
}

} // namespace

cBlurredRenderTarget::cBlurredRenderTarget() = default;

cBlurredRenderTarget::~cBlurredRenderTarget() = default;

bool cBlurredRenderTarget::QueryInterface(uint32_t riid, void **out)
{
    if (!out || (riid != kUnknownIid && riid != kIid)) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cBlurredRenderTarget::AddRef() { return ++mRefCount; }

uint32_t cBlurredRenderTarget::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

void cBlurredRenderTarget::BeginPass(nGZSceneGraph::Pass *) {}

void cBlurredRenderTarget::Render(nGZSceneGraph::Pass *pass, nGZSceneGraph::DrawItem *items, uint32_t count)
{
    if (mInternal.mId == cTextureHandle::kNone || mFinal.mId == cTextureHandle::kNone || !pass->mHandleTexture) return;
    nGZGraphic4::cIDeviceState *const state = pass->mDeviceState;
    static_cast<cIRenderTargetTexture *>(pass->mHandleTexture)->SetAsTargets(state, 0);
    state->SetProjection(reinterpret_cast<const D3DMATRIX *>(pass->mMatrices[0]));

    // The pass's viewport fractions; the original leaves the state's depth words as its stack had them (ours 0).
    auto viewport = nGZGraphic4::cStateHeader::Make<nGZGraphic4::cViewportState>(kViewportId);
    std::memcpy(&viewport.mX, pass->mViewportMin, sizeof(pass->mViewportMin));
    std::memcpy(&viewport.mWidth, pass->mViewportMax, sizeof(pass->mViewportMax));
    Apply(state, &viewport);
    auto depth = nGZGraphic4::cStateHeader::Make<nGZGraphic4::cDepthRangeState>(kDepthRangeId);
    depth.mMin = 0.0f;
    depth.mMax = 1.0f;
    Apply(state, &depth);

    pass->mDevice->Clear(kClearAll, kClearColour, 1.0f, 0);
    pass->mDrawStats[0] += count;
    for (nGZSceneGraph::DrawItem *item = items, *const end = items + count; item != end; ++item)
        // The pass and the item are what a shader sees as its render context and frame (sg/cDisplayList.h).
        static_cast<nGZSceneGraph::cIShader *>(item->mMaterial)
            ->Apply(reinterpret_cast<nGZSceneGraph::cGeometryRenderContext *>(pass),
                    reinterpret_cast<nGZSceneGraph::ShaderFrame *>(item));

    if (mBrush.p) DrawBlurToTexture(mBrush.p, mFinal.Get());
}

void cBlurredRenderTarget::Create(const char *name, int32_t internalSize, int32_t finalSize)
{
    if (mCreated) return;
    mCreated = true;

    cRZString internalName;
    internalName.Sprintf("%s__internal__", name);
    Held<cIRenderTargetTexture> internal, final;
    NewRenderTarget(internal);
    NewRenderTarget(final);
    internal.p->Create(internalSize, internalSize, kFormatBits, kAlphaBits, kStencilBits, kTargets, kClearColour,
                       kCreateFlags);
    final.p->Create(finalSize, finalSize, kFormatBits, kAlphaBits, kStencilBits, kTargets, kClearColour, kCreateFlags);
    if (!internal.p->IsCreated() || !final.p->IsCreated()) return;

    mInternal = cTextureHandle(nGZSceneGraph::TextureManager()->Add(internal.p, internalName.ToChar(), kTextureFlags));
    mFinal = cTextureHandle(nGZSceneGraph::TextureManager()->Add(final.p, name, kTextureFlags));
    nGZGraphic4::cITextureBase *const internalTexture = internal.p->GetDeviceTexture(0);
    nGZGraphic4::cITextureBase *const finalTexture = final.p->GetDeviceTexture(0);

    cBlurBrush *const brush = cBlurBrushAdapters::Construct(static_cast<cBlurBrush *>(::operator new(cBlurBrush::kSize)), nullptr);
    if (brush != mBrush.p) {
        brush->AddRef();
        cBlurBrush *const old = mBrush.p;
        mBrush.p = brush;
        if (old) old->Release();
    }
    mBrush.p->SetOrigin(0.0f, 0.0f);
    // The sizes as signed words (the original converts them so), the internal target's height first.
    const auto internalHeight = static_cast<int32_t>(internalTexture->GetHeight(0));
    const auto internalWidth = static_cast<int32_t>(internalTexture->GetWidth(0));
    const auto finalHeight = static_cast<int32_t>(finalTexture->GetHeight(0));
    const auto finalWidth = static_cast<int32_t>(finalTexture->GetWidth(0));
    mBrush.p->SetScale(float(internalWidth) / float(finalWidth), float(internalHeight) / float(finalHeight));
    mBrush.p->SetOffset(0.0f, 0.0f);
    mBrush.p->SetTexture(mInternal.mId);
}

void cBlurredRenderTarget::Reset()
{
    if (!mCreated) return;
    mCreated = false;
    mInternal.Reset();
    mFinal.Reset();
    if (cBlurBrush *const brush = mBrush.p) {
        mBrush.p = nullptr;
        brush->Release();
    }
}

void cBlurredRenderTarget::SetRadius(int32_t radius) { mBrush.p->SetRadius(radius); }

void __cdecl DrawBlurToTexture(cBlurBrush *brush, cIGZUnknown *texture)
{
    Held<cIRenderTargetTexture> target;
    texture->QueryInterface(cIRenderTargetTexture::kIid, target.Out());
    if (!target.p->IsCreated()) return;
    SetAsDeviceTargets(target.p);
    auto *const draw2d = static_cast<cIDraw2D *>(nGZGraphic4::GetDraw2DCached());
    nGZGraphic4::cITextureBase *const device = target.p->GetDeviceTexture(0);
    const auto width = static_cast<int32_t>(device->GetWidth(0));
    const auto height = static_cast<int32_t>(device->GetHeight(0));
    FillWithBrush(draw2d, brush, 0, 0, width, height);
}

void __cdecl DrawBlurToTarget(cBlurBrush *brush, cIGZUnknown *rendererArg, int32_t key0, int32_t key1)
{
    // The shadow renderer the shadow manager hands in (the common system's render-target texture manager).
    auto *const renderer = static_cast<cITSRenderTargetTextureManager *>(rendererArg);
    const cTextureHandle handle(renderer->GetTextureId(key0, key1));
    if (handle.mId == cTextureHandle::kNone) return;
    Held<cIRenderTargetTexture> target;
    handle.Get()->QueryInterface(cIRenderTargetTexture::kIid, target.Out());
    if (!target.p->IsCreated()) return;
    SetAsDeviceTargets(target.p);
    auto *const draw2d = static_cast<cIDraw2D *>(nGZGraphic4::GetDraw2DCached());
    cGZRect rect = {};
    renderer->GetRegionRect(key0, key1, &rect);
    FillWithBrush(draw2d, brush, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top);
}

cBlurredRenderTarget *__fastcall cBlurredRenderTargetAdapters::Construct(cBlurredRenderTarget *memory, void *)
{
    return new (memory) cBlurredRenderTarget;
}

} // namespace nTSSG
