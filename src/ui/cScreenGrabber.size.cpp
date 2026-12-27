// nTSUI::cScreenGrabber (src/ui/cScreenGrabber.h). The game built this code with /O1; so does ours.
#include "ui/cScreenGrabber.h"

#include "gz/GraphicServices.h"
#include "gz/PadSlots.h"
#include "gz/cDeviceDX.h"
#include "gz/cGZAny.h"
#include "gz/cGZEventReflector.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIPixelFormatsManager.h"
#include "gz/cRZAutoRefCount.h"
#include "gz/cSurfaceDX.h"
#include "gz/cTextureDX.h"
#include "rz/PathFileOps.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cTextureManager.h"
#include "ui/cTSUIServiceManager.h"

#include <cstring>
#include <new>
#include <string>

namespace {

constexpr uint32_t kImageSurfaceClassId = 0x3b75b71b;
constexpr uint32_t kMessage2StandardClassId = 0x46df45e7;
constexpr const char *kPostEffectsTextureName = "@@PostEffectsTexture@@";
constexpr const char *kEnablePostProcessingKey = "enablePostProcessing";
constexpr const char *kScreenshotFileName = "Screenshot.bmp";
constexpr const char *kSnapshotFileName = "Snapshot.bmp";

// Local RAII wrapper for ViewerTextureState matching 0x60dabb / 0x363080.
struct ScopedViewerTextureState : nGZSceneGraph::ViewerTextureState {
    ScopedViewerTextureState() : nGZSceneGraph::ViewerTextureState{} { mHandle = nGZSceneGraph::cTextureHandle::kNone; }
    ~ScopedViewerTextureState() { nTSUI::cScreenGrabberAdapters::DestroyViewerTextureState(this, nullptr); }
    ScopedViewerTextureState(const ScopedViewerTextureState &) = delete;
    ScopedViewerTextureState &operator=(const ScopedViewerTextureState &) = delete;
};

struct LayerRect {
    float x, y, w, h;
};

struct LayerState {
    // Unused here: 0x60de2d reads the state from +0x04 on.
    uint32_t mUnidentified0;
    uint8_t mUseAlpha;
    uint8_t mPad[3];
    float mX;
    float mY;
    float mW;
    float mH;
    uint32_t mUnused[6];
    float mAlpha;
};
static_assert(offsetof(LayerState, mUseAlpha) == 4);
static_assert(offsetof(LayerState, mX) == 8);
static_assert(offsetof(LayerState, mAlpha) == 0x30);

struct NoSlots {};

struct UIServiceSub2View : padslots::PadAfter<NoSlots, 5> {
    virtual void *GetChild() = 0; // slot 5 (+0x14)
};

struct UIServiceSub2HolderView : padslots::PadAfter<NoSlots, 13> {
    virtual UIServiceSub2View *GetSub() = 0; // slot 13 (+0x34)
};

struct UIServicePathProviderView : padslots::PadAfter<NoSlots, 3> {
    virtual const cIGZString &GetScreenshotDir() = 0; // slot 3 (+0x0c)
};

struct SettingsServiceView : padslots::PadAfter<NoSlots, 9> {
    virtual bool GetProperty(const GZString &key, cIGZAny *out) = 0; // slot 9 (+0x24)
};

struct PostEffectsTexturePrepareView : padslots::PadAfter<cIGZUnknown, 3> {
    virtual bool Prepare() = 0; // slot 6 (+0x18)
};

struct PostEffectsTextureView : padslots::PadAfter<PostEffectsTexturePrepareView, 1> {
    virtual cIGZUnknown *GetTarget(int i) = 0; // slot 8 (+0x20)
};

struct RenderTargetProviderView : padslots::PadAfter<cIGZUnknown, 16> {
    virtual void Apply() = 0; // slot 19 (+0x4c)
};

struct CaptureSurfaceDescView : padslots::PadAfter<cIGZUnknown, 2> {
    virtual uint32_t CreateDescriptor(uint32_t w, uint32_t h, nGZGraphic4::cIPixelFormat *fmt,
                                      uint32_t levels) = 0; // slot 5 (+0x14)
};

struct CaptureSurfaceBackBufferView : padslots::PadAfter<CaptureSurfaceDescView, 12> {
    virtual void SetBackBuffer(cIGZUnknown *surface) = 0; // slot 18 (+0x48)
};

struct CaptureSurfaceView : padslots::PadAfter<CaptureSurfaceBackBufferView, 1> {
    virtual uint32_t GetWidth() = 0;  // slot 20 (+0x50)
    virtual uint32_t GetHeight() = 0; // slot 21 (+0x54)
};

struct ImageSurfaceView : padslots::PadAfter<cIGZUnknown, 26> {
    virtual bool InitFromDesc(uint32_t desc) = 0; // slot 29 (+0x74)
};

struct ImageManipView : padslots::PadAfter<NoSlots, 11> {
    virtual bool SaveBitmap(const char *path, cIGZUnknown *surface, uint32_t flags) = 0; // slot 11 (+0x2c)
};

struct SceneSub23View : padslots::PadAfter<NoSlots, 23> {
    virtual void PrepareCapture() = 0; // slot 23 (+0x5c)
};

struct SceneViewerHolderView : padslots::PadAfter<NoSlots, 18> {
    virtual nGZSceneGraph::cIViewerRefNodeBase *GetViewer() = 0; // slot 18 (+0x48)
};

struct StateServiceViewersView : padslots::PadAfter<cIGZUnknown, 30> {
    virtual SceneViewerHolderView *GetViewerHolder() = 0; // slot 33 (+0x84)
    virtual SceneSub23View *GetSub23() = 0;               // slot 34 (+0x88)
};

struct StateServiceView : padslots::PadAfter<StateServiceViewersView, 40> {
    virtual void BlitSurface(const cGZRect *src, cIGZUnknown *surface, const cGZRect *dst) = 0; // slot 75 (+0x12c)
};

// Typed view of the viewer slots used by CaptureScreen (0x178, 0x1ec, 0x200..0x20c, 0x22c).
struct ViewerRenderBase : padslots::PadAfter<cIGZUnknown, 91> {
    virtual void SetTextureHandle(uint32_t handle) = 0;                                        // slot 94 (+0x178)
};

struct ViewerRenderMid : padslots::PadAfter<ViewerRenderBase, 28> {
    virtual void Render() = 0;                                                                 // slot 123 (+0x1ec)
};

struct ViewerRenderLayers : padslots::PadAfter<ViewerRenderMid, 4> {
    virtual void SetLayerRect(uint32_t layer, float x, float y, float w, float h) = 0;         // slot 128 (+0x200)
    virtual void SetLayerUvRect(uint32_t layer, float u, float v, float w, float h) = 0;       // slot 129 (+0x204)
    virtual void SetLayerUseAlpha(uint32_t layer, uint32_t useAlpha) = 0;                      // slot 130 (+0x208)
    virtual void SetLayerAlpha(uint32_t layer, float alpha) = 0;                               // slot 131 (+0x20c)
};

struct ViewerRenderView : padslots::PadAfter<ViewerRenderLayers, 7> {
    virtual const LayerState *GetLayerState(uint32_t layer) = 0;                               // slot 139 (+0x22c)
};

} // namespace

namespace nTSUI {

bool cScreenGrabber::QueryInterface(uint32_t riid, void **out)
{
    if (riid == 1 || riid == cITSScreenGrabber::kIid) {
        if (!out) return false;
        *out = this;
        AddRef();
        return true;
    }
    return Behavior::QueryInterface(riid, out);
}

uint32_t cScreenGrabber::AddRef()
{
    return ++mScreenGrabberRefCount;
}

uint32_t cScreenGrabber::Release()
{
    if (mScreenGrabberRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mScreenGrabberRefCount;
}

void cScreenGrabber::OnEvent(uint32_t, uint32_t, void *, cIGZUnknown *) {}

bool cScreenGrabber::CaptureScreen(uint32_t width, uint32_t height, uint32_t messageData, uint8_t useCustomAlpha,
                                   float customAlpha, const cGZRect *cropRect)
{
    ScopedRef uiMgrRef;
    uiMgrRef.AcquireUIServiceManagerRef();
    bool ok = false;

    if (auto *const uiMgr = static_cast<cITSUIServiceManager *>(uiMgrRef.mObject)) {
        if (auto *const holder = reinterpret_cast<UIServiceSub2HolderView *>(uiMgr->GetService2())) {
            if (auto *const sub = holder->GetSub()) sub->GetChild();
        }
    }

    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    gz::AnyBoolean enablePostProcessing(0);
    {
        const GZString key(kEnablePostProcessingKey);
        reinterpret_cast<SettingsServiceView *>(settingsRef.mObject)->GetProperty(key, &enablePostProcessing);
    }

    nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
    if (device && device->IsDeviceReady()) {
        nGZSceneGraph::cITextureManager *const texMgr = nGZSceneGraph::TextureManager();
        if (texMgr->Has(kPostEffectsTextureName)) {
            nGZSceneGraph::cTextureHandle texHandle(kPostEffectsTextureName);
            auto *const tex = static_cast<PostEffectsTextureView *>(texHandle.Get());
            if (tex && static_cast<PostEffectsTextureView *>(texHandle.Get())->Prepare()) {
                cRZAutoRefCount<StateServiceView> stateService;
                if (auto *const rawState = static_cast<StateServiceView *>(nTSSG::GetCachedStateService())) {
                    stateService = rawState;
                }
                nGZSceneGraph::cIViewerRefNodeBase *const viewer = stateService->GetViewerHolder()->GetViewer();
                if (stateService->GetSub23()) stateService->GetSub23()->PrepareCapture();

                ScopedViewerTextureState savedTextures;
                nGZSceneGraph::CaptureViewerTextures(&savedTextures, viewer);

                auto *const viewerView = reinterpret_cast<ViewerRenderView *>(viewer);
                const float savedX = viewerView->GetLayerState(0)->mX;
                const float savedY = viewerView->GetLayerState(0)->mY;
                const float savedW = viewerView->GetLayerState(0)->mW;
                const float savedH = viewerView->GetLayerState(0)->mH;
                const uint8_t savedUseAlpha = viewerView->GetLayerState(0)->mUseAlpha;
                const float savedAlpha = viewerView->GetLayerState(0)->mAlpha;

                auto *const curTex = static_cast<PostEffectsTextureView *>(texHandle.Get());
                auto *const rtProvider = static_cast<RenderTargetProviderView *>(curTex->GetTarget(0));
                rtProvider->Apply();

                cRZAutoRefCount<nGZGraphic4::cITexture> renderTex;
                const bool isTex = rtProvider->QueryInterface(nGZGraphic4::kIidTexture, renderTex.AsPPVoid());
                if (!isTex || curTex->Prepare()) {
                    // ORIGINAL-BUG: 0x60de2d LAB_a060e04c dereferences renderTex unconditionally when isTex is false.
                    auto *const captureSurf = reinterpret_cast<CaptureSurfaceView *>(renderTex->GetTargetSurface(0));

                    viewerView->SetLayerRect(0, 0.0f, 0.0f, 1.0f, 1.0f);
                    viewerView->SetTextureHandle(texHandle.mId);
                    viewerView->SetLayerUseAlpha(0, useCustomAlpha);
                    viewerView->SetLayerAlpha(0, useCustomAlpha != 0 ? customAlpha : 1.0f);

                    const uint32_t srcWidth = captureSurf->GetWidth();
                    const uint32_t srcHeight = captureSurf->GetHeight();
                    if (cropRect) {
                        const float texW = static_cast<float>(srcWidth);
                        const float texH = static_cast<float>(srcHeight);
                        const float u = static_cast<float>(cropRect->left) / texW;
                        const float v = static_cast<float>(cropRect->top) / texH;
                        const float w = static_cast<float>(cropRect->right - cropRect->left) / texW;
                        const float h = static_cast<float>(cropRect->bottom - cropRect->top) / texH;
                        viewerView->SetLayerUvRect(0, u, 1.0f - (h + v), w, h);
                    }

                    viewerView->Render();
                    nGZSceneGraph::ApplyViewerTextures(viewer, &savedTextures);

                    if (enablePostProcessing.mValue != 0) {
                        if (cIGZUnknown *const backBuf = device->GetBackBuffer(0)) captureSurf->SetBackBuffer(backBuf);
                    }

                    viewerView->SetLayerRect(0, savedX, savedY, savedW, savedH);
                    viewerView->SetLayerUvRect(0, 0.0f, 0.0f, 1.0f, 1.0f);
                    viewerView->SetLayerUseAlpha(0, savedUseAlpha);
                    viewerView->SetLayerAlpha(0, savedAlpha);

                    auto *const imageManip = static_cast<ImageManipView *>(nGZGraphic4::GetImageManipCached());
                    auto *const pixelFormats =
                        static_cast<nGZGraphic4::cIPixelFormatsManager *>(nGZGraphic4::GetPixelFormatsManagerCached());
                    nGZGraphic4::cIPixelFormat *const fmt = pixelFormats->GetARGB(32, 0, 8, 8, 8);

                    cRZAutoRefCount<ImageSurfaceView> imageSurface;
                    GZCOM()->GetClassObject(kImageSurfaceClassId, nGZGraphic4::kIidImageSurface,
                                            imageSurface.AsPPVoid());
                    const uint32_t desc = captureSurf->CreateDescriptor(width, height, fmt, 1);
                    if (imageSurface->InitFromDesc(desc)) {
                        const cGZRect sourceRect = {0, 0, static_cast<int32_t>(srcWidth),
                                                    static_cast<int32_t>(srcHeight)};
                        const cGZRect targetRect = {0, 0, static_cast<int32_t>(width), static_cast<int32_t>(height)};
                        static_cast<StateServiceView *>(nTSSG::GetCachedStateService())
                            ->BlitSurface(&sourceRect, imageSurface.Get(), &targetRect);

                        ScopedRef uiMgr2;
                        uiMgr2.AcquireUIServiceManagerRef();
                        auto *const pathProv = reinterpret_cast<UIServicePathProviderView *>(
                            static_cast<cITSUIServiceManager *>(uiMgr2.mObject)->GetService5());
                        cRZString path(pathProv->GetScreenshotDir());
                        path.mString.assign(path.mString + kScreenshotFileName);
                        if (cRZFile::PathExists(path)) {
                            PathSetAttributes(&path, 2, true);
                            PathDelete(&path);
                        }
                        ok = imageManip->SaveBitmap(path.ToChar(), imageSurface.Get(), 0);
                        SendSnapshotMessage(messageData);
                        uiMgr2.ReleaseObject();
                    }
                }
            }
        }
    }

    settingsRef.ReleaseObject();
    uiMgrRef.ReleaseObject();
    return ok;
}

void cScreenGrabber::SendSnapshotMessage(uint32_t messageData)
{
    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    if (!server) return;

    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (!GZCOM()->GetClassObject(kMessage2StandardClassId, cIGZMessage2Standard::kIid, msg.AsPPVoid())) return;

    ScopedRef uiMgrRef;
    uiMgrRef.AcquireUIServiceManagerRef();
    auto *const pathProv = reinterpret_cast<UIServicePathProviderView *>(
        static_cast<cITSUIServiceManager *>(uiMgrRef.mObject)->GetService5());
    cRZAutoRefCount<cRZString> path(new (std::nothrow) cRZString(pathProv->GetScreenshotDir()));
    if (path) {
        const cRZString fileName(kSnapshotFileName);
        path->Append(fileName);
    }
    msg->SetString(path.Get());
    msg->SetType(kMsgSnapshotTaken);
    msg->SetData1(messageData);
    server->MessagePost(msg.Get(), false);
    uiMgrRef.ReleaseObject();
}

// 0x60de08
cIGZUnknown *__cdecl cScreenGrabber::Create() { return new cScreenGrabber; }

cScreenGrabber *cScreenGrabberAdapters::Construct(void *memory, void *)
{
    return new (memory) cScreenGrabber();
}

void __fastcall cScreenGrabberAdapters::DestroyViewerTextureState(nGZSceneGraph::ViewerTextureState *state, void *)
{
    nGZSceneGraph::cTextureHandle::At(&state->mHandle)->Destroy();
    if (state->mTextureDepthSurface) state->mTextureDepthSurface->Release();
    for (int i = 3; i >= 0; --i) {
        if (state->mTextures[i]) state->mTextures[i]->Release();
    }
}

} // namespace nTSUI
