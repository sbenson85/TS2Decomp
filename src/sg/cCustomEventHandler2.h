#pragma once
// nTSSG::cCustomEventHandler2 (lane 261125i): the game's animation event handler (class id 0x29d10617). It acts on the
// event keys the game's animations carry (sounds, effects, the cinematic and reach keys its subclasses
// cEventHandlerCinematics and cEventHandlerReach take further). RVAs are 1.18.0.187. HandleEvents: lane 261125p.
//
// The RTTI's bases: virtual cICustomEventHandler2 (itself on virtual cIEventHandler), then nGZSceneDBAnim::cEventHandler.
// The layout is cEventHandler's (sg/cEventHandler.h) with the cICustomEventHandler2 face (a vbptr, no slots) at +0x20,
// vbptr word 3. Tables: primary 0xdb41b4 (the deleting destructor 0x2b7eb0), cIGZUnknown face 0xdb41bc (QueryInterface
// 0x2b9d40; AddRef and Release the base's shared bodies), cIEventHandler face 0xdb41cc (HandleEvents 0x2b83c0).
#include "sg/cEventHandler.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>

class cRZString;
namespace ifaces {
class cITSPerson;
class cTSObject;
} // namespace ifaces
namespace nGZSceneDBAnim {
class cIEventKey;
} // namespace nGZSceneDBAnim

#pragma warning(disable : 4250) // cEventHandler's AddRef and Release inherited via dominance (the intent)

namespace nTSSG {

// cICustomEventHandler2 (iid 0x09d1060f): no slots of its own, a vbptr to its virtual cIEventHandler.
class cICustomEventHandler2 : public virtual nGZSceneDBAnim::cIEventHandler {
public:
    static constexpr uint32_t kIid = 0x09d1060f;
};

class cCustomEventHandler2 : public virtual cICustomEventHandler2, public nGZSceneDBAnim::cEventHandler {
public:
    static constexpr uint32_t kClassId = 0x29d10617;
    static constexpr uint32_t kSize = 0x24;

    // 0x2b7f30 (__cdecl): the COM director's factory for kClassId: a new handler (count 0), as its cIGZUnknown.
    static cIGZUnknown *__cdecl Create();
    // 0x2b7fa0: kClassId.
    static uint32_t __cdecl ClassId();

    cCustomEventHandler2(); // 0x2b7db0 (ret 4: the most-derived flag)
    ~cCustomEventHandler2() override; // 0x2b7e60; primary slot 0 (the deleting destructor 0x2b7eb0)

    // 0x2b9d40 (thunk 0x2b9d35, this = object + 0x10): kIid answered with the cICustomEventHandler2 face, counted
    // through the cIGZUnknown face; the rest cEventHandler's (0x9d13c0).
    bool QueryInterface(uint32_t iid, void **out) override;

    // 0x2b83c0 (this = the cIEventHandler face, object + 0x18): acts on the keys from `firstKey` for the object the
    // request's node belongs to, its controller for the request (cIObject slot 18) and its sim (cTSObject). Controller
    // keys (2) set the controller's time at its begin or end key; event keys (3, 6, 7, 0x3ed named, -1) queue an event
    // with the object and run the controller's tree on the tree owner of the controller's object definition; look keys
    // (4) queue the look state's events and run its tree; effect keys (8) go to the effect key handler and start the
    // key's effect on the node's owner; sound keys (0x3f6) play and follow up the sound; node index keys (0x3f7) set
    // the sim's scene node's time. 0x3e9-0x3ec and 0x3ee-0x3f4 are ignored; the rest go to cEventHandler's.
    void HandleEvents(int32_t now, int32_t elapsed, float clipTime, float delta, float clipEnd, bool reverse,
                      nGZSceneDBAnim::cIEventKeyList *keys, int32_t firstKey,
                      nGZSceneDBAnim::cIChoreoRequest *request) override;

    // 0x2b97b0 (ret 8; `this` unused): plays the sound an event key names (`name`, the key's property) at `object`, the
    // sim object (cTSObject) the animation plays on, or null. Nothing when the sound system is down (the probe 0x9c5b7e),
    // for a null object, an object whose attribute 0x22 has bit 1, or bit 4 and a name starting "vox" (case sensitive). Else an
    // audio event (the director's class 0xcbc79579) gets the name, the object's room, level - 1 and id, a position and a
    // direction, and is sent as a message (type 0xcc1533b9). A plain object: its 16.16 position at its level and the
    // facing notch's direction. A person: three person data fields and its skeleton's "root_rot" placement (or the
    // skeleton's own, with the other axis), the height kept at or above 0 when person data 0x40 says so; a person that
    // is not a sim (cTSObject slot 188) sends nothing. Not named PlaySound: <windows.h>'s macro of that name would rename
    // it in the units that include it.
    void PlayKeySound(cIGZUnknown *object, cRZString *name);

    // 0x2b7ed0 (ret 0x18; `this` unused): how many ticks from now a key at `keyTime` in the clip falls, for the event
    // the handlers queue at it: the clip time still to play to the key (forwards clipTime - keyTime, backwards keyTime -
    // clipTime, wrapped by clipEnd when negative) over the clip's time per tick `delta`, times -elapsed, truncated. 0
    // for a delta of 0.
    int32_t KeyOffset(int32_t elapsed, float clipTime, float delta, float clipEnd, bool reverse, float keyTime) const;

    // 0x2b9d90 (ret 0x10; `this` unused; lane 261126d): after a sound key's sound, the footstep effect the weather
    // leaves (snow or rain splashes) for `sim`, the sim object (cTSObject) the animation plays on, or null. Only for a
    // footstep sound (FootstepKind), a person (cITSPerson) whose attribute 0x22 has neither bit 0 nor bit 2, of a
    // species that walks in it (humans; dogs that are not puppies), while it snows or rains at intensity 2 or more
    // (rain: humans only), standing outside (rain) or where the world's weather state is 2 (snow). The effect key
    // (one per process, the COM director's cEventKey with op "softStart") gets the effect name (FootstepEffectName)
    // and the bone (a human: the leading foot, or the neck for a toddler; a dog: "neck0") and goes to the effect key
    // handler with the request and `now`.
    void SoundKeyFollowUp(ifaces::cTSObject *sim, cRZString *name, nGZSceneDBAnim::cIChoreoRequest *request, int32_t now);
};
static_assert(sizeof(cCustomEventHandler2) == cCustomEventHandler2::kSize, "cCustomEventHandler2 layout");

struct cCustomEventHandler2Adapters {
    static void __fastcall Destruct(cCustomEventHandler2 *self, void *);
    static cCustomEventHandler2 *__fastcall DeletingDestructor(cCustomEventHandler2 *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t iid, void **out);
    static void __fastcall PlayKeySound(cCustomEventHandler2 *self, void *, cIGZUnknown *object, cRZString *name);
    static int32_t __fastcall KeyOffset(const cCustomEventHandler2 *self, void *, int32_t elapsed, float clipTime,
                                        float delta, float clipEnd, bool reverse, float keyTime);
    static void __fastcall HandleEvents(void *face, void *, int32_t now, int32_t elapsed, float clipTime, float delta,
                                        float clipEnd, bool reverse, nGZSceneDBAnim::cIEventKeyList *keys,
                                        int32_t firstKey, nGZSceneDBAnim::cIChoreoRequest *request);
    static void __fastcall SoundKeyFollowUp(cCustomEventHandler2 *self, void *, void *sim, cRZString *name,
                                            nGZSceneDBAnim::cIChoreoRequest *request, int32_t now);
};

// The footstep helpers of SoundKeyFollowUp (__cdecl free functions in the image; lane 261126d).

// 0x2b7d50: `object`'s interface `iid` (its QueryInterface, slot 0, into the cleared result), counted, or empty. The
// image's callers push a fourth word, 0, that is not read. Shared by eight callers across the game (one template body).
fx::CountedRef<cIGZUnknown> __cdecl QueryCounted(cIGZUnknown *object, uint32_t iid, int32_t unused = 0);

// The kinds of footstep a sound name is (FootstepKind).
enum FootstepKind : int32_t { kNoFootstep = 0, kWalkFootstep = 1, kRunFootstep = 2 };

// 0x2b8210: the footstep kind a sound is named for (exact, case sensitive): "foot_run" running, "foot_step",
// "foot_shuffle", "foot_stomp", "foot_slide", "foot_drag", "foot_creak", "foot_crawl" and "foot_turn" walking, anything
// else none.
FootstepKind __cdecl FootstepKindOf(const cRZString *name);

// 0x2b7fb0: the footstep effect's name for the person, "EP5_" then "walk" or "run" (a
// human, by `footstep`) or "route" (a pet), "Snow" or "Rain" (the precipitation kind 1 or 2), the age category ("Adult"
// for adults and young adults, "Child", "Toddler", "Teen", "Elder", "Baby", "LargeDog", "SmallDog") and, for a human,
// "Right" or "Left". Empty for any other footstep kind, precipitation kind or age category (cats, puppies).
cRZString __cdecl FootstepEffectName(ifaces::cITSPerson *person, int32_t precipitation, FootstepKind footstep,
                                     bool rightFoot);

// 0x2b9ba0: whether the sim's right foot ("r_foot") is ahead of its left ("l_foot"): their world positions' difference
// turned into the frame of the skeleton's "root_rot" joint (its rotation undone) points up its z axis (> 0; NaN no).
// False without a skeleton (cTSObject slot 12, 0xfa1c39f7), the root joint or either foot.
bool __cdecl RightFootAhead(ifaces::cTSObject *sim);

// SoundKeyFollowUp's effect key (its function-local static, counted; empty until the first footstep effect makes it):
// the tests reach it to start each case without a key.
fx::CountedRef<nGZSceneDBAnim::cIEventKey> &FootstepEffectKey();

// The compiler's constructor (`??0cCustomEventHandler2@nTSSG@@QAE@XZ`): the hook on 0x2b7db0.
extern "C" const uint8_t TS_cCustomEventHandler2_Constructor;

} // namespace nTSSG
