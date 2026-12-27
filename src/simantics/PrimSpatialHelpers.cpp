#include "simantics/PrimSpatialHelpers.h"

#include "compgeom/CompGeom.h"
#include "game/vtable.h"
#include "ifaces/cEdithMTObjectFace.h"
#include "ifaces/cIPartitionManager.h"
#include "ifaces/cITSObjectSlot.h"
#include "rz/StaticGetters.h"
#include "simantics/SimGeometry.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/cWorldDB.h"

#include <cstring>

namespace primspatial {
namespace {

constexpr uint32_t kMultiTileFaceIid = 0x5a6216f6u;
constexpr uint32_t kSlotEventCheck = 0x34u;
constexpr int32_t kFixedOne = 1 << 16;

constexpr int32_t kErrSlotOccupied = 0x0c;
constexpr int32_t kErrMissingSlot = 0x0e;
constexpr int32_t kErrInsufficientCapacity = 0x0f;
constexpr int32_t kErrMultiTileObject = 0x11;
constexpr int32_t kErrDisallowedSlotKind = 0x25;

// Query record passed to cIPartitionManager::WallOnCellEdge (slot 43).
struct WallEdgeQuery {
    int32_t mX;
    int32_t mY;
    int32_t mLevel;
    uint32_t mWallMask;
};
static_assert(sizeof(WallEdgeQuery) == 0x10, "WallEdgeQuery layout");

// Event payload passed to cTSObject::NotifyObjectEvent (slot 238) for kSlotEventCheck.
struct SlotCheckPayload {
    uint16_t mSlot;
    uint16_t mReserved0;
    uint32_t mReserved1;
};
static_assert(sizeof(SlotCheckPayload) == 8, "SlotCheckPayload layout");

// RAII holder for a queried cEdithMTObjectFace (released on return or throw).
struct MultiTileFaceRef {
    ifaces::cEdithMTObjectFace *mFace = nullptr;
    MultiTileFaceRef() = default;
    MultiTileFaceRef(const MultiTileFaceRef &) = delete;
    MultiTileFaceRef &operator=(const MultiTileFaceRef &) = delete;
    ~MultiTileFaceRef() noexcept
    {
        if (mFace != nullptr) mFace->Release();
    }
};

nGZCompGeom::Vec3 ToVec3(const float *values)
{
    nGZCompGeom::Vec3 v;
    std::memcpy(&v, values, sizeof(v));
    return v;
}

void RecordOnGroundError(ObjectPlacement::SnapState *state, int32_t code, const nGZCompGeom::Vec3 &position)
{
    ObjectPlacement::SnapErrorReport report(code, ObjectPlacement::kOnGround, position);
    state->Add(report);
}

void RecordOnGroundAboutError(ObjectPlacement::SnapState *state, int32_t code, const nGZCompGeom::Vec3 &position,
                              ifaces::cTSObject *about, uint32_t kind)
{
    ObjectPlacement::SnapErrorReport report(code, ObjectPlacement::kOnGround, position, about, kind);
    state->Add(report);
}

} // namespace

// 0x45c160
FixedOffset2D *FixedOffset2D::FromDirection(int32_t direction)
{
    int32_t x = 0;
    int32_t y = 0;
    switch (direction & 7) {
    case 0:
        x = -1;
        break;
    case 1:
        x = -1;
        y = 1;
        break;
    case 2:
        y = 1;
        break;
    case 3:
        x = 1;
        y = 1;
        break;
    case 4:
        x = 1;
        break;
    case 5:
        x = 1;
        y = -1;
        break;
    case 6:
        y = -1;
        break;
    case 7:
        x = -1;
        y = -1;
        break;
    }
    mX = x * kFixedOne;
    mY = y * kFixedOne;
    return this;
}

// 0x5795f0
void __cdecl SpatialChecks::RotateOctantPair(int32_t octant, int32_t *first, int32_t *second)
{
    const int32_t a = *first;
    const int32_t b = *second;
    const int32_t negA = static_cast<int32_t>(0u - static_cast<uint32_t>(a));
    const int32_t negB = static_cast<int32_t>(0u - static_cast<uint32_t>(b));
    *first = 0;
    *second = 0;
    switch (octant & 7) {
    case 0:
        *first = a;
        *second = b;
        break;
    case 2:
        *first = negB;
        *second = a;
        break;
    case 4:
        *first = negA;
        *second = negB;
        break;
    case 6:
        *first = b;
        *second = negA;
        break;
    default:
        break;
    }
}

// 0x546af0
uint32_t __cdecl SpatialChecks::GetTileWallMask(const uint8_t *tileBytes, int32_t direction)
{
    auto *world = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    int32_t tile[3];
    simgeom::TileFromBytes(tile, tileBytes);

    uint32_t mask = 0;
    for (uint32_t bit = 2; bit <= 0x20u; bit <<= 1) {
        WallEdgeQuery query{tile[0], tile[1], tile[2], bit};
        auto *partitions = As<ifaces::cIPartitionManager>(world->GetPartitions());
        if (partitions->WallOnCellEdge(&query)) {
            switch (bit) {
            case 2:
                mask |= 0x01u;
                break;
            case 4:
                mask |= 0x04u;
                break;
            case 8:
                mask |= 0x10u;
                break;
            default:
                break;
            }
        }
    }

    if (direction != 0) {
        const int32_t shift = 8 - (direction % 8);
        const uint32_t shifted = mask << shift;
        return ((static_cast<int32_t>(shifted) >> 8) | shifted) & 0xffu;
    }
    return mask;
}

// 0x57ea20
bool __cdecl SpatialChecks::MatchesMessageFilter(ifaces::cTSObject *object, uint32_t kind, int16_t ownerId,
                                                 int32_t category)
{
    auto hasRoomAtObjectTile = [](ifaces::cTSObject *subject) -> bool {
        uint8_t tileBytes[3];
        subject->GetTileBytes(tileBytes);
        int32_t tile[3];
        simgeom::TileFromBytes(tile, tileBytes);
        float centre[3];
        simgeom::TileCentre(centre, tile);
        auto *world = worldsvc::GetWorldDB();
        auto *partitions = As<ifaces::cIPartitionManager>(world->GetPartitions());
        const int16_t room = static_cast<int16_t>(partitions->GetRoomAtPosition(centre, 0, 1));
        return room != 0;
    };

    switch (kind) {
    case 0:
        return static_cast<int16_t>(object->GetOwnerId()) == ownerId;
    case 1:
        return static_cast<int32_t>(static_cast<int16_t>(object->GetCategory())) == category;
    case 3:
        return hasRoomAtObjectTile(object);
    case 4:
        return !hasRoomAtObjectTile(object);
    default:
        return true;
    }
}

// 0x7ebb10
bool __cdecl SpatialChecks::CheckSlotAttachment(ifaces::cTSObject *object, const float *worldPos,
                                                ifaces::cTSObject *container, int32_t slot,
                                                ObjectPlacement::SnapState *state)
{
    bool ok = true;
    const nGZCompGeom::Vec3 position = ToVec3(worldPos);
    auto *slotObj = static_cast<ifaces::cITSObjectSlot *>(container->GetSlot(slot));
    if (slotObj == nullptr) {
        if (state != nullptr) RecordOnGroundError(state, kErrMissingSlot, position);
        return false;
    }

    if (slotObj->GetOccupantId() != 0) {
        const int16_t occupant = slotObj->GetOccupantId();
        const int16_t objectId = static_cast<int16_t>(object->GetObjectId());
        if (occupant != objectId) {
            if (state == nullptr) return false;
            RecordOnGroundError(state, kErrSlotOccupied, position);
            ok = false;
        }
    }

    const uint32_t placementFlags = slotObj->GetPlacementFlags();
    (void)object->ObjectKind();
    (void)container->GetSlotCount();

    const int16_t objectWeight = static_cast<int16_t>(object->GetAttribute(0x1bu));
    const int16_t containerCapacity = static_cast<int16_t>(container->GetAttribute(0x1cu));
    if (containerCapacity < objectWeight) {
        if (state == nullptr) return false;
        RecordOnGroundError(state, kErrInsufficientCapacity, position);
        ok = false;
    }

    for (ifaces::cTSObject *cursor = container; cursor != nullptr; cursor = cursor->GetLinkedObject()) {
        const int16_t cursorId = static_cast<int16_t>(cursor->GetObjectId());
        const int16_t objectId = static_cast<int16_t>(object->GetObjectId());
        if (cursorId == objectId) {
            if (state == nullptr) return false;
            RecordOnGroundError(state, kErrSlotOccupied, position);
            ok = false;
        }
    }

    const int16_t allowedMask = static_cast<int16_t>(object->GetAttribute(4u));
    if (placementFlags == 0 ||
        (static_cast<int32_t>(allowedMask) & static_cast<int32_t>(slotObj->GetMaskForKind(placementFlags))) == 0) {
        if (state == nullptr) return false;
        RecordOnGroundAboutError(state, kErrDisallowedSlotKind, position, object, 2u);
        ok = false;
    }

    SlotCheckPayload payload{static_cast<uint16_t>(slot), 0u, 0u};
    const uint16_t subjectId = object->GetObjectId();
    if (container->NotifyObjectEvent(kSlotEventCheck, subjectId, &payload, 1u, 0u) != 0) {
        if (state == nullptr) return false;
        const int32_t code = static_cast<int16_t>(container->GetArgument(0u));
        RecordOnGroundAboutError(state, code, position, container, 1u);
        ok = false;
    }

    return ok;
}

// 0x7e8aa0
bool __cdecl SpatialChecks::CanSnapIntoSlot(ifaces::cTSObject *object, ifaces::cTSObject *container, uint32_t slot,
                                            ObjectPlacement::SnapState *state)
{
    bool ok = true;
    MultiTileFaceRef multiTile;
    void *rawFace = nullptr;
    if (object->QueryInterface(kMultiTileFaceIid, &rawFace) != 0) {
        // The original releases rawFace whenever non-null; valid QI implementations only populate it on success.
        multiTile.mFace = static_cast<ifaces::cEdithMTObjectFace *>(rawFace);
        if (state == nullptr) return false;
        float posWords[3];
        const void *posPtr = container->GetDefinitionKey(posWords);
        RecordOnGroundError(state, kErrMultiTileObject, ToVec3(static_cast<const float *>(posPtr)));
        ok = false;
    }

    float offset[3];
    container->GetSlotOffset(offset, slot);
    const uint16_t facing = container->GetAttribute(1u);
    float rotation[4];
    simgeom::NotchQuaternion(rotation, static_cast<int32_t>(facing));
    simgeom::RotateByQuaternion(offset, rotation);

    nTSWorld::WorldPoint worldPoint;
    worldheights::WithLevelOfGround(&worldPoint, offset);
    float basePos[3];
    container->GetDefinitionKey(basePos);
    float worldPos[3];
    worldPos[0] = worldPoint.x + basePos[0];
    worldPos[1] = worldPoint.y + basePos[1];
    std::memcpy(&worldPos[2], &basePos[2], sizeof(worldPos[2]));

    const bool slotOk = CheckSlotAttachment(object, worldPos, container, static_cast<int32_t>(slot), state);
    return slotOk && ok;
}

} // namespace primspatial
