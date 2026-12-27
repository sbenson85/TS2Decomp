#pragma once
// nTSSG::cIAnimatable (lane 261126y, cluster AN-AFACE): the animatable object's interface, the third virtual base of
// cAnimatable (its table 0xdb10c0 at cAnimatable +444 = 0x1bc; cLocomotable and cPerson move it with their vtordisp
// thunks). QueryInterface answers it for iid 0x5d4f2bc3 (cAnimatable 0x2740d0). Its vtable at +0 (slot 0 first, no
// cIGZUnknown slots) and its vbptr at +4 (vbtable 0xdb1154: the aggregate, then cIObject): cIObject is its virtual base.
// It keeps the object's list of animation requests (cIAnimRequest) and makes new ones. Names are ours (the RTTI has none), from the bodies and their callers; slots no written body calls or implements keep
// placeholders. RVAs are 1.18.0.187; each slot gives cAnimatable's body (behind the thunk vf444_<slot>).
//
// Also here: cAnimatable's own primary virtuals after cObject's (slots 13-43 of the primary table 0xdb0d14).
#include "sg/cObject.h"

#include <cstdint>

class cIGZString;
class cRZString;
namespace ifaces {
class cIChoreoRequest;
class cITSObjectSelector;
class cITSPerson;
class cTSTreeStackElem;
}

namespace nGZSceneDBAnim {
struct ChoreoFace;   // sg/cChoreoHandler.h
class cIAnimResource; // sg/cAnimResourceConst.h
class cIChoreoRequest; // sg/cIChoreoRequest.h
class cIChoreoQueue; // sg/cIChoreoQueue.h
class cIEventKey;    // sg/cEventKey.h

// The event listener's interface. Its class is not established.
class cIAnimEventListener : public cIGZUnknown {
public:
    // UNKNOWN: QueueEvent hands it the animation's name (no body known).
    virtual void UnidentifiedSlot3(const cIGZString *name) = 0;
};
} // namespace nGZSceneDBAnim
namespace nGZCompGeom {
struct Vec3; // compgeom/CompGeom.h
} // namespace nGZCompGeom

namespace nTSSG {

class cIAnimRequest; // sg/cIAnimRequest.h

class cIAnimatable : public virtual cIObject {
public:
    static constexpr uint32_t kIid = 0x5d4f2bc3;

    // 0 (0x26bfc0, lane 261126ag; src/sg/AnimatableMakeRequest.cpp): the animation `animation` (or `resource`, when
    // given) attached to `queue` as a choreography request, its event queued (slot 1) and, for an animation that wants
    // IK, its target looked up by the object id `*target`. Returns the request's face (its vtable at +0, its vbptr at
    // +4: word 2 its cIChoreoRequest), uncounted; null when none was made (no animation found). `kind` picks the type
    // string handed to `typeOut` and the event ("int"/"old" for 0, "obj" 1, "si?" 2, "o??" 3, "r?m" 5 by `channel`);
    // `*outFlag` 1 becomes 3 (the animation has its slot 23 answer) or 2. The flags are read by their low byte.
    // `unusedWord` and `unusedTag` are not read. Throws (a short) with `strict` on a zero speed or IK it cannot resolve.
    virtual nGZSceneDBAnim::ChoreoFace *
    MakeRequest(uint32_t kind, nGZSceneDBAnim::cIChoreoQueue *queue, ifaces::cTSTreeStackElem *sim,
        ifaces::cTSObject *owner,
                int16_t *target, const char *animation, nGZSceneDBAnim::cIAnimResource *resource, uint32_t unusedWord,
                    int32_t offset, int32_t mode,
                int32_t channel, float fade, uint32_t side, uint32_t blendFlag, float speed, int32_t *outFlag,
                float facing, uint32_t unusedTag, uint32_t eventId, uint32_t fadeIn, uint32_t fadeOut,
                    uint32_t interruptible,
                int32_t *blendModeOut, cIGZString *typeOut, uint32_t reportMissing, uint32_t strict) = 0;
    // 1 (0x26cae0, 30 words): queues an event for an animation (sg/AnimatableEvents.h, QueueAnimEvent; MakeRequest).
    // The eight words from `validTargets` are the animation's answers (MakeRequest: its slots 52, 50(8), 50(7), 50(9), 53,
    // 55(0), 55(1), 55(2)), `word` its slot 17 object's slot 13; nodeIndex, treeId, onObjectId the sim's stack element's (slots 14, 9, 5).
    // They are what AnimTrackRecord keeps at +0x60 (sg/AnimTrackRecords.h).
    virtual void QueueEvent(const char *animation, const char *tag, ifaces::cTSTreeStackElem *sim,
        ifaces::cTSObject *owner, int32_t tick,
                            int32_t priority, uint32_t found, uint32_t forward, uint32_t side, const char *type,
                            int32_t flag, uint32_t fadeIn, uint32_t fadeOut, uint32_t interruptible,
                                uint32_t ownTrackType,
                            uint32_t validTargets, uint32_t targetsKind8,
                                uint32_t targetsKind7, uint32_t targetsKind9,
                                uint32_t headerBit0,
                            uint32_t chain0, uint32_t chain1,
                                uint32_t chain2, uint32_t word, uint32_t code,
                            uint32_t stateWasSet, int32_t recordIndex, int32_t nodeIndex, int32_t treeId, int32_t onObjectId) = 0;
    virtual void PushBack(cIAnimRequest *request) = 0;   // 2 (0x26bf00): the request at the back of the list, counted
    virtual void Remove(cIAnimRequest *request) = 0;     // 3 (0x271c80): the request taken out of the list
    // 4-6 (lane 261127v): the last request's end tick (+0x144; GetUnidentified144 / SetUnidentified144 are its
    // Get/SetLastEndTick) and sync tick (+0x148; cIObject 88 shifts them) and the float (+0x14c) stored. 4
    // 0x2748e0, 5 0x2748c0; 6 0x274900 (reached through the thunk 0x2748ea, which cDiffusionLightExtension shares).
    virtual void SetUnidentified144(int32_t tick) = 0;
    virtual void SetLastSyncTick(int32_t tick) = 0;
    virtual void SetWalkEndPhase(float value) = 0;
    // 7 (0x274970; lane 261127n, sg/AnimatableSmallSlots.cpp): the last animation's event pair (+0x150, +0x154, second
    // word first) and name (the cRZString at +0x158; empty for a null `name`) stored.
    virtual void SetLastAnimation(const uint32_t *pair, const char *name) = 0;
    // 8 (0x274860; lane 261127n): the event listener at +0x1a0 set, counted (the new one taken before the old one is
    // released; nothing done for the one already held).
    virtual void SetEventListener(cIGZUnknown *listener) = 0;
    // 9 (0x274c20; lane 261127q, sg/AnimatableCarry.cpp): carries out a take (status 0x65) or put (0x66) request: the
    // request's object (GetObjectId) taken from its source container (GetTargetId, slot GetTargetSlot) into the owner's carrying
    // slot (flag bit 0), or put from it into a target container (GetTargetId, slot GetTargetSlot) or onto the floor ahead of
    // the owner. True when done (status 0x67 taken, 0x68 put); false for a negative, done or unknown status, or a
    // failed check (status -0x94 then -99). Tentative name.
    virtual bool CarryOutTransfer(cIAnimRequest *request) = 0;
    // 10 (0x273830, lane 261126ag; src/sg/AnimatableRestoreRequest.cpp): a saved request (read back with a lot) made
    // again: its spec parsed (primary 23), its object found by id (GetObjectId; status -99 when gone), that object's
    // cIAnimatable and animated face (status -149 when either is missing), a request made (slot 0, kind 5) and a new
    // cIAnimRequest carrying the saved values pushed onto the object's list, its animation preloaded. False for a
    // negative status (GetStatus) or any failure; true when done or when the spec names no animation.
    virtual bool RestoreRequest(cIAnimRequest *saved) = 0;
    // 11 (0x2752d0; lane 261127n, sg/AnimatableSmallSlots.cpp): when the scene graph system's gate (its slot 71) is on
    // and both the last animation's key (+0x150) and `key` are set, the step from the last animation to `key` (named
    // `nextName`) recorded with the animation system (+0x178, RecordPredictive).
    virtual void PredictAnimation(const uint32_t *key, const char *nextName) = 0;
    // 12 (0x2751f0; lane 261127n): the animation key of `request` written to key[0], key[1]; returns `key`. Like slot
    // 11, the step to it is recorded, here only for a request with an animation whose flag bit 1 is clear.
    virtual uint32_t *AnimationKeyFor(uint32_t *key, cIAnimRequest *request) = 0;
    // 13 (0x26ded0; lane 261127q, sg/AnimatablePreload.cpp): when the scene graph system's gate (its slot 72) is on, the
    // keys the animation system has recorded after `key` (FindPredictive, up to the first empty one) are looked up
    // (FindResource) and each one not loaded is queued with the persist system as an ANIM resource.
    virtual void PreloadAnimation(const uint32_t *key) = 0;
    // The finders below (lane 261127c; sg/AnimatableRequestList.cpp) walk the list through slots 23 and 14 and answer the
    // first match, uncounted, or null.
    virtual cIAnimRequest *RequestAt(int32_t index) = 0; // 14 (0x26d530): the list's request at `index`, uncounted
    // 15 (0x26d5c0): the first request whose GetFlags is `flags`.
    virtual cIAnimRequest *FindByFlags(uint32_t flags) = 0;
    // 16 (0x26db00): the first request from `start` whose GetAnimType is `kind` and whose flag bit 0 is the low byte of
    // `flag` (HasPendingRequestForBetty passes kind 4, flag 0 or 1).
    virtual cIAnimRequest *Find(int32_t kind, int32_t flag, int32_t start) = 0;
    // 17 (0x26d9a0): the first request from `start` whose flags match `flags` (bits 29-31 ignored with `ignoreTopBits`)
    // and whose animation is `name` (case-insensitive); with `activeOnly`, only one whose GetSyncTick is unset and whose
    // choreography request is neither running nor done, and either repeats or has not reached its end (Progress below
    // ProgressEnd - 1e-6).
    virtual cIAnimRequest *FindByName(const char *name, uint32_t flags, uint8_t ignoreTopBits, uint8_t activeOnly,
                                      uint32_t start) = 0;
    // 18 (0x26d550): the request whose GetChoreoRequest is `request`, uncounted (sg/AnimatableEvents.h, AnimRequestFor).
    virtual cIAnimRequest *AnimRequestFor(nGZSceneDBAnim::cIChoreoRequest *request) = 0;
    // 19 (0x26d850): of the requests of GetRequestKind `kind` whose choreography request is not done, the one with the
    // highest set GetSyncTick (the first of equals); when none has one, the one with the highest EndTickEstimate(false).
    virtual cIAnimRequest *TopRequest(int32_t kind) = 0;
    // 20 (0x26d630): the request to play for `kind`: of the requests whose choreography request is not done and whose
    // GetRequestKind is `kind`, those with GetSyncTick 0x7fffff00 first, else the others; among them the highest Rank, then
    // the highest Weight (the first of equals). Null when none.
    virtual cIAnimRequest *BestRequest(int32_t kind) = 0;
    // 21 (0x2718e0): for an owner named "...betty" (case-insensitive, more than five characters), whether a request of
    // kind 4 (either flag) has a choreography request neither done nor running; false for any other owner. The
    // argument is not read.
    virtual bool HasPendingRequestForBetty(uint32_t unused) = 0;
    virtual int32_t IndexOf(cIAnimRequest *request) = 0; // 22 (0x270c40): the request's index in the list
    virtual uint32_t Count() = 0;                         // 23 (0x2721e0): how many requests the list holds
    virtual int32_t GetUnidentified144() = 0;   // 24 (0x26fc00, folded with cChoreoQueue's WordD4): object +0x144
    virtual int32_t GetLastSyncTick() = 0;   // 25 (0x26fbf0): object +0x148
    virtual float GetWalkEndPhase() = 0;    // 26 (0x26fdc0): object +0x14c
    virtual uint32_t *EventPair() = 0;  // 27 (0x274080): the address of the pair at +0x150
    // 28 (0x274090; lane 261127v): the last animation's name (slot 7's cRZString at +0x158, its ToChar, slot 5).
    virtual const char *LastAnimationName() = 0;
    // 29 (0x26fdd0; lane 261127f, sg/AnimatableEventSlots.cpp): the animation's next "action" event key from
    // `position` (a fraction of its length, slot 36): with `speed` at or above 0 the first key at or after that time
    // whose "action" text is "end" ("begin" with `atStart`, read by its low byte), else (speed below 0 or NaN) the last
    // key before the time looked for backwards, "begin" ("end" with `atStart`). Null for no animation, no event channel
    // or no such key; the key uncounted (the channel's KeyAt). The object is not read. StartNamedAnimation and the
    // playback's speed matching call it (atStart 0) for the time to start at.
    virtual nGZSceneDBAnim::cIEventKey *FindActionEvent(nGZSceneDBAnim::cIAnimResource *animation, float position,
                                                        float speed, uint8_t atStart) = 0;
    // 30 (0x26faf0; lane 261127f): the debug dump of the object's animation channels (nGZSceneGraph::DumpAnimationChannels)
    // for its custom choreography queue extension (null when it has none); the state clock is read first and its
    // answer dropped. The argument is not read. No caller found in the image.
    virtual void DumpChannels(uint32_t unused) = 0;
};

// cAnimatable's primary table: cObject's thirteen slots (sg/cObject.h), then cAnimatable's own.
class cAnimatableOwnVirtuals : public cObjectOwnVirtuals {
public:
    // 13-18 (lane 261127n, sg/AnimatableRequestStream.cpp): the requests a stream carries. A choreography request's
    // face (`out`, `request`) is the framework's object: its vtable at +0, its vbptr at +4 (word 1 its cIGZUnknown,
    // word 2 its cIChoreoRequest); `out` comes back counted and is not released first. `version` is not read.
    // 13 (0x275640): an animation request (cIChoreoRequestAnim, class 0xc9de69b6) made and read: its fields, its event
    // handler (kind 1 class 0x29d10617, 2 the custom 0xeba2bdec, 0 none) and its animation, looked up by name in the
    // scene graph system (left unset when not found). Primary 3 also calls it for the old format (before version 15).
    virtual void ReadRequest(ifaces::cIGZIStream *stream, uint32_t version, void **out) = 0;
    // 14 (0x275df0): slot 13's inverse; the handler's kind is the first interface it answers (0x9d1060f, 0xeba2bde5).
    virtual void WriteRequest(ifaces::cIGZOStream *stream, nGZSceneDBAnim::ChoreoFace *request) = 0;
    // 15 (0x275890): a look-at request (cIChoreoRequestLookAt, class 0x2a6f2e97) made and read, its handler (class
    // 0x29d10617) when the stream says it has one, its flag 125 the scene graph system's slot 69, and added to the
    // object's custom choreography queue extension (not tested for null) with its look state and word 120 kept.
    virtual void ReadLookAtRequest(ifaces::cIGZIStream *stream, uint32_t version, void **out) = 0;
    // 16 (0x275f80): slot 15's inverse (whether the handler answers 0x9d1060f).
    virtual void WriteLookAtRequest(ifaces::cIGZOStream *stream, nGZSceneDBAnim::ChoreoFace *request) = 0;
    // 17 (0x2753d0): one of the request list's entries read from `stream` (primary 3 calls it once per listed request):
    // its kind (1 an animation, 2 a look-at, else nothing), a new cIAnimRequest (class 0x9d0ce69) read, its choreography
    // request (slot 13 or 15) set on it, the entry pushed on the list; for a look-at, the angles, time and weight handed
    // to the custom queue's look-at channel (SetTarget, with the request's look state) when it has one.
    virtual void ReadListedRequest(ifaces::cIGZIStream *stream, uint32_t version) = 0;
    // 18 (0x275a80): slot 17's inverse for `entry`. Kind 0 for no choreography request, a cancelled one or one neither
    // writer takes: a look-at only while the queue's look-at channel targets it, its object id (GetTargetId) is non-zero,
    // its look state is below 0x26b1 and the object table finds that id (or it is -1); an animation request when it
    // has an animation. A placement relative to an object is written as the world placement (pair 0xd4 set to -1),
    // then put back with the pair.
    virtual void WriteListedRequest(ifaces::cIGZOStream *stream, cIAnimRequest *entry) = 0;
    // 19 (0x270fb0; lane 261127q, sg/AnimatableRebind.cpp): each animation request tied back to the scene (its frame of
    // reference, its target node, a look-at's point) and queued again when it has no node; called by Activate.
    virtual void RebindRequests() = 0;
    // 20 (0x2741c0; lane 261127v): `request` cancelled when it has a node (its slot 28, then its slot 6). The image's
    // body leaves the last call's eax behind; no caller reads it (LocomotableFollow's two do not), so this is void.
    virtual void CancelAttachedRequest(ifaces::cIChoreoRequest *request) = 0;
    // 21 (0x273d30; lane 261127l, sg/AnimatableObjectSlots.cpp): where the animation's event `eventId` (an "event" key
    // of its event channel, value 0x3ed) falls, as a fraction of its length (slot 36): played forward (`speed` at or
    // above 0) the first such key's time / length, backward (below 0 or NaN) the last key's (length - time) / length.
    // 0.0 for eventId INT_MIN, no channel, an empty one, a length not above 0 or no such key. `this` is not read.
    // Tentative name.
    virtual float EventFraction(nGZSceneDBAnim::cIAnimResource *animation, float speed, int32_t eventId) = 0;
    // 22 (0x26db80; lane 261127c, sg/AnimatableBlendChoice.cpp): the blend mode for `kind` and the animation: 5 when it
    // has a kind-1 target (FindTargetByKind(1, 0)), else 3; one more for kind 3. Tentative name.
    virtual int32_t BlendMode(int32_t kind, nGZSceneDBAnim::cIAnimResource *animation) = 0;
    // 23 (0x26e2a0; lane 261127f, sg/AnimatableAnimNames.cpp): the animation spec "name (category)" split, the trimmed
    // name written to `*name` (its FromChar); returns the category's request kind (2 animation .. 9 receptivity), 1 for
    // a spec without ")" and 0 for an unknown category. Does not read the object.
    virtual int32_t ParseAnimSpec(const char *spec, cIGZString *name) = 0;
    // 24 (0x26e100; lane 261127f, sg/AnimatableMakeBlend.cpp): the blend made into `blendOut` (MakeAnimationBlend:
    // `blend` and `weight` its start and end, `blendFlag` its loops, `fade` its hold time, short fades in and out for
    // fadeIn and fadeOut); for mode 5 with fadeIn, the top kind-5 request's running controller blended to rest first
    // (StartControllerBlend at `offset`) when the request asks (GetBlendOut) and it is running or ends by then. Returns
    // `offset`. Tentative name.
    virtual int32_t MakeBlend(int32_t timeBase, int32_t offset, int32_t mode,
        nGZSceneDBAnim::cIAnimResource *animation, float blend,
                              float weight, float fade, uint32_t blendFlag, float speed, uint32_t fadeIn,
                              uint32_t fadeOut, void **blendOut) = 0;
    // 25 (0x26d150; lane 261127f, sg/AnimatableAnimNames.cpp): the sim's animation name parts: `prefix` its species and
    // age letter ("o-" for an object that is no person), `gender` "female-"/"male-" for a teen, adult or elder (else
    // emptied), `age` "a-" for a teen or elder, the pet letter for a pet older than 50, else emptied (left alone for
    // no person).
    virtual void AnimNameParts(cIGZString *prefix, cIGZString *gender, cIGZString *age) = 0;
    // 26 (0x26d320; lane 261127f): the object-to-sim prefixes from slot 25's parts: with `objectFirst` "o2" and the
    // prefix (and "o2" and the age part, when there is one), else the prefix's letter and "2o-" (and the age part's).
    virtual void InteractionPrefixes(uint8_t objectFirst, cIGZString *first, cIGZString *second) = 0;
    // 27 (0x274200): the queue's nodes brought up to date after the object moved (the placement slots call it when told
    // to apply): the owner's name asked for (and dropped), then the animated face's queue, when there is one, told to
    // refresh its nodes (cIChoreoQueue 35). Lane 261127n, sg/AnimatableSmallSlots.cpp; tentative name.
    virtual void RefreshQueueNodes() = 0;
    // 28 (0x276060): the object's event `event`: cIObject OnEvent(0, event), then OnPostEvent(event) (lane 261127n).
    virtual void SendEvent(const char *event) = 0;
    // 29-34: the animation primitives the aggregate's slot 15 (0x273150, sg/AnimatableObjectSlots.cpp) hands on by
    // opcode (0x69-0x6c, 0x6e, 0x74), each with the running tree's stack element `sim` and the behaviour node's operand
    // bytes; the answer is the primitive's result (`*result`). The bodies: sg/AnimatableStartAnimation.h (29, 31),
    // AnimatablePlayback.h (30, 32), AnimatableLookAt.h (33), AnimatableReach.h (34).
    virtual uint32_t StartNamedAnimation(ifaces::cTSTreeStackElem *sim, const uint8_t *operands) = 0; // 29 (opcode 0x69)
    virtual uint32_t PlayAnimation(ifaces::cTSTreeStackElem *sim, const uint8_t *operands) = 0;       // 30 (0x6a)
    virtual uint32_t StartKeyedAnimation(ifaces::cTSTreeStackElem *sim, const uint8_t *operands) = 0; // 31 (0x6b)
    virtual uint32_t StopAnimations(ifaces::cTSTreeStackElem *sim, const uint8_t *operands) = 0;      // 32 (0x6c)
    virtual uint32_t StartLookAt(ifaces::cTSTreeStackElem *sim, const uint8_t *operands) = 0;         // 33 (0x6e)
    virtual uint32_t Reach(ifaces::cTSTreeStackElem *sim, const uint8_t *operands) = 0;               // 34 (0x74)
    // 35 (0x26e080; lane 261127c, sg/AnimatableBlendChoice.cpp): a 4-bit code: `first` banded at 0.4, 0.7, 0.9 (0-3), 4
    // added for `second` above 0.8, 8 for `flag` zero. No caller found in the image; tentative name.
    virtual uint16_t BandCode(float first, float second, uint8_t flag) = 0;
    // 36 (0x26be70; sg/AnimatablePlayback.h, StopTrack): the request faded out over `blend` ticks or stopped at
    // `ticks` (LoadModel's reload passes 0.0 for the last argument); tentative name.
    virtual void EndRequest(cIAnimRequest *request, int32_t ticks, float blend) = 0;
    // 37 (0x271c00): every request taken out of the list, then the animated face's queue deactivated and emptied
    // (ClearQueued(true)). Lane 261126ag (src/sg/cAnimatableFaces.cpp); tentative name.
    virtual void ClearRequests() = 0;
    // 38 (0x270b60; lane 261127f, sg/AnimatablePlacement.cpp): the object's world position: the translation of its
    // animated face's skeleton (slot 74) world transform, or (no face or no skeleton) of the object's own.
    virtual nGZCompGeom::Vec3 WorldPosition() = 0;
    // 39 (0x2709e0; lane 261127f): the object's world heading: with an animated face and its root rotation node (slot
    // 75), the heading of that node's world rotation: the y axis (0, 1, 0) and the z axis (0, 0, 1) rotated, and of
    // the two the one with the longer x, y part (squared; the z axis on a tie or NaN) gives atan2(-x, y), rounded to
    // float. Else cIObject's GetWorldHeading.
    virtual float WorldHeading() = 0;
    // 40 (0x26e5d0; lane 261127f, sg/AnimatableAnimLookup.cpp; `this` unused): the string table for the person's
    // animations and the prefix its entries take. `prefix` is emptied; the sim table 0x81 is moved to the table for the
    // person's species and age band (GetPersonData 0xba and 0x3a), the dog (0x8d) and cat (0x8c) tables to the pet's;
    // `alternate` picks the grown or generic table. For the pet-to-sim table 0x83, `prefix` becomes the person's "to"
    // prefix and the prefix of its interaction target (its object's slot 63's sim face), each made generic by
    // `alternate` and `alternateTarget`. Any other table is answered as asked. Throws an int for the dog table and a sim
    // that is no pet (0x9e), and for the pet-to-sim table without a target (0x5a).
    virtual uint16_t AnimTableFor(ifaces::cITSPerson *person, uint16_t table, cIGZString *prefix, uint8_t alternate,
                                  uint8_t alternateTarget) = 0;
    // 41 (0x26fea0; lane 261127f, sg/AnimatableAnimLookup.cpp): entry `entry` + 1 of the person's animation table
    // (slot 40, group 0x7fd46cd0) into `name`, parsed (23) and looked up in the scene graph system (its slot 26); when
    // not found, the alternate table's entry the same way, and when that is not found either and parses to no name, the
    // first entry's text put back. True when one was found.
    virtual bool LookUpSimAnimation(cIGZString *name, uint32_t entry) = 0;
    // 42 (0x2702f0; lane 261127f): entry `entry` + 1 of string table `table` in the source's group (its slot 18's slot
    // 11; when that is empty, its slot 70's) into `name`, `prefix` put in front, parsed (23) and looked up in the scene
    // graph system. False for an empty entry; else whether the animation was found.
    virtual bool LookUpTableAnimation(uint32_t entry, cIGZString *name, const cIGZString *prefix, uint16_t table,
                                      ifaces::cITSObjectSelector *source) = 0;
    // 43 (0x26ec50; lane 261127f): the person's table for `table` (40, writing `prefix`) and entry `entry` of it looked
    // up with that prefix (42), the first choice then the alternate; for the pet table 0x83 (the prefix's species letter
    // at index 2 taken on entry) then the other species' prefixes along a fixed chain. True when one was found.
    virtual bool LookUpPersonAnimation(uint32_t table, cIGZString *prefix, ifaces::cITSPerson *person, uint32_t entry,
        cIGZString *name,
                                       ifaces::cITSObjectSelector *source) = 0;
};

} // namespace nTSSG
