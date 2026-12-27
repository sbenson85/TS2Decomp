#pragma once
#include "ts/cTSObject.h"

#include <cstddef>
#include <cstdint>

class cEdithMTObject;

// cIEdithMTObject (interface id 0x5a6216f6, vtable 0xdd3e28, 21 slots): the face a part of a multi-tile object shows
// its group. The parts form a chain that starts at the lead part; a face answers for its own part.
class cIEdithMTObject : public cIGZSerializable {
public:
    virtual cIEdithMTObject *GetHost() = 0;     // slot 6: the lead part's face (its own on the lead)
    virtual cIEdithMTObject *GetNextHost() = 0; // slot 7: the next part's face, or null
    // Slots 8 / 9: the part's tile in the object's layout, and the same turned by the lead's facing.
    virtual void GetTilePosition(int32_t *y, int32_t *x, int32_t *level) = 0; // eax-ignored: out parameters only
    virtual void GetAltTilePosition(int32_t *y, int32_t *x, int32_t *level) = 0; // eax-ignored: out parameters only
    virtual int32_t GetAltLevel() = 0;       // slot 10
    virtual cITSObject *GetMainObject() = 0; // slot 11: the object behind the face
    virtual cEdithMTObject *GetPart() = 0;   // slot 12: the same object by its class
    // Slot 13: sets data word `index` on every part (both arguments' low words).
    virtual void SetAttributeOnParts(uint32_t index, uint32_t value) = 0;
    virtual void UpdateAltTilePositions() = 0; // slot 14: each part's turned position, from the lead's facing
    virtual bool HasAdjacencyTree() = 0;       // slot 15: the object has entry tree 8 (run when its neighbours change)
    virtual void AttachToNeighbours() = 0;     // slot 16: refreshes adjacency after the object is moved
    virtual void LeaveGroupAndRefreshAdjacency() = 0; // slot 17
    // Slot 18: makes `lead` this part's lead; a part other than the lead is also linked into the chain, at the end
    // (`append`) or behind the lead.
    virtual void JoinGroup(cIEdithMTObject *lead, bool append) = 0;
    virtual void SetTilePosition(int32_t y, int32_t x, int32_t level) = 0;    // slot 19
    virtual void SetAltTilePosition(int32_t y, int32_t x, int32_t level) = 0; // slot 20
};

// A part of a multi-tile object (0x314 bytes, primary vtable 0xdd3754): a cTSObject with the cIEdithMTObject face at
// +0x2f0. The primary vtable has four slots past cITSObject's (359..362): the lead and next-part setters, a flags
// setter over the chain and the group's centre.
class cEdithMTObject : public cTSObject, public cIEdithMTObject {
public:
    static constexpr uint32_t kIidEdithMTObjectFace = 0x5a6216f6;
    static constexpr uint32_t kIidEdithMTObject = 0xfa623054;

    // Original vtable RVAs for the five faces (+0, +4, +8, +0x74, +0x2f0); compiler emits our vtables.
    static constexpr uint32_t kVTablePrimary = 0xdd3754;
    static constexpr uint32_t kVTableTreeSim = 0xdd3d04;
    static constexpr uint32_t kVTableUnknown = 0xdd3dd0;
    static constexpr uint32_t kVTableEdith = 0xdd3dec;
    static constexpr uint32_t kVTableFace = 0xdd3e28;

    cEdithMTObject() = default;
    // 0x546be0 (ret 0xc), src/ts/cEdithMTObjectSlice2.cpp: a cTSObject that joins `lead`'s group at the end of its
    // chain (null: a lead of its own).
    cEdithMTObject(cITSObjectSelector *selector, ObjectRegistry *registry, cIEdithMTObject *lead);
    // Nothing of its own to release; the deleting destructor is 0x546cc0 (and the this - 8 thunk at 0x546caf).
    ~cEdithMTObject() override = default;

    // ---- src/simantics/cEdithMTObject.cpp ----

    // Slot 0, 0x548830 (ret 8): answers cIEdithMTObject (+0x2f0), cEdithMTObject and cIGZSerializable (this),
    // else delegates to cTSObject::QueryInterface.
    bool QueryInterface(uint32_t iid, void **out) override;
    // Face slot 6, 0x547520 (ret 0).
    cIEdithMTObject *GetHost() override;
    // Slot 232, 0x548630 (ret 4): the whole object's ways between rooms, appended to the list `links` points to
    // (slot 349, a std::vector<TSRoomPortalLink>) under this part's object id. The lead part answers for the whole.
    // Named and typed as cTSObject declares the slot.
    uint32_t UnidentifiedSlot232(uint32_t links) override;

    // Bodies the game's linker folded with other classes'; not hooked.
    // Slot 179, 0x1b9a50 (ret 8, a body shared with other classes): a part is not put into a slot this way.
    void PlaceInContainerSlot(ifaces::cTSObject *, int32_t) override {}
    uint32_t AddRef() override { return cTSObject::AddRef(); }
    uint32_t Release() override { return cTSObject::Release(); }
    cIEdithMTObject *GetNextHost() override { return mNextHost; }
    int32_t GetAltLevel() override { return mAltTilePosition[2]; }
    cITSObject *GetMainObject() override { return this; }
    cEdithMTObject *GetPart() override { return this; }

    // ---- src/ts/cEdithMTObjectSlice1.cpp: primary vtable ----

    bool Write(ifaces::cIGZOStream *stream) override;                                       // slot 3, 0x5498d0
    bool Read(ifaces::cIGZIStream *stream) override;                                        // slot 4, 0x5488b0
    uint32_t GetGZCLSID() override;                                                         // slot 5, 0x547490
    uint8_t QueryModelInterface(uint32_t classId, uint32_t iid, void **out) override;       // slot 12, 0x546f10
    int32_t GetDefinitionField12() override;                                                // slot 51, 0x547650
    float *GetLeadTileOffset(float *out) override;                                          // slot 85, 0x547540
    const cITSObject *GetObjectKeyConst() const override;                                   // slot 95, 0x5474b0
    cITSObject *GetObjectKey() override;                                                    // slot 96, 0x549490
    uint32_t UnidentifiedSlot105() override;                                                // slot 105, 0x547d10
    int32_t GetScaledAttribute29Or69() override;                                            // slot 110, 0x547400
    uint32_t HasActiveAnimationState() override;                                            // slot 121, 0x5478a0
    uint32_t IsSlotBlocked1B() override;                                                    // slot 124, 0x547860
    uint32_t IsMultiSlotSeat() override;                                                    // slot 125, 0x5476c0
    uint32_t HasPlacementQuadFlags() override;                                              // slot 127, 0x549410
    void SetFacing(int32_t *facing, uint32_t flag) override;                                // slot 170, 0x547ed0
    void SetPosition(nTSWorld::WorldPoint *position, float height, uint32_t flags) override; // slot 171, 0x549250
    void PutInContainerSlot(ifaces::cTSObject *container, int32_t slot, uint32_t flag) override; // slot 174, 0x5484b0
    void RemoveFromContainerSlot(bool unplace, bool partOnly) override;                     // slot 175, 0x548c40
    bool SharesGroupWith(cITSObject *other) override;                                       // slot 176, 0x5478e0
    void SetFacingAndNotify(uint32_t facing) override;                                      // slot 177, 0x549810
    void NoteWorldPosition(uint32_t position, float value) override;                        // slot 178, 0x549860
    void NotifyEvent12() override;                                                          // slot 180, 0x547e70
    void NotifyEvent50() override;                                                          // slot 181, 0x547e30
    uint8_t GetSpatialFootprint(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5,
                                uint32_t a6) override;                                      // slot 182, 0x546f80
    uint32_t GetTileFootprintRects(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4,
                                   uint32_t a5) override;                                   // slot 183, 0x546ff0
    void InitializeObject(uint32_t argument) override;                                      // slot 198, 0x547d40

    // ---- src/ts/cEdithMTObjectSlice2.cpp: primary vtable ----

    void ResetObjectData(uint32_t a, uint32_t b, uint32_t c, uint32_t d) override;          // slot 201, 0x548ce0
    void AdvancePhase(int32_t phase, const void *eventArgs) override;                       // slot 202, 0x5487c0
    void RestartMainTree() override;                                                        // slot 205, 0x548fb0
    void NotifyEvent49AndRemoveCompanion() override;                                        // slot 206, 0x547df0
    void SetUnidentified2E8(uint32_t a) override;                                           // slot 213, 0x549020
    uint32_t GetUnidentified2E8() override;                                                 // slot 214, 0x547220
    void BeginPlacementChange() override;                                                   // slot 215, 0x547190
    void EndPlacementChange() override;                                                     // slot 216, 0x5472c0
    uint32_t HasPendingRouteWait() override;                                                // slot 219, 0x547700
    void MarkPlacementDirty() override;                                                     // slot 221, 0x547a30
    void SetBaseFootprintBuilt(uint32_t built) override;                                    // slot 222, 0x549170
    void UpdateRoutingObstacles() override;                                                 // slot 223, 0x5497c0
    void SetGraphicState(uint32_t state) override;                                          // slot 224, 0x549070
    bool IsRoutingContainer() override;                                                     // slot 225, 0x5479b0
    bool IsClosestTileForRoutingSlot(int32_t slotIndex) override;                           // slot 226, 0x547740
    int32_t GetPortalIndex(uint32_t objectId, uint32_t portal) override;                    // slot 228, 0x5486b0
    bool RefreshRoutingOwnerPair(uint16_t *first, uint16_t *second) override;               // slot 229, 0x548720
    void SendObjectEvent(uint32_t event, bool runOwnTree, bool propagate,
                         uint32_t argument) override;                                       // slot 244, 0x547270
    uint8_t CollectSubtreeObjectIds(std::vector<uint16_t> *ids, uint32_t skipOwnTree, const char *name, uint32_t d,
                                    uint32_t e, uint32_t skipChildren) override;            // slot 284, 0x548070
    void AddModelSkinTextureKeys(void *sink) override;                                      // slot 285, 0x547f90
    bool WriteWithModel(cIGZOStream *stream, bool includeModel) override;                   // slot 286, 0x548360
    bool ReadWithModel(cIGZIStream *stream, std::map<int16_t, int16_t> *idMap, bool includeModel,
                       int32_t version) override;                                           // slot 287, 0x548120
    bool RemapObjectIds(std::map<int16_t, int16_t> *idMap, int16_t offset, bool runTree) override; // 288, 0x548280
    bool QueryEdithInterface(uint32_t iid, void **out) override;                            // slot 311, 0x546eb0
    uint32_t QueryNodePositionInto(uint32_t out, uint32_t a2, float a3) override;           // slot 315, 0x549500
    uint32_t QueryNodeFacingNotch(uint32_t a) override;                                     // slot 316, 0x549460
    uint32_t HasPlacementWallFlags() override;                                              // slot 328, 0x548550
    void PlaceFootprintRects() override;                                                    // slot 330, 0x546d10
    uint32_t HasCleanupTree() override;                                                     // slot 346, 0x547680
    void CollectNamedLinks(cTSObject *target) override;                                     // slot 347, 0x548570
    uint32_t GetDefaultRoomWeight() override;                                               // slot 352, 0x547470
    void AddRouteObstacles() override;                                                      // slot 356, 0x548500
    bool UnidentifiedSlot357() override; // slot 357, 0x548790: whether this part is the lead
    void *FindGroupSibling() override;                                                      // slot 358, 0x5485c0

    // The slots past cITSObject's; their order here is their order in the vtable.
    virtual void SetLeadHost(cIEdithMTObject *lead); // slot 359, 0x549110: also writes the lead's id to data word 0x13
    virtual void SetNextHost(cIEdithMTObject *next); // slot 360, 0x549200
    virtual void SetLowStateFlagsOnParts(uint32_t flags);  // slot 361, 0x5490a0
    virtual int32_t *GetCentreFixedPosition(int32_t *out); // slot 362, 0x547370: the parts' mean 16.16 position

    // ---- src/ts/cEdithMTObjectSlice1.cpp: the face ----

    void GetTilePosition(int32_t *y, int32_t *x, int32_t *level) override; // 0x547610 eax-ignored: out parameters only
    void GetAltTilePosition(int32_t *y, int32_t *x, int32_t *level) override; // 0x547630 eax-ignored: out parameters only
    void SetAttributeOnParts(uint32_t index, uint32_t value) override;        // 0x5491c0
    void UpdateAltTilePositions() override;                                   // 0x547050
    bool HasAdjacencyTree() override;                                         // 0x547840
    void AttachToNeighbours() override;                                       // 0x547a70
    void LeaveGroupAndRefreshAdjacency() override;                            // 0x548a10
    void JoinGroup(cIEdithMTObject *lead, bool append) override;              // 0x546d60
    void SetTilePosition(int32_t y, int32_t x, int32_t level) override;       // 0x549210
    void SetAltTilePosition(int32_t y, int32_t x, int32_t level) override;    // 0x549230

    // ---- src/ts/cEdithMTObjectSlice1.cpp: helpers ----

    __declspec(noinline) void LeaveGroup(); // 0x548ad0: unlinks this part; the next part takes over a lead's group
    __declspec(noinline) void UpdateGroupAdjacency(); // 0x549580: UpdateAdjacency on every part of an available object
    // 0x549620: runs entry event 8 with the mask of the eight neighbouring tiles (from the facing on) that hold a part
    // of the same group.
    __declspec(noinline) void UpdateAdjacency();

    cIEdithMTObject *mHost;      // +0x2f4: the lead part's face; null on the lead
    cIEdithMTObject *mNextHost;  // +0x2f8
    int32_t mTilePosition[3];    // +0x2fc: y, x, level
    int32_t mAltTilePosition[3]; // +0x308: y, x, level
};
static_assert(sizeof(cIEdithMTObject) == 4, "cIEdithMTObject layout");
static_assert(sizeof(cEdithMTObject) == 0x314, "cEdithMTObject layout");
static_assert(sizeof(cTSObject) == 0x2f0, "cEdithMTObject's cIEdithMTObject face sits at +0x2f0");
static_assert(offsetof(cEdithMTObject, mHost) == 0x2f4, "cEdithMTObject layout");
static_assert(offsetof(cEdithMTObject, mNextHost) == 0x2f8, "cEdithMTObject layout");
static_assert(offsetof(cEdithMTObject, mTilePosition) == 0x2fc, "cEdithMTObject layout");
static_assert(offsetof(cEdithMTObject, mAltTilePosition) == 0x308, "cEdithMTObject layout");
