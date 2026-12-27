// The factories that draw one model: a lot or catalogue object (cTSUIThumbnailFactoryObject), a neighbourhood decoration
// (cTSUIThumbnailFactoryCANHObjects); and the context that says what to draw (cTSUIThumbnailFactoryContext).
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "ifaces/GscObjectTable.h"
#include "misc/Quaternion.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZIniFile.h" // rzini::TrimTrailing
#include "sg/SGUtilities.h"
#include "sg/cLightRefNode.h"
#include "sg/cShapeRefNode.h"
#include "sg/cUserLight.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSObject.h"
#include "ts/cTSSimSystem.h"
#include "ui/cTSUIThumbnailFactoryObjPhoto.h"
#include "ui/cTSUIThumbnailFactoryObjPhotoInternal.h"

#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactoryObject_vftable=??_7cTSUIThumbnailFactoryObject@@6BcGZPersistResourceFactory@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactoryObject_factory_vftable=??_7cTSUIThumbnailFactoryObject@@6BcITSUIThumbnailFactory@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactoryCANHObjects_vftable=??_7cTSUIThumbnailFactoryCANHObjects@@6BcGZPersistResourceFactory@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactoryCANHObjects_factory_vftable=??_7cTSUIThumbnailFactoryCANHObjects@@6BcITSUIThumbnailFactory@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactoryContext_vftable=??_7cTSUIThumbnailFactoryContext@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactoryContext_context_vftable=??_7cTSUIThumbnailFactoryContext@@6BcITSUIThumbnailFactoryContext@@@")

extern "C" const OwnedVTable ts2_cTSUIThumbnailFactoryObject_vftable;
extern "C" const OwnedVTable ts2_cTSUIThumbnailFactoryObject_factory_vftable;
extern "C" const OwnedVTable ts2_cTSUIThumbnailFactoryCANHObjects_vftable;
extern "C" const OwnedVTable ts2_cTSUIThumbnailFactoryCANHObjects_factory_vftable;
extern "C" const OwnedVTable ts2_cTSUIThumbnailFactoryContext_vftable;
extern "C" const OwnedVTable ts2_cTSUIThumbnailFactoryContext_context_vftable;

using math::Quaternion;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cILightRefNode;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cITransformNode;
using nGZSceneGraph::cRigidTransform;
using nGZSceneGraph::FindNodeByName;
using nTSSG::cIObject;
using nTSSG::cIPlaceable;
using thumbfactory::CreateObject;
using thumbfactory::kSkipFlag;
using thumbfactory::SceneObjectRef;
using thumbfactory::StateService;

namespace {

constexpr uint32_t kLightRefNodeClassId = 0x253d2018;
constexpr uint32_t kPlaceableIid = 0x1d517d52; // nTSSG::cIPlaceable

constexpr char kObjectLightRig[] = "UIObjectThumbnails";
constexpr char kShapeColorLayer[] = "ShapeColor";
constexpr char kRootTranslationNode[] = "root_trans";
constexpr char kRootRotationNode[] = "root_rot";

// Object attributes.
constexpr uint32_t kDrawKindAttribute = 0x47;
constexpr uint16_t kDrawKindShapeColor = 4;
constexpr uint32_t kWallPlacementAttribute = 0x2a;
constexpr uint32_t kOnWallMask = 0x720;

constexpr char kHiddenShadowMaterial[] = "GUOBOFF";
constexpr uint8_t kShapeColorLightFlag = 2;

constexpr cRigidTransform kIdentity = {{0, 0, 0, 0, 0, 0, 1.0f}};

// The camera a model without a viewer of its own is seen by: from above and to one side.
constexpr double kHalfTilt = 0.2617993950843811; // about x: 30 degrees
constexpr double kHalfTurn = 1.3962633609771729; // about z: 160 degrees

void FrameFromCorner(cTSUIThumbnailFactorySceneBased &factory)
{
    const float xAxis[3] = {1.0f, 0.0f, 0.0f};
    const float zAxis[3] = {0.0f, 0.0f, 1.0f};
    const Quaternion tilt = Quaternion::FromAxisHalfAngle(xAxis, kHalfTilt);
    Quaternion rotation = Quaternion::FromAxisHalfAngle(zAxis, kHalfTurn);
    rotation.PreMultiplyNormalised(&tilt);
    factory.SetModelRotation(&rotation.x);
    factory.FrameModel();
}

// The node that turns an animated object's skeleton, or null.
cITransformNode *FindRootRotation(cICompositionTreeNode *model)
{
    cITransformNode *const translation = FindNodeByName(kRootTranslationNode, model, kSkipFlag);
    return translation ? FindNodeByName(kRootRotationNode, translation, kSkipFlag) : nullptr;
}

// Takes the shadows an object throws on the floor and the walls out of its model.
void HideShadows(cICompositionTreeNode *model, uint32_t wallPlacement)
{
    nGZSceneGraph::BindSubsetMaterial(model, kHiddenShadowMaterial,
                                      (wallPlacement & kOnWallMask) != 0 ? "groundshadow" : "southwallshadow");
    for (const char *const shadow : {"wallshadow", "northwallshadow", "eastwallshadow", "westwallshadow"})
        nGZSceneGraph::BindSubsetMaterial(model, kHiddenShadowMaterial, shadow);
}

// A neighbourhood decoration (cITSCatalog::FindExtra) as this file reads it: cITSProductNeighborhoodObject
// (ts/cTSNHoodOccupant.h), whose material face's slot 18 is not typed there.
class DecorationMaterialFace : public padslots::PadAfter<thumbfactory::NoSlots, 18> {
public:
    virtual const char *GetNameText() = 0; // 18: handed to FindModel, which does not read it
};
class DecorationProduct : public padslots::PadAfter<thumbfactory::NoSlots, 8>,
                          public virtual cIGZUnknown,
                          public virtual DecorationMaterialFace {
public:
    virtual const cIGZString *GetModelName() = 0; // 8
};

} // namespace

// ---- cTSUIThumbnailFactoryObject ----

const void *cTSUIThumbnailFactoryObject::OwnVTable() { return &ts2_cTSUIThumbnailFactoryObject_vftable; }
const void *cTSUIThumbnailFactoryObject::OwnFactoryVTable() { return &ts2_cTSUIThumbnailFactoryObject_factory_vftable; }

cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactoryObject::Create() { return new cTSUIThumbnailFactoryObject; }

cTSUIThumbnailFactoryObject::cTSUIThumbnailFactoryObject() {}

cTSUIThumbnailFactoryObject::~cTSUIThumbnailFactoryObject() noexcept {}

bool cTSUIThumbnailFactoryObject::AddSubject(uint32_t, uint32_t)
{
    mOldParent.Assign(nullptr);
    mBorrowed = false;
    if (!mContext) return false;
    cRZString modelName(*mContext->GetModelName());
    return mContext->GetScene() != nullptr ? ShowLotObject() : ShowNamedModel(modelName);
}

bool cTSUIThumbnailFactoryObject::ShowLotObject()
{
    const cRZAutoRefCount<cITSObject> shown(static_cast<cITSObject *>(mContext->GetScene()));
    LoadLightRig(kObjectLightRig);
    if (NeedsShapeColorLight(shown.Get())) AddShapeColorLight();

    SceneObjectRef<cIObject> model;
    if (!shown->QueryModelInterface(thumbfactory::kSceneObjectClassId, cIObject::kIid, model.AsPPVoid())) return false;
    mOldParent.Assign(model->GetParent());
    mOldTransform = model->GetLocalTransform();
    mBorrowed = true;
    mRootTurned = false;
    if (cITransformNode *const root = FindRootRotation(model.Get())) {
        mRootTurned = true;
        mOldRootTransform = root->GetLocalTransform();
        root->SetRotation(kIdentity.Rotation());
    }
    if (mOldParent)
        mOldParent->RemoveChild(model.Get());
    else
        nGZSceneGraph::SetBoundFlagInTree(model.Get(), 1, 0, 0, 0xffffffff, 0xffffffff);
    model->SetTransform(&kIdentity);
    PlaceModel(model.Get(), nullptr);

    cRZAutoRefCount<cIPlaceable> placeable;
    if (static_cast<cIEdithObjectAggregate *>(model.Get())->QueryInterface(kPlaceableIid, placeable.AsPPVoid())) {
        const float origin[3] = {};
        placeable->MoveTo(origin, 0.0f, 1);
    }
    model->Show();
    model->Update();
    model->SetTransform(&kIdentity);
    const cRZAutoRefCount<cICompositionTreeNode> child(model->GetFirstChild());
    if (!child || !LoadViewer(child.Get(), nullptr, nullptr)) FrameFromCorner(*this);
    return true;
}

bool cTSUIThumbnailFactoryObject::ShowNamedModel(cRZString &name)
{
    if (name.Strlen() == 0) return false;
    rzini::TrimTrailing(name);
    LoadLightRig(kObjectLightRig);
    cRZAutoRefCount<cIShapeRefNode> holder;
    if (!CreateObject(thumbfactory::kShapeRefNodeClassId, cIShapeRefNode::kIid, holder)) return false;
    cRZAutoRefCount<cICompositionTreeNode> model;
    const uint32_t group = mContext->GetModelGroup();
    StateService()->FindModel(name.ToChar(), &group, nullptr, cICompositionTreeNode::kIid, model.AsPPVoid(), nullptr);
    if (!model) return false;
    holder->AddChild(model.Get());
    SetModel(holder.Get(), nullptr);
    if (!LoadViewer(model.Get(), nullptr, nullptr)) FrameFromCorner(*this);

    // Where the object goes on a wall is an attribute only an instance has: one is made for the question, while the
    // simulation is told not to act on it.
    if (cITSObjectSelector *const selector = mContext->GetSelector()) {
        ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
        auto *const simulation = static_cast<cITSSimSystem *>(GetCachedSingletonC());
        if (simulation != nullptr) simulation->PushB0();
        if (objects != nullptr) {
            const int16_t id = objects->CreateObject(selector, 0, 0, 0);
            if (auto *const object = static_cast<cITSObject *>(objects->FindObject(id))) {
                HideShadows(model.Get(), object->GetAttribute(kWallPlacementAttribute));
                objects->DeleteObject(static_cast<uint16_t>(id));
            }
        }
        if (simulation != nullptr) simulation->PopB0();
    }
    ApplyContextMaterials();
    return true;
}

void cTSUIThumbnailFactoryObject::RemoveSubject(uint32_t, uint32_t)
{
    const cRZAutoRefCount<cICompositionTreeNode> model(mModel.Get());
    PlaceModel(nullptr, nullptr);
    if (mBorrowed && model) {
        SceneObjectRef<cIObject> object;
        model->QueryInterface(cIObject::kIid, object.AsPPVoid());
        if (mOldParent) {
            // PlaceModel took the model off the scene, so it has no parent here. (0x7325fc passes mModel, null by now.)
            if (model->GetParent() != nullptr) model->GetParent()->RemoveChild(mModel.Get());
            if (object) object->Hide();
            mOldParent->AddChild(model.Get());
            object->Show(); // ORIGINAL-BUG: 0x732627 asks without checking; a borrowed model always is a cIObject
            if (object) object->Update();
        } else if (object) {
            object->Hide();
        }
        // AddSubject borrowed a scene object, which is a transform node.
        static_cast<cITransformNode *>(model.Get())->SetTransform(&mOldTransform);
        if (mRootTurned) {
            if (cITransformNode *const root = FindRootRotation(model.Get())) root->SetTransform(&mOldRootTransform);
        }
    }
    mOldParent.Assign(nullptr);
    mBorrowed = false;
    mRootTurned = false;
}

__declspec(noinline) bool __cdecl cTSUIThumbnailFactoryObject::NeedsShapeColorLight(cITSObject *shown)
{
    if (shown == nullptr) return false;
    if (shown->GetAttribute(kDrawKindAttribute) == kDrawKindShapeColor) return true;
    const auto slotCount = static_cast<int32_t>(shown->GetSlotCount());
    for (int32_t slot = 0; slot < slotCount; ++slot) {
        auto *const held = As<cITSObject>(shown->GetSlotObject(slot));
        if (held != nullptr && held->GetAttribute(kDrawKindAttribute) == kDrawKindShapeColor) return true;
    }
    return false;
}

__declspec(noinline) void cTSUIThumbnailFactoryObject::AddShapeColorLight()
{
    cRZAutoRefCount<cILightRefNode> node;
    CreateObject(kLightRefNodeClassId, cILightRefNode::kIid, node);
    auto *const light = new nTSSG::cUserLight;
    light->SetKind(nTSSG::cUserLight::kDefaultKind);
    node->SetLight(light);
    node->RemoveLayerBits(0xffffffff);
    node->AddLayer(kShapeColorLayer);
    node->SetLightFlag(kShapeColorLightFlag);
    mScene->AddChild(node.Get());
}

// ---- cTSUIThumbnailFactoryCANHObjects ----

const void *cTSUIThumbnailFactoryCANHObjects::OwnVTable() { return &ts2_cTSUIThumbnailFactoryCANHObjects_vftable; }
const void *cTSUIThumbnailFactoryCANHObjects::OwnFactoryVTable()
{
    return &ts2_cTSUIThumbnailFactoryCANHObjects_factory_vftable;
}

cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactoryCANHObjects::Create()
{
    return new cTSUIThumbnailFactoryCANHObjects;
}

cTSUIThumbnailFactoryCANHObjects::cTSUIThumbnailFactoryCANHObjects() {}

cTSUIThumbnailFactoryCANHObjects::~cTSUIThumbnailFactoryCANHObjects() noexcept {}

bool cTSUIThumbnailFactoryCANHObjects::AddSubject(uint32_t instance, uint32_t)
{
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    if (catalog == nullptr) return false;
    auto *const product = static_cast<DecorationProduct *>(catalog->FindExtra(instance));
    if (product == nullptr) return false;
    LoadLightRig(kObjectLightRig);
    const char *const productName = product->GetNameText();
    const cRZString modelName(*product->GetModelName());

    cRZAutoRefCount<cIShapeRefNode> holder;
    if (!CreateObject(thumbfactory::kShapeRefNodeClassId, cIShapeRefNode::kIid, holder)) return false;
    cRZAutoRefCount<cICompositionTreeNode> model;
    StateService()->FindModel(modelName.ToChar(), nullptr, nullptr, cICompositionTreeNode::kIid, model.AsPPVoid(),
                              productName);
    if (!model) return false;
    holder->AddChild(model.Get());
    SetModel(holder.Get(), nullptr);
    if (!LoadViewer(model.Get(), nullptr, nullptr)) FrameFromCorner(*this);
    ApplyContextMaterials();
    return true;
}

// ---- cTSUIThumbnailFactoryContext ----

const void *cTSUIThumbnailFactoryContext::OwnVTable() { return &ts2_cTSUIThumbnailFactoryContext_vftable; }
const void *cTSUIThumbnailFactoryContext::OwnContextVTable() { return &ts2_cTSUIThumbnailFactoryContext_context_vftable; }

cITSUIThumbnailFactoryContext *__cdecl cTSUIThumbnailFactoryContext::Create()
{
    return new cTSUIThumbnailFactoryContext;
}

cTSUIThumbnailFactoryContext::cTSUIThumbnailFactoryContext() {}

cTSUIThumbnailFactoryContext::~cTSUIThumbnailFactoryContext() noexcept {}

bool cTSUIThumbnailFactoryContext::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr) return false;
    if (riid != cITSUIThumbnailFactoryContext::kIid) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cITSUIThumbnailFactoryContext *>(this);
    AddRef();
    return true;
}

uint32_t cTSUIThumbnailFactoryContext::AddRef() { return cRZUnknown::AddRef(); }
uint32_t cTSUIThumbnailFactoryContext::Release() { return cRZUnknown::Release(); }

uint32_t cTSUIThumbnailFactoryContext::GetMaterialCount() { return static_cast<uint32_t>(mMaterials.size()); }

cITSModelMaterialEntry *cTSUIThumbnailFactoryContext::GetMaterialAt(uint32_t index)
{
    return index < mMaterials.size() ? mMaterials[index].Get() : nullptr;
}

void cTSUIThumbnailFactoryContext::AddMaterial(cITSModelMaterialEntry *material)
{
    if (material != nullptr) mMaterials.push_back(cRZAutoRefCount<cITSModelMaterialEntry>(material));
}

void cTSUIThumbnailFactoryContext::ClearMaterials() { mMaterials.clear(); }

void cTSUIThumbnailFactoryContext::SetModelName(const cIGZString *name) { mModelName = *name; }
const cIGZString *cTSUIThumbnailFactoryContext::GetModelName() { return &mModelName; }

void cTSUIThumbnailFactoryContext::SetModelGroup(uint32_t group) { mModelGroup = group; }
uint32_t cTSUIThumbnailFactoryContext::GetModelGroup() { return mModelGroup; }

void cTSUIThumbnailFactoryContext::SetSelector(cITSObjectSelector *selector) { mSelector.Assign(selector); }
cITSObjectSelector *cTSUIThumbnailFactoryContext::GetSelector() { return mSelector.Get(); }

void cTSUIThumbnailFactoryContext::SetProduct(cIProductMaterial *product)
{
    mProduct.Assign(static_cast<cIContentProduct *>(product));
}
cIProductMaterial *cTSUIThumbnailFactoryContext::GetProduct() { return mProduct.Get(); }

void cTSUIThumbnailFactoryContext::SetScene(cIGZUnknown *scene) { mScene.Assign(scene); }
cIGZUnknown *cTSUIThumbnailFactoryContext::GetScene() { return mScene.Get(); }

void cTSUIThumbnailFactoryContext::SetSize(uint32_t width, uint32_t height)
{
    mWidth = width;
    mHeight = height;
}

void cTSUIThumbnailFactoryContext::ResetSize()
{
    mWidth = 0;
    mHeight = 0;
}

uint32_t cTSUIThumbnailFactoryContext::GetWidth() { return mWidth; }
uint32_t cTSUIThumbnailFactoryContext::GetHeight() { return mHeight; }
