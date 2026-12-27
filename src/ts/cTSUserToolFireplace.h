#pragma once
// The object tool for fireplaces, which bring a chimney along and can go in front of one that is there. RVAs are
// 1.18.0.187; docs/subsystems/ui-game/main-toolbar-and-tools.md.
#include "ts/cTSUserToolObject.h"
#include "world/SnapState.h"
#include "world/WorldStructureQueries.h" // WallSegment

#include <cstddef>
#include <cstdint>
#include <deque>
#include <list>
#include <unordered_map>

// cTSUserToolFireplace (vtable 0xdea534, 96 slots; 0x20c bytes). The object in hand is the fireplace. Behind it, on the side
// it turns its back to, the tool puts up a chimney: a segment on every level from the lowest it may stand on, and the top
// parts from the roof up. A freestanding fireplace (kColumn) has the chimney over itself.
//
// The parts know their neighbours: each tells through its link data tree (objecttool::GetLinkData) which object is under it,
// which one over it, and its kind; the tool sends every part an event with the two ids when they change. A part of the
// chimney with a fireplace in front of it has that fireplace under it. One chimney may serve fireplaces on several levels:
// a fireplace put in front of it is inserted into the chain, for which the parts are taken away and made again, and one
// that is picked up leaves the rest of the chain behind the same way.
class cTSUserToolFireplace : public cTSUserToolObject {
public:
    static constexpr uint32_t kVTable = 0xdea534;
    static constexpr uint32_t kClassId = 0x2b607fe7;

    enum PartKind : int32_t { // what a part's link data tree answers
        kFireplace = 1,       // in front of a chimney
        kChimney = 2,
        kChimneyTop = 3,
        kColumn = 4, // a fireplace that stands free, under its chimney
    };
    // Why the fireplace may not stay where it is. UNKNOWN: who reads it; the class only writes it
    // (0x69f2fc, 0x69e25f, 0x69dd62).
    enum Refusal : int32_t {
        kNotRefused = 0,
        kWallInTheWay = 3,
        kDoesNotFitChimney = 5, // there is a chimney behind some of its parts, not all
        kHasFireplace = 6,      // the chimney has a fireplace there
    };
    static constexpr int32_t kNoObject = -1;

    using Records = std::deque<cRZAutoRefCount<cTSUserToolUndoableObject>>;
    using ObjectIds = std::unordered_map<int32_t, int32_t>;     // an object's neighbour, by its own id
    using SlotContents = std::unordered_map<int32_t, uint32_t>; // the guids of what stands in an object's slots

    // The objects of a chimney that goes with a fireplace (cITSProductFireplace); 0 where there is none.
    struct ChimneyGuids {
        uint32_t segment;
        uint32_t top;        // on the roof
        uint32_t foundation; // the segment at the ground, where that is lower
        uint32_t topFP;      // the lowest of the top parts, or the only one where there is no roof (FP: UNKNOWN)
    };
    struct ChainPart {
        int32_t id;
        int32_t kind;  // PartKind
        int32_t price; // what was paid for it
    };
    using Chain = std::list<ChainPart>; // from the bottom to the top

    cTSUserToolFireplace();                    // 0x69b86e (leaves mGuids)
    ~cTSUserToolFireplace() noexcept override; // 0x69b949 (deleting: 0x69b9bd)

    static cIGZUnknown *__cdecl Create(); // 0x69d44c: the COM director's factory: new, uncounted

    bool Init(uint32_t guid) override;      // 4: 0x69d900 (a cIGZVariant with the fireplace product's guid, or null)
    bool Shutdown() override;               // 5: 0x69e896
    uint32_t UnidentifiedSlot15() override; // 15: 0x69d481: the class id
    void UnidentifiedSlot50() override;     // 50: 0x69b9df: leaves the tool: the object tool comes back

    // 57: 0x69e25f: the button goes up: the fireplace stays, in front of a chimney after it went into that one's chain.
    void UnidentifiedSlot57(void *pos) override;
    void UnidentifiedSlot58(GroundCursorPos *pos) override; // 58: 0x69e23f: only a drag that turns it

    void CancelPlacement() override; // 67: 0x69e65d
    // 68: 0x69ee8d: a chimney's segment stands for its fireplace.
    bool PickUpObjectAt(int32_t x, int32_t y) override;
    bool DeleteHeldObject() override; // 70: 0x69ecf6
    // 71: 0x69f2fc: with a new chimney, unless there is one behind the fireplace that it fits.
    bool PlaceAt(const GroundCursorPos *position) override;
    bool RotateTo(const int32_t *facing) override;                                // 74: 0x69f2e5
    bool RotateBy(int32_t notches) override;                                      // 75: 0x69fdb1
    void RecordPlacement() override;                                              // 78: 0x69ec4c
    bool CanPickUp(nTSSG::cIObject *model) override;                              // 80: 0x69d813: sets mPickedObjectId
    bool CanPlaceAnother() override;                                              // 81: 0x147480 (folded): never
    void CreatePlacementIcons() override;                                         // 87: 0x69ccdb: the chimney's too
    void UpdatePlacementIcons(const GroundCursorPos *position) override;          // 88: 0x69e38e
    int32_t GetCost() override;                                                   // 89: 0x69bdce: with the chimney
    GroundCursorPos *SnapPosition(GroundCursorPos *out, const GroundCursorPos *in) override; // 91: 0x69e9fb
    bool IsFireplaceOrElevator(ifaces::cTSObject *object) override;               // 92: 0x69d408: another tool moves it
    void ChangeToFireplaceOrElevatorTool(ifaces::cTSObject *object) override;     // 93: 0x69bca2 (folded): the object tool

    // ---- the records ----

    void ClearPlaced();                     // 0x69e674: takes back the chimney put up, and forgets the links
    void PutBackTaken();                    // 0x69e702: puts back the chain a fireplace was picked up from
    void PushRecords();                     // 0x69ea0f: makes everything a part of the fireplace's record and pushes that

    // ---- the links ----

    // 0x69e03f (ret 4): tells the fireplace and the new parts what is under and over them; with `everyTile` the objects of all
    // their tiles, else the lead ones.
    void TellLinks(bool everyTile);
    // 0x69e1e5: the event that tells an object the ids of what is under and over it.
    static void __cdecl TellObjectLinks(ifaces::cTSObject *object, uint16_t below, uint16_t above);
    // 0x69d487 (a __thiscall of the map in the original): kNoObject for an object that is not in it.
    static int32_t NeighbourOf(const ObjectIds &neighbours, int32_t id);

    // ---- putting up a chimney ----

    // 0x69fc90 (ret 0x18): makes the part and puts it there, with its record at the end of `records`. False when it may not
    // stand there (mErrors has the reasons).
    bool AddPart(uint32_t guid, Records *records, const GroundCursorPos *position, int32_t *facing, float height, int32_t *id);
    // 0x69ce13 (ret 0xc): a chimney for the fireplace in hand as it stands, from the position's level up. `lowestId` is its
    // lowest part; the records come from the bottom to the top. False when a part may not stand there.
    bool BuildChimney(Records *records, int32_t *lowestId, const GroundCursorPos *position);

    // ---- a chimney that is there ----

    // 0x69da49 (ret 4): there is one behind a part of the object.
    bool HasChimneyBehind(ifaces::cTSObject *object);
    // 0x69dd62 (ret 8): there is one behind all of it, with no fireplace there yet. `id`: the chimney's lead part.
    bool FindChimney(ifaces::cTSObject *object, int32_t *id);
    void ListChain(ifaces::cTSObject *object, Chain *chain); // 0x69cbac (ret 8): all the parts linked to it, and itself
    bool IsWholeChain(const Chain *chain);                   // 0x69dc68 (ret 4): it has just the one fireplace
    // 0x69bfed (ret 0x10): makes the chain again with the fireplace in hand, at the position, under the part `targetId`; a
    // chimney's top there gives way to a new chimney. The new parts' records go to `records`, the old ones' to mReplacedParts.
    void InsertIntoChain(Chain *chain, Records *records, int32_t targetId, const GroundCursorPos *position);
    void RemoveChain(Chain *chain); // 0x69d334 (ret 4)
    // 0x69c66d (ret 0xc): makes the chain again without the object picked up, whose place its neighbours take.
    void RebuildRest(Chain *chain, Records *records, int32_t pickedId);

    // ---- what stands in a part's slots ----

    // 0x69bcb8 (ret 0xc) and 0x69b9ef (ret 8).
    void RemoveSlotObjects(ifaces::cTSObject *object, Records *removed, SlotContents *contents);
    void PutBackSlotObjects(cTSUserToolUndoableObject *record, const SlotContents *contents);

    // ---- the rest ----

    void ShowErrors(); // 0x69e7ec
    // 0x69e7fb (ret 4): tells the game's message server which fireplace was picked up.
    void PostPickedUp(ifaces::cTSObject *object);

    // 0x69dc96, 0x69dcc8: the object is a segment, a top part of a chimney; `below` is what it has under it. 0x69dcfa,
    // 0x69dd2e: a fireplace of the one kind, of the other. Null is none of them.
    static bool __cdecl IsChimney(ifaces::cTSObject *object, int32_t *below);
    static bool __cdecl IsChimneyTop(ifaces::cTSObject *object, int32_t *below);
    static bool __cdecl IsFireplace(ifaces::cTSObject *object);
    static bool __cdecl IsColumn(ifaces::cTSObject *object);
    // 0x69d7c5: the step from a fireplace to the tile of its chimney; (0, 0) for the diagonal facings. 0x69d777: the same
    // with y counted the other way.
    static void __cdecl ChimneyStep(ifaces::cTSObject *object, int32_t *x, int32_t *y);
    static void __cdecl ChimneyStepUp(ifaces::cTSObject *object, int32_t *x, int32_t *up);
    // 0x69d4b0 (four pointers in the original, in the order segment, top, topFP, foundation): of the product whose fireplace
    // has the name. topFP is left as it was when there is none.
    static void FindChimneyGuids(const char *fireplaceName, ChimneyGuids *guids);
    // 0x69d73f: what the object was made from; 0 without one.
    static uint32_t __cdecl GuidOfObject(int16_t id);
    // 0x69bab2: no wall runs between the parts of the object. False for null.
    static bool __cdecl FitsBetweenWalls(ifaces::cTSObject *object);
    // 0x69d5b6: the four sides of the tile, as the partitions name them.
    static void __cdecl ListTileSides(const nTSWorld::WorldTile *tile, worldstructure::WallSegment *sides);
    // 0x69dbca: a tile of the ground level whose ground is not a wall's height under the next level's: a foundation is there.
    static bool __cdecl IsOverFoundation(const GroundCursorPos *position);
    // 0x69dfe4: a chimney may go through the tile.
    static bool __cdecl IsClearTile(const nTSWorld::WorldTile *tile);

    ChimneyGuids mGuids;             // +0x144
    int32_t mPickedObjectId;         // +0x154: the fireplace slot 80 found, until slot 68 takes it (kNoObject)
    int32_t mRefusal;                // +0x158 (Refusal)
    Records mPlacedParts;            // +0x15c: the chimney put up for the fireplace, or the chain made again with it
    Records mRebuiltParts;           // +0x170: the chain made again without a fireplace that was picked up
    Records mRemovedParts;           // +0x184: the parts that chain had, and what stood in them
    Records mReplacedParts;          // +0x198: the parts of a chain the fireplace was inserted into
    ObjectIds mBelow;                // +0x1ac: what is under each part
    ObjectIds mAbove;                // +0x1cc: and over it
    ObjectPlacement::SnapState mErrors; // +0x1ec: why the chimney or the fireplace may not be there

private:
    struct SavedObject;
    struct ChimneySite;

    // Takes an object of the lot away, with its record at the end of `records`.
    void TakeAway(ifaces::cTSObject *object, Records *records);
    // Makes an object again as it was, for the price that was paid for it.
    cRZAutoRefCount<cTSUserToolUndoableObject> MakeAgain(const SavedObject &saved, int32_t price);
    // The one is under the other; either may be kNoObject.
    void Link(int32_t below, int32_t above);
    // The part goes under the lowest one so far, and is the lowest then.
    void AddUnder(int32_t id, int32_t *lowest);
    // `behind`: the chimney goes behind the fireplace, not in its place.
    ChimneySite SiteFor(ifaces::cTSObject *fireplace, const GroundCursorPos *position, bool behind);
    // The parts of a chimney from the site's top level up. `level` is where the segments under them start, `lowestId` the
    // lowest of these parts.
    bool AddChimneyTop(ChimneySite *site, Records *records, int32_t *level, int32_t *lowestId);
    // The segments and the top for the fireplace in hand, linked to it. False when a part may not stand there.
    bool PutUpChimney(ifaces::cTSObject *fireplace, const GroundCursorPos *position);
};
static_assert(offsetof(cTSUserToolFireplace, mGuids) == 0x144, "mGuids offset");
static_assert(offsetof(cTSUserToolFireplace, mPickedObjectId) == 0x154, "mPickedObjectId offset");
static_assert(offsetof(cTSUserToolFireplace, mRefusal) == 0x158, "mRefusal offset");
static_assert(offsetof(cTSUserToolFireplace, mPlacedParts) == 0x15c, "mPlacedParts offset");
static_assert(offsetof(cTSUserToolFireplace, mRebuiltParts) == 0x170, "mRebuiltParts offset");
static_assert(offsetof(cTSUserToolFireplace, mRemovedParts) == 0x184, "mRemovedParts offset");
static_assert(offsetof(cTSUserToolFireplace, mReplacedParts) == 0x198, "mReplacedParts offset");
static_assert(offsetof(cTSUserToolFireplace, mBelow) == 0x1ac, "mBelow offset");
static_assert(offsetof(cTSUserToolFireplace, mAbove) == 0x1cc, "mAbove offset");
static_assert(offsetof(cTSUserToolFireplace, mErrors) == 0x1ec, "mErrors offset");
static_assert(sizeof(cTSUserToolFireplace) == 0x20c, "cTSUserToolFireplace size");
