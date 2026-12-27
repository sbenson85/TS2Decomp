#pragma once
// nTSSG::cAnimatable (lane 261127v): a scene graph object that plays animations (class 0x7d4f2bb8 of the TSSG COM
// director). It adds to cObject (sg/cObjectClass.h) a list of animation requests, the last animation's name and event
// pair, two ticks and a float the requests are timed by, the animation system, the transform the custom choreography
// queue is placed at, the look-at start limiter and an event listener, and a third interface, cIAnimatable
// (sg/cIAnimatable.h). cLocomotable and cPerson derive from it.
//
//   class cAnimatable : public cObject,                                      +0 (cObject's faces, data to +0x137)
//                       public virtual cIAnimatable,
//                       cAnimatable's data                                   +0x138..+0x1a3
//   then the virtual bases, each after a vtordisp: the aggregate +0x1a8, cIObject +0x1b0 (its vbptr +0x1b4),
//   cIAnimatable +0x1bc (its vbptr +0x1c0); 0x1c4.
//
// Our compiler gives the game's layout from this declaration (static_asserts in the .cpp; tests/sg_animatable_class.cpp
// checks the faces and the vbtables against the image's). The constructor 0x26b9d0, the destructor 0x26bc80, the
// deleting destructor 0x26be40 and the creator 0x2705e0 are ours, so every cAnimatable the game makes is ours with our
// vtables. cLocomotable and cPerson (still the game's) construct and destroy their cAnimatable part through the same
// hooks (most-derived flag 0) and keep their own vtables, which reach the game's bodies (hooked to the same adapters
// ours forward to).
//
// Depth (lane 261127v, the brief's fallback, as cObject's): the class, its vtables, its data and its construction are
// ours; the bodies stay where the earlier lanes wrote them (sg/cAnimatableFaces.h, the cAnimatableAdapters and the
// Animatable*Bodies groups, each taking `this` as the game hands it: the object, the placeable face +0x70, the persist
// face +0xc, the aggregate +0x1a8, cIObject +0x1b0 or cIAnimatable +0x1bc) and the overrides below hand them the pointer
// they expect. Turning those into members (and cAnimatableMembers into this class) is the remaining conversion, listed
// in docs/subsystems/animation.md (Lane 261127v).
#include "compgeom/CompGeom.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cAnimatableFaces.h"
#include "sg/cIAnimatable.h"
#include "sg/cObjectClass.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ifaces {
class GscObjectDefTable;
class GscObjectTable;
} // namespace ifaces
namespace nGZSceneDBAnim {
class cIAnimTimer;
class cIChoreoRequest;
} // namespace nGZSceneDBAnim

namespace nTSSG {
struct ReachState;
struct ReachNames;

// cObject's overrides of the cIObject and aggregate slots reach cAnimatable's tables by dominance (as in the game's
// tables, whose entries for those slots are cObject's thunks); C4250 only reports that.
#pragma warning(push)
#pragma warning(disable : 4250)
class cAnimatable : public cObject, public virtual cIAnimatable {
public:
    static constexpr uint32_t kClassId = 0x7d4f2bb8; // the director's class id; QueryInterface answers it with +0
    static constexpr size_t kSize = 0x1c4;
    static constexpr uint32_t kAggregateFace = 0x1a8;  // the aggregate (the vbtable's second entry)
    static constexpr uint32_t kObjectFace = 0x1b0;     // cIObject (the third)
    static constexpr uint32_t kAnimatableFace = 0x1bc; // cIAnimatable (the fourth)
    static constexpr uint32_t kNoTick = 0x7fffff00;    // the ticks' "unset"

    // 0x26b9d0 (ret 4: the most-derived flag): cObject's part, then the members as their initialisers have them.
    // Not inlined: the factory and the deleting destructor reach the hooked
    // body, as the game's do (and as their tests' stand-ins expect).
    __declspec(noinline) cAnimatable();
    // 0x26bc80: the animation system forgotten, the event listener released, then the members in reverse order (the
    // name, then the requests, each released) and cObject's part.
    __declspec(noinline) ~cAnimatable() override;

    // 0x2705e0 (cdecl, the director's factory): a new object, uncounted, as its cIObject face.
    static cIObject *__cdecl Create();

    // ---- primary table (+0): cObject's slots cAnimatable overrides ----
    uint8_t ReadFromStream(ifaces::cIGZIStream *stream) override; // 3 0x271dc0
    uint8_t WriteToStream(ifaces::cIGZOStream *stream) override;  // 4 0x274520

    // ---- primary table, slots 13-43 (the order of cAnimatableOwnVirtuals; what each does: sg/cIAnimatable.h) ----
    virtual void ReadRequest(ifaces::cIGZIStream *stream, uint32_t version, void **out);        // 13 0x275640
    virtual void WriteRequest(ifaces::cIGZOStream *stream, nGZSceneDBAnim::ChoreoFace *request);                      // 14 0x275df0
    virtual void ReadLookAtRequest(ifaces::cIGZIStream *stream, uint32_t version, void **out);  // 15 0x275890
    virtual void WriteLookAtRequest(ifaces::cIGZOStream *stream, nGZSceneDBAnim::ChoreoFace *request);                // 16 0x275f80
    virtual void ReadListedRequest(ifaces::cIGZIStream *stream, uint32_t version);              // 17 0x2753d0
    virtual void WriteListedRequest(ifaces::cIGZOStream *stream, cIAnimRequest *entry);         // 18 0x275a80
    virtual void RebindRequests();                                                              // 19 0x270fb0
    // 20 (0x2741c0): `request` cancelled when it has a node.
    virtual void CancelAttachedRequest(ifaces::cIChoreoRequest *request);
    virtual float EventFraction(nGZSceneDBAnim::cIAnimResource *animation, float speed, int32_t eventId);                  // 21 0x273d30
    virtual int32_t BlendMode(int32_t kind, nGZSceneDBAnim::cIAnimResource *animation);          // 22 0x26db80
    virtual int32_t ParseAnimSpec(const char *spec, cIGZString *name);                           // 23 0x26e2a0
    virtual int32_t MakeBlend(int32_t timeBase, int32_t offset, int32_t mode,
        nGZSceneDBAnim::cIAnimResource *animation, float blend, float weight,
                              float fade, uint32_t blendFlag, float speed, uint32_t fadeIn, uint32_t fadeOut,
                              void **blendOut);                                                  // 24 0x26e100
    virtual void AnimNameParts(cIGZString *prefix, cIGZString *gender, cIGZString *age);         // 25 0x26d150
    virtual void InteractionPrefixes(uint8_t objectFirst, cIGZString *first, cIGZString *second); // 26 0x26d320
    virtual void RefreshQueueNodes();                                                            // 27 0x274200
    virtual void SendEvent(const char *event);                                                   // 28 0x276060
    virtual uint32_t StartNamedAnimation(ifaces::cTSTreeStackElem *sim, const uint8_t *operands);                    // 29 0x276090
    virtual uint32_t PlayAnimation(ifaces::cTSTreeStackElem *sim, const uint8_t *operands);                          // 30 0x277cf0
    virtual uint32_t StartKeyedAnimation(ifaces::cTSTreeStackElem *sim, const uint8_t *operands);                    // 31 0x276ed0
    virtual uint32_t StopAnimations(ifaces::cTSTreeStackElem *sim, const uint8_t *operands);                         // 32 0x278b30
    virtual uint32_t StartLookAt(ifaces::cTSTreeStackElem *sim, const uint8_t *operands);                            // 33 0x279630
    virtual uint32_t Reach(ifaces::cTSTreeStackElem *sim, const uint8_t *operands);                                  // 34 0x27aae0
    virtual uint16_t BandCode(float first, float second, uint8_t flag);                          // 35 0x26e080
    virtual void EndRequest(cIAnimRequest *request, int32_t ticks, float blend);                 // 36 0x26be70
    virtual void ClearRequests();                                                                // 37 0x271c00
    virtual nGZCompGeom::Vec3 WorldPosition();                                                   // 38 0x270b60
    virtual float WorldHeading();                                                                // 39 0x2709e0
    virtual uint16_t AnimTableFor(ifaces::cITSPerson *person, uint16_t table, cIGZString *prefix, uint8_t alternate,
                                  uint8_t alternateTarget);                                      // 40 0x26e5d0
    virtual bool LookUpSimAnimation(cIGZString *name, uint32_t entry);                           // 41 0x26fea0
    virtual bool LookUpTableAnimation(uint32_t entry, cIGZString *name, const cIGZString *prefix, uint16_t table,
                                      ifaces::cITSObjectSelector *source);                      // 42 0x2702f0
    virtual bool LookUpPersonAnimation(uint32_t table, cIGZString *prefix, ifaces::cITSPerson *person, uint32_t entry,
        cIGZString *name,
                                       ifaces::cITSObjectSelector *source);                     // 43 0x26ec50

    // ---- cIGZUnknown: AddRef and Release stay cObject's (the game's slots are jumps to the same bodies) ----
    // 0x2740d0 (`this` = the persist face): cIAnimatable and the object answered, else cObject's.
    bool QueryInterface(uint32_t iid, void **out) override;

    // ---- persist face (+0xc) ----
    cPersistTypeInfo GetTypeInfo() override; // 4 (0x2751a0): cObject's

    // ---- cIPlaceable (+0x70) ----
    void SetFacing(const int32_t *facing, uint32_t apply) override;                                      // 3 0x272570
    void MoveTo(const float *point, float height, uint32_t apply) override;                              // 4 0x272fa0
    void PutInContainerSlot(ifaces::cTSObject *container, int32_t slot, uint32_t apply) override;        // 5 0x2725c0

    // ---- cIEdithObjectAggregate (+0x1a8) ----
    void Detach() override;                                                       // 6 0x273000
    uint8_t ObjectRemoved(uint32_t object) override;                             // 7 0x272210: ObjectRemoved
    void Activate(uint32_t unused) override;                                      // 12 0x272610
    void UpdateRequests(uint32_t word) override;                                 // 14 0x272680: UpdateRequests
    uint8_t RunPrimitive(void *elem, void *node, int32_t *result) override;       // 15 0x273150

    // ---- cIObject (+0x1b0) ----
    bool IsKindOf(uint32_t iid) override;                       // 25 0x274bc0
    void ResetOptions() override;                               // 77 0x270ca0
    uint8_t LoadModel(const char *name, uint8_t reload) override; // 78 0x26dca0
    void SyncPlacement(uint8_t apply) override;                 // 84 0x270570
    void ResetRootTransform() override;                         // 85 0x274250
    int32_t OnEvent(uint32_t kind, const char *event) override; // 86 0x273f20
    void OnPostEvent(const char *event) override;               // 87 0x273e60
    void ShiftTimes(uint32_t delta) override;                 // 88 0x26dbc0: ShiftTimes

    // ---- cIAnimatable (+0x1bc) ----
    nGZSceneDBAnim::ChoreoFace *MakeRequest(uint32_t kind, nGZSceneDBAnim::cIChoreoQueue *queue,
        ifaces::cTSTreeStackElem *sim,
                                            ifaces::cTSObject *owner, int16_t *target, const char *animation,
                                            nGZSceneDBAnim::cIAnimResource *resource, uint32_t unusedWord,
                                                int32_t offset, int32_t mode,
                                            int32_t channel, float fade, uint32_t side, uint32_t blendFlag, float speed,
                                            int32_t *outFlag, float facing, uint32_t unusedTag, uint32_t eventId,
                                            uint32_t fadeIn, uint32_t fadeOut, uint32_t interruptible,
                                                int32_t *blendModeOut,
                                            cIGZString *typeOut, uint32_t reportMissing, uint32_t strict) override;
    void QueueEvent(const char *animation, const char *tag, ifaces::cTSTreeStackElem *sim, ifaces::cTSObject *owner,
        int32_t tick,
                    int32_t priority, uint32_t found, uint32_t forward, uint32_t side, const char *type, int32_t flag,
                    uint32_t fadeIn, uint32_t fadeOut, uint32_t interruptible, uint32_t ownTrackType,
                        uint32_t validTargets, uint32_t targetsKind8,
                    uint32_t targetsKind7, uint32_t targetsKind9, uint32_t headerBit0,
                        uint32_t chain0, uint32_t chain1,
                    uint32_t chain2, uint32_t word, uint32_t code, uint32_t stateWasSet,
                        int32_t recordIndex, int32_t x,
                    int32_t y, int32_t z) override;
    void PushBack(cIAnimRequest *request) override;
    void Remove(cIAnimRequest *request) override;
    void SetUnidentified144(int32_t tick) override; // 4 (0x2748e0)
    void SetLastSyncTick(int32_t tick) override; // 5 (0x2748c0)
    void SetWalkEndPhase(float value) override; // 6 (0x274900, folded: the thunk 0x2748ea is shared)
    void SetLastAnimation(const uint32_t *pair, const char *name) override;
    void SetEventListener(cIGZUnknown *listener) override;
    bool CarryOutTransfer(cIAnimRequest *request) override;
    bool RestoreRequest(cIAnimRequest *saved) override;
    void PredictAnimation(const uint32_t *key, const char *nextName) override;
    uint32_t *AnimationKeyFor(uint32_t *key, cIAnimRequest *request) override;
    void PreloadAnimation(const uint32_t *key) override;
    cIAnimRequest *RequestAt(int32_t index) override;
    cIAnimRequest *FindByFlags(uint32_t flags) override;
    cIAnimRequest *Find(int32_t kind, int32_t flag, int32_t start) override;
    cIAnimRequest *FindByName(const char *name, uint32_t flags, uint8_t ignoreTopBits, uint8_t activeOnly,
                              uint32_t start) override;
    cIAnimRequest *AnimRequestFor(nGZSceneDBAnim::cIChoreoRequest *request) override;
    cIAnimRequest *TopRequest(int32_t kind) override;
    cIAnimRequest *BestRequest(int32_t kind) override;
    bool HasPendingRequestForBetty(uint32_t unused) override;
    int32_t IndexOf(cIAnimRequest *request) override;
    uint32_t Count() override;
    int32_t GetUnidentified144() override;   // 24 (0x26fc00, 4 bytes)
    int32_t GetLastSyncTick() override;   // 25 (0x26fbf0, 4 bytes)
    float GetWalkEndPhase() override;    // 26 (0x26fdc0, 4 bytes)
    uint32_t *EventPair() override;  // 27 (0x274080, 4 bytes)
    const char *LastAnimationName() override; // 28 (0x274090)
    nGZSceneDBAnim::cIEventKey *FindActionEvent(nGZSceneDBAnim::cIAnimResource *animation, float position, float speed,
                                                uint8_t atStart) override;
    void DumpChannels(uint32_t unused) override;

    // ---- non-virtual playback/look-at helpers (no layout or vtable impact) ----
    cIObject *OwnerObject();
    ifaces::cTSObject *OwnerSim();
    int32_t StackShort(int32_t which);
    cIAnimatable *Tracks();
    cAnimatableOwnVirtuals *OwnFace();
    void StopTrack(cIAnimRequest *track, uint32_t tick, float blend);
    uint32_t TableWordFor(void *person, uint32_t kind, cIGZString *prefix, uint32_t alternate,
                          uint32_t alternateTarget);
    bool LookUpByTableWord(uint32_t entry, cIGZString *name, cIGZString *prefix, uint32_t table, void *source);

    static cIAnimRequest *Track(void *track);
    static nGZSceneDBAnim::cIChoreoRequest *Controller(void *track);
    static bool Stopping(void *controller);

    // ---- per-subsystem helper methods (defined in their Animatable*.cpp) ----
    // AnimatableLookAt.cpp
    void ReportLookAt(void *sim, const cRZString &name, const cRZString &subject, uint32_t tick, uint32_t started);
    // AnimatablePlay.cpp
    void ChoosePlayName(void *sim, const uint8_t *op, void *simObject, cRZString &name);
    // AnimatableStop.cpp
    void ChooseStopName(void *sim, const uint8_t *op, ifaces::GscObjectDefTable *tables, ifaces::cTSObject *target,
                        void *simObject, void *secondSimObject, cRZString &name, cRZString &aux);
    // AnimatableStartAnimation.cpp
    int32_t CurrentStartTick();
    void TableObjectFromStack(ifaces::GscObjectTable *objects, cIGZUnknown *&out);
    int32_t ResolveStartTick(nGZSceneDBAnim::cIAnimTimer *clock, int32_t ticks, int32_t stored);
    template <bool Keyed> uint32_t RunStartAnimation(void *sim, const uint8_t *op);
    // AnimatableReach.cpp
    uint32_t ReachNameId(const char *name, cRZString &parsed);
    int32_t ReachFindTarget(ReachState &r);
    void ReachPlaceTarget(ReachState &r);
    void ReachResetPoseName(ReachState &r, cRZString &resetName);
    void ReachApproachName(ReachState &r, cRZString &stageName);
    void ReachStage(ReachState &r, int stage, ReachNames &names);
    void ReachRun(ReachState &r, ReachNames &names);

    // ---- data (the offsets cAnimatableMembers, sg/cAnimatableFaces.h, names; static_asserts in the .cpp) ----
    std::vector<AnimRequestRef> mRequests;         // +0x138: the request list, each entry counted
    // The last loop event's ticks (kNoTick when unset): the request's end estimate and its sync tick, stored by Update,
    // Reach and the event handlers; Play and StartAnimation start the next animation from them.
    int32_t mLastEndTick = static_cast<int32_t>(kNoTick); // +0x144
    int32_t mLastSyncTick = static_cast<int32_t>(kNoTick); // +0x148
    float mWalkEndPhase = 0.5f;                        // +0x14c
    uint32_t mEventPair[2] = {};                   // +0x150: the last animation's event pair (SetLastAnimation)
    cRZString mLastName;                           // +0x158: the last animation's name
    nGZSceneDBAnim::cISceneDBAnimSystem *mAnimSystem = nullptr; // +0x178: uncounted (ResetOptions)
    // +0x17c: the world transform cIObject 86 last took (cIObject 87 places the custom queue's skeleton at it).
    // The original constructor leaves it unset; cIObject 86 writes it before 87 reads it, so starting it zeroed is unseen.
    nGZSceneGraph::cRigidTransform mPlacedTransform{};
    // +0x198, +0x19c: StartLookAt's limiter (sg/AnimatableLookAt.h): the tick of the last start and how many starts
    // that tick has seen.
    uint32_t mLookAtTick = 0x80000100u;
    uint32_t mLookAtStarts = 0;
    cIGZUnknown *mEventListener = nullptr; // +0x1a0: counted (SetEventListener); QueueEvent tells it event names

private:
    // The pointers the bodies take as `this`, at cAnimatable's own offsets (as the game's vtordisp thunks hand them:
    // in a cLocomotable or cPerson the bodies still take these).
    void *Self() { return this; }
    void *PersistPtr() { return reinterpret_cast<uint8_t *>(this) + object_templates::kPersistFace; }
    void *PlaceablePtrA() { return static_cast<cIPlaceable *>(this); }
    void *AggregateFacePtr() { return reinterpret_cast<uint8_t *>(this) + kAggregateFace; }
    void *ObjectFacePtrA() { return reinterpret_cast<uint8_t *>(this) + kObjectFace; }
    void *AnimatableFacePtr() { return reinterpret_cast<uint8_t *>(this) + kAnimatableFace; }
};
#pragma warning(pop)

// The hooks' entry points for the bodies a compiler places differently (thiscall as __fastcall: `self` or the face in
// ecx, edx unused). The game's thunks hand each the face at cAnimatable's offset.
struct cAnimatableClassAdapters {
    // 0x2748e0 / 0x2748c0 (ret 4; `face` = cIAnimatable +0x1bc): the tick stored.
    static void __fastcall SetUnidentified144(void *face, void *, int32_t tick);
    static void __fastcall SetLastSyncTick(void *face, void *, int32_t tick);
    // 0x274090 (`face` = cIAnimatable): the last animation's name.
    static const char *__fastcall LastAnimationName(void *face, void *);
    // 0x2741c0 (ret 4; `object` = the object): primary 20.
    static void __fastcall CancelAttachedRequest(void *object, void *, void *target);
};

} // namespace nTSSG

// The constructor and destructor as our compiler emits them (thiscall; the constructor takes the most-derived flag and
// returns `this`, ret 4, as the game's does). The /alternatename names are in cAnimatable.cpp.
extern "C" const uint8_t cAnimatable_Constructor;
extern "C" const uint8_t cAnimatable_Destructor;
extern "C" const int cAnimatable_Anchor;
#pragma comment(linker, "/include:_cAnimatable_Anchor")
