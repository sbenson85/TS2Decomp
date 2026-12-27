#pragma once
#include "gz/PadSlots.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

struct ServiceRefVector;
namespace ifaces {
class InteractionTable;
class cITSObjectSelector;
class cIGZIStream;
class cIGZOStream;
class cITSObjectGroup;
class cITSPerson;
class cTSObject;
class cTSTreeStackElem;
} // namespace ifaces
class cEdithObjectRoomConnectivityGraph;
class cITSObject;
class cITSObjectFileRef;
class cITSObjectSelector;
class cITSPerson;
class cIGZMessage2Standard;
class cIGZString;
class cIGZIStream;
class cIGZOStream;
class cIGZPersistDBSegment;
struct cGZPersistResourceKey;
namespace nTSSG {
class cIEdithObjectModuleAggregate;
} // namespace nTSSG
namespace worldstructure {
struct WallSegment;
} // namespace worldstructure

// A dialog about an object, waiting in the vector at +0x1aa0: cITSObjectDialog (iid 0x797ea13,
// src/ui/cTSWinProcBaseObjectDialog.h) as the module uses it. Slots 77 and 78 create them through GZCOM and the UI dialog
// manager.
class cIQueuedObjectDialog : public padslots::PadAfter<cIGZUnknown, 4> {
public:
    virtual uint32_t GetState() = 0; // slot 7: 0 not shown yet, 5 closed (cITSObjectDialog::State)
    // Slot 8: runs the dialog to its end (cTSObjectDialog's 0x616523 opens a window and pumps it); nonzero is the answer
    // the module's update (slot 107) hands on.
    virtual uint8_t Show() = 0;
};

// cIEdithObjectModule (iid 0x9b3648f8, 119 slots): the table of all of a lot's objects and what the game does to them as a
// whole. What each slot does is told at cEdithObjectModule, its one implementation.
class __declspec(novtable) cIEdithObjectModule : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x9b3648f8;
    static constexpr uint32_t kUnknownIid = 1;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;
    static constexpr uint32_t kPersonIid = 0x5a69d3d5;
    static constexpr uint32_t kSaveChunkTag = 0x4f626a4d; // 'ObjM'
    static constexpr uint32_t kSaveVersion = 0xd8;
    static constexpr uint32_t kLifeStageCount = 13;
    static constexpr uint32_t kObjectFunctionCount = 16;

    // A vector's begin, end, capacity.
    template <class T> struct PointerVector {
        T *mBegin;
        T *mEnd;
        T *mEndCapacity;
    };
    // The vectors of cITSPerson faces at +0x1a70 and +0x1a7c.
    using PersonFaceList = PointerVector<ifaces::cITSPerson *>;

    // The module's containers are declared by their MSVC layouts, which other code reads through the module's fields; the
    // module builds, uses and destroys them as the containers they are (cEdithObjectModuleContainers.h).
    template <class T> struct ListNode {
        ListNode *mNext;
        ListNode *mPrev;
        T mValue;
    };
    // A std::list: a circular chain through its head node.
    template <class T> struct List {
        class Iterator {
        public:
            explicit Iterator(const ListNode<T> *node) : mNode(node) {}
            const T &operator*() const { return mNode->mValue; }
            Iterator &operator++()
            {
                mNode = mNode->mNext;
                return *this;
            }
            bool operator!=(const Iterator &other) const { return mNode != other.mNode; }

        private:
            const ListNode<T> *mNode;
        };
        Iterator begin() const { return Iterator(mHead->mNext); }
        Iterator end() const { return Iterator(mHead); }

        ListNode<T> *mHead;
        uint32_t mSize;
    };
    using ObjectList = List<ifaces::cTSObject *>;
    // A std::map: its head node and size.
    struct TreeHeader {
        void *mHead;
        uint32_t mSize;
    };
    // The attached scene modules (nTSSG::cObjectModule's aggregate face), by id.
    struct EdithModule {
        uint32_t mId;
        nTSSG::cIEdithObjectModuleAggregate *mModule;
    };
    // A std::unordered_map: its entries are the list's values.
    struct EdithModuleMap {
        float mMaxLoadFactor;
        List<EdithModule> mEntries;
        uint8_t mBuckets[0x14];
    };

    // One object function's interaction groups for one life stage (an MSVC unordered_map; only its size is read here).
    struct InteractionGroupMap {
        float mMaxLoadFactor;
        void *mGroupListHead;
        uint32_t mGroupCount;
        uint8_t mBuckets[0x14];
    };

    // The handlers objects registered for a message (slot 58): for each message id, the tree name each object id runs.
    struct ObjectMessageHandler {
        int32_t mObjectId;
        cRZString mTreeName;
    };
    // A std::unordered_map of them by object id: its entries are the list's values.
    struct ObjectHandlerMap {
        float mMaxLoadFactor;
        List<ObjectMessageHandler> mEntries;
        uint8_t mBuckets[0x14];
    };
    struct MessageHandlers {
        uint32_t mMessageId;
        ObjectHandlerMap mHandlers;
    };
    // A std::unordered_map of message ids by object id (only its layout is declared here).
    struct ObjectMessageIdMap {
        float mMaxLoadFactor;
        uint8_t mRest[0x1c];
    };
    // A std::unordered_map of them by message id.
    struct MessageHandlerMap {
        float mMaxLoadFactor;
        List<MessageHandlers> mEntries;
        uint8_t mBuckets[0x14];
    };
    // The ids of the objects a saved record holds (slot 89), in the allocator service's storage.
    using ObjectRecordIdList = std::vector<uint32_t, GZServiceAllocator<uint32_t>>;

    // Pointer range of the vector GetObjectsOfDefinition (slot 34) hands out.
    struct ObjectPtrRange {
        ifaces::cTSObject **mBegin;
        ifaces::cTSObject **mEnd;
    };

    // The objects of one group, counted, by identity (0x20 bytes; the copy constructor is 0x41d4d0).
    struct ObjectIdentityHash {
        size_t operator()(const cRZAutoRefCount<ifaces::cTSObject> &object) const noexcept
        {
            return reinterpret_cast<uintptr_t>(object.Get());
        }
    };
    struct ObjectIdentityEqual {
        bool operator()(const cRZAutoRefCount<ifaces::cTSObject> &a, const cRZAutoRefCount<ifaces::cTSObject> &b) const noexcept
        {
            return a.Get() == b.Get();
        }
    };
    using ObjectGroup = std::unordered_set<cRZAutoRefCount<ifaces::cTSObject>, ObjectIdentityHash, ObjectIdentityEqual,
                                           GZServiceAllocator<cRZAutoRefCount<ifaces::cTSObject>>>;

    // An object's interactions for one object function and life stage (an entry of an InteractionGroup).
    using InteractionList = std::vector<uint32_t, GZServiceAllocator<uint32_t>>;
    // One InteractionGroupMap as the container it is: by object, the interactions it offers.
    using InteractionGroup =
        std::unordered_map<cRZAutoRefCount<ifaces::cTSObject>, InteractionList, ObjectIdentityHash, ObjectIdentityEqual,
                           GZServiceAllocator<std::pair<const cRZAutoRefCount<ifaces::cTSObject>, InteractionList>>>;
    // The entries of one InteractionGroup, as slot 48 hands them out.
    using InteractionRange = std::pair<InteractionGroup::const_iterator, InteractionGroup::const_iterator>;
    using InteractionRangeList = std::vector<InteractionRange, GZServiceAllocator<InteractionRange>>;
    static_assert(sizeof(InteractionGroup) == sizeof(InteractionGroupMap), "InteractionGroup layout");
    static_assert(sizeof(InteractionRange) == 8, "InteractionRange layout");

    virtual bool Init() = 0;                                                                     // slot 3
    virtual void Shutdown() = 0;                                                                 // slot 4
    virtual int32_t SaveLot(void *segment) = 0;                                                  // slot 5
    virtual bool LoadObjects(cITSObjectFileRef *fileRef) = 0;                                    // slot 6
    virtual bool StepLoadObjects(cITSObjectFileRef *fileRef, uint8_t *outDone) = 0;              // slot 7
    virtual void RefreshSingletonObjects(uint32_t mask) = 0;                                     // slot 8
    virtual bool Reset() = 0;                                                                    // slot 9
    virtual void RunPostLoadPass(int32_t phase) = 0;                                             // slot 10
    virtual bool AddModule(uint32_t id, nTSSG::cIEdithObjectModuleAggregate *module) = 0;        // slot 11
    virtual bool QueryModule(uint32_t id, uint32_t iid, void **out) = 0;                         // slot 12
    virtual bool RemoveModule(uint32_t id) = 0;                                                  // slot 13
    virtual int16_t AddObject(cITSObject *object, int16_t number) = 0;                           // slot 14
    virtual bool CreateObjectInterface(uint32_t iid, void **out, cITSObjectSelector *selector,
                                       cIGZUnknown *leadPart) = 0;                               // slot 15
    virtual int16_t CreateObject(cITSObjectSelector *selector, uint32_t unused, uint32_t argument,
                                 bool keepData) = 0;                                             // slot 16
    virtual void DeleteObject(uint32_t objectId) = 0;                                            // slot 17
    virtual void DeleteObjectDeferred(uint32_t objectId, bool immediate) = 0;                    // slot 18
    virtual void RequestObjectDelete(uint32_t objectId) = 0;                                     // slot 19
    virtual int32_t DeleteObjectsOutsideLot() = 0;                                               // slot 20
    virtual void FlushPendingDeletes() = 0;                                                      // slot 21
    virtual bool HasUnidentified1A68Entries(int32_t key) const = 0;                              // slot 22
    virtual void DeleteObjectsOfGuid(uint32_t guid) = 0;                                         // slot 23
    virtual void RemoveAllObjects() = 0;                                                         // slot 24
    virtual uint8_t TickEnded(bool quiet) = 0;                                                   // slot 25
    virtual void NewMinute() = 0;                                                                // slot 26
    virtual void NewHour() = 0;                                                                  // slot 27
    virtual void NewDay() = 0;                                                                   // slot 28
    virtual ifaces::cTSObject *FindObject(int32_t number) = 0;                                   // slot 29
    virtual ifaces::cTSObject *FindUsableObject(int32_t number) = 0;                             // slot 30
    virtual ObjectList *GetObjectList() = 0;                                                     // slot 31
    virtual ObjectGroup *GetObjectGroup(uint32_t group) = 0;                                     // slot 32
    virtual void *GetAllObjectsVector() = 0;                                                     // slot 33
    virtual ServiceRefVector *GetObjectsOfDefinition(ifaces::cITSObjectSelector *definition) = 0; // slot 34
    virtual void UpdateSelectablePersons() = 0;                                                  // slot 35
    virtual bool AnyoneAwake() = 0;                                                              // slot 36
    virtual bool UnidentifiedSlot37() = 0;                                                       // slot 37
    virtual bool IsBuildModeOnly() = 0;                                                          // slot 38
    virtual ifaces::cITSPerson *GetSelectedPerson() = 0;                                         // slot 39
    virtual void SetSelectedPerson(ifaces::cITSPerson *person) = 0;                              // slot 40
    virtual ifaces::cITSPerson *SelectNextPerson() = 0;                                          // slot 41
    virtual ifaces::cTSObject *FindObjectWithGuid(uint32_t guid) = 0;                            // slot 42
    virtual ifaces::cITSPerson *FindPersonByGuid(uint32_t guid) = 0;                             // slot 43
    virtual int32_t GetObjectCount() const = 0;                                                  // slot 44
    virtual PersonFaceList *GetPersons() = 0;                                                    // slot 45
    virtual PersonFaceList *GetSelectablePersons() = 0;                                          // slot 46
    virtual PointerVector<void *> *GetUnidentified1A88() = 0;                                    // slot 47
    virtual uint32_t GetInteractionGroups(uint32_t functionMask, int32_t lifeStage,
                                          InteractionRangeList *outRanges) = 0;                  // slot 48
    virtual void GetInteractionGroupCounts(uint32_t *outCounts, uint32_t lifeStage) const = 0;   // slot 49
    virtual void TryQueuedActionsWith(ifaces::cTSObject *object) = 0;                            // slot 50
    virtual void NotifyObjectsOfEvent13() = 0;                                                   // slot 51
    virtual PointerVector<void *> *GetRoutingSlots() = 0;                                        // slot 52
    virtual cEdithObjectRoomConnectivityGraph *GetRoomConnectivityGraph() = 0;                   // slot 53
    virtual void BroadcastTreeEvent(const cIGZString *eventName, uint32_t arg0, uint32_t arg1, uint32_t arg2,
                                    uint32_t arg3) = 0;                                          // slot 54
    virtual void BroadcastLotEvent(int32_t lotEvent, uint32_t arg0, uint32_t arg1, uint32_t arg2,
                                   uint32_t arg3) = 0;                                           // slot 55
    virtual void BroadcastTokenEvent(const cIGZString *eventName, uint32_t arg0, uint32_t arg1, uint32_t arg2,
                                     uint32_t arg3) = 0;                                         // slot 56
    virtual void BroadcastLotTokenEvent(int32_t lotEvent, uint32_t arg0, uint32_t arg1, uint32_t arg2,
                                        uint32_t arg3) = 0;                                      // slot 57
    virtual void RegisterMessageHandler(ifaces::cTSObject *object, uint32_t messageId,
                                        const cIGZString *treeName) = 0;                         // slot 58
    virtual void UnregisterMessageHandler(ifaces::cTSObject *object, uint32_t messageId) = 0;    // slot 59
    virtual uint8_t RunObjectEventTree(ifaces::cTSObject *object, const cIGZString *eventName, int16_t arg0,
                                       int16_t arg1, int16_t arg2, int16_t arg3) = 0;            // slot 60
    virtual void ReadObjectRef(ifaces::cIGZIStream *stream, ifaces::cTSObject **outObject) = 0;  // slot 61
    virtual uint8_t WriteObjectRef(ifaces::cIGZOStream *stream, ifaces::cTSObject *object) = 0;  // slot 62
    virtual void ReadPersonRef(ifaces::cIGZIStream *stream, ifaces::cITSPerson **outPerson) = 0; // slot 63
    virtual uint8_t WritePersonRef(ifaces::cIGZOStream *stream, ifaces::cITSPerson *person) = 0; // slot 64
    virtual void ComputeLotObjectMetrics(int32_t *furnishedValue, int32_t *unfurnishedValue, uint8_t *hasFlagA,
                                         uint8_t *hasFlagB, uint8_t *hasFlagC, uint8_t *hasFlagD) = 0; // slot 65
    virtual void AccumulateUnidentifiedCounts(void *counter) = 0;                                // slot 66
    virtual void AddUnidentified1A44Entry(cIGZUnknown *entry) = 0;                               // slot 67
    virtual void RemoveUnidentified1A44Entry(cIGZUnknown *entry) = 0;                            // slot 68
    virtual bool HasUnidentified1A44Entries() const = 0;                                         // slot 69
    virtual void CopyUnidentified1A44Entries(ServiceRefVector *outEntries) = 0;                  // slot 70
    virtual void SetObjectStateValue(int32_t id, uint32_t value) = 0;                            // slot 71
    virtual void RestoreObjectStateValue(int32_t id) = 0;                                        // slot 72
    virtual int32_t GetObjectStateValue(int32_t id) const = 0;                                   // slot 73
    virtual void SetObjectStateFlags(int32_t id, uint32_t flags, bool on) = 0;                   // slot 74
    virtual bool TestObjectStateFlags(int32_t id, uint32_t flags) const = 0;                     // slot 75
    virtual cIQueuedObjectDialog *FindObjectDialog(ifaces::cTSObject *object) = 0;          // slot 76
    virtual void CreateObjectDialog(void *subject, void *param) = 0;                             // slot 77
    virtual void OpenObjectDialog(ifaces::cTSObject *object, ifaces::cTSTreeStackElem *frame, void *param,
                                  uint32_t classId) = 0;                                         // slot 78
    virtual bool HasPendingUnidentifiedEntry() = 0;                                              // slot 79
    virtual void SetDialogChecksEnabled(uint8_t enabled) = 0;                                    // slot 80
    virtual uint8_t GetDialogChecksEnabled() const = 0;                                          // slot 81
    virtual uint32_t GetTileWallMask(const uint8_t *tileBytes, int32_t direction) = 0;           // slot 82
    virtual ifaces::cITSObjectGroup *FindObjectGroupById(int32_t id) const = 0;                  // slot 83
    virtual int32_t CreateObjectGroup() = 0;                                                     // slot 84
    virtual void RemoveObjectGroup(int32_t id) = 0;                                              // slot 85
    virtual uint8_t CollectSubtreeObjectIds(int32_t id, char *name, uint32_t arg2,
                                            uint32_t skipChildren) = 0;                          // slot 86
    virtual int32_t StoreObjectRecords(uint32_t objectId, uint32_t group, cIGZPersistDBSegment *segment,
                                       uint32_t skipChildren) = 0;                               // slot 87
    virtual int16_t LoadObjectFromRecords(int32_t recordId, uint32_t group, cIGZPersistDBSegment *segment,
                                          uint16_t *placement) = 0;                              // slot 88
    virtual bool ReadObjectRecordIds(int32_t recordId, ObjectRecordIdList *outIds, uint32_t group,
                                     cIGZPersistDBSegment *segment) = 0;                         // slot 89
    virtual bool DeleteObjectRecords(uint32_t objectId, uint32_t group, cIGZPersistDBSegment *segment) = 0; // slot 90
    // UNKNOWN: who asks for the module itself through slots 91 and 92; nothing in src/ calls
    // either, and xrefs cannot tell, the body being shared by many classes.
    virtual cIEdithObjectModule *UnidentifiedSlot91() = 0;                                       // slot 91
    virtual cIEdithObjectModule *UnidentifiedSlot92() = 0;                                       // slot 92
    virtual void ReloadRoutingSlots() = 0;                                                       // slot 93
    virtual void RemoveAllModules() = 0;                                                         // slot 94
    // Slots 95-104 pass the call on to every attached module (cIEdithObjectModuleAggregate slots 3-12,
    // src/sg/cObjectModule.h). The one module there is, nTSSG::cObjectModule, answers slots 3, 6 and 8 to 12 with shared
    // bodies that do nothing, so when this module calls them is all that can be told: 98 after an object was added, 100 in
    // TickEnded, 101 and 102 at the start and end of a load, 103 and 104 before and after SaveLot writes its records.
    virtual bool CreateObjectInModules(uint32_t iid, void **out, cITSObjectSelector *selector,
                                       cIGZUnknown *leadPart) = 0;                               // slot 95
    virtual void AddTSObjectToModules(void *object) = 0;                                         // slot 96
    virtual void FlushModules(cITSObject *object) = 0;                                           // slot 97
    virtual void UnidentifiedModuleSlot6(cITSObject *object) = 0;                                // slot 98
    virtual void RemoveTSObjectFromModules(void *object) = 0;                                    // slot 99
    virtual bool UnidentifiedModuleSlot8() = 0;                                                  // slot 100
    virtual bool UnidentifiedModuleSlot9(cITSObjectFileRef *fileRef) = 0;                        // slot 101
    virtual bool UnidentifiedModuleSlot10(cITSObjectFileRef *fileRef) = 0;                       // slot 102
    virtual bool UnidentifiedModuleSlot11(void *segment) = 0;                                    // slot 103
    virtual bool UnidentifiedModuleSlot12(void *segment) = 0;                                    // slot 104
    virtual void FlushFlaggedDeletes() = 0;                                                      // slot 105
    virtual void NotifyIfNoSelectablePersons(cITSPerson *removed) = 0;                           // slot 106
    virtual uint8_t UpdateObjectDialogs() = 0;                                                   // slot 107
    virtual ~cIEdithObjectModule() = default;                                                    // slot 108
    virtual uint32_t GetSaveChunkTag() const = 0;                                                // slot 109
    virtual bool LoadObjectIndex(cIGZIStream *stream, int32_t version) = 0;                      // slot 110
    virtual bool WriteObjectIndex(ifaces::cIGZOStream *stream) = 0;                              // slot 111
    virtual bool SaveObjectsToFileRef(void *fileRef) = 0;                                        // slot 112
    virtual bool ReadModuleData(cIGZIStream *stream, int32_t version) = 0;                       // slot 113
    virtual bool WriteModuleData(cIGZOStream *stream) = 0;                                       // slot 114
    virtual bool LoadObjectGroups(cIGZIStream *stream) = 0;                                      // slot 115
    virtual bool SaveObjectGroups(cIGZOStream *stream) = 0;                                      // slot 116
    virtual void ClearObjectGroups() = 0;                                                        // slot 117
    virtual void NotifySlottedObjects(ifaces::cTSObject *object) = 0;                            // slot 118
};

// The simulation's object module (1.18.0.187; the game's tables 0xdc40d8 and, for the message target, 0xdc42b8): the objects
// by number, counted, and beside them the persons, the instances of each definition, the interactions they offer by need and
// life stage, the groups by object function, the message handlers their trees registered and the scene modules that follow
// them. A person's or an object's +0x1c4 points to it.
class cEdithObjectModule : public cIEdithObjectModule, public cIGZMessageTarget2 {
public:
    // The object functions with an object group of their own: the group's index is the function's. The original's table
    // (0xdc3ca0) and order; 0x18 is listed twice.
    static constexpr uint32_t kGroupedFunctions[] = {0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x18, 0x19, 0xe,
                                                     0x1c, 0x1a, 0x1d, 0x18, 0x1f, 0x2a, 0x2c, 0xf,  0x35};
    static constexpr uint32_t kObjectGroupCount = 57;

    // 0x421310: an empty module, listening for nothing yet (slot 3), with the message ids it will listen for, its object
    // groups and the room graph.
    cEdithObjectModule();
    cEdithObjectModule(const cEdithObjectModule &) = delete;
    cEdithObjectModule &operator=(const cEdithObjectModule &) = delete;
    // 0x4221b0; slot 108, 0x422860 (ret 4), deletes: releases what the module holds and frees its containers.
    ~cEdithObjectModule() override;
    // 0x427900 (cdecl): a new module, without a reference.
    static cEdithObjectModule *Create();

    // The object with number `number`, or null when the number is not positive, past the end or the slot is empty. What
    // slot 29 answers, for the callers that look into the table themselves.
    void *Find(int32_t number) const;
    // Slot 29, 0x4281f0 (ret 4).
    ifaces::cTSObject *FindObject(int32_t number) override;

    // Slot 3 of the message target face at +4, 0x426bb0 (ret 4): true when `message` (a cIGZMessage2Standard) was one of
    // the module's own. Any other runs the trees the objects registered for its type (slot 58) with its four data words, and
    // is not claimed.
    bool DoMessage(void *message) override;
    // Slot 35, 0x42cf90 (ret): lists the autonomous persons in the order the player steps through them. When that changes
    // who they are, sends message 0x95, then selects somebody if nobody is (slot 41), or, with nobody left and no one idle
    // (slot 37), sends 0x96.
    void UpdateSelectablePersons() override;
    // Slots 91 and 92, 0x1413e0 (ret; one 3-byte body for many classes, never hooked): the module.
    cIEdithObjectModule *UnidentifiedSlot91() override;
    cIEdithObjectModule *UnidentifiedSlot92() override;

    // Slot 0, 0x42a6e0 (ret 8): the unknown and the message target answer with the face at +4.
    bool QueryInterface(uint32_t iid, void **out) override;
    // Slot 1, 0x423130 (ret): the new reference count.
    uint32_t AddRef() override;
    // Slot 2, 0x42a9b0 (ret): drops a reference and, with none left, deletes the module (slot 108). Returns the count left.
    uint32_t Release() override;

    // Slot 87, 0x423b30 (ret 0x10): saves the object numbered by the low 16 bits of `objectId`, with the objects under it,
    // as an object record of `group` in `segment` (null: the segment that holds the group's records), together with
    // copies of the group's skin materials and textures they use. Returns the new record's instance, 0 when nothing was
    // saved.
    int32_t StoreObjectRecords(uint32_t objectId, uint32_t group, cIGZPersistDBSegment *segment, uint32_t skipChildren) override;
    // Slot 88, 0x425af0 (ret 0x10): creates the objects of record `recordId` of `group` (in `segment`, or the one that
    // holds it), copies its skin materials and textures into the lot's group, and places them by `placement`. Returns
    // the number of the first object created, 0 when there is none.
    int16_t LoadObjectFromRecords(int32_t recordId, uint32_t group, cIGZPersistDBSegment *segment, uint16_t *placement) override;
    // The segment that holds record `key`, as the persist system says (null when none does). Its owner keeps it alive.
    static cIGZPersistDBSegment *FindRecordSegment(const cGZPersistResourceKey &key);

    // Slot 6, 0x4292d0 (ret 4): steps the load (slot 7) until it says it is done or fails.
    bool LoadObjects(cITSObjectFileRef *fileRef) override;
    // Slot 9, 0x428730 (ret): removes all objects (slot 24) and reloads the routing slots (slot 93).
    bool Reset() override;

    // Slot 26, 0x429840 (ret): every person counts its cooldown down.
    void NewMinute() override;
    // Slot 27, 0x428600 (ret): every selectable person decays person data 0xac.
    void NewHour() override;
    // Slot 28, 0x4267a0 (ret): every object takes one need-decay step.
    void NewDay() override;

    // Slot 4, 0x42bb40 (ret): stops listening for messages, drops the dialogs and, when slot 3 ran (+0x1a08), every
    // object and the lists that hold them; then detaches the modules, drops the object groups and the +0x1a14 and
    // +0x1a18 members.
    void Shutdown() override;
    // Slot 7, 0x42bd00 (ret 8): one step of loading the lot in `fileRef` (mLoadStep; its LoadStep enum lists them);
    // `outDone` says whether that was the last. False, and done, when the object index could not be read.
    bool StepLoadObjects(cITSObjectFileRef *fileRef, uint8_t *outDone) override;
    // Slot 10, 0x429a70 (ret 4): runs phase `phase` of every object (cTSObject slot 202), each after the object that
    // holds it; then selects the person of global 3 when it is autonomous, and rebuilds the room graph.
    void RunPostLoadPass(int32_t phase) override;
    // Slot 14, 0x422d70 (ret 8): InsertObject at the front of the object list.
    int16_t AddObject(cITSObject *object, int16_t number) override;
    // Slot 15, 0x4258e0 (ret 0x10): a new object of the definition `selector`, from an attached module (slot 95) or of the
    // class its type asks for; `leadPart` is a part of the multi-tile object it joins (null: none). False when the
    // definition makes no object, or it has no interface `iid`.
    bool CreateObjectInterface(uint32_t iid, void **out, cITSObjectSelector *selector, cIGZUnknown *leadPart) override;
    // Slot 16, 0x429310 (ret 0x10): creates and numbers an object of the definition, every part of a multi-tile one, and
    // announces it (message 0x8f). Returns its number (the lead part's), 0 when it could not be made.
    // `argument` goes to cTSObject::InitializeObject; `keepData` leaves the object's data as made.
    int16_t CreateObject(cITSObjectSelector *selector, uint32_t unused, uint32_t argument, bool keepData) override;
    // Slot 17, 0x428810 (ret 4): deletes object `objectId` now, unless its deletion is already under way.
    void DeleteObject(uint32_t objectId) override;
    // Slot 18, 0x423150 (ret 8): takes object `objectId` (the whole of a multi-tile one) out of play and lists it for
    // slot 21 to delete; nothing when it, or something that holds it, is being deleted already.
    void DeleteObjectDeferred(uint32_t objectId, bool immediate) override;
    // Slot 110, 0x42ea30 (ret 8): reads what slot 111 wrote and creates each object under its number, a placeholder for
    // one whose definition is gone. False when the stream failed.
    bool LoadObjectIndex(cIGZIStream *stream, int32_t version) override;

    // 0x422910 (ret 0xc): puts `object` under `number` (0: the first free one) and into every table the module keeps
    // about objects. Returns the number, 0 when it is taken or negative.
    int16_t InsertObject(cITSObject *object, int16_t number, bool atEnd);
    // 0x422f40 (ret 4): adds `object`'s interactions to the interaction group of every (function, life stage) they
    // provide.
    void AddToInteractionGroups(cITSObject *object);
    // 0x428dc0 (ret 0xc): the end of object `number`, with every part of a multi-tile one unless `partOnly`: what its
    // slots hold is deleted or taken out, then the object is removed, between messages 0x82 and 0x83.
    // `releaseWaiting` first lets the persons and the object start the actions they have queued.
    void DestroyObject(uint32_t number, bool partOnly, bool releaseWaiting);
    // 0x42a570 (ret 8): sets the "to be deleted" flag (0x10000) on `object`, its other parts and what stands in its slots
    // but persons; unless `force`, an object that has it already is left alone.
    void FlagForDeletion(cITSObject *object, bool force);
    // 0x42b5a0 (cdecl): message 0x118853d9 when `object` (the lead part's) is a terrain cutout.
    static void AnnounceCutoutRemoval(cITSObject *object);

    // Slot 24, 0x4267d0 (ret): deletes every object, each after message 0x82; then lets the loaded selectors unload and
    // sends message 0x84.
    void RemoveAllObjects() override;
    // Slot 34, 0x428100 (ret 4): the live instances of `definition`, as the +0x1a68 map keeps them (an empty vector is
    // added for a definition that has none).
    ServiceRefVector *GetObjectsOfDefinition(ifaces::cITSObjectSelector *definition) override;
    // Slot 48, 0x428240 (ret 0xc; its second half is 0x428259): for each object function in `functionMask`, the entries
    // of its interaction group for `lifeStage` (below kLifeStageCount, else 0 and `outRanges` untouched); returns how
    // many entries they hold.
    uint32_t GetInteractionGroups(uint32_t functionMask, int32_t lifeStage, InteractionRangeList *outRanges) override;
    // Slot 58, 0x42c310 (ret 0xc): `object` runs the tree `treeName` on message `messageId`.
    void RegisterMessageHandler(ifaces::cTSObject *object, uint32_t messageId, const cIGZString *treeName) override;
    // Slot 59, 0x42c3e0 (ret 8): undoes slot 58.
    void UnregisterMessageHandler(ifaces::cTSObject *object, uint32_t messageId) override;
    // Slot 70, 0x427e20 (ret 4): copies the +0x1a44 vector into `outEntries`.
    void CopyUnidentified1A44Entries(ServiceRefVector *outEntries) override;
    // Slot 82, 0x4284c0 (ret 8): primspatial::SpatialChecks::GetTileWallMask; the module is not used.
    uint32_t GetTileWallMask(const uint8_t *tileBytes, int32_t direction) override;
    // Slot 84, 0x4266a0 (ret): adds an empty object group under the first id from 0 that the groups do not use; returns
    // the id.
    int32_t CreateObjectGroup() override;
    // Slot 85, 0x426a40 (ret 4): drops the object group under `id`.
    void RemoveObjectGroup(int32_t id) override;

    // 0x42ab40 (ret 4): takes a listed object out of everything the module keeps it in (its number's slot, the lists,
    // the person lists, the interaction and object groups, the message handlers, the attached modules) and detaches it.
    // Nothing when its number's slot holds another object.
    void RemoveObject(ifaces::cTSObject *object);
    // 0x42b090 (ret 8): takes `object` out of the interaction group of every (function, life stage) that an entry of
    // its tree tables (and of `extraTable`, may be null) provides.
    void RemoveFromInteractionGroups(ifaces::cTSObject *object, ifaces::InteractionTable *extraTable);
    // 0x42c5a0 (ret 4): unregisters every message handler of `object`.
    void RemoveObjectMessageHandlers(ifaces::cTSObject *object);
    // 0x42c850 (ret 4): puts `object` (null: nothing) into the object group of each of kGroupedFunctions it has a tree
    // for, and takes it out of the others.
    void UpdateObjectGroups(cITSObject *object);
    // 0x42c9d0 (ret 4): a wall was added or removed at `segment` (world units): the objects on the tiles at its two sides
    // may be placed again, and the scene models of those that are placed are told where they stand, each model's owner once.
    void OnWallChanged(const worldstructure::WallSegment &segment);
    // 0x42cdb0 (ret 4): room `room` changed: every object on its tiles is told its room and the room's id in the environment
    // scores (-1 without them).
    void OnRoomChanged(int32_t room);
    // Orders the persons as the player steps through them (slot 35), 0x422610 (ret 8): humans before pets, then by score,
    // name and GUID, the higher first; false when either is null.
    static bool ComesBefore(cITSPerson *a, cITSPerson *b);

    // Slot 30, 0x4283f0 (ret 4): the object with number `number`, unless it has flag 0x10000 or 0x20000.
    ifaces::cTSObject *FindUsableObject(int32_t number) override;
    // Slot 31, 0x428220 (ret).
    ObjectList *GetObjectList() override;

    // Slot 32, 0x427e50 (ret 4): the objects of group `group`, one of 57 (0x421310 makes them; 0xf holds the portals).
    ObjectGroup *GetObjectGroup(uint32_t group) override;

    // Slot 33, 0x428230 (ret): the vector of objects by number (the address of its begin, end, capacity).
    void *GetAllObjectsVector() override;

    // Slot 36, 0x4287a0 (ret): whether some person is up and about (autonomous, not marked by person data 0x9e bit 1,
    // motive 11 not negative, and the Sim available).
    bool AnyoneAwake() override;
    // Slot 37, 0x42bad0 (ret): false when some person is autonomous, or is an idle (attribute 0x22 clear), available Sim
    // with bit 0 of person data 0x9f set.
    // True means nobody can be played: the control panel then offers no live mode, the toolbar's speed keys are off, and
    // slot 106 sends message 0x96.
    bool UnidentifiedSlot37() override;
    // Slot 39, 0x428350 (ret): the first person whose Sim has an object definition and low state flag 2.
    ifaces::cITSPerson *GetSelectedPerson() override;
    // Slot 41, 0x423560 (ret): selects (slot 40) the next selectable person after the selected one that is not marked by
    // person data 0x9e bit 1, or nobody; returns the choice.
    ifaces::cITSPerson *SelectNextPerson() override;

    // Slot 42, 0x4281a0 (ret 4): looks up `guid` in the object definition table and returns the first live instance
    // from GetObjectsOfDefinition (slot 34), or null when none exists.
    ifaces::cTSObject *FindObjectWithGuid(uint32_t guid) override;
    // Slot 43, 0x4282e0 (ret 4): the first person whose Sim's definition has `guid`.
    ifaces::cITSPerson *FindPersonByGuid(uint32_t guid) override;
    // Slot 44, 0x4281e0 (ret): the number of object numbers.
    int32_t GetObjectCount() const override;

    // Slot 45, 0x4283e0 (ret): pointer to the person-face vector at +0x1a70.
    PersonFaceList *GetPersons() override;
    // Slot 46, 0x428340 (ret).
    PersonFaceList *GetSelectablePersons() override;
    // Slot 47, 0x4284b0 (ret): the objects of kind 0x12 or 0xd, which Set-to-Next mode 0x10 walks.
    PointerVector<void *> *GetUnidentified1A88() override;
    // Slot 49, 0x427550 (ret 8): the number of interaction groups per object function for the life stage.
    void GetInteractionGroupCounts(uint32_t *outCounts, uint32_t lifeStage) const override;

    // Slot 50, 0x4252f0 (ret 4): every person but `object` itself may start an action it has queued with `object`
    // (cTSObject slot 204, flag 0).
    void TryQueuedActionsWith(ifaces::cTSObject *object) override; // eax-ignored: void

    // Slot 51, 0x4292a0 (ret): every object gets object event 0xd.
    void NotifyObjectsOfEvent13() override;
    // Slot 52, 0x4280d0 (ret).
    PointerVector<void *> *GetRoutingSlots() override;

    // Slot 53, 0x428330 (ret): the graph of the lot's rooms (src/ts/cEdithObjectRoomConnectivityGraph.h).
    cEdithObjectRoomConnectivityGraph *GetRoomConnectivityGraph() override;

    // Slot 60, 0x42b500 (ret 0x18): runs `object`'s tree for `eventName` with four 16-bit arguments; 0 when it has none.
    uint8_t RunObjectEventTree(ifaces::cTSObject *object, const cIGZString *eventName, int16_t arg0, int16_t arg1,
                               int16_t arg2, int16_t arg3) override;
    // Slot 61, 0x42a740 (ret 8): reads an object number and stores the object (slot 29).
    void ReadObjectRef(ifaces::cIGZIStream *stream, ifaces::cTSObject **outObject) override;
    // Slot 62, 0x42d500 (ret 8): writes `object`'s number, 0 for none.
    uint8_t WriteObjectRef(ifaces::cIGZOStream *stream, ifaces::cTSObject *object) override;
    // Slot 63, 0x42a970 (ret 8): as slot 61, storing the object's person face (not counted); `outPerson` is untouched
    // when no object is read.
    void ReadPersonRef(ifaces::cIGZIStream *stream, ifaces::cITSPerson **outPerson) override;
    // Slot 64, 0x42d5b0 (ret 8): as slot 62 for a person's Sim.
    uint8_t WritePersonRef(ifaces::cIGZOStream *stream, ifaces::cITSPerson *person) override;

    // Slot 69, 0x428750 (ret): whether an object blocks a lot change (+0x1a44 holds any).
    bool HasUnidentified1A44Entries() const override;
    // Slot 79, 0x428760 (ret): whether, with the dialog checks on (slot 80), a dialog at +0x1aa0 is still to be shown.
    bool HasPendingUnidentifiedEntry() override;

    // Slots 95-104: the call passed on to every attached scene module (aggregate face slots 3-12).
    bool CreateObjectInModules(uint32_t iid, void **out, cITSObjectSelector *selector, cIGZUnknown *leadPart) override; // 95, 0x4237d0
    void AddTSObjectToModules(void *object) override;                    // 96, 0x423820
    void FlushModules(cITSObject *object) override;                      // 97, 0x423850
    void UnidentifiedModuleSlot6(cITSObject *object) override;           // 98, 0x4237a0
    void RemoveTSObjectFromModules(void *object) override;               // 99, 0x4239b0
    bool UnidentifiedModuleSlot8() override;                             // 100, 0x423900
    bool UnidentifiedModuleSlot9(cITSObjectFileRef *fileRef) override;   // 101, 0x423930
    bool UnidentifiedModuleSlot10(cITSObjectFileRef *fileRef) override;  // 102, 0x423880
    bool UnidentifiedModuleSlot11(void *segment) override;               // 103, 0x423970
    bool UnidentifiedModuleSlot12(void *segment) override;               // 104, 0x4238c0

    // Slot 3, 0x428650 (ret): on the first call, listens for the module's messages and reloads the routing slots (slot
    // 93); with testing cheats on, deletes the tree-delete log (OETreeDelete.xls). Returns true.
    bool Init() override;
    // Slot 5, 0x42b370 (ret 4): writes the lot's objects into the package `segment` (records 'ObjM' 1: the object index;
    // 2: what slot 116 writes) with every module saving around it. Returns 0.
    int32_t SaveLot(void *segment) override;
    // Slot 8, 0x42d270 (ret 4): for every definition of object type 7 whose field 0x2a has a bit of `mask`: keeps one
    // instance (creating it when there is none) and deletes the rest; in build mode, definitions with field 0x1a set
    // lose all instances.
    void RefreshSingletonObjects(uint32_t mask) override;
    // Slot 12, 0x423700 (ret 0xc): asks the attached module `id` for the interface `iid`; false with no such module.
    bool QueryModule(uint32_t id, uint32_t iid, void **out) override;
    // Slot 13, 0x4239e0 (ret 4): detaches and releases the module `id`; false with no such module.
    bool RemoveModule(uint32_t id) override;
    // Slot 19, 0x4234d0 (ret 4): deletes the object when it allows it: at once (deferred, slot 18), or, for one slot 121
    // of the object marks, by flagging it and listing its number at +0x1a5c.
    void RequestObjectDelete(uint32_t objectId) override;
    // Slot 21, 0x427630 (ret): deletes (slot 17) the objects listed at +0x1a50.
    void FlushPendingDeletes() override;
    // Slot 22, 0x4285b0 (ret 4): whether the definition with GUID `key` has a live instance (+0x1a68).
    bool HasUnidentified1A68Entries(int32_t key) const override;
    // Slot 23, 0x422d90 (ret 4): deletes (deferred) every object of the definition `guid`, a multi-tile object when its
    // master or any part is of it.
    void DeleteObjectsOfGuid(uint32_t guid) override;
    // Slot 25, 0x42a4d0 (ret 4): the end of a tick: true when slot 107 or a module's slot 8 says so. Unless `quiet`,
    // flushes (slots 105 and 21). Selects the next person when the selected one cannot stay selected.
    uint8_t TickEnded(bool quiet) override;
    // Slot 38, 0x428630 (ret): the game state controller's build-mode-only answer.
    bool IsBuildModeOnly() override;
    // Slot 40, 0x42b700 (ret 4): selects `person` (null: nobody) when its autonomy is on and person data 0x9e bit 1 is
    // clear: moves the Sim's selected flag, tells the person models and sends message 0x93.
    void SetSelectedPerson(ifaces::cITSPerson *person) override;
    // Slot 54, 0x424180 (ret 0x14): every object with a tree for the event `eventName` runs it with the four arguments.
    void BroadcastTreeEvent(const cIGZString *eventName, uint32_t arg0, uint32_t arg1, uint32_t arg2, uint32_t arg3) override;
    // Slot 55, 0x424240 (ret 0x14): slot 54 with the name of lot event 0 (import), 1 (evict) or 2 (show special).
    void BroadcastLotEvent(int32_t lotEvent, uint32_t arg0, uint32_t arg1, uint32_t arg2, uint32_t arg3) override;
    // Slot 56, 0x4243b0 (ret 0x14): as slot 54 for the objects stored in the persons' inventory tokens: each is loaded,
    // sent the event, stored again and deleted.
    void BroadcastTokenEvent(const cIGZString *eventName, uint32_t arg0, uint32_t arg1, uint32_t arg2, uint32_t arg3) override;
    // Slot 57, 0x4246e0 (ret 0x14): slot 55 for the inventory tokens (slot 56).
    void BroadcastLotTokenEvent(int32_t lotEvent, uint32_t arg0, uint32_t arg1, uint32_t arg2, uint32_t arg3) override;
    // Slot 66, 0x427580 (ret 4): adds the objects' score and number to `counter`, the lot statistics
    // cTSLot::GetLotStats (0x499f60) hands in.
    void AccumulateUnidentifiedCounts(void *counter) override;
    // Slot 67, 0x426a90 (ret 4): adds an object to those that block a lot change (+0x1a44; generic call 10 asks for
    // it) and posts message 0xde with whether there are none (slot 69).
    void AddUnidentified1A44Entry(cIGZUnknown *entry) override;
    // Slot 71, 0x42b6c0 (ret 8): sets the low 16 bits of object `id`'s state word; nothing for a number out of range.
    void SetObjectStateValue(int32_t id, uint32_t value) override;
    // Slot 72, 0x4253b0 (ret 4): when the object `id`'s top tree is at a primitive 0 node, puts its state value (when not
    // negative) back into the frame's first argument; then sets the value to -2.
    void RestoreObjectStateValue(int32_t id) override;
    // Slot 73, 0x4280e0 (ret 4): the state value (signed 16 bits). `id` is a number in range (unchecked).
    int32_t GetObjectStateValue(int32_t id) const override;
    // Slot 74, 0x42b9b0 (ret 0xc): sets or clears flag bits (the state word's high half).
    void SetObjectStateFlags(int32_t id, uint32_t flags, bool on) override;
    // Slot 75, 0x4283c0 (ret 8): whether any of the flag bits is set.
    bool TestObjectStateFlags(int32_t id, uint32_t flags) const override;
    // Slot 76, 0x427dd0 (ret 4): the dialog at +0x1aa0 that belongs to `object`, or null.
    cIQueuedObjectDialog *FindObjectDialog(ifaces::cTSObject *object) override;
    // Slot 77, 0x427480 (ret 8): creates an object dialog (class 0x3798e2db), gives it `subject` (its slot 4) and
    // `param` (its slot 6), and keeps it.
    void CreateObjectDialog(void *subject, void *param) override;
    // Slot 78, 0x4273a0 (ret 0x10): as slot 77 for a dialog of class `classId` from the UI dialog manager, about `object`
    // and the tree frame that asked.
    void OpenObjectDialog(ifaces::cTSObject *object, ifaces::cTSTreeStackElem *frame, void *param, uint32_t classId) override;
    // Slot 80, 0x42b9a0 (ret 4) and slot 81, 0x4283b0 (ret): the byte slots 79 and 107 test.
    void SetDialogChecksEnabled(uint8_t enabled) override;
    uint8_t GetDialogChecksEnabled() const override;
    // Slot 83, 0x429870 (ret 4): the object group under `id` in the map at +0x1adc, or null.
    ifaces::cITSObjectGroup *FindObjectGroupById(int32_t id) const override;
    // Slot 86, 0x4250c0 (ret 0x10): object `id`'s slot 284 (CollectSubtreeObjectIds) with a list that is thrown away;
    // false with no such object.
    uint8_t CollectSubtreeObjectIds(int32_t id, char *name, uint32_t arg2, uint32_t skipChildren) override;
    // Slot 93, 0x42b9f0 (ret): empties the objects and their state words and reads the routing slots (resource 100 of
    // the definitions' constants package).
    void ReloadRoutingSlots() override;

    // Slot 11, 0x423600 (ret 8): attaches `module` under `id`; false when the id is taken.
    bool AddModule(uint32_t id, nTSSG::cIEdithObjectModuleAggregate *module) override;
    // Slot 20, 0x428c10 (ret): deletes the objects the world does not hold (tiles outside it), a multi-tile object's
    // parts together with its lead tile. Returns 0.
    int32_t DeleteObjectsOutsideLot() override;
    // Slot 65, 0x425590 (ret 0x18): the value of the objects on the lot (furnished: deleted on a lot reset; unfurnished:
    // the rest that count) and four flags: an object whose attribute 0x3b is 1, a person of age category 13, attribute
    // 0x3b of 30, and a priced object standing off the floor tiles.
    void ComputeLotObjectMetrics(int32_t *furnishedValue, int32_t *unfurnishedValue, uint8_t *hasFlagA,
                                 uint8_t *hasFlagB, uint8_t *hasFlagC, uint8_t *hasFlagD) override;
    // Slot 68, 0x4272b0 (ret 4): removes `entry` from the vector at +0x1a44 (when there) and posts message 0xde as slot
    // 67 does.
    void RemoveUnidentified1A44Entry(cIGZUnknown *entry) override;
    // Slot 89, 0x427e60 (ret 0x10): appends the object ids of record `recordId` of `group` (in `segment`, or the one
    // that holds it) to `outIds`; false when there is no such record or it is older than version 3.
    bool ReadObjectRecordIds(int32_t recordId, ObjectRecordIdList *outIds, uint32_t group,
                             cIGZPersistDBSegment *segment) override;
    // Slot 90, 0x42a9e0 (ret 0xc): deletes record `objectId` of `group` and the records of its instance that go with it
    // (types 0xaf74f8cd and 0xaf74f8e0); false when there is no such record.
    bool DeleteObjectRecords(uint32_t objectId, uint32_t group, cIGZPersistDBSegment *segment) override;
    // Slot 94, 0x4236f0 (ret): detaches and releases every module.
    void RemoveAllModules() override;
    // Slot 105, 0x427750 (ret): deletes (slot 18) the objects slot 19 flagged, once they allow it.
    void FlushFlaggedDeletes() override;
    // Slot 106, 0x4284e0 (ret 4): with nobody selectable left and no one idle (slot 37), sends message 0x96.
    void NotifyIfNoSelectablePersons(cITSPerson *removed) override;
    // Slot 107, 0x4298c0 (ret): runs the waiting object dialogs and drops the finished ones; 1 when a dialog said so.
    uint8_t UpdateObjectDialogs() override;
    // Slot 113, 0x42e610 (ret 8): reads what slot 114 wrote, from saves of format `version`.
    bool ReadModuleData(cIGZIStream *stream, int32_t version) override;
    // Slot 114, 0x42ec30 (ret 4): writes the object state words, the +0x1a44 vector's objects, the simulation service's
    // text and the message handlers.
    bool WriteModuleData(cIGZOStream *stream) override;
    // Slot 115, 0x42a770 (ret 4): reads the object groups slot 116 wrote.
    bool LoadObjectGroups(cIGZIStream *stream) override;
    // Slot 116, 0x42d530 (ret 4): writes the object groups.
    bool SaveObjectGroups(cIGZOStream *stream) override;
    // Slot 117, 0x425560 (ret): drops every object group.
    void ClearObjectGroups() override;
    // Slot 118, 0x425190 (ret 4): every usable object held in one of `object`'s slots that has a tree for event 3 gets
    // that event.
    void NotifySlottedObjects(ifaces::cTSObject *object) override;

    // Slot 109, 0x427960 (ret).
    uint32_t GetSaveChunkTag() const override;
    // Slot 111, 0x42ee60 (ret 4): writes the header and each object's number and definition save index; false when the
    // stream failed.
    bool WriteObjectIndex(ifaces::cIGZOStream *stream) override;
    // Slot 112, 0x42ebf0 (ret 4): each object saves itself to the file reference.
    bool SaveObjectsToFileRef(void *fileRef) override;

    // The node-based containers are built in the constructor (cEdithObjectModuleSlice7.cpp).
    InteractionGroupMap mInteractionGroups[kLifeStageCount][kObjectFunctionCount]; // +0x8
    // Init (0x428650) ran and Shutdown (0x42bb40) has not.
    uint8_t mInitialized = 0;
    // Whether slots 79 and 107 look at the dialogs still to be shown (slots 80 and 81 set and read it).
    uint8_t mDialogChecksEnabled = 1;
    uint8_t mPadBeforeLoadVersion[2];
    int32_t mLoadVersion = -1;       // +0x1a0c: the format of the save slot 7 is loading; -1 outside a load
    uint32_t mLoadStep = 0;          // +0x1a10: slot 7's next step
    // The object index record ('ObjM' 1, a cITSPersistDBRecord) of the save being loaded, counted.
    cIGZUnknown *mObjectIndexRecord = nullptr;
    // The objects the load has still to read, a std::list in allocator service storage.
    List<void *> mUnreadObjects;
    uint8_t mPadBeforeObjects[4]; // the constructor leaves it as it was
    void **mObjectsBegin = nullptr;  // +0x1a24
    void **mObjectsEnd = nullptr;    // +0x1a28
    void **mObjectsEndCapacity = nullptr; // +0x1a2c
    // +0x1a30: a word per object number: a 16-bit value (slots 71 and 73) under 16 flag bits (slots 74 and 75).
    PointerVector<uint32_t> mObjectStates{};
    ObjectList mObjectList;          // +0x1a3c
    // The objects that block a lot change, counted: generic calls 10 and 11 add and remove one, message 0xde tells whether
    // there are none, and the control panel and the business price page ask slot 69.
    PointerVector<void *> mLotChangeBlockers{};
    PointerVector<int16_t> mPendingDeletes{}; // +0x1a50: object numbers slot 21 deletes (std::vector<short>)
    PointerVector<int16_t> mFlaggedForDelete{}; // +0x1a5c: object numbers slot 19 flagged (std::vector<short>)
    // +0x1a68: std::map<int guid, ServiceRefVector *>, the live instances of each definition (slots 22 and 34).
    TreeHeader mInstancesByGuid;
    PersonFaceList mPersons{};         // +0x1a70
    PersonFaceList mSelectablePersons{}; // +0x1a7c
    // The objects of kind 0x12 or 0xd, counted (slot 47; AddObject adds them).
    // UNKNOWN: what the two kinds (cTSObject::ObjectKind, definition field 9) are; nothing in src/ names them.
    PointerVector<void *> mObjectsOfKinds0d12{};
    PointerVector<void *> mRoutingSlots{}; // +0x1a94: cITSRoutingSlot pointers
    // The object dialogs waiting to be shown (slots 77 and 78 add them, slot 107 shows and drops them), counted.
    PointerVector<cIQueuedObjectDialog *> mObjectDialogs{};
    // Set while slot 107 runs a dialog, so it does not re-enter itself.
    uint8_t mShowingObjectDialog = 0; // +0x1aac
    uint8_t mPadBeforeModules[3];
    EdithModuleMap mEdithModules;    // +0x1ab0
    uint32_t mRefCount = 0;              // +0x1ad0
    TreeHeader mMessageIds;       // +0x1ad4: the MessageIdSet of the message target face
    TreeHeader mObjectGroupsById; // +0x1adc: std::map<int, cITSObjectGroup *> (slot 83)
    ObjectGroup *mObjectGroupsBegin = nullptr; // +0x1ae4: a vector's begin, end, capacity
    ObjectGroup *mObjectGroupsEnd = nullptr;
    ObjectGroup *mObjectGroupsEndCapacity = nullptr;
    // +0x1af0: std::unordered_map<int object id, std::unordered_set<uint32_t message id>>: what each object registered
    // handlers for (slots 58 and 59).
    ObjectMessageIdMap mObjectMessageIds;
    MessageHandlerMap mMessageHandlers; // +0x1b10
    cEdithObjectRoomConnectivityGraph *mRoomConnectivityGraph = nullptr; // +0x1b30

private:
    // Reads the routing slots (resource 100 of the definitions' constants package) behind those mRoutingSlots holds.
    void ReadRoutingSlots();
    // DoMessage's answer to 0xa3: the interactions of a definition's or an object's trees changed.
    void OnInteractionsChanged(cIGZMessage2Standard *message);
    // DoMessage's for any message of no meaning to the module itself: runs the trees registered for it.
    void RunMessageHandlers(cIGZMessage2Standard *message);
};
static_assert(sizeof(cEdithObjectModule::InteractionGroupMap) == 0x20, "InteractionGroupMap layout");
static_assert(sizeof(cEdithObjectModule::ObjectList) == 8, "ObjectList layout");
static_assert(sizeof(cEdithObjectModule::EdithModuleMap) == 0x20, "EdithModuleMap layout");
static_assert(sizeof(cEdithObjectModule::MessageHandlerMap) == 0x20, "MessageHandlerMap layout");
static_assert(sizeof(cEdithObjectModule) == 0x1b34, "cEdithObjectModule layout");
// The message target face (0xdc42b8) lies at +4, between the module's own table and the first member (+0x8).
static_assert(sizeof(cIEdithObjectModule) == 4 && sizeof(cIGZMessageTarget2) == 4, "cEdithObjectModule faces");
static_assert(offsetof(cEdithObjectModule, mInteractionGroups) == 0x8, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mDialogChecksEnabled) == 0x1a09, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mObjectsBegin) == 0x1a24, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mObjectStates) == 0x1a30, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mPendingDeletes) == 0x1a50, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mFlaggedForDelete) == 0x1a5c, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mInstancesByGuid) == 0x1a68, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mMessageIds) == 0x1ad4, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mObjectGroupsById) == 0x1adc, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mObjectList) == 0x1a3c, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mLotChangeBlockers) == 0x1a44, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mPersons) == 0x1a70, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mSelectablePersons) == 0x1a7c, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mObjectsOfKinds0d12) == 0x1a88, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mRoutingSlots) == 0x1a94, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mObjectDialogs) == 0x1aa0, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mShowingObjectDialog) == 0x1aac, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mEdithModules) == 0x1ab0, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mMessageHandlers) == 0x1b10, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mLoadVersion) == 0x1a0c, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mLoadStep) == 0x1a10, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mObjectIndexRecord) == 0x1a14, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mUnreadObjects) == 0x1a18, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mObjectMessageIds) == 0x1af0, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mRefCount) == 0x1ad0, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mObjectGroupsBegin) == 0x1ae4, "cEdithObjectModule layout");
static_assert(offsetof(cEdithObjectModule, mRoomConnectivityGraph) == 0x1b30, "cEdithObjectModule layout");

// The name the rest of the code uses for the module.
using ObjectRegistry = cEdithObjectModule;
