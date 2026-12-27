#pragma once
// The buy and build modes' object tool: puts a new object on the lot or picks one up, moves it with the cursor (on the
// ground, on a wall, on a post or in another object's slot), turns it, and places, sells or drops it. RVAs are
// 1.18.0.187; docs/subsystems/ui-game.md.
//
// The class's sources: cTSUserToolObject.size.cpp (making it, messages, the mouse, what may be picked up),
// cTSUserToolObjectMoving.size.cpp (where the object goes, its facing and its icons' places),
// cTSUserToolObjectRecords.size.cpp (taking, buying, placing and selling objects through the undo records),
// cTSUserToolObjectSurroundings.size.cpp (floors, ground and walls round the object), cTSUserToolObjectPlacement.size.cpp
// (structures placed along with it) and cTSUserToolObjectHelpers.size.cpp (the other non-virtual helpers).
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "ts/ObjectModelRef.h"
#include "ts/UserTools.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "ts/cTSUserToolUndoableModularStairs.h"
#include "ts/cTSUserToolUndoableObject.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/SnapState.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSModelMaterialEntry;
class cIGZUnknown;
namespace ifaces {
class cTSObject;
}
namespace nGZSceneGraph {
class cIRenderableNode;
}
namespace nTSSG {
class cIObject;
}

// Model names of the two placement icons.
TS2_OWNED_STATIC(const char *, 1023ba0); // the icon of a good spot
TS2_OWNED_STATIC(const char *, 1023ba4); // the icon of a bad one

// The tool's sounds: the hashes of their names, filled in at start-up (app/StaticInit.cpp).
TS2_OWNED_STATIC(uint32_t, 10de5dc); // ui_object_plop
TS2_OWNED_STATIC(uint32_t, 10de5e0); // ui_object_rotate
TS2_OWNED_STATIC(uint32_t, 10de5e4); // ui_object_pickup
TS2_OWNED_STATIC(uint32_t, 10de5f8); // ui_build_door_green
TS2_OWNED_STATIC(uint32_t, 10de5fc); // ui_build_door_plop

// The pair of icons shown over one edge of an object being placed: exactly one of them is visible.
struct PlacementIcons {
    enum Which : uint32_t { kGood = 0, kBad = 1, kIconCount = 2 };

    cRZAutoRefCount<nGZSceneGraph::cIRenderableNode> mNodes[kIconCount];
};
static_assert(sizeof(PlacementIcons) == 8, "PlacementIcons size");

// cTSUserToolObject (vtable 0xde83fc, 96 slots; 0x144 bytes). An object is in hand while the object's record is being
// placed (HasActivePlacement); many objects come as a pair of which one stands inside and the other outside, and the tool
// holds a record of each and shows one. The world is changed as the object moves, and the records take it back.
class cTSUserToolObject : public cTSUserToolGroundBased {
public:
    static constexpr uint32_t kVTable = 0xde83fc;
    static constexpr uint32_t kClassId = 0x492def1c;

    // What the tool window sends to slot 11 (the low word).
    enum Command : uint16_t {
        kCommandPlace = 1,        // place objects; more than one with kPlaceMoreFlag
        kCommandRemove = 2,       // a click takes doors and windows away
        kCommandPlaceMore = 3,    // the same two, always for more than one
        kCommandRemoveMore = 4,
        kCommandUnidentified5 = 5, // UNKNOWN: puts the state flag 0x80000 on the object in hand; any other takes it off
    };
    static constexpr uint32_t kPlaceMoreFlag = 0x10000;

    // The window's cursors.
    enum Cursor : uint32_t {
        kArrowCursor = 1,
        kRemoveCursor = 0x15,  // over a door or a window that a click takes away
        kPickUpCursor = 0x19,  // over an object that a click picks up
        kPlacingCursor = 0x1a, // with an object in hand
    };

    // The object attributes the tool reads, and what it wants of them.
    enum Attribute : uint32_t {
        kFacingAttribute = 1,
        kPlacementAttribute = 0x2a, // the flags below
        kPlacementTypeAttribute = 0x3b,
        kStateAttribute = 0x52,     // the flags below
    };
    enum PlacementFlag : uint32_t {
        kStandsOnGround = 0x3,  // on floors, on the terrain: either bit
        kStandsInSlots = 0x8,   // on what other objects are
        kGoesUnderDeck = 0x800, // the mouse then points past the deck
        kStandsOnPost = 0x2000,
    };
    enum StateFlag : uint32_t {
        kOnRoof = 0x4,
        kMayBeRaised = 0x200, // the keys move it up and down
    };
    enum PlacementType : uint16_t {
        kFootprintRunType = 0x6b,  // comes with a run of walls along its footprint
        kFootprintRoomType = 0x7d, // comes with walls round it
        kPirateShipType = 0xb6,    // ts/PirateShipParts.h
    };
    static constexpr int32_t kDoorKind = 8, kWindowKind = 9; // cTSObject::ObjectKind
    static constexpr uint32_t kObjectChanged = 3;            // PostWorldChangedMessage's word
    static constexpr uint32_t kShownOption = 6;              // of a scene object: its parts are all shown

    cTSUserToolObject();                    // 0x6799ae
    ~cTSUserToolObject() noexcept override; // 0x679bd1 (deleting destructor, slot 16: 0x679d22)

    static cIGZUnknown *__cdecl Create(); // 0x67b97c: the COM director's factory: new, uncounted

    // ---- cITSUserTool ----
    bool UnidentifiedSlot3(uint32_t message) override;                  // 3: 0x67b3bf (DoMessage)
    bool Init(uint32_t guid) override;                                  // 4: 0x67bf1d (a cIGZVariant with the guid, or null)
    bool Shutdown() override;                                           // 5: 0x67f38a
    uint32_t UnidentifiedSlot10(uint32_t message, uint32_t handled) override; // 10: 0x67c356: a key command's message
    void UnidentifiedSlot11(uint32_t command) override;                 // 11: 0x67f517 (a Command)
    uint32_t UnidentifiedSlot15() override;                             // 15: 0x67b9b7: the class id

    // ---- cTSUserToolBase ----
    // 31: 0x67bd18, 32: 0x67bd9a: for an object that goes under a deck, the point of the scene where a deck is over it.
    bool PickFloorOrTerrain(int32_t x, int32_t y, float *outPoint, bool includeUnderground) override;
    bool PickFloorAtLevel(int32_t x, int32_t y, int32_t targetLevel, float *outPoint) override;

    // ---- cTSUserToolOneButton, cTSUserToolBuyBuild ----
    void OnActivateTool() override;                                     // 38: 0x679e41
    void OnButtonEvent(uint32_t eventType, const int32_t *pos) override; // 42: 0x67cc45
    void OnDeactivateTool() override;                                   // 49: 0x67b193
    void UnidentifiedSlot50() override;                                 // 50: 0x679d98: leaves the tool

    // ---- cTSUserToolGroundBased ----
    void UnidentifiedSlot55(GroundCursorPos *pos) override; // 55: 0x67d33b: the cursor moves
    void UnidentifiedSlot56(GroundCursorPos *pos) override; // 56: 0x67d1b0: the button goes down
    void UnidentifiedSlot57(void *pos) override;            // 57: 0x67d5c4: and up
    void UnidentifiedSlot58(GroundCursorPos *pos) override; // 58: 0x67d1bd: the cursor moves with the button down

    // ---- the class's own slots ----

    // 63: 0x67a5b4.
    virtual bool CanAfford(int32_t cost);
    // 64: 0x67d349: the object follows the cursor. Without `force` only when it comes to another place.
    virtual void OnCursorMoved(const GroundCursorPos *position, bool force);
    // 65: 0x67c132: the tool's Init without what it places.
    virtual bool StartListening();
    // 66: 0x67bf51: makes the records that are not there yet, and the object. Always true.
    virtual bool CreateUndoables();
    // 67: 0x67e946.
    virtual void CancelPlacement();
    // 68: 0x680ec5: takes the object at the screen point in hand. False when there is none or it may not be moved.
    virtual bool PickUpObjectAt(int32_t x, int32_t y);
    // 69: 0x67fb6a: makes the object to place, and the one linked to it, hidden until they come into the world.
    virtual bool CreateObjectToPlace();
    // 70: 0x67fe65: sells the object in hand.
    virtual bool DeleteHeldObject();
    // 71: 0x6815d7: puts the object in hand at the position: on a post, on a roof, in a slot of what stands there or on the
    // ground, with its surroundings made to fit. False when it may not stand there: its model is shown there alone, and
    // mSnapState has the reasons.
    virtual bool PlaceAt(const GroundCursorPos *position);
    // 72: 0x681e95: on the fence post at the position.
    virtual bool SnapToPost(ifaces::cTSObject *object, const GroundCursorPos *position);
    // 73: 0x682095: on the roof under the mouse, on its ridge where one is near.
    virtual bool PlaceOnRoof(ifaces::cTSObject *object, const GroundCursorPos *position);
    // 74: 0x681513: turns the object in hand to the facing, counted from the way its definition has it face.
    virtual bool RotateTo(const int32_t *facing);
    // 75: 0x682893.
    virtual bool RotateBy(int32_t notches);
    // 76: 0x68033f: leaves the object where it is, for its price. False when it may not stay or costs too much.
    virtual bool CommitPlacement();
    // 77: 0x680d8b: turns the object to face the camera.
    virtual bool FaceCamera();
    // 78: 0x67f661: hands what was done to the undo manager, and starts fresh records.
    virtual void RecordPlacement();
    // 79: 0x67ee95: marks the object and what stands in its slots (attribute 0x52 bit 2).
    // Bit 2 makes the object busy (cTSObject::IsBusy), so nobody uses it; slot 73 sets it for an object on a roof
    // (0x68225e).
    virtual void MarkOnRoof(ifaces::cTSObject *object, bool on);
    // 80: 0x67bbbd: the model's object may be picked up. If not, mSnapState has the reasons, if there are any to show.
    virtual bool CanPickUp(nTSSG::cIObject *model);
    // 81: 0x67b57e: another object like the one in hand may be bought.
    virtual bool CanPlaceAnother();
    // 82: 0x67ef80.
    virtual bool PlacesMore();
    // 83: 0x67ef97: objects of the definition are placed one after the other (its field 0x60 is not 0).
    virtual bool IsPlacedInSeries(uint32_t guid);
    // 84: 0x67ef90.
    virtual bool IsPlacingNew();
    // 85: 0x67efba: the toolbar shows the rewards, which are not sold.
    virtual bool IsRewardMode();
    // 86: 0x67f31a: draws the object, and the icons, as one that may stand there or may not.
    virtual void SetPlacementValid(bool valid);
    // 87: 0x67aece: a pair of icons for each part of the object, or each tile of its footprint.
    virtual void CreatePlacementIcons();
    // 88: 0x67d8a4: moves them to where the object would be at the position.
    virtual void UpdatePlacementIcons(const GroundCursorPos *position);
    // 89: 0x67ad3a.
    virtual int32_t GetCost();
    // 90: shared 0x300a0: the record's object was just made. Nothing here.
    virtual void OnObjectCreated(cTSUserToolUndoableObject *undoable);
    // 91: 0x67f496: the position on the grid the player chose. Returns out.
    virtual GroundCursorPos *SnapPosition(GroundCursorPos *out, const GroundCursorPos *in);
    // 92: 0x67b508: an elevator, or a part of a fireplace (an object of link kind 1 or 4, or one of kind 2 that belongs to
    // such an object): another tool moves those.
    virtual bool IsFireplaceOrElevator(ifaces::cTSObject *object);
    // 93: 0x67a8cc: changes to the tool that moves it.
    virtual void ChangeToFireplaceOrElevatorTool(ifaces::cTSObject *object);
    // 94: 0x67a9b6: takes back the foundation walls laid for the object.
    virtual void CommitFoundationUndoable();
    // 95: 0x67f659.
    virtual void PushObjectUndoable(cITSUserToolUndoable *undoable);

    // ---- what is being placed ----

    // 0x67b182 (__thiscall, ret 0): the undo record of the object in hand: the linked object's while that one is shown.
    cTSUserToolUndoableObject *ActiveUndoable() const;
    // 0x67cb69 (__thiscall, ret 0): its object, or null.
    ifaces::cTSObject *ActiveObject() const;
    // 0x67be89 (__thiscall, ret 0): an object is in hand, new or picked up.
    bool HasActivePlacement() const;
    // 0x67f078 (__thiscall, ret 0): the player holds the button and turns the object with the mouse.
    bool IsTurnedByDrag() const { return mTurnedByDrag; }
    // 0x67eafd (__thiscall, ret 4): what the tool will place, and the object linked to it (an inside or outside variant).
    void SetObjectGuid(uint32_t guid);
    // 0x67fa38 (__thiscall, ret 0): changes between the object and its linked one; the one put away leaves the slot it
    // may be in. Nothing unless both have definitions.
    void SwapLinkedObject();
    // 0x67ed6b (__thiscall, ret 8): shows both objects with the two design materials (either may be null), and keeps them
    // for the objects placed next.
    void UseMaterials(cITSModelMaterialEntry *first, cITSModelMaterialEntry *second);

    // ---- moving it ----

    // 0x682a4f (__thiscall, ret 0): how far on screen the grab point is from the object's ground point.
    void UpdateGrabOffset();
    // 0x682a15 (__thiscall, ret 0): the window's cursor: the facing's arrow while placing, else the default one.
    void UpdateCursor();
    // 0x67a351 (__thiscall, ret 0): turns the object by quarter turns until it may stand at the cursor's tile; when no
    // facing will do, tries its linked object the same way and changes to that.
    void TurnToValidFacing();
    // 0x67a49d (__thiscall, ret 0): turns the object to the side of the lot that has the road, by the lot's corner tiles.
    void FaceRoad();
    // 0x67ebdf (__thiscall, ret 4): keeps the first wall-aligned part of the object 7.5 tiles inside the lot's edge it faces.
    void KeepInsideLotEdge(GroundCursorPos *position);
    // 0x67e965 (__thiscall, ret 0xc): the roof under the mouse and the point on it; -1 without one.
    int32_t PickRoofPosition(int32_t x, int32_t y, nTSWorld::WorldPoint *out);
    // 0x67dfee (__thiscall, ret 0xc): the point of the scene under the mouse, on the level whose surface it is.
    bool PickScenePosition(int32_t x, int32_t y, nTSWorld::WorldPoint *out);
    // 0x67e7d4 (__thiscall, ret 0xc): takes the group of modular stairs standing on the position's tile, if it may move.
    bool PickUpStairsAt(GroundCursorPos position);

    // 0x67e132 (__thiscall, ret 4): for the pirate ship (placement type 0xb6), just picked up: takes the modular stairs that
    // lead to its parts, and the floors of its landings; Undo of the object's record brings them back.
    // UNKNOWN: `position` is not read; slot 68 hands over mPosition.
    void PickUpStairsAndLandings(const GroundCursorPos *position);

    // ---- structures that come with it ----

    // 0x6804c1 (__thiscall, ret 4): the other way round, once the ship stands at the position: lays the floors of its
    // landings, 3 and 6 above the ground there, and puts up the stairs between its parts. Slot 76 calls it.
    void BuildStairsAndLandings(const GroundCursorPos *position);
    // 0x681de2 and 0x6822de (__thiscall, ret 4): walls for the object in hand as it would stand at the position: one straight
    // run from the first corner of its footprint towards the last (in the foundation record), and a room round the footprint
    // (in the wall record). Why a wall may not stand there goes to mSnapState. Slot 71 calls them.
    void PlaceFootprintRun(const GroundCursorPos *position);
    void PlaceFootprintRoom(const GroundCursorPos *position);
    // 0x6801ae (__thiscall, ret 4): takes down the four walls round the footprint, at their full price, as a part of the
    // object's own record. Slot 68 calls it for an object that was picked up.
    void RemoveFootprintWalls(const GroundCursorPos *position);

    // ---- what is round it ----

    // 0x682390 (__thiscall, ret 8): fits floors, ground and ceilings to the object as it would stand at the position with the
    // facing. Nothing unless both the floor and the height records are there.
    void FitSurroundings(const GroundCursorPos *position, const int32_t *facing);
    // 0x67fab0 (__thiscall, ret 8): takes away the floor under an object that goes through it, and lays one under an object
    // that wants one. The quarter's segments may be the whole tile. True when it did either.
    bool FitFloor(ifaces::cTSObject *object, const nTSWorld::WorldTile *quarter);
    // 0x67a8a7 (__thiscall, ret 0xc): lays the pattern on the floor, or puts it on both sides of it.
    void SetFloorPattern(const nTSWorld::WorldTile *quarter, const nTSWorld::WorldName *pattern, bool onFloor);
    // 0x67a5b9 (__thiscall, ret 0x28): the same for every tile the rectangle between two points touches. With `onFloor` the
    // floor is brought to the height first, and the world to the level.
    void SetFloorBetween(float height, GroundCursorPos from, GroundCursorPos to, int32_t level,
                         const nTSWorld::WorldName *pattern, bool onFloor);
    // 0x67a1c1 (__thiscall, ret 0x14): on a deck, lowers the ground under the middle of the tiles until a level and a
    // foundation fit between it and the level above.
    void LowerGroundUnderDeck(int32_t minX, int32_t minY, int32_t maxX, int32_t maxY, int32_t level);
    // 0x681429 (__thiscall, ret 8): brings the tile's corners to height 0, where that is allowed. True when one moved.
    bool FlattenGround(ifaces::cTSObject *object, const nTSWorld::WorldTile *tile);
    // 0x68271c (__thiscall, ret 8): raises the level above over an object that is as tall as a wall, where a wall would not
    // fit under it. True when a corner moved.
    bool RaiseCeiling(ifaces::cTSObject *object, const nTSWorld::WorldTile *tile);
    // 0x681c92 (__thiscall, ret 0): puts posts at the two ends of an object that hangs between posts, where there are none.
    void PlaceEndPosts();

    // ---- ending it ----

    // 0x67b275 (__thiscall, ret 0): the delete key: sells or cancels what is in hand, or shows why it cannot.
    void DeleteActiveObject();
    // 0x6812d4 (__thiscall, ret 4): sells the object whose model was clicked, or shows why it may not be. True when it went.
    bool DeleteObjectOf(nTSSG::cIObject *model);
    // 0x67a9c6 (__thiscall, ret 4): lets go of what is in hand (putting it back when `revert`) and starts fresh records.
    void EndPlacement(bool revert);
    // 0x67a984 (__thiscall, ret 0): takes back what the placement did to floors, heights and walls.
    void RevertSurroundings();

    // 0x67f07f (__thiscall, ret 4): tells the game's message server which object was picked up and, a line for each
    // code, the worst first, why it may not be moved or sold.
    void PostObjectPickedUp(ifaces::cTSObject *object);

    // ---- its looks ----

    // 0x682919 (__thiscall, ret 0xc): shows every part of the object's model once it is inside the world.
    void ShowModelInsideWorld(nTSWorld::cIWorldDB *world, const nTSWorld::WorldPoint *position, ifaces::cTSObject *object);
    // 0x67adfa (__thiscall, ret 4): a loose shape of the named model, added to the scene and lit by the ambient layer
    // alone; null without the model.
    nGZSceneGraph::cIRenderableNode *CreateIconNode(const char *modelName);
    // 0x67ad53 (__thiscall, ret 0).
    void AddPlacementIcons();
    // 0x67fa7f (__thiscall, ret 8): null when either index is out of range.
    nGZSceneGraph::cIRenderableNode *IconNode(uint32_t index, uint32_t which) const;
    // 0x67ea47 (__thiscall, ret 4): shows `which` of every pair and hides the other.
    void ShowPlacementIcons(uint32_t which);
    // 0x67d792 (__thiscall, ret 0xc): places a pair, and has it in the scene only while it is inside the world.
    void MovePlacementIcons(uint32_t index, const float *position, const float *rotation);
    // 0x67e870 (__thiscall, ret 0).
    void ClearPlacementIcons();
    // 0x67ad20 (__thiscall, ret 0): lets go of the icons without taking them out of the scene.
    void ForgetPlacementIcons();

    // ---- steps the slots share ----

    // The cheat that frees everything, for a person or a pet: the apartments' rules are not for it.
    static bool IsFreeOfApartmentRules(ifaces::cTSObject *object);
    // The object, or the main object of the lead part of a multi-tile one.
    static ifaces::cTSObject *LeadObject(ifaces::cTSObject *object);
    // Where the part made from the definition is, and whether there is one (without, the position is (-1, -1)).
    static GroundCursorPos PartPosition(ifaces::cTSObject *object, uint32_t guid);
    static bool IsFound(const GroundCursorPos &position) { return position.x > 0.0f; }
    static void PlayToolSound(uint32_t key);
    // The object is a door or a window.
    static bool IsDoorOrWindow(ifaces::cTSObject *object);
    // Has the cursor show the way the mouse went since the button went down, once that is far enough.
    void ShowDragFacing(const int32_t *mouse);
    // The cursor, and with the toolbar's names shown the tooltip, for what the mouse is over.
    void PointAt(const int32_t *mouse);
    // The button goes down with nothing in hand (or with something), and goes up over a door or a window to take away.
    void PressAt(const int32_t *mouse);
    void RemoveDoorOrWindowAt(const int32_t *mouse);
    // Moves the object up or down, if it may be; false if not.
    bool Raise(float distance);
    // PlaceAt's steps. An object the apartments' rules keep from the position; the levels its supports need above it; the
    // pirate ship's place by the road, true when the position may be one; a slot of what stands under the cursor; the
    // ground there.
    bool IsRefusedInApartment(ifaces::cTSObject *object, const GroundCursorPos &position);
    void AddLevelsAbove(ifaces::cTSObject *object);
    static bool MoveToRoad(ifaces::cTSObject *ship, GroundCursorPos *position);
    bool PutInSlotUnderCursor(ifaces::cTSObject *object, const nTSWorld::WorldTile &tile);
    bool PutOnGround(ifaces::cTSObject *object, const GroundCursorPos &position);
    // Shows the object where it is as one that may stay there, or may not.
    void ShowWhetherValid(ifaces::cTSObject *object);
    // Takes the model out of the scene, or shows it there where the object would stand at the position.
    void HideModel();
    void ShowModelAt(ifaces::cTSObject *object, const GroundCursorPos &position, int32_t facing);
    // Shows or hides the shapes of the model.
    static void ShowShapes(nTSSG::cIObject *model, bool shown);
    // Hides an object that was just made until it comes into the world, and puts mMaterials on it.
    void PrepareNewObject(ifaces::cTSObject *object);
    void ApplyMaterials(ifaces::cTSObject *object);
    // The grid of the floor, while the tool is in use.
    static void ShowFloorGrid(bool local, float scale);

    // The stairs of BuildStairsAndLandings: from the part `top`, by the side, down to the point.
    void BuildFlight(const GroundCursorPos &top, uint8_t side, const GroundCursorPos &bottom);
    // Has what the stairs' record holds, if anything, done after the object's own, and starts a new one.
    void KeepStairs();

    cRZAutoRefCount<cTSUserToolUndoableObject> mUndoable;       // +0x64: the object's record
    cRZAutoRefCount<cTSUserToolUndoableObject> mLinkedUndoable; // +0x68: its linked object's
    MessageIdSet mMessageIds;                                   // +0x6c
    GroundCursorPos mPosition;                                  // +0x74: where the cursor holds the object
    GroundCursorPos mSnappedPosition;                           // +0x80: slot 91's last answer
    int32_t mGrabScreenX;                                       // +0x8c
    int32_t mGrabScreenY;                                       // +0x90
    float mGrabOffset[3];                                       // +0x94: the grab point from the object's ground point
    int32_t mCameraNotch;                                       // +0xa0: the facing slot 77 gave (2 at first)
    uint32_t mObjectGuid;                                       // +0xa4
    uint32_t mLinkedObjectGuid;                                 // +0xa8
    int32_t mCursorFacing;                                      // +0xac: which rotation arrow (-1: none)
    bool mTurnedByDrag;                                         // +0xb0: the mouse went far enough with the button down
    bool mReleasePlaces;                                        // +0xb1: letting go of the button places the object
    bool mPlacingNew;                                           // +0xb2
    bool mPlacementFailed;                                      // +0xb3
    int32_t mPickedRoofId;                                      // +0xb4: the roof under the mouse (-1: none)
    int32_t mMouseX;                                            // +0xb8 (slot 42; the constructor leaves both)
    int32_t mMouseY;                                            // +0xbc
    uint32_t mDefaultCursor;                                    // +0xc0 (the constructor leaves it)
    uint32_t mSlotCycle;                                        // +0xc4: how many fitting slots slot 71 passes over
    int32_t mLastSlot;                                          // +0xc8: the slot it found last (-1: none)
    int32_t mLastContainerId;                                   // +0xcc: and the object that slot is of (-1: none)
    ObjectModelRef mModel;                                      // +0xd0: the active object's scene object
    bool mPlacesMore;                                           // +0xd4: a new one is in hand once one is placed
    bool mUnidentifiedD5;                                       // +0xd5 (UNKNOWN: nothing in 0x679000..0x6a4000 touches it, the constructor included)
    bool mUnidentifiedD6;                                       // +0xd6 (UNKNOWN: kCommandUnidentified5; the objects have the state flag 0x80000 with it, 0x67f620)
    cRZAutoRefCount<cTSUserToolUndoableFloorPattern> mFloorUndoable; // +0xd8
    nTSWorld::WorldName mDefaultPattern;                        // +0xdc: the catalogue's own floor (slot 66)
    nTSWorld::WorldName mEmptyPattern;                          // +0xe0: the world's name for no floor
    GroundCursorPos mLastDoorPosition;                          // +0xe4: where a door or a window last sounded
    cRZAutoRefCount<cTSUserToolUndoableFloorElevation> mHeightUndoable; // +0xf0
    cRZAutoRefCount<cTSUserToolUndoableWall> mWallUndoable;     // +0xf4
    cRZAutoRefCount<cTSUserToolUndoableWall> mFoundationUndoable; // +0xf8
    bool mLinkedObjectActive;                                   // +0xfc
    bool mHasDefinition;                                        // +0xfd: mObjectGuid has a definition
    bool mHasLinkedDefinition;                                  // +0xfe: mLinkedObjectGuid has one
    std::vector<cRZAutoRefCount<cITSModelMaterialEntry>> mMaterials; // +0x100
    std::vector<PlacementIcons> mPlacementIcons;                // +0x10c
    ObjectPlacement::SnapState mSnapState;                      // +0x118: why the last placement failed
    int16_t mDoorOrWindowType;                                  // +0x138: objecttool::DoorOrWindowTypeOf's answer
    bool mRemovesDoorsAndWindows;                               // +0x13a: kCommandRemove
    bool mLeftInPlace;                                          // +0x13b: the object could stay when the tool was put away
    bool mPointsAtDoorOrWindow;                                 // +0x13c: the mouse is over one that may be moved
    bool mPointsAtMovable;                                      // +0x13d: over anything that may be moved
    bool mRotateKeyDown;                                        // +0x13e
    cRZAutoRefCount<cTSUserToolUndoableModularStairs> mStairsUndoable; // +0x140
};
static_assert(offsetof(cTSUserToolObject, mUndoable) == 0x64, "mUndoable offset");
static_assert(offsetof(cTSUserToolObject, mLinkedUndoable) == 0x68, "mLinkedUndoable offset");
static_assert(offsetof(cTSUserToolObject, mMessageIds) == 0x6c, "mMessageIds offset");
static_assert(offsetof(cTSUserToolObject, mPosition) == 0x74, "mPosition offset");
static_assert(offsetof(cTSUserToolObject, mSnappedPosition) == 0x80, "mSnappedPosition offset");
static_assert(offsetof(cTSUserToolObject, mGrabScreenX) == 0x8c, "mGrabScreenX offset");
static_assert(offsetof(cTSUserToolObject, mGrabScreenY) == 0x90, "mGrabScreenY offset");
static_assert(offsetof(cTSUserToolObject, mGrabOffset) == 0x94, "mGrabOffset offset");
static_assert(offsetof(cTSUserToolObject, mCameraNotch) == 0xa0, "mCameraNotch offset");
static_assert(offsetof(cTSUserToolObject, mObjectGuid) == 0xa4, "mObjectGuid offset");
static_assert(offsetof(cTSUserToolObject, mLinkedObjectGuid) == 0xa8, "mLinkedObjectGuid offset");
static_assert(offsetof(cTSUserToolObject, mCursorFacing) == 0xac, "mCursorFacing offset");
static_assert(offsetof(cTSUserToolObject, mTurnedByDrag) == 0xb0, "mTurnedByDrag offset");
static_assert(offsetof(cTSUserToolObject, mReleasePlaces) == 0xb1, "mReleasePlaces offset");
static_assert(offsetof(cTSUserToolObject, mPlacingNew) == 0xb2, "mPlacingNew offset");
static_assert(offsetof(cTSUserToolObject, mPlacementFailed) == 0xb3, "mPlacementFailed offset");
static_assert(offsetof(cTSUserToolObject, mPickedRoofId) == 0xb4, "mPickedRoofId offset");
static_assert(offsetof(cTSUserToolObject, mMouseX) == 0xb8, "mMouseX offset");
static_assert(offsetof(cTSUserToolObject, mMouseY) == 0xbc, "mMouseY offset");
static_assert(offsetof(cTSUserToolObject, mDefaultCursor) == 0xc0, "mDefaultCursor offset");
static_assert(offsetof(cTSUserToolObject, mSlotCycle) == 0xc4, "mSlotCycle offset");
static_assert(offsetof(cTSUserToolObject, mLastSlot) == 0xc8, "mLastSlot offset");
static_assert(offsetof(cTSUserToolObject, mLastContainerId) == 0xcc, "mLastContainerId offset");
static_assert(offsetof(cTSUserToolObject, mModel) == 0xd0, "mModel offset");
static_assert(offsetof(cTSUserToolObject, mPlacesMore) == 0xd4, "mPlacesMore offset");
static_assert(offsetof(cTSUserToolObject, mUnidentifiedD5) == 0xd5, "mUnidentifiedD5 offset");
static_assert(offsetof(cTSUserToolObject, mUnidentifiedD6) == 0xd6, "mUnidentifiedD6 offset");
static_assert(offsetof(cTSUserToolObject, mFloorUndoable) == 0xd8, "mFloorUndoable offset");
static_assert(offsetof(cTSUserToolObject, mDefaultPattern) == 0xdc, "mDefaultPattern offset");
static_assert(offsetof(cTSUserToolObject, mEmptyPattern) == 0xe0, "mEmptyPattern offset");
static_assert(offsetof(cTSUserToolObject, mLastDoorPosition) == 0xe4, "mLastDoorPosition offset");
static_assert(offsetof(cTSUserToolObject, mHeightUndoable) == 0xf0, "mHeightUndoable offset");
static_assert(offsetof(cTSUserToolObject, mWallUndoable) == 0xf4, "mWallUndoable offset");
static_assert(offsetof(cTSUserToolObject, mFoundationUndoable) == 0xf8, "mFoundationUndoable offset");
static_assert(offsetof(cTSUserToolObject, mLinkedObjectActive) == 0xfc, "mLinkedObjectActive offset");
static_assert(offsetof(cTSUserToolObject, mHasDefinition) == 0xfd, "mHasDefinition offset");
static_assert(offsetof(cTSUserToolObject, mHasLinkedDefinition) == 0xfe, "mHasLinkedDefinition offset");
static_assert(offsetof(cTSUserToolObject, mMaterials) == 0x100, "mMaterials offset");
static_assert(offsetof(cTSUserToolObject, mPlacementIcons) == 0x10c, "mPlacementIcons offset");
static_assert(offsetof(cTSUserToolObject, mSnapState) == 0x118, "mSnapState offset");
static_assert(offsetof(cTSUserToolObject, mDoorOrWindowType) == 0x138, "mDoorOrWindowType offset");
static_assert(offsetof(cTSUserToolObject, mRemovesDoorsAndWindows) == 0x13a, "mRemovesDoorsAndWindows offset");
static_assert(offsetof(cTSUserToolObject, mLeftInPlace) == 0x13b, "mLeftInPlace offset");
static_assert(offsetof(cTSUserToolObject, mPointsAtDoorOrWindow) == 0x13c, "mPointsAtDoorOrWindow offset");
static_assert(offsetof(cTSUserToolObject, mPointsAtMovable) == 0x13d, "mPointsAtMovable offset");
static_assert(offsetof(cTSUserToolObject, mRotateKeyDown) == 0x13e, "mRotateKeyDown offset");
static_assert(offsetof(cTSUserToolObject, mStairsUndoable) == 0x140, "mStairsUndoable offset");
static_assert(sizeof(cTSUserToolObject) == 0x144, "cTSUserToolObject size");

// Hook entry points for the constructor, the destructor and the slots.
struct cTSUserToolObjectAdapters {
    using Self = cTSUserToolObject;
    static Self *__fastcall Construct(Self *self, void *);
    static void __fastcall Destruct(Self *self, void *);
    static bool __fastcall DoMessage(Self *self, void *, uint32_t message);
    static bool __fastcall Init(Self *self, void *, uint32_t guid);
    static bool __fastcall Shutdown(Self *self, void *);
    static uint32_t __fastcall UnidentifiedSlot10(Self *self, void *, uint32_t message, uint32_t handled);
    static void __fastcall UnidentifiedSlot11(Self *self, void *, uint32_t command);
    static uint32_t __fastcall UnidentifiedSlot15(Self *self, void *);
    static bool __fastcall PickFloorOrTerrain(Self *self, void *, int32_t x, int32_t y, float *outPoint,
                                              bool includeUnderground);
    static bool __fastcall PickFloorAtLevel(Self *self, void *, int32_t x, int32_t y, int32_t targetLevel, float *outPoint);
    static void __fastcall OnActivateTool(Self *self, void *);
    static void __fastcall OnButtonEvent(Self *self, void *, uint32_t eventType, const int32_t *pos);
    static void __fastcall OnDeactivateTool(Self *self, void *);
    static void __fastcall UnidentifiedSlot50(Self *self, void *);
    static void __fastcall UnidentifiedSlot55(Self *self, void *, GroundCursorPos *pos);
    static void __fastcall UnidentifiedSlot56(Self *self, void *, GroundCursorPos *pos);
    static void __fastcall UnidentifiedSlot57(Self *self, void *, void *pos);
    static void __fastcall UnidentifiedSlot58(Self *self, void *, GroundCursorPos *pos);
    static void __fastcall OnCursorMoved(Self *self, void *, const GroundCursorPos *position, bool force);
    static bool __fastcall StartListening(Self *self, void *);
    static bool __fastcall CreateUndoables(Self *self, void *);
    static void __fastcall CancelPlacement(Self *self, void *);
    static bool __fastcall PickUpObjectAt(Self *self, void *, int32_t x, int32_t y);
    static bool __fastcall CreateObjectToPlace(Self *self, void *);
    static bool __fastcall DeleteHeldObject(Self *self, void *);
    static bool __fastcall PlaceAt(Self *self, void *, const GroundCursorPos *position);
    static bool __fastcall SnapToPost(Self *self, void *, ifaces::cTSObject *object, const GroundCursorPos *position);
    static bool __fastcall PlaceOnRoof(Self *self, void *, ifaces::cTSObject *object, const GroundCursorPos *position);
    static bool __fastcall RotateTo(Self *self, void *, const int32_t *facing);
    static bool __fastcall RotateBy(Self *self, void *, int32_t notches);
    static bool __fastcall CommitPlacement(Self *self, void *);
    static bool __fastcall FaceCamera(Self *self, void *);
    static void __fastcall RecordPlacement(Self *self, void *);
    static void __fastcall MarkOnRoof(Self *self, void *, ifaces::cTSObject *object, bool on);
    static bool __fastcall CanPickUp(Self *self, void *, nTSSG::cIObject *model);
    static bool __fastcall CanPlaceAnother(Self *self, void *);
    static bool __fastcall IsPlacedInSeries(Self *self, void *, uint32_t guid);
    static bool __fastcall IsRewardMode(Self *self, void *);
    static void __fastcall SetPlacementValid(Self *self, void *, bool valid);
    static void __fastcall CreatePlacementIcons(Self *self, void *);
    static void __fastcall UpdatePlacementIcons(Self *self, void *, const GroundCursorPos *position);
    static int32_t __fastcall GetCost(Self *self, void *);
    static GroundCursorPos *__fastcall SnapPosition(Self *self, void *, GroundCursorPos *out, const GroundCursorPos *in);
    static bool __fastcall IsFireplaceOrElevator(Self *self, void *, ifaces::cTSObject *object);
    static void __fastcall ChangeToFireplaceOrElevatorTool(Self *self, void *, ifaces::cTSObject *object);
    static void __fastcall CommitFoundationUndoable(Self *self, void *);
    static void __fastcall PushObjectUndoable(Self *self, void *, cITSUserToolUndoable *undoable);
};
