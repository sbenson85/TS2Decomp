// nTSSG::cLotSkirt's build (lane 261112t, row LT1a4; see sg/cLotSkirt.h): the cILotSkirt face's slot 5 (0x2fc5f0), which
// runs the stages (src/sg/cLotSkirtBuild.cpp, cLotSkirtStages.cpp, cLotSkirtStrips.cpp, cLotSkirtSea.cpp, cLotSkirtMesh.cpp)
// and makes the overlay, and the layer walk 0x2f72c0 it calls on the plain tile mesh.
#include "sg/cLotSkirt.h"

#include "ifaces/cILotImposterDisplay.h"
#include "rz/StaticGetters.h"           // GZCOM
#include "sg/SGNodeInterfaces.h"        // cICompositionTreeNode, cIRenderableNode
#include "sg/SGTreeCode.h"              // NodeTransformChanged
#include "sg/SGUtilities.h"             // SetLayerBitsInTree, SetFlagInTree
#include "sg/SgSystemService.h"         // GetCachedStateService
#include "sg/cOverlayNode.h"            // cOverlayNode, cIOverlayNode
#include "sg/cRenderGroupNameIterator.h" // RenderGroupRegistry
#include "sg/cSceneManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cTerrainOverlayGeometry.h" // cLotSkirtOverlayGeometry
#include "ts/cTSOverlayManager.h"

#include <cstdint>
#include <vector>

namespace nTSSG {

namespace {

using nGZSceneGraph::cICompositionTreeNode;

constexpr uint32_t kRenderGroupClass = 0x65246462;  // the render group node the framework makes (+0xe8)
constexpr uint32_t kRenderGroupIid = 0xe51c10f5;
constexpr char kPracticalText[] = "Practical";                  // verified 0xdb3898
constexpr char kLotSkirtText[] = "LotSkirt";                    // verified 0xdb607c
constexpr char kNoShadowText[] = "NoHMShadow";                  // verified 0xdb0774
constexpr char kReflectedText[] = "VisibleInWaterReflection";   // verified 0xdb34f4
constexpr uint32_t kTreeFlag = 0x1a;                // SetFlagInTree's bit on the render group's tree
constexpr uint32_t kRenderableFlag = 4;             // a node's TestFlag bit: it draws (a cIRenderableNode)
constexpr uint32_t kOverlayKind = 8;                // the system's slot 45 argument: the skirt's overlay generator
constexpr float kTileSize = 10.0f;                  // 0xda8658 (the area's origin scale and its tile size, pushed as 0x41200000)

// A material name member as the cIGZString the stages take (the string object itself; its vtable is the first word).
cIGZString *Named(cRZString &name) { return reinterpret_cast<cIGZString *>(&name); }

// A local reference released (and nulled) before a stage writes it again, as the original does with each out.
template <class T> void ReleaseLocal(T *&local)
{
    if (T *const old = local) {
        local = nullptr;
        static_cast<cIGZUnknown *>(old)->Release();
    }
}
template <class T> void ReleaseLocal(SkirtPtr<T> &local)
{
    if (T *const old = local.Get()) {
        local = nullptr;
        static_cast<cIGZUnknown *>(old)->Release();
    }
}

// The counted assignment of +0x138: nothing when equal; else the new one counted, stored, the old one released.
void AssignOverlay(void *&member, void *value)
{
    void *const old = member;
    if (value == old) return;
    if (value) static_cast<cIGZUnknown *>(value)->AddRef();
    member = value;
    if (old) static_cast<cIGZUnknown *>(old)->Release();
}

} // namespace

// 0x2f72c0.
void __cdecl AddLayerToRenderables(cICompositionTreeNode *node, const char *name)
{
    if (node->TestFlag(kRenderableFlag)) static_cast<nGZSceneGraph::cIRenderableNode *>(node)->AddLayer(name);
    const nGZSceneGraph::cChildRange range = node->GetChildren();
    for (cICompositionTreeNode *child = range.mCurrent; child != range.mEnd; child = child->GetNextSibling())
        AddLayerToRenderables(child, name);
}

// 0x2fc5f0.
void cLotSkirtFace::Build()
{
    cLotSkirt *const skirt = Skirt();
    if (!skirt->mShown) return;
    skirt->SetUpMaterial();
    skirt->BuildHeights();
    skirt->ClassifyTiles();

    if (!skirt->mRenderGroup) {
        cIGZCOM *const framework = GZCOM();
        ReleaseLocal(skirt->mRenderGroup);
        if (static_cast<uint8_t>(framework->GetClassObject(kRenderGroupClass, kRenderGroupIid, skirt->mRenderGroup.Out())) != 0) {
            auto *const owner = static_cast<cISceneManager *>(
                static_cast<cITSSGSystem *>(GetCachedStateService())->GetSceneManager());
            owner->AddNode(skirt->mRenderGroup);
        }
    }

    void *plainMesh = nullptr, *flaggedMesh = nullptr, *remainderMesh = nullptr;
    {
        LotEntryMap *lots = nullptr;
        auto *const lotSource = static_cast<ifaces::cILotImposterDisplay *>(
            static_cast<cITSSGSystem *>(GetCachedStateService())->GetLotImposterDisplay());
        const uint32_t lotCount = lotSource->SecondMap(&lots);

        cLotSkirt::TileSet flagged;
        const auto *const tilesBegin = static_cast<const cLotSkirt::Tile *>(skirt->mFlaggedTiles.mBegin);
        const auto *const tilesEnd = static_cast<const cLotSkirt::Tile *>(skirt->mFlaggedTiles.mEnd);
        for (const cLotSkirt::Tile *t = tilesBegin; t != tilesEnd; ++t) flagged.insert({t->x, t->z});

        if (lotCount != 0) {
            // The lots' own terrain takes the flagged tiles under them out of the set; the rest get their own mesh.
            ReleaseLocal(flaggedMesh);
            skirt->BuildLotsMesh(Named(skirt->mFlaggedMaterial), lots, &flagged, &flaggedMesh);
            if (!flagged.empty()) {
                std::vector<cLotSkirt::Tile> rest(flagged.size());
                cLotSkirt::Tile *out = rest.data();
                for (const auto &tile : flagged) *out++ = {tile.first, tile.second};
                const SkirtVectorSpan span{rest.data(), rest.data() + rest.size(), rest.data() + rest.capacity()};
                ReleaseLocal(remainderMesh);
                skirt->BuildTileMesh(&span, Named(skirt->mFlaggedMaterial), &remainderMesh);
            }
        } else {
            ReleaseLocal(flaggedMesh);
            skirt->BuildTileMesh(&skirt->mFlaggedTiles, Named(skirt->mFlaggedMaterial), &flaggedMesh);
        }
        ReleaseLocal(plainMesh);
        skirt->BuildTileMesh(&skirt->mPlainTiles, Named(skirt->mPlainMaterial), &plainMesh);
        skirt->BuildRoadMesh();
        skirt->BuildSea();
        skirt->BuildBoundaryClip();

        if (skirt->mRenderGroup) {
            nGZSceneGraph::SetLayerBitsInTree(skirt->mRenderGroup, 0, 0xffffffffu);
            uint32_t layers = 0;
            layers |= 1u << (nGZSceneGraph::RenderGroupRegistry()->BitOfName(kPracticalText) & 31);
            layers |= 1u << (nGZSceneGraph::RenderGroupRegistry()->BitOfName(kLotSkirtText) & 31);
            layers |= 1u << (nGZSceneGraph::RenderGroupRegistry()->BitOfName(kNoShadowText) & 31);
            nGZSceneGraph::SetLayerBitsInTree(skirt->mRenderGroup, layers, 0);
            nGZSceneGraph::SetFlagInTree(skirt->mRenderGroup, kTreeFlag, 1);
        }
        // The plain tile mesh (BuildTileMesh's face 0xa516cd10 of its shape-reference node) is seen in the water.
        if (plainMesh) AddLayerToRenderables(static_cast<cICompositionTreeNode *>(plainMesh), kReflectedText);

        if (void *const generator = static_cast<cITSSGSystem *>(GetCachedStateService())->GetOverlayManager(kOverlayKind)) {
            const float x = static_cast<float>(skirt->mMinX) * kTileSize;
            const float z = static_cast<float>(skirt->mMinZ) * kTileSize;
            const int32_t width = static_cast<int32_t>(static_cast<uint32_t>(skirt->mMaxX) - static_cast<uint32_t>(skirt->mMinX) + 1);
            const int32_t depth = static_cast<int32_t>(static_cast<uint32_t>(skirt->mMaxZ) - static_cast<uint32_t>(skirt->mMinZ) + 1);
            static_cast<cITSOverlayManager *>(generator)->SetGrid(x, z, kTileSize, width, depth);

            void *const nodeMemory = ::operator new(cOverlayNode::kSize);
            cOverlayNode *const node =
                nodeMemory ? cOverlayNodeAdapters::Construct(static_cast<cOverlayNode *>(nodeMemory), nullptr) : nullptr;
            AssignOverlay(skirt->mOverlay, static_cast<cIOverlayNode *>(node));

            // Constructed through the hooked constructor's entry (`new (memory) cLotSkirtOverlayGeometry`), as the node
            // above, so the tests can stand it in. The skirt is handed over even on null memory, as the image does
            // (operator new never answers null here).
            void *const geometryMemory = ::operator new(cLotSkirtOverlayGeometry::kSize);
            cLotSkirtOverlayGeometry *const geometry =
                geometryMemory ? cTerrainOverlayGeometryAdapters::ConstructLot(
                                     static_cast<cLotSkirtOverlayGeometry *>(geometryMemory), nullptr)
                               : nullptr;
            geometry->SetSkirt(reinterpret_cast<cILotSkirt *>(this)); // the face (+8)

            static_cast<cIOverlayNode *>(skirt->mOverlay)->Init();
            static_cast<cIOverlayNode *>(skirt->mOverlay)->SetGeometry(static_cast<cIOverlayGeometry *>(geometry));
            static_cast<cIOverlayNode *>(skirt->mOverlay)->SetGenerator(static_cast<cIOverlayGenerator *>(generator));
            cIOverlayNode *const overlay = static_cast<cIOverlayNode *>(skirt->mOverlay);
            auto *const owner = static_cast<cISceneManager *>(
                static_cast<cITSSGSystem *>(GetCachedStateService())->GetSceneManager());
            owner->AddNodeToFrame(static_cast<cICompositionTreeNode *>(overlay->GetNode()), 0);
            nGZSceneGraph::NodeTransformChanged(
                static_cast<cICompositionTreeNode *>(static_cast<cIOverlayNode *>(skirt->mOverlay)->GetNode()));
        }
    }
    if (remainderMesh) static_cast<cIGZUnknown *>(remainderMesh)->Release();
    if (flaggedMesh) static_cast<cIGZUnknown *>(flaggedMesh)->Release();
    if (plainMesh) static_cast<cIGZUnknown *>(plainMesh)->Release();
}

} // namespace nTSSG
