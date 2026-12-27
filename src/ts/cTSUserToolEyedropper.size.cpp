// The eyedropper (src/ts/cTSUserToolEyedropper.h). Built for size, as the original is.
#include "ts/cTSUserToolEyedropper.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesE.h" // GetCachedQueriedObject
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/SgSystemService.h"
#include "sg/cCurvedPoolManager.h"
#include "sg/cFenceManager.h"
#include "sg/cFloor.h"
#include "sg/cFloorManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cObject.h"
#include "sg/cWallManager.h"
#include "ts/ObjectToolQueries.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cITSProductCatalogObjects.h"
#include "ts/cITSProductPartition.h"
#include "ts/cITSProductPatternTerrain.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSUserToolFloorPattern.h"
#include "ts/cTSUserToolWall.h"
#include "ui/ObjectRewards.h"
#include "ui/RewardProducts.h"
#include "ui/cTSWinSceneGraph.h"
#include "world/ObjectPlacement.h"
#include "world/ObjectPlacementRules.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"

#include <cfloat>
#include <cstring>

using ifaces::cITSObjectDefinition;
using ifaces::TokenObjectInfo;
using nTSWorld::WorldCell;
using nTSWorld::WorldTile;
using worldstructure::WallSegment;

namespace {

constexpr uint32_t kCursorArrow = 1;

// Asks the mode for a tool: data 1 is the tool's class id, data 2 what it is to use.
constexpr uint32_t kMessageChooseTool = 0xac4dffc4;
constexpr uint32_t kObjectTool = 0x492def1c;
constexpr uint32_t kWallPatternTool = 0x49876dc3;
constexpr uint32_t kAwningTool = 0xf03ab5b6;
constexpr uint32_t kModularStairsTool = 0xcb33f9eb;
constexpr uint32_t kFireplaceTool = 0x2b607fe7;
constexpr uint32_t kElevatorTool = 0xf02c1336;

// cITSCatalog::FindPattern's types.
constexpr uint32_t kWallPatterns = 0;
constexpr uint32_t kFloorPatterns = 1;

constexpr uint32_t kFenceWallId = 0x12d; // PickElement: what was picked is the pattern of a fence (a half wall's)
constexpr uint32_t kStage = static_cast<uint32_t>(DeckKind::Stage);
constexpr int8_t kNoSegments = -1; // a tile that is not one
constexpr uint32_t kMaterialSourceOwn = 2; // AddMaterial: made by the game, not read

// An object's attributes.
constexpr uint32_t kPlacementFlagsAttribute = 0x2b;
constexpr uint16_t kMayBeMoved = 2;
constexpr uint16_t kNotByHand = 0x20; // the hand tool cannot move it; not taken either (0x6aea01)
constexpr uint32_t kPlacementTypeAttribute = 0x3b;
constexpr uint16_t kSledgehammerPlacementType = 0xa7;
constexpr uint16_t kUntakenPlacementType = 0xb6;
constexpr uint32_t kDrawModeAttribute = 0x47;
constexpr int32_t kHighlightDrawMode = 6;

// cTSObject::ObjectKind
constexpr int32_t kModularStairsKind = 0xb;
constexpr int32_t kModularStairsPortalKind = 0xc;
constexpr int32_t kTreeKind = 0x13; // its leaves hide the highlight

constexpr uint32_t kAlwaysTakenGuid = 0xd216baae;

// Fields of an object's definition.
constexpr uint32_t kBuildModeTypeField = 0x45;
constexpr uint32_t kFunctionSortField = 0x28;
constexpr uint32_t kFunctionSubsortField = 0x5e;
constexpr uint32_t kCommunitySortField = 0x64;
constexpr uint32_t kLinkedFromGuidField = 0xcf;

cITSCatalog *Catalog() { return TSGlobals()->GetCatalog(); }

nTSSG::cITSSGSystem *SceneSystem() { return static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService()); }

bool IsListed(cITSProduct *product) { return !product->IsDeprecated() && product->IsVisibleInCatalog(); }

cITSProductPattern *FindPattern(uint32_t type, const char *name)
{
    return static_cast<cITSProductPattern *>(Catalog()->FindPattern(type, name, true));
}

bool IsModularStairs(ifaces::cTSObject *candidate)
{
    return candidate->ObjectKind() == kModularStairsKind || candidate->ObjectKind() == kModularStairsPortalKind;
}

} // namespace

void cTSUserToolEyedropper::ObjectNodeHold::Assign(nTSSG::cIObject *node)
{
    if (node == mNode) return;
    if (node) static_cast<cIEdithObjectAggregate *>(node)->AddRef();
    nTSSG::cIObject *const old = mNode;
    mNode = node;
    if (old) static_cast<cIEdithObjectAggregate *>(old)->Release();
}

// 0x6ae04a
cTSUserToolEyedropper::cTSUserToolEyedropper()
    : mUnidentified50(1),
      mHasTarget(false),
      mNamesTarget(true),
      mKind(kNothing),
      mPattern(nullptr),
      mWallPattern(nullptr),
      mTile{-1, -1, 0, kNoSegments},
      mAwningTile{-1, -1, 0},
      mWallId(0),
      mAwningId(~0u)
{
    cTSUserToolEyedropper::SetButtonMask(1);
}

// 0x6ae0eb
cTSUserToolEyedropper::~cTSUserToolEyedropper() noexcept = default;

// 0x6aebe4
cIGZUnknown *__cdecl cTSUserToolEyedropper::Create() { return new cTSUserToolEyedropper; }

// 0x6af303
void cTSUserToolEyedropper::UnidentifiedSlot11(uint32_t command)
{
    switch (static_cast<uint16_t>(command)) {
    case 1:
    case 2: mUnidentified50 = 1; break;
    case 3:
    case 4: mUnidentified50 = 0; break;
    default: break;
    }
}

// 0x6aec19
uint32_t cTSUserToolEyedropper::UnidentifiedSlot15() { return kClassId; }

// 0x6ae1d4
void cTSUserToolEyedropper::OnActivateTool()
{
    if (!mSceneGraphWin) return;
    mSceneGraphWin->SetHoverPickIncludesWalls(true);
    SetCursor(ToolCursor());
}

// 0x6ae3ed
void cTSUserToolEyedropper::OnDeactivateTool()
{
    if (!mSceneGraphWin) return;
    Unhighlight();
    mObject.Assign(nullptr);
    mSceneGraphWin->SetHoverPickIncludesWalls(false);
    mHasTarget = false;
    SetCursor(kCursorArrow);
}

// 0x6ae134
void cTSUserToolEyedropper::UnidentifiedSlot50()
{
    OnDeactivateTool();
    const cRZAutoRefCount<cIGZMessage2Standard> message(new cRZMessage2Standard);
    if (message) {
        message->SetType(kMessageChooseTool);
        message->SetData1(kObjectTool);
        message->SetData2(0);
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
    }
}

// 0x6aeec3
void cTSUserToolEyedropper::OnEventDown(const int32_t *pos)
{
    UpdateTarget(pos[0], pos[1]);
    if (mHasTarget) SetCursor(ToolCursor());
}

// 0x6af103
void cTSUserToolEyedropper::OnEventMove(const int32_t *pos)
{
    UpdateTarget(pos[0], pos[1]);
    if (!mHasTarget || !mButtonDown) SetCursor(ToolCursor());
}

// 0x6aeefb
void cTSUserToolEyedropper::OnEventUp(const int32_t *pos)
{
    cTSUserToolBuyBuild::OnEventUp(pos);
    UpdateTarget(pos[0], pos[1]);
    if (!mHasTarget) return;

    const cRZAutoRefCount<cIGZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kMessageChooseTool);
    DescribeTarget(message.Get());
    Unhighlight();
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
    SetCursor(ToolCursor());
    mHasTarget = false;
}

// The tool that makes the target, and what it needs to make the same.
void cTSUserToolEyedropper::DescribeTarget(cIGZMessage2Standard *message)
{
    switch (mKind) {
    case kFloor:
    case kCeiling:
        message->SetData1(cTSUserToolFloorPattern::kClassId);
        message->SetVoid2(const_cast<char *>(mPattern));
        break;
    case kWallPattern:
        message->SetData1(kWallPatternTool);
        message->SetVoid2(const_cast<char *>(mWallPattern));
        break;
    case kObject: {
        ifaces::cTSObject *const object = mObject->GetOwner();
        TokenObjectInfo *const master = object->GetObjectInfo()->GetLinkedInfo();
        uint32_t guid = master->GetDefinition()->GetField(kLinkedFromGuidField);
        if (guid == 0) guid = master->GetDataId();
        if (ObjectPlacement::ObjectTraits::IsPlacementType76(object)) message->SetData1(kElevatorTool);
        else if (objecttool::IsLinkable(object, false)) message->SetData1(kFireplaceTool);
        else message->SetData1(IsModularStairs(object) ? kModularStairsTool : kObjectTool);
        message->SetData2(guid);
        message->SetIGZUnknown(As<cIGZUnknown>(object));
        break;
    }
    case kWallPart:
        message->SetData1(cTSUserToolWall::kClassId);
        message->SetData2(mWallId);
        break;
    case kAwning:
        message->SetData1(kAwningTool);
        message->SetData2(mAwningId);
        break;
    default: break;
    }
}

// 0x6af32c
void cTSUserToolEyedropper::UpdateTarget(int32_t x, int32_t y)
{
    if (!mObject.Get()) Unhighlight(); // an object stays highlighted until FindTarget finds another
    FindTarget(x, y);
    Highlight();
    ShowTargetName();
}

// 0x6ae421
void cTSUserToolEyedropper::ShowTargetName()
{
    if (!mNamesTarget) return;
    RemoveAllTooltips();
    if (!mHasTarget) return;
    cITSCatalog *const catalog = Catalog();
    if (!catalog) return;

    cITSProduct *product = nullptr;
    switch (mKind) {
    case kFloor:
    case kCeiling: product = FindPattern(kFloorPatterns, mPattern); break;
    case kWallPattern: product = FindPattern(kWallPatterns, mWallPattern); break;
    case kObject:
        product = static_cast<cITSProductObject *>(
            catalog->FindObject(mObject->GetOwner()->GetObjectInfo()->GetLinkedInfo()));
        break;
    case kWallPart: product = static_cast<cITSProductPartition *>(catalog->FindWallPartByKey(mWallId)); break;
    case kAwning: product = static_cast<cITSProductAwning *>(catalog->FindAwningByKey(mAwningId)); break;
    default: break;
    }
    if (!product) return;
    const char *const name = product->GetNameText();
    if (!name) return;
    const cRZString text(name);
    if (text.Strlen() != 0) ShowTooltipAtLastMouse(&text, ts2_rva_10dd284);
}

// ---- the highlight ----

// 0x6ae1f9
void cTSUserToolEyedropper::Unhighlight() { ShowHighlight(false); }

// 0x6af13e
void cTSUserToolEyedropper::Highlight() { ShowHighlight(true); }

void cTSUserToolEyedropper::ShowHighlight(bool on)
{
    if (!mHasTarget) return;
    switch (mKind) {
    case kFloor:
    case kCeiling: ShowFloorHighlight(on); break;
    case kWallPattern:
        if (auto *const walls = static_cast<nTSSG::cIWallManager *>(SceneSystem()->GetWallManager())) {
            walls->HighlightWall(&mSegment, on);
        }
        if (auto *const pools = static_cast<nTSSG::cICurvedPoolManager *>(SceneSystem()->GetCurvedPoolManager())) {
            pools->SetWallMaskFlag(&mSegment, on);
        }
        break;
    case kObject: ShowObjectHighlight(on); break;
    case kWallPart:
        if (auto *const fences = static_cast<nTSSG::cIFenceManager *>(SceneSystem()->GetFenceManager())) {
            fences->HighlightSegment(reinterpret_cast<const nTSSG::FloorEdge *>(&mSegment), on);
        }
        break;
    default: break;
    }
}

// The floor is drawn with the highlighted copy of its material, or with its own again.
void cTSUserToolEyedropper::ShowFloorHighlight(bool on)
{
    auto *const floors = static_cast<nTSSG::cIFloorManager *>(SceneSystem()->GetFloorManager());
    if (!floors) return;
    nTSSG::cIFloor *const floor = floors->GetFloor(mTile.level);
    if (!floor) return;
    cRZString material;
    if (!FloorMaterial(mPattern, on, &material, &mHighlightMaterial)) return;
    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    if (mKind == kFloor) {
        floor->SetFloor(material.ToChar(), &mTile, static_cast<uint16_t>(world->GetFloorRotation(&mTile)), false);
    } else {
        floor->SetCeiling(material.ToChar(), &mTile, static_cast<uint16_t>(world->GetFloorRotationB(&mTile)), false);
    }
}

void cTSUserToolEyedropper::ShowObjectHighlight(bool on)
{
    ifaces::cTSObject *const object = mObject->GetOwner();
    if (on) {
        mObject->SetDrawMode(kHighlightDrawMode);
        if (object->ObjectKind() == kTreeKind) mObject->SetTreeHidden(false, true);
    } else {
        mObject->LoadAttribute47();
        mObject->SetDrawMode(static_cast<int16_t>(object->GetAttribute(kDrawModeAttribute)));
        if (object->ObjectKind() == kTreeKind) mObject->SetTreeHidden(true, false);
    }
}

// 0x6aed28
bool __cdecl cTSUserToolEyedropper::FloorMaterial(const char *pattern, bool highlighted, cRZString *name,
                                                  nGZSceneGraph::ShapeMaterialHandle *copy)
{
    using nGZSceneGraph::ShapeMaterialHandle;

    if (!Catalog()) return false;
    cITSProductPattern *const product = FindPattern(kFloorPatterns, pattern);
    if (!product) return false;
    const char *const material = product->GetMaterialName();
    if (!material || !*material) return false;
    if (!highlighted) {
        name->FromChar(material);
        copy->Release();
        return true;
    }

    nGZSceneGraph::cIMaterialManager *const materials = GetCachedQueriedObject();
    const ShapeMaterialHandle original(material);
    const cRZAutoRefCount<nGZSceneGraph::cIMaterialDefinition> definition(
        static_cast<nGZSceneGraph::cIMaterialDefinition *>(materials->GetInfo(original.mIndex).material)->Clone());
    cRZString copyName(material);
    copyName += "-highlight";
    definition->SetMaterialName(copyName.ToChar());
    definition->SetProperty("floorHighlightOn", "true");
    copy->Assign(ShapeMaterialHandle(static_cast<int32_t>(materials->AddMaterial(definition.Get(), kMaterialSourceOwn))));
    name->FromChar(copyName.ToChar());
    return true;
}

// ---- the target ----

// 0x6ae55e
void cTSUserToolEyedropper::FindTarget(int32_t x, int32_t y)
{
    GroundCursorPos position{-1.0f, -1.0f, 0};
    WallSegment segment;
    WorldCell awningTile{-1, -1, 0};
    nTSSG::cIObject *node = nullptr;
    uint32_t wallId = 0;
    float distance = FLT_MAX;
    uint32_t kind = PickElement(x, y, &position.x, &segment, &awningTile, &node, &wallId, &distance);
    const int32_t point[2] = {x, y};
    uint32_t other;
    if (PickOther(point, distance, &other)) kind = other;

    // In an apartment building only what belongs to the apartment is taken.
    if (mAptToolsDisabled) {
        if (kind == kObject) {
            if (!node || UserToolBuyBuildHelpers::IsApartmentFixture(node->GetOwner(), mAptSubLotToolsDisabled,
                                                                     mAptBaseLotToolsDisabled)) {
                kind = kNothing;
            }
        } else if (kind == kWallPart || kind == kRoof) {
            kind = kNothing;
        }
    }
    if (mAptSubLotToolsDisabled && (kind == kWallPart || kind == kAwning)) kind = kNothing;

    if (mObject.Get() != node) {
        Unhighlight();
        mObject.Assign(nullptr);
    }
    mKind = kind;
    mHasTarget = kind != kNothing;

    switch (mKind) {
    case kFloor:
    case kCeiling: mHasTarget = TakeFloorPattern(position); break;
    case kWallPattern: mHasTarget = TakeWallPattern(segment, wallId); break;
    case kObject:
        mHasTarget = MayTakeObject(node->GetOwner());
        if (mHasTarget) mObject.Assign(node);
        break;
    case kWallPart: mHasTarget = TakeWallPart(segment); break;
    case kAwning: mHasTarget = TakeAwning(awningTile); break;
    default: break;
    }
}

bool cTSUserToolEyedropper::TakeWallPattern(const WallSegment &segment, uint32_t wallId)
{
    nTSWorld::cIPartitionManager *const partitions = mWorldDB->GetPartitions();
    const char *const name =
        (wallId == kFenceWallId ? partitions->GetFenceRecord(&segment) : partitions->GetWallRecord(&segment)).text;
    if (!name) return false;
    cITSProductPattern *const pattern = FindPattern(kWallPatterns, name);
    if (!pattern || (!IsListed(pattern) && !TakesUnlistedPatterns())) return false;
    mWallPattern = name;
    mSegment = segment;
    return true;
}

bool cTSUserToolEyedropper::TakeWallPart(const WallSegment &segment)
{
    mWallId = mWorldDB->GetPartitions()->GetWallId(&segment);
    auto *const part = static_cast<cITSProductPartition *>(Catalog()->FindWallPartByKey(mWallId));
    if (!part || !IsListed(part)) return false;
    mSegment = segment;
    return true;
}

bool cTSUserToolEyedropper::TakeAwning(const WorldCell &tile)
{
    const WorldTile awningTile{tile.x, tile.y, tile.level};
    mAwningId = mWorldDB->GetAwning(&awningTile);
    auto *const awning = static_cast<cITSProductAwning *>(Catalog()->FindAwningByKey(mAwningId));
    if (!awning || !IsListed(awning)) return false;
    mAwningTile = tile;
    return true;
}

const char *cTSUserToolEyedropper::FloorPatternAt(const WorldTile &tile)
{
    return (mKind == kFloor ? mWorldDB->GetFloorPatternName(&tile) : mWorldDB->GetFloorPatternNameB(&tile)).text;
}

// The quarters of the tile that look the same are highlighted together: the pattern of the one picked, and a stage or not.
bool cTSUserToolEyedropper::TakeFloorPattern(const GroundCursorPos &position)
{
    worldmath::TileQuadrant quarter;
    worldmath::PositionToTileQuadrant(&quarter, &position.x);
    WorldTile tile{quarter.x, quarter.y, quarter.level, static_cast<int8_t>(quarter.quadrant)};
    const char *const name = FloorPatternAt(tile);
    if (!name) return false;
    const bool isStage = mWorldDB->GetDeckFoundation(&tile) == kStage;

    int8_t same = 0;
    for (int8_t bit = 1; bit <= 8; bit = static_cast<int8_t>(bit * 2)) {
        tile.segments = bit;
        const char *const otherName = FloorPatternAt(tile);
        if ((mWorldDB->GetDeckFoundation(&tile) == kStage) == isStage && otherName && _stricmp(otherName, name) == 0) {
            same |= bit;
        }
    }
    tile.segments = same;
    // A deprecated wall pattern can be taken by a tool that takes unlisted ones; a deprecated floor never is.
    cITSProductPattern *const pattern = FindPattern(kFloorPatterns, name);
    if (!pattern || pattern->IsDeprecated()) return false;
    if (!pattern->IsVisibleInCatalog() && !TakesUnlistedPatterns()) return false;
    mPattern = name;
    mTile = tile;
    return true;
}

bool cTSUserToolEyedropper::MayTakeObject(ifaces::cTSObject *object)
{
    using ObjectPlacement::ObjectTraits;

    auto *const simulation = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    if (!simulation || simulation->GetFlag41()) return true; // everything is allowed

    const uint16_t flags = object->GetAttribute(kPlacementFlagsAttribute);
    const bool always = IsAlwaysTakenBy(object, UnidentifiedSlot15());
    const bool fixed = !always && ((flags & kMayBeMoved) == 0 || (flags & kNotByHand) != 0);

    const int32_t facing = object->GetFacingNotch();
    float place[3];
    const bool onByteTile = ObjectPlacement::ObjectOnByteTile(
        object, static_cast<const float *>(object->GetDefinitionKey(place)), &facing, nullptr);
    const bool linkable = objecttool::IsLinkable(object, false); // asks one of the object's behaviours
    const bool sold = TakesUnsoldObjects() ||
                      (IsSold(object) && !IsAspirationReward(As<cITSObject>(object)) &&
                       !IsCareerReward(As<cITSObject>(object)));
    if (!fixed && !onByteTile && sold && object->GetAttribute(kPlacementTypeAttribute) != kUntakenPlacementType) {
        return true;
    }

    // What the building tools make is taken all the same.
    return linkable || IsModularStairs(object) || ObjectTraits::IsPlacementType76(object) ||
           object->GetObjectInfo()->GetDataId() == kAlwaysTakenGuid;
}

// 0x6aec23
bool __cdecl cTSUserToolEyedropper::IsAlwaysTakenBy(ifaces::cTSObject *object, uint32_t toolClassId)
{
    return toolClassId == kSledgehammerClassId &&
           object->GetAttribute(kPlacementTypeAttribute) == kSledgehammerPlacementType;
}

// 0x6aec47
bool __cdecl cTSUserToolEyedropper::IsSold(ifaces::cTSObject *object)
{
    if (objecttool::HasNoLinkedObject(object)) return true;
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return false;
    ifaces::GscObjectDefTable *const definitions = globals->GetObjectDefTable();
    if (!definitions) return false;
    auto *const selector = static_cast<ifaces::cITSObjectSelector *>(
        definitions->FindRecord(object->GetObjectInfo()->GetLinkedInfo()->GetDataId()));
    if (!selector) return false;
    cITSObjectDefinition *const definition = selector->GetDefinition();
    if (!definition) return false;

    int32_t buildModeType;
    if (definition->TryGetField(kBuildModeTypeField, &buildModeType) && buildModeType > 0) return true;
    int32_t functionSort;
    int32_t functionSubsort;
    if (!definition->TryGetField(kFunctionSortField, &functionSort)) return false;
    if (!definition->TryGetField(kFunctionSubsortField, &functionSubsort)) return false;
    if (functionSort > 0 && functionSubsort > 0) return true;
    if (functionSort == 0 || functionSubsort != 0) return false;
    int32_t communitySort;
    return definition->TryGetField(kCommunitySortField, &communitySort) && communitySort > 0;
}

// ---- hook entry points ----

using Adapters = cTSUserToolEyedropperAdapters;

Adapters::Self *__fastcall Adapters::Construct(Self *self, void *) { return new (self) Self; }
void __fastcall Adapters::Destruct(Self *self, void *) { self->Self::~Self(); }
void __fastcall Adapters::UnidentifiedSlot11(Self *self, void *, uint32_t command) { self->Self::UnidentifiedSlot11(command); }
void __fastcall Adapters::OnActivateTool(Self *self, void *) { self->Self::OnActivateTool(); }
void __fastcall Adapters::OnEventDown(Self *self, void *, const int32_t *pos) { self->Self::OnEventDown(pos); }
void __fastcall Adapters::OnEventMove(Self *self, void *, const int32_t *pos) { self->Self::OnEventMove(pos); }
void __fastcall Adapters::OnDeactivateTool(Self *self, void *) { self->Self::OnDeactivateTool(); }
void __fastcall Adapters::UpdateTarget(Self *self, void *, int32_t x, int32_t y) { self->Self::UpdateTarget(x, y); }
