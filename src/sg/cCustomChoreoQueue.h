#pragma once
// nTSSG::cCustomChoreoQueue (lane 261125f): the game's choreography queue (class id 0x1b87c2c0, made by the scene
// setup 0x270ca0 through the framework's GetClassObject), cChoreoQueue with a first-in first-out list of counted event
// keys (cIEventKey, sg/cEventKey.h) on top. The event dispatch 0x2b7af0 pushes the keys of value 0x3ed it walks (the
// custom events) to the node's queue (PushKey, after QueryInterface 0xfb87c2b9); the game takes them back with PopKey.
// Everything else is cChoreoQueue's: it overrides no cIChoreoQueue or cIExtension slot, not even the type-info record
// (its referent's GetTypeInfo is cChoreoQueue's 0x9d5610, "cChoreoQueue"). RVAs are 1.18.0.187.
//
// The RTTI's bases: virtual cICustomChoreoQueue (on virtual cIChoreoQueue, on virtual cIExtension), then cChoreoQueue.
// MSVC 14.40 lays it out as the game's compiler did (0x16c bytes, checked below and by the test):
//   +0x000 the primary vtable (0xdb4864: the deleting destructor 0x2bb6d0)
//   +0x004 vbptr (0xdb4a68): words 1..3 the cIExtension (+0x150), the cIChoreoQueue (+0x158) and the
//          cICustomChoreoQueue (+0x164), relative to +4
//   +0x008 .. +0x140 cChoreoQueue's part, the referent face at +0xc among it (0xdb486c, 7 slots: QueryInterface
//          0x2bbd00, the rest cExtension's)
//   +0x140 ours (below)
//   +0x14c vtordisp, +0x150 the cIExtension face (0xdb488c, 27 slots)
//   +0x154 vtordisp, +0x158 the cIChoreoQueue face (0xdb48fc, 85 slots), +0x15c its vbptr (0xdb4a78)
//   +0x160 vtordisp, +0x164 the cICustomChoreoQueue face (0xdb4a54, 5 slots), +0x168 its vbptr (0xdb4a80)
// Every face slot of the image is a vtordisp thunk (`sub ecx, [ecx - 4]`, then for cExtension's bodies an adjustment), so
// a body's `this` is the face's static place: the hook rows take the adapters below. The thunks into cChoreoQueue's and
// cExtension's bodies are the image's (ours are the compiler's, in our tables); slot 4 KeyCount (0x2bbcb0, 10 bytes) is
// folded with cChoreoHandlerLoco's body and stays unhooked.
#include "sg/cChoreoQueue.h"
#include "sg/cICustomChoreoQueue.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nTSSG {

#pragma warning(push)
#pragma warning(disable : 4250) // cChoreoQueue's overrides inherited via dominance (the intent)
class cCustomChoreoQueue : public virtual cICustomChoreoQueue, public nGZSceneDBAnim::cChoreoQueue {
public:
    static constexpr uint32_t kClassId = 0x1b87c2c0;
    static constexpr uint32_t kSize = 0x16c;
    static constexpr int32_t kReferent = 0xc, kExtension = 0x150, kQueueFace = 0x158, kCustomFace = 0x164;

    using KeyRef = fx::CountedRef<nGZSceneDBAnim::cIEventKey>;

    // 0x2bbaa0 (__cdecl): the COM director's factory for kClassId: a new queue (count 0), as its cIExtension (reached
    // through the cICustomChoreoQueue face's vbptr); null when the allocation fails.
    static cIGZUnknown *__cdecl Create();
    // 0x2bbb20: kClassId (called directly by the module's registration 0x244e30).
    static uint32_t __cdecl ClassId();

    cCustomChoreoQueue(); // 0x2bb520 (ret 4: the most-derived flag): cChoreoQueue's, then no keys
    cCustomChoreoQueue(const cCustomChoreoQueue &) = delete;
    cCustomChoreoQueue &operator=(const cCustomChoreoQueue &) = delete;
    ~cCustomChoreoQueue() override; // 0x2bb640 (deleting 0x2bb6d0): the keys released, then cChoreoQueue's

    // The referent face (+0xc). 0x2bbd00: kIid, else cChoreoQueue's.
    bool QueryInterface(uint32_t iid, void **out) override;

    // cICustomChoreoQueue (this = object + 0x164).
    void PushKey(nGZSceneDBAnim::cIEventKey *key) override;         // 0, 0x2bb920 (thunk 0x2bb913)
    void PushKeys(nGZSceneDBAnim::cIEventKeyList *list) override;   // 1, 0x2bb9b0 (thunk 0x2bb9a0)
    bool PopKey(nGZSceneDBAnim::cIEventKey **out) override;         // 2, 0x2bb820 (thunk 0x2bb815)
    void ClearKeys() override;                                      // 3, 0x2bbd90 (thunk 0x2bbd7e)
    int32_t KeyCount() override;                                    // 4, 0x2bbcb0 (thunk 0x2bbca3; folded, not hooked)

    std::vector<KeyRef> mKeys; // +0x140 the keys, front first
};
#pragma warning(pop)
static_assert(sizeof(cCustomChoreoQueue) == cCustomChoreoQueue::kSize && offsetof(cCustomChoreoQueue, mKeys) == 0x140,
              "cCustomChoreoQueue layout");

// The hook entries' targets: the image's entry points (the bodies behind the image's vtordisp thunks, this = the face),
// each the class's member called qualified (no dispatch).
struct cCustomChoreoQueueAdapters {
    static void __fastcall Destruct(cCustomChoreoQueue *self, void *);
    static cCustomChoreoQueue *__fastcall DeletingDestructor(cCustomChoreoQueue *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *referent, void *, uint32_t iid, void **out);
    static void __fastcall PushKey(void *face, void *, nGZSceneDBAnim::cIEventKey *key);
    static void __fastcall PushKeys(void *face, void *, nGZSceneDBAnim::cIEventKeyList *list);
    static bool __fastcall PopKey(void *face, void *, nGZSceneDBAnim::cIEventKey **out);
    static void __fastcall ClearKeys(void *face, void *);
};

// The compiler's constructor (`??0cCustomChoreoQueue@nTSSG@@QAE@XZ`): the hook on 0x2bb520.
extern "C" const uint8_t TS_cCustomChoreoQueue_Constructor;

} // namespace nTSSG
