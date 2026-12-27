// Selling an object with everything it holds (src/ts/ObjectSale.h). Built for size, as the original is.
#include "ts/ObjectSale.h"

#include "gz/cRZAutoRefCount.h"
#include "ifaces/cTSObject.h"
#include "sg/DesignMode.h" // ObjectById
#include "ts/CornerObjectWalls.h"
#include "ts/ObjectParts.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/ObjectToolQueries.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSUserToolUndoableObject.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/ObjectPlacementRules.h"

using ifaces::ObjectTrackerHost;
using objectparts::PartRef;
using ObjectPlacement::ObjectTraits;

namespace objectsale {
namespace {

constexpr uint32_t kPlacementTypeAttribute = 0x3b;

// The robot kinds and the tray. A robot and a robot's base go when nobody is using them, though they may not be moved
// (0x6b0a4d); of a display or serving tray only what it holds goes (0x6b0a92).
constexpr uint16_t kRobotType = 0x70;
constexpr uint16_t kRobotBaseType = 0x71;
constexpr uint16_t kTrayType = 0x7b;

// The ids of an elevator's neighbours.
constexpr uint32_t kObjectAboveAttribute = 0x50;
constexpr uint32_t kObjectBelowAttribute = 0x51;
constexpr int32_t kNoNeighbour = -1;

// The original has the pair of functions twice: the sledgehammer's also knows what is part of the building.
enum class Seller {
    Sledgehammer,
    RoofRecord,
};

template <Seller seller>
bool SellContentsFor(cTSObject *holder, cTSUserToolUndoable *parent, cTSUserToolUndoable *record, bool keepsObject,
                     cITSUserToolUndoManager *manager, SnapState *state);

// The object, or its lead part when it has several.
cTSObject *LeadObject(cTSObject *part)
{
    cRZAutoRefCount<ObjectTrackerHost> tracker;
    if (!part->QueryInterface(objectparts::kTrackerIid, tracker.AsPPVoid())) return part;
    ObjectTrackerHost *const lead = tracker->GetLeadHost();
    return lead ? lead->GetMainObject() : part;
}

template <Seller seller>
bool SellFor(cTSObject *sold, cTSUserToolUndoable *parent, cITSUserToolUndoManager *manager, SnapState *state)
{
    constexpr bool kSellsBuildingParts = seller == Seller::Sledgehammer;

    cRZAutoRefCount<cTSUserToolUndoableObject> record;
    undorecords::Renew(record, manager);

    bool emptied = true;
    if (sold->ForwardsPrimitives()) {
        // ORIGINAL-BUG: (0x6b07b0, 0x6be03c) only the last part's answer counts: what another part holds may be left.
        for (PartRef part = objectparts::LeadPart(sold); part; part = part->GetNextHost()) {
            emptied = SellContentsFor<seller>(part->GetMainObject(), parent, record.Get(), false, manager, state);
        }
    } else {
        const bool keepsObject = IsPlacementType7B(sold);
        if (!placementrules::CanMoveObject(sold, state)) {
            emptied = SellContentsFor<seller>(sold, parent, record.Get(), keepsObject, manager, state);
            if (keepsObject) {
                record->Shutdown();
                return true;
            }
        }
    }

    if (emptied) {
        cTSObject *const lead = LeadObject(sold);
        const bool maySell = placementrules::CanMoveObject(lead, state) ||
                             (kSellsBuildingParts && objecttool::IsLinkable(lead, true)) || IsUnusedType70Or71(lead);
        if (maySell && record->PickUpObject(lead)) {
            const bool hasWalls = kSellsBuildingParts && ObjectTraits::IsPlacementType76(lead); // an elevator
            if (hasWalls) {
                cRZAutoRefCount<cTSUserToolUndoableWall> walls;
                undorecords::Renew(walls, manager);
                cornerwalls::RemoveWallsOf(lead, walls.Get());
                UserToolBuyBuildHelpers::AddPreChild(record.Get(), walls.Get());
            }
            if (record->DeleteObject()) {
                UserToolBuyBuildHelpers::AddPreChild(parent, record.Get());
                return true;
            }
        }
    }
    record->Commit();
    record->Shutdown();
    return false;
}

template <Seller seller>
bool SellContentsFor(cTSObject *holder, cTSUserToolUndoable *parent, cTSUserToolUndoable *record, bool keepsObject,
                     cITSUserToolUndoManager *manager, SnapState *state)
{
    const uint32_t count = holder->GetSlotCount();
    for (uint32_t i = 0; i < count; ++i) {
        cTSObject *const held = holder->GetSlotObject(static_cast<int32_t>(i));
        if (held && !SellFor<seller>(held, keepsObject ? parent : record, manager, state)) return false;
    }
    return true;
}

bool HasPlacementType(cTSObject *candidate, uint16_t type)
{
    return candidate->GetAttribute(kPlacementTypeAttribute) == type;
}

int32_t NeighbourId(cTSObject *neighbour, uint32_t attribute)
{
    return static_cast<int16_t>(neighbour->GetAttribute(attribute));
}

cTSObject *ObjectById(int32_t id) { return static_cast<cTSObject *>(DesignMode::ObjectById(static_cast<int16_t>(id))); }

// Sells the objects from `id` on, `next` telling each one's successor. False when one may not go; an id without an object
// ends the walk.
template <class Next>
bool SellChain(int32_t id, Next next, cTSUserToolUndoable *parent, cITSUserToolUndoManager *manager, SnapState *state)
{
    while (id != kNoNeighbour) {
        cTSObject *const object = ObjectById(id);
        if (!object) break;
        id = next(object); // before the object goes
        if (!SellObject(object, parent, manager, state)) return false;
    }
    return true;
}

} // namespace

// 0x6b07b0
bool __cdecl SellObject(cTSObject *sold, cTSUserToolUndoable *parent, cITSUserToolUndoManager *manager,
                        SnapState *state)
{
    return SellFor<Seller::Sledgehammer>(sold, parent, manager, state);
}

// 0x6afce0
bool __cdecl SellContents(cTSObject *holder, cTSUserToolUndoable *parent, cTSUserToolUndoable *record, bool keepsObject,
                          cITSUserToolUndoManager *manager, SnapState *state)
{
    return SellContentsFor<Seller::Sledgehammer>(holder, parent, record, keepsObject, manager, state);
}

// 0x6be03c
bool __cdecl SellRoofObject(cTSObject *sold, cTSUserToolUndoable *parent, cITSUserToolUndoManager *manager,
                            SnapState *state)
{
    return SellFor<Seller::RoofRecord>(sold, parent, manager, state);
}

// 0x6bdf07
bool __cdecl SellRoofObjectContents(cTSObject *holder, cTSUserToolUndoable *parent, cTSUserToolUndoable *record,
                                    bool keepsObject, cITSUserToolUndoManager *manager, SnapState *state)
{
    return SellContentsFor<Seller::RoofRecord>(holder, parent, record, keepsObject, manager, state);
}

// 0x6b062a
bool __cdecl SellElevator(cTSObject *elevatorPart, cTSUserToolUndoable *parent, cITSUserToolUndoManager *manager,
                          SnapState *state)
{
    const int32_t below = NeighbourId(elevatorPart, kObjectBelowAttribute);
    const int32_t above = NeighbourId(elevatorPart, kObjectAboveAttribute);
    const auto nextAbove = [](cTSObject *neighbour) { return NeighbourId(neighbour, kObjectAboveAttribute); };
    const auto nextBelow = [](cTSObject *neighbour) { return NeighbourId(neighbour, kObjectBelowAttribute); };
    return SellChain(above, nextAbove, parent, manager, state) && SellChain(below, nextBelow, parent, manager, state) &&
           SellObject(elevatorPart, parent, manager, state);
}

// 0x6b06e7
bool __cdecl SellLinkedObjects(cTSObject *linkedObject, cTSUserToolUndoable *parent, cITSUserToolUndoManager *manager,
                               SnapState *state)
{
    struct Links {
        explicit Links(cTSObject *linked) { objecttool::GetLinkData(linked, &first, &second, &kind); }
        int32_t first = kNoNeighbour;
        int32_t second = kNoNeighbour;
        int32_t kind = 0;
    };
    const Links links(linkedObject);
    const auto nextSecond = [](cTSObject *neighbour) { return Links(neighbour).second; };
    const auto nextFirst = [](cTSObject *neighbour) { return Links(neighbour).first; };
    return SellChain(links.second, nextSecond, parent, manager, state) &&
           SellChain(links.first, nextFirst, parent, manager, state) && SellObject(linkedObject, parent, manager, state);
}

// 0x6b0a4d
bool __cdecl IsUnusedType70Or71(cTSObject *candidate)
{
    return candidate &&
           (HasPlacementType(candidate, kRobotType) || HasPlacementType(candidate, kRobotBaseType)) &&
           !placementrules::IsInUse(candidate);
}

// 0x6b0a92
bool __cdecl IsPlacementType7B(cTSObject *candidate)
{
    return candidate && HasPlacementType(candidate, kTrayType);
}

} // namespace objectsale
