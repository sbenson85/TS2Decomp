#pragma once
// nTSSG::cObject's load, show / hide and room bodies, lane 261125n (layout and member names: sg/cObject.h,
// cObjectMembers). As in sg/cObjectSlots.h the class itself is not declared yet, so the bodies are the hooks' entry
// points, each taking `this` as the game hands it: the object for the helpers, the object + 0x144 for the cIObject
// slots, the object + 0x13c for the aggregate slots (the derived classes' thunks bring it there). Hooked at their RVAs
// (src/hook/tables/cObjectPlacement.cpp).
//
// The object's life as these bodies show it: the aggregate's Activate (slot 12) runs once when the simulator object
// is placed: SyncPlacement, then the load step (LoadOnce: the room, the shadow, a person's id to the objects it holds),
// then Show or Hide. The owner (+0x88, ifaces::cTSObject) holds other objects (its slot 66 counts them, slot 69 gives
// each one's holder, whose slot 9 answers the held object's cIObject); Show, Hide, UpdateRoom and the load step pass
// themselves on to them.
//
// Where an object sits (SyncPlacement): the owner's slot 187 says whether it is in the world (its flag: the owner is
// available), its level, and the container object and slot it is put in, if any. An object in a container slot hangs
// under the container's node named for that slot; one in the world hangs under the scene at its level; one in neither
// is taken off its parent and put back at the origin.
#include "sg/cObject.h"

#include <cstdint>

class cRZString;

namespace nTSSG {

// 0x3accf0: whether the node has one of the shadow subsets ("groundshadow", "wallshadow" and the four directed wall
// shadows; FindSubsetMaterial).
bool __cdecl HasShadowSubset(cIGZUnknown *node);

// 0x25b810: the first item name (GetItemName(0)) of the node's first data-list extension named `listName`, or null.
const char *__cdecl DataListFirstItemName(nGZSceneGraph::cICompositionTreeNode *node, const char *listName);
// 0x25f210: the node's "cutoutSubset" list's first item: the subset a cutout goes on.
const char *__stdcall CutoutSubsetName(nGZSceneGraph::cICompositionTreeNode *node);
// 0x259dc0 (stdcall; its callers leave the object in ecx, unread): the cutout material `cutout` applied to the
// "cutoutSubset" subset of the object `node` belongs to (the nearest cIObject), with the subset's material from the first
// of its shape refs' shapes that names one (null when none does). The cutout "0" takes it back.
void __stdcall ApplyCutout(nGZSceneGraph::cICompositionTreeNode *node, const char *cutout);
// 0x25dd20: whether the owner's object info has the data id 0xf06cfe3c (its slot 61 asked twice); HangUnderSlotNode
// bounds such an object in the tree like a person's.
bool __cdecl IsTreeBoundObject(ifaces::cTSObject *owner);

struct cObjectPlacementBodies {
    // ---- helpers (`this` = the object) ----
    static int32_t __fastcall HeldObjectCount(void *object, void *);              // 0x25c900: owner slot 66; 0 without
    static cIObject *__fastcall HeldObjectAt(void *object, void *, int32_t index); // 0x25c850: uncounted
    static void __fastcall LoadOnce(void *object, void *);                         // 0x25f700
    static void __fastcall CreateShadow(void *object, void *);                     // 0x25b360
    static int32_t __fastcall ShadowMode(void *object, void *);                    // 0x25cb50
    static void __fastcall PassObjectIdToHeld(void *object, void *);               // 0x25d6a0
    // Update's steps (noinline: each is its own hooked body, which the tests stand in for inside Update).
    // 0x26a350: a person's world transform (its root bone's, or its own) cached at +0x118 and the shadow refreshed,
    // when it moved by more than 0.02 in translation or rotation, unless its 0x1a34f3f4 face says nothing changed.
    __declspec(noinline) static void __fastcall UpdateTransform(void *object, void *);
    // 0x26a550: the shadow's mode again when the object is dirty or its shadow type changed, then whether it shows.
    __declspec(noinline) static void __fastcall UpdateShadowMode(void *object, void *);
    // 0x25cab0: ShadowMode, as placed: none for shadow type 1. An object's shadow (2) outside stays, unless a person
    // holds it (then 4 when the flag at 0xff81e0 is set, else none); inside it becomes the subset shadow (3), or none
    // when held.
    __declspec(noinline) static int32_t __fastcall PlacedShadowMode(void *object, void *);
    // The cutout (lane 261126m): an object may name, in an "objectCutout" data list on its first child, a cutout
    // material; the container it is put in names in a "cutoutSubset" data list the subset that material goes on
    // (ApplyCutout). Noinline: each is its own hooked body, which the tests stand in for inside its callers.
    // 0x25f230: the object's cutout material name (the first item of its first child's "objectCutout" list), or null.
    __declspec(noinline) static const char *__fastcall CutoutName(void *object, void *);
    // 0x258250: the object's cutout put on the container `parent` is in (when the object names one).
    __declspec(noinline) static void __fastcall AttachCutout(void *object, void *, nGZSceneGraph::cICompositionTreeNode *parent);
    // 0x264330: AttachCutout's undoing (the cutout "0").
    __declspec(noinline) static void __fastcall DetachCutout(void *object, void *, nGZSceneGraph::cICompositionTreeNode *parent);
    // 0x263bb0: `node` (the object's "post_trans" node) moved to the ground height at the level above the point, less
    // `height` (and lowered 0.15 for an owner of move type 8); its x and y kept.
    __declspec(noinline) static void __fastcall PlacePostTransform(void *object, void *, nGZSceneGraph::cITransformNode *node,
                                                                   const float *point, float height);
    // 0x263c70: PlacePostTransform on the object's "post_trans" node, when it has one.
    __declspec(noinline) static void __fastcall MovePostTransform(void *object, void *, const float *point, float height);
    // 0x262580: the object hung under the container's slot node `node`: directly when the container's owner is in the
    // world on a level the level service passes (and not flagged for level 0); a person's held object while the state
    // allows it (bounded in the tree when an ancestor has flags 1 and 0xb); else through the level service, the object
    // bounded in the tree when the container sits where that service or its level-0 flag says.
    __declspec(noinline) static void __fastcall HangUnderSlotNode(void *object, void *, nGZSceneGraph::cITransformNode *node,
                                                                  cIObject *container);

    // ---- cIObject slots (`this` = the object + 0x144) ----
    static void __fastcall SyncPlacement(void *face, void *, uint8_t apply);                         // 84  0x25bed0
    static void __fastcall ResetRootTransform(void *face, void *);                                    // 85  0x264860
    static void __fastcall Update(void *face, void *);                                                // 89  0x261af0
    static nGZSceneGraph::cITransformNode *__fastcall FindNamedNode(void *face, void *, const char *name); // 91 0x267070
    static void __fastcall ForEachSkinExtension(void *face, void *, const char *material, const char *subset,
                                                uint32_t force); // 104 0x261b80
    static void __fastcall UpdateRoom(void *face, void *);                                            // 111 0x26a0e0
    static void __fastcall Show(void *face, void *);                                                  // 114 0x25f290
    static void __fastcall Hide(void *face, void *);                                                  // 115 0x25f3e0
    static void __fastcall SettleOnGround(void *face, void *);                                        // 98  0x263d10
    static uint8_t __fastcall RaiseToTerrain(void *face, void *);                                     // 99  0x263e20

    // ---- cIPlaceable slots (`this` = the object + 0x70; lane 261125q) ----
    // How the simulator moves an object (sg/cObject.h cIPlaceable). An ordinary object's footprint (the primary's
    // PlaceFootprint / UnplaceFootprint) follows it; a person's (kind 2) and kinds 0xd and 0x12 have none to move.
    static void __fastcall SetFacing(void *placeable, void *, const int32_t *facing, uint32_t unused);        // 3 0x25fa20
    static void __fastcall MoveTo(void *placeable, void *, const float *point, float height, uint32_t unused); // 4 0x261070
    static void __fastcall PutInContainerSlot(void *placeable, void *, ifaces::cTSObject *container, int32_t slot,
                                              uint32_t unused);                                               // 5 0x25fc20
    static void __fastcall Unplace(void *placeable, void *);                                                  // 6 0x260bc0

    // ---- aggregate slots (`this` = the object + 0x13c) ----
    static void __fastcall SetEdithObject(void *aggregate, void *, cIGZUnknown *object);           // 3  0x265730
    static uint8_t __fastcall QueryEdithObject(void *aggregate, void *, uint32_t iid, void **out); // 4  0x25cb30
    static uint8_t __fastcall PlaceAndApply(void *aggregate, void *, uint32_t unused);              // 8  0x260f20
    static void __fastcall EnsureLoaded(void *aggregate, void *);                                   // 9  0x2601b0
    static void __fastcall Activate(void *aggregate, void *, uint32_t unused);                      // 12 0x25fef0

    // ---- aggregate slots, lane 261125s ----
    // 5 0x25f530: the owner's kind as mFlags bits (2: GUID 0xf37e5ae0 or 0x0cbbe10e, 4: kind 8 or 9, 8: a person).
    static void __fastcall SetOwnerFlags(void *aggregate, void *);
    // 18 0x25f600 / 19 0x260f50: the object's state read from / written to its record in the file ref (the record's
    // instance is the owner's object id, its type kObjectKind), through the persist system; always true.
    static uint8_t __fastcall LoadFromFileRef(void *aggregate, void *, cITSObjectFileRef *fileRef);
    static uint8_t __fastcall SaveToFileRef(void *aggregate, void *, cITSObjectFileRef *fileRef);

    // ---- aggregate slots, lane 261126a ----
    // 11 0x25ffa0: the model loaded now (cIObject LoadModel(null, false)), or queued with the object module (the
    // system's slot 32, AddPending) when the owner forwards its primitives to another main object (its tracker's host)
    // and either is of kind 8, 9, 10 or 12, or the main object's model is already known to the system (HasModel).
    static void __fastcall LoadOrQueueModel(void *aggregate, void *);
    // 6 0x261480: the object taken apart for deletion: skins undone, its lighting reset, off its parent, the two
    // vectors at +0xbc and +0xc8 emptied, the effects extension stopped, the shadow shut down and released, the owner
    // and the object at +0x90 released.
    static void __fastcall Detach(void *aggregate, void *);
};

// 0x25a3d0: the model name of a simulator object into `out` (cleared first): the string-table entry (table 0x85, its
// attribute 0, or else its object info's slot 34, plus one) in the group its tree owner names, trimmed. False, with
// `out` empty, when the object has no entry.
bool __cdecl ModelName(cRZString *out, ifaces::cTSObject *object);

} // namespace nTSSG
