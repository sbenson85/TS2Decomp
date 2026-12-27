// nTSSG::cLotImposterDisplay (lane 261112j, scenegraph row LT2c3b): one lot's imposter scene nodes built for its entry
// (BuildLot). See sg/cLotImposterDisplay.h.
#include "sg/cLotImposterDisplay.h"
#include "sg/cLotImposter.h"
#include "sg/cNHoodTerrain.h"

#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSWeatherInfo.h"
#include "ifaces/PersistResourceManager.h"
#include "rz/ServiceGetters.h"           // CachedServiceGetter (the persist system)
#include "rz/Singleton_20ddfb.h"         // TSGlobals
#include "rz/StaticGetters.h"            // GZCOM
#include "rz/cRZString.h"
#include "rz/cRZStringSub.h"             // Mid
#include "sg/SGNodeInterfaces.h"         // cChildRange
#include "sg/SGUtilities.h"              // SetLayerTagInTree, SetLayerBitsInTree
#include "sg/cRenderGroupNameIterator.h" // RenderGroupRegistry
#include "sg/cSGResource.h"
#include "sg/cTSSGSystem.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"

TS2_OWNED_STATIC(cRZString, 10d8f68); // the lot model name handed to the system's slot 40 builder (lot kind not 1)
TS2_OWNED_STATIC(cRZString, 10d8f88); // the same for lot kind 1

namespace nTSSG {
namespace {

void ReleaseIf(cIGZUnknown *ref)
{
    if (ref) ref->Release();
}

// Empties a counted slot (cleared first, then released).
void ResetSlot(cIGZUnknown **slot)
{
    cIGZUnknown *const old = *slot;
    if (old) {
        *slot = nullptr;
        old->Release();
    }
}

// Counts `next` into a counted slot, then releases what it held; nothing when they are the same.
void AssignSlot(cIGZUnknown **slot, cIGZUnknown *next)
{
    cIGZUnknown *const old = *slot;
    if (next == old) return;
    if (next) next->AddRef();
    *slot = next;
    if (old) old->Release();
}

// The director framework's slot 3 into a counted slot (emptied first, after the framework is fetched).
bool CreateInto(uint32_t classId, uint32_t iid, cIGZUnknown **out)
{
    cIGZCOM *const framework = GZCOM();
    ResetSlot(out);
    return static_cast<uint8_t>(framework->GetClassObject(classId, iid, out)) != 0;
}

nGZSceneGraph::cICompositionTreeNode *TreeNode(cIGZUnknown *node)
{
    return reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(node);
}

uint32_t BitOf(const char *group) { return 1u << (nGZSceneGraph::RenderGroupRegistry()->BitOfName(group) & 31); }

cIGZUnknown *FirstChild(cIGZUnknown *node)
{
    return As<nGZSceneGraph::cICompositionTreeNode>(node)->GetChildren().mCurrent;
}

ifaces::cITSPersistSystem *PersistSystem()
{
    return As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

cRZString *DefaultLotModel() { return &ts2_rva_10d8f68; }
cRZString *Kind1LotModel() { return &ts2_rva_10d8f88; }

// QueryInterface with a typed out-pointer: cIGZUnknown::QueryInterface takes void **, whereas
// LotImposterDisplay_BuildLot logs the out-pointer address (requiring entry->refs[1].Address() to be passed directly
// rather than a stack local).
class TypedQuerySlot {
public:
    virtual bool QueryInterfaceTyped(uint32_t iid, cIGZUnknown **out) = 0; // 0
};

// Ids and slots.
constexpr uint32_t kCreatorClass = 0x4d892b0b;      // what says whether the lot has a model and gives its tree
constexpr uint32_t kCreatorIid = 0xad892b02;
constexpr uint32_t kGroupClass = 0xe519c933;        // the two groups the tree's non-shape children are sorted into
constexpr uint32_t kGroupIid = 0xe519c92c;
constexpr uint32_t kShapeIid = 0xa516cd10;
constexpr uint32_t kImposterClass = 0x65246462;     // refs[1] with a tree
constexpr uint32_t kImposterIid = 0xe51c10f5;
constexpr uint32_t kShadowClass = 0x65245517;       // refs[2] in 3D
constexpr uint32_t kTag3d = 999;
constexpr const char *kWeatherLight = "WeatherLight";
constexpr const char *kPractical = "Practical";
constexpr const char *kWeatherMark = "SWX";

// Whether the child's group name goes to the second group: with weather, a name holding "SWX" or naming a tree.
bool SecondGroup(uint32_t weather, const char *name)
{
    bool second = false;
    if (weather != 0 && name) {
        cRZString text(name);
        const int32_t at = text.Find(kWeatherMark, 0u, false);
        if (at >= 0) {
            const uint32_t length = text.Strlen();
            const char *const chars = text.ToChar();
            cRZString copy;
            copy.mString.assign(chars, length);
            cRZString mark;
            Sub(copy).Mid(&mark, static_cast<uint32_t>(at), 5u);
            second = true;
        } else {
            cRZString tree(name);
            second = cLotImposterDisplay::HasTree(tree.AsInterface());
        }
    }
    return second;
}

} // namespace

// 0x2af4d0.
bool cLotImposterDisplay::BuildLot(cIGZUnknown *rawLot, LotEntry *entry)
{
    if (!rawLot) return false;
    auto *const lot = static_cast<cITSLotInfo *>(rawLot);
    auto *const part = static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo());
    AssignSlot(entry->refs[0].Address(), lot);
    ResetSlot(entry->refs[1].Address());
    ResetSlot(entry->refs[2].Address());
    ResetSlot(entry->refs[3].Address());
    ResetSlot(entry->refs[4].Address());
    lot->GetOrigin(&entry->mOriginX, &entry->mOriginY);
    entry->m20 = 1;
    entry->m21 = 0;
    entry->m24 = static_cast<int32_t>(part->GetRotation());
    entry->mInScene = 0;

    cIGZUnknown *creator = nullptr;
    CreateInto(kCreatorClass, kCreatorIid, &creator);
    auto *const weatherSource = As<ifaces::cITSWeatherInfo>(As<ifaces::cITSGlobals>(TSGlobals())->GetWeatherInfo());
    if (weatherSource) weatherSource->AddRef();
    uint32_t weather = 0;
    if (weatherSource && static_cast<int32_t>(weatherSource->GetPrecipitationKind()) == 1)
        weather = weatherSource->GetPrecipitationIntensity();

    cIGZUnknown **const tree = entry->refs[3].Address();
    auto *const imposterModel = static_cast<cILotImposter *>(creator);
    if (imposterModel && imposterModel->Load(static_cast<uint32_t>(lot->GetLotNumber()))) {
        AssignSlot(tree, As<cIGZUnknown>(imposterModel->GetSceneNode()));
        if (*tree) {
            auto *const treeNode = As<nGZSceneGraph::cICompositionTreeNode>(*tree);
            cIGZUnknown *first = nullptr, *second = nullptr;
            CreateInto(kGroupClass, kGroupIid, &first);
            CreateInto(kGroupClass, kGroupIid, &second);
            treeNode->GetChildren();
            cIGZUnknown *kept = nullptr;
            while (treeNode->HasChildren()) {
                cIGZUnknown *const child = FirstChild(*tree);
                if (child) child->AddRef();
                treeNode->RemoveChild(As<nGZSceneGraph::cICompositionTreeNode>(child));
                void *shapeRaw = nullptr;
                // ORIGINAL-BUG: the child is asked for its faces without a null check.
                if (child->QueryInterface(kShapeIid, &shapeRaw)) {
                    AssignSlot(&kept, static_cast<cIGZUnknown *>(shapeRaw));
                } else {
                    void *groupRaw = nullptr;
                    auto *const childNode = As<nGZSceneGraph::cICompositionTreeNode>(child);
                    if (!child->QueryInterface(kGroupIid, &groupRaw) && childNode->HasChildren()) {
                        cIGZUnknown *const grandchild = FirstChild(child);
                        if (grandchild) {
                            auto *groupPtr = static_cast<cIGZUnknown *>(groupRaw);
                            ResetSlot(&groupPtr);
                            groupRaw = groupPtr;
                            grandchild->QueryInterface(kGroupIid, &groupRaw);
                        }
                    }
                    auto *const group = static_cast<cIGZUnknown *>(groupRaw);
                    const char *const name = group ? As<nGZSceneGraph::cIObjectGraphNode>(group)->GetTag() : nullptr;
                    // ORIGINAL-BUG: the group nodes are used without null checks.
                    As<nGZSceneGraph::cICompositionTreeNode>(SecondGroup(weather, name) ? second : first)
                        ->AddChild(childNode);
                    ReleaseIf(group);
                }
                ReleaseIf(static_cast<cIGZUnknown *>(shapeRaw));
                ReleaseIf(child);
            }
            cIGZUnknown *mergedFirst = nullptr;
            if (MergeShapes(first, &mergedFirst)) {
                if (weather != 0) As<nGZSceneGraph::cIRenderableNode>(mergedFirst)->AddLayer(kWeatherLight);
                treeNode->AddChild(As<nGZSceneGraph::cICompositionTreeNode>(mergedFirst));
            }
            cIGZUnknown *mergedSecond = nullptr;
            if (MergeShapes(second, &mergedSecond))
                treeNode->AddChild(As<nGZSceneGraph::cICompositionTreeNode>(mergedSecond));
            // ORIGINAL-BUG: a tree without a shape child leaves `kept` null, which GroupChildren faults on.
            GroupChildren(kept);
            if (weather != 0) nGZSceneGraph::SetLayerBitsInTree(TreeNode(kept), BitOf(kWeatherLight), 0);
            treeNode->AddChild(As<nGZSceneGraph::cICompositionTreeNode>(kept));
            auto *const resource = As<nGZSceneGraph::cIResourceNode>(*tree)->GetResource();
            auto *const manager = PersistSystem()->GetResourceManager();
            cGZPersistResourceKey key;
            manager->ForgetResource(resource->CopyKeyTo(&key));
            ReleaseIf(mergedSecond);
            ReleaseIf(mergedFirst);
            ReleaseIf(kept);
            ReleaseIf(second);
            ReleaseIf(first);
        }
        entry->mHasImposter = imposterModel->HasImposter();
    }

    cIGZUnknown **const imposter = entry->refs[1].Address();
    if (*tree) {
        if (CreateInto(kImposterClass, kImposterIid, imposter))
            As<nGZSceneGraph::cICompositionTreeNode>(*imposter)->AddChild(
                As<nGZSceneGraph::cICompositionTreeNode>(*tree));
        if (m3d) {
            cIGZUnknown **const shadow = entry->refs[2].Address();
            CreateInto(kShadowClass, kShapeIid, shadow);
            // ORIGINAL-BUG: the shadow node is used without a null check.
            As<nGZSceneGraph::cICompositionTreeNode>(*shadow)->SetFlag(0x16u, true);
            nGZSceneGraph::SetLayerTagInTree(TreeNode(*shadow), kTag3d);
        }
    } else {
        int32_t bounds[4];
        lot->GetInnerBounds(bounds);
        const LotTileRect rect{bounds[0], bounds[1], bounds[2], bounds[3]};
        auto *const system = static_cast<cITSSGSystem *>(GetCachedStateService());
        auto *const builder =
            system ? static_cast<cINHoodTerrain *>(system->GetNHoodTerrain()) : nullptr;
        if (builder) {
            entry->m21 = 1;
            cIGZUnknown *built = nullptr;
            cRZString *const model =
                static_cast<int32_t>(static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo())->GetLotType()) == 1
                    ? Kind1LotModel()
                    : DefaultLotModel();
            if (builder->BuildLotOutline(reinterpret_cast<const NHoodTerrainRect *>(&rect), 0.0f, 0u, model->AsInterface(),
                                         reinterpret_cast<nGZSceneGraph::cIShapeRefNode **>(&built))) {
                As<nGZSceneGraph::cICompositionTreeNode>(built)->SetFlag(0x15u, false);
                ResetSlot(imposter);
                reinterpret_cast<TypedQuerySlot *>(built)->QueryInterfaceTyped(kImposterIid, imposter);
            }
            ReleaseIf(built);
        }
    }
    if (*imposter) {
        if (m3d) nGZSceneGraph::SetLayerTagInTree(TreeNode(*imposter), kTag3d);
        else nGZSceneGraph::SetLayerBitsInTree(TreeNode(*imposter), BitOf(kPractical), 0);
    }
    const bool built = *imposter != nullptr;
    ReleaseIf(reinterpret_cast<cIGZUnknown *>(weatherSource));
    ReleaseIf(creator);
    return built;
}

} // namespace nTSSG
