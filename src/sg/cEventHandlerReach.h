#pragma once
// nTSSG::cEventHandlerReach (lane 261125m): the event handler the game gives the reach animations (class id
// 0xeba2bdec): a sim reaching for, picking up or putting down an object. The request's node is an object node; the
// object hands out a reach controller for the request (its primary slot 18), and the handler drives it from the clip's
// keys:
//   value 2      the controller's start or end key: with the controller waiting (its slot 44 is -1) and the request not
//                repeating, an "action" property of "begin" (playing backwards) or "end" (forwards) sets the controller's
//                time to the key's tick, and a controller that asks for it gets the request's end tick and its own value
//                given to the object;
//   3, 7, 0x3ed, -1 (with a controller and a sim owner) an event: 3 the default (code 9999), 7 code 9997, 0x3ed the
//                code its "event" property names, -1 code -1; the controller makes the event, the object queues it at
//                the key's tick, and the owner's tree runs "CT - Reach - Events" for the controller's target object;
//                code 0 also attaches the controller to the object for the call, and runs "CT - Grab" (controller
//                kinds 0x65 and 0x67) or "CT - Put" for the controller's other object;
//   0x3f6        the sound key: plays its "sound_name" through cCustomEventHandler2::PlayKeySound on the sim owner.
// The sim owner is the object's slot 120 (as cEventHandlerCinematics' sound source), held uncounted. RVAs are
// 1.18.0.187.
//
// The RTTI's bases: virtual cIEventHandlerReach (itself on virtual cIEventHandler), then cCustomEventHandler2: the
// layout is cEventHandlerCinematics' (the cIEventHandlerReach face, a vbptr with no slots, at +0x20 (vbptr word 4) and
// cICustomEventHandler2's moved to +0x24). Tables: primary (the deleting destructor 0x2ba200), cIGZUnknown face
// (QueryInterface 0x2bae40 through its thunk 0x2bae2d; AddRef and Release the base's shared bodies, through the jmp
// stubs 0x2b7a60 and 0x2b7d40), cIEventHandler face (HandleEvents 0x2ba2a0 through its thunk 0x2ba296).
#include "sg/cCustomEventHandler2.h"

#include <cstddef>
#include <cstdint>

namespace nTSSG {

// cIEventHandlerReach (iid 0xeba2bde5): no slots of its own, a vbptr to its virtual cIEventHandler.
class cIEventHandlerReach : public virtual nGZSceneDBAnim::cIEventHandler {
public:
    static constexpr uint32_t kIid = 0xeba2bde5;
};

class cEventHandlerReach : public virtual cIEventHandlerReach, public cCustomEventHandler2 {
public:
    static constexpr uint32_t kClassId = 0xeba2bdec;
    static constexpr uint32_t kSize = 0x28;
    // The event key values it acts on (cIEventKey::GetValue).
    static constexpr uint32_t kControllerKey = 2, kDefaultEventKey = 3, kEvent7Key = 7, kNamedEventKey = 0x3ed,
                              kSoundKey = 0x3f6, kNoEventKey = 0xffffffff;

    // 0x2ba220 (__cdecl): the COM director's factory for kClassId: a new handler (count 0), as its cIGZUnknown.
    static cIGZUnknown *__cdecl Create();
    // 0x2ba290: kClassId.
    static uint32_t __cdecl ClassId();

    cEventHandlerReach(); // 0x2ba0e0 (ret 4: the most-derived flag)
    ~cEventHandlerReach() override; // 0x2ba1b0; primary slot 0 (the deleting destructor 0x2ba200)

    // 0x2bae40 (thunk 0x2bae2d, this = object + 0x10): kIid answered with the cIEventHandlerReach face, counted through
    // the cIGZUnknown face; the rest cEventHandler's (0x9d13c0), not cCustomEventHandler2's.
    bool QueryInterface(uint32_t iid, void **out) override;

    // 0x2ba2a0 (thunk 0x2ba296, this = object + 0x18).
    void HandleEvents(int32_t now, int32_t elapsed, float clipTime, float delta, float clipEnd, bool reverse,
                      nGZSceneDBAnim::cIEventKeyList *keys, int32_t firstKey,
                      nGZSceneDBAnim::cIChoreoRequest *request) override;
};
static_assert(sizeof(cEventHandlerReach) == cEventHandlerReach::kSize, "cEventHandlerReach layout");

struct cEventHandlerReachAdapters {
    static void __fastcall Destruct(cEventHandlerReach *self, void *);
    static cEventHandlerReach *__fastcall DeletingDestructor(cEventHandlerReach *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t iid, void **out);
    static void __fastcall HandleEvents(void *face, void *, int32_t now, int32_t elapsed, float clipTime, float delta,
                                        float clipEnd, bool reverse, nGZSceneDBAnim::cIEventKeyList *keys,
                                        int32_t firstKey, nGZSceneDBAnim::cIChoreoRequest *request);
};

// The compiler's constructor (`??0cEventHandlerReach@nTSSG@@QAE@XZ`): the hook on 0x2ba0e0.
extern "C" const uint8_t TS_cEventHandlerReach_Constructor;

} // namespace nTSSG
