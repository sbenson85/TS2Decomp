#include "ui/cTSWinSceneDBShape.h"

#include "compgeom/Matrix4.h"
#include "gz/WrapInt.h"
#include "gz/cFloatEvents.h"
#include "gz/cGZCanvas.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZString.h"
#include "gz/cRZCursor.h"
#include "misc/Quaternion.h"
#include "misc/UtilitiesC.h"
#include "rz/RZAutoRef.h"
#include "rz/StaticGetters.h"
#include "sg/RoofFaces.h"
#include "sg/SGLightInterfaces.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cChoreoHandler.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cILightingManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cLightRefNode.h"
#include "sg/cLightRigManager.h"
#include "sg/cLightSettings.h"
#include "sg/cViewerRefNodeImpl.h"
#include "simantics/SimGeometry.h"

#include <cfloat>
#include <cmath>
#include <cstring>

#pragma comment(linker, "/alternatename:_ts2_cTSWinSceneDBShape_vftable=??_7cTSWinSceneDBShape@@6BcITSWinSceneDBShape@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinSceneDBShape_win_vftable=??_7cTSWinSceneDBShape@@6BcGZWin@@@")

extern "C" const OwnedVTable ts2_cTSWinSceneDBShape_vftable;
extern "C" const OwnedVTable ts2_cTSWinSceneDBShape_win_vftable;

namespace {

constexpr uint32_t kSceneNodeClassId = 0x25232b11;
constexpr uint32_t kTransformNodeClassId = 0x65246462;
constexpr uint32_t kLightRefNodeClassId = 0x253d2018;
constexpr uint32_t kAmbientLightClassId = 0xc9c81b9b;
constexpr uint32_t kAnimManagerClassId = 0x5afeef66;
constexpr uint32_t kAnimTimerClassId = 0xfafef2f2;
constexpr uint32_t kChoreoQueueClassId = 0xdaff3bda;
constexpr uint32_t kChoreoHandlerIid = 0xdaff38c3;
constexpr uint32_t kChoreoHandlerAnimClassId = 0xa9de6c9c;
constexpr uint32_t kChoreoHandlerEventClassId = 0x68ece76a;
constexpr uint32_t kViewerRefNodeClassId = 0xdca76dbb;

constexpr uint32_t kFlagNoRotate = 0x200000;
constexpr uint32_t kNodeFlagLightRef = 4;
constexpr uint32_t kAnimNowSentinel = 0x80000100u;

constexpr float kNegZAxis[3] = {-0.0f, -0.0f, -1.0f};
constexpr float kDefaultBlendTime = 233.33333f; // 0x43695555
constexpr float kDefaultBlendTail = 0.001f;     // 0x3a83126f
constexpr float kMinViewDist = 0.01f;           // 0x3c23d70a

// 0x19d690: box centered at `center` with half-extent `halfExtent`.
void SetBoxCenterAndHalfExtent(nGZSceneGraph::cBoundBox &box, const float center[3], float halfExtent)
{
    box.mMin[0] = center[0] - halfExtent;
    box.mMin[1] = center[1] - halfExtent;
    box.mMin[2] = center[2] - halfExtent;
    box.mMax[0] = center[0] + halfExtent;
    box.mMax[1] = center[1] + halfExtent;
    box.mMax[2] = center[2] + halfExtent;
}

inline float Uint32ToFloat(uint32_t value)
{
    return static_cast<float>(static_cast<double>(value));
}

} // namespace

const void *cTSWinSceneDBShape::OwnVTable() { return &ts2_cTSWinSceneDBShape_vftable; }
const void *cTSWinSceneDBShape::OwnWinVTable() { return &ts2_cTSWinSceneDBShape_win_vftable; }

// 0x5cc6f5
cTSWinSceneDBShape *__cdecl cTSWinSceneDBShape::Create() { return new cTSWinSceneDBShape(); }

// 0x5cb195
cTSWinSceneDBShape::cTSWinSceneDBShape() = default;

// 0x5cb25d
cTSWinSceneDBShape::~cTSWinSceneDBShape() noexcept = default;

cTSWinSceneDBShape *cTSWinSceneDBShape::Construct()
{
    return ::new (this) cTSWinSceneDBShape();
}

void cTSWinSceneDBShape::Destruct()
{
    cTSWinSceneDBShape::~cTSWinSceneDBShape();
}

// 0x5cb31d (+4 thunk 0x5cb315)
cTSWinSceneDBShape *cTSWinSceneDBShape::DeletingDestructor(uint32_t flags)
{
    cTSWinSceneDBShape::~cTSWinSceneDBShape();
    if ((flags & 1u) != 0) ::operator delete(this, sizeof(cTSWinSceneDBShape));
    return this;
}

// ---- cIGZUnknown ----

// 0x5ccdcf (+4 thunk 0x5ccdf1)
bool cTSWinSceneDBShape::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cITSWinSceneDBShape::kIid) {
        *ppv = static_cast<cITSWinSceneDBShape *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

// ---- cITSWinSceneDBShape (+0) ----

// 0x5cd383 (ret 8: second stack word unused; forwards bounds = nullptr).
bool cTSWinSceneDBShape::SetShapeNodeSimple(nGZSceneGraph::cICompositionTreeNode *node, uint32_t /*unused*/)
{
    return SetShapeNode(node, nullptr);
}

// 0x5cd042
bool cTSWinSceneDBShape::SetShapeNode(nGZSceneGraph::cICompositionTreeNode *node, nGZCompGeom::cIBound *bounds)
{
    if (mShapeNode.Get() != nullptr) {
        mRootNode->RemoveChild(mShapeNode.Get());
        StopAnimations();
    }
    mShapeNode.Assign(node);
    if (mShapeNode.Get() != nullptr) {
        if (mChoreoQueue.Get() != nullptr) {
            mChoreoQueue->Stop(false);
            mShapeNode->AddExtension(static_cast<nGZSceneGraph::cIExtension *>(mChoreoQueue.Get()));
        }
        mRootNode->AddChild(mShapeNode.Get());

        nGZSceneGraph::cBoundBox box{};
        if (bounds != nullptr) {
            nGZCompGeom::BoundBox raw{};
            const nGZCompGeom::BoundBox *returned = bounds->GetBoundBox(&raw);
            std::memcpy(&box, returned, sizeof(box));
        } else {
            box.mMin[0] = FLT_MAX;
            box.mMin[1] = FLT_MAX;
            box.mMin[2] = FLT_MAX;
            box.mMax[0] = -FLT_MAX;
            box.mMax[1] = -FLT_MAX;
            box.mMax[2] = -FLT_MAX;
            nGZSceneGraph::GrowByShapeBounds(box.mMin, -1, node, node);
            if (0.0f > box.mMin[2]) box.mMin[2] = 0.0f;
            if (box.mMin[0] > box.mMax[0] || box.mMin[1] > box.mMax[1] || box.mMin[2] > box.mMax[2]) {
                const float zero[3] = {0.0f, 0.0f, 0.0f};
                SetBoxCenterAndHalfExtent(box, zero, 0.5f);
            }
        }

        mBoundSize[0] = box.mMax[0] - box.mMin[0];
        mBoundSize[1] = box.mMax[1] - box.mMin[1];
        mBoundSize[2] = box.mMax[2] - box.mMin[2];
        const float offset[3] = {
            -((box.mMax[0] - box.mMin[0]) * 0.5f + box.mMin[0]),
            -((box.mMax[1] - box.mMin[1]) * 0.5f + box.mMin[1]),
            -((box.mMax[2] - box.mMin[2]) * 0.5f + box.mMin[2]),
        };
        mRootNode->SetTranslation(offset);
    }
    return true;
}

// 0x5ccade
bool cTSWinSceneDBShape::QueryShapeInterface(uint32_t riid, void **ppv)
{
    if (mShapeNode.Get() != nullptr) return mShapeNode->QueryInterface(riid, ppv);
    return false;
}

// 0x5cd391
bool cTSWinSceneDBShape::SetViewerTranslation(const float *pos)
{
    if (mViewer.Get() == nullptr) return false;
    mViewer->SetTranslation(pos);
    return true;
}

// 0x5cd2a6
bool cTSWinSceneDBShape::SetViewerRotation(const float *quat)
{
    if (mViewer.Get() == nullptr) return false;
    const float inv[4] = {-quat[0], -quat[1], -quat[2], quat[3]};
    mViewer->SetRotation(inv);
    return true;
}

// 0x5cbec9
void cTSWinSceneDBShape::FrameShape()
{
    if (mShapeNode.Get() == nullptr) return;
    const cGZRect *viewRect = GetViewRect();
    float w = mBoundSize[0];
    const float h = mBoundSize[1];
    const float d = mBoundSize[2];
    const int32_t rectW = wrapint::Sub(viewRect->right, viewRect->left);
    const int32_t rectH = wrapint::Sub(viewRect->bottom, viewRect->top);
    const float aspect = static_cast<float>(rectW) / static_cast<float>(rectH);
    if (aspect > w / d) w = aspect * d;

    const float halfTan = static_cast<float>(std::tan(static_cast<double>(GetViewer()->GetEntry(0)->mFov * 0.5f)));
    float dist = w / (halfTan + halfTan);
    if (kMinViewDist > dist) dist = kMinViewDist;

    nGZSceneGraph::cRigidTransform placement = GetViewer()->GetEntry(0)->mPlacement;
    float offset[3] = {-0.0f, -(h * 0.5f + dist), -0.0f};
    simgeom::RotateByQuaternion(offset, placement.Rotation());
    placement.mValues[0] = offset[0];
    placement.mValues[1] = offset[1];
    placement.mValues[2] = offset[2];
    GetViewer()->SetEntryPlacement(0, &placement);

    nGZSceneGraph::cViewerTargetSize targetSize{};
    GetViewer()->GetTargetSize(&targetSize);
    const float targetW = Uint32ToFloat(targetSize.mWidth);
    const float targetH = Uint32ToFloat(targetSize.mHeight);
    GetViewer()->SetViewport(0, static_cast<float>(viewRect->left) / targetW,
                             static_cast<float>(viewRect->top) / targetH,
                             static_cast<float>(rectW) / targetW, static_cast<float>(rectH) / targetH);
    // 0xa0ddaa88 in .rdata is 0x3ff3333340000000 == double(1.2f) (exact).
    GetViewer()->SetNearFar(0, dist * 0.8f,
                            static_cast<float>((static_cast<double>(h) * 0.5 + static_cast<double>(dist)) *
                                               static_cast<double>(1.2f)));
}

// 0x5cc14e
void cTSWinSceneDBShape::FrameShapeZoom(float zoom, float tilt)
{
    if (mShapeNode.Get() == nullptr) return;
    const cGZRect *viewRect = GetViewRect();
    float w = mBoundSize[0];
    const float h = mBoundSize[1];
    const float d = mBoundSize[2];
    const int32_t rectW = wrapint::Sub(viewRect->right, viewRect->left);
    const int32_t rectH = wrapint::Sub(viewRect->bottom, viewRect->top);
    const float aspect = static_cast<float>(rectW) / static_cast<float>(rectH);
    if (aspect > w / d) w = aspect * d;

    const float halfTan = static_cast<float>(std::tan(static_cast<double>(GetViewer()->GetEntry(0)->mFov * 0.5f)));
    float baseDist = w / (halfTan + halfTan);
    if (kMinViewDist > baseDist) baseDist = kMinViewDist;
    const float dist = h * 0.5f + baseDist;

    nGZSceneGraph::cRigidTransform placement = GetViewer()->GetEntry(0)->mPlacement;
    float offset[3] = {dist * 0.0f, -zoom * dist, (1.0f - zoom) * (tilt * 1.5f) * halfTan * dist};
    simgeom::RotateByQuaternion(offset, placement.Rotation());
    placement.mValues[0] = offset[0];
    placement.mValues[1] = offset[1];
    placement.mValues[2] = offset[2];
    GetViewer()->SetEntryPlacement(0, &placement);

    nGZSceneGraph::cViewerTargetSize targetSize{};
    GetViewer()->GetTargetSize(&targetSize);
    const float targetW = Uint32ToFloat(targetSize.mWidth);
    const float targetH = Uint32ToFloat(targetSize.mHeight);
    GetViewer()->SetViewport(0, static_cast<float>(viewRect->left) / targetW,
                             static_cast<float>(viewRect->top) / targetH,
                             static_cast<float>(rectW) / targetW, static_cast<float>(rectH) / targetH);
    // 0xa0ddaa90 in .rdata is 0x4003333340000000 == double(2.4f) (exact).
    GetViewer()->SetNearFar(0, baseDist * 0.2f,
                            static_cast<float>((static_cast<double>(h) * 0.5 + static_cast<double>(baseDist)) *
                                               static_cast<double>(2.4f)));
}

// 0x5cba57
bool cTSWinSceneDBShape::AddDirectionalLight(float intensity, const float *color, const float *direction,
                                             uint32_t outIid, void **outPtr)
{
    cRZAutoRefCount<nGZSceneGraph::cILightRefNode> lightRef;
    GZCOM()->GetClassObject(kLightRefNodeClassId, nGZSceneGraph::cILightRefNode::kIid, lightRef.AsPPVoid());
    lightRef->SetLightFlag(2);

    math::Quaternion rotation{};
    rotation.SetRotationBetween(kNegZAxis, direction);
    lightRef->SetRotation(&rotation.x);

    // ORIGINAL-BUG: 0x5cba57 creates cAmbientLight (0xc9c81b9b) instead of a directional light.
    cRZAutoRefCount<nGZSceneGraph::cIStandardLight> light;
    GZCOM()->GetClassObject(kAmbientLightClassId, nGZSceneGraph::cIStandardLight::kIid, light.AsPPVoid());
    light->SetColor(color);
    light->SetIntensity(intensity);
    light->Update();

    lightRef->SetLight(light.Get());
    GetScene()->AddChild(lightRef.Get());
    mLightNodes.insert(lightRef.Get());
    if (outPtr != nullptr) {
        if (!lightRef->QueryInterface(outIid, outPtr)) return false;
    }
    return true;
}

// 0x5cbd79
bool cTSWinSceneDBShape::AddDirectionalLightAngles(float intensity, const float *color, float azimuth, float elevation,
                                                   uint32_t outIid, void **outPtr)
{
    const float cosElev = static_cast<float>(std::cos(static_cast<double>(elevation)));
    const float direction[3] = {
        static_cast<float>(std::cos(static_cast<double>(azimuth))) * cosElev,
        static_cast<float>(std::sin(static_cast<double>(azimuth))) * cosElev,
        static_cast<float>(std::sin(static_cast<double>(elevation))),
    };
    return AddDirectionalLight(intensity, color, direction, outIid, outPtr);
}

// 0x5cb33f
bool cTSWinSceneDBShape::AddAmbientLight(float intensity, const float *color, uint32_t outIid, void **outPtr)
{
    cRZAutoRefCount<nGZSceneGraph::cILightRefNode> lightRef;
    GZCOM()->GetClassObject(kLightRefNodeClassId, nGZSceneGraph::cILightRefNode::kIid, lightRef.AsPPVoid());
    lightRef->SetLightFlag(2);

    cRZAutoRefCount<nGZSceneGraph::cIStandardLight> light;
    GZCOM()->GetClassObject(kAmbientLightClassId, nGZSceneGraph::cIStandardLight::kIid, light.AsPPVoid());
    light->SetColor(color);
    light->SetIntensity(intensity);
    light->Update();

    lightRef->SetLight(light.Get());
    GetScene()->AddChild(lightRef.Get());
    mLightNodes.insert(lightRef.Get());
    if (outPtr != nullptr) {
        if (!lightRef->QueryInterface(outIid, outPtr)) return false;
    }
    return true;
}

// 0x5cbe0e
void cTSWinSceneDBShape::CollectLightNodes(nGZSceneGraph::cICompositionTreeNode *node)
{
    if ((node->GetFlags() & kNodeFlagLightRef) != 0) {
        static_cast<nGZSceneGraph::cILightRefNode *>(node)->SetLightFlag(2);
        mLightNodes.insert(node);
    }
    const nGZSceneGraph::cChildRange children = node->GetChildren();
    for (nGZSceneGraph::cICompositionTreeNode *child = children.mBegin; child != children.mEnd;
         child = child->GetNextSibling()) {
        CollectLightNodes(child);
    }
}

// 0x5cbbf7
bool cTSWinSceneDBShape::LoadLighting(const char *name)
{
    auto *sgSys = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    auto *rigMgr = static_cast<nTSSG::cILightRigManager *>(sgSys->GetLightRigManager());
    rigMgr->LoadRig(name);
    rigMgr = static_cast<nTSSG::cILightRigManager *>(
        static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService())->GetLightRigManager());
    nGZSceneGraph::cICompositionTreeNode *rigRoot = rigMgr->GetRigRoot(name);
    if (rigRoot != nullptr) {
        cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> clone;
        rigRoot->Clone(1, nGZSceneGraph::cICompositionTreeNode::kIid, clone.AsPPVoid(), nullptr);
        if (clone.Get() != nullptr) {
            auto *lightingMgr = static_cast<nTSSG::cILightingManager *>(
                static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedSgSystem())->GetLightingManager());
            lightingMgr->LightSettings()->Apply(clone.Get());
            GetScene()->AddChild(clone.Get());
            CollectLightNodes(clone.Get());
        }
        return true;
    }

    const float keyColor[3] = {1.0f, 1.0f, 0.7f};       // 0x3f800000, 0x3f800000, 0x3f333333
    const float fillColor[3] = {0.65f, 0.65f, 1.0f};    // 0x3f266666, 0x3f266666, 0x3f800000
    const float ambientColor[3] = {0.9f, 0.9f, 1.0f};   // 0x3f666666, 0x3f666666, 0x3f800000
    if (!AddDirectionalLightAngles(1.44f, keyColor, 3.3859386f, -0.61086524f, 0, nullptr)) return false;
    if (!AddDirectionalLightAngles(1.44f, fillColor, 6.0737457f, -0.17453292f, 0, nullptr)) return false;
    if (!AddAmbientLight(0.24f, ambientColor, 0, nullptr)) return false;
    return true;
}

// 0x5cb47f
bool cTSWinSceneDBShape::InitAnimation(nGZSceneDBAnim::cIAnimTimer *timer)
{
    if (mAnimManager.Get() == nullptr) {
        GZCOM()->GetClassObject(kAnimManagerClassId, nGZSceneDBAnim::cIAnimManager::kIid, mAnimManager.AsPPVoid());
    }
    if (timer == nullptr) {
        GZCOM()->GetClassObject(kAnimTimerClassId, nGZSceneDBAnim::cIAnimTimer::kIid, mAnimTimer.AsPPVoid());
    } else {
        mAnimTimer.Assign(timer);
    }
    if (mAnimManager.Get() == nullptr) return false;

    if (mAnimTimer.Get() != nullptr) {
        mAnimTimer->Start();
        mAnimManager->SetTimer(mAnimTimer.Get());
    }
    if (mChoreoQueue.Get() == nullptr) {
        GZCOM()->GetClassObject(kChoreoQueueClassId, nGZSceneDBAnim::cIChoreoQueue::kIid, mChoreoQueue.AsPPVoid());
        if (mChoreoQueue.Get() != nullptr) {
            mChoreoQueue->SetSkipFlag(0xf);
            cRZAutoRefCount<nGZSceneDBAnim::cIChoreoHandler> handler;
            GZCOM()->GetClassObject(kChoreoHandlerAnimClassId, kChoreoHandlerIid, handler.AsPPVoid());
            if (handler.Get() != nullptr) mChoreoQueue->AddHandler(handler.Get());
            GZCOM()->GetClassObject(kChoreoHandlerEventClassId, kChoreoHandlerIid, handler.AsPPVoid());
            if (handler.Get() != nullptr) mChoreoQueue->AddHandler(handler.Get());
            mAnimManager->AddQueue(mChoreoQueue.Get());
            if (mShapeNode.Get() != nullptr) {
                mShapeNode->AddExtension(static_cast<nGZSceneGraph::cIExtension *>(mChoreoQueue.Get()));
            }
            mChoreoQueue->CollectIKTargets(false);
        }
    }
    return true;
}

// 0x5cb663
bool cTSWinSceneDBShape::PlayAnimation(const cIGZString *name, uint32_t loops, uint32_t a3, float speed)
{
    if (mShapeNode.Get() == nullptr || mChoreoQueue.Get() == nullptr || mAnimTimer.Get() == nullptr) return false;

    cRZAutoRefCount<nGZSceneDBAnim::cIAnimResource> anim;
    auto *sgSys = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    if (!sgSys->FindAnimation(name->ToChar(), anim.AsPPVoid(), 0)) return false;

    RZAutoRef instance{nullptr};
    nGZSceneGraph::cICompositionTreeNode *parent = mShapeNode->GetParent();
    const nGZSceneGraph::cRigidTransform localTransform = mShapeNode->GetLocalTransform();
    const int32_t startTick = mAnimTimer->GetTicks();
    const bool ok = nGZSceneGraph::AttachAnimation(&instance.mObject, mChoreoQueue.Get(), nullptr, nullptr, anim.Get(),
                                                   static_cast<int32_t>(kAnimNowSentinel), startTick, 0.0f, 1.0f, 3,
                                                   loops, speed, nullptr, 0, a3, 1.0f, 0.0f,
                                                   reinterpret_cast<const nGZCompGeom::RigidTransform3 *>(&localTransform),
                                                   parent, nullptr, 0, 1);
    if (instance.mObject != nullptr) instance.ReleaseVirtualBase();
    return ok;
}

// 0x5cce10
void cTSWinSceneDBShape::StopAnimations()
{
    if (mChoreoQueue.Get() != nullptr) mChoreoQueue->DeactivateAll();
}

// 0x5cceb5
void cTSWinSceneDBShape::SetAnimate(bool animate)
{
    mAnimate = animate;
}

// 0x5cbe90
void cTSWinSceneDBShape::UpdateAnimation()
{
    if (mAnimManager.Get() == nullptr) return;
    if (mAnimManager->Timer() != nullptr) mAnimManager->Timer()->Update();
    mAnimManager->Update(true, true);
}

// 0x5ccd27
void cTSWinSceneDBShape::ScaleLightIntensities(float scale)
{
    for (nGZSceneGraph::cICompositionTreeNode *node : mLightNodes) {
        auto *lightRef = static_cast<nGZSceneGraph::cILightRefNode *>(node);
        lightRef->DropLightCopy();
        nGZSceneGraph::cILight *light = lightRef->GetLight();
        if (light != nullptr) {
            nGZEvent::cFloatEvent event;
            lightRef->GetAttribute(reinterpret_cast<nGZEvent::cAttributeValue *>(&event),
                                   nTSSG::lightsetting::kIntensity, 0);
            event.mValue *= scale;
            lightRef->SetAttribute(nTSSG::lightsetting::kIntensity, 0,
                                   reinterpret_cast<const nGZEvent::cAttributeValue *>(&event));
        }
    }
}

// 0x5cce20
bool cTSWinSceneDBShape::RemoveNode(nGZSceneGraph::cICompositionTreeNode *node)
{
    nGZSceneGraph::cISceneNode *scene = GetScene();
    if (scene == nullptr || node == nullptr) return false;
    mLightNodes.erase(node);
    scene->RemoveChild(node);
    return true;
}

// 0x5cd27b
void cTSWinSceneDBShape::SetMargins(int32_t left, int32_t right, int32_t top, int32_t bottom)
{
    mMarginLeft = left;
    mMarginRight = right;
    mMarginTop = top;
    mMarginBottom = bottom;
}

// 0x5cc55e
void cTSWinSceneDBShape::SetRotationControl(bool allowX, bool allowY, float speedX, float speedY)
{
    mAllowRotateX = allowX;
    mAllowRotateY = allowY;
    mRotateSpeedX = speedX;
    mRotateSpeedY = speedY;
    SetFlag(kFlagNoRotate, (!allowX && !allowY) ? 1u : 0u);
}

// 0x5ccb71
void cTSWinSceneDBShape::RotateYaw(float delta)
{
    if (mRootNode.Get() == nullptr) return;
    const nGZSceneGraph::cRigidTransform local = mRootNode->GetLocalTransform();
    float angles[3];
    nGZCompGeom::QuaternionToEulerAngles(angles, local.Rotation());
    angles[2] += delta;
    float quat[4];
    mRootNode->SetRotation(nGZCompGeom::EulerAnglesToQuaternion(quat, angles));
}

// 0x5ccb0e
void cTSWinSceneDBShape::RotatePitch(float delta)
{
    if (mRootNode.Get() == nullptr) return;
    const nGZSceneGraph::cRigidTransform local = mRootNode->GetLocalTransform();
    float angles[3];
    nGZCompGeom::QuaternionToEulerAngles(angles, local.Rotation());
    angles[1] += delta;
    float quat[4];
    mRootNode->SetRotation(nGZCompGeom::EulerAnglesToQuaternion(quat, angles));
}

// 0x5cce79
void cTSWinSceneDBShape::ResetRotation()
{
    if (mRootNode.Get() == nullptr) return;
    const float zeroAngles[3] = {0.0f, 0.0f, 0.0f};
    float quat[4];
    mRootNode->SetRotation(nGZCompGeom::EulerAnglesToQuaternion(quat, zeroAngles));
}

// 0x5cc5b5
void cTSWinSceneDBShape::UpdateScaledViewport()
{
    auto *winMgr = static_cast<cIGZWinMgr *>(GetCachedServiceObjectD());
    auto *canvas = static_cast<nGZGraphic4::cIGZCanvas *>(winMgr->GetCanvas());
    nGZGraphic4::cGZCanvasRect canvasRect{};
    canvas->GetClientRect(&canvasRect);
    const float scale = winMgr->GetUIScale(&canvasRect.mLeft);
    // Preserve original `comiss 1.0f, scale; jae return` NaN polarity (falls through on NaN).
    if (1.0f >= scale) return;

    nGZSceneGraph::cViewerTargetSize targetSize{};
    const float targetW = Uint32ToFloat(mViewer->GetTargetSize(&targetSize)->mWidth);
    const float targetH = Uint32ToFloat(mViewer->GetTargetSize(&targetSize)->mHeight);
    int32_t rect[4] = {mScreenArea[0], mScreenArea[1], mScreenArea[2], mScreenArea[3]};
    winMgr->ScaleRectUp(rect);
    mViewer->SetViewport(0, static_cast<float>(rect[0]) / targetW, static_cast<float>(rect[1]) / targetH,
                         static_cast<float>(wrapint::Sub(rect[2], rect[0])) / targetW,
                         static_cast<float>(wrapint::Sub(rect[3], rect[1])) / targetH);
}

// 0x5cb801
int32_t cTSWinSceneDBShape::PlayAnimationBlend(const cIGZString *name, int32_t startOffset, uint32_t a3, int32_t loops,
                                               float blendParam)
{
    if (mShapeNode.Get() == nullptr || mChoreoQueue.Get() == nullptr || mAnimTimer.Get() == nullptr) return -1;

    cRZAutoRefCount<nGZSceneDBAnim::cIAnimResource> anim;
    auto *sgSys = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    if (!sgSys->FindAnimation(name->ToChar(), anim.AsPPVoid(), 0)) return -1;

    RZAutoRef blend{nullptr};
    nGZSceneGraph::MakeAnimationBlend(&blend.mObject, anim.Get(), 1.0f, loops, 0.0f, 1.0f, 0, kDefaultBlendTime,
                                      kDefaultBlendTime, 0.0f, blendParam, kDefaultBlendTail);

    RZAutoRef instance{nullptr};
    nGZSceneGraph::cICompositionTreeNode *parent = mShapeNode->GetParent();
    const nGZSceneGraph::cRigidTransform localTransform = mShapeNode->GetLocalTransform();
    const int32_t startTick = wrapint::Add(mAnimTimer->GetTicks(), startOffset);
    const bool ok = nGZSceneGraph::AttachAnimation(
        &instance.mObject, mChoreoQueue.Get(), nullptr, nullptr, anim.Get(), static_cast<int32_t>(kAnimNowSentinel),
        startTick, 0.0f, 1.0f, 5, a3, 0.0f, blend.mObject, 0, static_cast<uint32_t>(loops), 1.0f, 0.0f,
        reinterpret_cast<const nGZCompGeom::RigidTransform3 *>(&localTransform), parent, nullptr, 0, 1);
    const int32_t endTick = ok ? static_cast<int32_t>(anim->Word0AsFloat() + static_cast<float>(startOffset)) : -1;
    if (instance.mObject != nullptr) instance.ReleaseVirtualBase();
    if (blend.mObject != nullptr) blend.ReleaseVirtualBase();
    return endTick;
}

// 0x5cd30b
void cTSWinSceneDBShape::SetScene(nGZSceneGraph::cISceneNode *scene)
{
    mScene.Assign(scene);
    mLightNodes.clear();
    GZCOM()->GetClassObject(kViewerRefNodeClassId, nGZSceneGraph::cViewerRefNodeImpl::kIid, mViewer.AsPPVoid());
    mScene->AddChild(mViewer.Get());
    mViewer->SetRenderType(0xb);
    mViewer->ResizeEntries(1);
}

// ---- cGZWin overrides (+4) ----

// 0x5ccbd4
bool cTSWinSceneDBShape::Activate()
{
    if (!cGZWin::Activate()) return false;

    cRZAutoRefCount<nGZSceneGraph::cISceneNode> scene;
    GZCOM()->GetClassObject(kSceneNodeClassId, nGZSceneGraph::cISceneNode::kIid, scene.AsPPVoid());
    SetScene(scene.Get());

    GZCOM()->GetClassObject(kTransformNodeClassId, nGZSceneGraph::cITransformNode::kIid, mRootNode.AsPPVoid());
    scene->AddChild(mRootNode.Get());

    GetViewer()->SetPerspective(0, mFov);
    nGZSceneGraph::cViewerClearInfo clear{};
    clear.mFlags = 0;
    clear.mColor[0] = 0.0f;
    clear.mColor[1] = 0.0f;
    clear.mColor[2] = 0.0f;
    clear.mColor[3] = 0.0f;
    clear.mDepth = 1.0f;
    clear.mStencil = 0;
    GetViewer()->SetClearInfo(&clear);

    cGZRect area;
    std::memcpy(&area, GetAreaPtr(), sizeof(area));
    SetArea(area.left, area.top, area.right, area.bottom);
    SetFlag(kFlagNoRotate, 1u);
    return true;
}

// 0x5cd3b0
bool cTSWinSceneDBShape::Teardown()
{
    mRootNode.Assign(nullptr);
    mShapeNode.Assign(nullptr);
    mScene.Assign(nullptr);
    mViewer.Assign(nullptr);
    mLightNodes.clear();

    if (mChoreoQueue.Get() != nullptr) mChoreoQueue->Stop(true);
    mChoreoQueue.Assign(nullptr);
    if (mAnimManager.Get() != nullptr) mAnimManager->Detach();
    mAnimManager.Assign(nullptr);
    mAnimTimer.Assign(nullptr);
    return cGZWin::Teardown();
}

// 0x5cca98
bool cTSWinSceneDBShape::Draw()
{
    mDrawContext->BeginBatch();
    if (mAnimate) UpdateAnimation();
    if (mViewer.Get() != nullptr) mViewer->Render();
    mDrawContext->EndBatch();
    return true;
}

// 0x5cc42b
void cTSWinSceneDBShape::UpdateScreenArea()
{
    cGZWin::UpdateScreenArea();
    LayOutView();
}

// 0x5ccec2
void cTSWinSceneDBShape::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    const cGZRect area{left, top, right, bottom};
    cGZRect current;
    std::memcpy(&current, GetAreaPtr(), sizeof(current));
    if (!(area == current)) cGZWin::SetArea(left, top, right, bottom);
    LayOutView();
}

void cTSWinSceneDBShape::LayOutView()
{
    const int32_t *screen = GetScreenAreaPtr();
    mViewRect.left = wrapint::Add(mMarginLeft, screen[0]);
    mViewRect.top = wrapint::Add(mMarginTop, screen[1]);
    mViewRect.right = wrapint::Sub(screen[2], mMarginRight);
    mViewRect.bottom = wrapint::Sub(screen[3], mMarginBottom);
    if (GetViewer() == nullptr) return;

    nGZSceneGraph::cViewerTargetSize size;
    GetViewer()->GetTargetSize(&size);
    const float width = float(size.mWidth);
    const float height = float(size.mHeight);
    const cGZRect *rect = GetViewRect();
    GetViewer()->SetViewport(0, float(rect->left) / width, float(rect->top) / height,
                             float(wrapint::Sub(rect->right, rect->left)) / width,
                             float(wrapint::Sub(rect->bottom, rect->top)) / height);
}

// 0x5cc7ee
bool cTSWinSceneDBShape::OnMouseDown(int32_t x, int32_t y, uint32_t /*flags*/)
{
    if (!mAllowRotateX && !mAllowRotateY) return false;
    mLastMouseX = x;
    mLastMouseY = y;
    SetCapture();
    ServiceQueryHolder winMgrHolder{};
    winMgrHolder.QueryWithIdsA();
    auto *winMgr = static_cast<cIGZWinMgr *>(winMgrHolder.mObject);
    static_cast<cIGZCursorManager *>(winMgr->GetCursorManager())->HideCursor();
    mDragging = true;
    winMgrHolder.ReleaseObject();
    return true;
}

// 0x5cc9e4
bool cTSWinSceneDBShape::OnMouseUp(int32_t /*x*/, int32_t /*y*/, uint32_t /*flags*/)
{
    if (HasCapture()) ReleaseCapture();
    if (!mAllowRotateX && !mAllowRotateY) return false;
    ServiceQueryHolder winMgrHolder{};
    winMgrHolder.QueryWithIdsA();
    auto *winMgr = static_cast<cIGZWinMgr *>(winMgrHolder.mObject);
    int32_t cx = wrapint::Add(mScreenArea[0], mScreenArea[2]) / 2;
    int32_t cy = wrapint::Add(mScreenArea[1], mScreenArea[3]) / 2;
    winMgr->ScaleUp(&cx, &cy);
    winMgr->SetCursorPos(cx, cy);
    static_cast<cIGZCursorManager *>(winMgr->GetCursorManager())->ShowCursor();
    mDragging = false;
    winMgrHolder.ReleaseObject();
    return true;
}

// 0x5cc94c
bool cTSWinSceneDBShape::OnMouseMove(int32_t x, int32_t y, uint32_t /*flags*/)
{
    if (!HasCapture()) return false;
    const int32_t dx = wrapint::Sub(x, mLastMouseX);
    const int32_t dy = wrapint::Sub(y, mLastMouseY);
    mLastMouseX = x;
    mLastMouseY = y;
    if (mDragging) {
        if (mAllowRotateX) RotateYaw(static_cast<float>(dx) * mRotateSpeedX);
        if (mAllowRotateY) RotatePitch(static_cast<float>(dy) * mRotateSpeedY);
    }
    return true;
}

// 0x5cc730
bool cTSWinSceneDBShape::OnCaptureChanged(ifaces::cIGZWin *oldCapture, ifaces::cIGZWin *newCapture)
{
    if (oldCapture == Self() && (mAllowRotateX || mAllowRotateY)) {
        ServiceQueryHolder winMgrHolder{};
        winMgrHolder.QueryWithIdsA();
        auto *winMgr = static_cast<cIGZWinMgr *>(winMgrHolder.mObject);
        int32_t cx = wrapint::Add(mScreenArea[0], mScreenArea[2]) / 2;
        int32_t cy = wrapint::Add(mScreenArea[1], mScreenArea[3]) / 2;
        winMgr->ScaleUp(&cx, &cy);
        winMgr->SetCursorPos(cx, cy);
        static_cast<cIGZCursorManager *>(winMgr->GetCursorManager())->ShowCursor();
        mDragging = false;
        winMgrHolder.ReleaseObject();
        return true;
    }
    return cGZWin::OnCaptureChanged(oldCapture, newCapture);
}

// 0x5cc866
bool cTSWinSceneDBShape::OnMouseEnter(uint32_t flags)
{
    if (mAllowRotateX || mAllowRotateY) {
        ServiceQueryHolder winMgrHolder{};
        winMgrHolder.QueryWithIdsA();
        auto *winMgr = static_cast<cIGZWinMgr *>(winMgrHolder.mObject);
        auto *cursorMgr = static_cast<cIGZCursorManager *>(winMgr->GetCursorManager());
        SetCursor(cursorMgr->GetCursor(0x1b), true);
        winMgrHolder.ReleaseObject();
    }
    return cGZWin::OnMouseEnter(flags);
}

// 0x5cc8d9
bool cTSWinSceneDBShape::OnMouseExit(uint32_t flags)
{
    if (mAllowRotateX || mAllowRotateY) {
        ServiceQueryHolder winMgrHolder{};
        winMgrHolder.QueryWithIdsA();
        auto *winMgr = static_cast<cIGZWinMgr *>(winMgrHolder.mObject);
        auto *cursorMgr = static_cast<cIGZCursorManager *>(winMgr->GetCursorManager());
        SetCursor(cursorMgr->GetCursor(cRZCursorManager::kArrow), true);
        winMgrHolder.ReleaseObject();
    }
    return cGZWin::OnMouseExit(flags);
}
