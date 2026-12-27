#pragma once
// cTSUIThumbnailFactorySceneBased: a thumbnail factory that makes its pictures by rendering a small 3D scene. Render sets
// the scene up, lets the subclass put its subject in it (AddSubject: a sim's head, an object, a wall with a pattern...),
// draws one frame into the post effects' render target and copies the pixels out. RVAs are 1.18.0.187.
//
// The scene is a scene node with a viewer and a transform node; the model hangs under the transform, centred on the
// origin. Everything in it lives only from SetUpScene to CleanUpScene.
#include "compgeom/CompGeom.h" // cIBound, BoundBox
#include "gz/cIGZBuffer.h"     // cGZRect
#include "rz/cRZString.h"
#include "sg/cTextureManager.h" // cTextureHandle
#include "ui/cTSUIThumbnailFactory.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

namespace nGZSceneDBAnim {
class cIAnimManager;
class cIAnimTimer;
class cIChoreoQueue;
} // namespace nGZSceneDBAnim

namespace nGZSceneGraph {
class cICompositionTreeNode;
class cIRenderTargetTexture;
class cISceneNode;
class cITransformNode;
class cIViewerRefNode;
struct cViewerTargetSize;
} // namespace nGZSceneGraph

class cTSUIThumbnailFactorySceneBased : public cTSUIThumbnailFactory {
public:
    static constexpr uint32_t kVTable = 0xe022d4;        // the game's
    static constexpr uint32_t kFactoryVTable = 0xe02364; // and its cITSUIThumbnailFactory face's
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();

    // A subset of the model that ApplyMaterial changed, and the material it had.
    struct cAppliedMaterial {
        cAppliedMaterial(const cIGZString &subset, const cRZString &previous); // 0x7cada4

        cRZString mSubset;   // +0x00
        cRZString mPrevious; // +0x20
    };

    cTSUIThumbnailFactorySceneBased();                    // 0x7cb058
    ~cTSUIThumbnailFactorySceneBased() noexcept override; // 0x7cb0f2; slot 7 the deleting destructor 0x7cb19f

    // Slot 12: puts what `instance` and `resource` name in the scene and frames it; false when there is no picture of it.
    virtual bool AddSubject(uint32_t instance, uint32_t resource) = 0;
    // Slot 13: after the picture is taken, before the scene goes.
    virtual void RemoveSubject(uint32_t instance, uint32_t resource);

    // Slot 14 (0x7cc088): the empty scene, sized to the context's picture size. False without a context or while the
    // post effects have no render target.
    virtual bool SetUpScene();
    virtual void CleanUpScene();                              // slot 15 (0x7ccd13)
    virtual bool RenderFrame(uint32_t iid, void **out);       // slot 16 (0x7cc8a3): draws, then ReadBackPixels
    virtual bool ReadBackPixels(uint32_t iid, void **out);    // slot 17 (0x7cbd67): the frame as a new buffer
    virtual bool UpdateViewport();                            // slot 18 (0x7cc98a)
    // Slots 19 (0x7ccd0e) and 20 (0x7ccab9): the scene's model (null takes it out), centred on the origin by `bound` or,
    // without one, by its shapes' box.
    virtual void SetModel(nGZSceneGraph::cICompositionTreeNode *model, nGZCompGeom::cIBound *bound);
    virtual void PlaceModel(nGZSceneGraph::cICompositionTreeNode *model, nGZCompGeom::cIBound *bound);
    // Slot 21 (0x7cccb2): the model seen turned by the quaternion `rotation`: the viewer turns the other way.
    virtual void SetModelRotation(const float *rotation);
    virtual void FrameModel();                                // slot 22 (0x7cba67): the viewer moved to see the whole model
    // Slot 23 (0x7cbbdd): the same from the front (`side` 1) or the back (-1).
    virtual void FrameModelFrom(float side);
    // Slot 24 (0x7cc350): replaces the viewer by one the artists made for `node`: its "thumbnailExtension" list names the
    // scene resources that hold them. The first name containing `preferred` is used, else the first containing
    // `fallback`, else the first of all (either text may be null).
    virtual bool LoadViewer(nGZSceneGraph::cICompositionTreeNode *node, const char *preferred, const char *fallback);
    virtual bool LoadLightRig(const char *name);              // slot 25 (0x7cb508)
    // Slot 26 (0x7cb1be): the animation manager, timer and choreography queue. True only when the queue is new.
    virtual bool SetUpAnimation();
    virtual bool PlayAnimation(const cIGZString *name);       // slot 27 (0x7cb381)
    virtual bool UpdateAnimation();                           // slot 28 (0x7cba31)
    // Slot 29 (0x7cb638): binds `material` to `subset` under `node`; RestoreMaterials undoes it.
    virtual bool ApplyMaterial(nGZSceneGraph::cICompositionTreeNode *node, const cIGZString *subset,
                               const cIGZString *material);
    virtual bool ApplyContextMaterials();                     // slot 30 (0x7cb6eb): the context's, and their slave subsets
    virtual void RestoreMaterials();                          // slot 31 (0x7cc944)
    // Slots 32 and 33 do nothing, here (the shared empty body 0x140fe0) and in all fifteen subclasses.
    virtual void UnidentifiedSlot32();
    virtual void UnidentifiedSlot33();
    virtual uint32_t GetRenderType();                         // slot 34 (0x72df74): the viewer's while the frame is drawn

    // ---- cITSUIThumbnailFactory (+0x10) ----
    bool Render(uint32_t instance, uint32_t resource, uint32_t iid, void **out) override; // slot 9 (0x7cbf2e)

    // 0x7cbf7f: the name of the material bound to `subset` by the first shape under `node` that has one, or null.
    const char *FindBoundMaterial(nGZSceneGraph::cICompositionTreeNode *node, const char *subset);
    // 0x7cb5d6: adds the light nodes of the tree under `node` to mLightNodes.
    void CollectLightNodes(nGZSceneGraph::cICompositionTreeNode *node);

protected:
    bool HasTarget() const { return mTarget.mId != nGZSceneGraph::cTextureHandle::kNone; }
    void PlaceViewport(const nGZSceneGraph::cViewerTargetSize &target);
    float ViewDistance();
    void MoveViewer(const float *offset);

    cRZAutoRefCount<nGZSceneGraph::cITransformNode> mTransform;    // +0x18: the model's parent
    cRZAutoRefCount<nGZSceneGraph::cISceneNode> mScene;            // +0x1c
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> mModel;  // +0x20
    cRZAutoRefCount<nGZSceneGraph::cIViewerRefNode> mViewer;       // +0x24
    nGZSceneGraph::cTextureHandle mTarget;                         // +0x28: the post effects' render target
    cRZAutoRefCount<nGZSceneDBAnim::cIAnimManager> mAnimManager;   // +0x2c
    cRZAutoRefCount<nGZSceneDBAnim::cIAnimTimer> mAnimTimer;       // +0x30
    cRZAutoRefCount<nGZSceneDBAnim::cIChoreoQueue> mChoreoQueue;   // +0x34
    // The next two are not set by the constructor: PlaceModel and SetUpScene write them before anything reads them.
    nGZCompGeom::Vec3 mModelSize;                                  // +0x38
    cGZRect mPictureRect;                                          // +0x44: the part of the target the picture covers
    int32_t mDefaultWidth = 128;                                   // +0x54: when the context gives no size
    int32_t mDefaultHeight = 128;                                  // +0x58
    std::set<nGZSceneGraph::cICompositionTreeNode *> mLightNodes;  // +0x5c: not counted; the scene holds them
    std::vector<cAppliedMaterial> mAppliedMaterials;               // +0x64
};
static_assert(sizeof(cTSUIThumbnailFactorySceneBased::cAppliedMaterial) == 0x40, "cAppliedMaterial: 0x40 bytes");
static_assert(sizeof(cTSUIThumbnailFactorySceneBased) == 0x70, "cTSUIThumbnailFactorySceneBased: 0x70 bytes");

// The constructor's code, for the hook table: the class is abstract, so nothing can build one in place.
extern "C" const uint8_t cTSUIThumbnailFactorySceneBased_Constructor;

// 0x19d690: the box around `center` that reaches `halfExtent` along every axis (the image writes a box in place).
nGZCompGeom::BoundBox CubeAround(const nGZCompGeom::Vec3 &center, float halfExtent);
