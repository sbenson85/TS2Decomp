#pragma once
// The questions the object tool (cTSUserToolObject) and its relatives ask about objects, their definitions and the lot,
// as free functions. RVAs are 1.18.0.187; __cdecl unless noted. Built for size.
#include "game/owned.h"
#include "world/SnapState.h"
#include "world/WorldObjectQueries.h" // FootprintSegmentSet
#include "world/WorldStructureQueries.h" // WallSegment
#include "world/cWorldDB.h"

#include <cstdint>

namespace ifaces {
class cITSObjectDefinition;
class cTSObject;
} // namespace ifaces
namespace nTSSG {
class cIObject;
}

// Names of trees (.data).
TS2_OWNED_STATIC(const char *, 10dc94c); // the one that tells how an object links to its neighbours
TS2_OWNED_STATIC(const char *, 10dc950); // the one that sends an object to the slots of another

namespace objecttool {

// ---- definitions ----

// 0x67cb44: the definition of the object with the guid, or null.
ifaces::cITSObjectDefinition *__cdecl DefinitionOf(uint32_t guid);
// 0x67cbec: the definition's object type when it is a door or a window (8 or 9), else 0.
int32_t __cdecl DoorOrWindowTypeOf(uint32_t guid);
// 0x67b3a1: the guid of the object linked to it (field 0xce); 0 without a definition.
uint32_t __cdecl LinkedGuidOf(uint32_t guid);
// 0x67bcfa: the other way round: the guid of the object that it is the linked one of (field 0xcf).
uint32_t __cdecl LinkedFromGuidOf(uint32_t guid);

// ---- one object ----

// 0x67c1ea: its master definition's field 0x45 has bit 2.
bool __cdecl HasDefinitionFlag45Bit2(ifaces::cTSObject *candidate);
// 0x67c21e: the same, for bit 3.
bool __cdecl HasDefinitionFlag45Bit3(ifaces::cTSObject *candidate);
// 0x67cb88: it has a master definition and no object is linked to it.
bool __cdecl HasNoLinkedObject(ifaces::cTSObject *candidate);
// 0x67cc12: DoorOrWindowTypeOf for the object's own definition.
int32_t __cdecl DoorOrWindowTypeOfObject(ifaces::cTSObject *opening);
// 0x67efda: one of the parts of a multi-tile object has bit 8 of its attribute 0x28 (it stands along a wall).
bool __cdecl HasWallAlignedPart(ifaces::cTSObject *multiTile);
// 0x67c1bc: an object of placement type 0x3d that tells the world when it is taken away.
bool __cdecl IsPlacementType3DNotifyingWorld(ifaces::cTSObject *placed);
// 0x67cbc4: the player may sell it.
bool __cdecl CanSell(ifaces::cTSObject *offered);
// 0x67b9bd: runs the object's link data tree and hands over its three answers; false when it has none or it fails.
bool __cdecl GetLinkData(ifaces::cTSObject *linkable, int32_t *first, int32_t *second, int32_t *kind);
// 0x67c17a: the link kind is 1 or 4, or any of 1 to 7 with `anyKind`.
bool __cdecl IsLinkable(ifaces::cTSObject *linkable, bool anyKind);
// 0x67ef09: sets or clears the state flag 0x80000.
void __cdecl SetStateFlag80000(ifaces::cTSObject *target, bool on);
// 0x67eb44: the same on every part of the object.
void __cdecl SetStateFlag80000OnParts(ifaces::cTSObject *target, bool on);
// 0x67e9b5: tells an object with bit 9 of its attribute 0x28 (the lead part of a multi-tile one) that it moved. False
// for the others and for null.
bool __cdecl RefreshTransform(ifaces::cTSObject *moved);
// 0x67f341 (__stdcall): draws the model in its own colours, or as something that may not stand there. Null is allowed.
void __stdcall SetModelValid(nTSSG::cIObject *model, bool valid);

// ---- slots of containers ----

// 0x67bab0: runs the container's slot redirection tree for an object that was last put in `lastSlot` of the object
// `lastContainerId` (-1: in none): the slots `first` to `last` of the object `otherId` are to be used in place of the
// container's own. False when it has no such tree or it fails.
bool __cdecl GetSlotRedirection(int16_t objectId, int32_t lastSlot, int32_t lastContainerId,
                                ifaces::cTSObject *container, int32_t *otherId, int32_t *first, int32_t *last);
// 0x67b66f: a slot, of what stands on the tile, that the object fits and that is free or its own; `cycle` slots after
// the first such one, going round. False when there is none.
bool __cdecl FindSlotOnTile(const nTSWorld::WorldTile *tile, int32_t lastSlot, int32_t lastContainerId,
                            ifaces::cTSObject *object, uint32_t cycle, ifaces::cTSObject **container, int16_t *slot);

// ---- places ----

// 0x6796db: turns the step (x, y) between tiles with the facing; the diagonal facings give (0, 0).
void __cdecl RotateTileStep(uint32_t facing, int32_t *x, int32_t *y);
// 0x682aee: a wall that is no fence (catalog kind 1 or 3) ends at the vertex.
bool __cdecl WallEndsAt(const float *vertex);
// 0x67c89c: the highest ground at the corners of the tile centred on (x, y).
float __cdecl HighestCornerAround(float x, float y, int32_t level);
// 0x67c79f: where the object's slot is in the world; (-1, -1, 0) without an object. Returns out.
nTSWorld::WorldPoint *__cdecl SlotWorldPosition(nTSWorld::WorldPoint *out, uint32_t slot, ifaces::cTSObject *object);
// 0x67c6ac: where the part made from the definition is; (-1, -1, 0) without one. The object must be a multi-tile one.
// Returns out.
nTSWorld::WorldPoint *__cdecl PartPosition(nTSWorld::WorldPoint *out, ifaces::cTSObject *object, uint32_t guid);
// 0x67c9bf: the first and the last end, in the vertex order (level, x, y), of the segments turned to the facing and
// moved to the position. False when there are none or an answer has nowhere to go.
bool __cdecl SegmentBounds(const worldobjects::FootprintSegmentSet *segments, const float *position,
                           const int32_t *facing, nTSWorld::WorldPoint *first, nTSWorld::WorldPoint *last);
// 0x679f73: the smallest and largest x and y of the footprint tiles of a multi-tile object with one part put at the
// position; false for other objects.
bool __cdecl FootprintBounds(ifaces::cTSObject *multiTile, const int32_t *facing, const nTSWorld::WorldPoint *position,
                             nTSWorld::WorldPoint *smallest, nTSWorld::WorldPoint *largest);

// 0x679b89 and 0x679b5e: WallSegment's constructor from two ends and its copy constructor, out of line. Hook entry points
// (__thiscall in the original; both return the segment): in source they are the aggregate's own initialisation.
struct WallSegmentConstructors {
    static worldstructure::WallSegment *__fastcall FromEnds(worldstructure::WallSegment *self, void *,
                                                            const nTSWorld::LayerVertex *from,
                                                            const nTSWorld::LayerVertex *to);
    static worldstructure::WallSegment *__fastcall Copy(worldstructure::WallSegment *self, void *,
                                                        const worldstructure::WallSegment *other);
};

// 0x679972: SnapErrorReport's copy constructor, out of line; a hook entry point as those above.
struct SnapErrorReportConstructors {
    static ObjectPlacement::SnapErrorReport *__fastcall Copy(ObjectPlacement::SnapErrorReport *self, void *,
                                                             const ObjectPlacement::SnapErrorReport *other);
};

// 0x67be06: tells the game's message server that the tool is done with the object it held.
void __cdecl PostPlacementEnded();

} // namespace objecttool
