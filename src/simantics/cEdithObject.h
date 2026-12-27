#pragma once
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "simantics/TreeSim.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIEdithObjectAggregate; // sg/cObject.h
class cITSObjectFileRef;
struct ServiceRefVector; // simantics/ServiceRefVector.h

// Called back once per component by cIEdithObject::VisitComponents; only the callers implement it.
class cIEdithComponentVisitor : public cIGZUnknown {
public:
    virtual void Visit(cIEdithObjectAggregate *component, uint32_t first, uint32_t second) = 0; // 3
};

// The components an object is made of besides its SimAntics state (iid 0x9b25d760): each is an aggregate (the
// scene-graph object of sg/cObject.h is one) kept under an id.
class cIEdithObject : public cIGZUnknown {
public:
    virtual cITSTreeSim *GetTreeSim() = 0; // 3: the object's tree sim
    // 4: counted and kept under `id`; false when the id is taken
    virtual bool AddComponent(uint32_t id, cIEdithObjectAggregate *object) = 0;
    virtual bool QueryComponent(uint32_t id, uint32_t iid, void **out) = 0; // 5: the interface of the component `id`
    virtual bool QueryComponents(uint32_t iid, void **out) = 0;             // 6: the first component that answers `iid`
    virtual bool RemoveComponent(cIEdithObjectAggregate *object) = 0;       // 7: false when it is not one
    virtual bool RemoveComponentById(uint32_t id) = 0;                      // 8
    virtual bool VisitComponents(cIEdithComponentVisitor *visitor, uint32_t first, uint32_t second) = 0; // 9
    virtual bool CollectHelpers(ServiceRefVector *list) = 0; // 10: every component, counted, at the end of `list`
    // The component messages: each goes to every component in turn.
    virtual void OnRunStarting(uint32_t actor) = 0; // 11: aggregate slot 14, UpdateRequests
    virtual void OnResetMain() = 0;                 // 12: aggregate slot 9, EnsureLoaded
    virtual void OnResetComplete() = 0;             // 13: aggregate slot 10
};

// cEdithObject (1.18.0.187): a tree sim with components, the base of cTSObject (the object embeds it at +4). Most of
// its slots pass one message on to every component.
class cEdithObject : public cTSTreeSim, public cIEdithObject {
public:
    static constexpr uint32_t kVTable = 0xdd7930;
    static constexpr uint32_t kUnknownVTable = 0xdd79fc;
    static constexpr uint32_t kEdithVTable = 0xdd7a18;
    static constexpr uint32_t kSize = 0x80;
    static constexpr uint32_t kIidEdithObject = 0x9b25d760;

    struct Component {
        uint32_t mId;
        cRZAutoRefCount<cIEdithObjectAggregate> mObject;
    };

    cEdithObject(); // written into cTSObject's constructor by the original
    // Also inlined there; the deleting destructor 0x578ce0 is slot 3 of the +4 face.
    ~cEdithObject() noexcept override;

    // 0, 0x5792d0: kIidEdithObject answers the cIEdithObject face, other ids are the tree sim's.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return cTSTreeSim::AddRef(); }   // 1, 0x578d30
    uint32_t Release() override { return cTSTreeSim::Release(); } // 2, 0x579320

    void Detach() override; // 37, 0x579340: lets the components go, then the tree sim's

    // 38, 0x579210: offers a node to every component (the last answer stays in *result); whether one handled it.
    virtual uint8_t RunEdithNode(cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node, int32_t *result);
    virtual void AfterEdithNode(cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node); // 39, 0x5790e0
    // UNKNOWN: the components' slot 17, which does nothing in cObject; cTSObject::CancelAction calls it when it cancels with
    // `flag` 0.
    virtual void UnidentifiedSlot40();                        // 40, 0x578f90
    virtual void OnTreeSimInitialized();                      // 41, 0x578fc0: SetOwnerFlags
    virtual void DetachComponents();                          // 42, 0x5791e0: Detach; the components stay
    // 43, 0x579170: the components are placed (PlaceAndApply); one that answers true keeps the object from being reset.
    virtual uint8_t ShouldComponentsSkipReset(uint32_t flag);
    virtual void LoadOrQueueComponentModels();                // 44, 0x579050
    virtual uint8_t ObjectRemoved(uint32_t unused);           // 45, 0x578f50: whether a component answered true
    virtual void OnComponentsPhaseAdvance(uint32_t phase);    // 46, 0x579020: Activate
    // UNKNOWN: the components' slot 13, which does nothing in cObject; only vtables refer to it (no call in src/ or the xrefs).
    virtual void UnidentifiedSlot47();                        // 47, 0x579110
    virtual void LoadFromFileRef(cITSObjectFileRef *fileRef); // 48, 0x578ff0
    virtual void SaveComponentsToFileRef(cITSObjectFileRef *fileRef); // 49, 0x5791b0

    // The cIEdithObject face.
    bool AddComponent(uint32_t id, cIEdithObjectAggregate *object) override; // 4, 0x578d50
    bool QueryComponent(uint32_t id, uint32_t iid, void **out) override; // 5, 0x578e50
    bool QueryComponents(uint32_t iid, void **out) override; // 6, 0x578e90
    bool RemoveComponent(cIEdithObjectAggregate *object) override; // 7, 0x579290
    bool RemoveComponentById(uint32_t id) override; // 8, 0x579250
    bool VisitComponents(cIEdithComponentVisitor *visitor, uint32_t first, uint32_t second) override; // 9, 0x578e10
    bool CollectHelpers(ServiceRefVector *list) override; // 10, 0x578ed0
    void OnRunStarting(uint32_t actor) override; // 11, 0x579140
    void OnResetMain() override; // 12, 0x5790b0
    void OnResetComplete() override; // 13, 0x579080

    std::vector<Component> mComponents; // +0x74
};
static_assert(sizeof(cEdithObject) == cEdithObject::kSize, "cEdithObject layout");
static_assert(sizeof(cEdithObject::Component) == 8, "cEdithObject component layout");
static_assert(offsetof(cEdithObject, mComponents) == 0x74, "cEdithObject layout");

// Entry points of the hook table; those of the cIEdithObject face get the face (object + 0x70).
struct cEdithObjectAdapters {
    using Self = cEdithObject;
    using Face = cIEdithObject;
    static cEdithObject *__fastcall DeletingDestructor(Self *self, void *edx, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *edx, uint32_t iid, void **out);
    static uint32_t __fastcall AddRef(Self *self, void *);
    static uint32_t __fastcall Release(Self *self, void *);
    static void __fastcall Detach(Self *self, void *edx);
    static uint8_t __fastcall RunEdithNode(Self *self, void *edx, cTSTreeStackElem *frame,
                                           ifaces::cTSBehaviorNode *node, int32_t *result);
    static void __fastcall AfterEdithNode(Self *self, void *edx, cTSTreeStackElem *frame,
                                          ifaces::cTSBehaviorNode *node);
    static void __fastcall UnidentifiedSlot40(Self *self, void *edx);
    static void __fastcall OnTreeSimInitialized(Self *self, void *edx);
    static void __fastcall DetachComponents(Self *self, void *edx);
    static uint8_t __fastcall ShouldSkipReset(Self *self, void *edx, uint32_t flag);
    static void __fastcall LoadOrQueueModel(Self *self, void *edx);
    static uint8_t __fastcall ObjectRemoved(Self *self, void *edx, uint32_t unused);
    static void __fastcall OnPhaseAdvance(Self *self, void *edx, uint32_t phase);
    static void __fastcall UnidentifiedSlot47(Self *self, void *edx);
    static void __fastcall LoadFromFileRef(Self *self, void *edx, cITSObjectFileRef *fileRef);
    static void __fastcall SaveToFileRef(Self *self, void *edx, cITSObjectFileRef *fileRef);

    static bool __fastcall AddComponent(Face *face, void *edx, uint32_t id, cIEdithObjectAggregate *object);
    static bool __fastcall QueryComponent(Face *face, void *edx, uint32_t id, uint32_t iid, void **out);
    static bool __fastcall QueryComponents(Face *face, void *edx, uint32_t iid, void **out);
    static bool __fastcall RemoveComponent(Face *face, void *edx, cIEdithObjectAggregate *object);
    static bool __fastcall RemoveComponentById(Face *face, void *edx, uint32_t id);
    static bool __fastcall VisitComponents(Face *face, void *edx, cIEdithComponentVisitor *visitor, uint32_t first,
                                           uint32_t second);
    static bool __fastcall CollectHelpers(Face *face, void *edx, ServiceRefVector *list);
    static void __fastcall OnRunStarting(Face *face, void *edx, uint32_t actor);
    static void __fastcall OnResetMain(Face *face, void *edx);
    static void __fastcall OnResetComplete(Face *face, void *edx);
};
