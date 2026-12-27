#pragma once
#include "sg/cActiveAnim.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cActiveAnimEvent (lane 261121f, row AN-6c; real C++ inheritance since lane 261122g): the active
// animation that fires an animation's event keys (docs/subsystems/animation.md, "A6/A7 split"). Each update walks the
// clip's event-key list over the time that passed and hands the keys it crossed to the owner's event handlers. Class id
// 0xc8ebff4d (the factory 0xa0a560), interface cIActiveAnimEvent 0xc8ebff47. RVAs are 1.18.0.187.
//
// `cActiveAnimEvent : public virtual cIActiveAnimEvent, public cActiveAnim` (the RTTI's order), laid out by MSVC 14.40 as
// the image's (static_asserts below; tests/anim_active_event_life.cpp compares every word the constructor and the
// destructor write, face for face):
//   +0x00 the primary vtable (0xe657a8: cActiveAnim's slots 0-8, then 9 and 10 below), +0x04 vbptr, +0x08..+0x33 the
//   cActiveAnim members, then
//   +0x34 the start time (sentinel kNoStart: not started; face slot 1 shifts it)
//   +0x38 the current time (a float: the owner's slot 62)
//   +0x3c an event channel (class 0xbb426c5d, iid 0xfb426c63), counted
//   +0x40..+0x4c four event keys (class 0x3b427765, iid 0x5b42776d), counted, made with (time, value):
//         (0, 3), (0, 6), (2147483392, 7), (0, -1)
//   +0x50 a byte flag (set once the key list has been searched from the start); +0x51 a byte (zeroed with it)
//   +0x54 the end time (sentinel kNoEnd; face slot 1 shifts it)
//   +0x58 the owner's slot 47 answer (1 at construction)
//   +0x5c a byte
//   +0x60 vtordisp, +0x64 the cIGZUnknown (0xe657d8), +0x68 vtordisp, +0x6c the cIActiveAnim face (0xe657e8; its own
//   vbptr at +0x70), +0x74 the cIActiveAnimEvent (only a vbptr). The vbptr at +4 has rows 0x60 (the unknown), 0x68
//   (the face) and 0x70 (the cIActiveAnimEvent), relative to +4.
// The overrides of the virtual bases' slots run with `this` the base's static place (object + 0x64, + 0x6c) behind the
// compiler's vtordisp thunks, as the image's bodies do; the hooks reach them through cActiveAnimEventAdapters.
namespace nGZSceneDBAnim {

// The event animation's interface (RTTI nGZSceneDBAnim::cIActiveAnimEvent, iid 0xc8ebff47): no slots of its own, only a
// vbptr to cIActiveAnim (and through it cIGZUnknown).
class cIActiveAnimEvent : public virtual cIActiveAnim {};

// C4250: cActiveAnim's overrides of the virtual bases' slots are inherited "via dominance", which is the intent.
#pragma warning(push)
#pragma warning(disable : 4250)
class cActiveAnimEvent : public virtual cIActiveAnimEvent, public cActiveAnim {
public:
    static constexpr uint32_t kSize = 0x78;
    // The virtual bases' static places (the adapters' distances).
    static constexpr int32_t kUnknown = 0x64, kFace = 0x6c;
    static constexpr int32_t kNoStart = int32_t(0x80000100), kNoEnd = 0x7fffff00;

    // 0xa0a560 (no this, ret 0): a new object (0x78 bytes, freed again if the constructor throws), constructed as the
    // most-derived class; its cIGZUnknown through the cIActiveAnimEvent (null when the address is null).
    static void *Create();

    // 0xa09030 (__thiscall, ret 4: the most-derived flag): the virtual bases' vtables and vbptrs when most-derived, the
    // base's constructor, the class's vtables and vtordisps, the members, then the channel and the four keys from the
    // framework (GetClassObject; each key then set: its slot 7 the time, slot 8 the value). The unwind releases the keys
    // and the channel (+0x4c down to +0x3c, not cleared), then the base is destroyed.
    cActiveAnimEvent();
    // 0xa092b0: the class's vtables and vtordisps back; the channel and the keys each cleared and released (+0x3c up to
    // +0x4c), released again as members (+0x4c down to +0x3c: null by then), then the base's destructor.
    ~cActiveAnimEvent() noexcept(false) override; // primary slot 0 (the deleting destructor 0xa093e0)

    // Primary slot 9, 0xa09540 (ret 4): Advance's update without a choreography request (see the .cpp).
    virtual void UpdateWithoutRequest(int32_t time);
    // Primary slot 10, 0xa0a150 (ret 8): the update driven by a choreography request (see the .cpp).
    virtual void UpdateFromRequest(int32_t time, void *request);

    // cIGZUnknown (this = object + 0x64).
    // 0xa0a650 (the body after its thunk; ret 8): false for a null out pointer; the cIActiveAnimEvent (counted) for
    // 0xc8ebff47; anything else asked of cActiveAnim's QueryInterface.
    bool QueryInterface(uint32_t riid, void **ppv) override;

    // cIActiveAnim (this = object + 0x6c).
    // Slot 0, 0xa09440 (ret 4): the owner (face slot 12), counted; unless it is null or its slot 29 answers true, its
    // slot 2 with the time, then the primary slot 10 with its choreography request (asked of its unknown) or, without
    // one, the primary slot 9; otherwise the start time is set. 0xa09440 eax-ignored: the image leaves a callee's
    // answer (the last Release's) in eax; ours answers 0.
    uint32_t Advance(int32_t time) override;
    // Slot 1, 0xa0a6f0 (the body after its thunk; ret 4): the start and end times moved by delta unless they hold their
    // sentinels; then the base face's slot 1 (the image's shared 0x300a0, which does nothing).
    void AddTime(int32_t delta) override;
    // Slot 10, 0xa0a5f0 (ret 0): the current time from the owner's slot 62 (stored as a float) and +0x58 from its
    // slot 47.
    void Update() override;

    int32_t mStart = kNoStart;     // +0x34
    float mTime = 0.0f;            // +0x38
    void *mChannel = nullptr;      // +0x3c
    void *mKeys[4] = {};           // +0x40
    uint8_t mSearched = 0;         // +0x50
    uint8_t mSyncMarkSet = 0;           // +0x51
    alignas(4) int32_t mEnd = kNoEnd; // +0x54
    int32_t mOwnerValue = 1;       // +0x58 the owner's slot 47
    uint8_t mStateKeyPushed = 0;           // +0x5c
};
#pragma warning(pop)

// The hook entries' targets: the image's entry points, each the class's member called qualified (no dispatch).
struct cActiveAnimEventAdapters {
    static void __fastcall Destruct(cActiveAnimEvent *self, void *);
    static cActiveAnimEvent *__fastcall DeletingDestructor(cActiveAnimEvent *self, void *, uint32_t flags);
    static void __fastcall UpdateFromRequest(cActiveAnimEvent *self, void *, int32_t time, void *request);
    static void __fastcall UpdateWithoutRequest(cActiveAnimEvent *self, void *, int32_t time);
    // The face's bodies (face = object + 0x6c) and the unknown's (unknown = object + 0x64).
    static uint32_t __fastcall Advance(void *face, void *, int32_t time);
    static void __fastcall AddTime(void *face, void *, int32_t delta);
    static void __fastcall Update(void *face, void *);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
};

// The compiler's constructor (`??0cActiveAnimEvent@nGZSceneDBAnim@@QAE@XZ`, thiscall with the most-derived flag, ret 4),
// named for the linker (docs/standalone-shape.md, lane OE): the hook on 0xa09030.
extern "C" const uint8_t AN_cActiveAnimEvent_Constructor;

static_assert(sizeof(cActiveAnimEvent) == cActiveAnimEvent::kSize && offsetof(cActiveAnimEvent, mStart) == 0x34 &&
                  offsetof(cActiveAnimEvent, mChannel) == 0x3c && offsetof(cActiveAnimEvent, mKeys) == 0x40 &&
                  offsetof(cActiveAnimEvent, mSearched) == 0x50 && offsetof(cActiveAnimEvent, mEnd) == 0x54 &&
                  offsetof(cActiveAnimEvent, mOwnerValue) == 0x58 && offsetof(cActiveAnimEvent, mStateKeyPushed) == 0x5c,
              "cActiveAnimEvent layout");

} // namespace nGZSceneDBAnim
