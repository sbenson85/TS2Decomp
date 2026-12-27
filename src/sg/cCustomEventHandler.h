#pragma once
// nTSSG::cCustomEventHandler (lane 261125t): the game's first animation event handler (class id 0xbb7ef724,
// COMDirectorData.cpp), the older sibling of cCustomEventHandler2 (sg/cCustomEventHandler2.h). It acts on two kinds of
// event key: effect keys (8) go to the effect key handler (sg/EffectKeys.h), and custom event keys (0x3ed) are pushed
// onto the request's node when that node is the game's own choreography queue (cICustomChoreoQueue, iid 0xfb87c2b9),
// for the game to take back. The other keys the game's handlers act on (2, 3, 6, 7, 0x3e9-0x3ec, 0x3ee-0x3f4, 0x3f6,
// -1) are ignored; any other value goes to cEventHandler's. RVAs are 1.18.0.187.
//
// The RTTI's bases: virtual cICustomEventHandler (itself on virtual cIEventHandler), then nGZSceneDBAnim::cEventHandler.
// The layout is cCustomEventHandler2's: cEventHandler's (sg/cEventHandler.h) with the cICustomEventHandler face (a
// vbptr, no slots) at +0x20, vbptr word 3. Tables: primary 0xdb40d0 (the deleting destructor 0x2b7a30), cIGZUnknown
// face 0xdb40d8 (QueryInterface 0x2b7ce0, after its vtordisp thunk 0x2b7cd8; AddRef and Release the base's shared
// bodies, through the jmp stubs 0x2b7a60 and 0x2b7d40), cIEventHandler face 0xdb40e8 (HandleEvents 0x2b7af0).
#include "sg/cEventHandler.h"

#include <cstddef>
#include <cstdint>

#pragma warning(disable : 4250) // cEventHandler's AddRef and Release inherited via dominance (the intent)

namespace nTSSG {

// cICustomEventHandler (iid 0xdb7ef71b): no slots of its own, a vbptr to its virtual cIEventHandler.
class cICustomEventHandler : public virtual nGZSceneDBAnim::cIEventHandler {
public:
    static constexpr uint32_t kIid = 0xdb7ef71b;
};

class cCustomEventHandler : public virtual cICustomEventHandler, public nGZSceneDBAnim::cEventHandler {
public:
    static constexpr uint32_t kClassId = 0xbb7ef724;
    static constexpr uint32_t kSize = 0x24;

    // 0x2b7a70 (__cdecl): the COM director's factory for kClassId: a new handler (count 0), as its cIGZUnknown.
    static cIGZUnknown *__cdecl Create();
    // 0x2b7ae0: kClassId.
    static uint32_t __cdecl ClassId();

    cCustomEventHandler(); // 0x2b7930 (ret 4: the most-derived flag)
    ~cCustomEventHandler() override; // 0x2b79e0; primary slot 0 (the deleting destructor 0x2b7a30)

    // 0x2b7ce0 (thunk 0x2b7cd8, this = object + 0x10): kIid answered with the cICustomEventHandler face, counted
    // through the cIGZUnknown face; the rest cEventHandler's (0x9d13c0).
    bool QueryInterface(uint32_t iid, void **out) override;

    // 0x2b7af0 (this = the cIEventHandler face, object + 0x18): the keys from `firstKey` (the list's count read once,
    // compared signed), each by its value (read once, unsigned): effect keys and custom event keys as above.
    void HandleEvents(int32_t now, int32_t elapsed, float clipTime, float delta, float clipEnd, bool reverse,
                      nGZSceneDBAnim::cIEventKeyList *keys, int32_t firstKey,
                      nGZSceneDBAnim::cIChoreoRequest *request) override;
};
static_assert(sizeof(cCustomEventHandler) == cCustomEventHandler::kSize, "cCustomEventHandler layout");

struct cCustomEventHandlerAdapters {
    static void __fastcall Destruct(cCustomEventHandler *self, void *);
    static cCustomEventHandler *__fastcall DeletingDestructor(cCustomEventHandler *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t iid, void **out);
    static void __fastcall HandleEvents(void *face, void *, int32_t now, int32_t elapsed, float clipTime, float delta,
                                        float clipEnd, bool reverse, nGZSceneDBAnim::cIEventKeyList *keys,
                                        int32_t firstKey, nGZSceneDBAnim::cIChoreoRequest *request);
};

// The compiler's constructor (`??0cCustomEventHandler@nTSSG@@QAE@XZ`): the hook on 0x2b7930.
extern "C" const uint8_t TS_cCustomEventHandler_Constructor;

} // namespace nTSSG
