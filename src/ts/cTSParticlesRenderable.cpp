// cTSParticlesRenderable (lane WQ, rendering row E3). See the header.
#include "ts/cTSParticlesRenderable.h"

#include "compgeom/CompGeom.h"
#include "compgeom/Frustum.h"
#include "gz/cAbstractBehaviorTypeMT.h" // behavior_mt::DefaultAttribute
#include "misc/UtilitiesE.h" // GetCachedQueriedObject: the material manager
#include "rz/RZFrameworkHelpers.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "sg/DetailObject.h"
#include "sg/SGBehaviorCopies.h"      // the cell the game's copies share
#include "sg/cIDisplayList.h"
#include "sg/cMaterialAttributes.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cNodeCloneContext.h"
#include "sg/cShape.h"                // cIShape
#include "sg/cShapeRefNode.h"         // cIShapeRefNode
#include "sg/cTransformNode.h"        // cTransformNode, node_family
#include "sg/cTextureManager.h"
#include "sg/cTransformNodeImpl.h"
#include "sg/cViewerRefNodeBaseImpl.h" // cViewerView
#include "ts/cTSParticlesDescription.h"
#include "ts/cTSParticlesEffect.h"
#include "ts/cTSParticlesGeometry.h"

#include <bit>
#include <new>
#include <string>
#include "ifaces/PersistResourceManager.h"
#include "ifaces/cGZFramework.h"
#include "rz/Singleton_20ddfb.h"

namespace nGZSceneGraph {

namespace {

// The description's flags.
constexpr uint64_t kNamedMaterial = 0x200000;     // its name is a material's
constexpr uint64_t kShapeFromMaterial = 0x400000; // its name is a shape's
constexpr uint64_t kCentreDepth = 0x800000;       // the geometry's items take the centre's depth
constexpr uint32_t kOverrideTexture = 0x1000000;  // the effect's text, when it has one, replaces the texture
constexpr uint32_t kOverrideComposite = 0x2000000; // ... or is the composite texture
constexpr uint32_t kRawLayer = 0x80000000u;       // the layer is the number itself, not a slot of 8
constexpr const char *kMaterialNameFormat = "Particles_%s_%s_%d_%d"; // 0xe8c96c (.rdata)
constexpr const char *kNoCompositeTexture = "none";                  // 0xdad360 (.rdata)
constexpr const char *kLayerFormat = "%d";                           // 0xd9b648 (.rdata)

cIMaterialManager *MaterialManager() { return static_cast<cIMaterialManager *>(GetCachedQueriedObject()); }

// Clears first, as the original's resets do: the object's release can reach the node.
void Drop(cTSParticlesRenderable::Held &held)
{
    if (cIGZUnknown *const object = held.mObject) {
        held.mObject = nullptr;
        object->Release();
    }
}

// The named material found or loaded (0xae8840), then the handle takes it (0xae88a0).
void AssignNamed(ShapeMaterialHandle &handle, const char *name)
{
    const ShapeMaterialHandle found(static_cast<int32_t>(MaterialManager()->FindOrLoad(name)));
    handle.Assign(found);
}

// The framework's slot 5, when there is a framework.
void QueryService(uint32_t id, uint32_t iid, RZAutoRef *out)
{
    cIGZFrameWork *const framework = RZFramework();
    if (framework) As<ifaces::cGZFramework>(framework)->GetSystemService(id, iid, &out->mObject);
}

// A texture the manager has goes on the definition as well.
void AddTextureIfKnown(cIMaterialDefinition *definition, const char *texture)
{
    if (!TextureManager()->Has(texture)) return;
    const cTextureHandle handle(texture);
    definition->AddTextureById(handle.mId);
}

// Slot 2 of the object when it goes.
template <class T> struct UnknownRefTo {
    T *mObject = nullptr;
    UnknownRefTo() = default;
    UnknownRefTo(const UnknownRefTo &) = delete;
    UnknownRefTo &operator=(const UnknownRefTo &) = delete;
    ~UnknownRefTo()
    {
        if (mObject) mObject->Release();
    }
};

cIDisplayList *SlotList() { return static_cast<cIDisplayList *>(GetDetailObject()); }

// Every word plus zero, which is what the original's reads do (-0 becomes +0, a signalling NaN goes quiet).
nGZCompGeom::BoundBox EffectBound(const cTSParticlesEffect &effect)
{
    nGZCompGeom::BoundBox box;
    box.min.x = fx::Add(effect.mBound.mMin.x, 0.0f);
    box.min.y = fx::Add(effect.mBound.mMin.y, 0.0f);
    box.min.z = fx::Add(effect.mBound.mMin.z, 0.0f);
    box.max.x = fx::Add(effect.mBound.mMax.x, 0.0f);
    box.max.y = fx::Add(effect.mBound.mMax.y, 0.0f);
    box.max.z = fx::Add(effect.mBound.mMax.z, 0.0f);
    return box;
}

// A mesh object that provides a render geometry at slot 30 (no full class header yet).
class cIGeometryHolder : public cIGZUnknown {
public:
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual void UnidentifiedSlot6() = 0;
    virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;
    virtual void UnidentifiedSlot9() = 0;
    virtual void UnidentifiedSlot10() = 0;
    virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0;
    virtual void UnidentifiedSlot13() = 0;
    virtual void UnidentifiedSlot14() = 0;
    virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0;
    virtual void UnidentifiedSlot17() = 0;
    virtual void UnidentifiedSlot18() = 0;
    virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0;
    virtual void UnidentifiedSlot21() = 0;
    virtual void UnidentifiedSlot22() = 0;
    virtual void UnidentifiedSlot23() = 0;
    virtual void UnidentifiedSlot24() = 0;
    virtual void UnidentifiedSlot25() = 0;
    virtual void UnidentifiedSlot26() = 0;
    virtual void UnidentifiedSlot27() = 0;
    virtual void UnidentifiedSlot28() = 0;
    virtual void UnidentifiedSlot29() = 0;
    virtual cIGeometryRender *GetGeometry() = 0; // slot 30
};

// Slot 30 of a mesh: its geometry, not counted.
cIGeometryRender *GeometryOf(void *mesh) { return static_cast<cIGeometryHolder *>(mesh)->GetGeometry(); }

// Iterator returned by cIShape::GetSubsetBindings (slot 54).
struct ShapeSubsetElement {
    uint32_t mWord;
    int32_t mMaterialIndex;
    uint32_t mMore[2];
};

class cIShapeSubsetIterator : public cIGZUnknown {
public:
    virtual void UnidentifiedSlot3() = 0;
    virtual bool IsAtEnd(cIGZUnknown *end) = 0;               // slot 4
    virtual void GetElement(ShapeSubsetElement *out) = 0;     // slot 5
};

} // namespace

nGZEvent::cIConnectionManager *&cTSParticlesRenderableBehaviorTraits::EventManagerCell() { return ts2_rva_10fc820; }

nGZEvent::cEventAttributeMap *cTSParticlesRenderableBehaviorTraits::Registry()
{
    const nGZEvent::cEventAttribute defaults = nGZEvent::behavior_mt::DefaultAttribute();
    return cTransformNodeBehaviorTraits::RegistryFor(0, &defaults);
}

cTSParticlesRenderable::SlotRun::~SlotRun()
{
    if (mStart != -1) SlotList()->FreeSlots(mStart, 1);
}

cTSParticlesRenderable::SlotRuns::~SlotRuns()
{
    if (mCount != 0) SlotList()->FreeSlots(mStart, mCount);
}

// ORIGINAL-BUG: the copy is a plain cTransformNode that takes the source's flags, the bounded bit with them, so a disconnect
// (adding the copy to a cloned parent is one) reads slot 69 past the end of the plain node's vtable. The game's nodes are leaves.
void cTSParticlesRenderable::Clone(uint32_t mode, uint32_t iid, void **out, cINodeCloneContext *context)
{
    cICompositionTreeNode *clone = nullptr;
    if (context) {
        context->FindClone(this, cITransformNode::kIid, &clone);
    } else {
        clone = new cTransformNode;
        clone->AddRef();
    }
    if (mode != 2) {
        auto &cloneImpl = static_cast<cTransformNodeImpl &>(static_cast<cTransformNode *>(clone)->mImpl);
        static_cast<cTransformNodeImpl &>(mImpl).CloneInto(this, clone, &cloneImpl, mode, context);
    }
    clone->QueryInterface(iid, out);
    if (clone) clone->Release();
}

void *cTSParticlesRenderable::MakeIterator43(void *out, uint32_t a, const void *filter)
{
    return node_family::BuildIterator43(&mImpl, out, this, a, filter);
}
void *cTSParticlesRenderable::MakeIterator44(void *out, uint32_t a, const void *filter)
{
    return node_family::BuildIterator44(&mImpl, out, this, a, filter);
}
void *cTSParticlesRenderable::MakeIterator51(void *out, uint32_t a) { return node_family::BuildIterator51(&mImpl, out, a); }

cBoundBox cTSParticlesRenderable::GetBoundBoxIn(const cTransform34 *frame)
{
    nGZCompGeom::BoundBox box = EffectBound(*mEffect);
    box.Transform(reinterpret_cast<const AffineTransform3 *>(frame));
    return reinterpret_cast<const cBoundBox &>(box);
}

cBoundBox cTSParticlesRenderable::GetBoundBox()
{
    const nGZCompGeom::BoundBox box = EffectBound(*mEffect);
    return reinterpret_cast<const cBoundBox &>(box);
}

void cTSParticlesRenderable::Draw(void *viewer, uint32_t planeMask)
{
    if (mEffect->mCount <= 0) return;
    auto *const view = static_cast<cViewerView *>(viewer);
    const AffineTransform3 *const frame = reinterpret_cast<const AffineTransform3 *>(&view->mFrame);
    const nGZCompGeom::BoundBox box = EffectBound(*mEffect);
    // The test leaves its verdict in the mask's low byte.
    if (view->mFrustum.ClassifyBox(reinterpret_cast<uint8_t *>(&planeMask), &box, frame) <= 0)
        static_cast<cIDisplayList *>(view->mDrawer)->DrawNode(this, frame, &box, planeMask);
}

void cTSParticlesRenderable::DrawInPass(void *viewer, uint32_t)
{
    auto *const list = static_cast<cIDisplayList *>(static_cast<cViewerView *>(viewer)->mDrawer);
    const uint32_t *subsetWords = nullptr;
    const float *blendWeights = nullptr;
    const auto drawSlot = [this] {
        if (mDrawSlot.mStart == -1) mDrawSlot.mStart = SlotList()->AllocSlots(1);
        return mDrawSlot.mStart;
    };

    if (mGeometry.mObject) {
        auto *const geometry = static_cast<cTSParticlesGeometry *>(mGeometry.mObject);
        const nGZCompGeom::BoundBox box = EffectBound(*mEffect);
        geometry->SetBounds(reinterpret_cast<const float *>(&box));
        const uint32_t flags = (mEffect->mDescription->mFlags & kCentreDepth) ? 0x41 : 0x40;
        const int32_t slot = drawSlot();
        list->AddGeometrySubsets(geometry, flags, &mMaterial.mIndex, &subsetWords, &blendWeights, nullptr, nullptr, slot);
    }
    if (mMesh.mObject) {
        const int32_t slot = drawSlot();
        list->AddGeometrySubsets(GeometryOf(mMesh.mObject), 1, &mVisBound.mIndex, &subsetWords, &blendWeights, nullptr, nullptr, slot);
    }
    if (mMeshes.mFirst == mMeshes.mLast) return;
    const int32_t count = static_cast<int32_t>(mMeshes.mLast - mMeshes.mFirst);
    uint32_t subsets = 0;
    for (int32_t i = 0; i < count; ++i) subsets += *GeometryOf(mMeshes.mFirst[i])->GetFlags();
    if (mMeshSlots.mCount < subsets) {
        mMeshSlots.mStart = SlotList()->ReallocSlots(mMeshSlots.mStart, mMeshSlots.mCount, subsets);
        mMeshSlots.mCount = subsets;
    }
    int32_t slot = mMeshSlots.mStart;
    for (int32_t i = 0; i < count; ++i) {
        cIGeometryRender *const geometry = GeometryOf(mMeshes.mFirst[i]);
        list->AddGeometrySubsets(geometry, 1, &mVisCollider.mIndex, &subsetWords, &blendWeights, nullptr, nullptr, slot);
        slot += *geometry->GetFlags();
    }
}

void cTSParticlesRenderable::Setup(cTSParticlesDescription *description)
{
    Drop(mShape);
    for (uint32_t &param : mParams) param = 0xffffffffu;
    AssignNamed(mVisBound, "VisBound_Particles");
    AssignNamed(mVisCollider, "VisCollider");

    if (description->mFlags & kShapeFromMaterial) {
        Drop(mGeometry);
        LoadShape(description);
        return;
    }
    if (!mGeometry.mObject) {
        auto *const geometry = new cTSParticlesGeometry(mEffect);
        geometry->AddRef();
        mGeometry.mObject = geometry;
    }
    if (description->mFlags & kNamedMaterial) AssignNamed(mMaterial, description->mMaterial.c_str());
    else if (description->mMaterial.size() != 0) BuildMaterial(description);
}

// The material of the description's name holds a shape: the shape's first material gives the shader's parameters.
void cTSParticlesRenderable::LoadShape(cTSParticlesDescription *description)
{
    RZAutoRef materials{nullptr}; // (held through the load; the calls go through the cached pointer)
    QueryService(0xe5074b6b, 0x25074b4d, &materials);
    StringKeyParser::Result key{};
    StringKeyParser::ParseKey(&key, description->mMaterial.c_str(), 0xfc6eb1f7, nullptr);
    bool loaded;
    {
        RZAutoRef resources{nullptr};
        QueryService(0x56b906e, 0x656b8efc, &resources);
        Drop(mShape);
        void *rawShape = nullptr;
        loaded = As<ifaces::PersistResourceManager>(resources.mObject)->GetResource(&key, 0x3c6eb1f0, &rawShape, 0, 0);
        mShape.mObject = static_cast<cIGZUnknown *>(rawShape);
        resources.ReleaseObject();
    }
    if (loaded) {
        const ShapeMaterialHandle none;
        mMaterial.Assign(none);
        ReadShapeParameters();
    }
    materials.ReleaseObject();
}

void cTSParticlesRenderable::ReadShapeParameters()
{
    // The shape's slot 54: three iterators over its materials (each counted for the caller), slot 4 "at this end", slot 5
    // the element.
    struct Iterators {
        cIShapeSubsetIterator *mCursor;
        cIGZUnknown *mBegin, *mEnd;
        ~Iterators()
        {
            if (mEnd) mEnd->Release();
            if (mBegin) mBegin->Release();
            if (mCursor) mCursor->Release();
        }
    };
    Iterators range{nullptr, nullptr, nullptr};
    static_cast<cIShape *>(mShape.mObject)->GetSubsetBindings(&range, nullptr);
    if (range.mCursor->IsAtEnd(range.mEnd)) return;
    cIMaterialManager *const materials = MaterialManager();
    ShapeSubsetElement element;
    range.mCursor->GetElement(&element);
    const MaterialInfo info = materials->GetInfo(element.mMaterialIndex);
    if (info.name == nullptr) {
        Drop(mShape);
        return;
    }
    void *const parsed = info.parsed;
    if (!parsed || static_cast<cIMaterialAttributes *>(parsed)->IsEmpty()) return;
    const auto read = [parsed](const char *name, uint32_t type, uint32_t size, uint32_t &word) {
        AttributeRef ref;
        ref = *static_cast<cIMaterialAttributes *>(parsed)->FindAttribute(&ref, name, type);
        if (ref.mName != nullptr && ref.mWidth == size) word = ref.mIndex;
    };
    constexpr uint32_t kVector3 = 0x7b5b330c, kVector4 = 0x5b5b331a, kScalar = 0xbb22dd17;
    read("color", kVector3, 0xc, mParams[0]);
    read("alpha", kScalar, 4, mParams[1]);
    read("scale", kScalar, 4, mParams[2]);
    read("colorAlpha4", kVector4, 0x10, mParams[3]);
    read("scale4", kVector4, 0x10, mParams[4]);
    read("velocity4", kVector4, 0x10, mParams[5]);
    read("info4", kVector4, 0x10, mParams[6]);
}

void cTSParticlesRenderable::BuildMaterial(cTSParticlesDescription *description)
{
    cIMaterialManager *const materials = MaterialManager();
    const uint32_t flags = static_cast<uint32_t>(description->mFlags);
    const std::string &override = mEffect->TextureOverride();
    const char *texture = description->mMaterial.c_str();
    const char *composite = nullptr;
    if ((flags & kOverrideTexture) && override.size() != 0) {
        texture = override.c_str();
    } else if ((flags & kOverrideComposite) && override.size() != 0) {
        composite = override.c_str();
    }
    // The layer rounded as the original does: a float biased into [2^23, 2^24), its low bits.
    int32_t layer = static_cast<int32_t>(std::bit_cast<uint32_t>(fx::Add(description->mLayer, 12582912.0f)) + 0xb4c00000u);
    if (!(flags & kRawLayer)) layer = static_cast<int32_t>(static_cast<uint32_t>(layer) * 8 + 7);

    cRZString name;
    name.Construct();
    name.Sprintf(kMaterialNameFormat, texture, composite ? composite : kNoCompositeTexture, description->mDraw, layer);
    if (materials->IsLoaded(name.ToChar())) {
        AssignNamed(mMaterial, name.ToChar());
        name.Destruct();
        return;
    }

    UnknownRefTo<cIMaterialDefinition> definition;
    GZCOM()->GetClassObject(0x49596978, cIMaterialDefinition::kIid, &definition.mObject);
    cIMaterialDefinition *const d = definition.mObject;
    d->SetMaterialName(name.ToChar());
    d->SetMaterialType("StandardParticlesMaterial");
    d->SetProperty("stdParticleTexture", texture);
    AddTextureIfKnown(d, texture);
    if (composite) {
        d->SetProperty("stdParticleCompositeTexture", composite);
        AddTextureIfKnown(d, composite);
    }
    switch (description->mDraw) {
    case 1: d->SetProperty("stdPMInvertDepth", "true"); break;
    case 3: d->SetProperty("stdPMDoDepthWrite", "true"); break;
    case 4: d->SetProperty("stdPMAdditive", "true"); break;
    case 5:
        d->SetProperty("stdPMAdditive", "true");
        d->SetProperty("stdPMInvertDepth", "true");
        break;
    case 6: d->SetProperty("stdPMAdditive", "true"); [[fallthrough]];
    case 2: d->SetProperty("stdPMDoDepthTest", "false"); break;
    case 7: d->SetProperty("stdPMModulate", "true"); break;
    default: break;
    }
    if (layer != 0) {
        cRZString text;
        text.Sprintf(kLayerFormat, layer);
        d->SetProperty("stdPMLayer", text.ToChar());
    }
    const ShapeMaterialHandle added(static_cast<int32_t>(materials->AddMaterial(d, 2)));
    mMaterial.Assign(added);
    name.Destruct();
}

// 0xbb6670.
void cTSParticlesRenderable::AddParticleChild()
{
    cICompositionTreeNode *child = nullptr;
    // receiver: cIGZCOM
    GZCOM()->GetClassObject(0x65245517, 0xa516cd10, &child);
    static_cast<cIShapeRefNode *>(child)->AddShape(static_cast<cIShape *>(mShape.mObject));
    child->SetFlag(0x15u, true);
    const int32_t layer = mEffect->mSettings->mRenderLayer;
    if (layer > 0) child->SetFlag(static_cast<uint32_t>(layer), true);
    AddChild(child);
    if (child) child->Release();
}

// 0xbbcef0.
void cTSParticlesRenderable::RemoveParticleChild()
{
    if (HasChildren()) RemoveChild(GetChildren().mCurrent);
}

cTSParticlesRenderable *__fastcall cTSParticlesRenderableAdapters::Construct(Self *memory, void *, cTSParticlesEffect *effect)
{
    return ::new (memory) cTSParticlesRenderable(effect);
}

void __fastcall cTSParticlesRenderableAdapters::Destruct(Self *self, void *) { self->cTSParticlesRenderable::~cTSParticlesRenderable(); }

void __fastcall cTSParticlesRenderableAdapters::Setup(Self *self, void *, cTSParticlesDescription *description) { self->Setup(description); }

void __fastcall cTSParticlesRenderableAdapters::BuildMaterial(Self *self, void *, cTSParticlesDescription *description)
{
    self->BuildMaterial(description);
}

} // namespace nGZSceneGraph
