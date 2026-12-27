#pragma once
// nTSSG::cAnimatable's side-face bodies (lane 261126y, cluster AN-AFACE; the interface: sg/cIAnimatable.h): the
// cIAnimatable (+0x1bc) and cIObject (+0x1b0) slots cAnimatable overrides with real work. cAnimatable is not yet our class
// (its constructor is another lane's), so the bodies take `this` as the game hands it, a face of a game object, and reach
// the object's other faces through its vbptr at +4 ({-4, aggregate, cIObject, cIAnimatable} relative to +4). The faces
// are virtual bases, so cLocomotable and cPerson move them: each class reaches a body through its own vtordisp thunk
// (`sub ecx,[ecx-4]`, then `sub ecx,N` for the derived classes), which brings `this` back to where the body expects it,
// the object + the face's offset in cAnimatable. The thunks are not hook points: the hooks
// (src/hook/tables/cAnimatableFaces.cpp) send each body's RVA to the adapter below.
//
// Layout (cAnimatable's, from the bodies): cObject's members (sg/cObject.h, cObjectMembers) from +0, cAnimatable's after
// them, then the virtual bases: the aggregate at +0x1a8, cIObject at +0x1b0, cIAnimatable at +0x1bc, each with its
// vtordisp in the word before it. Members not named here are not yet read by a written body.
#include "sg/cIAnimatable.h"
#include "sg/cObject.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cRZString; // rz/cRZString.h
struct cPersistTypeInfo;

namespace ifaces {
class GscObjectTable;
} // namespace ifaces

namespace nGZSceneDBAnim {
class cIAnimResource;    // sg/cAnimResourceConst.h
class cIChoreoQueue;     // sg/cIChoreoQueue.h
class cIChoreoRequestAnim;
class cISceneDBAnimSystem; // sg/cSceneDBAnimSystem.h
} // namespace nGZSceneDBAnim

namespace nTSSG {

// A request list entry: the request held counted through its cIGZUnknown (a virtual base, vbptr word 1), as the game's
// auto-reference does (sg/AnimatableRequestList.cpp). No move: growing the list copies (AddRef) then destroys (Release)
// the old entries, as the game's reallocating insert does.
struct AnimRequestRef {
    cIAnimRequest *mRequest = nullptr;
    explicit AnimRequestRef(cIAnimRequest *request);
    AnimRequestRef(const AnimRequestRef &other);
    // Counted: the new request taken (AddRef) before the old one is let go (Release); the same request left alone.
    // Erasing from the list shifts the entries down through it (cIAnimatable 3, 0x271c80).
    AnimRequestRef &operator=(const AnimRequestRef &other);
    ~AnimRequestRef();
};
static_assert(sizeof(AnimRequestRef) == 4);

struct cAnimatableMembers {
    static constexpr uint32_t kAggregateFace = 0x1a8;  // `this` of the aggregate bodies
    static constexpr uint32_t kObjectFace = 0x1b0;     // `this` of the cIObject bodies
    static constexpr uint32_t kAnimatableFace = 0x1bc; // `this` of the cIAnimatable bodies
    // +0x1a0, past this struct (cLocomotable's members begin at its end; sg/LocomotableFollow.h): an event listener
    // that cIAnimatable 1 tells each priority-0 event's animation name (its slot 3, a cIGZString). The constructor and
    // destructor (not yet ours) clear and read it; no writer of another value is known, so its class is not
    // established.
    static constexpr uint32_t kEventListener = 0x1a0;
    static constexpr uint32_t kSize = 0x1c4; // the factory's block

    cObjectMembers mObject; // +0: cObject's (the primary vfptr, the vbptr, ...)
    // +0x138: the request list, each entry counted (cIAnimatable 2 PushBack, 3 Remove, 14 RequestAt, 22 IndexOf, 23
    // Count; sg/AnimatableRequestList.cpp). The game's std::vector of counted references (its reallocating insert
    // 0x245830 is a library instantiation): ours is our std::vector, same layout (first, last, end).
    std::vector<AnimRequestRef> mRequests;
    // +0x144, +0x148: two ticks (kNoTick when unset) that cIObject 88 shifts with the requests' GetSyncTick; cIAnimatable 25
    // answers the second.
    int32_t mLastEndTick;
    int32_t mLastSyncTick;
    // +0x14c: a float cIAnimatable 26 answers; the stream carries it from version 13 (primary 3).
    float mWalkEndPhase;
    // +0x150, +0x154: a pair of words whose address cIAnimatable 27 answers; the stream carries them from version 16.
    uint32_t mEventPair[2];
    // +0x158: the last animation's name, a cRZString (rz/cRZString.h, 0x20 bytes) that cIAnimatable 7 assigns; bytes
    // here because this struct is an overlay of the game's object (the constructor is not yet ours).
    uint8_t mAnimatableTail[0x178 - 0x158];
    // +0x178: the animation system (service 0xbafeed76, interface 0xfafeed6c), uncounted: ResetOptions stores the service's
    // answer and releases its own reference.
    nGZSceneDBAnim::cISceneDBAnimSystem *mAnimSystem;
    // +0x17c: the object's world transform as cIObject 86 last took it (after the queue's update); cIObject 87 hands it
    // to the custom choreography queue (its PlaceSkeletonAt).
    nGZSceneGraph::cRigidTransform mPlacedTransform;

    static cAnimatableMembers *FromFace(void *face, uint32_t offset)
    {
        return reinterpret_cast<cAnimatableMembers *>(static_cast<uint8_t *>(face) - offset);
    }
    // cObject's bodies take the object + cObjectMembers::kObjectFace.
    void *CObjectFace() { return reinterpret_cast<uint8_t *>(this) + cObjectMembers::kObjectFace; }
    // cObject's aggregate bodies take the object + 0x13c (where cObject alone has its aggregate face; in cAnimatable the
    // word is inside mRequests, and the bodies only subtract it).
    void *CObjectAggregate() { return reinterpret_cast<uint8_t *>(this) + 0x13c; }
    cAnimatableOwnVirtuals *Primary() { return reinterpret_cast<cAnimatableOwnVirtuals *>(this); }
    cIObject *Object() { return mObject.Face(); } // through the vbptr (word 2)
    void *EventListener() { return *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(this) + kEventListener); }
    ::cRZString &LastAnimationName() { return *reinterpret_cast<::cRZString *>(mAnimatableTail); }
    cIAnimatable *Animatable() { return mObject.FaceAt<cIAnimatable>(3); } // through the vbptr (word 3)
    nGZSceneDBAnim::cIChoreoQueue *AnimatedQueue();
    void RefreshAfterPlacement(uint32_t apply);
    // Per-subsystem helper methods (defined in their Animatable*.cpp).
    void UpdateRequest(cIAnimRequest *request, uint32_t word);
    void RebindRequest(cIAnimRequest *request, nGZSceneDBAnim::cIChoreoRequestAnim *anim,
                       ifaces::GscObjectTable *objects, nGZSceneDBAnim::cIChoreoQueue *queue, cIGZUnknown *selfNode,
                       uint32_t index);
    void ReportMissingAnimation(nGZSceneDBAnim::cIChoreoQueue *queue);
    void FindCustomQueue(void *&outQueue);
};
static_assert(sizeof(std::vector<AnimRequestRef>) == 12);
static_assert(offsetof(cAnimatableMembers, mRequests) == 0x138 && offsetof(cAnimatableMembers, mLastEndTick) == 0x144);
static_assert(offsetof(cAnimatableMembers, mLastSyncTick) == 0x148 && offsetof(cAnimatableMembers, mAnimSystem) == 0x178);
static_assert(offsetof(cAnimatableMembers, mPlacedTransform) == 0x17c);
static_assert(offsetof(cAnimatableMembers, mWalkEndPhase) == 0x14c && offsetof(cAnimatableMembers, mEventPair) == 0x150);

namespace animatable_faces {

// The hooks' entry points (thiscall bodies as __fastcall: `face` in ecx, edx unused).
struct cAnimatableAdapters {
    // ---- cIEdithObjectAggregate (+0x1a8) ----
    // 7 (0x272210): an object going away. With an owner: for `object` null or the owner itself, every request cleared
    // (own slot 37) and the animated face's queue enabled; for another object, every request's references to its id
    // dropped (slot 0x60 when it was the request's only target, the 0xa8 target set to -99, 0xdc cleared, and a request
    // placed relative to it (0xd4) has its choreography request's placement made world-relative and the pair reset).
    // Then cObject's slot 7 (false).
    static uint8_t __fastcall ObjectRemoved(void *face, void *, ifaces::cTSObject *object);
    // sg/AnimatableObjectSlots.cpp (lane 261127l):
    // 6 (0x273000): every request cleared (own slot 37); the animated face's queue, when it has one and the scene graph
    // system has an animation manager, stopped (Stop(false)) and taken off the manager when it holds it; then cObject's
    // Detach.
    static void __fastcall Detach(void *face, void *);
    // 12 (0x272610): the owner's name asked for (and dropped), cObject's Activate, then own slot 19.
    static void __fastcall Activate(void *face, void *, uint32_t unused);
    // 15 (0x273150): the animation primitives (opcodes 0x69-0x6c, 0x6e, 0x74) answered by own slots 29-34 (`*result`
    // their answer, true); the rest handed to cObject's RunPrimitive. PlayAnimation (0x6a) and Reach (0x74) first ask
    // the globals' field 20 (its slot 14, bit 0): without it the owner's slot 102 and `*result` = 2 (true); with it the
    // owner's slot 103, then the primitive.
    static uint8_t __fastcall RunPrimitive(void *face, void *, void *elem, void *node, int32_t *result);
    // sg/AnimatableUpdate.cpp (lane 261127q):
    // 14 (0x272680; thunk 0x272674): the tick's request update. The animated face's choreography queue brought up to its
    // manager's clock (the owner's walk-pending flag cleared when it holds no request), then every request from the last:
    // a playing one retimed to the owner's animation speed attribute, its look-at told to the person, its open end placed
    // once synced; a done one given its end, the queue updated with outlets and cleared of done requests, and the request
    // removed (a flagged kind with an open end stays). Then cObject's 14 (the image's shared empty body).
    static void __fastcall UpdateRequests(void *face, void *, uint32_t word);

    // ---- cIPlaceable (+0x70; cObject's own bodies take the same face) ----
    // 3 / 5 / 4 (0x272570, 0x2725c0, 0x272fa0): the owner's name asked for (and dropped), cObject's body, then for
    // `apply` own slot 27 (the queue's nodes refreshed).
    static void __fastcall SetFacing(void *placeable, void *, const int32_t *facing, uint32_t apply);
    static void __fastcall PutInContainerSlot(void *placeable, void *, ifaces::cTSObject *container, int32_t slot,
                                              uint32_t apply);
    static void __fastcall MoveTo(void *placeable, void *, const float *point, float height, uint32_t apply);

    // ---- primary (+0) ----
    static void __fastcall ClearRequests(void *object, void *); // 37  0x271c00
    // 19 (0x270fb0; lane 261127q, sg/AnimatableRebind.cpp): see cIAnimatable's RebindRequests.
    static void __fastcall RebindRequests(void *object, void *);
    // sg/AnimatableStream.cpp (lane 261127l): 3 (0x271dc0) the object read back from a stream (kind 0x7d4f2bb8, versions
    // 8-16); true when it was.
    static uint8_t __fastcall ReadFromStream(void *object, void *, ifaces::cIGZIStream *stream);
    // sg/AnimatableRequestStream.cpp (lane 261127n; see cAnimatableOwnVirtuals): 4 (0x274520) the inverse of 3, and
    // the requests each listed entry carries.
    static uint8_t __fastcall WriteToStream(void *object, void *, ifaces::cIGZOStream *stream);
    static void __fastcall ReadRequest(void *object, void *, ifaces::cIGZIStream *stream, uint32_t version,
                                       void **out);                                                  // 13 0x275640
    static void __fastcall WriteRequest(void *object, void *, ifaces::cIGZOStream *stream, void *request); // 14 0x275df0
    static void __fastcall ReadLookAtRequest(void *object, void *, ifaces::cIGZIStream *stream, uint32_t version,
                                             void **out);                                            // 15 0x275890
    static void __fastcall WriteLookAtRequest(void *object, void *, ifaces::cIGZOStream *stream,
                                              void *request);                                       // 16 0x275f80
    static void __fastcall ReadListedRequest(void *object, void *, ifaces::cIGZIStream *stream,
                                             uint32_t version);                                     // 17 0x2753d0
    static void __fastcall WriteListedRequest(void *object, void *, ifaces::cIGZOStream *stream,
                                              cIAnimRequest *entry);                                // 18 0x275a80
    // sg/AnimatableSmallSlots.cpp. 27 (0x274200): the owner's name asked for (and dropped), then the animated face's
    // queue (when there is one) told to refresh its nodes (cIChoreoQueue 35).
    static void __fastcall RefreshQueueNodes(void *object, void *);
    // 28 (0x276060): the object's cIObject OnEvent(0, event) then OnPostEvent(event).
    static void __fastcall SendEvent(void *object, void *, const char *event);

    // ---- the persist face (+0xc; every face's QueryInterface and GetTypeInfo thunk lands here) ----
    // 0x2740d0: cIAnimatable (the face through the vbptr) and 0x7d4f2bb8 (the object) answered, counted through the
    // aggregate; any other iid cObject's (0x2639b0). False, nothing written, for a null `out`.
    static bool __fastcall QueryInterface(void *persist, void *, uint32_t iid, void **out);
    // 0x2751a0: cObject's (0x269c30).
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *persist, void *, cPersistTypeInfo *out);
    // sg/AnimatableBlendChoice.cpp:
    static int32_t __fastcall BlendMode(void *object, void *, int32_t kind,
                                        nGZSceneDBAnim::cIAnimResource *animation);           // 22  0x26db80
    static uint16_t __fastcall BandCode(void *object, void *, float first, float second, uint8_t flag); // 35  0x26e080
    // sg/AnimatableMakeBlend.cpp (see cAnimatableOwnVirtuals):
    static int32_t __fastcall MakeBlend(void *object, void *, int32_t timeBase, int32_t offset, int32_t mode,
                                        void *animation, float start, float end, float hold, uint32_t loops,
                                        float speed, uint32_t fadeIn, uint32_t fadeOut, void **blendOut); // 24 0x26e100
    // sg/AnimatableAnimNames.cpp (see cAnimatableOwnVirtuals):
    static int32_t __fastcall ParseAnimSpec(void *object, void *, const char *spec, cIGZString *name); // 23 0x26e2a0
    static void __fastcall AnimNameParts(void *object, void *, cIGZString *prefix, cIGZString *gender,
                                         cIGZString *age);                                            // 25 0x26d150
    static void __fastcall InteractionPrefixes(void *object, void *, uint8_t objectFirst, cIGZString *first,
                                               cIGZString *second);                                   // 26 0x26d320
    // sg/AnimatablePlacement.cpp (see cAnimatableOwnVirtuals). Slot 38 returns its 12 bytes through the hidden
    // pointer `out` (returned).
    static nGZCompGeom::Vec3 *__fastcall WorldPosition(void *object, void *, nGZCompGeom::Vec3 *out); // 38 0x270b60
    static float __fastcall WorldHeading(void *object, void *);                                       // 39 0x2709e0
    // sg/AnimatableObjectSlots.cpp (see cAnimatableOwnVirtuals):
    static float __fastcall EventFraction(void *object, void *, nGZSceneDBAnim::cIAnimResource *animation, float speed,
                                          int32_t eventId); // 21 0x273d30
    // sg/AnimatableAnimLookup.cpp (see cAnimatableOwnVirtuals):
    static uint32_t __fastcall AnimTableFor(void *object, void *, void *person, uint32_t table, cIGZString *prefix,
                                            uint32_t alternate, uint32_t alternateTarget); // 40 0x26e5d0
    static bool __fastcall LookUpSimAnimation(void *object, void *, cIGZString *name, uint32_t entry); // 41 0x26fea0
    static bool __fastcall LookUpTableAnimation(void *object, void *, uint32_t entry, cIGZString *name,
                                                const cIGZString *prefix, uint16_t table, void *source); // 42 0x2702f0
    static bool __fastcall LookUpPersonAnimation(void *object, void *, uint32_t table, cIGZString *prefix, void *person,
                                                 uint32_t entry, cIGZString *name, void *source); // 43 0x26ec50
    // sg/AnimatableLifetime.cpp. 0 (0x26be40): the destructor (0x26bc80, not yet ours), then the 0x1c4-byte block freed
    // for flag bit 0; returns the object.
    static void *__fastcall DeletingDestructor(void *object, void *, uint32_t flags);
    // 0x2705e0 (__cdecl; the class factory for 0x7d4f2bb8, src/rz/COMDirectorData.cpp): a new object (0x1c4 bytes,
    // the constructor 0x26b9d0 as most derived), answered as its cIObject face; null when none was made.
    static cIObject *__cdecl Create();

    // ---- cIAnimatable (+0x1bc), the request list (sg/AnimatableRequestList.cpp) ----
    static void __fastcall PushBack(void *face, void *, cIAnimRequest *request);                // 2   0x26bf00
    static void __fastcall Remove(void *face, void *, cIAnimRequest *request);                  // 3   0x271c80
    static cIAnimRequest *__fastcall RequestAt(void *face, void *, int32_t index);              // 14  0x26d530
    static cIAnimRequest *__fastcall FindByFlags(void *face, void *, uint32_t flags);           // 15  0x26d5c0
    static cIAnimRequest *__fastcall Find(void *face, void *, int32_t kind, int32_t flag, int32_t start); // 16 0x26db00
    static cIAnimRequest *__fastcall FindByName(void *face, void *, const char *name, uint32_t flags,
                                                uint8_t ignoreTopBits, uint8_t activeOnly, uint32_t start); // 17 0x26d9a0
    static cIAnimRequest *__fastcall AnimRequestFor(void *face, void *, void *request);         // 18  0x26d550
    static cIAnimRequest *__fastcall TopRequest(void *face, void *, int32_t kind);              // 19  0x26d850
    static int32_t __fastcall IndexOf(void *face, void *, cIAnimRequest *request);              // 22  0x270c40
    static uint32_t __fastcall Count(void *face, void *);                                       // 23  0x2721e0
    // cIObject 88 (0x26dbc0, `face` the cIObject face): the times moved by `delta`.
    static void __fastcall ShiftTimes(void *face, void *, int32_t delta);
    // 25 (0x274bc0; sg/AnimatableSmallSlots.cpp): true for cIAnimatable, else cObject's (0x2673d0).
    static bool __fastcall IsKindOf(void *face, void *, uint32_t iid);

    // ---- cIAnimatable (+0x1bc) ----
    // 0 (0x26bfc0; sg/AnimatableMakeRequest.cpp): see cIAnimatable::MakeRequest.
    static nGZSceneDBAnim::ChoreoFace *__fastcall MakeRequest(
        void *face, void *, uint32_t kind, nGZSceneDBAnim::cIChoreoQueue *queue, void *sim, ifaces::cTSObject *owner,
        int16_t *target, const char *animation, void *resource, uint32_t unusedWord, int32_t offset, int32_t mode,
        int32_t channel, float fade, uint32_t side, uint32_t blendFlag, float speed, int32_t *outFlag, float facing,
        uint32_t unusedTag, uint32_t eventId, uint32_t fadeIn, uint32_t fadeOut, uint32_t interruptible,
            int32_t *blendModeOut,
        cIGZString *typeOut, uint32_t reportMissing, uint32_t strict);
    // 10 (0x273830; sg/AnimatableRestoreRequest.cpp): see cIAnimatable::RestoreRequest.
    static bool __fastcall RestoreRequest(void *face, void *, cIAnimRequest *saved);
    // 9 (0x274c20; sg/AnimatableCarry.cpp): see cIAnimatable::CarryOutTransfer.
    static bool __fastcall CarryOutTransfer(void *face, void *, cIAnimRequest *request);
    static cIAnimRequest *__fastcall BestRequest(void *face, void *, int32_t kind);           // 20  0x26d630
    static bool __fastcall HasPendingRequestForBetty(void *face, void *, uint32_t unused);     // 21  0x2718e0
    // sg/AnimatableEventSlots.cpp (see cIAnimatable). 1 (0x26cae0): the event's track recorded (RecordAnimationTrack,
    // every word as given); first, for priority 0, the listener at +0x1a0 (when set) told the animation's name.
    static void __fastcall QueueEvent(void *face, void *, const char *animation, const char *tag, void *sim,
                                      ifaces::cTSObject *owner, int32_t tick, int32_t priority, uint32_t found,
                                      uint32_t forward, uint32_t side, const char *type, int32_t flag, uint32_t fadeIn,
                                      uint32_t fadeOut, uint32_t interruptible, uint32_t ownTrackType,
                                          uint32_t validTargets,
                                      uint32_t targetsKind8, uint32_t targetsKind7,
                                          uint32_t targetsKind9, uint32_t headerBit0,
                                      uint32_t chain0, uint32_t chain1,
                                          uint32_t chain2, uint32_t word, uint32_t code,
                                      uint32_t stateWasSet, int32_t recordIndex, int32_t x, int32_t y, int32_t z);
    static nGZSceneDBAnim::cIEventKey *__fastcall FindActionEvent(void *face, void *,
                                                                  nGZSceneDBAnim::cIAnimResource *animation,
                                                                  float position, float speed,
                                                                  uint8_t atStart);       // 29  0x26fdd0
    static void __fastcall DumpChannels(void *face, void *, uint32_t unused);             // 30  0x26faf0
    // sg/AnimatableSmallSlots.cpp. 7 (0x274970): see cIAnimatable::SetLastAnimation.
    static void __fastcall SetLastAnimation(void *face, void *, const uint32_t *pair, const char *name);
    // 8 (0x274860): see cIAnimatable::SetEventListener.
    static void __fastcall SetEventListener(void *face, void *, cIGZUnknown *listener);
    // 11 (0x2752d0) and 12 (0x2751f0): see cIAnimatable::PredictAnimation and AnimationKeyFor.
    static void __fastcall PredictAnimation(void *face, void *, const uint32_t *key, const char *nextName);
    static uint32_t *__fastcall AnimationKeyFor(void *face, void *, uint32_t *key, cIAnimRequest *request);
    // 13 (0x26ded0; lane 261127q, sg/AnimatablePreload.cpp): see cIAnimatable::PreloadAnimation.
    static void __fastcall PreloadAnimation(void *face, void *, const uint32_t *key);

    // ---- cIObject (+0x1b0) ----
    // 77 (0x270ca0): cObject's ResetOptions, then the object's animation set up: a custom choreography queue (skip flag
    // 0xf) added as an extension and to the scene graph system's animation manager, three choreography handlers
    // (classes 0xa9de6c9c, 0x68ece76a, 0xc8ebf859) and a custom event handler attached to it, and the animation system
    // service kept (uncounted) in mAnimSystem.
    static void __fastcall ResetOptions(void *face, void *);
    // 78 (0x26dca0): cObject's LoadModel, around it the animated face's IK targets cleared and (when the face has none
    // after) collected again; `reload` also ends and removes every request first and empties the face's queue.
    static uint8_t __fastcall LoadModel(void *face, void *, const char *name, uint8_t reload);
    // 85 (0x274250): cObject's ResetRootTransform, then (with a choreography queue extension) a request for the pose
    // "o-generic-resettozero-pose" made and pushed on the list.
    static void __fastcall ResetRootTransform(void *face, void *);
    // 84 (0x270570; sg/AnimatableEventSlots.cpp): the owner's name asked for (and dropped), cObject's SyncPlacement,
    // then the object's event "ForceToEdithLocation" (primary 28).
    static void __fastcall SyncPlacement(void *face, void *, uint8_t apply);
    // sg/AnimatableObjectSlots.cpp. 86 (0x273f20), before a primitive runs: for a non-zero `kind` the animated face's
    // queue brought up to the animation timer's ticks (Update(ticks, 0, 1, 0, 2), then CancelDone) when its manager
    // has a timer; then the object's world transform kept in mPlacedTransform. Answers 0.
    static int32_t __fastcall OnEvent(void *face, void *, uint8_t kind, const char *event);
    // 87 (0x273e60), after it: the custom choreography queue extension's skeleton placed at mPlacedTransform.
    static void __fastcall OnPostEvent(void *face, void *, const char *event);
};

} // namespace animatable_faces
} // namespace nTSSG
