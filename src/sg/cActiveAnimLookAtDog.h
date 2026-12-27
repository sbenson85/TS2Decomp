#pragma once
#include "sg/cActiveAnimLookAt.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cActiveAnimLookAtDog (lane 261124h): the look-at animation for pets (docs/subsystems/animation.md).
// A cActiveAnimLookAt with the pet skeleton's joints (slots 20-22: the neck chain's root and end joints, the turned
// joint "neck1"), the pet look-at strategy (slot 23, cIKStrategyLookAtDog) and its own per-frame step (the cIActiveAnim
// face's Advance, 0xa063c0 behind its vtordisp thunk 0xa063b3: the pet skeleton's axes). Its QueryInterface answers
// the cIActiveAnimLookAtDog face; its SetState (0xa08d40) is a copy of cActiveAnimLookAt's (the same code, its own
// "look_state" literal). The RTTI's bases: cActiveAnimLookAt, then virtual cIActiveAnimLookAtDog. RVAs are 1.18.0.187.
//
// Layout (0x144 bytes; the compiler's, checked below): cActiveAnimLookAt's 0x140 with this class's tables, then
//   +0x00 primary vtable (the image's 0xe65598): cActiveAnimLookAt's 24 slots, slot 0 the deleting destructor 0xa06390,
//         20-23 overridden
//   +0x04 vbptr (the image's vbtable 0xe656d4): words 1-5 as cActiveAnimLookAt's, word 6 the cIActiveAnimLookAtDog at
//         +0x140
//   +0x114 the unknown (vtable 0xe655fc), +0x11c the cIActiveAnim face (0xe6560c), +0x12c the cIActiveAnimIK face
//   (0xe6565c), +0x138 the cIActiveAnimLookAt face (0xe656a4), each behind its vtordisp as in cActiveAnimLookAt
//   +0x140 the cIActiveAnimLookAtDog: only its vbptr (0xe65728; no slots of its own)
namespace nGZSceneDBAnim {

// The pet look-at animation's interface (cIActiveAnimLookAtDog, iid 0x2fa18730): no slots of its own; its vbptr's words
// lead to the cIActiveAnimLookAt and its bases.
class cIActiveAnimLookAtDog : public virtual cIActiveAnimLookAt {
public:
    static constexpr uint32_t kIid = 0x2fa18730;
};

#pragma warning(push)
#pragma warning(disable : 4250)
class cActiveAnimLookAtDog : public cActiveAnimLookAt, public virtual cIActiveAnimLookAtDog {
public:
    static constexpr uint32_t kSize = 0x144;
    static constexpr uint32_t kIid = cIActiveAnimLookAtDog::kIid;
    static constexpr int32_t kDogFace = 0x140; // the cIActiveAnimLookAtDog's static place

    // 0xa06110 (__thiscall, ret 4: the most-derived flag): the virtual bases' vtables and vbptrs when most-derived,
    // cActiveAnimLookAt's constructor (flag 0), then this class's vtables and the vtordisps. No members of its own.
    cActiveAnimLookAtDog();
    // 0xa06300: this class's vtables and the vtordisps back, then cActiveAnimLookAt's destructor.
    ~cActiveAnimLookAtDog() noexcept override; // primary slot 0 (the deleting destructor 0xa06390)

    // 0xa08c30 (cdecl): the framework's factory for the class: a new object's unknown (reached through the
    // cIActiveAnimLookAtDog face).
    static cIGZUnknown *__cdecl Create();

    // The primary slots (this the object).
    // 20, 0xa08b70 / 21, 0xa08ba0: the pet chains' root and end joints (CRCs): the head chain's root and end as
    // cActiveAnimLookAt's, the neck chain's the pet's own; 0 for other chains.
    uint32_t ChainRootJoint(uint32_t chain) override;
    uint32_t ChainEndJoint(uint32_t chain) override;
    // 22, 0xa08cc0: the joint the look turns ("neck1").
    const char *EndJointName() override;
    // 23, 0x9ec1b0 (only this class's table holds it): the pet look-at strategy's class (cIKStrategyLookAtDog).
    uint32_t StrategyClassId() override;

    // cIGZUnknown (this = object + 0x114). 0xa08cd0 (after its thunk 0xa08cc6): the cIActiveAnimLookAtDog face,
    // AddRef'd on the object's unknown; any other iid goes to cActiveAnimLookAt's. No out pointer: false.
    bool QueryInterface(uint32_t riid, void **ppv) override;

    // cIActiveAnim (this = object + 0x11c). Slot 0 (Advance), 0xa063c0 behind its vtordisp thunk 0xa063b3: cActiveAnimLookAt's
    // body along the pet's axes (cActiveAnimLookAtAdvance.cpp, PetAxes): a repeat call at the same tick does nothing unless the
    // skeleton's tick (its slot 84) is that tick too, the body turns toward the look but never past straight ahead, no turn share comes off the target's
    // yaw, the angles go through LookAngles and the limits' frame. Hooked at the body.
    uint32_t Advance(int32_t now) override;

    // The pet's look angles in the look limits' frame (ClampLookAngles') and back, each called only by Advance: x negated,
    // y and z swapped, so the same both ways. 0xa08bd0 (cdecl) out of place; 0xa08c00 (cdecl) in place.
    static void __cdecl ToLimitFrame(const float *angles, float *out);
    static void __cdecl FromLimitFrame(float *angles);

    // cIActiveAnimLookAt (this = object + 0x138). Slot 2, 0xa08d40 (after its thunk 0xa08d2a): cActiveAnimLookAt's
    // SetState (the image's copy does the same, word for word).
    void SetState(cIChoreoRequestLookAt *target, int32_t state, int32_t time, int32_t eventTime, int32_t keyTime) override;
};
#pragma warning(pop)

static_assert(sizeof(cActiveAnimLookAtDog) == cActiveAnimLookAtDog::kSize, "cActiveAnimLookAtDog layout");

// The hook entries' targets: the image's entry points, each the class's member called qualified (no dispatch).
struct cActiveAnimLookAtDogAdapters {
    static void __fastcall Destruct(cActiveAnimLookAtDog *self, void *);
    static cActiveAnimLookAtDog *__fastcall DeletingDestructor(cActiveAnimLookAtDog *self, void *, uint32_t flags);
    static uint32_t __fastcall ChainRootJoint(cActiveAnimLookAtDog *self, void *, uint32_t chain);
    static uint32_t __fastcall ChainEndJoint(cActiveAnimLookAtDog *self, void *, uint32_t chain);
    static const char *__fastcall EndJointName(cActiveAnimLookAtDog *self, void *);
    static uint32_t __fastcall StrategyClassId(cActiveAnimLookAtDog *self, void *);
    // The unknown's body (unknown = object + 0x114).
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
    // The cIActiveAnim face's (face = object + 0x11c): Advance's entry, the vtordisp already off.
    static uint32_t __fastcall Advance(void *face, void *, int32_t now);
    // The cIActiveAnimLookAt face's (lookAtFace = object + 0x138).
    static void __fastcall SetState(void *lookAtFace, void *, void *target, int32_t state, int32_t time,
                                    int32_t eventTime, int32_t keyTime);
};

// The compiler's constructor (`??0cActiveAnimLookAtDog@nGZSceneDBAnim@@QAE@XZ`, thiscall with the most-derived flag,
// ret 4), named for the linker: the hook on 0xa06110, which the factory 0xa08c30 calls.
extern "C" const uint8_t AN_cActiveAnimLookAtDog_Constructor;

} // namespace nGZSceneDBAnim
