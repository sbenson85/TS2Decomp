#pragma once
// nGZSceneDBAnim::cEventHandler (lane 261125i): the base of the animation event handlers. An active animation that
// crosses event keys (cIEventKey, sg/cEventKey.h) on its clip pushes them onto an event key list and hands the list, from
// the first key it pushed, to its owner's handler and to the handlers attached to the owner's choreography queue
// (cActiveAnimEvent::UpdateFromRequest, cActiveAnimLookAt::SetState): cIEventHandler::HandleEvents. The base walks the
// keys and does nothing with them; the game's handlers (nTSSG::cCustomEventHandler2 and its subclasses
// cEventHandlerCinematics and cEventHandlerReach) act on the key values they know. RVAs are 1.18.0.187.
//
// The RTTI's bases: cEventHandler on virtual cIEventHandler, on virtual cIGZUnknown. MSVC 14.40 lays it out as the
// game's compiler did (checked below and by the test):
//   +0x00 the primary vtable (0xe61da8: the deleting destructor 0x9d1320)
//   +0x04 vbptr: word 1 the cIGZUnknown (+0x10), word 2 the cIEventHandler (+0x18), relative to +4
//   +0x08 the reference count
//   +0x0c vtordisp, +0x10 the cIGZUnknown face (0xe61db0: QueryInterface 0x9d13c0, AddRef 0x204940, Release 0x9d1420)
//   +0x14 vtordisp, +0x18 the cIEventHandler face (0xe61dc0, 1 slot: HandleEvents 0x9d1380), +0x1c its vbptr
// A subclass's own interfaces (vbptr only, no slots) follow. The image's face slots are vtordisp thunks
// (`sub ecx, [ecx - 4]; jmp body`), so a body's `this` is the face's place in the base layout: the hook rows take the
// adapters below. AddRef (0x204940, 8 bytes) and Release (0x9d1420) are bodies the image shares with other classes'
// faces (one count at the same distance): ours are in our tables only, not hooked.
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>

namespace nGZSceneDBAnim {

class cIEventKeyList;  // sg/cEventKeyList.h
class cIChoreoRequest; // sg/cIChoreoRequest.h

// cIEventHandler (iid 0x3b4265f2): one slot after the virtual cIGZUnknown, then its vbptr. The parameter names are ours,
// from the two callers: cActiveAnimEvent::UpdateFromRequest passes (now, now - the animation's start, its clip time,
// the step, its clip length, whether it plays backwards, the list, the first key it pushed, its request);
// cActiveAnimLookAt::SetState (now, the event's time, 0, the event's time, the key's time, 0, ...).
class cIEventHandler : public virtual cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x3b4265f2;

    // 0: the keys keys[firstKey .. Count()) were crossed (firstKey compared signed with the count).
    virtual void HandleEvents(int32_t now, int32_t elapsed, float clipTime, float delta, float clipEnd, bool reverse,
                              cIEventKeyList *keys, int32_t firstKey, cIChoreoRequest *request) = 0;
};

class cEventHandler : public virtual cIEventHandler {
public:
    static constexpr uint32_t kClassId = 0xdb4265ec;
    static constexpr uint32_t kSize = 0x20;
    static constexpr int32_t kUnknown = 0x10, kFace = 0x18; // the virtual bases' places in the base layout

    // 0x9d1340 (__cdecl): the COM director's factory for kClassId: a new handler (count 0), as its cIGZUnknown; null
    // when the allocation fails.
    static cIGZUnknown *__cdecl Create();
    // 0x9d1370: kClassId.
    static uint32_t __cdecl ClassId();

    cEventHandler(); // 0x9d1260 (ret 4: the most-derived flag): count 0
    cEventHandler(const cEventHandler &) = delete;
    cEventHandler &operator=(const cEventHandler &) = delete;
    virtual ~cEventHandler(); // 0x9d12e0; primary slot 0 (the deleting destructor 0x9d1320)

    // cIGZUnknown (this = object + 0x10).
    bool QueryInterface(uint32_t iid, void **out) override; // 0x9d13c0 (thunk 0x9d13ab): 1 and kIid, counted
    uint32_t AddRef() override;                             // 0x204940 (shared body, not hooked)
    uint32_t Release() override;                            // 0x9d1420 (shared body, not hooked): deleted at 0

    // cIEventHandler (this = object + 0x18). 0x9d1380 (thunk 0x9d1376): each key from firstKey asked for, nothing done.
    void HandleEvents(int32_t now, int32_t elapsed, float clipTime, float delta, float clipEnd, bool reverse,
                      cIEventKeyList *keys, int32_t firstKey, cIChoreoRequest *request) override;

    uint32_t mRefCount = 0; // +0x08
};
static_assert(sizeof(cEventHandler) == cEventHandler::kSize && offsetof(cEventHandler, mRefCount) == 0x08,
              "cEventHandler layout");

// The hook entries' targets: the image's entry points (the bodies behind the image's vtordisp thunks, this = the face),
// each the class's member called qualified (no dispatch).
struct cEventHandlerAdapters {
    static void __fastcall Destruct(cEventHandler *self, void *);
    static cEventHandler *__fastcall DeletingDestructor(cEventHandler *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t iid, void **out);
    static void __fastcall HandleEvents(void *face, void *, int32_t now, int32_t elapsed, float clipTime, float delta,
                                        float clipEnd, bool reverse, cIEventKeyList *keys, int32_t firstKey,
                                        cIChoreoRequest *request);
};

// The compiler's constructor (`??0cEventHandler@nGZSceneDBAnim@@QAE@XZ`): the hook on 0x9d1260.
extern "C" const uint8_t AN_cEventHandler_Constructor;

} // namespace nGZSceneDBAnim
