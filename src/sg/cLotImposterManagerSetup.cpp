// nTSSG::cLotImposterManager: the generation's set-up steps (lane 261112c, scenegraph row LT2b2c; sg/cLotImposterManager.h):
// the slice heights (0x3691a0), the lot's images (0x366670) and the scene objects' definitions (0x364cd0).
#include "sg/RoofFaces.h"
#include "sg/cLotImposterManager.h"

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cGZAny.h"                            // gz::AnyBoolean
#include "gz/cGZPersistResourceKeyFilterByType.h" // the image keys' filter
#include "gz/cIGZCOM.h"
#include "gz/cIGZPropertySet.h"                   // GZServiceString
#include "gz/cIGZString.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cIGZPropertySetString.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSLotInfo.h"
#include "misc/SmallVirtuals.h"   // cBranchNodesIIDFilter's vtable 0xe7cf54, cObjectImposterFilter
#include "misc/UtilitiesE.h"     // GetCachedQueriedObject (the material manager)
#include "rz/ServiceGetters.h"   // GetCachedPersistResourceManager
#include "rz/Singleton_20ddfb.h" // RZFramework, ScopedRef
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StaticGetters2.h"   // GetGameStateController
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h" // cITransformNode, cIResourceNode, cIRenderableNode
#include "sg/cImposterSliceRecord.h"
#include "sg/cLotImposter.h"     // LoadImposterResources
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cSceneGraphSystem.h" // cISceneNodeIterator
#include "sg/cSceneManager.h"
#include "sg/cTextureManager.h"  // ResolveResourceName
#include "ts/cTSPersistResKeyList.h"
#include "world/WorldLotQueries.h"

#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

namespace nTSSG {
namespace {

// The settings service (a cIGZPropertySetString) the slice heights ask.
constexpr uint32_t kSettingsService = 0x0ac1887e;
constexpr uint32_t kSettingsIid = 0x4bb0d269;

// The image resources' type (persistence.md).
constexpr uint32_t kImageType = 0x856ddbac;

// ApplyDefinitionsToObjects' objects and interfaces.
constexpr uint32_t kObjectFaceIid = 0xfa1c39ed;                          // the scene object's face ApplyDefinition takes
constexpr uint32_t kDefinedClass = 0x65246462, kDefinedIid = 0xe51c10f5; // what the director framework makes for it

// The three counted iterators of a scene's object range: the cursor, the begin, the end (released end first).
struct ObjectRange {
    nGZSceneGraph::cISceneNodeIterator *mCursor = nullptr;
    nGZSceneGraph::cISceneNodeIterator *mBegin = nullptr;
    nGZSceneGraph::cISceneNodeIterator *mEnd = nullptr;
    ObjectRange() = default;
    ObjectRange(const ObjectRange &) = delete;
    ObjectRange &operator=(const ObjectRange &) = delete;
    ~ObjectRange()
    {
        if (mEnd) mEnd->Release();
        if (mBegin) mBegin->Release();
        if (mCursor) mCursor->Release();
    }
};

// A face whose cIGZUnknown is a virtual base: released through it (the vbptr at +4, the base's offset its second entry).
void ReleaseFaceThroughBase(void *face)
{
    uint8_t *const vbptr = static_cast<uint8_t *>(face) + 4;
    const int32_t offset = (*reinterpret_cast<int32_t *const *>(vbptr))[1];
    As<cIGZUnknown>(vbptr + offset)->Release();
}

// The ceiling of `x` as the original computes it: x + 0.5 rounded to the nearest integer by adding 1.5 * 2^23 (the
// integer is then the float's low bits), one less when that is exactly x.
int32_t Ceiling(float x)
{
    const float biased = x + 0.5f + 12582912.0f;
    const int32_t rounded = std::bit_cast<int32_t>(biased) - 0x4b400000;
    return static_cast<float>(rounded - 1) == x ? rounded - 1 : rounded;
}

// The held settings service, released (0x1cbd79) when the function ends.
struct HeldService {
    ScopedRef ref{nullptr};
    HeldService() = default;
    HeldService(const HeldService &) = delete;
    HeldService &operator=(const HeldService &) = delete;
    ~HeldService() { ref.ReleaseObject(); }
};

// LoadImposterScene's keys and interfaces.
constexpr uint32_t kLotGroupType = 0xac506764, kLotGroupInstance = 0x486d; // the lot group's resource list
constexpr uint32_t kKeyListIid = 0x6cd04176;
constexpr uint32_t kSceneTypePreset = 0xe519c933, kResourceNodeIid = 0xe519c92c;
constexpr uint32_t kShapeRefNodeIid = 0xa516cd10;

} // namespace

// ---- 0x3691a0 ----

void cLotImposterManager::PrepareSliceHeights()
{
    mSliceCreator.SetName(mImposterName.s.mString.c_str());
    const float origin[2] = {0.0f, 0.0f};
    mSliceCreator.SetOrigin(origin);
    const float extent[2] = {64.0f, 64.0f};
    mSliceCreator.SetExtent(extent);
    HeldService settings;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kSettingsService, kSettingsIid, &settings.ref.mObject);
    gz::AnyBoolean custom(0);
    {
        GZServiceString name("customSliceHeights");
        // The settings are used without a null test and the answer is not used, as in the original.
        As<ifaces::cIGZPropertySetString>(settings.ref.mObject)->GetPropertyValue(&name, static_cast<cIGZAny *>(&custom));
    }
    mSliceCreator.ClearSliceHeights();
    // The record count is re-read every pass, as a signed byte difference over the record size.
    auto count = [this] {
        const auto bytes = reinterpret_cast<intptr_t>(mSlices.data() + mSlices.size()) - reinterpret_cast<intptr_t>(mSlices.data());
        return static_cast<uint32_t>(static_cast<int32_t>(bytes) / static_cast<int32_t>(sizeof(cImposterSliceRecord)));
    };
    for (uint32_t i = 0; i < count(); ++i) {
        const cImposterSliceRecord *const record = mSlices.data() + i;
        mSliceCreator.AddSliceHeight(record->MinBottom());
        mSliceCreator.AddSliceHeight(record->MaxTop());
    }
    const float low = static_cast<float>(Ceiling(mMinHeight));
    const float high = static_cast<float>(Ceiling(mMaxHeight));
    mSliceCreator.AddSliceHeightRange(low, high, mLevelStep);
}

// ---- 0x366670 ----

void cLotImposterManager::LoadLotImages()
{
    cRZString name("", 0);
    if (!CurrentLotName(&name)) return;
    void *openedRaw = nullptr;
    auto *const controller = static_cast<ifaces::cITSGameStateController *>(GetGameStateController());
    const auto *const current = static_cast<const cIGZString *>(
        reinterpret_cast<ifaces::cITSLotInfo *>(controller->GetNeighborhoodInfo())->GetFileName());
    const uint32_t length = current->Strlen();
    const char *const text = current->Data();
    uint32_t group = 0;
    bool ok;
    {
        cRZString lotName(text, length);
        ok = OpenLotResource(&name, &lotName, &group, &openedRaw);
    }
    auto *const opened = static_cast<ifaces::cIGZPersistDBSegment *>(openedRaw);
    if (ok) {
        auto *const filter = new cGZPersistResourceKeyFilterByType(kImageType);
        filter->AddRef();
        {
            std::vector<cGZPersistResourceKey, GZServiceAllocator<cGZPersistResourceKey>> keys;
            opened->GetResourceKeyList(&keys, reinterpret_cast<ifaces::cIGZPersistResourceKeyFilter *>(filter));
            if (keys.begin() != keys.end()) {
                auto *const resources =
                    static_cast<ifaces::cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
                for (auto it = keys.begin(); it != keys.end(); ++it) {
                    resources->ForgetResource(&*it);
                    opened->DeleteRecord(&*it);
                }
                opened->Flush();
            }
        }
        filter->Release();
    }
    if (opened) opened->Release();
}

void cLotImposterManager::ApplyDefinitionsToObjects()
{
    auto *const levelService = static_cast<cISceneManager *>(nTSSG::GetCachedLevelService());
    nGZSceneGraph::cISceneNode *const scene = levelService->GetScene();
    if (!scene) return;
    nTSSG::cTSSGObjectsFilter filter;
    ObjectRange objects;
    scene->MakeIterator44(&objects, 0u, &filter);
    if (!objects.mCursor->IsEqual(objects.mBegin)) {
        // The cursor set to the begin's copy as a counted assignment. Not a leak: cISceneNodeIterator::Clone
        // answers a new iterator with count 0, so this AddRef is the range's own, given back when the range releases
        // its cursor at the end.
        nGZSceneGraph::cISceneNodeIterator *const copy = objects.mBegin->Clone();
        if (copy != objects.mCursor) {
            nGZSceneGraph::cISceneNodeIterator *const old = objects.mCursor;
            if (copy) copy->AddRef();
            objects.mCursor = copy;
            if (old) old->Release();
        }
    }
    while (!objects.mCursor->IsEqual(objects.mEnd)) {
        void *face = nullptr;
        nGZSceneGraph::cISceneNode *const object = objects.mCursor->Get();
        if (object->QueryInterface(kObjectFaceIid, &face)) {
            cDesignModeNode node;
            if (ApplyDefinition(face, &node)) {
                void *madeRaw = nullptr;
                GZCOM()->GetClassObject(kDefinedClass, kDefinedIid, &madeRaw);
                auto *const made = static_cast<nGZSceneGraph::cITransformNode *>(madeRaw);
                // Slot 54 (GetWorldTransform) returns the transform pointer in eax (either `out` or a static transform),
                // which ApplyDefinitionsToObjects forwards directly to SetTransform (tested by LotImposterSetup_Definitions).
                auto *const placed = reinterpret_cast<nGZSceneGraph::cITransformNode *>(objects.mCursor->Get());
                void *const *placedVtable = nullptr;
                std::memcpy(&placedVtable, placed, sizeof(placedVtable));
                using GetWorldTransformPtrFn = const nGZSceneGraph::cRigidTransform *(__thiscall *)(
                    nGZSceneGraph::cITransformNode *, nGZSceneGraph::cRigidTransform *);
                const auto getWorldTransformPtr = reinterpret_cast<GetWorldTransformPtrFn>(placedVtable[54]);
                nGZSceneGraph::cRigidTransform transform;
                made->SetTransform(getWorldTransformPtr(placed, &transform));
                made->AddChild(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(node.mNode.mNode));
                reinterpret_cast<nGZSceneGraph::cIResourceNode *>(mGeneratedRefs[3].Get())->AddChild(made);
                if (made) made->Release();
            }
        }
        if (face) ReleaseFaceThroughBase(face);
        objects.mCursor->Next();
    }
}

// ---- 0x364f40 (slot 7) ----

uint8_t cLotImposterManager::LoadImposterScene(const char *name, const char *text, void **out)
{
    void *opened = nullptr;
    uint32_t group = 0;
    bool ok;
    {
        cRZString textString(text, static_cast<uint32_t>(std::strlen(text)));
        cRZString nameString(name, static_cast<uint32_t>(std::strlen(name)));
        ok = OpenLotResource(&nameString, &textString, &group, &opened);
    }
    if (!ok) {
        if (opened) As<cIGZUnknown>(opened)->Release();
        return 0;
    }

    auto *const resources = static_cast<ifaces::cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
    const cGZPersistResourceKey listKey{kLotGroupType, group, kLotGroupInstance, 0};
    void *listRaw = nullptr;
    uint8_t answer;
    if ((resources->GetPrivateResource(&listKey, kKeyListIid, &listRaw, 0u, 0u) & 0xff) != 0) {
        auto *const list = static_cast<cITSPersistResKeyList *>(listRaw);
        answer = LoadImposterResources(reinterpret_cast<const ImposterKeyRange *>(list->GetKeyVector()),
                                       static_cast<nGZSceneGraph::cIResourceNode **>(static_cast<void *>(out)));
    } else {
        cRZString sceneName("", 0);
        nGZSceneGraph::ResolveResourceName(reinterpret_cast<cIGZString *>(&sceneName), "imposter_cres", group, nullptr);
        StringKeyParser::Result key = {};
        StringKeyParser::ParseKey(&key, sceneName.mString.c_str(), kSceneTypePreset, nullptr);
        // The manager's answer byte is kept as it is.
        answer = resources->GetResource(&key, kResourceNodeIid, out, 0u, 0u);
    }

    if (answer && *out) {
        nRZSceneGraph::cBranchNodesIIDFilter shapeFilter(kShapeRefNodeIid);
        ObjectRange shapes;
        static_cast<nGZSceneGraph::cISceneNode *>(*out)->MakeIterator44(&shapes, 0u, &shapeFilter);
        void *shapeRef = nullptr; // held from one node to the next, released when the next is asked
        while (!shapes.mCursor->IsEqual(shapes.mEnd)) {
            nGZSceneGraph::cISceneNode *const node = shapes.mCursor->Get();
            if (void *const old = shapeRef) {
                shapeRef = nullptr;
                As<cIGZUnknown>(old)->Release();
            }
            if (node->QueryInterface(kShapeRefNodeIid, &shapeRef)) {
                static_cast<nGZSceneGraph::cIRenderableNode *>(shapeRef)->AddLayer("Props");
                static_cast<nGZSceneGraph::cIRenderableNode *>(shapeRef)->AddLayer("Shade");
            }
            shapes.mCursor->Next();
        }
        {
            nTSSG::cObjectImposterFilter objectFilter;
            ObjectRange objects;
            static_cast<nGZSceneGraph::cISceneNode *>(*out)->MakeIterator44(&objects, 0u, &objectFilter);
            while (!objects.mCursor->IsEqual(objects.mEnd)) {
                { // the node and its modes are let go before the cursor moves on
                    cDesignModeNode modes;
                    if (modes.Set(objects.mCursor->Get())) modes.ApplyDesignModesToTree();
                }
                objects.mCursor->Next();
            }
        }
        if (shapeRef) As<cIGZUnknown>(shapeRef)->Release();
    }
    if (listRaw) As<cIGZUnknown>(listRaw)->Release();
    if (opened) As<cIGZUnknown>(opened)->Release();
    return answer;
}

// ---- 0x364170 (the materials) ----

namespace {

using nGZSceneGraph::cIMaterialDefinition;
using nGZSceneGraph::cIMaterialManager;
using nGZSceneGraph::cMaterialDefinition;
using nGZSceneGraph::MaterialInfo;

constexpr uint32_t kGreenhouseFirst = 0x17, kGreenhouseLast = 0x19; // the greenhouse kinds whose materials are cloned
constexpr uint32_t kImposterMaterialFlags = 2;                      // AddMaterial's flags for every imposter material

// 0x400fb0 (ours, sg/RoofFaces.h): a greenhouse kind's material name.
const char *GreenhouseMaterialName(int32_t kind) { return GreenhousePreviewMaterialName(kind); }
// 0x7df930: whether the lot has any partition segment, visible floor, or deck foundation; true gives the terrain
// the full light-map tint.
bool LightMapFullTint() { return worldlot::HasLotArchitecture(); }

// A material definition from the director framework (unchecked, as the original).
cIMaterialDefinition *NewMaterialDefinition()
{
    void *made = nullptr;
    GZCOM()
        ->GetClassObject(cMaterialDefinition::kClassId, cIMaterialDefinition::kIid, &made);
    return static_cast<cIMaterialDefinition *>(made);
}

// `to` given head + tail (the joined text made first, then assigned, then freed).
void AssignJoined(cRZString &to, const std::string &head, const char *tail)
{
    const std::string joined = head + tail;
    to.mString.assign(joined.data(), joined.size());
}

cIGZUnknown *AsUnknown(cIMaterialDefinition *material) { return material; }

} // namespace

void cLotImposterManager::BuildMaterials()
{
    mMaterialDefs.clear();
    mMaterialHandles.clear();
    cRZString name("", 0);
    cRZString page("", 0);

    AssignJoined(name, mImposterName.s.mString, "TerrainMaterial");
    cIMaterialDefinition *const terrain = NewMaterialDefinition();
    terrain->SetMaterialName(name.mString.c_str());
    terrain->SetMaterialType("ImposterTerrainMaterial");
    terrain->SetProperty("includeCanvas", mIncludeCanvas ? "1" : "0");
    terrain->SetProperty("includeLightMap", mIncludeLightMap ? "1" : "0");
    terrain->SetProperty("textureCoordSet", "1");
    terrain->SetProperty("lightMapTint", LightMapFullTint() ? "(1.0, 1.0, 1.0)" : "(0.75, 0.75, 0.75)");
    mMaterialDefs.emplace_back(AsUnknown(terrain));

    for (uint32_t i = 0; i < mAtlases.size(); ++i) {
        name.Sprintf("%sWall%dMaterial", mImposterName.s.mString.c_str(), i);
        cIMaterialDefinition *const wall = NewMaterialDefinition();
        wall->SetMaterialName(name.mString.c_str());
        wall->SetMaterialType("ImposterWallMaterial");
        page.Sprintf("%d", i);
        wall->SetProperty("page", page.mString.c_str());
        mMaterialDefs.emplace_back(AsUnknown(wall));
        if (wall) As<cIGZUnknown>(wall)->Release();
    }

    mSliceCreator.AddMaterials(&mMaterialDefs);

    AssignJoined(name, mImposterName.s.mString, "RoofMaterial");
    cIMaterialDefinition *const roof = NewMaterialDefinition();
    roof->SetMaterialName(name.mString.c_str());
    roof->SetMaterialType("ImposterRoofMaterial");
    mMaterialDefs.emplace_back(AsUnknown(roof));

    cIMaterialManager *const manager = static_cast<cIMaterialManager *>(GetCachedQueriedObject());
    for (uint32_t kind = kGreenhouseFirst; kind <= kGreenhouseLast; ++kind) {
        const MaterialInfo info = manager->GetInfo(manager->FindOrLoad(GreenhouseMaterialName(kind)));
        cIMaterialDefinition *const clone = static_cast<cIMaterialDefinition *>(info.material)->Clone();
        AssignJoined(name, mImposterName.s.mString, GreenhouseMaterialName(kind));
        clone->SetMaterialName(name.mString.c_str());
        const fx::CountedRef<cIGZUnknown> held(AsUnknown(clone));
        mMaterialDefs.push_back(held);
    }

    mMaterialHandles.resize(mMaterialDefs.size());
    for (uint32_t i = 0; i < mMaterialDefs.size(); ++i) {
        const nGZSceneGraph::ShapeMaterialHandle handle(
            static_cast<int32_t>(manager->AddMaterial(mMaterialDefs[i].Get(), kImposterMaterialFlags)));
        mMaterialHandles[i].Assign(handle);
    }

    if (roof) As<cIGZUnknown>(roof)->Release();
    if (terrain) As<cIGZUnknown>(terrain)->Release();
}

} // namespace nTSSG
