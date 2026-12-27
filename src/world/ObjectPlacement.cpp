// The object placement validator's entry points (lanes 261126e, 261211k, 261214za): src/world/ObjectPlacement.h.
#include "world/ObjectPlacement.h"

#include <bit>
#include <cmath>

#include "compgeom/CompGeom.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cITSObjectSlot.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "simantics/PrimSpatialHelpers.h"
#include "ts/cITSSlot.h"
#include "ts/cTSObjectFootprint.h"
#include "world/ObjectPlacementRects.h"
#include "world/ObjectPlacementRules.h"
#include "world/ObjectPlacementValidate.h"
#include "world/SnapState.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

namespace ObjectPlacement {

namespace {

using ifaces::cTSObject;
using ifaces::ObjectTrackerHost;

constexpr uint32_t kPlacementAttribute = 0x2a;
constexpr uint32_t kPlacementAttr52 = 0x52;
constexpr uint16_t kPlacementBlockedBit = 8;
constexpr uint16_t kPlacementExemptByteTileBit = 0x40;
constexpr uint32_t kTrackerIid = 0x5a6216f6; // the interface a multi-tile object answers to

// The snap errors these validators report.
constexpr int32_t kErrorOutsideLot = 2;
constexpr int32_t kErrorOffCentre = 4;
constexpr int32_t kErrorKindNotAllowed = 0x19;
constexpr int32_t kErrorSlotFacing = 0x2c;
constexpr int32_t kErrorDeckFoundation = 0x9a;
constexpr int32_t kErrorPlacementType6b = 0x94;
constexpr int32_t kErrorRugOnMaterial2 = 0x95;

// The kind-to-mask mapper service of the director framework, and the attribute its mask of kind 1 tests.
constexpr uint32_t kKindMaskClassId = 0xfba4da53;
constexpr uint32_t kKindMaskIid = 0xfba4da4d;
constexpr uint32_t kKindsAttribute = 4;
constexpr uint32_t kPlacementTypeAttribute = 0x3b;
constexpr uint16_t kPlacementType6b = 0x6b;
constexpr uint16_t kPlacementTypeRug = 0x68;
constexpr int32_t kRugMaterial2 = 2;

constexpr int32_t kKindPerson = 2;
constexpr int32_t kKind9 = 9;
constexpr int32_t kFacingNotches = 8;

Vec3 PointOf(const float *position) { return Vec3{position[0], position[1], position[2]}; }

} // namespace

// 0x7e8c60
__declspec(noinline) bool Validate(cTSObject *subject, const float *position, const int32_t *facing, float size,
                                   float size2, uint32_t word, SnapState *state) // noinline: the tests stand in on its address
{
    cRZAutoRefCount<ObjectTrackerHost> tracker;
    if (subject->QueryInterface(kTrackerIid, tracker.AsPPVoid()))
        return ValidateMultiTile(tracker.Get(), position, facing, size, size2, word, state);
    return ValidateSingle(subject, position, facing, size, size2, word, state);
}

// 0x7e8a30
bool __cdecl ValidateFacing(cTSObject *subject, const int32_t *facing, float size, SnapState *state)
{
    if (subject->GetLinkedObject() != nullptr) return (subject->GetAttribute(kPlacementAttribute) & kPlacementBlockedBit) == 0;
    float position[3];
    subject->GetDefinitionKey(position); // slot 42: the object's position
    return Validate(subject, position, facing, size, 0.0f, 0, state);
}

// 0x7e8c10
bool __cdecl ValidatePosition(cTSObject *subject, const float *position, float size, float size2, uint32_t word,
                              SnapState *state)
{
    const int32_t facing = subject->GetFacingNotch();
    return Validate(subject, position, &facing, size, size2, word, state);
}

// 0x7e87a0
bool __cdecl ValidateInPlace(cTSObject *subject, SnapState *state)
{
    cTSObject *const container = subject->GetLinkedObject();
    cRZAutoRefCount<ObjectTrackerHost> tracker;
    if (!subject->QueryInterface(kTrackerIid, tracker.AsPPVoid())) return ValidatePartInPlace(subject, container, state);

    bool valid = true;
    cRZAutoRefCount<ObjectTrackerHost> part(tracker->GetLeadHost());
    while (part) {
        if (!ValidatePartInPlace(part->GetMainObject(), container, state)) valid = false;
        part = part->GetNextHost();
    }
    return valid;
}

// 0x7e88a0
__declspec(noinline) bool __cdecl ValidatePartInPlace(cTSObject *subject, cTSObject *container,
                                                      SnapState *state) // noinline: the tests stand in on its address
{
    float position[3];
    subject->GetDefinitionKey(position); // slot 42: the object's position
    if (!container) {
        const int32_t facing = subject->GetFacingNotch();
        return ValidateSteps(subject, position, &facing, subject->GetStandingHeight(), 0.0f, 0, state);
    }

    const int32_t slotIndex = subject->GetContainerSlot();
    const bool attaches =
        primspatial::SpatialChecks::CheckSlotAttachment(subject, position, container, slotIndex, state);
    if ((subject->GetAttribute(kPlacementAttribute) & kPlacementBlockedBit) == 0) return attaches;
    auto *const slot = As<::cITSObjectSlot>(container->GetSlot(slotIndex));
    if (!slot) return attaches;

    const int32_t facing = subject->GetFacingNotch();
    const int32_t containerFacing = container->GetFacingNotch();
    if (facing != (container->GetSlotFacing(slot->AsSlot(), 0) + containerFacing) % kFacingNotches) {
        if (state) state->Add(SnapErrorReport(kErrorSlotFacing, kOnGround, PointOf(position)));
        return false;
    }
    return attaches;
}

// 0x7e84b0
__declspec(noinline) bool __cdecl ValidateMultiTile(ObjectTrackerHost *tracker, const float *position,
                                                    const int32_t *facing, float size, float size2, uint32_t word,
                                                    SnapState *state) // noinline: the tests stand in on its address
{
    ObjectTrackerHost *part = tracker->GetLeadHost();
    // The lead part's position: the tracker's own part moved back by its offset (levels as integers).
    float offset[3];
    PartOffsetFromLead(offset, tracker, facing);
    const float leadX = position[0] - offset[0];
    const float leadY = position[1] - offset[1];
    const uint32_t leadLevel = std::bit_cast<uint32_t>(position[2]) - std::bit_cast<uint32_t>(offset[2]);

    TileEdgeSegmentSet segments;
    bool invalid = false;
    int32_t onDeck = 0;
    int32_t parts = 0;
    for (; part; part = part->GetNextHost()) {
        PartOffsetFromLead(offset, part, facing);
        const float at[3] = {leadX + offset[0], leadY + offset[1],
                             std::bit_cast<float>(leadLevel + std::bit_cast<uint32_t>(offset[2]))};
        // The part's object is asked of the part for each use.
        if (!ValidateSingle(part->GetMainObject(), at, facing, size, size2, word, state)) invalid = true;
        CollectTileEdgeSegments(part->GetMainObject(), facing, at, &segments);
        if (part->GetMainObject()->ObjectKind() != kKind9 &&
            !worldheights::IsDefinitionType5(part->GetMainObject()) &&
            worldheights::ObjectOnDeckFoundation(part->GetMainObject(), at))
            ++onDeck;
        ++parts;
    }
    // Some parts on a deck foundation and some not.
    if (onDeck != 0 && onDeck != parts) {
        if (state) state->Add(SnapErrorReport(kErrorDeckFoundation, kOnGround, PointOf(position)));
        invalid = true;
    }
    if (segments.size() >= 2 && !ReportSharedSegmentEnds(&segments, state)) return false;
    return !invalid;
}

// 0x7e8d10
__declspec(noinline) bool __cdecl ValidateSingle(cTSObject *subject, const float *position, const int32_t *facing,
                                                 float size, float size2, uint32_t word,
                                                 SnapState *state) // noinline: the tests stand in on its address
{
    bool valid = true;
    if (subject->IsKind8Or9()) {
        // On the tile's centre, on its level.
        float centre[3];
        worldmath::PositionToTileCentre(centre, position);
        if (std::bit_cast<int32_t>(position[2]) != std::bit_cast<int32_t>(centre[2]) ||
            !nGZCompGeom::NearlyEqual(position[0], centre[0]) || !nGZCompGeom::NearlyEqual(position[1], centre[1])) {
            if (!state) return false;
            state->Add(SnapErrorReport(kErrorOffCentre, kOnGround, PointOf(position)));
            valid = false;
        }
        worldmath::TileQuadrant tile;
        if (worldheights::IsDeckFoundationKind4Tile(worldmath::PositionToTileQuadrant(&tile, position)) &&
            worldheights::IsKind8Object(subject)) {
            if (!state) return false;
            state->Add(SnapErrorReport(kErrorDeckFoundation, kOnGround, PointOf(position)));
            valid = false;
        }
    }
    const bool stepsValid = ValidateSteps(subject, position, facing, size, size2, word, state);
    return stepsValid && valid;
}

// 0x7ebde0
__declspec(noinline) bool __cdecl ValidateSteps(cTSObject *subject, const float *position, const int32_t *facing,
                                                float size, float size2, uint32_t word,
                                                SnapState *state) // noinline: the tests stand in on its address
{
    bool valid = true;
    const int32_t kind = subject->ObjectKind();
    const nTSWorld::WorldPoint point = rects::PointAt(position);
    if (!ValidateGroundAndSite(subject, &point, facing, state)) {
        if (!state) return false;
        valid = false;
    }
    if (kind != kKindPerson && !ValidateWalls(subject, position, facing, state)) {
        if (!state) return false;
        valid = false;
    }
    if (!ValidateNeighbours(subject, position, facing, size, size2, word, state)) {
        if (!state) return false;
        valid = false;
    }

    // The object's kinds (attribute 4) must include the mapper's kind 1.
    cRZAutoRefCount<cIGZUnknown> mapper;
    GZCOM()->GetClassObject(kKindMaskClassId, kKindMaskIid, mapper.AsPPVoid());
    const int32_t kinds = static_cast<int16_t>(subject->GetAttribute(kKindsAttribute));
    if ((static_cast<uint32_t>(kinds) & As<ifaces::cITSObjectSlot>(mapper.Get())->GetMaskForKind(1)) == 0) {
        if (!state) return false;
        state->Add(SnapErrorReport(kErrorKindNotAllowed, kOnGround, PointOf(position), subject, 2));
        valid = false;
    } else if (valid) {
        return true;
    }

    // A failed placement of these types reports one error only. Here there is a state: every failure without one has
    // returned false above (the original tests it again in both branches).
    if (subject->GetAttribute(kPlacementTypeAttribute) == kPlacementType6b) {
        state->Reset();
        state->Add(SnapErrorReport(kErrorPlacementType6b, kOnGround, PointOf(position)));
    } else if (subject->GetAttribute(kPlacementTypeAttribute) == kPlacementTypeRug &&
               static_cast<int16_t>(subject->GetRugMaterialKind()) == kRugMaterial2) {
        state->Reset();
        state->Add(SnapErrorReport(kErrorRugOnMaterial2, kOnGround, PointOf(position)));
    }
    return valid;
}

namespace {

bool CircleBlocksEdgeLine(uint32_t bit, float fracX, float fracY, float radius)
{
    const float kSqrt2 = static_cast<float>(std::sqrt(2.0));
    switch (bit) {
    case 1: return radius > fracY;
    case 2: return radius > fracX;
    case 4: return radius > 1.0f - fracY;
    case 8: return radius > 1.0f - fracX;
    case 0x10: return radius > std::fabs(fracY - (1.0f - fracX)) / kSqrt2;
    case 0x20: return radius > std::fabs(fracY - fracX) / kSqrt2;
    default: return false;
    }
}

bool CircleBlocksEdgeEndpoints(uint32_t bit, float fracX, float fracY, float radius)
{
    const float r2 = radius * radius;
    const float x2 = fracX * fracX;
    const float y2 = fracY * fracY;
    const float ix2 = (1.0f - fracX) * (1.0f - fracX);
    const float iy2 = (1.0f - fracY) * (1.0f - fracY);
    switch (bit) {
    case 1: return r2 > x2 + y2 || r2 > ix2 + y2;
    case 2: return r2 > y2 + x2 || r2 > iy2 + x2;
    case 4: return r2 > x2 + iy2 || r2 > ix2 + iy2;
    case 8: return r2 > y2 + ix2 || r2 > iy2 + ix2;
    case 0x10: return r2 > ix2 + y2 || r2 > iy2 + x2;
    case 0x20: return r2 > y2 + x2 || r2 > iy2 + ix2;
    default: return false;
    }
}

} // namespace

// 0x7e7e00
__declspec(noinline) bool __cdecl PositionBlocked(const float *position, float radius, bool blockSolidWalls,
                                                  bool blockSideObjects) // noinline: caller tests stand in on its address
{
    cRZAutoRefCount<nTSWorld::cIWorldDB> worldDb;
    if (cIGZFrameWork *const framework = RZFramework()) {
        framework->GetSystemService(nTSWorld::cWorldDB::kServiceId, nTSWorld::cWorldDB::kIid, worldDb.AsPPVoid());
    }

    const float floorX = static_cast<float>(std::floor(static_cast<double>(position[0])));
    const int32_t tileX = static_cast<int32_t>(floorX);
    const float fracX = position[0] - floorX;

    const float floorY = static_cast<float>(std::floor(static_cast<double>(position[1])));
    const int32_t tileY = static_cast<int32_t>(floorY);
    const float fracY = position[1] - floorY;

    const int32_t level = std::bit_cast<int32_t>(position[2]);

    for (uint32_t bit = 1; bit <= 0x20; bit <<= 1) {
        const worlditer::TileCoordBit edge{tileX, tileY, level, bit};
        if (!worldDb->GetPartitions()->WallOnCellEdge(&edge)) continue;

        int32_t kind = 0;
        if (bit == 0x10) {
            kind = 2;
        } else if (bit == 0x20) {
            kind = 3;
        }

        // Canonicalize +y (bit 4) and +x (bit 8) onto the neighbour tile's -y (bit 1) / -x (bit 2).
        int32_t cellX = tileX;
        int32_t cellY = tileY;
        uint32_t cellBit = bit;
        if (bit == 4) {
            ++cellY;
            cellBit = 1;
        } else if (bit == 8) {
            ++cellX;
            cellBit = 2;
        }

        const int32_t cell[5] = {cellX, cellY, level, static_cast<int32_t>(cellBit), kind};
        worldstructure::WallSegment segment;
        worldrect::CellToSegment(&segment.from.x, cell);
        // The original calls GetWallId (result discarded) before IsSolid.
        worldDb->GetPartitions()->GetWallId(&segment);
        if (!worldDb->GetPartitions()->IsSolid(&segment)) continue;

        const bool hasSideObject = worldstructure::FirstWallSideObjectAtSide(&edge) != nullptr;
        const bool checkLine = (blockSolidWalls && !hasSideObject) || (blockSideObjects && hasSideObject);
        const bool blocked = checkLine ? CircleBlocksEdgeLine(bit, fracX, fracY, radius)
                                       : CircleBlocksEdgeEndpoints(bit, fracX, fracY, radius);
        if (blocked) return true;
    }
    return false;
}

// 0x7e71c0
__declspec(noinline) bool __cdecl PointOnByteTile(const float *position, SnapState *state)
{
    nTSWorld::WorldTile tile{};
    worldmath::PositionToTile(&tile.x, position);
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (world->IsInside(&tile) && world->GetByteTile(&tile)) {
        if (state) state->Add(SnapErrorReport(kErrorOutsideLot, kOnGround, PointOf(position)));
        return true;
    }
    return false;
}

// 0x7e9af0
__declspec(noinline) bool __cdecl ObjectOnByteTile(cTSObject *subject, const float *position, const int32_t *facing,
                                                   SnapState *state)
{
    const uint16_t placementFlags = subject->GetAttribute(kPlacementAttribute);
    subject->GetAttribute(kPlacementAttr52); // asked by the original before testing bit 6
    if ((placementFlags & kPlacementExemptByteTileBit) != 0) return false;

    cRZAutoRefCount<ObjectTrackerHost> tracker;
    if (subject->QueryInterface(kTrackerIid, tracker.AsPPVoid())) {
        bool anyViolation = false;
        for (ObjectTrackerHost *part = tracker->GetLeadHost(); part; part = part->GetNextHost()) {
            float offset[3];
            PartOffsetFromLead(offset, part, facing);
            const float at[3] = {
                offset[0] + position[0],
                offset[1] + position[1],
                std::bit_cast<float>(std::bit_cast<int32_t>(position[2]) + std::bit_cast<int32_t>(offset[2])),
            };
            const bool wantsByteTile = part->GetMainObject()->IsAttribute28Bit10Set();
            if (PointOnByteTile(at, state)) {
                if (!wantsByteTile) {
                    if (!state) return true;
                    anyViolation = true;
                }
            } else if (wantsByteTile) {
                return true;
            }
        }
        return anyViolation;
    }

    if (!subject->UnidentifiedSlot107()) {
        const bool wantsByteTile = subject->IsAttribute28Bit10Set();
        const bool onByteTile = PointOnByteTile(position, state);
        return onByteTile != wantsByteTile;
    }

    const bool wantsByteTile = subject->IsAttribute28Bit10Set();
    const auto *const footprint = static_cast<const FootprintCache *>(
        subject->GetFootprintRects(const_cast<float *>(position), const_cast<int32_t *>(facing)));
    bool anyOn = false;
    bool allOn = true;
    for (const float *rect = footprint->mBegin; rect != footprint->mEnd; rect += 4) {
        const float c0[3] = {rect[0], rect[1], position[2]};
        const float c1[3] = {rect[0], rect[3], position[2]};
        const float c2[3] = {rect[2], rect[1], position[2]};
        const float c3[3] = {rect[2], rect[3], position[2]};
        const bool b0 = PointOnByteTile(c0, state);
        const bool b1 = PointOnByteTile(c1, state);
        const bool b2 = PointOnByteTile(c2, state);
        const bool b3 = PointOnByteTile(c3, state);
        if (b0 && b1 && b2 && b3) {
            anyOn = true;
        } else {
            allOn = false;
            if (b0 || b1 || b2 || b3) anyOn = true;
        }
    }
    if (anyOn) return wantsByteTile ? !allOn : true;
    return wantsByteTile;
}

} // namespace ObjectPlacement
