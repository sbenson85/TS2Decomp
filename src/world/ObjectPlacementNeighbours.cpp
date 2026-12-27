// The neighbour validators of object placement (lane 261214za): ValidateAgainstNeighbour and ValidateNeighbours,
// src/world/ObjectPlacementRules.h.
#include "world/ObjectPlacementRules.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <functional>
#include <set>

#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSPerson.h"
#include "world/ObjectPlacementRects.h"
#include "world/WorldIterators.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"

namespace ObjectPlacement {

namespace {

using ifaces::cITSPerson;
using ifaces::cTSObject;
using nTSWorld::WorldTile;
using rects::CircleTouches;
using rects::ExtentOf;
using rects::FloorToTile;
using rects::IsNonEmpty;
using rects::PointAt;
using rects::Rect;
using rects::RectAt;
using rects::WithinMargin;

using PersonRef = cRZAutoRefCount<cITSPerson>;

constexpr uint32_t kPersonIid = 0x5a69d3d5;

// cITSPerson::GetPersonData's entry 0x44 (read with flag 1) and its bits.
constexpr uint32_t kPersonFlagsEntry = 0x44;
constexpr uint16_t kPersonAlwaysFits = 1u << 1;   // ValidateNeighbours: nothing around can be in the way
constexpr uint16_t kPersonPassesMarked = 1u << 5; // neighbours HasFlag0OrAttribute28Bit12 (slot 100) are not in the way

// The error ValidateAgainstNeighbour reports about the other object, and the kind its reports carry.
constexpr int32_t kErrorObjectInTheWay = 0xc;
constexpr uint32_t kReportAboutNeighbour = 0;

// The object kinds these rules ask about (cTSObject::ObjectKind).
constexpr int32_t kKindPerson = 2;
constexpr int32_t kKind8 = 8;

// The options word: bit 0 tests a person against the other's footprint, bit 1 a person's circle against a kind 8
// object, bit 2 a pet's head.
constexpr uint32_t kOptionPersonFootprint = 1u << 0;
constexpr uint32_t kOptionPersonCircle = 1u << 1;
constexpr uint32_t kOptionPetHead = 1u << 2;

// A person's footprint circle, and how close another person may stand.
constexpr float kPersonRadius = 0.3f;
constexpr float kPersonSpacing = 0.283f;

// Attribute 0x28 bit 14: the object does not mind people standing in its footprint.
constexpr uint32_t kPeopleAttribute = 0x28;
constexpr uint16_t kPeopleMayOverlap = 1u << 14;

// cTSObject::NotifyObjectEvent: may the two objects overlap (event 5, about the other's object id).
constexpr uint32_t kEventMayOverlap = 5;

// cITSPerson::BodyKind: the sizes whose head reaches past the footprint.
constexpr uint32_t kBodyLarge = 2;
constexpr uint32_t kBodySmall = 4;
constexpr uint32_t kBodyMedium = 8;
constexpr float kLargeHeadReach = 0.5f;
constexpr float kSmallHeadReach = 0.25f;

constexpr float kPi = 3.1415927f;

// The circle of a person's size around `centre` reaches one of the footprint's rectangles grown by `margin`: the extent
// first, then each rectangle.
bool FootprintReachesCircle(const FootprintCache &footprint, const float *centre, float margin)
{
    if (!CircleTouches(ExtentOf(footprint), centre, kPersonRadius, margin)) return false;
    for (const float *r = footprint.mBegin; r != footprint.mEnd; r += 4) {
        if (CircleTouches(RectAt(r), centre, kPersonRadius, margin)) return true;
    }
    return false;
}

// How far a pet's head reaches beyond its position, by body size.
float HeadReach(uint32_t bodyKind)
{
    if (bodyKind == kBodyLarge) return kLargeHeadReach;
    if (bodyKind == kBodySmall || bodyKind == kBodyMedium) return kSmallHeadReach;
    return 0.0f;
}

// The tiles of ValidateNeighbours' footprint walk, ordered by x, then y, then level.
struct TileKey {
    int32_t x, y, level;
    bool operator<(const TileKey &other) const
    {
        if (x != other.x) return x < other.x;
        if (y != other.y) return y < other.y;
        return level < other.level;
    }
};

// The objects found on the tiles, each held, in pointer order.
struct ByAddress {
    bool operator()(const ObjectRef &a, const ObjectRef &b) const { return std::less<cTSObject *>()(a.Get(), b.Get()); }
};
using ObjectSet = std::set<ObjectRef, ByAddress>;

// Adds every object standing on the tile (footprints included) to `objects`.
void CollectTileObjects(nTSWorld::cIWorldDB *world, const WorldTile &tile, ObjectSet *objects)
{
    const int32_t count = world->CountObjects(&tile);
    for (int32_t i = 0; i < count; ++i) {
        auto *const object = static_cast<cTSObject *>(worldobjects::TileObject(i, &tile, 1));
        if (!object) continue;
        const ObjectRef held(object);
        objects->insert(held);
    }
}

} // namespace

// Slot 144 (0x541680: attribute 8, the flags word GetFlagsWord answers, has bit 1 or bit 2 set) without the kind 9
// objects of definition type 0x93. The cTSObject flag questions these rules also ask: HasSiteFlag12 is attribute 0x2a bit 12
// (LacksSiteFlag12 answers it clear); HasFlag0OrAttribute28Bit12 is attribute 8 bit 0 or attribute 0x28 bit 12.
bool ObjectTraits::IsSpecial(cTSObject *object)
{
    return object->UnidentifiedSlot144() && !IsKind9DefinitionType93(object);
}

const FootprintCache &ObjectTraits::Footprint(cTSObject *object, float *where, int32_t *facing)
{
    return *static_cast<const FootprintCache *>(object->GetFootprintRects(where, facing));
}

// 0x7eced0 (noinline: the tests stand in on its address)
__declspec(noinline)
bool __cdecl ValidateAgainstNeighbour(cTSObject *subject, cTSObject *other, const float *position,
                                      const int32_t *facing, float height, float margin, uint32_t options,
                                      const FootprintCache *footprint, SnapState *state, bool *valid)
{
    if (subject->SharesGroupWith(other)) return true;

    PersonRef person;
    subject->QueryInterface(kPersonIid, person.AsPPVoid());
    const bool subjectSpecial = ObjectTraits::IsSpecial(subject);
    const bool subjectSiteFlag12 = subject->HasSiteFlag12();
    const bool subjectLacksSite12 = subject->LacksSiteFlag12();
    const bool personCircle = (options & kOptionPersonCircle) != 0;

    // Each failure: with no state the walk stops here.
    auto reportAbout = [&]() {
        *valid = false;
        if (!state) return false;
        state->Add(SnapErrorReport(kErrorObjectInTheWay, other, kReportAboutNeighbour));
        return true;
    };

    // The other object on the same tile: the stacking rules.
    uint8_t otherTile[3];
    const uint8_t *const theirs = other->GetTileBytes(otherTile);
    int32_t tile[3];
    int8_t tileBytes[3];
    const int8_t *const ours = worldmath::TileToBytes(tileBytes, worldmath::PositionToTile(tile, position));
    if (theirs[0] == static_cast<uint8_t>(ours[0]) && theirs[1] == static_cast<uint8_t>(ours[1]) &&
        theirs[2] == static_cast<uint8_t>(ours[2])) {
        const nTSWorld::WorldPoint point = PointAt(position);
        if (const int32_t code = ObjectConflictCode(subject, other, &point, facing, height)) {
            *valid = false;
            if (!state) return false;
            state->Add(SnapErrorReport(code, kOnGround, Vec3{position[0], position[1], position[2]}));
        }
    }

    float where[3];
    other->GetDefinitionKey(where);
    int32_t otherFacing = other->GetFacingNotch();

    if (subject->ObjectKind() == kKindPerson) {
        if (personCircle && other->ObjectKind() == kKind8 &&
            FootprintTouchesCircle(position, kPersonRadius, other, where, &otherFacing, margin)) {
            if (!reportAbout()) return false;
        }
        const bool otherFlags14 = other->HasStateFlags14() != 0;
        if (otherFlags14 || subject->HasStateFlags14()) return true;
    } else if (other->ObjectKind() == kKindPerson) {
        if (subject->HasStateFlags14()) return true;
        if (other->HasFlag0OrAttribute28Bit12()) {
            PersonRef otherPerson;
            if (other->QueryInterface(kPersonIid, otherPerson.AsPPVoid()) &&
                (otherPerson->GetPersonData(kPersonFlagsEntry, 1) & kPersonPassesMarked))
                return true;
        }
    } else {
        const bool otherSpecial = ObjectTraits::IsSpecial(other); // asked even when the subject is special
        if (subjectSpecial || otherSpecial) return true;
    }

    if (subject->NotifyObjectEvent(kEventMayOverlap, other->GetObjectId(), nullptr, 1, 0)) return true;
    if (other->NotifyObjectEvent(kEventMayOverlap, subject->GetObjectId(), nullptr, 1, 0)) return true;
    const bool otherSiteFlag12 = other->HasSiteFlag12();
    const bool otherLacksSite12 = other->LacksSiteFlag12();
    if (!(subjectSiteFlag12 && otherSiteFlag12) && !(subjectLacksSite12 && otherLacksSite12)) return true;

    // Two people: too close when their positions are.
    if (person && other->ObjectKind() == kKindPerson) {
        const float dx = where[0] - position[0];
        const float dy = where[1] - position[1];
        const float distance = static_cast<float>(std::sqrt(static_cast<double>(dx * dx + dy * dy)));
        if (distance < kPersonSpacing && !reportAbout()) return false; // comiss/jbe: a NaN distance is not too close
        return true;
    }

    if (subject->IsKind8WithPlacementFlags50()) {
        const FootprintCache &theirFootprint = ObjectTraits::Footprint(other, where, &otherFacing);
        if (FootprintsOverlapWithin(&theirFootprint, subject, position, facing, margin) && !reportAbout()) return false;
        return true;
    }

    // A person beside the subject: the person's circle against the subject's footprint.
    if (other->ObjectKind() == kKindPerson && !(subject->GetAttribute(kPeopleAttribute) & kPeopleMayOverlap)) {
        if (FootprintReachesCircle(*footprint, where, margin) && !reportAbout()) return false;
        return true;
    }

    // The subject a person: its circle (and a pet's head) against the other's footprint.
    if ((options & kOptionPersonFootprint) && person && !(other->GetAttribute(kPeopleAttribute) & kPeopleMayOverlap)) {
        const FootprintCache &theirFootprint = ObjectTraits::Footprint(other, where, &otherFacing);
        if (FootprintReachesCircle(theirFootprint, position, margin) && !reportAbout()) return false;
        if ((person->IsPetCode19To50() || person->IsPetCodeAbove50()) && (options & kOptionPetHead)) {
            const float reach = HeadReach(person->BodyKind());
            float head[3];
            subject->GetDefinitionKey(head);
            const float angle = static_cast<float>(subject->GetFacingNotch()) * kPi * 0.25f;
            head[0] = head[0] + static_cast<float>(std::sin(static_cast<double>(angle))) * reach;
            head[1] = head[1] + static_cast<float>(std::cos(static_cast<double>(angle))) * -reach;
            if (FootprintReachesCircle(theirFootprint, head, margin) && !reportAbout()) return false;
        }
        return true;
    }

    if (!person && other->IsKind8WithPlacementFlags50()) {
        if (FootprintsOverlapWithin(footprint, other, where, &otherFacing, margin) && !reportAbout()) return false;
        return true;
    }

    // Two objects: any rectangle of one within the margin of one of the other.
    const FootprintCache &theirFootprint = ObjectTraits::Footprint(other, where, &otherFacing);
    if (!IsNonEmpty(ExtentOf(*footprint)) || !IsNonEmpty(ExtentOf(theirFootprint)) ||
        !WithinMargin(ExtentOf(theirFootprint), ExtentOf(*footprint), margin))
        return true;
    for (const float *r = footprint->mBegin; r != footprint->mEnd; r += 4) {
        const Rect mine = RectAt(r);
        for (const float *s = theirFootprint.mBegin; s != theirFootprint.mEnd; s += 4) {
            const Rect theirRect = RectAt(s);
            if (IsNonEmpty(mine) && IsNonEmpty(theirRect) && WithinMargin(theirRect, mine, margin)) {
                if (!reportAbout()) return false;
                return true;
            }
        }
    }
    return true;
}

// 0x7edf60 (noinline: the tests stand in on its address)
__declspec(noinline)
bool __cdecl ValidateNeighbours(cTSObject *subject, const float *position, const int32_t *facing, float height,
                                float margin, uint32_t options, SnapState *state)
{
    bool valid = true;
    bool passMarked = false;
    PersonRef person;
    if (subject->QueryInterface(kPersonIid, person.AsPPVoid())) {
        if (person->GetPersonData(kPersonFlagsEntry, 1) & kPersonAlwaysFits) return true;
        passMarked = (person->GetPersonData(kPersonFlagsEntry, 1) & kPersonPassesMarked) != 0;
    }

    const FootprintCache &footprint =
        *static_cast<const FootprintCache *>(subject->GetFootprintRects(const_cast<float *>(position),
                                                                        const_cast<int32_t *>(facing)));
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    const int32_t level = std::bit_cast<int32_t>(position[2]);

    ObjectSet objects;
    // Slot 107 (0x531160): the object does not forward primitives (slot 104), and either is kind 8 with placement
    // flags 0x50 (slot 309) or has a nonzero definition field 0x4e.
    if (subject->UnidentifiedSlot107()) {
        // The tiles under each footprint rectangle and one around it, inside the lot.
        std::set<TileKey> tiles;
        for (const float *r = footprint.mBegin; r != footprint.mEnd; r += 4) {
            const Rect rect = RectAt(r);
            const int32_t xLow = FloorToTile(rect.x1) - 1;
            const int32_t xHigh = FloorToTile(rect.x2) + 1;
            const int32_t yLow = FloorToTile(rect.y1) - 1;
            const int32_t yHigh = FloorToTile(rect.y2) + 1;
            for (int32_t y = yLow; y <= yHigh; ++y) {
                for (int32_t x = xLow; x <= xHigh; ++x) {
                    const WorldTile tile = {x, y, level, 0, {}};
                    if (world->IsInside(&tile)) tiles.insert({x, y, level});
                }
            }
        }
        for (const TileKey &key : tiles) {
            CollectTileObjects(world, {key.x, key.y, key.level, 0, {}}, &objects);
        }
    } else {
        // The 3x3 tiles around the position.
        int32_t centre[3];
        worldmath::PositionToTile(centre, position);
        const worlditer::TileCoord lo = {centre[0] - 1, centre[1] - 1, centre[2]};
        const worlditer::TileCoord hi = {centre[0] + 1, centre[1] + 1, centre[2]};
        worlditer::TileBoxIterator box;
        for (box.Construct(&lo, &hi); !box.Done(); box.Next()) {
            worlditer::TileCoord at;
            box.Get(&at);
            const WorldTile tile = {at.x, at.y, at.level, 0, {}};
            if (world->IsInside(&tile)) CollectTileObjects(world, tile, &objects);
        }
    }

    for (const ObjectRef &held : objects) {
        const ObjectRef other(held.Get());
        if (passMarked && other->HasFlag0OrAttribute28Bit12()) continue;
        if (!ValidateAgainstNeighbour(subject, other.Get(), position, facing, height, margin, options, &footprint, state,
                                      &valid))
            break;
    }
    return valid;
}

} // namespace ObjectPlacement
