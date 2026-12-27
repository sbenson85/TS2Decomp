#pragma once
// nTSSG::cObject (lane 261126ab): the scene graph's side of a simulator object, the node every placed object, sim and
// pet hangs its model under (class 0xfa1c39f7 of the TSSG COM director; the derived classes cAnimatable, cLocomotable
// and cPerson add animation and movement). Interfaces, own virtuals and data: sg/cObject.h.
//
//   class cObject : public cBoundedNodeT<cIObjectV, cBoundedNodeImpl>,       +0 (persist face +0xc, Impl +0x10)
//                   public nTSSim::cIPlaceable,                              +0x70
//                   public nTSSim::cISpatialDataSource,                      +0x74
//                   public nTSSim::cIIlluminationDataSource,                 +0x78
//                   cObject's data                                           +0x7c..+0x137
//   then the virtual bases, each after a vtordisp: the aggregate +0x13c, cIObject +0x144 (its vbptr +0x148); 0x14c.
//
// The game's RTTI names the three side interfaces in nTSSim; ours are declared in nTSSG (sg/cObject.h). Our compiler
// gives the game's layout from this declaration (static_asserts in the .cpp, tests/sg_object_class.cpp checks the faces).
// The constructor 0x2571d0, the destructors 0x257b30 / 0x257f30 and the creator 0x25c6b0 are hooked to ours, so every
// cObject the game makes is ours with our vtables; the derived classes (still the game's) construct and destroy their
// cObject part through the same hooks and keep their own vtables, which reach the game's bodies (hooked to the same
// Bodies functions ours call).
//
// Depth (lane 261126ab, the brief's fallback): the class, its vtables and its construction are ours; the bodies stay
// where the earlier lanes wrote them (the sg/cObject*.h Bodies groups, each taking `this` as the game hands it: the
// object, a side face, the aggregate +0x13c or the cIObject face +0x144) and the overrides below hand them the pointer
// they expect. Turning the Bodies into members (and cObjectMembers into this class) is the remaining conversion,
// listed in docs/subsystems/scenegraph.md (cObject, the Lane plan).
#include "sg/cObject.h"
#include "sg/cObjectTemplates.h"

#include <cstddef>
#include <cstdint>

namespace nTSSG {

class cObject : public object_templates::BoundedNode,
                public cIPlaceable,
                public cISpatialDataSource,
                public cIIlluminationDataSource,
                public cObjectData {
public:
    static constexpr uint32_t kClassId = 0xfa1c39f7; // the director's class id; QueryInterface answers it with +0
    static constexpr size_t kSize = 0x14c;
    static constexpr uint32_t kAggregateFace = 0x13c; // the aggregate in a cObject (the vbtable's second entry)
    static constexpr uint32_t kObjectFace = 0x144;    // cIObject in a cObject (the vbtable's third entry)

    // 0x2571d0 (ret 4: the most-derived flag): the bounded node's part (flags 0xf on, 0xb off) and every member as
    // cObjectData's initialisers have them.
    cObject();
    // 0x257b30: the members in reverse order, the counted links (cObjectLinks), then the bounded node's part.
    ~cObject() override;

    // 0x25c6b0 (cdecl, the director's factory): a new object, uncounted, as its cIObject face.
    static cIObject *__cdecl Create();

    // ---- primary table (+0), slots 1-12 (the order of cObjectOwnVirtuals) ----
    virtual void ApplyTranslationAttributes();                                   // 1 0x258690
    virtual void ApplyRotationAttribute();                                       // 2 0x258770
    virtual uint8_t ReadFromStream(ifaces::cIGZIStream *stream);                 // 3 0x25dd70
    virtual uint8_t WriteToStream(ifaces::cIGZOStream *stream);                  // 4 0x264930 (always true)
    virtual void SetupShadowAndLayers(uint8_t wasUnloaded);                      // 5 0x263100
    virtual int32_t ChangeOutfit(void *elem, const uint8_t *operand);            // 6 0x267c50
    virtual int32_t ChangeLight(void *elem, const uint8_t *operand);             // 7 0x267990
    virtual int32_t RayTrace(void *elem, const uint8_t *operand);                // 8 0x268b70
    virtual void PlaceFootprint(const float *position, const int32_t *facing, uint32_t fenceArg,
                                uint32_t cutoutFlags);                           // 9 0x258300
    virtual void UnplaceFootprint(const float *position, const int32_t *facing, uint32_t cutoutFlags); // 10 0x264350
    virtual uint8_t HasCeilingAbove(uint8_t enable, int32_t levelLimit);         // 11 0x266cd0
    virtual uint8_t GetSkySampleKey(int32_t *out);                               // 12 0x264690

    // ---- cIGZUnknown, the one final overrider of every face's ----
    // 0x2639b0 (`this` = the persist face): the three side faces, the aggregate, cIObject and the object itself (its
    // class id) by their interface ids, counted through the aggregate; the rest the bounded node's; false for a null
    // `out`.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override;  // shared 0x2582e0: the bounded node's count
    uint32_t Release() override; // 0x264290 -> 0x264260: the bounded node's (the last one deletes)

    // ---- persist face (+0xc) ----
    void Read(ifaces::cIGZPersistReader *reader) override;   // 3 (shared 0x300a0): nothing
    cPersistTypeInfo GetTypeInfo() override;                 // 4 (0x269c30): the bounded node's
    void Write(ifaces::cIGZPersistWriter *writer) override;  // 5 (0x26b810, a jmp): the bounded node's

    // ---- cIPlaceable (+0x70), sg/cObjectPlacement.h ----
    void SetFacing(const int32_t *facing, uint32_t unused) override;
    void MoveTo(const float *point, float height, uint32_t unused) override;
    void PutInContainerSlot(ifaces::cTSObject *container, int32_t slot, uint32_t unused) override;
    void Unplace() override;
    void UnidentifiedPlaceableSlot7() override; // shared 0x140fe0: nothing

    // ---- cISpatialDataSource (+0x74), sg/cObjectFaces.h ----
    bool GetFacing(int32_t *out) override;
    cPosition GetNodePosition(const char *name, float offset) override;
    int32_t GetNodeFacing(const char *name) override;
    bool GetFootprint(int32_t listId, int32_t x, int32_t y, FootprintCache *out, bool noFallback,
                      bool allCells) override;
    bool HasPostTransform() override;
    uint8_t GetHeadGrip(float *) override; // shared 0x18a7a0: false

    // ---- cIIlluminationDataSource (+0x78), sg/cObjectFaces.h ----
    float GetLuminance(uint32_t key) override;
    float GetSampleLuminance(int16_t index) override;

    // ---- cIEdithObjectAggregate (+0x13c), sg/cObjectPlacement.h and the primitives / messages groups ----
    void SetEdithObject(cIGZUnknown *object) override;
    uint8_t QueryEdithObject(uint32_t iid, void **out) override;
    void SetOwnerFlags() override;
    void Detach() override;
    uint8_t ObjectRemoved(uint32_t unused) override; // shared 0x18a7a0: false
    uint8_t PlaceAndApply(uint32_t unused) override;
    void EnsureLoaded() override;
    void UnidentifiedAggregateSlot10() override; // shared 0x140fe0: nothing
    void LoadOrQueueModel() override;
    void Activate(uint32_t unused) override;
    void UnidentifiedAggregateSlot13() override;                // shared 0x140fe0: nothing
    void UpdateRequests(uint32_t unused) override; // shared 0x300a0: nothing
    uint8_t RunPrimitive(void *elem, void *node, int32_t *result) override;
    void AfterPrimitive(void *elem, void *node) override;
    void UnidentifiedAggregateSlot17() override; // shared 0x140fe0: nothing
    uint8_t LoadFromFileRef(cITSObjectFileRef *fileRef) override;
    uint8_t SaveToFileRef(cITSObjectFileRef *fileRef) override;

    // ---- cIObject (+0x144): the bounded node's slots cObject overrides ----
    // 15 (0x25a180): a plain cTransformNode copy of the node part (sg/cObjectSkins.h).
    void Clone(uint32_t mode, uint32_t iid, void **out, nGZSceneGraph::cINodeCloneContext *context) override;
    bool IsKindOf(uint32_t iid) override; // 25 (0x2673d0)
    // 30 (0x267800) / 50 (0x2678d0): the traversal's object visitor visits the object. The game's bodies leave eax
    // as their last call did; ours answer 0 (nothing reads the answer: the traversals call Accept for its effect).
    uint32_t Accept(nGZSceneGraph::cICompositionTreeTraversal *traversal) override;
    uint32_t AcceptReadOnly(nGZSceneGraph::cICompositionTreeTraversal *traversal) override;
    // 43 / 44 / 51 (0x259bf0 / 0x259bc0 / 0x258c30): the node family's iterator builders.
    void *MakeIterator43(void *out, uint32_t a, const void *filter) override;
    void *MakeIterator44(void *out, uint32_t a, const void *filter) override;
    void *MakeIterator51(void *out, uint32_t a) override;

    // ---- cIObject's own slots (77-134); what each does: sg/cObject.h ----
    void ResetOptions() override;                                              // 77
    uint8_t LoadModel(const char *name, uint8_t reload) override;              // 78
    uint8_t AttachModelResource(const char *name) override;                    // 79
    void DetachModelResource(const char *name) override;                       // 80
    void Unload() override;                                                    // 81
    void Refresh() override;                                                   // 82
    void UpdateLayerTags() override;                                           // 83
    void SyncPlacement(uint8_t apply) override;                                // 84
    void ResetRootTransform() override;                                        // 85
    int32_t OnEvent(uint32_t kind, const char *event) override;                // 86 (shared 0x6c6a0): 0
    void OnPostEvent(const char *event) override;                              // 87 (shared 0x300a0): nothing
    void ShiftTimes(uint32_t value) override;                                // 88 (shared 0x300a0): nothing
    void Update() override;                                                    // 89
    void ZeroLastDetailFrame() override;                                               // 90
    nGZSceneGraph::cITransformNode *FindNamedNode(const char *name) override;  // 91
    void CallPrimary9(const float *position, const uint32_t *facingNotch) override; // 92
    void SetColor(uint32_t argb) override;                                     // 93
    void SetDrawMode(int32_t mode) override;                                   // 94
    int32_t LoadAttribute47() override;                                        // 95
    void SetOption(uint32_t index, uint8_t on) override;                       // 96
    void ResetState(bool flagBit0) override;                                   // 97
    void SettleOnGround() override;                                            // 98
    uint8_t RaiseToTerrain() override;                                         // 99
    uint8_t WriteState(ifaces::cIGZOStream *stream) override;                  // 100 (adjustor 0x263040): WriteToStream
    uint8_t ReadState(ifaces::cIGZIStream *stream, uint32_t unused) override;  // 101 (0x263020): ReadFromStream
    void AddSkinTextureKeys(void *sink) override;                              // 102
    void ApplySkinMaterial(nGZSceneGraph::cISkinExtension *extension, const char *material, const char *subset,
                           uint8_t force) override;                            // 103
    void ForEachSkinExtension(const char *material, const char *subset, uint32_t force) override;    // 104
    const char *SubsetMaterialName(const char *subset) override;               // 105
    void ApplySubsetCutout(const char *subset, const char *material, const char *cutout) override; // 106
    void SetUnidentified117(uint8_t value) override;                                   // 107
    uint16_t GetHolderId() override;                                            // 108
    void SetHolderId(uint32_t value) override;                                  // 109
    void ClearHolderId() override;                                              // 110
    void UpdateRoom() override;                                                // 111
    uint8_t IsOutside() override;                                              // 112
    uint8_t GetOutsideSupport() override;                                              // 113
    void Show() override;                                                      // 114
    void Hide() override;                                                      // 115
    void SetAllOptionsShown(uint8_t value) override;                                    // 116
    void InvalidateLastDetailFrame() override;                                         // 117
    void FollowWithCamera() override;                                          // 118
    void SetTreeHidden(uint32_t hidden, uint32_t pinned) override;             // 119
    ifaces::cTSObject *GetOwner() override;                                    // 120
    float GetWorldHeading() override;                                          // 121
    ifaces::cTSObject *NearestPart(const float *point) override;               // 122
    bool HasName() override;                                                   // 123
    const char *GetName() override;                                            // 124
    uint8_t FindResourceNode(void **out) override;                             // 125
    float GetFade() override;                                                  // 126 (0x25b7e0, folded): mFade
    bool GetFlagBit0() override;                                               // 127
    bool TestOption(uint32_t index) override;                                  // 128
    cIShadow *GetShadow() override;                                            // 129
    bool IsShadowEnabled() override;                                           // 130
    uint8_t GetAllOptionsShown() override;                                              // 131
    bool HasHolderId() override;                                                // 132
    int32_t GetDrawMode() override;                                            // 133 (0x25f0b0, folded): mDrawMode
    uint8_t GetUnidentified117() override;                                             // 134 (0x25dd60, 4 bytes): mUnidentified117

private:
    // The pointers the Bodies groups take as `this`.
    void *ObjectFacePtr() { return reinterpret_cast<uint8_t *>(this) + kObjectFace; }
    void *AggregatePtr() { return reinterpret_cast<uint8_t *>(this) + kAggregateFace; }
    void *PlaceablePtr() { return static_cast<cIPlaceable *>(this); }
    void *SpatialPtr() { return static_cast<cISpatialDataSource *>(this); }
    void *IlluminationPtr() { return static_cast<cIIlluminationDataSource *>(this); }
    void *NodePtr() { return reinterpret_cast<uint8_t *>(this) + object_templates::kNodeFace; } // Clone's `this`
};

// The hooks' entry points for the bodies a compiler places differently (thiscall as __fastcall: `self` in ecx).
struct cObjectAdapters {
    // 0x257f30 (ret 4): the destructor, then the storage freed when flags bit 0 is set; returns self.
    static cObject *__fastcall DeletingDestructor(cObject *self, void *, uint32_t flags);
    // 0x2639b0 (ret 8; `this` = the persist face +0xc).
    static bool __fastcall QueryInterface(void *persist, void *, uint32_t iid, void **out);
    // 0x269c30 (ret 4; `this` = the persist face): *out = the bounded node's type info; returns out.
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *persist, void *, cPersistTypeInfo *out);
    // 0x263020 (ret 8; `this` = the cIObject face +0x144): the primary's ReadFromStream.
    static uint8_t __fastcall ReadState(void *face, void *, ifaces::cIGZIStream *stream, uint32_t unused);
};

} // namespace nTSSG

// The constructor and destructor as our compiler emits them (thiscall; the constructor takes the most-derived flag
// and returns `this`, ret 4, as the game's does). The /alternatename names are in cObjectClass.cpp.
extern "C" const uint8_t cObject_Constructor;
extern "C" const uint8_t cObject_Destructor;
extern "C" const int cObject_Anchor;
#pragma comment(linker, "/include:_cObject_Anchor")
