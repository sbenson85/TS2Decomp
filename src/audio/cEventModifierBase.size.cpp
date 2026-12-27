// The base of the audio event modifiers and what they share (audio/cEventModifierBase.h, audio/cEventModifierSupport.h).
#include "audio/cEventModifierBase.h"

#include "audio/cEventModifierSupport.h"
#include "audio/cTSAudioAmbienceProperties.h" // the property sets
#include "audio/cTSAudioSoundInstanceServices.h" // the Esper statistics
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinEntry.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cHitTrackPlayerServices.h" // ScopedService
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StringKeyParser.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h" // FindNodeByName
#include "sg/cIPerson.h"
#include "simantics/SimGeometry.h" // PositionToFloats
#include "simantics/TreeSim.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSBehaviorTree.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductPatternTerrain.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSString.h"
#include "ui/ClothingDialogShared.h" // OutfitCategoryOfIndex
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cWorldOutsideSupport.h"

#include <cstring>

using namespace eventmodifier;

namespace {

constexpr uint32_t kPersistSystemIid = 0x9af5e924;

// The string table objects name their sounds in.
constexpr uint16_t kObjectSoundTable = 0x94;

// The model of an object, and a person's as nTSSG::cIPerson.
constexpr uint32_t kModelClass = 0xfa1c39f7, kModelIid = 0xfa1c39ed;

// Person Data the audio reads beside cTSPerson's named ones.
constexpr auto kOutfitIndex = static_cast<cTSPersonITS::PersonDataIndex>(8);

cITSPersistSystem *PersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, kPersistResourceManagerService, kPersistSystemIid>();
}

cITSObject *FindObject(uint32_t id) { return static_cast<cITSObject *>(TSGlobals()->GetObjectTable()->FindObject(id)); }

uint32_t GUIDOf(cITSObject &object) { return object.GetObjectInfo()->GetGUID(); }

nTSWorld::WorldPoint PlaceOf(cITSObject &object)
{
    nTSWorld::WorldPoint place;
    const int32_t level = object.GetCategory();
    simgeom::PositionToFloats(&place.x, object.GetFixedPosition(), level);
    return place;
}

bool IsSnowedOn(const nTSWorld::WorldPoint &place)
{
    return worldsvc::GetWorldDB()->GetOutsideSupport()->IsSnowedOnAt(&place);
}

// The object's place in the scene: of its "root_trans" node, or of the model itself.
worldmath::TileQuadrant TileInScene(cITSObject &object)
{
    constexpr int32_t kSkippedNodeFlag = 0xf;
    ProductRef model;
    // ORIGINAL-BUG: an object without a model is not expected (the null model's transform is asked for).
    object.QueryModelInterface(kModelClass, kModelIid, model.Reset());
    auto *const root = reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(model.Get());
    nGZSceneGraph::cICompositionTreeNode *node = nGZSceneGraph::FindNodeByName("root_trans", root, kSkippedNodeFlag);
    if (!node) node = root;
    const nGZSceneGraph::cRigidTransform placed = node->GetWorldTransform();

    nTSWorld::WorldPoint onLevel;
    worldheights::WithLevelOfGround(&onLevel, placed.Translation());
    worldmath::TileQuadrant tile;
    worldmath::PositionToTileQuadrant(&tile, &onLevel.x);
    return tile;
}

bool IsRoad(nTSWorld::cIWorldDB &world, const worldmath::TileQuadrant &at)
{
    constexpr char kRoadPrefix[] = "road_";
    const nTSWorld::WorldTile tile{at.x, at.y, at.level, static_cast<int8_t>(at.quadrant)};
    const char *const floor = world.GetFloorPatternName(&tile).text;
    const char *const empty = world.GetEmptyPatternName().text;
    // Narrowing: the original also calls _stricmp on a null floor name when empty is non-null (pattern table names both).
    if (!floor || (empty && _stricmp(floor, empty) == 0)) return false;
    return _strnicmp(floor, kRoadPrefix, sizeof(kRoadPrefix) - 1) == 0;
}

cRZString TerrainPaintAt(nTSWorld::cIWorldDB &world, const worldmath::TileQuadrant &at)
{
    nTSWorld::TerrainList<uint8_t> layers;
    world.GetTerrain()->GetTileLayers({at.x, at.y}, layers);
    cRZString name;
    if (layers.empty()) world.GetTerrain()->GetBasePaintName(name);
    else world.GetTerrain()->GetPaintLayerName(layers.front(), &name);
    return name;
}

// The primitive that reaches into a container.
constexpr uint16_t kReachPrimitive = 0x74;

// The behaviour tree node a person is running, with all that holds it. Without a node, `node` is null.
struct RunningNode {
    explicit RunningNode(cITSPerson &person)
    {
        cITSTreeStack &stack = *person.GetTreeSim()->GetStack();
        frame = stack.GetAt(stack.Count() - 1);
        if (!frame) return;
        behavior.Assign(static_cast<cITSBehavior *>(frame->GetOwner()));
        if (!behavior) return;
        tree.Assign(static_cast<cITSBehaviorTree *>(behavior->GetTree(static_cast<uint16_t>(frame->GetTreeId()))));
        if (tree) node.Assign(tree->GetNode(frame->GetNodeIndex()));
    }

    cTSTreeStackElem *frame;
    cRZAutoRefCount<cITSBehavior> behavior;
    cRZAutoRefCount<cITSBehaviorTree> tree;
    cRZAutoRefCount<cITSBehaviorNode> node;
};

} // namespace

// ---- what the modifiers share ----

namespace eventmodifier {

ObjectRef FindEventObject(cITSAudioEvent &event) { return ObjectRef(FindObject(event.GetUint32(soundevent::kObjectId))); }

PersonRef AsPerson(cITSObject &object)
{
    PersonRef person;
    object.QueryInterface(cITSPerson::kIid, person.AsPPVoid());
    return person;
}

void SetSuffixedName(cITSAudioEvent &event, const cRZString &name, const cRZString &suffix)
{
    cRZString suffixed;
    suffixed.Sprintf("%s%c%s", name.ToChar(), '_', suffix.ToChar());
    event.SetText(soundevent::kName, &suffixed);
}

bool AppendToName(cITSAudioEvent &event, const cRZString &suffix)
{
    cRZString name;
    if (!event.GetText(soundevent::kName, &name)) return false;
    SetSuffixedName(event, name, suffix);
    return true;
}

void ReportMissingSound(uint32_t line, const cRZString &text)
{
    {
        const ScopedService<cIEsperSoundStatistics, &AcquireEsperStatistics> esper;
        if (esper.Get()) esper->MissingSoundString(&text);
    }
    // ORIGINAL-BUG: the text is the format; an object or a sound with a '%' in its name would read missing arguments.
    Log(line, text.ToChar());
}

cRZString ReadSoundString(cITSObjectSelector &selector, uint16_t entry)
{
    cTSString text;
    text.Construct(kObjectSoundTable, entry, selector.GetBehavior()->GetPrivateGroup(), 1, cTSString::kStringTableType);
    return cRZString(text.mString);
}

int16_t PersonData(cITSPerson &person, cTSPersonITS::PersonDataIndex index)
{
    return static_cast<int16_t>(person.GetPersonData(index, 1));
}

bool ConvertKeys(cIGZPropertySetString *source, cIGZPropertySetUint32 *converted, uint32_t (*keyOf)(const char *))
{
    if (!source || !converted) return false;
    GZServiceString key;
    void *value = nullptr;
    for (bool found = source->GetFirst(&key, &value); found; found = source->GetNext(&key, &value)) {
        const uint32_t number = keyOf(key.c_str());
        converted->SetProperty(&number, value);
    }
    return true;
}

} // namespace eventmodifier

bool __cdecl ConvertShoeTypePropertySet(cIGZPropertySetString *source, cIGZPropertySetUint32 *converted)
{
    return ConvertKeys(source, converted, [](const char *key) -> uint32_t { return StringKeyParser::ParseNumber(key); });
}

// ---- construction, cIGZUnknown ----

cEventModifierBase::cEventModifierBase() = default;
cEventModifierBase::~cEventModifierBase() noexcept = default;

bool cEventModifierBase::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kMessageTarget2Iid) return false;
    *out = static_cast<cIGZMessageTarget2 *>(this);
    AddRef();
    return true;
}

uint32_t cEventModifierBase::AddRef() { return ++mRefs; }

uint32_t cEventModifierBase::Release()
{
    const uint32_t refs = --mRefs;
    if (refs) return refs;
    delete this;
    return 0;
}

// ---- the modifier ----

bool cEventModifierBase::Init() { return LoadProperties(); }

bool cEventModifierBase::Shutdown()
{
    mShoeTypes.Assign(nullptr);
    mSkillLevelRanges.Assign(nullptr);
    return true;
}

bool cEventModifierBase::ModifyEvent(cITSAudioEvent *, uint32_t *) { return true; }

bool cEventModifierBase::DoMessage(void *) { return true; }

bool cEventModifierBase::LoadProperties()
{
    if (mShoeTypes) audioambience::ForgetResource(*mShoeTypes.Get());
    mShoeTypes.Assign(nullptr);
    audioambience::PropertySetRef shoeTypes;
    if (!audioambience::LoadPropertySet(audioambience::PropertySetKey({ts2_rva_10cc6e0, ts2_rva_10cc6e4}), shoeTypes)) {
        Log(0x92, "Failed to load shoe type alias property set.\n");
        return false;
    }
    if (shoeTypes) {
        mShoeTypes.Assign(new cGZPropertySetUint32);
        if (!ConvertShoeTypePropertySet(shoeTypes.Get(), mShoeTypes.Get())) {
            Log(0x9f, "Failed to convert shoe types property set.\n");
            return false;
        }
    }

    audioambience::ForgetPropertySet(mSkillLevelRanges);
    if (!audioambience::LoadPropertySet(audioambience::PropertySetKey({ts2_rva_10cc6e8, ts2_rva_10cc6ec}),
                                        mSkillLevelRanges)) {
        Log(0xa9, "Failed to load skill level string ranges property set.\n");
        return false;
    }
    return true;
}

// ---- the ground ----

bool cEventModifierBase::GetGroundSurface(cITSObject *object, cRZString *surface)
{
    if (!object) return false;
    const nTSWorld::WorldPoint place = PlaceOf(*object);
    if (IsSnowedOn(place)) surface->mString = "snow";
    else if (!worldheights::TileClaimsObject(&place.x, reinterpret_cast<SString *>(surface)) &&
             !GetTerrainSurface(object, surface))
        surface->mString = "grass";
    return true;
}

bool cEventModifierBase::GetTerrainSurface(cITSObject *object, cRZString *surface)
{
    if (!object) return false;
    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    if (!world) return false;
    const worldmath::TileQuadrant tile = TileInScene(*object);
    if (IsRoad(*world, tile)) {
        surface->mString = "cment";
        return true;
    }

    const cRZString paintName = TerrainPaintAt(*world, tile);
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    if (!catalog) return false;
    auto *const paint =
        static_cast<nTSCatalogProducts::cITSProductTerrainPaint *>(catalog->FindTerrainPaint(paintName.ToChar()));
    if (!paint) return false;
    const char *const suffix = paint->GetSoundSuffix();
    if (!suffix) return false;
    surface->FromChar(suffix);
    return true;
}

// ---- the shoes ----

bool cEventModifierBase::GetShoeSuffix(cITSPerson *person, cRZString *suffix)
{
    // The shoe types of those whose clothes have none (0x23fc51). That 1 is barefoot is tentative, from what modders
    // document of the clothes' shoe property; the names themselves are in the shoe type property set, not in the code.
    constexpr uint32_t kBarefoot = 1, kPetShoe = 9;
    if (!person || !mShoeTypes) return false;
    if (IsSnowedOn(PlaceOf(*person->GetSimObject()))) return false;
    uint32_t shoe = FindShoe(person);
    if (shoe == 0) shoe = PersonData(*person, cTSPersonITS::kPersonSpecies) != 0 ? kPetShoe : kBarefoot;
    gz::AnyString text;
    if (!mShoeTypes->GetPropertyValue(&shoe, &text)) {
        Log(0x137, "Undefined shoe type %08x\n", shoe);
        return false;
    }
    *suffix = *text.mString;
    return true;
}

uint32_t cEventModifierBase::FindShoe(cITSPerson *person)
{
    ProductRef model;
    cITSObject *const object = person->GetSimObject();
    if (!object->QueryComponent(kModelClass, nTSSG::cIPerson::kIid, model.Reset())) return 0;
    nTSCASCore::cITSSimOutfitData *const outfit =
        static_cast<nTSSG::cIPerson *>(static_cast<void *>(model.Get()))->GetOutfit();
    if (!outfit) return 0;
    const uint32_t category = OutfitCategoryOfIndex(PersonData(*person, kOutfitIndex));
    const nTSCASCore::ResourceKeyVector *parts = outfit->FindPartKeys(nTSCASCore::kPartBottom, category);
    if (!parts) parts = outfit->FindPartKeys(nTSCASCore::kPartBody, category);
    if (!parts) return 0;
    for (const cGZPersistResourceKey &key : *parts) {
        cRZAutoRefCount<nTSCASCore::cITSSkinEntry> skin;
        if (!static_cast<uint8_t>(
                PersistSystem()->GetResource(&key.type, nTSCASCore::cITSSkinEntry::kInterfaceId, skin.AsPPVoid(), 0, 0)))
            continue;
        if (const uint32_t shoe = skin->GetShoe()) return shoe;
    }
    return 0;
}

// ---- the sound strings of objects ----

bool cEventModifierBase::GetSoundInfo(cITSObject *object, uint16_t index, cRZString *text, bool tryTargets)
{
    if (!object) return false;
    const SelectorRef selector(object->GetObjectInfo());
    if (GetSelectorSoundInfo(selector.Get(), index, text)) return true;
    if (!tryTargets) return false;
    const PersonRef person = AsPerson(*object);
    ifaces::GscObjectDefTable *const definitions = TSGlobals()->GetObjectDefTable();
    if (!person || !definitions) return false;
    const auto readFrom = [&](uint32_t guid) {
        if (guid == 0) return false;
        const SelectorRef target(static_cast<cITSObjectSelector *>(definitions->FindRecord(guid)));
        return GetSelectorSoundInfo(target.Get(), index, text);
    };
    return readFrom(person->GetRunningTargetObjectGuid()) || readFrom(person->GetRunningTargetContainerGuid());
}

bool cEventModifierBase::GetSelectorSoundInfo(cITSObjectSelector *selector, uint16_t index, cRZString *text)
{
    if (!selector) return false;
    const cRZString found = ReadSoundString(*selector, static_cast<uint16_t>(index + 1));
    if (found.IsEmpty()) return false;
    text->mString = found.mString;
    return true;
}

// ---- the objects a person's running node handles ----

uint32_t cEventModifierBase::GetTargetGUID(cITSPerson *person, uint16_t objectId)
{
    if (!person || objectId == 0) return 0;
    const RunningNode running(*person);
    if (!running.node) return 0;
    if (running.node->GetOpcode() != kReachPrimitive)
        return static_cast<cITSBehavior *>(running.frame->GetOwner())->GetOwner();
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    if (!objects) return 0;
    auto *const object = static_cast<cITSObject *>(objects->FindObject(objectId));
    return object ? GUIDOf(*object) : 0;
}

uint32_t cEventModifierBase::GetContainerSelectorGUID(cITSPerson *person)
{
    if (!person) return 0;
    const RunningNode running(*person);
    if (!running.node) return 0;
    if (running.node->GetOpcode() == kReachPrimitive)
        Log(0x1f3, "GetContainerSelectorGUID called on person while performing reach.\n");
    cITSObject *const sim = person->GetSimObject();
    auto *const container = reinterpret_cast<cITSObject *>(sim->GetLinkedObject());
    if (!container || !container->GetObjectInfo()) return 0;
    return GUIDOf(*container);
}

uint32_t cEventModifierBase::GetUnidentified5B6SelectorGUID(cITSPerson *person)
{
    if (!person) return 0;
    cITSObject *const object = FindObject(person->GetUnidentified5B6());
    return object ? GUIDOf(*object) : 0;
}

char cEventModifierBase::GetAgeLetter(cITSPerson *person)
{
    if (!person) return '\0';
    if (PersonData(*person, cTSPersonITS::kPersonSpecies) != 0) return 'n';
    const auto age = static_cast<uint16_t>(PersonData(*person, cTSPersonITS::kPersonAge));
    if (age < 2) return 'b';
    if (age < 3) return 'p';
    if (age <= 15) return 'c';
    if (age < 19) return 't';
    if (PersonData(*person, cTSPersonITS::kPersonYoungAdult) != 0) return 't';
    return age > 50 ? 'e' : 'a';
}
