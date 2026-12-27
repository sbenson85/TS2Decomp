// Moving a point out of the objects around it (src/ts/GoHerePlacement.h). Built for speed (/O2), as the original is.
#include "ts/GoHerePlacement.h"

#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/StaticGetters.h"
#include "ts/cTSObjectFootprint.h"
#include "world/ObjectPlacementRects.h"
#include "world/ObjectPlacementRules.h"
#include "world/WorldIterators.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

using ifaces::cITSPerson;

using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using ObjectPlacement::rects::Rect;
using ObjectPlacement::rects::RectAt;

namespace gohere {

namespace {

constexpr uint32_t kPersonIid = 0x5a69d3d5;

// Person data 0x44, read with flag 1.
constexpr uint32_t kPersonFlagsEntry = 0x44;
constexpr uint16_t kStandsAnywhere = 1u << 1;

constexpr int32_t kKindPerson = 2;
constexpr int32_t kKindDoorOrWindow = 8;

// The event that asks an object whether it lets another one through.
constexpr uint32_t kMayIntersectEvent = 5;

// The layers of a footprint: the object's own, and the room it takes to use it.
constexpr int32_t kFootprintLayers[] = {0, 2};

// How far past an edge a point is put, so that it no longer counts as inside.
constexpr float kPastTheEdge = 0.0001f;

struct WorldRef : ScopedRef {
    ~WorldRef() { ReleaseObject(); }
    nTSWorld::cIWorldDB *operator->() const { return static_cast<nTSWorld::cIWorldDB *>(mObject); }
};

// Widens `push` so that it takes `at` past the nearer end of low..high, which contains it.
void WidenPush(float *push, float at, float middle, float low, float high)
{
    if (middle < at) {
        if (at < high) *push = std::max(*push, (high + kPastTheEdge) - at);
    } else {
        *push = std::min(*push, (low - kPastTheEdge) - at);
    }
}

// Moves the point out of the rectangles, each grown by `margin`: by the shorter of the two ways out, or by both when
// neither is longer than the margin.
void PushOut(WorldPoint *point, const float *begin, const float *end, float margin)
{
    float pushX = 0.0f;
    float pushY = 0.0f;
    for (const float *words = begin; words != end; words += 4) {
        const Rect rect = RectAt(words);
        const float left = rect.x1 - margin;
        const float right = rect.x2 + margin;
        const float bottom = rect.y1 - margin;
        const float top = rect.y2 + margin;
        if (!(left <= point->x && point->x <= right && bottom <= point->y && point->y <= top)) continue;
        WidenPush(&pushX, point->x, (rect.x1 + rect.x2) * 0.5f, left, right);
        WidenPush(&pushY, point->y, (rect.y1 + rect.y2) * 0.5f, bottom, top);
    }
    if (pushX == 0.0f && pushY == 0.0f) return;

    const float shortWay = margin + kPastTheEdge + kPastTheEdge;
    const float distanceX = std::fabs(pushX);
    const float distanceY = std::fabs(pushY);
    if (distanceY <= distanceX) {
        point->y += pushY;
        if (distanceX < shortWay) point->x += pushX;
    } else {
        if (distanceY < shortWay) point->y += pushY;
        point->x += pushX;
    }
}

// Out of a door or window, and of the room it takes to use it.
void PushOutOfDoor(WorldPoint *point, ifaces::cTSObject *door, float margin)
{
    for (const int32_t layer : kFootprintLayers) {
        RectBuffer rects;
        const int32_t facing = door->GetFacingNotch();
        float position[3];
        door->GetDefinitionKey(position);
        if (ObjectPlacement::CollectFootprintRects(door, position, &facing, layer, 1,
                                                   reinterpret_cast<FootprintCache *>(&rects)))
            PushOut(point, rects.mBegin, rects.mEnd, margin);
    }
}

// Whether the two objects may not stand in each other.
bool IsInTheWay(ifaces::cTSObject *subject, ifaces::cTSObject *other, bool ignorePeople)
{
    if (subject->ObjectKind() == kKindPerson) {
        if (other->HasStateFlags14() || subject->HasStateFlags14()) return false;
    } else if (other->ObjectKind() == kKindPerson && subject->HasStateFlags14()) {
        return false;
    }
    if (other->UnidentifiedSlot144()) return false;
    if (ignorePeople && other->ObjectKind() == kKindPerson) return false;
    return !subject->NotifyObjectEvent(kMayIntersectEvent, other->GetObjectId(), nullptr, 1, 0) &&
           !other->NotifyObjectEvent(kMayIntersectEvent, subject->GetObjectId(), nullptr, 1, 0);
}

void PushOutOfObject(WorldPoint *point, ifaces::cTSObject *object, float margin)
{
    float position[3];
    object->GetDefinitionKey(position);
    int32_t facing = object->GetFacingNotch();
    const FootprintCache &footprint = *static_cast<const FootprintCache *>(object->GetFootprintRects(position, &facing));
    PushOut(point, footprint.mBegin, footprint.mEnd, margin);
}

// Calls visit(object) for what stands on the lot's tiles up to `reach` tiles from the centre, but not nearer than
// `skipped` tiles.
template <class Visit>
void VisitObjectsAround(const WorldRef &world, const int32_t *centre, int32_t skipped, int32_t reach, const Visit &visit)
{
    const worlditer::TileCoord low = {centre[0] - reach, centre[1] - reach, centre[2]};
    const worlditer::TileCoord high = {centre[0] + reach, centre[1] + reach, centre[2]};
    worlditer::TileBoxIterator box;
    for (box.Construct(&low, &high); !box.Done(); box.Next()) {
        worlditer::TileCoord at;
        box.Get(&at);
        if (std::abs(at.x - centre[0]) < skipped && std::abs(at.y - centre[1]) < skipped) continue;
        const WorldTile tile = {at.x, at.y, at.level, 0, {}};
        if (!world->IsInside(&tile)) continue;
        const int32_t count = world->CountObjects(&tile);
        for (int32_t index = 0; index < count; ++index) {
            if (auto *const object = static_cast<ifaces::cTSObject *>(worldobjects::TileObject(index, &tile, 1))) visit(object);
        }
    }
}

} // namespace

// 0x7e9e40
WorldPoint *__cdecl PushClearOfObjects(WorldPoint *out, ifaces::cTSObject *subject, const WorldPoint *point, float margin,
                                       bool ignorePeople, bool avoidDoors)
{
    WorldRef world;
    AcquireWorldDBRef(&world);

    WorldPoint moved = *point;
    cRZAutoRefCount<cITSPerson> person;
    const bool standsAnywhere = subject->QueryInterface(kPersonIid, person.AsPPVoid()) &&
                                (person->GetPersonData(kPersonFlagsEntry, 1) & kStandsAnywhere) != 0;
    if (!standsAnywhere && !subject->UnidentifiedSlot144()) {
        int32_t centre[3];
        worldmath::PositionToTile(centre, &point->x);
        VisitObjectsAround(world, centre, 0, 1, [&](ifaces::cTSObject *other) {
            if (avoidDoors && other->ObjectKind() == kKindDoorOrWindow) PushOutOfDoor(&moved, other, margin);
            if (IsInTheWay(subject, other, ignorePeople)) PushOutOfObject(&moved, other, margin);
        });
        if (avoidDoors) {
            VisitObjectsAround(world, centre, 2, 2, [&](ifaces::cTSObject *other) {
                if (other->IsKind8WithPlacementFlags50()) PushOutOfDoor(&moved, other, margin);
            });
        }
    }
    *out = moved;
    return out;
}

} // namespace gohere
