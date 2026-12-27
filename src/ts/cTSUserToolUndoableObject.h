#pragma once
// The object tool's undo record of one object being placed, moved or deleted. RVAs are 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "ts/UserTools.h" // GroundCursorPos
#include "ts/cTSUserToolUndoable.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cTSObject;
}
namespace nTSSG {
class cIObject;
}
namespace nTSWorld {
class cIWorldDB;
struct WorldPoint;
struct WorldTile;
} // namespace nTSWorld

// cTSUserToolUndoableObject (vtables 0xdebb54 +0, 0xdebbbc +4; 0x80 bytes): one object placed on the lot, moved about it or
// taken off it. While the tool has the object on the mouse the record is not done yet; Do makes it so, and Undo and Redo go
// between the object's place on the lot and its old one, or nowhere. An object taken away is only put out of the world: it
// is destroyed when the record is committed or shut down.
class cTSUserToolUndoableObject : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kClassId = 0x2c167860;

    enum Mode : uint32_t {
        kModeNone = 0,
        kModeCreate = 1, // the object was put on the lot
        kModeDelete = 2, // it was taken away
        kModeMove = 3,   // an object picked up from the lot
    };

    cTSUserToolUndoableObject();                    // 0x6b59aa
    ~cTSUserToolUndoableObject() noexcept override; // 0x6b5a25 (deleting 0x6b5a89)

    static cTSUserToolUndoableObject *__cdecl Create(); // 0x6b5c93: the COM director's factory: a new record, uncounted
    static uint32_t __cdecl ClassId();                  // 0x6b5cc8

    // ---- cITSUserToolUndoable ----
    void Shutdown() override;       // 4: 0x6b643a (destroys an object that was taken away)
    uint32_t DoSelf() override;     // 20: 0x6b5aab
    uint32_t UndoSelf() override;   // 21: 0x6b611e
    uint32_t RedoSelf() override;   // 22: 0x6b611e, the same function: each turns what was done round
    uint32_t CommitSelf() override; // 23: 0x6b6168

    // ---- cIGZMessageTarget2 (+4) ----
    bool DoMessage(void *message) override; // 3: 0x6b5b9c (an object that was deleted is forgotten)

    // ---- for the tools ----

    // 0x6b66e3 (ret 4): makes a new object of the definition and takes it on the mouse. False when that fails.
    bool CreateObject(uint32_t guid);
    // 0x6b6878 (ret 4): takes an object of the lot on the mouse. False for null.
    bool PickUpObject(ifaces::cTSObject *object);
    // 0x6b6909: the object is taken away: one from the lot is sold, a new one destroyed. False without one.
    bool DeleteObject();
    // 0x6b68ed (ret 8) and 0x6b6981 (ret 8): PutInSlot and PutAt; false without an object.
    bool PlaceInSlot(ifaces::cTSObject *container, int16_t slot);
    bool PlaceAt(const GroundCursorPos *position, float height);

    // 0x6b5e7a (ret 0): there is an object, being created or moved.
    bool IsPlacing() const { return mObject && (mMode == kModeCreate || mMode == kModeMove); }
    // 0x6b6860 (ret 4): turns the object to the facing notch; false without one.
    bool TurnObject(int32_t *facing);
    // 0x6b6016 (ret 4): the same without an answer.
    void SetObjectFacing(int32_t *facing);
    // 0x6b6028 (ret 4): where the object was.
    GroundCursorPos GetPosition() const { return mPosition; }

    // ---- the steps of those ----

    // 0x6b6710 (ret 4): the new object itself, with its price as the record's cost (rewards are free).
    bool MakeObject(uint32_t guid);
    // 0x6b5e91: lets go of the object and has the object table delete it.
    void DestroyObject();
    // 0x6b6481 (ret 4): puts back what was done: an object taken away stands where it was, one put down is taken away, one
    // that was moved changes places with where it was. `committing`: without the messages and rewards.
    void Reverse(bool committing);
    // 0x6b6097 (ret 4): remembers where the object stands, if it is on the lot.
    void RememberPlace(ifaces::cTSObject *object);
    // 0x6b6040 (ret 8) and 0x6b61e9 (ret 8): puts the object, taken from where it is, into a slot of the container (not
    // when the slot is negative) or on the ground.
    void PutInSlot(ifaces::cTSObject *container, int16_t slot);
    void PutAt(const GroundCursorPos *position, float height);
    // 0x6b6450 and 0x6b61bd: takes the bit 0x400 of the object's attribute 8 away while it is on the mouse, and gives it
    // back.
    void TakeFlagBit();
    void RestoreFlagBit();
    // 0x6b69a5: posts the world changed message (kind 6) about the object's model when a node under it has flag 2.
    void PostModelChanged();
    // 0x6b6dc7 (ret 4): tells the world that the parts of the object that hold up what is above them came or went.
    void PostSupportChange(bool added);
    // 0x6b6ea0 (ret 8): the same for one part; nothing on the top level.
    void PostSupportChangeAt(const nTSWorld::WorldPoint *position, bool added);

    // 0x6b5dbb (__stdcall): state flag 1 of the object, or of each of its parts.
    static void __stdcall SetStateFlag1(ifaces::cTSObject *object, bool on);
    // 0x6b613b (__stdcall): takes the object out of the world.
    static void __stdcall TakeOffLot(ifaces::cTSObject *object);

    uint32_t mMode;                                // +0x54 (Mode)
    uint32_t mObjectGuid;                          // +0x58
    cRZAutoRefCount<ifaces::cTSObject> mObject;    // +0x5c
    GroundCursorPos mPosition;                     // +0x60: where the object was
    int32_t mFacing;                               // +0x6c
    cRZAutoRefCount<ifaces::cTSObject> mContainer; // +0x70: what it stood in, if anything
    int16_t mContainerSlot;                        // +0x74
    float mHeight;                                 // +0x78
    bool mHadFlagBit;                              // +0x7c: TakeFlagBit found the bit set
    bool mWasOnLot;                                // +0x7d: the object had a place, the one remembered
    bool mDeletedByTool;                           // +0x7e: DeleteObject was asked; the rewards are left alone
};
static_assert(offsetof(cTSUserToolUndoableObject, mMode) == 0x54, "mMode offset");
static_assert(offsetof(cTSUserToolUndoableObject, mObjectGuid) == 0x58, "mObjectGuid offset");
static_assert(offsetof(cTSUserToolUndoableObject, mObject) == 0x5c, "mObject offset");
static_assert(offsetof(cTSUserToolUndoableObject, mPosition) == 0x60, "mPosition offset");
static_assert(offsetof(cTSUserToolUndoableObject, mFacing) == 0x6c, "mFacing offset");
static_assert(offsetof(cTSUserToolUndoableObject, mContainer) == 0x70, "mContainer offset");
static_assert(offsetof(cTSUserToolUndoableObject, mContainerSlot) == 0x74, "mContainerSlot offset");
static_assert(offsetof(cTSUserToolUndoableObject, mHeight) == 0x78, "mHeight offset");
static_assert(offsetof(cTSUserToolUndoableObject, mHadFlagBit) == 0x7c, "mHadFlagBit offset");
static_assert(offsetof(cTSUserToolUndoableObject, mWasOnLot) == 0x7d, "mWasOnLot offset");
static_assert(offsetof(cTSUserToolUndoableObject, mDeletedByTool) == 0x7e, "mDeletedByTool offset");
static_assert(sizeof(cTSUserToolUndoableObject) == 0x80, "cTSUserToolUndoableObject size");

// The record's steps that need no record (__cdecl).
namespace objectundo {

// 0x6b634d and 0x6b5cce: shows or hides the model of a rug that came or went, and tells the rug manager. Nothing for any
// other object.
void __cdecl AnnounceRugAdded(ifaces::cTSObject *item);
void __cdecl AnnounceRugRemoved(ifaces::cTSObject *item);

// 0x6b622d: in a business's buy mode, has a new object told its price: the tree "Debug - Toggle Sell Bit" runs on it (on
// its lead part) with the price as an argument. Not for one with bit 1 of its table's attribute 0x3c.
void __cdecl MarkForSale(ifaces::cTSObject *item);

// 0x6b6abc: links an elevator that was put down, taken away or moved (`mode`) with the ones on the levels above and below
// it, and unlinks the old ones. Nothing for any other object.
void __cdecl UpdateElevatorLinks(ifaces::cTSObject *part, uint32_t mode);
// 0x6b5fab: the elevator's neighbours by object id (-1: none), which it is told of.
void __cdecl SetElevatorLinks(ifaces::cTSObject *elevator, int32_t below, int32_t above);
// 0x6b5c3f: the ids of the elevators on the tile one level up and one level down.
void __cdecl FindElevatorNeighbours(const nTSWorld::WorldTile *tile, int16_t *above, int16_t *below,
                                    nTSWorld::cIWorldDB *world);
// 0x6b5ecf: the id of the lead part of the elevator on the tile; -1 for none and outside the lot's inner part.
int16_t __cdecl ElevatorOnTile(const nTSWorld::WorldTile *tile, nTSWorld::cIWorldDB *world);

// 0x6b5920: the model's interface, counted; null when it has none.
// UNKNOWN: `unused` is not read; its one caller hands null.
cRZAutoRefCount<cIGZUnknown> __cdecl ModelInterface(nTSSG::cIObject *model, uint32_t iid, void *unused);

} // namespace objectundo

// The constructor's and destructor's hook entry points.
struct cTSUserToolUndoableObjectAdapters {
    using Self = cTSUserToolUndoableObject;
    static Self *__fastcall Construct(Self *self, void *);
    static void __fastcall Destruct(Self *self, void *);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static void __fastcall Shutdown(Self *self, void *);
    static uint32_t __fastcall DoSelf(Self *self, void *);
    static uint32_t __fastcall UndoSelf(Self *self, void *);
    static uint32_t __fastcall CommitSelf(Self *self, void *);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
};
