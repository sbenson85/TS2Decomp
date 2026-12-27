#pragma once
// nTSSG::cObject's interfaces, own virtuals and data (lane 261125g scouted it: notes/scout/261125g/README.md). The class
// itself is declared in sg/cObjectClass.h (lane 261126ab) on the interfaces and the data declared here; its bodies are
// written in the sg/cObject*.h groups and reached through the class's own vtables:
//
//   cIEdithObjectAggregate   20 slots: cIGZUnknown's 3, then 17 not yet named (slots 3-19 below)
//   nTSSG::cIObject          cIBoundedNode (slots 0-76, primary) + 58 own slots (77-134), and a virtual
//                            cIEdithObjectAggregate (so a cIObject has its own vbptr at +4)
//   nTSSG::cIObjectV         virtual cIObject only (no vfptr): the Iface the node templates are instantiated with
//
// RTTI (cIObjectV, type descriptor 0x109e54c) lists the bases cIObject, cIEdithObjectAggregate, cIGZUnknown,
// cIBoundedNode..cIAbstractBehaviorType, cIGZUnknown; its own vtables put the aggregate at vbase +4 and cIObject at +8,
// which is the order a virtual base of a virtual base is laid out in.
//
// The game's instances on this Iface (layout from their constructors and vtables; tests/sg_object_layout.cpp checks
// that our templates instantiated with cIObjectV reproduce it):
//
//   cAbstractBehaviorTypeT<cIObjectV, cRefSingleThreaded> (ctor 0x256da0): +0 vfptr (1 slot, the deleting dtor),
//     +4 vbptr, +8 count, +0xc vtordisp, +0x10 aggregate, +0x14 vtordisp, +0x18 cIObject; size 0x20
//   cObjectGraphNodeT / cCompositionTreeNodeT / cTransformNodeT / cBoundedNodeT <cIObjectV, cBoundedNodeImpl>
//     (ctors 0x256f10 / 0x256eb0 / 0x256fa0 / 0x256e10): +0 vfptr, +4 vbptr, +8 count, +0xc persist face (7 slots),
//     +0x10 cBoundedNodeImpl (0x60), +0x70 vtordisp, +0x74 aggregate, +0x78 vtordisp, +0x7c cIObject; size 0x84
//   nTSSG::cObject (ctor 0x2571d0, ret 4 with the most-derived flag; creator 0x25c6b0 news 0x14c): the bounded node's
//     +0..+0x70, then cIPlaceable +0x70 (8 slots), cISpatialDataSource +0x74 (9), cIIlluminationDataSource +0x78 (5),
//     data +0x7c..+0x134, vtordisp +0x138, aggregate +0x13c, vtordisp +0x140, cIObject +0x144 (vbptr +0x148); 0x14c
//
// The template bodies take `this` = the virtual-base face as placed in the template instance (cIObject at +0x7c, the
// aggregate at +0x74; the behaviour template's at +0x18 / +0x10): the vtordisp thunks of every class in the family
// (cObject, cAnimatable, cLocomotable, cPerson) bring the face there first.
#include "sg/SGNodeInterfaces.h"
#include "rz/cRZCmdLine.h"        // cRZStringVector (mSegmentNames)
#include "rz/cRZString.h"         // mName
#include "world/cSerializableMap.h" // mCutouts

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

struct FootprintCache; // ts/cTSObjectFootprint.h

class cITSObjectFileRef; // ts/cTSObjectFileRef.h
namespace ifaces {
class cTSObject;
class cIGZIStream;
class cIGZOStream;
}

namespace nTSSG {
class cIShadow; // sg/cShadow.h
}
namespace nGZSceneGraph {
class cISkinExtension; // sg/cSkinExtension.h
}

// The aggregate face (+0x13c in cObject). Slots 3-19 are cObject's (or shared) bodies; those named here are written
// (lane 261125n, sg/cObjectPlacement.h), the rest are still open.
class cIEdithObjectAggregate : public cIGZUnknown {
public:
    // 3 (0x265730): the owner (+0x88) becomes `object`'s interface 0x9b25d761 (counted), the old one released; null
    // just releases it.
    virtual void SetEdithObject(cIGZUnknown *object) = 0;
    // 4 (0x25cb30): the owner's QueryInterface; false without an owner.
    virtual uint8_t QueryEdithObject(uint32_t iid, void **out) = 0;
    // 5 (0x25f530): the owner's kind as flags in +0x110 (2: one of two GUIDs, 4: kind 8 or 9, 8: a person).
    virtual void SetOwnerFlags() = 0;
    // 6 (0x261480): taken apart before deletion: skins, lighting, parent, shadow, owner (sg/cObjectPlacement.h).
    virtual void Detach() = 0;
    virtual uint8_t ObjectRemoved(uint32_t unused) = 0; // 7: cObject's body answers false (shared_vf_18a7a0, ret 4)
    virtual uint8_t PlaceAndApply(uint32_t unused) = 0; // 8 (0x260f20): cIObject SyncPlacement(true); false
    virtual void EnsureLoaded() = 0;                    // 9 (0x2601b0): the load step, unless loaded
    // UNKNOWN: aggregate slot 10: does nothing (cObjectClass.cpp); no caller known.
    virtual void UnidentifiedAggregateSlot10() = 0;
    // 11 (0x25ffa0): cIObject LoadModel(null, false), or the object queued with the object module when its owner
    // forwards to another main object (sg/cObjectPlacement.h).
    virtual void LoadOrQueueModel() = 0;
    // 12 (0x25fef0): the first time, SyncPlacement(false) and the load step, then Show or Hide by the owner's
    // availability (its slot 188).
    virtual void Activate(uint32_t unused) = 0;
    // UNKNOWN: aggregate slot 13: does nothing (cObjectClass.cpp); no caller known.
    virtual void UnidentifiedAggregateSlot13() = 0;
    virtual void UpdateRequests(uint32_t unused) = 0; // 14: cObject's body does nothing (shared_vf_300a0, ret 4)
    // 15 (0x2616c0): the scene-graph side of a SimAntics primitive the object runs (`elem` the tree stack element,
    // `node` the behaviour node): true with `*result` for the ones it answers, false for the rest
    // (sg/cObjectPrimitives.h).
    virtual uint8_t RunPrimitive(void *elem, void *node, int32_t *result) = 0;
    // 16 (0x2601d0): the scene-graph side once a primitive has run (the same `elem` and `node`): SnapInto lets go of
    // the held object, Snap tells the object, Expression reloads the model or toggles the sim's animation queue
    // (sg/cObjectMessages.h).
    virtual void AfterPrimitive(void *elem, void *node) = 0;
    // UNKNOWN: aggregate slot 17: does nothing (cObjectClass.cpp); no caller known.
    virtual void UnidentifiedAggregateSlot17() = 0;
    // 18 (0x25f600) / 19 (0x260f50): the object's state read from / written to the record of the file ref with the
    // owner's object id (the primary's ReadFromStream / WriteToStream); always true.
    virtual uint8_t LoadFromFileRef(cITSObjectFileRef *fileRef) = 0;
    virtual uint8_t SaveToFileRef(cITSObjectFileRef *fileRef) = 0;
};

namespace nTSSG {

// The object interface. Slots 77-134 are cObject's own bodies (purecall in every template instance). Slots 100 and 101
// reach the same bodies as cObject's primary slots 4 (0x264930, through an adjustor) and 3 (0x25dd70, through 0x263020):
// one function reached from both tables.
class cIObject : public nGZSceneGraph::cIBoundedNode, public virtual cIEdithObjectAggregate {
public:
    // Tentative (lane 261125l): the interface a holder's slot 9 is asked for with the object kind 0xfa1c39f7 (0x266790
    // calls slot 109 on the answer and releases it through the aggregate, as a cIObject's layout has it).
    static constexpr uint32_t kIid = 0xfa1c39ed;

    virtual void ResetOptions() = 0;                        // 77: flags +0x82 / +0x83 on, every option bit set
    // 78 (0x258e10): the model `name` (null: the owner's, ModelName into +0x9c) loaded from the state service (its
    // slot 23); false when it had none for the name. `reload` takes the old model apart first (sg/cObjectModel.h).
    virtual uint8_t LoadModel(const char *name, uint8_t reload) = 0;
    // 79-83 (sg/cObjectModel.h, lane 261126t): another model resource `name` attached under the object's node
    // (slot 125); that resource's tree taken off it again; the object unloaded from the world; the per-frame
    // refresh of everything derived from its place (layers, room, lighting, shadow, held objects, bone transform);
    // the layer tags of its renderable nodes (its own or the ground level's sky sample) and the held objects'.
    virtual uint8_t AttachModelResource(const char *name) = 0; // 79
    virtual void DetachModelResource(const char *name) = 0;    // 80
    virtual void Unload() = 0;                                 // 81
    virtual void Refresh() = 0;                                // 82
    virtual void UpdateLayerTags() = 0;                        // 83
    // 84 (0x25bed0): reparents and places the object from its owner (owner slot 187: in the world, a container's
    // slot or neither); `apply` also places and turns it (sg/cObjectPlacement.h).
    virtual void SyncPlacement(uint8_t apply) = 0;
    // 85 (0x264860): the "root_trans" node's translation and the "root_rot" node under it's rotation back to identity.
    virtual void ResetRootTransform() = 0;
    // 86: an event by name (RunPrimitive passes (1, "OnTryElement")); cObject's own body answers 0 (shared_vf_6c6a0,
    // ret 8), derived classes may override it. Tentative name.
    virtual int32_t OnEvent(uint32_t kind, const char *event) = 0;
    // 87: the event after one (AfterPrimitive passes "OnPostTryElement"); cObject's own body is shared_vf_300a0 (ret 4).
    // Tentative name.
    virtual void OnPostEvent(const char *event) = 0;
    // 88: cObject's body does nothing (shared_vf_300a0, ret 4); cPerson's (0x27f3f0) overrides it. The name is the one the hook rows use (ShiftTimes).
    virtual void ShiftTimes(uint32_t value) = 0;
    // 89 (0x261af0): the per-frame update: the shown object's 0x26a700, then 0x26a350 or (when +0x84 asks) slot 82,
    // then the shadow's.
    virtual void Update() = 0;
    virtual void ZeroLastDetailFrame() = 0;                         // 90: +0xfc = 0, then slot 89
    // 91 (0x267070): the node named `name` under the object (FindNodeByName with skip flag 0xf), or the object itself
    // for a null name; not counted (the body counts the found node, then releases it before returning it).
    virtual nGZSceneGraph::cITransformNode *FindNamedNode(const char *name) = 0;
    virtual void CallPrimary9(const float *position, const uint32_t *facingNotch) = 0;  // 92: the object's primary vf9 (position, facingNotch, 0, 0)
    // 93 (0x265a30) / 94 (0x265ff0): the object's colour (a, r, g, b bytes high to low) and draw mode (0-12), applied
    // to its tree's colour and render groups (sg/cObjectModel.h).
    virtual void SetColor(uint32_t argb) = 0;
    virtual void SetDrawMode(int32_t mode) = 0;
    virtual int32_t LoadAttribute47() = 0;                  // 95: +0xf0 = the owner's attribute 0x47, sign-extended
    virtual void SetOption(uint32_t index, uint8_t on) = 0; // 96: option bit `index` (< 9, else out_of_range)
    virtual void ResetState(bool flagBit0) = 0;             // 97: +0xf8 = 1, +0xfc = -1, flag bit 0 as given, bit 4 off
    // 98 (0x263d10): back onto the owner's position at the owner's height above the ground there (or that height
    // alone, as MoveTo), the "post_trans" node following. 99 (0x263e20): an owner flagged to follow the terrain, on
    // level 0, raised to the terrain where it is above the ground height; false only when the ground is at or above
    // it (sg/cObjectPlacement.h).
    virtual void SettleOnGround() = 0;
    virtual uint8_t RaiseToTerrain() = 0;
    // 100 / 101: the primary's WriteToStream / ReadFromStream (`unused` is popped unread; 0x263020 returns the answer).
    virtual uint8_t WriteState(ifaces::cIGZOStream *stream) = 0; // true (0x264930 leaves al = 1)
    virtual uint8_t ReadState(ifaces::cIGZIStream *stream, uint32_t unused) = 0;
    // 102 (0x2629b0): the texture keys of the skin extensions' '#' mapped names handed to sink (sg/cObjectSkins.h).
    virtual void AddSkinTextureKeys(void *sink) = 0;
    // 103 (0x261c30): extension's subset rebound to material (its cutout variant when the subset has one), with the
    // design-mode lights and the slave subsets (sg/cObjectSkins.h).
    virtual void ApplySkinMaterial(nGZSceneGraph::cISkinExtension *extension, const char *material, const char *subset,
                                   uint8_t force) = 0;
    // 104 (0x261b80): slot 103 (extension, material, subset, force) for each of the object's skin extensions
    // (NextSkinExtension).
    virtual void ForEachSkinExtension(const char *material, const char *subset, uint32_t force) = 0;
    // 105 (0x25c920): the material name of subset in the first skin extension listing it, or null.
    virtual const char *SubsetMaterialName(const char *subset) = 0;
    // 106 (0x2588f0): the cutout material `cutout` applied to the object's subset `subset` (its material `material`,
    // or null); "0" takes it back (ApplyCutout, sg/cObjectPlacement.h).
    virtual void ApplySubsetCutout(const char *subset, const char *material, const char *cutout) = 0;
    virtual void SetUnidentified117(uint8_t value) = 0;            // 107
    virtual uint16_t GetHolderId() = 0;                     // 108
    virtual void SetHolderId(uint32_t value) = 0;           // 109: stores it, and hands it to the owner's objects
    virtual void ClearHolderId() = 0;                       // 110: SetHolderId(0)
    // 111 (0x26a0e0): the room at the bounding box's centre and the world's outside support there; when either
    // changed, +0x85 / +0x86 store them, the object is marked dirty and the owner's held objects update theirs.
    virtual void UpdateRoom() = 0;
    virtual uint8_t IsOutside() = 0;                       // 112: +0x85, in no room (UpdateRoom)
    virtual uint8_t GetOutsideSupport() = 0;                       // 113
    // 114 (0x25f290): the shadow and the effects extension shown, +0x7f set, the held objects shown.
    virtual void Show() = 0;
    // 115 (0x25f3e0): the held objects hidden, the effects extension and the shadow hidden, +0x7f cleared.
    virtual void Hide() = 0;
    virtual void SetAllOptionsShown(uint8_t value) = 0;             // 116
    virtual void InvalidateLastDetailFrame() = 0;                  // 117: +0xfc = -1
    virtual void FollowWithCamera() = 0; // 118 (0x259c70): the Sims 1 style camera follows the object
    // 119 (0x25d7d0): the hideable nodes' flag 0xe set to hidden; +0x115 = hidden, mShownFlags = 0, +0x116 = pinned.
    virtual void SetTreeHidden(uint32_t hidden, uint32_t pinned) = 0;
    virtual ifaces::cTSObject *GetOwner() = 0;             // 120: the simulator object (+0x88), uncounted
    virtual float GetWorldHeading() = 0;                     // 121: atan2(-x, y) of the world-rotated y axis (heading about z)
    virtual ifaces::cTSObject *NearestPart(const float *point) = 0; // 122 (0x25a2a0): the owner or its nearest part
    virtual bool HasName() = 0;                            // 123
    virtual const char *GetName() = 0;                     // 124: null unless HasName
    virtual uint8_t FindResourceNode(void **out) = 0; // 125 (0x25c730): the "<name>_cres" resource node
    virtual float GetFade() = 0;                           // 126: +0xf8 (ResetState sets 1)
    virtual bool GetFlagBit0() = 0;                        // 127: bit 0 of +0x110
    virtual bool TestOption(uint32_t index) = 0;           // 128: option bit `index` (< 9, else out_of_range)
    virtual cIShadow *GetShadow() = 0;                     // 129: +0x8c, uncounted
    virtual bool IsShadowEnabled() = 0;                    // 130: the shadow's IsEnabled, false without one
    virtual uint8_t GetAllOptionsShown() = 0;                       // 131
    virtual bool HasHolderId() = 0;                         // 132: GetHolderId() != 0
    virtual int32_t GetDrawMode() = 0;                     // 133: +0xe8 (SetDrawMode's)
    // 134: +0x117, in the material tree (SetUnidentified117's). cLightingManager::UpdateObjectStrength, its one reader,
    // refreshes the lit objects and lengthens the fade for it.
    virtual uint8_t GetUnidentified117() = 0;
};

// The templates' Iface: cIObject reached only as a virtual base.
class cIObjectV : public virtual cIObject {
public:
    using VirtualFace = cIObject; // the face its objects answer with (gz/cAbstractBehaviorTypeMT.h, behavior_mt::FaceOf)
};

// ---- cObject's own primary virtuals (lane 261125l) ----
//
// cObject's primary table (+0) holds the deleting destructor and twelve virtuals of its own (the derived classes
// cAnimatable, cLocomotable, cPerson override some). The class (sg/cObjectClass.h) declares the same twelve in this
// order; this interface is how the bodies and the derived classes' code call them through the primary vfptr.
class cObjectOwnVirtuals {
public:
    virtual void *DeletingDestructor(uint32_t flags) = 0;      // 0: 0x257f30
    virtual void ApplyTranslationAttributes() = 0;            // 1: 0x258690, owner attributes 0x6c-0x6e (hundredths)
    virtual void ApplyRotationAttribute() = 0;                // 2: 0x258770, owner attribute 0x6f (degrees about z)
    // 3 (0x25dd70) / 4 (0x264930, also cIObject slot 100): the object's state from / to a persist record's stream (the
    // aggregate's LoadFromFileRef / SaveToFileRef pass them one): false for another kind or an unknown version
    // (sg/cObjectStream.h).
    virtual uint8_t ReadFromStream(ifaces::cIGZIStream *stream) = 0;
    virtual uint8_t WriteToStream(ifaces::cIGZOStream *stream) = 0; // always true
    // 5 (0x263100): whether the object casts a shadow (shapes under it, not "nullModel"), its render layers by kind,
    // its lights and design-mode materials, and its vertical extent handed to the owner (sg/cObjectShadowSetup.h).
    virtual void SetupShadowAndLayers(uint8_t wasUnloaded) = 0;
    // 6-8: the primitives ChangeOutfit (0x79), ChangeLight (0x6f) and RayTrace (0x78) as RunPrimitive hands them on
    // (`elem` the tree stack element, `operand` the node's parameter bytes); their answer is the primitive's result
    // (sg/cObjectPrimitives.h).
    virtual int32_t ChangeOutfit(void *elem, const uint8_t *operand) = 0; // 0x267c50
    virtual int32_t ChangeLight(void *elem, const uint8_t *operand) = 0;  // 0x267990
    virtual int32_t RayTrace(void *elem, const uint8_t *operand) = 0;     // 0x268b70
    // 9 (0x258300): the object's wall segments put into the world at the position and facing: wall cutouts (flags
    // `cutoutFlags`) and fences taken down where they meet (`fenceArg` is handed on unread). 10 (0x264350): taken out
    // again (fences put back, cutouts cleared with `cutoutFlags`). SyncKind8Footprint passes (pos, &facing, 0, 1) and
    // (mPlacedPosition, &mPlacedFacing, 1); cObjectPlacement (position, facing, 1, 0) and (..., 0); cObjectSlots
    // (a, b, 0, 0). sg/cObjectFootprint.h.
    virtual void PlaceFootprint(const float *position, const int32_t *facing, uint32_t fenceArg, uint32_t cutoutFlags) = 0;
    virtual void UnplaceFootprint(const float *position, const int32_t *facing, uint32_t cutoutFlags) = 0;
    // 11 (0x266cd0): a floor or a room level above the owner's position, below `levelLimit` (sg/cObjectShadowSetup.h).
    virtual uint8_t HasCeilingAbove(uint8_t enable, int32_t levelLimit) = 0;
    // 12 (0x264690): the sky sample key of the room level a kind-2 owner's linked object stands at.
    virtual uint8_t GetSkySampleKey(int32_t *out) = 0;
};

// ---- cObject's data (+0x7c..+0x137; lane 261126ab declares the class itself, sg/cObjectClass.h) ----
//
// The data is two parts so that destruction runs in the original's order with no code of its own: the game's
// destructor 0x257b30 takes the members down in reverse order (the cutout map +0x100, the segment names +0xc8, the
// segments +0xbc, the model name +0x9c), then releases +0x90, +0x8c and +0x88 (counted references, in the original
// most likely smart-pointer members). cObjectLinks holds the first 0x20 bytes and releases the three in its destructor;
// cObjectData derives from it and holds the rest as members with destructors of their own, so the members go first.
// The constructors set every member as the game's constructor 0x2571d0 does (only +0x134 is left as it was).

// +0x7c..+0x9b: the flags, the counted owner / shadow / held object and the two attribute copies.
struct cObjectLinks {
    bool mHasName = false;        // +0x7c
    uint8_t mCastsShadow = 0;     // +0x7d: an ordinary object may have a shadow (ShadowMode)
    uint8_t mLoaded = 0;          // +0x7e: the load step ran (LoadOnce)
    uint8_t mShown = 0;           // +0x7f: Show / Hide
    uint8_t mSegmentsBuilt = 0;   // +0x80: the wall segments were built (PlaceFootprint)
    uint8_t mFootprintLifted = 0; // +0x81: UnplaceFootprint sets it, PlaceFootprint clears it
    uint8_t mAllOptionsShown = 1;          // +0x82
    uint8_t mFullyShown = 1;          // +0x83: Show turns the effects extension's vf10 off when set
    uint8_t mNeedsRefresh = 0;    // +0x84: Update calls Refresh (slot 82) and clears it instead of UpdateTransform
    uint8_t mOutside = 1;         // +0x85: in no room (UpdateRoom)
    uint8_t mOutsideSupport = 1;          // +0x86: the world's outside support at the object's tile (UpdateRoom)
    uint8_t mDirty = 0;           // +0x87: set when SetHolderId or UpdateRoom changes something
    ifaces::cTSObject *mOwner = nullptr; // +0x88: counted
    cIShadow *mShadow = nullptr;         // +0x8c: made by CreateShadow (counted)
    cIObject *mHeld90 = nullptr; // +0x90: counted (released through its aggregate by Detach and the destructor)
    // +0x94 / +0x98: copies RunPrimitive refreshes when an Expression primitive's operand names them: the owner's (or
    // stack object's) attribute 0, and its person data 0x51, each sign-extended.
    int32_t mAttribute0 = 0;   // +0x94
    int32_t mPersonData51 = 0; // +0x98

    cObjectLinks() = default;
    cObjectLinks(const cObjectLinks &) = delete;
    cObjectLinks &operator=(const cObjectLinks &) = delete;
    // The held object (through its aggregate, as a cIObject's Release resolves), the shadow, then the owner (slot 2).
    ~cObjectLinks();
};

// +0xc8: the names of the wall segments (a vector of cRZString), emptied (Tidy) when the object is destroyed.
struct cObjectSegmentNames : cRZStringVector {
    cObjectSegmentNames() : cRZStringVector{} {}
    cObjectSegmentNames(const cObjectSegmentNames &) = delete;
    cObjectSegmentNames &operator=(const cObjectSegmentNames &) = delete;
    ~cObjectSegmentNames() { Tidy(); }
};

struct cObjectData : cObjectLinks {
    // +0x9c: the model name (LoadModel), a cRZString (its vtable at +0x9c, the text at +0xa0, its count at +0xb8), read
    // as text only when mHasName. The game's destructor stores the vtable again before freeing the text (cRZString's
    // destructor, inlined): the member's destructor is that.
    cRZString mName;
    // +0xbc: the object's wall segments, each a rect (two float triples, the levels raw integer bits) relative to the
    // owner's position and facing (AnySegmentOutside 0x25d920 counts them as 24-byte records); +0xc8 their names.
    // Detach empties both.
    struct Segment {
        float rect[6];
    };
    std::vector<Segment> mSegments;    // +0xbc
    cObjectSegmentNames mSegmentNames; // +0xc8
    // +0xd4, +0xe0: where the object's footprint was last put (Unplace resets them to (-1, -1, 0) and facing 2).
    float mPlacedPosition[3] = {-1.0f, -1.0f, 0.0f};
    int32_t mPlacedFacing = 2;
    // +0xe4: SetColor's (a, r, g, b bytes high to low). The game's constructor reads it from a .data cell (0xff82ec,
    // 0xffffffff in the image) that nothing writes: a constant.
    uint32_t mColor = 0xffffffffu;
    int32_t mDrawMode = 0;                         // +0xe8: SetDrawMode's (sg/cObjectModel.h)
    uint8_t mColourEC[4] = {0xff, 0xff, 0xff, 0xff}; // +0xec: the colour as cObjectBones keeps it (b, g, r, a)
    int32_t mAttribute47 = 0;                      // +0xf0
    uint16_t mShownFlags = 0;                      // +0xf4: cached visibility/hidden bits from owner attribute kAttrShown (cleared by SetTreeHidden)
    uint8_t mPadding[2];                           // +0xf6: padding (the game's constructor leaves it unwritten)
    float mFade = 1.0f;                            // +0xf8: cIObject slot 126 (GetFade); ResetState sets 1
    // The detail frame the shown bones were last brought up to date for (cObjectBones); -1 forces it, slot 90 zeroes it.
    int32_t mLastDetailFrame = -1;                        // +0xfc
    // +0x100: the cutout of each subset (lowercased subset name to cutout texture name; ApplySubsetCutout).
    std::map<nTSWorld::cMapString, nTSWorld::cMapString, nTSWorld::cRZStringLessThanNoCase> mCutouts;
    uint16_t mHolderId = 0;     // +0x108
    int16_t mShadowType = 1;   // +0x10a: the owner's attribute 0x44 (CreateShadow)
    std::bitset<9> mOptions{0x1ff}; // +0x10c: every option on
    uint32_t mFlags = 0;            // +0x110: bit 0 (GetFlagBit0), bit 4
    uint8_t mSeasonShown = 0;  // +0x114: an outdoor season view shows it (UpdateShownBones)
    uint8_t mTreeHidden = 0;   // +0x115: SetTreeHidden's `hidden`
    uint8_t mTreePinned = 0;   // +0x116: SetTreeHidden's `pinned`
    // The object is running its material tree: cTSObject raises it (slot 107, 0x265970) around function table entry 0x36.
    uint8_t mUnidentified117 = 0;      // +0x117
    // +0x118: a person's world transform (its root bone's) when UpdateTransform last refreshed the shadow for it
    // (the game's constructor zeroes the rotation and translation and sets the scale 1).
    nGZSceneGraph::cRigidTransform mTransform;
    // +0x134: the object is drawn weather lit ("WeatherLight" instead of the plain groups, SetDrawMode); LoadModel
    // clears it. The game's constructor leaves it as the allocation had it.
    uint8_t mWeatherLit;

    cObjectData();
};

// The bytes before the data: the bounded node's part and the three side faces (+0..+0x7b), as the bodies reach them.
struct cObjectHeader {
    uint8_t mHeader[0x7c]; // +0 primary vfptr, +4 vbptr {-4, aggregate, cIObject}, +8 persist face, Impl, side faces

    // A virtual-base face through the object's vbptr at +4 (1: aggregate, 2: cIObject, 3: cIAnimatable, 4: cILocomotable).
    template <typename T> T *FaceAt(int index)
    {
        uint8_t *const vbptr = mHeader + 4;
        const int32_t *table = nullptr;
        std::memcpy(&table, vbptr, sizeof(table));
        return reinterpret_cast<T *>(vbptr + table[index]);
    }
};

// A cObject as its bodies reach it (object offsets). The cIObject bodies take `this` = the object + 0x144 (the derived
// classes' vtordisp thunks bring it there) and reach the members at fixed offsets from it; the object's virtual calls
// go through its vbptr, which places the real cIObject face (in a derived class not at +0x144). An overlay only: it is
// never constructed (the class is nTSSG::cObject, sg/cObjectClass.h, whose data part is cObjectData at the same offset).
struct cObjectMembers : cObjectHeader, cObjectData {
    static constexpr uint32_t kObjectFace = 0x144; // `this` of the cIObject bodies

    static cObjectMembers *FromFace(void *face)
    {
        return reinterpret_cast<cObjectMembers *>(static_cast<uint8_t *>(face) - kObjectFace);
    }
    cObjectOwnVirtuals *Primary() { return reinterpret_cast<cObjectOwnVirtuals *>(this); }
    // The object's cIObject face, through its vbptr.
    cIObject *Face() { return FaceAt<cIObject>(2); }
    // The object's aggregate face, through its vbptr.
    cIEdithObjectAggregate *Aggregate() { return FaceAt<cIEdithObjectAggregate>(1); }
};
static_assert(sizeof(cObjectLinks) == 0x20 && sizeof(cObjectData) == 0xbc && sizeof(cObjectHeader) == 0x7c);
static_assert(offsetof(cObjectMembers, mHasName) == 0x7c && offsetof(cObjectMembers, mAllOptionsShown) == 0x82);
static_assert(offsetof(cObjectMembers, mOwner) == 0x88 && offsetof(cObjectMembers, mName.mString) == 0xa0);
static_assert(offsetof(cObjectMembers, mLoaded) == 0x7e && offsetof(cObjectMembers, mOutside) == 0x85);
static_assert(offsetof(cObjectMembers, mShadow) == 0x8c && offsetof(cObjectMembers, mShadowType) == 0x10a);
static_assert(offsetof(cObjectMembers, mAttribute47) == 0xf0 && offsetof(cObjectMembers, mShownFlags) == 0xf4 &&
              offsetof(cObjectMembers, mLastDetailFrame) == 0xfc);
static_assert(offsetof(cObjectMembers, mHolderId) == 0x108 && offsetof(cObjectMembers, mOptions) == 0x10c);
static_assert(offsetof(cObjectMembers, mFlags) == 0x110 && offsetof(cObjectMembers, mUnidentified117) == 0x117);
static_assert(offsetof(cObjectMembers, mTransform) == 0x118 && offsetof(cObjectMembers, mWeatherLit) == 0x134);
static_assert(offsetof(cObjectMembers, mColor) == 0xe4 && offsetof(cObjectMembers, mDrawMode) == 0xe8);
static_assert(offsetof(cObjectMembers, mCutouts) == 0x100 && offsetof(cObjectMembers, mFade) == 0xf8);
static_assert(offsetof(cObjectMembers, mHeld90) == 0x90 && offsetof(cObjectMembers, mName) == 0x9c);
static_assert(offsetof(cObjectMembers, mSegments) == 0xbc && offsetof(cObjectMembers, mSegmentNames) == 0xc8);
static_assert(offsetof(cObjectMembers, mPlacedPosition) == 0xd4 && offsetof(cObjectMembers, mPlacedFacing) == 0xe0);
static_assert(offsetof(cObjectMembers, mSegmentsBuilt) == 0x80 && offsetof(cObjectMembers, mSeasonShown) == 0x114);

// ---- cObject's side faces (lane 261125k, cObject G2; bodies: sg/cObjectFaces.h) ----
// The three interfaces cObject derives from after the bounded node, each with cIGZUnknown's three slots first (the
// object's adjustor thunks). Slots not yet written keep placeholders.

// +0x70, vtable 0xdb047c.
class cIPlaceable : public cIGZUnknown {
public:
    // 3 (0x25fa20): the object turned to `facing` (its rotation set from the facing's notch, relative to its parent),
    // its footprint put back at that facing when the owner's placement test allows it (bodies: sg/cObjectPlacement.h).
    virtual void SetFacing(const int32_t *facing, uint32_t unused) = 0;
    // 4 (0x261070): the object moved to the world point `point` (its height added, unless the owner keeps its own).
    virtual void MoveTo(const float *point, float height, uint32_t unused) = 0;
    // 5 (0x25fc20): the object put into the container's slot `slot` (hung under the slot's node).
    virtual void PutInContainerSlot(ifaces::cTSObject *container, int32_t slot, uint32_t unused) = 0;
    // 6 (0x260bc0): the object's footprint taken out and the object taken off its parent, hidden.
    virtual void Unplace() = 0;
    // UNKNOWN: placeable face slot 7: the shared empty body 0x140fe0; no caller known.
    virtual void UnidentifiedPlaceableSlot7() = 0; // shared 0x140fe0
};

// +0x74, vtable 0xdb04a0: where the object and its named nodes are.
class cISpatialDataSource : public cIGZUnknown {
public:
    // 3 (0x25b700): the facing of the object's world rotation (its z angle as a notch, FacingToNotchOffset of
    // AngleToNotch); always true.
    virtual bool GetFacing(int32_t *out) = 0;
    // 4 (0x267200): the position of the named node in the object's frame, moved `offset` back along the node's own y
    // axis; the origin when the object has no such node.
    struct cPosition {
        float x, y, z;
    };
    virtual cPosition GetNodePosition(const char *name, float offset) = 0;
    // 5 (0x267130): the facing of the named node relative to the object (FacingToNotch of AngleToFacing of its z
    // angle); FacingToNotchOffset(0) when the object has no such node.
    virtual int32_t GetNodeFacing(const char *name) = 0;
    // 6 (0x25b950): the object's footprint rectangles for the tile (x, y) into `out` (cleared first), from the
    // object's "footprint" data list: the list named after `listId` (decimal; 0: none asked), else the list item with
    // the smallest name. With `allCells`, every "(cx,cy)" byte-array cell of it, offset by (cx - x, cy - y); else the
    // cell named "(x,y)". Without a footprint list (or a list item): false with `noFallback`, else one rectangle, the
    // object's shape bounds less (x, y), clamped to the tile's +-0.5 square unless `allCells`. False also when the
    // named list is missing.
    virtual bool GetFootprint(int32_t listId, int32_t x, int32_t y, FootprintCache *out, bool noFallback,
                              bool allCells) = 0;
    // 7 (0x259350): whether the object has a "post_trans" node (FindNodeByNameConst, no skip flag).
    virtual bool HasPostTransform() = 0;
    // 8 (shared 0x18a7a0: false; cPerson's 0x28fb00): the position of the object's "head_grip" node in the world.
    virtual uint8_t GetHeadGrip(float *position) = 0;
};

// +0x78, vtable 0xdb04c8: the light at the object, as the scene graph's lighting manager reports it.
class cIIlluminationDataSource : public cIGZUnknown {
public:
    virtual float GetLuminance(uint32_t key) = 0;         // 3 (0x25d600): cLightingManager::Luminance(key)
    virtual float GetSampleLuminance(int16_t index) = 0;  // 4 (0x259a70): cLightingManager::SampleLuminance(index)
};

// The side-face offsets in cObject, and the helper bringing a side face back to the object base (callers reach the
// cIObject face through cObjectMembers::Face()).
namespace object_faces {
constexpr uint32_t kPlaceableFace = 0x70;
constexpr uint32_t kSpatialFace = 0x74;
constexpr uint32_t kIlluminationFace = 0x78;

inline void *ObjectOf(void *face, uint32_t offset) { return static_cast<uint8_t *>(face) - offset; }
} // namespace object_faces

} // namespace nTSSG
