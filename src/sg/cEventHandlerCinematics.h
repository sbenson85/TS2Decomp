#pragma once
// nTSSG::cEventHandlerCinematics (lane 261125i): the event handler the game gives the cinematic animations (class id
// 0x4d5d50f0). On the viewer's node (a cIViewerRefNode: the camera) it holds the cinematic controller the scene-graph
// system keeps; on an object it holds the object's sound source. It hands the effect keys (value 8) to the effect key
// handler 0xb3c350 (which starts or stops the effect the key names on the request's node), except when the clip has
// under 35 units left and one property of the key (the string at 0xdb41f4) is one of three names (0xdb4464, 0xdb4478,
// 0xdb4490; compared ignoring case); it plays the sound keys (value 0x3f6) through cCustomEventHandler2::PlayKeySound
// with the key's sound property (0xdb43dc). Neither the controller nor the sound source is used beyond being held for
// the call (the sound source is PlayKeySound's argument). RVAs are 1.18.0.187.
//
// The RTTI's bases: virtual cIEventHandlerCinematics (itself on virtual cIEventHandler), then cCustomEventHandler2.
// The layout is cCustomEventHandler2's with the cIEventHandlerCinematics face (a vbptr, no slots) at +0x20 (vbptr
// word 4) and cICustomEventHandler2's moved to +0x24 (word 3). Tables: primary 0xdb4414 (the deleting destructor
// 0x2bafb0), cIGZUnknown face 0xdb441c (QueryInterface 0x2bb4d0; AddRef and Release the base's shared bodies, through
// the jmp stubs 0x2b7a60 and 0x2b7d40), cIEventHandler face 0xdb442c (HandleEvents 0x2bb050).
#include "sg/cCustomEventHandler2.h"

#include <cstddef>
#include <cstdint>

namespace nTSSG {

// cIEventHandlerCinematics (iid 0x2d5d50eb): no slots of its own, a vbptr to its virtual cIEventHandler.
class cIEventHandlerCinematics : public virtual nGZSceneDBAnim::cIEventHandler {
public:
    static constexpr uint32_t kIid = 0x2d5d50eb;
};

class cEventHandlerCinematics : public virtual cIEventHandlerCinematics, public cCustomEventHandler2 {
public:
    static constexpr uint32_t kClassId = 0x4d5d50f0;
    static constexpr uint32_t kSize = 0x28;
    // The event key values it acts on (cIEventKey::GetValue).
    static constexpr int32_t kEffectKey = 8, kSoundKey = 0x3f6;

    // 0x2bafd0 (__cdecl): the COM director's factory for kClassId: a new handler (count 0), as its cIGZUnknown.
    static cIGZUnknown *__cdecl Create();
    // 0x2bb040: kClassId.
    static uint32_t __cdecl ClassId();

    cEventHandlerCinematics(); // 0x2bae90 (ret 4: the most-derived flag)
    ~cEventHandlerCinematics() override; // 0x2baf60; primary slot 0 (the deleting destructor 0x2bafb0)

    // 0x2bb4d0 (thunk 0x2bb4c1, this = object + 0x10): kIid answered with the cIEventHandlerCinematics face, counted
    // through the cIGZUnknown face; the rest cEventHandler's (0x9d13c0), not cCustomEventHandler2's.
    bool QueryInterface(uint32_t iid, void **out) override;

    // 0x2bb050 (thunk 0x2bb046, this = object + 0x18).
    void HandleEvents(int32_t now, int32_t elapsed, float clipTime, float delta, float clipEnd, bool reverse,
                      nGZSceneDBAnim::cIEventKeyList *keys, int32_t firstKey,
                      nGZSceneDBAnim::cIChoreoRequest *request) override;
};
static_assert(sizeof(cEventHandlerCinematics) == cEventHandlerCinematics::kSize, "cEventHandlerCinematics layout");

struct cEventHandlerCinematicsAdapters {
    static void __fastcall Destruct(cEventHandlerCinematics *self, void *);
    static cEventHandlerCinematics *__fastcall DeletingDestructor(cEventHandlerCinematics *self, void *,
                                                                  uint32_t flags);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t iid, void **out);
    static void __fastcall HandleEvents(void *face, void *, int32_t now, int32_t elapsed, float clipTime, float delta,
                                        float clipEnd, bool reverse, nGZSceneDBAnim::cIEventKeyList *keys,
                                        int32_t firstKey, nGZSceneDBAnim::cIChoreoRequest *request);
};

// The compiler's constructor (`??0cEventHandlerCinematics@nTSSG@@QAE@XZ`): the hook on 0x2bae90.
extern "C" const uint8_t TS_cEventHandlerCinematics_Constructor;

} // namespace nTSSG
