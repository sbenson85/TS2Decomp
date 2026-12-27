#pragma once
#include "compgeom/CompGeom.h" // cIBound
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h" // cGZRect
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"

#include <cstddef>
#include <cstdint>
#include <set>

class cIGZString;

namespace nGZSceneDBAnim {
class cIAnimManager;
class cIAnimTimer;
class cIChoreoQueue;
} // namespace nGZSceneDBAnim

namespace nGZSceneGraph {
class cICompositionTreeNode;
class cISceneNode;
class cITransformNode;
class cIViewerRefNode;
} // namespace nGZSceneGraph

// cITSWinSceneDBShape (IID 0xfc4f8bf7, vtable 0xdda748, 33 slots): primary interface of cTSWinSceneDBShape.
class cITSWinSceneDBShape : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xfc4f8bf7;

    virtual cGZWin *AsWin() = 0; // slot 3 (folded 0x1c04e0)
    virtual bool SetShapeNodeSimple(nGZSceneGraph::cICompositionTreeNode *node,
                                    uint32_t unused) = 0; // slot 4 (0x5cd383, ret 8)
    virtual bool SetShapeNode(nGZSceneGraph::cICompositionTreeNode *node,
                              nGZCompGeom::cIBound *bounds) = 0; // slot 5 (0x5cd042)
    virtual bool QueryShapeInterface(uint32_t riid, void **ppv) = 0; // slot 6 (0x5ccade)
    virtual bool SetViewerTranslation(const float *pos) = 0; // slot 7 (0x5cd391)
    virtual bool SetViewerRotation(const float *quat) = 0; // slot 8 (0x5cd2a6)
    virtual void FrameShape() = 0; // slot 9 (0x5cbec9)
    virtual void FrameShapeZoom(float zoom, float tilt) = 0; // slot 10 (0x5cc14e)
    // Compatibility name for existing cTSWinPersonHead::SetArea caller (converted separately).
    void UnidentifiedSlot10(float value, uint32_t zero) { FrameShapeZoom(value, static_cast<float>(zero)); }
    virtual bool AddDirectionalLight(float intensity, const float *color, const float *direction, uint32_t outIid,
                                     void **outPtr) = 0; // slot 11 (0x5cba57)
    virtual bool AddDirectionalLightAngles(float intensity, const float *color, float azimuth, float elevation,
                                           uint32_t outIid, void **outPtr) = 0; // slot 12 (0x5cbd79)
    virtual bool AddAmbientLight(float intensity, const float *color, uint32_t outIid,
                                 void **outPtr) = 0; // slot 13 (0x5cb33f)
    virtual bool LoadLighting(const char *name) = 0; // slot 14 (0x5cbbf7)
    virtual bool InitAnimation(nGZSceneDBAnim::cIAnimTimer *timer) = 0; // slot 15 (0x5cb47f)
    virtual nGZSceneDBAnim::cIChoreoQueue *GetChoreoQueue() = 0; // slot 16 (folded 0x5ccb00)
    virtual bool PlayAnimation(const cIGZString *name, uint32_t loops, uint32_t a3, float speed) = 0; // slot 17 (0x5cb663)
    virtual void StopAnimations() = 0; // slot 18 (0x5cce10)
    virtual void SetAnimate(bool animate) = 0; // slot 19 (0x5cceb5)
    virtual void UpdateAnimation() = 0; // slot 20 (0x5cbe90)
    virtual void ScaleLightIntensities(float scale) = 0; // slot 21 (0x5ccd27)
    virtual bool RemoveNode(nGZSceneGraph::cICompositionTreeNode *node) = 0; // slot 22 (0x5cce20)
    virtual nGZSceneGraph::cIViewerRefNode *GetViewer() = 0; // slot 23 (folded 0x1cc660)
    virtual void SetMargins(int32_t left, int32_t right, int32_t top, int32_t bottom) = 0; // slot 24 (0x5cd27b)
    virtual void SetRotationControl(bool allowX, bool allowY, float speedX, float speedY) = 0; // slot 25 (0x5cc55e)
    virtual void RotateYaw(float delta) = 0; // slot 26 (0x5ccb71)
    virtual void RotatePitch(float delta) = 0; // slot 27 (0x5ccb0e)
    virtual void ResetRotation() = 0; // slot 28 (0x5cce79)
    virtual void UpdateScaledViewport() = 0; // slot 29 (0x5cc5b5)
    virtual int32_t PlayAnimationBlend(const cIGZString *name, int32_t startOffset, uint32_t a3, int32_t loops,
                                       float blendParam) = 0; // slot 30 (0x5cb801)
    virtual void SetScene(nGZSceneGraph::cISceneNode *scene) = 0; // slot 31 (0x5cd30b)
    virtual nGZSceneGraph::cISceneNode *GetScene() = 0; // slot 32 (folded 0x2309ea)
};

// cTSWinSceneDBShape (0x16c bytes): a window displaying a scene-graph shape node through a viewer node inset by four
// margins. cTSWinPersonHead and cTSWinSimView derive from it.
//
// Faces: +0x000 cITSWinSceneDBShape (vtable 0xdda748, 33 slots), +0x004 cGZWin (vtable 0xdda7d0, 173 slots).
class cTSWinSceneDBShape : public cITSWinSceneDBShape, public cGZWin {
public:
    static constexpr uint32_t kVTable = 0xdda748;
    static constexpr uint32_t kWinVTable = 0xdda7d0;
    static constexpr uint32_t kSize = 0x16c;
    static const void *OwnVTable();
    static const void *OwnWinVTable();

    static cTSWinSceneDBShape *__cdecl Create(); // 0x5cc6f5 (factory)

    cTSWinSceneDBShape();                    // 0x5cb195
    ~cTSWinSceneDBShape() noexcept override; // 0x5cb25d (deleting via +4 slot 170: 0x5cb315 -> 0x5cb31d)

    cTSWinSceneDBShape(const cTSWinSceneDBShape &) = delete;
    cTSWinSceneDBShape &operator=(const cTSWinSceneDBShape &) = delete;

    // ---- cIGZUnknown (both faces) ----
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x5ccdcf (+4 thunk 0x5ccdf1)
    uint32_t AddRef() override { return cGZWin::AddRef(); } // folded 0x15e520 via 0x5cbe80 / 0x5cbe88
    uint32_t Release() override { return cGZWin::Release(); } // 0x932619 via 0x5cce00 / 0x5cce08

    // ---- cITSWinSceneDBShape (+0) ----
    cGZWin *AsWin() override { return static_cast<cGZWin *>(this); } // slot 3 (folded 0x1c04e0)
    bool SetShapeNodeSimple(nGZSceneGraph::cICompositionTreeNode *node,
                            uint32_t unused) override; // slot 4 (0x5cd383, ret 8)
    bool SetShapeNode(nGZSceneGraph::cICompositionTreeNode *node,
                      nGZCompGeom::cIBound *bounds) override; // slot 5 (0x5cd042)
    bool QueryShapeInterface(uint32_t riid, void **ppv) override; // slot 6 (0x5ccade)
    bool SetViewerTranslation(const float *pos) override; // slot 7 (0x5cd391)
    bool SetViewerRotation(const float *quat) override; // slot 8 (0x5cd2a6)
    void FrameShape() override; // slot 9 (0x5cbec9)
    void FrameShapeZoom(float zoom, float tilt) override; // slot 10 (0x5cc14e)
    bool AddDirectionalLight(float intensity, const float *color, const float *direction, uint32_t outIid,
                             void **outPtr) override; // slot 11 (0x5cba57)
    bool AddDirectionalLightAngles(float intensity, const float *color, float azimuth, float elevation,
                                   uint32_t outIid, void **outPtr) override; // slot 12 (0x5cbd79)
    bool AddAmbientLight(float intensity, const float *color, uint32_t outIid,
                         void **outPtr) override; // slot 13 (0x5cb33f)
    bool LoadLighting(const char *name) override; // slot 14 (0x5cbbf7)
    bool InitAnimation(nGZSceneDBAnim::cIAnimTimer *timer) override; // slot 15 (0x5cb47f)
    nGZSceneDBAnim::cIChoreoQueue *GetChoreoQueue() override { return mChoreoQueue.Get(); } // slot 16 (folded 0x5ccb00)
    bool PlayAnimation(const cIGZString *name, uint32_t loops, uint32_t a3, float speed) override; // slot 17 (0x5cb663)
    void StopAnimations() override; // slot 18 (0x5cce10)
    void SetAnimate(bool animate) override; // slot 19 (0x5cceb5)
    void UpdateAnimation() override; // slot 20 (0x5cbe90)
    void ScaleLightIntensities(float scale) override; // slot 21 (0x5ccd27)
    bool RemoveNode(nGZSceneGraph::cICompositionTreeNode *node) override; // slot 22 (0x5cce20)
    nGZSceneGraph::cIViewerRefNode *GetViewer() override { return mViewer.Get(); } // slot 23 (folded 0x1cc660)
    void SetMargins(int32_t left, int32_t right, int32_t top, int32_t bottom) override; // slot 24 (0x5cd27b)
    void SetRotationControl(bool allowX, bool allowY, float speedX, float speedY) override; // slot 25 (0x5cc55e)
    void RotateYaw(float delta) override; // slot 26 (0x5ccb71)
    void RotatePitch(float delta) override; // slot 27 (0x5ccb0e)
    void ResetRotation() override; // slot 28 (0x5cce79)
    void UpdateScaledViewport() override; // slot 29 (0x5cc5b5)
    int32_t PlayAnimationBlend(const cIGZString *name, int32_t startOffset, uint32_t a3, int32_t loops,
                               float blendParam) override; // slot 30 (0x5cb801)
    void SetScene(nGZSceneGraph::cISceneNode *scene) override; // slot 31 (0x5cd30b)
    nGZSceneGraph::cISceneNode *GetScene() override { return mScene.Get(); } // slot 32 (folded 0x2309ea)

    // ---- cGZWin overrides (+4) ----
    bool Activate() override; // slot 4 (0x5ccbd4)
    bool Teardown() override; // slot 5 (0x5cd3b0)
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // slot 64 (0x5ccec2)
    bool Draw() override; // slot 101 (0x5cca98)
    void UpdateScreenArea() override; // slot 103 (0x5cc42b)
    bool OnMouseDown(int32_t x, int32_t y, uint32_t flags) override; // slot 155 (0x5cc7ee)
    bool OnMouseUp(int32_t x, int32_t y, uint32_t flags) override; // slot 157 (0x5cc9e4)
    bool OnMouseMove(int32_t x, int32_t y, uint32_t flags) override; // slot 159 (0x5cc94c)
    bool OnCaptureChanged(ifaces::cIGZWin *oldCapture, ifaces::cIGZWin *newCapture) override; // slot 161 (0x5cc730)
    bool OnMouseEnter(uint32_t flags) override; // slot 162 (0x5cc866)
    bool OnMouseExit(uint32_t flags) override; // slot 163 (0x5cc8d9)

    // 0x5ccb07 (also called by slots 9 and 10 and by cTSWinPersonHead's slot 33).
    cGZRect *GetViewRect() { return &mViewRect; }

    // Non-virtual hook adapters (ctor/dtor/deleting dtor).
    cTSWinSceneDBShape *Construct();
    void Destruct();
    cTSWinSceneDBShape *DeletingDestructor(uint32_t flags);

private:
    // The view rect from the screen area (slot 59) less the margins, then with a viewer its viewport as that rect's
    // fraction of the viewer's render target: the shared tail of UpdateScreenArea and SetArea.
    void LayOutView();
    // 0x5cbe0e: walks `node`'s subtree, sets light flag 2 and inserts each node with flag bit 2 (0x4) into mLightNodes.
    void CollectLightNodes(nGZSceneGraph::cICompositionTreeNode *node);

    // +0x0fc (8 bytes): light reference nodes managed by this window (CRT std::set).
    std::set<nGZSceneGraph::cICompositionTreeNode *> mLightNodes;
protected:
    cRZAutoRefCount<nGZSceneGraph::cITransformNode> mRootNode;        // +0x104
private:
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> mShapeNode; // +0x108
protected:
    // DEVIATION(init): 0x5cb195 leaves mBoundSize uninitialized; zero-initialized here.
    float mBoundSize[3] = {0.0f, 0.0f, 0.0f};                         // +0x10c
private:
    cRZAutoRefCount<nGZSceneGraph::cISceneNode> mScene;               // +0x118
    cRZAutoRefCount<nGZSceneGraph::cIViewerRefNode> mViewer;          // +0x11c
protected:
    cRZAutoRefCount<nGZSceneDBAnim::cIAnimManager> mAnimManager;      // +0x120
private:
    cRZAutoRefCount<nGZSceneDBAnim::cIAnimTimer> mAnimTimer;          // +0x124
    cRZAutoRefCount<nGZSceneDBAnim::cIChoreoQueue> mChoreoQueue;      // +0x128
    bool mAnimate = true;                                             // +0x12c
    float mFov = 0.34906584f;                                         // +0x130 (0x3eb2b8c2: 20 degrees)
    // DEVIATION(init): 0x5cb195 leaves mReserved134 uninitialized; zero-initialized here.
    uint32_t mReserved134 = 0;                                        // +0x134 (unused)
    int32_t mMarginLeft = 0;                                          // +0x138
    int32_t mMarginRight = 0;                                         // +0x13c
    int32_t mMarginTop = 0;                                           // +0x140
    int32_t mMarginBottom = 0;                                        // +0x144
    // DEVIATION(init): 0x5cb195 leaves mViewRect uninitialized; zero-initialized here.
    cGZRect mViewRect{0, 0, 0, 0};                                    // +0x148
    bool mAllowRotateX = false;                                       // +0x158
    bool mAllowRotateY = false;                                       // +0x159
    bool mDragging = false;                                           // +0x15a
    // DEVIATION(init): 0x5cb195 leaves mRotateSpeedX/Y uninitialized; zero-initialized here.
    float mRotateSpeedX = 0.0f;                                       // +0x15c
    float mRotateSpeedY = 0.0f;                                       // +0x160
    int32_t mLastMouseX = 0;                                          // +0x164
    int32_t mLastMouseY = 0;                                          // +0x168

    friend struct cTSWinSceneDBShapeLayout;
};

struct cTSWinSceneDBShapeLayout {
    static constexpr size_t kLightNodes = offsetof(cTSWinSceneDBShape, mLightNodes);
    static constexpr size_t kRootNode = offsetof(cTSWinSceneDBShape, mRootNode);
    static constexpr size_t kShapeNode = offsetof(cTSWinSceneDBShape, mShapeNode);
    static constexpr size_t kBoundSize = offsetof(cTSWinSceneDBShape, mBoundSize);
    static constexpr size_t kScene = offsetof(cTSWinSceneDBShape, mScene);
    static constexpr size_t kViewer = offsetof(cTSWinSceneDBShape, mViewer);
    static constexpr size_t kAnimManager = offsetof(cTSWinSceneDBShape, mAnimManager);
    static constexpr size_t kAnimTimer = offsetof(cTSWinSceneDBShape, mAnimTimer);
    static constexpr size_t kChoreoQueue = offsetof(cTSWinSceneDBShape, mChoreoQueue);
    static constexpr size_t kAnimate = offsetof(cTSWinSceneDBShape, mAnimate);
    static constexpr size_t kFov = offsetof(cTSWinSceneDBShape, mFov);
    static constexpr size_t kMarginLeft = offsetof(cTSWinSceneDBShape, mMarginLeft);
    static constexpr size_t kViewRect = offsetof(cTSWinSceneDBShape, mViewRect);
    static constexpr size_t kAllowRotateX = offsetof(cTSWinSceneDBShape, mAllowRotateX);
    static constexpr size_t kAllowRotateY = offsetof(cTSWinSceneDBShape, mAllowRotateY);
    static constexpr size_t kDragging = offsetof(cTSWinSceneDBShape, mDragging);
    static constexpr size_t kRotateSpeedX = offsetof(cTSWinSceneDBShape, mRotateSpeedX);
    static constexpr size_t kRotateSpeedY = offsetof(cTSWinSceneDBShape, mRotateSpeedY);
    static constexpr size_t kLastMouseX = offsetof(cTSWinSceneDBShape, mLastMouseX);
    static constexpr size_t kLastMouseY = offsetof(cTSWinSceneDBShape, mLastMouseY);
};
static_assert(cTSWinSceneDBShapeLayout::kLightNodes == 0x0fc, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kRootNode == 0x104, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kShapeNode == 0x108, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kBoundSize == 0x10c, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kScene == 0x118, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kViewer == 0x11c, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kAnimManager == 0x120, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kAnimTimer == 0x124, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kChoreoQueue == 0x128, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kAnimate == 0x12c, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kFov == 0x130, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kMarginLeft == 0x138, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kViewRect == 0x148, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kAllowRotateX == 0x158, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kAllowRotateY == 0x159, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kDragging == 0x15a, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kRotateSpeedX == 0x15c, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kRotateSpeedY == 0x160, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kLastMouseX == 0x164, "cTSWinSceneDBShape layout");
static_assert(cTSWinSceneDBShapeLayout::kLastMouseY == 0x168, "cTSWinSceneDBShape layout");
static_assert(sizeof(cTSWinSceneDBShape) == 0x16c,
              "cTSWinSceneDBShape: 0x16c bytes (cTSWinPersonHead's and cTSWinSimView's second faces at +0x16c)");
