#pragma once
#include "rz/cRZString.h"
#include "sg/cChoreoRequestAnim.h"
#include "sg/cIChoreoRequestLookAt.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cChoreoRequestLookAt (lane 261125a): the request a look-at runs on (kind 4, slot 27): the IK handler
// makes one for each look the choreography asks for (class 0x2a6f2e97, COMDirectorData), names its target and sets its
// speeds and hold time; the look-at animation (cActiveAnimLookAt) owns the channel it plays on and says how long the
// look has left. It never loops (a loop count of 1) and runs at rate 1 whatever it is given; its weight follows the
// blend as cChoreoRequestAnim's does, but its time and progress are the base's. RVAs are 1.18.0.187.
//
// The RTTI's bases: cChoreoRequestAnim, and virtual cIChoreoRequestLookAt (on virtual cIChoreoRequestAnim). MSVC 14.40
// lays it out as the game's compiler did:
//   +0x00 the primary vtable (0xe673cc: the deleting destructor 0xa22960, then the base's two)
//   +0x04 vbptr (0xe67568): words 1..4 the cIGZUnknown (+0x12c), the cIChoreoRequest (+0x134), the cIChoreoRequestAnim
//         (+0x140), the cIChoreoRequestLookAt (+0x14c), relative to +4
//   +0x08 .. +0xec cChoreoRequestAnim's members, +0xec .. +0x128 ours (below)
//   +0x128 vtordisp, +0x12c the cIGZUnknown face (0xe673dc)
//   +0x130 vtordisp, +0x134 the cIChoreoRequest face (0xe673ec), +0x138 its vbptr (0xe6757c)
//   +0x13c vtordisp, +0x140 the cIChoreoRequestAnim face (0xe674f0), +0x144 its vbptr (0xe67584)
//   +0x148 vtordisp, +0x14c the cIChoreoRequestLookAt face (0xe67520, 18 slots), +0x150 its vbptr (0xe67590)
// Every face slot is a vtordisp thunk: a body's `this` is the face's place in this layout, so the hook rows take the
// adapters below.
namespace nGZSceneDBAnim {

#pragma warning(push)
#pragma warning(disable : 4250) // the bases' overrides inherited via dominance (the intent)
class cChoreoRequestLookAt : public cChoreoRequestAnim, public virtual cIChoreoRequestLookAt {
public:
    static constexpr uint32_t kSize = 0x154;
    static constexpr int32_t kUnknown = 0x12c, kFace = 0x134, kAnimFace = 0x140, kLookAtFace = 0x14c;
    static constexpr uint32_t kKind = 4;
    static constexpr uint32_t kClassId = 0x2a6f2e97; // the factory's class, and the stream's magic
    static constexpr uint32_t kStateIdle = 0x26ac;   // the look state a new request starts in

    // 0xa22bd0: a new request (counted 0), its cIGZUnknown (the allocator throws when out of memory).
    static void *Create();

    // 0xa22690 (ret 4: the most-derived flag): cChoreoRequestAnim's, then an empty name and the defaults.
    cChoreoRequestLookAt();
    // 0xa22870: the name, then cChoreoRequestAnim's (primary slot 0: the deleting destructor 0xa22960).
    ~cChoreoRequestLookAt() override;

    // cIGZUnknown (this = object + 0x12c). 0xa22e50 (behind the vtordisp thunk 0xa22e41): 0x0a6f2e8d, else
    // cChoreoRequestAnim's.
    bool QueryInterface(uint32_t riid, void **ppv) override;

    // cIChoreoRequest (this = object + 0x134); the rest are cChoreoRequestAnim's and the base's.
    bool Read(ifaces::cIGZIStream *stream) override;  // 0, 0xa22cf0 (thunk 0xa22ce4)
    bool Write(ifaces::cIGZOStream *stream) override; // 1, 0xa230c0 (thunk 0xa230b8)
    void Update(int32_t now) override;                // 2, 0xa229e0 (thunk 0xa229d0)
    void SetLoopCount(int32_t count) override;        // 18, 0xa23260 (thunk 0xa2324a)
    void SetRate(float rate) override;                // 19, 0xa232d0 (thunk 0xa232c0)
    uint32_t Kind() override;                         // 27, thunk 0x9dd144 into 0x155a00 (folded; not hooked)
    int32_t EndTickEstimate(bool forever) override;   // 36, 0xa22b10 (thunk 0xa22b06)
    int32_t TicksToTime(float time) override;         // 37, 0xa22ed0 (thunk 0xa22eb8)
    int32_t DurationTicks(bool forever) override;     // 38, 0xa22f90 (thunk 0xa22ec0)

    // cIChoreoRequestLookAt (this = object + 0x14c). The setters and getters other than 0, 8 and 9 are folded with
    // other classes' (not hooked); 17 is 4 bytes.
    void *SetName(const char *name) override;  // 0, 0xa23230 (thunk 0xa23225)
    void SetLookSpeed(float value) override;    // 1
    void SetReturnSpeed(float value) override;    // 2
    void SetLookHoldTime(uint32_t value) override;  // 3
    void SetKeepLooking(uint8_t value) override;   // 4
    void SetLookState(uint32_t state) override; // 5
    void SetLookHoldTimeLeft(uint32_t value) override;  // 6
    void SetTurnBody(uint8_t value) override;   // 7
    void SetShowBoxes(uint8_t value) override;   // 8, 0xa23210 (thunk 0xa231fa)
    const char *Name() override;               // 9, 0xa22de0 (thunk 0xa22dd3)
    float LookSpeed() override;                 // 10
    float ReturnSpeed() override;                 // 11
    uint32_t LookHoldTime() override;               // 12
    uint8_t KeepLooking() override;                // 13
    uint32_t LookState() override;             // 14
    uint32_t LookHoldTimeLeft() override;               // 15
    uint8_t TurnBody() override;                // 16
    uint8_t ShowBoxes() override;                // 17

    static constexpr float kQuarterTurns = 2.35619449615478515625f; // 3/4 pi, as a float

    // Built and destroyed by hand, in the image's order.
    union {
        cRZString mName;                   // +0xec the target's name
    };
    float mLookSpeed = kQuarterTurns;       // +0x10c
    float mReturnSpeed = kQuarterTurns;       // +0x110
    uint32_t mLookHoldTime = 1000;              // +0x114
    uint8_t mKeepLooking = 0;                  // +0x118
    uint32_t mLookState = kStateIdle;      // +0x11c
    uint32_t mLookHoldTimeLeft = 1000;              // +0x120
    uint8_t mTurnBody = 0;                  // +0x124
    uint8_t mShowBoxes = 0;                  // +0x125
};
#pragma warning(pop)
static_assert(sizeof(cChoreoRequestLookAt) == cChoreoRequestLookAt::kSize &&
                  offsetof(cChoreoRequestLookAt, mName) == 0xec && offsetof(cChoreoRequestLookAt, mLookSpeed) == 0x10c &&
                  offsetof(cChoreoRequestLookAt, mReturnSpeed) == 0x110 &&
                  offsetof(cChoreoRequestLookAt, mLookHoldTime) == 0x114 &&
                  offsetof(cChoreoRequestLookAt, mKeepLooking) == 0x118 &&
                  offsetof(cChoreoRequestLookAt, mLookState) == 0x11c &&
                  offsetof(cChoreoRequestLookAt, mLookHoldTimeLeft) == 0x120 &&
                  offsetof(cChoreoRequestLookAt, mTurnBody) == 0x124 &&
                  offsetof(cChoreoRequestLookAt, mShowBoxes) == 0x125,
              "cChoreoRequestLookAt layout");

// The hook entries' targets: the image's entry points (the bodies behind the image's vtordisp thunks), each the class's
// member called qualified (no dispatch).
struct cChoreoRequestLookAtAdapters {
    static void __fastcall Destruct(cChoreoRequestLookAt *self, void *);
    static cChoreoRequestLookAt *__fastcall DeletingDestructor(cChoreoRequestLookAt *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
    static bool __fastcall Read(void *face, void *, ifaces::cIGZIStream *stream);
    static bool __fastcall Write(void *face, void *, ifaces::cIGZOStream *stream);
    static void __fastcall Update(void *face, void *, int32_t now);
    static void __fastcall SetLoopCount(void *face, void *, int32_t count);
    static void __fastcall SetRate(void *face, void *, float rate);
    static int32_t __fastcall EndTickEstimate(void *face, void *, bool forever);
    static int32_t __fastcall TicksToTime(void *face, void *, float time);
    static int32_t __fastcall DurationTicks(void *face, void *, bool forever);
    static void *__fastcall SetName(void *lookAt, void *, const char *name);
    static void __fastcall SetShowBoxes(void *lookAt, void *, uint8_t value);
    static const char *__fastcall Name(void *lookAt, void *);
};

// The compiler's constructor (`??0cChoreoRequestLookAt@nGZSceneDBAnim@@QAE@XZ`): the hook on 0xa22690.
extern "C" const uint8_t AN_cChoreoRequestLookAt_Constructor;

} // namespace nGZSceneDBAnim
