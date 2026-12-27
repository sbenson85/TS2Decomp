// nTSSG::cPoolManager (lane 261207h): see the header.
#include "sg/cPoolManager.h"
#include "compgeom/ConvexShapes.h" // ConvexBox
#include "compgeom/Frames.h"
#include "compgeom/Matrix4.h"
#include "compgeom/Rigid.h" // Dot87
#include "compgeom/SeparatingAxes.h" // FramePlacement
#include "game/vtable.h"
#include "gz/GraphicServices.h" // GetCurrentDeviceEnum
#include "gz/cDeviceEnum.h"
#include "gz/cGZAny.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/cIGZFrameWork.h"
#include "misc/Quaternion.h"
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "rz/StaticGetters.h"    // GZCOM
#include "sg/DetailObject.h"
#include "sg/RoofFaces.h"           // GetCachedSgSystem
#include "sg/SGLightingReceivers.h" // cITSSGSystemManagers, cISceneManagerScene
#include "sg/SGUtilities.h"         // SetFlagInTree, SetLayersByFlag
#include "sg/SgSystemService.h"     // GetCachedStateService, GetCachedSceneManager
#include "sg/cGeometryNode.h"
#include "sg/cIDisplayList.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cLightingManager.h" // cLightVector
#include "sg/cPoolGeometryNode.h"
#include "sg/cRenderGroupNameIterator.h"
#include "sg/cRenderTargetTexture.h"
#include "sg/cRenderableNodeImpl.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cViewerRefNodeImpl.h" // cViewerRefEntry
#include "world/WorldService.h"    // CachedWorldDB
#include "world/cWorldDB.h"

#include <bit>
#include <cmath>
#include <new>

namespace nTSSG {

static_assert(sizeof(cPoolManager) == cPoolManager::kSize, "manager size");
static_assert(offsetof(cPoolManager, mMessageIds) == 0x10, "mMessageIds");
static_assert(offsetof(cPoolManager, mCausticsTarget) == 0x18, "mCausticsTarget");
static_assert(offsetof(cPoolManager, mCausticsViewer) == 0x20, "mCausticsViewer");
static_assert(offsetof(cPoolManager, mShapeRef) == 0x30, "mShapeRef");
static_assert(offsetof(cPoolManager, mShape) == 0x3c, "mShape");
static_assert(offsetof(cPoolManager, mDirty) == 0x40, "mDirty");

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIRenderTargetTexture;
using nGZSceneGraph::cViewerClearInfo;

namespace {

constexpr uint32_t kGZUnknownIid = 1;
constexpr uint32_t kFilterIid = 0x8a67504e; // cIVisibilityQueryFilter
constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr uint32_t kGeometryNodeIid = 0x5ba38381;
constexpr uint32_t kCausticsViewerClass = 0xdca76dbb;
constexpr uint32_t kViewerRefNodeIid = 0x5ca76db6;
constexpr uint32_t kReflectionViewerClass = 0x0c152b8e;
constexpr uint32_t kReflectionViewerIid = 0x0c152b84;
constexpr uint32_t kSettingsId = 0x0ac1887e, kSettingsIid = 0x4bb0d269; // the property manager
constexpr const char *kCausticsTile = "causticsTile";
constexpr const char *kCausticsTargetName = "poolRenderTarget";
constexpr int kCausticsTileSize = 64, kCausticsTargetSize = 1024; // texels, square
constexpr int kNodeFlag = 0x19; // set through the shape ref node's tree
constexpr float kShapeHeight = 2.75f; // a pool's depth: the node sits on the foundation
constexpr float kAxisZ[3] = {0.0f, 0.0f, 1.0f};
constexpr float kAxisX[3] = {1.0f, 0.0f, 0.0f};

// cLightingManager's slot 30 (cLightingManager::NegatedDirection). That class declares its slots as plain methods,
// so the virtual call goes through this face.
struct cISunDirection : vtable_detail::Pad<30> {
    virtual cLightVector NegatedDirection() = 0;
};
// The wall manager's slot 31: the box of the walls of `level` (-1: all).
struct cIWallBounds : vtable_detail::Pad<31> {
    virtual bool GetBounds(int32_t level, nGZCompGeom::BoundBox *out) = 0;
};
struct cITSSGSystemWalls : vtable_detail::Pad<34> {
    virtual cIWallBounds *GetWallManager() = 0; // 34
};

cLightVector SunDirection()
{
    cLightingManager *const lighting =
        static_cast<cITSSGSystemManagers *>(GetCachedSgSystem())->GetLightingManager();
    return reinterpret_cast<cISunDirection *>(lighting)->NegatedDirection();
}

cISceneManager *SceneManager()
{
    return static_cast<cISceneManager *>(GetCachedSceneManager());
}

// A new render target in *out.
void NewRenderTarget(cRZAutoRefCount<cIRenderTargetTexture> &out)
{
    GZCOM()->GetClassObject(nGZSceneGraph::cRenderTargetTexture::kDirectorClassId, cIRenderTargetTexture::kIid,
                            out.AsPPVoid());
}

bool GetBoolSetting(cIGZPropertySetString *settings, const char *name)
{
    gz::AnyBoolean value(0);
    const GZServiceString key(name);
    settings->GetPropertyValue(&key, static_cast<cIGZAny *>(&value));
    return value.mValue != 0;
}

// The rotation by `angle` about `axis`.
math::Quaternion AxisRotation(const float *axis, float angle)
{
    const float inverse = 1.0f / static_cast<float>(std::sqrt(
                                     static_cast<double>(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2])));
    const float half = angle * 0.5f;
    const float s = static_cast<float>(std::sin(static_cast<double>(half)));
    math::Quaternion q;
    q.x = (inverse * axis[0]) * s;
    q.y = (inverse * axis[1]) * s;
    q.z = (inverse * axis[2]) * s;
    q.w = static_cast<float>(std::cos(static_cast<double>(half)));
    return q;
}

// The original's "is this float within 32 steps of zero".
bool NearZero(float value)
{
    const int32_t bits = std::bit_cast<int32_t>(value);
    const uint32_t sign = static_cast<uint32_t>(bits) >> 31;
    const int32_t ordered =
        (bits ^ static_cast<int32_t>(static_cast<uint32_t>(-static_cast<int32_t>(sign)) >> 1)) +
        static_cast<int32_t>(sign);
    return (ordered >> 5) == (ordered >> 31);
}

} // namespace

bool cViewersVisibilityQueryFilter::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false; // the original writes through it
    if (iid == kFilterIid) {
        *out = static_cast<nGZSceneGraph::cIVisibilityQueryFilter *>(this);
        AddRef();
    }
    // ORIGINAL-BUG: 0x263950 goes on to the base, which knows only iid 1: the filter asked for by its own id is
    // handed out and counted, but the answer is false.
    return cRZUnknown::QueryInterface(iid, out);
}

bool cViewersVisibilityQueryFilter::Accept(nGZSceneGraph::cIBoundedNode *node, void *)
{
    return ((node->GetFlags() >> 8) & 1) == 0;
}

bool cReflectionViewerVisibilityQueryFilter::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false; // the original writes through it
    if (iid == kFilterIid) {
        *out = static_cast<nGZSceneGraph::cIVisibilityQueryFilter *>(this);
        AddRef();
    }
    // ORIGINAL-BUG: 0x263950 goes on to the base, which knows only iid 1: the filter asked for by its own id is
    // handed out and counted, but the answer is false.
    return cRZUnknown::QueryInterface(iid, out);
}

bool cReflectionViewerVisibilityQueryFilter::Accept(nGZSceneGraph::cIBoundedNode *node, void *)
{
    if (node->GetFlags() & 0x7440100) return false;
    cRZAutoRefCount<nGZSceneGraph::cIRenderableNode> renderable;
    if (node->QueryInterface(nGZSceneGraph::cRenderableNodeImpl::kIid, renderable.AsPPVoid())) {
        uint32_t layers[2];
        renderable->GetLayerState(layers);
        if (mMask & layers[0]) return false;
    }
    return true;
}

cPoolManager::cPoolManager()
{
    mMessageIds.insert(kDisturbMessage);
}

cPoolManager::~cPoolManager() noexcept
{
    mShape = nullptr;
    mGeometry = nullptr;
    mNode = nullptr;
    mShapeRef = nullptr;
    mUnidentified2c = nullptr;
    mUnidentified28 = nullptr;
    mReflectionViewer = nullptr;
    mCausticsViewer = nullptr;
}

cPoolManager *__cdecl cPoolManager::Create() { return new cPoolManager; }

uint32_t __cdecl cPoolManager::DirectorClassId() { return kClassId; }

bool cPoolManager::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == kGZUnknownIid || iid == cIPoolManager::kIid) {
        *out = static_cast<cIPoolManager *>(this);
    } else if (iid == kMessageTargetIid) {
        *out = static_cast<cIGZMessageTarget2 *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cPoolManager::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

bool cPoolManager::Init()
{
    if (mInitialised) return false;
    mInitialised = true;
    mMessageIds.AddNotifications(this, nullptr);

    if (!nGZSceneGraph::TextureManager()->Has(kCausticsTile)) {
        cRZAutoRefCount<cIRenderTargetTexture> target;
        NewRenderTarget(target);
        const float clear[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        target->Create(kCausticsTileSize, kCausticsTileSize, 0x10, 0, 0, 1, clear, 1);
        nGZSceneGraph::TextureManager()->Add(target.Get(), kCausticsTile, 6);
    }

    mCausticsEnabled = static_cast<nGZGraphic4::cIDeviceEnum *>(nGZGraphic4::GetCurrentDeviceEnum())->GetLimit(8) > 1;

    cRZAutoRefCount<cIGZPropertySetString> settings;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kSettingsId, kSettingsIid, settings.AsPPVoid());
    const bool useShaders = GetBoolSetting(settings.Get(), "useShaders");
    const bool caustics = GetBoolSetting(settings.Get(), "causticsEnabled");

    mCausticsEnabled = mCausticsEnabled && useShaders && caustics;
    if (mCausticsEnabled && !nGZSceneGraph::TextureManager()->Has(kCausticsTargetName)) {
        cRZAutoRefCount<cIRenderTargetTexture> target;
        NewRenderTarget(target);
        target->CreateSimple(kCausticsTargetSize, kCausticsTargetSize, 0x20);
        nGZSceneGraph::TextureManager()->Add(target.Get(), kCausticsTargetName, 6);
        const nGZSceneGraph::cTextureHandle handle(kCausticsTargetName);
        mCausticsTarget = handle;
    }
    return true;
}

bool cPoolManager::Shutdown()
{
    if (!mInitialised) return false;
    mInitialised = false;
    mMessageIds.RemoveNotifications(this, nullptr);
    mShapeRef = nullptr;
    mReflectionViewer = nullptr;
    mCausticsViewer = nullptr;
    return true;
}

void cPoolManager::Update(float seconds)
{
    if (worldsvc::CachedWorldDB()->GetMinLevel() > -1) return;
    if (mDirty) {
        mDirty = false;
        BuildScene();
        if (mCausticsEnabled && mCausticsViewer) UpdateViewers();
    }
    if (mShapeRef && mNode) {
        mNode->Update(seconds);
        if (mCausticsEnabled) {
            if (!mCausticsViewer) CreateCausticsViewer();
            RenderCaustics();
        }
    }
}

void cPoolManager::Clear()
{
    if (cISceneManager *const manager = SceneManager()) {
        if (cICompositionTreeNode *const scene = manager->GetScene()) {
            if (mShapeRef && mShapeRef->GetParent() == scene) scene->RemoveChild(mShapeRef.Get());
            if (mReflectionViewer && mReflectionViewer->GetParent() == scene) scene->RemoveChild(mReflectionViewer.Get());
            if (mCausticsViewer && mCausticsViewer->GetParent() == scene) scene->RemoveChild(mCausticsViewer.Get());
        }
    }
    mShapeRef = nullptr;
    mReflectionViewer = nullptr;
    mUnidentified28 = nullptr;
    mCausticsViewer = nullptr;
}

void cPoolManager::MarkDirty()
{
    mDirty = true;
    if (mNode) mNode->MarkDirty();
}

void cPoolManager::BuildScene()
{
    if (!mShapeRef) {
        cICompositionTreeNode *const scene = SceneManager()->GetScene();
        cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> shapeRef;
        GZCOM()->GetClassObject(kShapeRefNodeClass, nGZSceneGraph::cIShapeRefNode::kIid, shapeRef.AsPPVoid());
        cRZAutoRefCount<nGZSceneGraph::cIShape> shape;
        GZCOM()->GetClassObject(nGZSceneGraph::cShape::kClassId, nGZSceneGraph::cIShape::kIid, shape.AsPPVoid());
        shapeRef->AddShape(shape.Get());
        nGZSceneGraph::SetFlagInTree(shapeRef.Get(), kNodeFlag, 1);
        nGZSceneGraph::SetLayersByFlag(shapeRef.Get(), 5, "GroundNoCanvas", nullptr, -1);
        const float translation[3] = {0.0f, 0.0f, kShapeHeight};
        shapeRef->SetTranslation(translation);
        SceneManager()->AddChildNode(scene, shapeRef.Get());
        mShapeRef = shapeRef;

        GZCOM()->GetClassObject(cPoolGeometryNode::kTypeId, cIPoolGeometryNode::kIid, mNode.AsPPVoid());
        mNode->QueryInterface(kGeometryNodeIid, mGeometry.AsPPVoid());
        shape->AddPart(mGeometry.Get(), 0);
        mShape = shape;
    }
    if (mNode) {
        mNode->Load();
        mShape->BindMaterial("poolwater-1", "poolwater-1");
        mShape->BindMaterial("poolWaterLayer-0", "poolWaterLayer-0");
        mShape->BindMaterial("poolWaterLayer-1", "poolWaterLayer-1");
        mShape->BindMaterial("poolWaterLayer-2", "poolWaterLayer-2");
        mShape->BindMaterial("poolWaterLayer-3", "poolWaterLayer-3");
    }
}

void cPoolManager::CreateCausticsViewer()
{
    GZCOM()->GetClassObject(kCausticsViewerClass, kViewerRefNodeIid, mCausticsViewer.AsPPVoid());
    nGZSceneGraph::cIViewerRefNode *const viewer = mCausticsViewer.Get();
    viewer->ResizeEntries(1);
    viewer->SetRenderType(6);
    viewer->SetTexture(mCausticsTarget.mId);
    // The viewer counts the filter it is given and owns it from there.
    viewer->SetVisibilityFilter(static_cast<nGZSceneGraph::cIVisibilityQueryFilter *>(new cViewersVisibilityQueryFilter));

    cRZAutoRefCount<cIRenderTargetTexture> target;
    if (cIGZUnknown *const texture = mCausticsTarget.Get())
        texture->QueryInterface(cIRenderTargetTexture::kIid, target.AsPPVoid());
    if (target && target->IsCreated()) {
        viewer->SetViewport(0, 0.0f, 0.0f, 1.0f, 1.0f);
        viewer->SetFixedAspect(0, 1);
        viewer->SetPixelAspect(0, 1.0f);
        cViewerClearInfo info;
        info.mColor[0] = 1.0f; // preset: GetClearInfo may leave it
        info.mColor[1] = info.mColor[2] = info.mColor[3] = 0.0f;
        viewer->GetClearInfo(&info);
        info.mColor[0] = info.mColor[1] = info.mColor[2] = info.mColor[3] = 1.0f;
        info.mDepth = 1.0f;
        info.mStencil = 0;
        viewer->SetClearInfo(&info);
        UpdateViewers();
        viewer->RemoveLayerBits(0xffffffff);
        viewer->AddLayer("ShadowMap");
        viewer->SetLayerTag(0);
        viewer->SetLayerTagMatch(0);
    }
}

void cPoolManager::RenderCaustics()
{
    void *const manager = static_cast<cITSSGSystemSceneManager *>(GetCachedSgSystem())->GetSceneManager();
    cICompositionTreeNode *const scene = static_cast<cISceneManagerScene *>(manager)->GetScene();
    cIRenderTargetTexture *const target = static_cast<cIRenderTargetTexture *>(mCausticsViewer->GetHandleTexture());
    cViewerClearInfo info;
    info.mColor[0] = 1.0f; // preset: GetClearInfo may leave it
    info.mColor[1] = info.mColor[2] = info.mColor[3] = 0.0f;
    mCausticsViewer->GetClearInfo(&info);
    if (target) target->Clear(nullptr, info.mColor, info.mDepth, info.mStencil);
    scene->AddChild(mCausticsViewer.Get());
    mCausticsViewer->Render();
    if (mMatrixPending) {
        float projection[16];
        const nGZSceneGraph::cViewerRefEntry *const entry = mCausticsViewer->GetEntry(0);
        for (int i = 0; i < 16; ++i) projection[i] = entry->mProjection[i];

        nGZSceneGraph::cRigidTransform storage;
        const nGZSceneGraph::cRigidTransform *const view = mCausticsViewer->GetView(&storage, 0);
        nGZCompGeom::FramePlacement placement;
        placement.mFlags = 1;
        placement.mOffset[0] = view->Translation()[0];
        placement.mOffset[1] = view->Translation()[1];
        placement.mOffset[2] = view->Translation()[2];
        static_cast<nGZCompGeom::FrameMath &>(static_cast<AffineTransform3 &>(placement))
            .SetRotation(view->Rotation());
        placement.Invert();
        float toView[16];
        static_cast<nGZCompGeom::FrameMath &>(static_cast<AffineTransform3 &>(placement)).ToMatrix4(toView);
        float matrix[16];
        nGZCompGeom::Matrix4Multiply(matrix, toView, projection);

        static_cast<nGZSceneGraph::cIDisplayList *>(nGZSceneGraph::GetDetailObject())->SetMatrix(matrix);
        const cLightVector sun = SunDirection();
        const float negated[3] = {-sun.x, -sun.y, -sun.z};
        static_cast<nGZSceneGraph::cIDisplayList *>(nGZSceneGraph::GetDetailObject())->SetVector140(negated);
        mMatrixPending = false;
    }
    scene->RemoveChild(mCausticsViewer.Get());
}

void cPoolManager::UpdateViewers()
{
    if (!mCausticsViewer) return;
    const cLightVector sun = SunDirection();
    float x = -sun.x, y = -sun.y, z = -sun.z;
    const float length = static_cast<float>(std::sqrt(static_cast<double>(y * y + x * x + z * z)));
    if (length > 0.0f) {
        x /= length;
        y /= length;
        z /= length;
    }
    const math::Quaternion yaw = AxisRotation(
        kAxisZ, static_cast<float>(std::atan2(static_cast<double>(x), static_cast<double>(-y))));
    math::Quaternion rotation = AxisRotation(kAxisX, static_cast<float>(std::asin(static_cast<double>(-z))));
    rotation.PreMultiplyNormalised(&yaw);
    mCausticsViewer->SetRotation(&rotation.x);

    cIWallBounds *const walls = static_cast<cITSSGSystemWalls *>(GetCachedStateService())->GetWallManager();
    nGZCompGeom::ConvexBox box;
    if (!walls->GetBounds(-1, &box)) return;
    if (box.min.x > box.max.x || box.min.y > box.max.y || box.min.z > box.max.z) return;
    const float ground = box.min.z;
    box.min.x -= 2.0f;
    box.min.y -= 2.0f;
    box.max.x += 2.0f;
    box.max.y += 2.0f;
    box.max.z += 6.0f;

    const nGZSceneGraph::cRigidTransform local = mCausticsViewer->GetLocalTransform();
    nGZCompGeom::RigidTransform3 inverse = std::bit_cast<nGZCompGeom::RigidTransform3>(local);
    inverse.Invert();
    box.TransformRigid(&inverse);
    mCausticsViewer->SetOrtho(0, box.min.x, box.max.x, box.min.z, box.max.z, box.min.y, box.max.y);
    mCausticsViewer->SetPixelAspect(0, (box.max.y - box.min.y) / (box.max.x - box.min.x));
    mMatrixPending = true;
    UpdateReflectionViewer(ground);
}

void cPoolManager::UpdateReflectionViewer(float height)
{
    if (!mReflectionViewer && !NearZero(height)) {
        GZCOM()->GetClassObject(kReflectionViewerClass, kReflectionViewerIid, mReflectionViewer.AsPPVoid());
        mReflectionViewer->SetBoundFlag(true);
        mReflectionViewer->SetRenderType(7);
        mReflectionViewer->RemoveLayer("ShadowMap");
        uint32_t unused[2];
        mReflectionViewer->GetLayerState(unused); // asked as the original does; the answer is not read
        mReflectionViewer->SetLayerTag(0);
        mReflectionViewer->SetLayerTagMatch(0);
        const uint32_t hidden = 1u << nGZSceneGraph::RenderGroupRegistry()->BitOfName("InvisInReflections");
        // The viewer owns this filter too.
        mReflectionViewer->SetVisibilityFilter(
            static_cast<nGZSceneGraph::cIVisibilityQueryFilter *>(new cReflectionViewerVisibilityQueryFilter(hidden)));
        cICompositionTreeNode *const scene = SceneManager()->GetScene();
        SceneManager()->AddChildNode(scene, mReflectionViewer.Get());
    }
    if (mReflectionViewer) {
        const float point[3] = {0.0f, 0.0f, height};
        const float plane[4] = {kAxisZ[0], kAxisZ[1], kAxisZ[2], -static_cast<float>(nGZCompGeom::Dot87(kAxisZ, point))};
        mReflectionViewer->SetBoundAndPlane(mShapeRef.Get(), plane, 5);
    }
}

bool cPoolManager::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> data;
    static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, data.AsPPVoid());
    if (!data || data->GetType() != kDisturbMessage) return false;
    const float x = static_cast<float>(static_cast<double>(data->GetData1()) / 100.0);
    const float y = static_cast<float>(static_cast<double>(data->GetData2()) / 100.0);
    const float amount = static_cast<float>(static_cast<double>(static_cast<int32_t>(data->GetData3())) / 100.0);
    const float level = static_cast<float>(static_cast<double>(static_cast<int32_t>(data->GetData4())) / 100.0);
    if (mShapeRef && mNode) {
        // The level rounded up: the original's add-a-constant rounding of level + 0.5, one less for a whole number
        // that went to the one above.
        int32_t nearest = std::bit_cast<int32_t>((level + 0.5f) + 12582912.0f) - 0x4b400000;
        if (static_cast<float>(nearest - 1) == level) nearest -= 1;
        mNode->Disturb(x, y, amount, nearest);
    }
    return false;
}

cPoolManager *__fastcall cPoolManagerAdapters::Construct(void *memory, void *) { return ::new (memory) cPoolManager; }

} // namespace nTSSG
