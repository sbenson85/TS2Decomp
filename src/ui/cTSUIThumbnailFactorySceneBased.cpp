#include "ui/cTSUIThumbnailFactorySceneBased.h"

#include "cas/cTSModelMaterialEntry.h"
#include "game/owned.h"
#include "gz/GraphicServices.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZString.h"
#include "gz/cMemBlock.h"
#include "gz/cRZCursor.h" // ColorFormatBits
#include "rz/RZAutoRef.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "sg/DesignMode.h"
#include "sg/RoofFaces.h" // GetCachedSgSystem
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cChoreoHandler.h"
#include "sg/cDataListExtension.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cILightingManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cLightRigManager.h"
#include "sg/cLightSettings.h"
#include "sg/cMaterialNameParts.h"
#include "sg/cRenderTargetTexture.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cViewerRefNodeImpl.h"
#include "simantics/SimGeometry.h"

#include <cfloat>
#include <cmath>
#include <cstring>

#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactorySceneBased_vftable=??_7cTSUIThumbnailFactorySceneBased@@6BcGZPersistResourceFactory@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactorySceneBased_factory_vftable=??_7cTSUIThumbnailFactorySceneBased@@6BcITSUIThumbnailFactory@@@")
#pragma comment(linker, "/alternatename:_cTSUIThumbnailFactorySceneBased_Constructor=??0cTSUIThumbnailFactorySceneBased@@QAE@XZ")

extern "C" const OwnedVTable ts2_cTSUIThumbnailFactorySceneBased_vftable;
extern "C" const OwnedVTable ts2_cTSUIThumbnailFactorySceneBased_factory_vftable;

using nGZCompGeom::BoundBox;
using nGZCompGeom::Vec3;
using nGZSceneDBAnim::cIAnimManager;
using nGZSceneDBAnim::cIAnimResource;
using nGZSceneDBAnim::cIAnimTimer;
using nGZSceneDBAnim::cIChoreoHandler;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneGraph::cChildRange;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIDataListExtension;
using nGZSceneGraph::cIExtension;
using nGZSceneGraph::cIRenderTargetTexture;
using nGZSceneGraph::cIResourceNode;
using nGZSceneGraph::cISceneNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cITransformNode;
using nGZSceneGraph::cIViewerRefNode;
using nGZSceneGraph::cRigidTransform;
using nGZSceneGraph::cTextureHandle;
using nGZSceneGraph::cViewerRefNodeImpl;
using nGZSceneGraph::cViewerTargetSize;

namespace {

constexpr uint32_t kSceneNodeClassId = 0x25232b11;
constexpr uint32_t kTransformNodeClassId = 0x65246462;
constexpr uint32_t kViewerRefNodeClassId = 0xdca76dbb;
constexpr uint32_t kAnimManagerClassId = 0x5afeef66;
constexpr uint32_t kAnimTimerClassId = 0xfafef2f2;
constexpr uint32_t kChoreoQueueClassId = 0xdaff3bda;
constexpr uint32_t kChoreoHandlerAnimClassId = 0xa9de6c9c;
constexpr uint32_t kChoreoHandlerEventClassId = 0x68ece76a;
constexpr uint32_t kBufferClassId = 0xc470d325;

constexpr uint32_t kSceneResourceType = 0xe519c933; // "_cres"
constexpr char kSceneResourceSuffix[] = "_cres";
constexpr char kPostEffectsTexture[] = "@@PostEffectsTexture@@";
constexpr char kViewerListName[] = "thumbnailExtension";

constexpr uint32_t kColor8888 = 9;
constexpr uint32_t kLockToWrite = 0x8040;
constexpr uint32_t kThumbnailRenderType = 0xb;
constexpr uint32_t kClearDepth = 2; // cViewerClearInfo's flag for depth and stencil
constexpr uint32_t kNodeFlagLightRef = 4;
constexpr uint32_t kCloneSubtree = 1;
constexpr int32_t kChoreoSkipFlag = 0xf;
constexpr uint32_t kAnimNow = 0x80000100; // AttachAnimation: start right away

constexpr float kFieldOfView = 0.34906584f; // 20 degrees
constexpr float kMinViewDistance = 0.01f;

nTSSG::cITSSGSystem *StateService() { return static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService()); }

nTSSG::cILightRigManager *LightRigs()
{
    return static_cast<nTSSG::cILightRigManager *>(StateService()->GetLightRigManager());
}

nTSSG::cILightSettings *LightSettings()
{
    auto *const system = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedSgSystem());
    return static_cast<nTSSG::cILightingManager *>(system->GetLightingManager())->LightSettings();
}

cIRenderTargetTexture *RenderTargetOf(const cTextureHandle &handle)
{
    return static_cast<cIRenderTargetTexture *>(handle.Get());
}

template <class Iface> bool CreateObject(uint32_t classId, uint32_t iid, cRZAutoRefCount<Iface> &out)
{
    return static_cast<uint8_t>(GZCOM()->GetClassObject(classId, iid, out.AsPPVoid())) != 0;
}

// The list's first item name that contains `text` (in any case), or null.
const char *FindItemContaining(cIDataListExtension *list, uint32_t count, const char *text)
{
    for (uint32_t i = 0; i < count; ++i) {
        const char *const name = list->GetItemName(static_cast<int32_t>(i));
        if (cRZString(name).Find(text, 0, false) != -1) return name;
    }
    return nullptr;
}

// The viewer the scene resource `name` starts with (its first child), taken out of a copy of the resource's tree.
bool LoadSceneViewer(const char *name, cRZAutoRefCount<cIViewerRefNode> &viewer)
{
    auto *const resources = static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
    if (resources == nullptr) return false;
    cRZString resourceName(name);
    if (!rzstring::EndsWith(resourceName, kSceneResourceSuffix, sizeof(kSceneResourceSuffix) - 1, true))
        resourceName += kSceneResourceSuffix;
    StringKeyParser::Result parsed{};
    StringKeyParser::ParseKey(&parsed, resourceName.ToChar(), kSceneResourceType, nullptr);
    const cGZPersistResourceKey key{parsed.value, parsed.id, parsed.hash24, parsed.crc32};

    cRZAutoRefCount<cIResourceNode> scene;
    if (static_cast<uint8_t>(resources->GetResource(key, cIResourceNode::kIid, scene.AsPPVoid(), 0, 0)) == 0) return false;
    cRZAutoRefCount<cIResourceNode> copy;
    scene->Clone(kCloneSubtree, cIResourceNode::kIid, copy.AsPPVoid(), nullptr);
    if (!copy) return false;
    const cChildRange children = copy->GetChildren();
    if (children.mCurrent == children.mEnd || children.mCurrent == nullptr) return false;
    if (!children.mCurrent->QueryInterface(cViewerRefNodeImpl::kIid, viewer.AsPPVoid())) return false;
    copy->RemoveChild(viewer.Get());
    return true;
}

} // namespace

const void *cTSUIThumbnailFactorySceneBased::OwnVTable() { return &ts2_cTSUIThumbnailFactorySceneBased_vftable; }
const void *cTSUIThumbnailFactorySceneBased::OwnFactoryVTable()
{
    return &ts2_cTSUIThumbnailFactorySceneBased_factory_vftable;
}

// 0x19d690
BoundBox CubeAround(const Vec3 &center, float halfExtent)
{
    return {{center.x - halfExtent, center.y - halfExtent, center.z - halfExtent},
            {center.x + halfExtent, center.y + halfExtent, center.z + halfExtent}};
}

cTSUIThumbnailFactorySceneBased::cAppliedMaterial::cAppliedMaterial(const cIGZString &subset, const cRZString &previous)
    : mSubset(subset), mPrevious(previous)
{
}

cTSUIThumbnailFactorySceneBased::cTSUIThumbnailFactorySceneBased() {}

cTSUIThumbnailFactorySceneBased::~cTSUIThumbnailFactorySceneBased() noexcept {}

// ---- the picture ----

bool cTSUIThumbnailFactorySceneBased::Render(uint32_t instance, uint32_t resource, uint32_t iid, void **out)
{
    bool rendered = false;
    if (SetUpScene()) {
        if (AddSubject(instance, resource)) {
            rendered = RenderFrame(iid, out);
            RemoveSubject(instance, resource);
        }
        CleanUpScene();
    }
    return rendered;
}

void cTSUIThumbnailFactorySceneBased::RemoveSubject(uint32_t, uint32_t) {}

bool cTSUIThumbnailFactorySceneBased::SetUpScene()
{
    CleanUpScene();
    if (!mContext) return false;

    mTarget.Reset();
    if (nGZSceneGraph::TextureManager()->Has(kPostEffectsTexture)) {
        mTarget = cTextureHandle(kPostEffectsTexture);
        if (mTarget.Get() == nullptr || !RenderTargetOf(mTarget)->IsCreated()) mTarget.Reset();
    }
    auto width = static_cast<int32_t>(mContext->GetWidth());
    auto height = static_cast<int32_t>(mContext->GetHeight());
    if (width == 0) width = mDefaultWidth;
    if (height == 0) height = mDefaultHeight;
    if (!HasTarget()) return false;

    // The picture must fit in the target; its shape stays the same.
    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    const auto targetWidth = static_cast<int32_t>(RenderTargetOf(mTarget)->GetDeviceTexture(0)->GetWidth(0));
    if (width > targetWidth) {
        width = targetWidth;
        height = static_cast<int32_t>(static_cast<float>(width) / aspect);
    }
    const auto targetHeight = static_cast<int32_t>(RenderTargetOf(mTarget)->GetDeviceTexture(0)->GetHeight(0));
    if (height > targetHeight) {
        height = targetHeight;
        width = static_cast<int32_t>(static_cast<float>(height) * aspect);
    }
    mPictureRect = {0, 0, width, height};

    if (!CreateObject(kSceneNodeClassId, cISceneNode::kIid, mScene)) return false;
    if (!CreateObject(kViewerRefNodeClassId, cViewerRefNodeImpl::kIid, mViewer)) return false;
    mScene->AddChild(mViewer.Get());
    mViewer->ResizeEntries(1);
    if (!CreateObject(kTransformNodeClassId, cITransformNode::kIid, mTransform)) return false;
    mScene->AddChild(mTransform.Get());

    mViewer->SetTexture(mTarget.mId);
    mViewer->SetFixedAspect(0, 1);
    UpdateViewport();
    mViewer->SetPerspective(0, kFieldOfView);
    nGZSceneGraph::cViewerClearInfo clear{};
    clear.mFlags = kClearDepth; // RenderFrame clears the colour itself
    clear.mDepth = 1.0f;
    mViewer->SetClearInfo(&clear);
    return true;
}

void cTSUIThumbnailFactorySceneBased::CleanUpScene()
{
    RestoreMaterials();
    SetModel(nullptr, nullptr);
    if (mViewer) mViewer->SetTextureByName(nullptr, nullptr);
    mTarget.Reset();
    mTransform.Assign(nullptr);
    mScene.Assign(nullptr);
    mModel.Assign(nullptr);
    mViewer.Assign(nullptr);
    mLightNodes.clear();
    if (mChoreoQueue) {
        mChoreoQueue->DeactivateAll();
        mChoreoQueue->Stop(true);
    }
    mChoreoQueue.Assign(nullptr);
    mAnimManager.Assign(nullptr);
    mAnimTimer.Assign(nullptr);
}

bool cTSUIThumbnailFactorySceneBased::RenderFrame(uint32_t iid, void **out)
{
    if (!mViewer || !HasTarget()) return false;
    UpdateAnimation();
    auto *const target = static_cast<cIRenderTargetTexture *>(mViewer->GetHandleTexture());
    if (target == nullptr) return false;
    const float transparentBlack[4] = {};
    target->Clear(nullptr, transparentBlack, 1.0f, 0);
    mViewer->SetRenderType(GetRenderType());
    mViewer->Render();
    return ReadBackPixels(iid, out);
}

bool cTSUIThumbnailFactorySceneBased::ReadBackPixels(uint32_t iid, void **out)
{
    if (!mViewer || !HasTarget()) return false;
    auto *const target = static_cast<cIRenderTargetTexture *>(mViewer->GetHandleTexture());
    if (target == nullptr || target->GetDeviceTexture(0) == nullptr) return false;

    const int32_t width = mPictureRect.right - mPictureRect.left;
    const int32_t height = mPictureRect.bottom - mPictureRect.top;
    cRZAutoRefCount<cIGZBuffer> buffer;
    CreateObject(kBufferClassId, cIGZBuffer::kIid, buffer);
    if (!buffer->Init(static_cast<uint32_t>(width), static_cast<uint32_t>(height), kColor8888,
                      ColorFormatBits(kColor8888)))
        return false;
    if (!buffer->Lock(kLockToWrite)) return false;

    nRZGraphic4::cMemBlockAsSurface surface;
    surface.AddRef(); // it lives on the stack: whoever counts it during the capture must not delete it
    const uint32_t stride = buffer->GetColorSurfaceStride();
    surface.Init(buffer->GetColorSurfaceBits(), nGZGraphic4::GetPixelFormatForColorType(kColor8888),
                 static_cast<uint32_t>(width), static_cast<uint32_t>(height), stride);
    const RECT source{mPictureRect.left, mPictureRect.top, mPictureRect.right, mPictureRect.bottom};
    const RECT whole{0, 0, width, height};
    // A failed capture leaves the buffer locked; it goes away with its only reference.
    if (!StateService()->CapturePostEffects(&source, &surface, &whole)) return false;
    buffer->Unlock(kLockToWrite);
    return buffer->QueryInterface(iid, out);
}

uint32_t cTSUIThumbnailFactorySceneBased::GetRenderType() { return kThumbnailRenderType; }

// ---- the viewer ----

// The viewer draws into the picture's part of the target (`target` its size), with square pixels.
void cTSUIThumbnailFactorySceneBased::PlaceViewport(const cViewerTargetSize &target)
{
    const float targetWidth = static_cast<float>(target.mWidth);
    const float targetHeight = static_cast<float>(target.mHeight);
    const float width = static_cast<float>(mPictureRect.right - mPictureRect.left);
    const float height = static_cast<float>(mPictureRect.bottom - mPictureRect.top);
    mViewer->SetPixelAspect(0, (width / height) * (targetHeight / targetWidth));
    mViewer->SetViewport(0, static_cast<float>(mPictureRect.left) / targetWidth,
                         static_cast<float>(mPictureRect.top) / targetHeight, width / targetWidth,
                         height / targetHeight);
}

bool cTSUIThumbnailFactorySceneBased::UpdateViewport()
{
    if (!mViewer) return false;
    cViewerTargetSize target{};
    mViewer->GetTargetSize(&target);
    PlaceViewport(target);
    return true;
}

// How far from the model's front the viewer sees all of its width, or of its height when that is more.
float cTSUIThumbnailFactorySceneBased::ViewDistance()
{
    const float extent = 1.0f > mModelSize.x / mModelSize.z ? mModelSize.z : mModelSize.x;
    const float halfTangent = static_cast<float>(std::tan(static_cast<double>(mViewer->GetEntry(0)->mFov * 0.5f)));
    const float distance = extent / (halfTangent + halfTangent);
    return kMinViewDistance > distance ? kMinViewDistance : distance;
}

// The viewer keeps its rotation; `offset` is its position in its own frame, where y looks into the picture.
void cTSUIThumbnailFactorySceneBased::MoveViewer(const float *offset)
{
    cRigidTransform placement = mViewer->GetEntry(0)->mPlacement;
    float position[3] = {offset[0], offset[1], offset[2]};
    simgeom::RotateByQuaternion(position, placement.Rotation());
    std::memcpy(placement.Translation(), position, sizeof(position));
    mViewer->SetEntryPlacement(0, &placement);
}

void cTSUIThumbnailFactorySceneBased::FrameModel()
{
    if (!mModel || !mViewer) return;
    const float distance = ViewDistance();
    const float offset[3] = {-0.0f, -(mModelSize.y * 0.5f + distance), -0.0f};
    MoveViewer(offset);
    const double toCenter = static_cast<double>(mModelSize.y) * 0.5 + static_cast<double>(distance);
    mViewer->SetNearFar(0, distance * 0.8f, static_cast<float>(toCenter * static_cast<double>(1.2f)));
}

void cTSUIThumbnailFactorySceneBased::FrameModelFrom(float side)
{
    if (!mModel || !mViewer) return;
    const float distance = ViewDistance();
    const float direction = side * -1.0f;
    const float offset[3] = {direction * 0.0f, (mModelSize.y * 0.5f + distance) * direction, direction * 0.0f};
    MoveViewer(offset);
    const double toCenter = static_cast<double>(mModelSize.y) * 0.5 + static_cast<double>(distance);
    mViewer->SetNearFar(0, distance * 0.2f, static_cast<float>(toCenter * static_cast<double>(2.4f)));
}

bool cTSUIThumbnailFactorySceneBased::LoadViewer(cICompositionTreeNode *node, const char *preferred,
                                                 const char *fallback)
{
    if (node == nullptr) return false;
    for (cIExtension *extension = node->GetFirstExtension(); extension != nullptr; extension = extension->GetNext()) {
        cRZAutoRefCount<cIDataListExtension> list;
        if (!extension->QueryInterface(cIDataListExtension::kIid, list.AsPPVoid())) continue;
        const char *const listName = list->GetListName();
        if (listName == nullptr || std::strcmp(listName, kViewerListName) != 0) continue;
        const uint32_t count = list->GetCount();
        if (count == 0) continue;

        const char *sceneName = nullptr;
        if (preferred != nullptr) sceneName = FindItemContaining(list.Get(), count, preferred);
        if (sceneName == nullptr && fallback != nullptr) sceneName = FindItemContaining(list.Get(), count, fallback);
        if (sceneName == nullptr) sceneName = list->GetItemName(0);
        cRZAutoRefCount<cIViewerRefNode> viewer;
        if (sceneName == nullptr || !LoadSceneViewer(sceneName, viewer)) continue;

        if (mViewer) {
            mViewer->SetTextureByName(nullptr, nullptr);
            if (mScene) mScene->RemoveChild(mViewer.Get());
        }
        if (mScene) mScene->AddChild(viewer.Get());
        mViewer = viewer;
        if (HasTarget()) {
            mViewer->SetTexture(mTarget.mId);
            cViewerTargetSize target{};
            mViewer->GetTargetSize(&target);
            mViewer->SetFixedAspect(0, 1);
            PlaceViewport(target);
        }
        // The artists placed their viewer for the model where they made it, not centred.
        const float origin[3] = {};
        mTransform->SetTranslation(origin);
        return true;
    }
    return false;
}

// ---- the model ----

void cTSUIThumbnailFactorySceneBased::SetModel(cICompositionTreeNode *model, nGZCompGeom::cIBound *bound)
{
    PlaceModel(model, bound);
}

void cTSUIThumbnailFactorySceneBased::PlaceModel(cICompositionTreeNode *model, nGZCompGeom::cIBound *bound)
{
    if (mModel && mTransform) mTransform->RemoveChild(mModel.Get());
    mModel.Assign(model);
    if (!mModel) return;
    if (mChoreoQueue) mModel->AddExtension(mChoreoQueue.Get());
    mTransform->AddChild(mModel.Get());

    BoundBox box{};
    if (bound != nullptr) {
        box = *bound->GetBoundBox(&box);
    } else {
        box = {{FLT_MAX, FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX, -FLT_MAX}};
        nGZSceneGraph::GrowByShapeBounds(&box.min.x, -1, model, model);
        if (0.0f > box.min.z) box.min.z = 0.0f; // nothing below the floor counts
        if (box.min.x > box.max.x || box.min.y > box.max.y || box.min.z > box.max.z) box = CubeAround({}, 0.5f);
    }
    mModelSize = {box.max.x - box.min.x, box.max.y - box.min.y, box.max.z - box.min.z};
    const float toOrigin[3] = {
        -(mModelSize.x * 0.5f + box.min.x),
        -(mModelSize.y * 0.5f + box.min.y),
        -(mModelSize.z * 0.5f + box.min.z),
    };
    mTransform->SetTranslation(toOrigin);
}

void cTSUIThumbnailFactorySceneBased::SetModelRotation(const float *rotation)
{
    if (!mViewer) return;
    const float inverse[4] = {-rotation[0], -rotation[1], -rotation[2], rotation[3]};
    mViewer->SetRotation(inverse);
}

// ---- lights ----

bool cTSUIThumbnailFactorySceneBased::LoadLightRig(const char *name)
{
    if (!mScene) return false;
    LightRigs()->LoadRig(name);
    cICompositionTreeNode *const rig = LightRigs()->GetRigRoot(name);
    if (rig == nullptr) return false;
    cRZAutoRefCount<cICompositionTreeNode> copy;
    rig->Clone(kCloneSubtree, cICompositionTreeNode::kIid, copy.AsPPVoid(), nullptr);
    if (!copy) return false;
    LightSettings()->Apply(copy.Get());
    mScene->AddChild(copy.Get());
    CollectLightNodes(copy.Get());
    return true;
}

void cTSUIThumbnailFactorySceneBased::CollectLightNodes(cICompositionTreeNode *node)
{
    if ((node->GetFlags() & kNodeFlagLightRef) != 0) mLightNodes.insert(node);
    const cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling())
        CollectLightNodes(child);
}

// ---- animation ----

bool cTSUIThumbnailFactorySceneBased::SetUpAnimation()
{
    if (!mAnimManager)
        CreateObject(kAnimManagerClassId, cIAnimManager::kIid, mAnimManager);
    if (!mAnimTimer) CreateObject(kAnimTimerClassId, cIAnimTimer::kIid, mAnimTimer);
    if (!mAnimManager) return false;
    if (mAnimTimer) {
        mAnimTimer->Start();
        mAnimManager->SetTimer(mAnimTimer.Get());
    }
    if (mChoreoQueue) return false;
    CreateObject(kChoreoQueueClassId, cIChoreoQueue::kIid, mChoreoQueue);
    if (!mChoreoQueue) return false;

    mChoreoQueue->SetSkipFlag(kChoreoSkipFlag);
    cRZAutoRefCount<cIChoreoHandler> handler;
    CreateObject(kChoreoHandlerAnimClassId, cIChoreoHandler::kIid, handler);
    if (handler) mChoreoQueue->AddHandler(handler.Get());
    CreateObject(kChoreoHandlerEventClassId, cIChoreoHandler::kIid, handler);
    if (handler) mChoreoQueue->AddHandler(handler.Get());
    mAnimManager->AddQueue(mChoreoQueue.Get());
    if (mModel) mModel->AddExtension(mChoreoQueue.Get());
    mChoreoQueue->CollectIKTargets(false);
    return true;
}

bool cTSUIThumbnailFactorySceneBased::PlayAnimation(const cIGZString *name)
{
    if (!mModel || !mChoreoQueue || !mAnimTimer) return false;
    cRZAutoRefCount<cIAnimResource> animation;
    if (!StateService()->FindAnimation(name->ToChar(), animation.AsPPVoid(), 0)) return false;

    RZAutoRef instance{nullptr};
    cICompositionTreeNode *const parent = mModel->GetParent();
    const cRigidTransform placement = mModel->GetLocalTransform();
    const int32_t now = mAnimTimer->GetTicks();
    const bool attached = nGZSceneGraph::AttachAnimation(
        &instance.mObject, mChoreoQueue.Get(), nullptr, nullptr, animation.Get(), static_cast<int32_t>(kAnimNow), now,
        0.0f, 1.0f, 3, 1, 1.0f, nullptr, 0, 1, 1.0f, 0.0f,
        reinterpret_cast<const nGZCompGeom::RigidTransform3 *>(&placement), parent, nullptr, 0, 1);
    if (instance.mObject != nullptr) instance.ReleaseVirtualBase(); // the queue keeps it
    return attached;
}

bool cTSUIThumbnailFactorySceneBased::UpdateAnimation()
{
    if (!mAnimManager) return false;
    if (cIAnimTimer *const timer = mAnimManager->Timer()) timer->Update();
    mAnimManager->Update(true, true);
    return true;
}

// ---- materials ----

const char *cTSUIThumbnailFactorySceneBased::FindBoundMaterial(cICompositionTreeNode *node, const char *subset)
{
    if (node == nullptr || subset == nullptr) return nullptr;
    cRZAutoRefCount<cIShapeRefNode> shapes;
    if (node->QueryInterface(cIShapeRefNode::kIid, shapes.AsPPVoid())) {
        const nGZSceneGraph::cShapeRange range = shapes->GetShapes();
        for (cIShape **shape = range.mFirst; shape != range.mEnd; ++shape)
            if (const char *const material = (*shape)->MaterialNameOf(subset)) return material;
    }
    const cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling())
        if (const char *const material = FindBoundMaterial(child, subset)) return material;
    return nullptr;
}

bool cTSUIThumbnailFactorySceneBased::ApplyMaterial(cICompositionTreeNode *node, const cIGZString *subset,
                                                    const cIGZString *material)
{
    if (node == nullptr) return false;
    const char *const bound = FindBoundMaterial(node, subset->ToChar());
    if (bound == nullptr) return false;
    mAppliedMaterials.emplace_back(*subset, cRZString(bound));
    nGZSceneGraph::ForEachShapeBind(node, const_cast<char *>(material->ToChar()), subset->ToChar());
    return true;
}

bool cTSUIThumbnailFactorySceneBased::ApplyContextMaterials()
{
    if (!mModel || !mContext) return false;
    for (uint32_t i = 0; i < mContext->GetMaterialCount(); ++i) {
        cITSModelMaterialEntry *const entry = mContext->GetMaterialAt(i);
        if (entry == nullptr) continue;
        const char *const materialName = entry->GetMaterialBase()->GetName();
        const GZString subsetName = entry->GetSubsetName();
        cRZString subset(subsetName.c_str());
        const cRZString material(materialName);
        ApplyMaterial(mModel.Get(), &subset, &material);

        // The subsets that follow this one's colour get the same material with their own name in it, unless they are
        // bound to a "null" material.
        DesignMode::SubsetList slaves;
        cICompositionTreeNode *const geometry = DesignMode::FindGeometryWithSubset(mModel.Get(), &subset);
        DesignMode::SlaveSubsets(geometry, subset.ToChar(), &slaves);
        for (cRZString &slave : slaves) {
            nTSSG::MaterialNameLocal slaveMaterial(materialName);
            slaveMaterial->SetPart(1, slave.ToChar());
            const cRZAutoRefCount<cIShape> shape(DesignMode::FindObjectDesignMode(mModel.Get(), &slave));
            if (!shape) continue;
            const char *const bound = shape->MaterialNameOf(slave.ToChar());
            if (bound == nullptr || cRZString(bound).Find("NULL", 0, false) != -1) continue;
            nTSSG::StringLocal joined([&](cRZString *text) { slaveMaterial->Join(text); }, 0);
            ApplyMaterial(mModel.Get(), &slave, joined.I());
        }
    }
    return true;
}

void cTSUIThumbnailFactorySceneBased::RestoreMaterials()
{
    if (mModel) {
        for (const cAppliedMaterial &applied : mAppliedMaterials) {
            nGZSceneGraph::ForEachShapeBind(mModel.Get(), const_cast<char *>(applied.mPrevious.ToChar()),
                                            applied.mSubset.ToChar());
        }
    }
    mAppliedMaterials.clear();
}

void cTSUIThumbnailFactorySceneBased::UnidentifiedSlot32() {}
void cTSUIThumbnailFactorySceneBased::UnidentifiedSlot33() {}
