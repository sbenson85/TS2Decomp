// The object tool's questions about objects, definitions and the lot (src/ts/ObjectToolQueries.h). Built for size, as the
// original is.
#include "ts/ObjectToolQueries.h"

#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSlot.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/cObject.h"
#include "simantics/SimGeometry.h"
#include "simantics/cTSBehavior.h"
#include "ts/ObjectParts.h"
#include "ts/cITSGlobals.h"
#include "world/ObjectPlacementValidate.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"
#include "world/cWallEdge.h"
#include "world/cWallGraph.h"
#include "world/cWallVertex.h"

#include <algorithm>
#include <bit>
#include <cfloat>
#include <new>

using ifaces::cITSObjectDefinition;
using Object = ifaces::cTSObject;
using ifaces::TokenObjectInfo;
using nTSWorld::WorldPoint;
using ObjectPlacement::SnapErrorReport;
using objectparts::PartRef;

namespace {

// Fields of an object definition.
constexpr uint32_t kObjectTypeField = 9;
constexpr uint32_t kUnidentifiedField45 = 0x45;
constexpr uint32_t kUnidentifiedField4A = 0x4a;
constexpr uint32_t kLinkedGuidField = 0xce;
constexpr uint32_t kLinkedFromGuidField = 0xcf;

constexpr int32_t kDoorType = 8;
constexpr int32_t kWindowType = 9;

// Attributes of an object.
constexpr uint32_t kDirectionAttribute = 1;
constexpr uint32_t kFittingSlotsAttribute = 4;
constexpr uint32_t kSellingAttribute = 0x2b;
constexpr uint32_t kPlacementTypeAttribute = 0x3b;
constexpr uint32_t kDrawModeAttribute = 0x47;
constexpr uint32_t kFreeSaleAttribute = 0x6a;

constexpr int16_t kPlacementType3D = 0x3d;
constexpr uint32_t kStateFlag80000 = 0x80000;
constexpr int32_t kInvalidPlacementDrawMode = 7;
constexpr int32_t kWallEndsGraph = 7;
constexpr uint32_t kPlacementEndedMessage = 0xac76f625;

cITSObjectDefinition *MasterDefinitionOf(TokenObjectInfo *info)
{
    TokenObjectInfo *const master = info->GetLinkedInfo();
    return master ? master->GetDefinition() : nullptr;
}

// The definition's object type when it is a door or a window, else 0.
int32_t DoorOrWindowType(cITSObjectDefinition *definition)
{
    if (!definition) return 0;
    const int32_t type = definition->GetField(kObjectTypeField);
    return type == kDoorType || type == kWindowType ? type : 0;
}

// Runs the named tree on the object and hands over its three answers; false when there is none or it fails.
bool AskTree(Object *asked, cITSBehavior *trees, const char *name, uint16_t *arguments, int32_t *first, int32_t *second,
             int32_t *third)
{
    cRZString treeName(name);
    const auto treeId = static_cast<uint16_t>(trees->FindTree(&treeName, false, false));
    if (treeId == 0) return false;
    if (!asked->GetTreeSim()->CallTree(As<ifaces::TreeOwner>(trees), asked->GetObjectId(), treeId, asked->GetObjectId(),
                                        3, arguments, 0, 0)) {
        return false;
    }
    *first = asked->GetArgument(0);
    *second = asked->GetArgument(1);
    *third = asked->GetArgument(2);
    return true;
}

// The slot takes one of the kinds in `fitting`, and is free or the object's own.
bool SlotTakes(ifaces::cITSObjectSlot *slot, Object *object, uint32_t fitting)
{
    if (!slot || (slot->GetMaskForKind(slot->GetPlacementFlags()) & fitting) == 0) return false;
    const int16_t occupant = slot->GetOccupantId();
    return occupant == 0 || occupant == static_cast<int16_t>(object->GetObjectId());
}

const float *AsFloats(const WorldPoint &point) { return &point.x; }
float *AsFloats(WorldPoint &point) { return &point.x; }

} // namespace

namespace objecttool {

// 0x67cb44
cITSObjectDefinition *__cdecl DefinitionOf(uint32_t guid)
{
    auto *const record = static_cast<TokenObjectInfo *>(TSGlobals()->GetObjectDefTable()->FindRecord(guid));
    return record ? record->GetDefinition() : nullptr;
}

// 0x67cbec
int32_t __cdecl DoorOrWindowTypeOf(uint32_t guid)
{
    return DoorOrWindowType(DefinitionOf(guid));
}

// 0x67b3a1
uint32_t __cdecl LinkedGuidOf(uint32_t guid)
{
    cITSObjectDefinition *const definition = DefinitionOf(guid);
    return definition ? definition->GetField(kLinkedGuidField) : 0;
}

// 0x67bcfa
uint32_t __cdecl LinkedFromGuidOf(uint32_t guid)
{
    cITSObjectDefinition *const definition = DefinitionOf(guid);
    return definition ? definition->GetField(kLinkedFromGuidField) : 0;
}

// 0x67c1ea
bool __cdecl HasDefinitionFlag45Bit2(Object *candidate)
{
    cITSObjectDefinition *const definition = MasterDefinitionOf(candidate->GetObjectInfo());
    return definition && (definition->GetField(kUnidentifiedField45) & 4) != 0;
}

// 0x67c21e
bool __cdecl HasDefinitionFlag45Bit3(Object *candidate)
{
    cITSObjectDefinition *const definition = MasterDefinitionOf(candidate->GetObjectInfo());
    if (!definition || (definition->GetField(kUnidentifiedField45) & 8) == 0) return false;
    definition->GetField(kUnidentifiedField4A); // asked for and not used
    return true;
}

// 0x67cb88
bool __cdecl HasNoLinkedObject(Object *candidate)
{
    TokenObjectInfo *const info = candidate->GetObjectInfo();
    if (!info) return false;
    cITSObjectDefinition *const definition = MasterDefinitionOf(info);
    return definition && definition->GetField(kLinkedGuidField) == 0;
}

// 0x67cc12
int32_t __cdecl DoorOrWindowTypeOfObject(Object *opening)
{
    TokenObjectInfo *const info = opening->GetObjectInfo();
    return info ? DoorOrWindowType(info->GetDefinition()) : 0;
}

// 0x67efda
bool __cdecl HasWallAlignedPart(Object *multiTile)
{
    if (!multiTile->ForwardsPrimitives()) return false;
    for (PartRef part = objectparts::LeadPart(multiTile); part; part = part->GetNextHost()) {
        if (part->GetMainObject()->IsAttribute28Bit8Set()) return true;
    }
    return false;
}

// 0x67c1bc
bool __cdecl IsPlacementType3DNotifyingWorld(Object *placed)
{
    return placed && static_cast<int16_t>(placed->GetAttribute(kPlacementTypeAttribute)) == kPlacementType3D &&
           placed->NotifiesWorldOnUnplace();
}

// 0x67cbc4
bool __cdecl CanSell(Object *offered)
{
    return (offered->GetAttribute(kFreeSaleAttribute) & 2) != 0 || (offered->GetAttribute(kSellingAttribute) & 0x40) == 0;
}

// 0x67b9bd
bool __cdecl GetLinkData(Object *linkable, int32_t *first, int32_t *second, int32_t *kind)
{
    auto *const trees = As<cITSBehavior>(linkable->GetObjectInfo()->GetStringOwner());
    return AskTree(linkable, trees, ts2_rva_10dc94c, nullptr, first, second, kind);
}

// 0x67c17a
bool __cdecl IsLinkable(Object *linkable, bool anyKind)
{
    int32_t first, second, kind;
    if (!GetLinkData(linkable, &first, &second, &kind)) return false;
    return kind == 1 || kind == 4 || (anyKind && kind >= 1 && kind <= 7);
}

// 0x67ef09
void __cdecl SetStateFlag80000(Object *target, bool on)
{
    const uint32_t flags = target->GetStateFlags();
    target->SetStateFlags(on ? flags | kStateFlag80000 : flags & ~kStateFlag80000);
}

// 0x67eb44
void __cdecl SetStateFlag80000OnParts(Object *target, bool on)
{
    if (!target->ForwardsPrimitives()) {
        SetStateFlag80000(target, on);
        return;
    }
    for (PartRef part = objectparts::LeadPart(target); part; part = part->GetNextHost()) {
        SetStateFlag80000(part->GetMainObject(), on);
    }
}

// 0x67e9b5
bool __cdecl RefreshTransform(Object *moved)
{
    if (!moved || !moved->IsAttribute28Bit9Set()) return false;
    if (!moved->ForwardsPrimitives()) {
        moved->NotifyTransformChanged();
        return true;
    }
    PartRef tracker;
    if (moved->QueryInterface(objectparts::kTrackerIid, tracker.AsPPVoid())) {
        tracker->GetLeadHost()->GetMainObject()->NotifyTransformChanged();
    }
    return true;
}

// 0x67f341
void __stdcall SetModelValid(nTSSG::cIObject *model, bool valid)
{
    if (!model) return;
    if (!valid) {
        model->SetDrawMode(kInvalidPlacementDrawMode);
        return;
    }
    model->LoadAttribute47();
    auto *const owner = static_cast<Object *>(model->GetOwner());
    model->SetDrawMode(static_cast<int16_t>(owner->GetAttribute(kDrawModeAttribute)));
}

// 0x67bab0
bool __cdecl GetSlotRedirection(int16_t objectId, int32_t lastSlot, int32_t lastContainerId, Object *container,
                                int32_t *otherId, int32_t *first, int32_t *last)
{
    uint16_t arguments[4] = {static_cast<uint16_t>(objectId), static_cast<uint16_t>(lastSlot),
                             static_cast<uint16_t>(lastContainerId), 0};
    return AskTree(container, As<cITSBehavior>(container->GetTreeOwner()), ts2_rva_10dc950, arguments, otherId, first, last);
}

// 0x67b66f
bool __cdecl FindSlotOnTile(const nTSWorld::WorldTile *tile, int32_t lastSlot, int32_t lastContainerId, Object *object,
                            uint32_t cycle, Object **container, int16_t *slot)
{
    const int32_t objects = worldsvc::GetWorldDB()->CountObjects(tile);
    for (int32_t index = 0; index < objects; ++index) {
        auto *place = static_cast<Object *>(worldobjects::TileObject(index, tile, 1));
        if (!place || object->SharesGroupWith(place)) continue;

        int32_t otherId, first, last;
        if (place->IsAttribute62Bit2Set() &&
            GetSlotRedirection(object->GetObjectId(), lastSlot, lastContainerId, place, &otherId, &first, &last)) {
            if (auto *const other = static_cast<Object *>(TSGlobals()->GetObjectTable()->FindObject(otherId))) {
                place = other;
                if (lastContainerId != -1 && static_cast<int16_t>(other->GetObjectId()) != lastContainerId) cycle = 0;
            }
            if (last >= first) cycle %= last - first + 1;
            cycle += first;
        }

        Object *const holder = place->GetSlotPart();
        if (!holder) continue;
        const auto slots = static_cast<int32_t>(holder->GetSlotCount());
        if (slots == 0) continue;
        const uint32_t fitting = object->GetAttribute(kFittingSlotsAttribute);
        const auto takes = [&](int32_t at) {
            return SlotTakes(static_cast<ifaces::cITSObjectSlot *>(holder->GetSlot(at)), object, fitting);
        };

        int32_t at = 0;
        while (at < slots && !takes(at)) ++at;
        const auto skipped = static_cast<int32_t>(cycle % slots);
        if (skipped > 0) {
            at = at % slots + skipped;
            while (at < slots + skipped && !takes(at % slots)) ++at;
        }
        if (at < slots + skipped) {
            *container = holder;
            *slot = static_cast<int16_t>(at % slots);
            return true;
        }
    }
    return false;
}

// 0x6796db
void __cdecl RotateTileStep(uint32_t facing, int32_t *x, int32_t *y)
{
    const int32_t fromX = *x, fromY = *y;
    *x = *y = 0;
    switch (facing % 8) {
    case 0: *x = fromX, *y = fromY; break;
    case 2: *x = -fromY, *y = fromX; break;
    case 4: *x = -fromX, *y = -fromY; break;
    case 6: *x = fromY, *y = -fromX; break;
    }
}

// 0x682aee
bool __cdecl WallEndsAt(const float *vertex)
{
    nTSWorld::cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    nTSWorld::cIWallVertex *const post = partitions->GraphForKind(kWallEndsGraph)->FindVertex(vertex);
    if (!post) return false;

    const auto *const from = reinterpret_cast<const nTSWorld::LayerVertex *>(vertex);
    nTSWorld::cIWallEdge *const first = post->FirstEdge();
    nTSWorld::cIWallEdge *edge = first;
    do {
        const auto *const to = reinterpret_cast<const nTSWorld::LayerVertex *>(edge->DestVertex()->Position());
        const worldstructure::WallSegment segment{*from, *to};
        const uint32_t wall = partitions->GetWallId(&segment);
        if (!worldcatalog::IsKind1Or3(&wall)) return true;
        edge = edge->OnextC();
    } while (edge != first);
    return false;
}

// 0x67c89c
float __cdecl HighestCornerAround(float x, float y, int32_t level)
{
    const auto heightAt = [level](float cornerX, float cornerY) {
        const WorldPoint corner{cornerX, cornerY, level};
        return static_cast<float>(worldheights::GroundHeightAt(&corner));
    };
    const float left = x - 0.5f, right = x + 0.5f;
    const float bottom = y - 0.5f, top = y + 0.5f;
    const float leftBottom = heightAt(left, bottom);
    const float leftTop = heightAt(left, top);
    const float rightBottom = heightAt(right, bottom);
    const float rightTop = heightAt(right, top);
    return std::max(std::max(leftBottom, leftTop), std::max(rightBottom, rightTop));
}

// 0x67c79f
WorldPoint *__cdecl SlotWorldPosition(WorldPoint *out, uint32_t slot, Object *object)
{
    if (!object) {
        *out = {-1.0f, -1.0f, 0};
        return out;
    }
    float position[3];
    object->GetSlotOffset(position, slot);
    float rotation[4];
    simgeom::NotchQuaternion(rotation, object->GetAttribute(kDirectionAttribute));
    simgeom::RotateByQuaternion(position, rotation);

    const auto *const fixed = static_cast<const int32_t *>(object->GetFixedPosition());
    const int32_t place[2] = {fixed[0], fixed[1]};
    float base[3];
    worldmath::FixedToPosition(base, place, object->GetCategory());
    for (int axis = 0; axis < 3; ++axis) position[axis] += base[axis];

    WorldPoint point;
    worldheights::WithLevelOfGround(&point, position);
    *out = point;
    return out;
}

// 0x67c6ac
WorldPoint *__cdecl PartPosition(WorldPoint *out, Object *object, uint32_t guid)
{
    PartRef tracker;
    object->QueryInterface(objectparts::kTrackerIid, tracker.AsPPVoid());
    const PartRef lead(tracker->GetLeadHost());
    *out = {-1.0f, -1.0f, 0};
    for (ifaces::ObjectTrackerHost *part = lead.Get(); part; part = part->GetNextHost()) {
        Object *const main = part->GetMainObject();
        if (!main || main->GetObjectInfo()->GetDataId() != guid) continue;
        const int32_t level = main->GetCategory();
        float position[3];
        simgeom::PositionToFloats(position, static_cast<const int32_t *>(main->GetFixedPosition()), level);
        *out = {position[0], position[1], std::bit_cast<int32_t>(position[2])};
        break;
    }
    return out;
}

// 0x67c9bf
bool __cdecl SegmentBounds(const worldobjects::FootprintSegmentSet *segments, const float *position,
                           const int32_t *facing, WorldPoint *first, WorldPoint *last)
{
    using nTSWorld::LayerVertex;
    if (segments->empty() || !first || !last) return false;

    auto *const lowest = reinterpret_cast<LayerVertex *>(first);
    auto *const highest = reinterpret_cast<LayerVertex *>(last);
    const nTSWorld::LayerVertexLess before;
    bool started = false;
    for (const worldobjects::FootprintSegment &segment : *segments) {
        float turned[6];
        worldrect::RotateRect(turned, segment.v, facing);
        float moved[6];
        worldrect::OffsetRect(moved, turned, position);
        const auto &[from, to] = *reinterpret_cast<const worldstructure::WallSegment *>(moved);
        if (!started) {
            started = true;
            const bool inOrder = before(from, to);
            *lowest = inOrder ? from : to;
            *highest = inOrder ? to : from;
        }
        if (before(from, *lowest)) *lowest = from;
        if (before(*highest, to)) *highest = to;
    }
    return true;
}

// 0x679f73
bool __cdecl FootprintBounds(Object *multiTile, const int32_t *facing, const WorldPoint *position, WorldPoint *smallest,
                             WorldPoint *largest)
{
    PartRef tracker;
    if (!multiTile->QueryInterface(objectparts::kTrackerIid, tracker.AsPPVoid())) return false;
    ifaces::ObjectTrackerHost *part = tracker->GetLeadHost();

    WorldPoint offset;
    ObjectPlacement::PartOffsetFromLead(AsFloats(offset), tracker.Get(), facing);
    const WorldPoint lead{position->x - offset.x, position->y - offset.y, position->level - offset.level};

    WorldPoint low{FLT_MAX, FLT_MAX, position->level};
    WorldPoint high{0.0f, 0.0f, position->level};
    for (; part; part = part->GetNextHost()) {
        ObjectPlacement::PartOffsetFromLead(AsFloats(offset), part, facing);
        const WorldPoint at{lead.x + offset.x, lead.y + offset.y, lead.level + offset.level};
        const int32_t tiles = part->GetMainObject()->GetFootprintTileCount();
        for (int32_t tile = 0; tile < tiles; ++tile) {
            float rect[6], turned[6], moved[6], edge[6];
            part->GetMainObject()->GetFootprintTileRect(rect, tile);
            worldrect::RotateRect(turned, rect, facing);
            worldrect::CanonicalSegment(edge, worldrect::OffsetRect(moved, turned, AsFloats(at)));
            low.x = std::min(low.x, std::min(edge[0], edge[3]));
            low.y = std::min(low.y, std::min(edge[1], edge[4]));
            high.x = std::max(high.x, std::max(edge[0], edge[3]));
            high.y = std::max(high.y, std::max(edge[1], edge[4]));
        }
    }
    *smallest = low;
    *largest = high;
    return true;
}

// 0x679b89
worldstructure::WallSegment *__fastcall WallSegmentConstructors::FromEnds(worldstructure::WallSegment *self, void *,
                                                                          const nTSWorld::LayerVertex *from,
                                                                          const nTSWorld::LayerVertex *to)
{
    return new (self) worldstructure::WallSegment{*from, *to};
}

// 0x679b5e
worldstructure::WallSegment *__fastcall WallSegmentConstructors::Copy(worldstructure::WallSegment *self, void *,
                                                                      const worldstructure::WallSegment *other)
{
    return new (self) worldstructure::WallSegment{*other};
}

// 0x679972
SnapErrorReport *__fastcall SnapErrorReportConstructors::Copy(SnapErrorReport *self, void *, const SnapErrorReport *other)
{
    return new (self) SnapErrorReport{*other};
}

// 0x67be06
void __cdecl PostPlacementEnded()
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    if (!message) return;
    message->SetType(kPlacementEndedMessage);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}

} // namespace objecttool
