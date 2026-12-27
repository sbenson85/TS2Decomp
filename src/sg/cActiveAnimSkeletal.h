#pragma once
#include "sg/cActiveAnim.h"
#include "sg/cChannelData.h" // cIChannelData
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cActiveAnimSkeletal (lane 261121d, row AN-6d; real C++ inheritance since lane 261122i): the active
// animation that drives a skeleton's bones from a choreography request (docs/subsystems/animation.md, section 7). The
// RTTI's bases: cActiveAnim, then virtual cIActiveAnimSkeletal. RVAs are 1.18.0.187.
//
// Layout (0x54 bytes; the compiler's, checked below):
//   +0x00 primary vtable (the image's 0xe64c7c): cActiveAnim's slots 0-8 (slot 0 the deleting destructor 0x9f7d90),
//         slot 9 the per-channel step 0x9f8610 (Step), which Update calls for every channel it drives
//   +0x04 vbptr (the image's vbtable 0xe64d04): word 1 0x3c (the cIGZUnknown at +0x40), word 2 0x44 (the cIActiveAnim
//         face at +0x48), word 3 0x4c (the cIActiveAnimSkeletal part at +0x50)
//   +0x08..+0x33 the cActiveAnim members
//   +0x34 mDataQ, +0x38 mDataXYZ
//   +0x3c vtordisp of the unknown, +0x40 the unknown (the image's vtable 0xe64ca8)
//   +0x44 vtordisp of the face, +0x48 the face (0xe64cb8), +0x4c the face's own vbptr (0xe64d14)
//   +0x50 the cIActiveAnimSkeletal part's vbptr (0xe64d1c; the part's virtual bases' tables 0xe64c1c, 0xe64c2c)
//
// The overrides of the virtual bases' slots run with `this` the base's static place (object + 0x40, + 0x48) behind the
// compiler's vtordisp thunks, as the image's bodies do; the hooks reach them through cActiveAnimSkeletalAdapters.
namespace nGZSceneDBAnim {

// The interface the factory hands out (iid 0x5c15462c): no slots of its own.
class cIActiveAnimSkeletal : public virtual cIActiveAnim {};

// C4250: cActiveAnim's overrides of the virtual bases' slots are inherited "via dominance", which is the intent.
#pragma warning(push)
#pragma warning(disable : 4250)
class cActiveAnimSkeletal : public cActiveAnim, public virtual cIActiveAnimSkeletal {
public:
    static constexpr uint32_t kSize = 0x54;
    static constexpr uint32_t kIid = 0x5c15462c; // cIActiveAnimSkeletal
    // The virtual bases' static places (the adapters' distances).
    static constexpr int32_t kFace = 0x48, kUnknown = 0x40;

    // 0x9f7e20 (__cdecl, no arguments): the factory. A new object (operator new, 0x54; freed again if the constructor
    // throws), built most-derived, handed out as its cIActiveAnimSkeletal part's cIGZUnknown.
    static void *__cdecl Create();

    // 0x9f7ab0 (__thiscall, ret 4: the most-derived flag): the virtual bases' vtables and vbptrs when most-derived, the
    // base's constructor, the class's vtables and vtordisps, then the two data members: each a new cChannelData from
    // its pool (Construct(1)), its data face counted into the member, then typed (the data face's slot 0) with the Q /
    // XYZ type singleton's cIChannelType face. A throw while a data object is built gives its block back to the pool;
    // any throw releases +0x38 and +0x34, then the base is destroyed.
    cActiveAnimSkeletal();
    // 0x9f7cb0: the class's vtables and vtordisps back, each data member cleared and released (+0x34 first), the
    // members' own releases (+0x38, then +0x34: null unless a release stored one again), then the base destructor.
    // noexcept: a throw terminates, as the original's frame does.
    ~cActiveAnimSkeletal() noexcept override; // primary slot 0 (the deleting destructor 0x9f7d90)

    // 0x9f8610, primary slot 9 (ret 0x3c; the IK, LookAt and LookAtDog classes' slot 9 too): one channel's step
    // (lane 261121h, src/sg/cActiveAnimSkeletalStep*.cpp). The channel's name and id (a "_fk" suffix on a Q channel
    // stripped, "_orient" noted), the queue's node for the id, then for that node (and, for the IK base bone, the
    // animation's node first) the channel's outlet on the node (found by queue, or created and attached), a new uber
    // channel filled from the arguments, the rig and the queue's out pointer, rotated by the rig's angle when it applies,
    // and added to the outlet (additively when the channel asks). The byte arguments are read as bytes.
    virtual void Step(void *node, void *queue, void *rig, void *resource, void *target, void *channel, void *second,
                      void *channelOf, void *ikChannel, uint32_t alt, uint32_t ik, void *word1, void *word2,
                      uint32_t root, uint32_t event);

    // cIGZUnknown (this = object + 0x40). 0x9f8580 (after its thunk 0x9f856e, ret 8): the cIActiveAnimSkeletal part,
    // AddRef'd on the object's unknown; any other iid goes to cActiveAnim's. No out pointer: false.
    bool QueryInterface(uint32_t riid, void **ppv) override;

    // cIActiveAnim (this = object + 0x48).
    // Slot 0, 0x9f7df0 (after its thunk 0x9f7ddc): forwards the time to the animation's request (Owner()), whose slot 2
    // is its Update(now); a tail call, returning what it returns.
    uint32_t Advance(int32_t now) override;
    // Slot 10, 0x9f7eb0 (after its thunk 0x9f7ea1): the update. From the request (Owner()): its resource (slot 34), the
    // rig (asked for 0xc9de69ad), the queue (slot 28) and the queue's node (asked for 0xe51c10f5). For every enabled
    // target of the resource, every channel not of type F1 that the target enables is stepped (Step); then every IK
    // chain's targets are found (FindIKTargetNode) and their channels stepped, or, for a target not found, the chain's
    // own channels. Details: docs/subsystems/animation.md, section 7.
    void Update() override;

    // The rotation and translation scratch values Step reads a channel into: each a cChannelData's data face, counted
    // through its virtual base.
    fx::CountedRef<cIChannelData> mDataQ;   // +0x34 (cChannelTypeQ)
    fx::CountedRef<cIChannelData> mDataXYZ; // +0x38 (cChannelTypeXYZ)
};
#pragma warning(pop)

static_assert(sizeof(cActiveAnimSkeletal) == cActiveAnimSkeletal::kSize && offsetof(cActiveAnimSkeletal, mDataQ) == 0x34 &&
                  offsetof(cActiveAnimSkeletal, mDataXYZ) == 0x38,
              "cActiveAnimSkeletal layout");

// The hook entries' targets: the image's entry points, each the class's member called qualified (no dispatch).
struct cActiveAnimSkeletalAdapters {
    static void __fastcall Destruct(cActiveAnimSkeletal *self, void *);
    static cActiveAnimSkeletal *__fastcall DeletingDestructor(cActiveAnimSkeletal *self, void *, uint32_t flags);
    // Step's `this` is any object of the class's family (the image's IK and LookAt classes have it at +0 too).
    static void __fastcall Step(cActiveAnimSkeletal *self, void *, void *node, void *queue, void *rig, void *resource,
                                void *target, void *channel, void *second, void *channelOf, void *ikChannel, uint32_t alt,
                                uint32_t ik, void *word1, void *word2, uint32_t root, uint32_t event);
    // The face's bodies (face = object + 0x48) and the unknown's (unknown = object + 0x40).
    static uint32_t __fastcall Advance(void *face, void *, int32_t now);
    static void __fastcall Update(void *face, void *);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
};

// The compiler's constructor (`??0cActiveAnimSkeletal@nGZSceneDBAnim@@QAE@XZ`, thiscall with the most-derived flag,
// ret 4), named for the linker (docs/standalone-shape.md, lane OE): the hook on 0x9f7ab0, which the image's IK and
// LookAt constructors call with the flag 0.
extern "C" const uint8_t AN_cActiveAnimSkeletal_Constructor;

} // namespace nGZSceneDBAnim
