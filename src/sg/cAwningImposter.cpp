// nTSSG::cAwningImposter: the lot imposter's awning parts (src/sg/cAwningImposter.h; lane 261129m, scenegraph row
// LT2a2c). Built for speed (/O2), as the original; the rotation is math::Quaternion::FromAxisHalfAngle's (the original's
// inline copy: float products, a double square root, sine and cosine).
#include "sg/cAwningImposter.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSSGSystem.h"
#include "misc/Quaternion.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZString.h"
#include "sg/AwningTileQueries.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SgSystemService.h"
#include "sg/cLotImposterDisplay.h" // FirstShapeOfSubtree
#include "sg/cShapeRefNode.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSCatalog.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

#include <cstdint>

namespace nTSSG {

namespace {

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nTSWorld::WorldPair;
using nTSWorld::WorldTile;

constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr uint32_t kCompositionNodeIid = 0x4512dd13; // what FindModel asks the model for (cICompositionTreeNode)

// The axis the awning turns about (0x1010bb0, read by Place and PlacePosts only).
constexpr float kTurnAxis[3] = {0.0f, 0.0f, 1.0f};

// A counted reference a getter fills (the out argument starts null); released when it goes.
template <class T> struct Counted {
    T *mObject = nullptr;
    Counted() = default;
    Counted(const Counted &) = delete;
    Counted &operator=(const Counted &) = delete;
    ~Counted()
    {
        if (mObject) reinterpret_cast<cIGZUnknown *>(mObject)->Release();
    }
    T **Out() { return &mObject; }
    void **OutVoid() { return reinterpret_cast<void **>(&mObject); }
};

// The product's face 2 (cITSProduct, its virtual base: vbtable entry 2; the faces, cTSCatalog.h "Products").
class cITSProductText : public vtable_detail::Pad<18> {
public:
    // 18 (0xc1ed45): the text of the product's name (forwarded to the name string's slot 5).
    virtual const char *GetNameText() = 0;
};

cITSProductText *ProductFace(void *awning)
{
    auto *const at = static_cast<uint8_t *>(awning) + 4;
    return reinterpret_cast<cITSProductText *>(at + (*reinterpret_cast<const int32_t *const *>(at))[2]);
}

// One model by name through the SG system (cTSSGSystem::FindModel, slot 23; ret 0x18). The product's name text is
// asked afresh for each lookup, before the call.
void FindModel(ifaces::cITSSGSystem *system, const cRZString &name, void *awning, cIGZUnknown **out)
{
    // The original passes the answer as FindModel's sixth argument, which FindModel does not read.
    ProductFace(awning)->GetNameText();
    system->FindModel(const_cast<char *>(name.mString.c_str()), nullptr, nullptr, kCompositionNodeIid,
                      reinterpret_cast<void **>(out), 0);
}

// One placed part: a shape-ref node from the framework (class 0x65245517) holding `model`'s first shape; Show puts it
// at `position` turned by `rotation` and adds it to `scene`. The node and the shape are held until the part goes (the
// shape released first). ORIGINAL-BUG: neither the new node nor `scene` is checked before use.
struct Part {
    Counted<cIShapeRefNode> mNode;
    Counted<cIGZUnknown> mShape;

    explicit Part(cIGZUnknown *model)
    {
        GZCOM()
            ->GetClassObject(kShapeRefNodeClass, cIShapeRefNode::kIid, mNode.OutVoid());
        FirstShapeOfSubtree(model, mShape.Out());
        mNode.mObject->AddShape(reinterpret_cast<cIShape *>(mShape.mObject)); // receiver: cIShapeRefNode (slot 94)
    }
    void Show(cIGZUnknown *scene, const float *position, const math::Quaternion &rotation)
    {
        mNode.mObject->SetTransformParts(position, &rotation.x);              // receiver: cITransformNode (slot 62)
        reinterpret_cast<cICompositionTreeNode *>(scene)->AddChild(mNode.mObject); // receiver: the scene node (slot 45)
    }
};

} // namespace

bool __cdecl cAwningImposter::LoadShapes(const WorldPair *pair, const int32_t *kind, cIGZUnknown **model,
                                         cIGZUnknown **poleModel)
{
    // ifaces::cITSCatalog (generated) and ts/cTSCatalog.h's cITSCatalog are the same face.
    auto *const catalog = reinterpret_cast<cITSCatalog *>(TSGlobals()->GetCatalog());
    void *const awning = catalog->FindAwningByKey(pair->first);
    if (!awning) return false;
    auto *const product = static_cast<cITSProductAwning *>(awning);
    const char *const modelName = product->GetModelName(*kind);
    const char *const poleName = product->GetPoleModelName();
    cRZString pole, shape;
    pole.Sprintf("%s%s", poleName, "LOD90");
    shape.Sprintf("%s%s", modelName, "LOD90");
    auto *const system = static_cast<ifaces::cITSSGSystem *>(GetCachedStateService());
    if (poleName) FindModel(system, pole, awning, poleModel);
    if (modelName) FindModel(system, shape, awning, model);
    return *model && *poleModel;
}

void cAwningImposter::PlacePosts(const WorldTile *tile, const WorldPair *, cIGZUnknown *poleModel)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    EdgePoints points;
    worldlot::TileEdgeQuery(tile, world, &points);
    const math::Quaternion upright = math::Quaternion::FromAxisHalfAngle(kTurnAxis, 0.0);
    for (const nTSWorld::LayerVertex &pt : points) {
        Part post(poleModel);
        float position[3];
        worldmath::WithGroundHeight(position, &pt.x); // after the shape goes in, as the original
        post.Show(mNode, position, upright);
    }
}

bool cAwningImposter::Place(const WorldTile *tile, const WorldPair *pair, cIGZUnknown *node)
{
    cIGZUnknown *const old = mNode;
    if (node != old) {
        if (node) node->AddRef();
        mNode = node;
        if (old) old->Release();
    }
    // ORIGINAL-BUG: an index of 40 or more writes neither the kind nor the turns, and the original reads both anyway
    // (leftover stack words). Here the kind is then -1 and the turns zero.
    int32_t kind = -1;
    int32_t turns = 0;
    worldlot::AwningKindAndTurns(pair->second, &kind, &turns);
    if (kind == kAwningEdged) {
        EdgePoints points;
        worldlot::TileEdgeQuery(tile, worldsvc::CachedWorldDB(), &points);
        if (!points.empty()) kind = kAwningEdgedWithPoles;
    }
    float position[3];
    worldmath::TileCentreOnGround(position, reinterpret_cast<const int32_t *>(tile));
    const float angle = static_cast<float>(turns / 2) * kHalfPi;
    const math::Quaternion rotation = math::Quaternion::FromAxisHalfAngle(kTurnAxis, static_cast<double>(angle * 0.5f));
    Counted<cIGZUnknown> poleModel, model; // the model released first
    if (!LoadShapes(pair, &kind, model.Out(), poleModel.Out())) return false;
    Part awning(model.mObject);
    awning.Show(mNode, position, rotation);
    if (kind == kAwningWithPoles8 || kind == kAwningWithPoles5 || kind == kAwningEdged) PlacePosts(tile, pair, poleModel.mObject);
    return true; // the awning's part let go of before the models
}

} // namespace nTSSG
