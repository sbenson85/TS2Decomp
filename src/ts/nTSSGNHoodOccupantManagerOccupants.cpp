// nTSSG::cNHoodOccupantManager (lane GO): the node builders: the build-all preparation and the flora, other, face-C and road occupants.
// Split from one file along these concerns; the shared helpers are in nTSSGNHoodOccupantManagerInternal.h.
#include "compgeom/Matrix4.h"
#include "game/vtable.h" // As
#include "gz/cIGZCOM.h"
#include "ifaces/cILightingManager.h"
#include "ifaces/cITSNHoodFloraOccupant.h"
#include "ifaces/cITSNHoodOccupant.h"
#include "ifaces/cITSNHoodPropOccupant.h"
#include "ifaces/cITSNHoodRoadOccupant.h"
#include "ifaces/cITSNHoodRoadOccupantWithModel.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/cITSWeatherInfo.h"
#include "misc/SmallVirtuals.h" // cBranchNodesIIDFilter
#include "misc/UtilitiesE.h"    // GetCachedQueriedObject
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "sg/DetailObject.h"
#include "sg/EffectKeys.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h" // GetCachedStateService
#include "sg/cBaseGeometryNode.h"
#include "sg/cDataListExtension.h"
#include "sg/cGeometryBuilder.h"
#include "sg/cGeometryNode.h"
#include "sg/cITSSGSystem.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cLotSkirt.h" // TriangleNormal 0x2a5900
#include "sg/cMaterialManager.h"
#include "sg/cMergedGeometryNode.h"
#include "sg/cObjectModel.h" // FindEffectsExtension
#include "sg/cSceneGraphSystem.h"
#include "sg/cSceneManager.h"
#include "sg/cSeasonManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cSubsetBindingIterator.h"
#include "std/StdInstances.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cITSEffectsExtension.h"
#include "ts/cTSNHoodOccupant.h" // cITSProductNeighborhoodObject
#include "ts/nTSSGNHoodOccupantManager.h"
#include "ts/nTSSGNHoodOccupantManagerInternal.h"

#include <utility>

namespace nTSSG {

using namespace occupant_detail;

namespace {

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIExtension;
using nGZSceneGraph::cIRenderableNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cITransformNode;

cICompositionTreeNode *TreeNode(cIGZUnknown *node) { return static_cast<cICompositionTreeNode *>(node); }
cIRenderableNode *Renderable(cIGZUnknown *node) { return static_cast<cIRenderableNode *>(node); }
cIShapeRefNode *ShapeRef(cIGZUnknown *node) { return static_cast<cIShapeRefNode *>(node); }
cITransformNode *Transform(cIGZUnknown *node) { return static_cast<cITransformNode *>(node); }

// MergeLayerChildren 0x2a7be0.
constexpr uint32_t kCombinerClass = 0xafd79c10;   // the shape combiner (framework slot 3)
constexpr uint32_t kCombinerIid = 0x8fd79c0b;

// The model lookups.
constexpr uint32_t kModelType = 0xe519c92c;
constexpr uint32_t kFaceCNodeClass = 0x65246462;
constexpr uint32_t kFaceCNodeIid = 0xe51c10f5;
constexpr float kTallShape = 15.0f; // a top above this fades without the view test

// AddRoadOccupant 0x2a69b0: a road occupant (face 0xabd4c3f4) as meshes.
constexpr uint32_t kRoadBuilderClass = 0x7ba3838c; // with kLayerBuilderIid
constexpr uint32_t kRoadMeshClass = 0x9bffc10d;
constexpr uint32_t kRoadMeshIid = 0x9bffc101;      // counted through its first virtual base
constexpr uint32_t kQuadTriangles[6] = {0, 2, 1, 0, 3, 2}; // the two triangles of the quad, as vertex indices
// The quad's vertex (20 bytes) and a piece (a triangle; 64 bytes), as the occupant fills them.
struct RoadVertex {
    float mPosition[3];
    float mTexCoord[2];
};
struct RoadPiece {
    uint32_t mId;
    float mPosition[3][3];
    float mTexCoord[3][2];
};
static_assert(sizeof(RoadVertex) == 20 && sizeof(RoadPiece) == 64);

// A builder made (framework slot 3); null when refused.
void MakeCounted(SGCountedRef &ref, uint32_t classId, uint32_t iid)
{
    cIGZCOM *framework = GZCOM();
    ref.Reset();
    framework->GetClassObject(classId, iid, &ref.mObject);
}

// An occupant's catalogue resource held for the lookup of its model: the resource group its second base answers, if any.
struct HeldProduct {
    cITSProductNeighborhoodObject *mProduct;
    uint32_t mGroup = 0;
    const uint32_t *mGroupOrNull = nullptr; // what the model lookup takes: null without a resource group

    explicit HeldProduct(ifaces::cITSNHoodOccupant *placement)
        : mProduct(static_cast<cITSProductNeighborhoodObject *>(placement->GetCatalogResource()))
    {
        if (!mProduct) return;
        static_cast<cIGZUnknown *>(mProduct)->AddRef();
        if (static_cast<cIProductMaterial *>(mProduct)->GetResource(&mGroup)) mGroupOrNull = &mGroup;
    }
    HeldProduct(const HeldProduct &) = delete;
    HeldProduct &operator=(const HeldProduct &) = delete;
    ~HeldProduct()
    {
        if (mProduct) static_cast<cIGZUnknown *>(mProduct)->Release();
    }
};

void FindModel(nTSSG::cITSSGSystem *system, const char *name, const uint32_t *group, SGCountedRef &found)
{
    void *model = nullptr;
    system->FindModel(name, group, nullptr, kModelType, &model, nullptr);
    found.mObject = static_cast<cIGZUnknown *>(model);
}

// The effects extension of a node, counted through its virtual base.
struct HeldExtension {
    nGZSceneGraph::cITSEffectsExtension *mExtension = nullptr;
    HeldExtension() = default;
    HeldExtension(const HeldExtension &) = delete;
    HeldExtension &operator=(const HeldExtension &) = delete;
    void Hold(nGZSceneGraph::cITSEffectsExtension *extension)
    {
        mExtension = extension;
        if (extension) static_cast<cIExtension *>(extension)->AddRef();
    }
    ~HeldExtension()
    {
        if (mExtension) static_cast<cIExtension *>(mExtension)->Release();
    }
};

// A road mesh, counted through its virtual base (the geometry builder).
struct HeldMesh {
    nGZSceneGraph::cIIndexedMeshBuilder *mMesh = nullptr;
    HeldMesh() = default;
    HeldMesh(const HeldMesh &) = delete;
    HeldMesh &operator=(const HeldMesh &) = delete;
    // A mesh made through the framework; null when refused.
    bool Create()
    {
        void *made = nullptr;
        GZCOM()->GetClassObject(kRoadMeshClass, kRoadMeshIid, &made);
        mMesh = static_cast<nGZSceneGraph::cIIndexedMeshBuilder *>(made);
        return mMesh != nullptr;
    }
    nGZSceneGraph::cIGeometryBuilder *Builder() const { return static_cast<nGZSceneGraph::cIGeometryBuilder *>(mMesh); }
    ~HeldMesh()
    {
        if (mMesh) Builder()->Release();
    }
};

// What a node's slot 44 and shape slot 54 fill: a cursor and the two ends, each counted for the caller, released end first.
struct NodeRange : nGZSceneGraph::cSceneNodeRange {
    NodeRange() : cSceneNodeRange{} {}
    NodeRange(const NodeRange &) = delete;
    NodeRange &operator=(const NodeRange &) = delete;
    ~NodeRange()
    {
        if (mEnd) mEnd->Release();
        if (mBegin) mBegin->Release();
        if (mCurrent) mCurrent->Release();
    }
};
struct BindingRange : nGZSceneGraph::SubsetBindingRange {
    BindingRange() : SubsetBindingRange{} {}
    BindingRange(const BindingRange &) = delete;
    BindingRange &operator=(const BindingRange &) = delete;
    ~BindingRange()
    {
        if (mEnd) mEnd->Release();
        if (mBegin) mBegin->Release();
        if (mCursor) mCursor->Release();
    }
};

// A shape or node set at a position, then turned by (lot byte * 90 + the occupant's angle) degrees about z; the angle is
// asked of the occupant only after the move.
template <class Angle> void PlaceAndTurn(cIGZUnknown *node, const float *position, int32_t lotByte, Angle occupantAngle)
{
    Transform(node)->SetTranslation(position);
    const float turn = occupantAngle();
    float angles[3] = {0.0f, 0.0f, (float(lotByte) * kQuarterTurnDegrees + turn) * kDegreesToRadians};
    float rotation[4];
    nGZCompGeom::EulerAnglesToQuaternion(rotation, angles);
    Transform(node)->SetRotation(rotation);
}

} // namespace

// 0x2a81f0 (EH): nothing with +0x78 set. The model "neighborhood_fxCube" (scene-graph system slot 23); a valid one (slot 52)
// gives its shape (0xaeba70): with none or no parts (slot 98 below 1) nothing more happens, else its first part (slot 93's
// table) becomes +0x78. Then the text pairs are destroyed (0x257860's work: second, then first) and, with +0x78, refilled
// from its subset bindings (slot 54's iterator: a name and a key the material manager's slot 33 turns into the second
// text), and +0x78's setting applied (0x2a8020).
void cNHoodOccupantManager::PrepareBuildAll()
{
    if (mFxCubePart.mObject) return;
    SGCountedRef found;
    FindModel(As<nTSSG::cITSSGSystem>(CachedServiceGetter<ts2_rva_10cc458, kSgSystemIdA, kSgSystemIdB>()), "neighborhood_fxCube",
              nullptr, found);
    if (found.mObject && TreeNode(found.mObject)->HasChildren()) {
        auto *cube = static_cast<cIGZUnknown *>(nGZSceneGraph::ShapeRefOfNodeOrSubtree(TreeNode(found.mObject)));
        CountedLocal heldCube(cube);
        if (!cube || int32_t(ShapeRef(cube)->ShapeCount()) < 1) return;
        AssignCounted(mFxCubePart, *ShapeRef(cube)->GetShapes().mFirst);
    }
    mTexts.clear(); // each pair's destructor: second, then first (0x257860's order)
    if (!mFxCubePart.mObject) return;
    nGZSceneGraph::cIMaterialManager *registry = GetCachedQueriedObject();
    BindingRange bindings;
    static_cast<cIShape *>(mFxCubePart.mObject)->GetSubsetBindings(&bindings, nullptr);
    while (!bindings.mCursor->IsEqual(bindings.mEnd)) {
        nGZSceneGraph::cSubsetBinding binding;
        bindings.mCursor->Get(&binding);
        SGTextPair pair;
        pair.mFirst.mString.mString.assign(binding.mName);
        pair.mSecond.mString.mString.assign(registry->GetInfo(int32_t(binding.mMaterial)).name);
        mTexts.push_back(pair);
        bindings.mCursor->Next();
    }
    ApplyFxCubeSetting();
}

// 0x2a9000 (ret 4): the lighting manager (the scene-graph system's slot 49) is told the flora occupant's footprint when it is
// wide: its XY bounds (the placement's slot 7) shrunk to 0.7 of their half extent about the centre, truncated to whole tiles
// (x0, y0, x1, y1), and sent with the occupant's height when either side is over 9 tiles.
void cNHoodOccupantManager::AddLightingSample(cIGZUnknown *occupant)
{
    constexpr float kHalf = 0.5f;
    constexpr float kShrink = 0.7f;
    constexpr int32_t kWideTiles = 9;
    auto *flora = As<ifaces::cITSNHoodFloraOccupant>(occupant);
    float lo[2], hi[2];
    flora->AsOccupant()->GetBounds(lo, hi);
    const float halfX = (hi[0] - lo[0]) * kHalf * kShrink;
    const float centreX = (hi[0] + lo[0]) * kHalf;
    const float halfY = (hi[1] - lo[1]) * kHalf * kShrink;
    const float centreY = (hi[1] + lo[1]) * kHalf;
    int32_t rect[4] = {int32_t(centreX - halfX), int32_t(centreY - halfY), int32_t(halfX + centreX), int32_t(halfY + centreY)};
    if (rect[2] - rect[0] > kWideTiles || rect[3] - rect[1] > kWideTiles) {
        const float height = flora->GetHeight();
        As<ifaces::cILightingManager>(As<ifaces::cITSSGSystem>(mSgSystem.mObject)->GetLightingManager())
            ->AddSample(reinterpret_cast<float *>(rect), height);
    }
}

// 0x2a5ef0 (ret 4, EH): a flora occupant's node built. Its model name (slot 5; nothing without one), logged (with option bit
// 7) through 0x211da3's season manager (slot 66); looked up through +0x30's slot 23 (with the placement's resource group, as
// 0x2a7130); a found model's shape (0xaeba70) taken off its parent (slot 34's slot 46), then followed while valid (slot 52)
// and without parts (slot 98): slot 40's QI 0xa516cd10 replaces it. The shape is grouped Props and Shade, placed at the
// placement's position (moved by 0x2a8640 for one lot), turned by (lot byte * 90 + the occupant's angle) degrees about z
// (0x1a72c0), attached (0x2a53f0), 0x2a9000 told; for one lot 0xaeac50(0x15, 1) and the shape queued on the fade list
// (0x2a9c60). The occupant's layer is marked dirty whenever the name was there.
void cNHoodOccupantManager::AddFloraOccupant(cIGZUnknown *occupant)
{
    auto *flora = As<ifaces::cITSNHoodFloraOccupant>(occupant);
    SGString name;
    if (!flora->GetModelName(&name.mString)) return;
    if (mOptionBit7) {
        auto *seasons = static_cast<cISeasonManager *>(
            As<nTSSG::cITSSGSystem>(nTSSG::GetCachedStateService())->GetSeasonManager()); // 0x211da3, ours
        SGString copy;
        copy.mString.mString.assign(name.mString.mString.c_str(), name.mString.mString.size());
        seasons->SelectSeasonVariant(copy.mString.AsInterface(), name.mString.AsInterface(), nullptr, 1);
    }
    HeldProduct product(flora->AsOccupant()); // the placement is asked again below, as the original does
    SGCountedRef found;
    FindModel(As<nTSSG::cITSSGSystem>(mSgSystem.mObject), name.mString.ToChar(), product.mGroupOrNull, found);
    if (found.mObject) {
        SGCountedRef shape;
        shape.mObject = static_cast<cIGZUnknown *>(nGZSceneGraph::ShapeRefOfNodeOrSubtree(TreeNode(found.mObject)));
        if (shape.mObject) shape.mObject->AddRef();
        TreeNode(shape.mObject)->GetParent()->RemoveChild(TreeNode(shape.mObject));
        if (TreeNode(shape.mObject)->HasChildren()) {
            while (!ShapeRef(shape.mObject)->ShapeCount()) {
                {
                    SGCountedRef next;
                    next.Reset();
                    if (next.Resolve(TreeNode(shape.mObject)->GetFirstChild(), kShapeNodeIid)) AssignCounted(shape, next.mObject);
                }
                if (!TreeNode(shape.mObject)->HasChildren()) break;
            }
        }
        Renderable(shape.mObject)->AddLayer("Props");
        Renderable(shape.mObject)->AddLayer("Shade");
        nTSSG::GetCachedSceneManager(); // the scene (result unused)
        ifaces::cITSNHoodOccupant *at = flora->AsOccupant();
        float position[3];
        at->GetPosition(position);
        if (!mBuildAll) WorldToLotPoint(position);
        PlaceAndTurn(shape.mObject, position, int32_t(mLotByte), [&] { return flora->GetRotation(); });
        AttachOccupantNode(As<cIGZUnknown>(at), shape.mObject);
        AddLightingSample(occupant);
        if (!mBuildAll) {
            nGZSceneGraph::SetFlagInTree(TreeNode(shape.mObject), kFloraSettingB, 1);
            mNodes.push_back(SGNodeEntry(shape.mObject));
        }
    }
    mLayerDirty[LayerOf(occupant)] = 1;
}

// 0xb3c070 (cdecl, EH): the node's "EffectsList" data list (looked for in the tree) held; for each of its entries that has a
// string value, effect operation 2 (start) with that value as the effect and the entry's name as the node name, kind 1.
// The count is read again on every pass.
void __cdecl StartSceneTreeEffects(nGZSceneGraph::cICompositionTreeNode *node)
{
    nGZSceneGraph::cIDataListExtension *list = nGZSceneGraph::FindDataListInTree(node, "EffectsList", -1);
    if (!list) return;
    list->AddRef();
    nGZSceneGraph::cITSEffectsExtension *effects = nTSSG::EffectManagerOf(node);
    cRZString effectName;
    for (uint32_t i = 0; i < list->GetCount(); ++i) {
        const char *entry = list->GetItemName(int32_t(i));
        if (list->GetString(entry, &effectName)) effects->Dispatch(2, effectName.ToChar(), entry, 1, 0, 0);
    }
    list->Release();
}

// 0x2a63a0 (ret 4, EH): one of app slot 12's other occupants built. Its record (slot 3) and model name (slot 5; false without
// one), logged (option bit 7) through the cached scene-graph system's season manager (slot 66, whose answer is kept); the
// model found as in 0x2a7130 (cached system's slot 23; true when none or invalid); 0xaeb9a0's model (false without); for
// build-all the found object goes to 0xb3c070 and 0x267560 (FindEffectsExtension) gives an extra (counted through its first
// virtual base); the shape (the model's QI 0xa516cd10, taken off the found object; else 0xaeb8a0's, taken off the model when
// there is one; false without); with the extra: +0x78 added to the shape (slot 94) when set, the extra moved from its owner
// (slot 18's slot 23) to the shape (slot 22), the extra's Bind (slot 15); groups Props and VisibleInWaterReflection, and
// WeatherLight when the weather says so; placed, turned and attached as the flora; for one lot, when its top (slot 72) is
// above 15 or its footprint touches the view (FootprintIn), 0xaeac50(0x15, 1) and queued on the fade list (0x2a9c60). True.
bool cNHoodOccupantManager::AddOtherOccupant(cIGZUnknown *occupant)
{
    auto *prop = As<ifaces::cITSNHoodPropOccupant>(occupant);
    ifaces::cITSNHoodOccupant *record = prop->AsOccupant();
    SGString name;
    bool logged = false;
    if (!prop->GetModelName(&name.mString)) return false;
    auto *sg = As<nTSSG::cITSSGSystem>(CachedServiceGetter<ts2_rva_10cc458, kSgSystemIdA, kSgSystemIdB>());
    if (mOptionBit7) {
        SGString copy;
        copy.mString.mString.assign(name.mString.mString.c_str(), name.mString.mString.size());
        logged = static_cast<cISeasonManager *>(sg->GetSeasonManager())
                     ->SelectSeasonVariant(copy.mString.AsInterface(), name.mString.AsInterface(), nullptr, 1);
    }
    HeldProduct product(record);
    SGCountedRef found;
    FindModel(sg, name.mString.ToChar(), product.mGroupOrNull, found);
    if (!found.mObject || !TreeNode(found.mObject)->HasChildren()) return true;
    auto *model = static_cast<cIGZUnknown *>(nGZSceneGraph::TransformOfChild(TreeNode(found.mObject)));
    CountedLocal heldModel(model);
    if (!model) return false;
    HeldExtension extra;
    if (mBuildAll) {
        StartSceneTreeEffects(TreeNode(found.mObject));
        extra.Hold(nTSSG::FindEffectsExtension(static_cast<nGZSceneGraph::cIObjectGraphNode *>(found.mObject)));
    }
    SGCountedRef shape;
    if (shape.Resolve(model, kShapeNodeIid)) {
        TreeNode(found.mObject)->RemoveChild(TreeNode(shape.mObject));
    } else {
        AssignCounted(shape, static_cast<cIGZUnknown *>(nGZSceneGraph::ShapeRefOfNodeOrChild(TreeNode(model))));
        if (shape.mObject) TreeNode(model)->RemoveChild(TreeNode(shape.mObject));
    }
    if (!shape.mObject) return false;
    if (extra.mExtension) {
        if (mFxCubePart.mObject) ShapeRef(shape.mObject)->AddShape(static_cast<cIShape *>(mFxCubePart.mObject));
        cIExtension *base = extra.mExtension;
        base->GetOwner()->RemoveExtension(base);
        static_cast<nGZSceneGraph::cIObjectGraphNode *>(shape.mObject)->AddExtension(base);
        extra.mExtension->Bind();
    }
    Renderable(shape.mObject)->AddLayer("Props");
    Renderable(shape.mObject)->AddLayer("VisibleInWaterReflection");
    CountedLocal weather(static_cast<cIGZUnknown *>(TSGlobals()->GetWeatherInfo()));
    if (weather.mObject) {
        auto *info = As<ifaces::cITSWeatherInfo>(weather.mObject);
        if (info->GetPrecipitationKind() == 1 && info->GetPrecipitationIntensity() && !logged)
            Renderable(shape.mObject)->AddLayer("WeatherLight");
    }
    float position[3];
    record->GetPosition(position);
    if (!mBuildAll) WorldToLotPoint(position);
    PlaceAndTurn(shape.mObject, position, int32_t(mLotByte), [&] { return prop->GetRotation(); });
    AttachOccupantNode(As<cIGZUnknown>(record), shape.mObject);
    if (!mBuildAll) {
        if (Renderable(shape.mObject)->GetBoundBox().mMax[2] > kTallShape ||
            FootprintIn(As<cIGZUnknown>(prop->AsOccupant()), mViewRect, 0)) {
            nGZSceneGraph::SetFlagInTree(TreeNode(shape.mObject), kFloraSettingB, 1);
            mNodes.push_back(SGNodeEntry(shape.mObject));
        }
    }
    return true;
}

// 0x2a7be0 (ret 8, EH; this unused): a layer's shape children merged: a combiner (framework slot 3) gets each child
// shape (the layer's slot 44 iterator over QI 0xa516cd10, each child's shape asked again, added when its slot 98 is
// positive); a group node with one flora part (its builder the combiner's face 0x5ba38381, built through slot 34), the
// combiner's subset names named on the part (slots 34, 36 with "Props" and "Shade"), the combiner finished (slot 4); the
// group's shape face into `out` (the result).
bool cNHoodOccupantManager::MergeLayerChildren(cIGZUnknown *layer, cIGZUnknown **out)
{
    SGCountedRef combiner;
    MakeCounted(combiner, kCombinerClass, kCombinerIid);
    auto *merged = static_cast<cIMergedGeometryNode *>(combiner.mObject);
    nRZSceneGraph::cBranchNodesIIDFilter filter(kShapeNodeIid);
    NodeRange children;
    TreeNode(layer)->MakeIterator44(&children, 0, &filter);
    while (!children.mCurrent->IsEqual(children.mEnd)) {
        {
            SGCountedRef shape;
            shape.Reset();
            shape.Resolve(children.mCurrent->Get(), kShapeNodeIid);
            if (int32_t(ShapeRef(shape.mObject)->ShapeCount()) > 0) merged->AddSource(shape.mObject);
        }
        children.mCurrent->Next();
    }
    SGCountedRef builder;
    builder.Resolve(combiner.mObject, kLayerBuilderIid);
    SGCountedRef group;
    MakeCounted(group, kGroupNodeClass, kShapeNodeIid);
    SGCountedRef part;
    MakeCounted(part, kFloraChildClass, kFloraChildIid);
    auto *flora = static_cast<cIShape *>(part.mObject);
    ShapeRef(group.mObject)->AddShape(flora);
    flora->AddPart(builder.mObject, 0);
    static_cast<nGZSceneGraph::cIGeometryNode *>(builder.mObject)->Rebuild();
    GeometrySubsetNames subsets;
    merged->ListSubsetNames(&subsets);
    for (const GeometrySubsetName &subset : subsets) {
        flora->BindMaterial(subset.mMaterial.c_str(), subset.mName.c_str());
        flora->AddRenderGroup("Props", subset.mName.c_str());
        flora->AddRenderGroup("Shade", subset.mName.c_str());
    }
    merged->Slot4();
    void *face = *out; // left as the caller had it when the group has no shape face
    const bool found = group.mObject->QueryInterface(kShapeNodeIid, &face);
    *out = static_cast<cIGZUnknown *>(face);
    return found;
    // leaving: the subset names, part, group, builder, the iterator (end, middle, iterator), the filter, the combiner
}

// 0x2a7130 (ret 4, EH): an occupant of face 0x6bd4d6ce built: its model name (slot 6) looked up in the scene-graph system
// (slot 23, with the placement's resource group where its second virtual base answers one); a valid model (slot 52) gives
// its shape (0xaeb9a0, then QI 0xa516cd10 or 0xaeb8a0) taken off the found object or the model (slot 46), grouped "Props"; a
// node of class 0x65246462 put under the scene (0x211ce1, slot 11) with the shape, placed at the placement's position plus the
// occupant's offset, turned by the occupant's rotation, attached to the placement (0x2a53f0), the placement's node cleared
// (SetNode, slot 10). Always true.
bool cNHoodOccupantManager::AddFaceCOccupant(cIGZUnknown *occupant)
{
    auto *faceC = As<ifaces::cITSNHoodRoadOccupantWithModel>(occupant);
    SGString name;
    ifaces::cITSNHoodRoadOccupant *record = faceC->AsRoadOccupant();
    faceC->GetModelName(&name.mString);
    HeldProduct product(record->AsOccupant()); // the placement is asked again below, as the original does
    SGCountedRef found;
    FindModel(As<nTSSG::cITSSGSystem>(CachedServiceGetter<ts2_rva_10cc458, kSgSystemIdA, kSgSystemIdB>()), name.mString.ToChar(),
              product.mGroupOrNull, found);
    if (found.mObject && TreeNode(found.mObject)->HasChildren()) {
        auto *model = static_cast<cIGZUnknown *>(nGZSceneGraph::TransformOfChild(TreeNode(found.mObject)));
        CountedLocal heldModel(model);
        SGCountedRef shape;
        if (shape.Resolve(model, kShapeNodeIid)) {
            TreeNode(found.mObject)->RemoveChild(TreeNode(shape.mObject));
        } else {
            AssignCounted(shape, static_cast<cIGZUnknown *>(nGZSceneGraph::ShapeRefOfNodeOrChild(TreeNode(model))));
            TreeNode(model)->RemoveChild(TreeNode(shape.mObject));
        }
        Renderable(shape.mObject)->AddLayer("Props");
        auto *scene = static_cast<cISceneManager *>(nTSSG::GetCachedSceneManager());
        SGCountedRef node;
        MakeCounted(node, kFaceCNodeClass, kFaceCNodeIid);
        scene->AddChildNode(TreeNode(node.mObject), TreeNode(shape.mObject));
        ifaces::cITSNHoodOccupant *at = record->AsOccupant();
        float base[3];
        at->GetPosition(base);
        float offset[3];
        faceC->GetModelPosition(offset);
        float position[3] = {base[0] + offset[0], base[1] + offset[1], base[2] + offset[2]};
        Transform(node.mObject)->SetTranslation(position);
        float rotation[4] = {0.0f, 0.0f, 0.0f, 1.0f}; // the identity, the occupant's rotation written over it
        faceC->GetModelRotation(rotation);
        Transform(node.mObject)->SetRotation(rotation);
        AttachOccupantNode(As<cIGZUnknown>(at), node.mObject);
        at->SetNode(nullptr);
    }
    return true;
}

// 0x2a69b0 (ret 4, EH): a road occupant (face 0xabd4c3f4). A builder (class 0x7ba3838c) and a mesh (0x9bffc10d, counted
// through its virtual base) make the road's quad: subset "subset0", the occupant's four vertices (slot 5: position, texture
// coordinate) and the two triangles of the quad, each with its normal (0x2a5900) and corner indices; a part
// (0xfc6eb1f7) takes the builder, named "neighborhood-roads-<hood>-<id>" (0xaed340). A group node gets the part, then one
// part per piece the occupant hands out (slots 15, 16: a triangle with its own builder, mesh and part, named
// "neighborhood-roads-<piece id>"). The group gets priority 999 (0xaeb070) and "Props", and is attached to the occupant's
// placement (0x2a53f0, SetNode(0) slot 10). False when a builder, mesh or part is refused (a piece's too: the rest is skipped).
bool cNHoodOccupantManager::AddRoadOccupant(cIGZUnknown *occupant)
{
    auto *road = As<ifaces::cITSNHoodRoadOccupant>(occupant);
    SGCountedRef builder;
    MakeCounted(builder, kRoadBuilderClass, kLayerBuilderIid);
    if (!builder.mObject) return false;
    HeldMesh quadMesh;
    if (!quadMesh.Create()) return false;
    nGZSceneGraph::cIIndexedMeshBuilder *mesh = quadMesh.mMesh;
    static_cast<nGZSceneGraph::cIGeometryNode *>(builder.mObject)->AddPart(quadMesh.Builder());
    mesh->Reset(false);
    mesh->SetGroupName("subset0");
    RoadVertex quad[4];
    road->GetQuad(quad);
    for (RoadVertex &v : quad) {
        mesh->AddPosition(v.mPosition);
        mesh->AddTexCoord(v.mTexCoord, 0);
    }
    for (uint32_t face = 0; face < 2; ++face) {
        const uint32_t *corner = kQuadTriangles + face * 3;
        float normal[3];
        TriangleNormal(normal, quad[corner[0]].mPosition, quad[corner[1]].mPosition,
            quad[corner[2]].mPosition);
        mesh->AddNormal(normal);
        mesh->MarkUnknown();
        for (int i = 0; i < 3; ++i) mesh->AddPositionIndex(corner[i]);
        for (int i = 0; i < 3; ++i) mesh->AddNormalIndex(face);
        for (int i = 0; i < 3; ++i) mesh->AddTexCoordIndex(corner[i], 0);
        mesh->CommitGroup();
    }
    mesh->Finish();
    SGCountedRef part;
    MakeCounted(part, kFloraChildClass, kFloraChildIid);
    if (!part.mObject) return false;
    SGString name;
    name.mString.Sprintf("neighborhood-roads-%s-%08x", mNeighborhoodName.mString.ToChar(), road->GetRoadType());
    static_cast<cIShape *>(part.mObject)->AddPart(builder.mObject, 0);
    nGZSceneGraph::BindNamedBuilderItems(name.mString.ToChar(), builder.mObject, part.mObject);
    SGCountedRef group;
    MakeCounted(group, kGroupNodeClass, kShapeNodeIid);
    ShapeRef(group.mObject)->AddShape(static_cast<cIShape *>(part.mObject));
    const uint32_t pieces = road->GetPieceCount();
    for (uint32_t index = 0; index < pieces; ++index) {
        RoadPiece piece;
        if (!road->GetPiece(index, &piece)) continue;
        SGCountedRef pieceBuilder;
        MakeCounted(pieceBuilder, kRoadBuilderClass, kLayerBuilderIid);
        if (!pieceBuilder.mObject) return false;
        HeldMesh pieceMesh;
        if (!pieceMesh.Create()) return false;
        SGCountedRef piecePart;
        MakeCounted(piecePart, kFloraChildClass, kFloraChildIid);
        if (!piecePart.mObject) return false;
        nGZSceneGraph::cIIndexedMeshBuilder *triangle = pieceMesh.mMesh;
        static_cast<nGZSceneGraph::cIGeometryNode *>(pieceBuilder.mObject)->AddPart(pieceMesh.Builder());
        triangle->Reset(false);
        triangle->SetGroupName("subset0");
        float normal[3];
        TriangleNormal(normal, piece.mPosition[0], piece.mPosition[1], piece.mPosition[2]);
        triangle->AddNormal(normal);
        for (int i = 0; i < 3; ++i) {
            triangle->AddPosition(piece.mPosition[i]);
            triangle->AddTexCoord(piece.mTexCoord[i], 0);
        }
        triangle->MarkUnknown();
        for (uint32_t i = 0; i < 3; ++i) {
            triangle->AddPositionIndex(i);
            triangle->AddNormalIndex(0);
            triangle->AddTexCoordIndex(i, 0);
        }
        triangle->CommitGroup();
        triangle->Finish();
        SGString pieceName;
        pieceName.mString.Sprintf("neighborhood-roads-%08x", piece.mId);
        static_cast<cIShape *>(piecePart.mObject)->AddPart(pieceBuilder.mObject, 0);
        nGZSceneGraph::BindNamedBuilderItems(pieceName.mString.ToChar(), pieceBuilder.mObject, piecePart.mObject);
        ShapeRef(group.mObject)->AddShape(static_cast<cIShape *>(piecePart.mObject));
        // leaving: the name, the part, the mesh, the builder
    }
    nGZSceneGraph::SetLayerTagInTree(TreeNode(group.mObject), kMergedLayerPriority);
    Renderable(group.mObject)->AddLayer("Props");
    ifaces::cITSNHoodOccupant *record = road->AsOccupant();
    AttachOccupantNode(As<cIGZUnknown>(record), group.mObject);
    record->SetNode(nullptr);
    return true;
    // leaving: the group, the name, the part, the mesh, the builder
}

} // namespace nTSSG
