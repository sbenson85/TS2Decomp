#pragma once
#include "sg/cChoreoHandler.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cChoreoHandlerIK (lane 261124n, row CH-2): the handler of IK. A started animation request (kind 1)
// gets an IK animation (cActiveAnimIK) for each of its animation's targets that has IK chains; a started look-at request
// (cIChoreoRequestLookAt) goes to the handler's one look-at animation (cActiveAnimLookAt, made for the node when there
// is none). Before each Update the IK animations that went inactive are let go (ReleaseInactive). RVAs are 1.18.0.187.
//
// The RTTI's bases: virtual cIChoreoHandlerIK (on virtual cIChoreoHandler), then cChoreoHandler. 0x4c bytes:
//   +0x00 the primary vtable (0xe67854: the deleting destructor 0xa24160, SetTick, ReleaseInactive), +0x04 the vbptr
//   +0x08 .. +0x2c the base's members; +0x30 the unknown (0xe67864: QI 0xa2461c), +0x38 the cIChoreoHandler face
//   (0xe67874: slot 0 Update 0xa24190, slot 9 Handle 0xa24230, slot 15 Kind), +0x40 vtordisp, +0x44 the
//   cIChoreoHandlerIK face (0xe678b8, 1 slot)
// The bodies cChoreoHandler gives the virtual bases' slots are their final overriders (C4250, via dominance).
#pragma warning(push)
#pragma warning(disable : 4250)
namespace nGZSceneDBAnim {

// cIChoreoHandlerIK (iid 0x48ece762).
class cIChoreoHandlerIK : public virtual cIChoreoHandler {
public:
    static constexpr uint32_t kIid = 0x48ece762;
    // 0: each IK animation without a request (the look-at animation's) told to solve again at its next time.
    virtual void ResetUnowned() = 0;
};

class cChoreoHandlerIK : public virtual cIChoreoHandlerIK, public cChoreoHandler {
public:
    static constexpr uint32_t kSize = 0x4c;
    static constexpr uint32_t kKind = 3;
    static constexpr int32_t kIKFace = 0x44; // the own face's place, the `this` of its body
    static constexpr uint32_t kIidRequestAnim = 0xc9de69ad;   // cIChoreoRequestAnim, asked of a request of kind 1
    static constexpr uint32_t kIidRequestLookAt = 0x0a6f2e8d; // cIChoreoRequestLookAt
    static constexpr uint32_t kClassIK = 0x3d558ff8, kIidIK = 0xfd558ff3; // the IK animation made per target
    static constexpr uint32_t kIidLookAt = 0x6a6fd04d; // cIActiveAnimLookAt (its class the scene node's)

    static constexpr uint32_t kClassId = 0x68ece76a;
    static void *Create(); // 0xa241b0: a new handler's cIGZUnknown
    static uint32_t ClassId(); // 0xa24220 (the framework's registration 0x9d0c60 asks it)
    cChoreoHandlerIK();    // 0xa24030
    ~cChoreoHandlerIK() override; // 0xa24100 (nothing of its own)

    // Primary slot 2, 0xa24680: from the back, each animation no longer active has its IK view's targets let go
    // (position, pole, orientation: each detached from its node's parent, then cleared) and is removed.
    virtual void ReleaseInactive();

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0xa24630 (thunk 0xa2461c): 0x48ece762, then the base's
    void Update(int32_t now) override; // 0, 0xa24190: ReleaseInactive, then the base's
    // 0xa24230: a look-at request goes to (or leaves) the look-at animation; a started animation request gets IK
    // animations; an ended request goes to the base, then the inactive are let go.
    bool Handle(void *request, bool add) override;
    uint32_t Kind() override; // 15, shared 0x18c4d0: 3

    void ResetUnowned() override; // cIChoreoHandlerIK 0, 0xa24880

private:
    void ReleaseTarget(void *target); // a target's node taken out of its parent (ReleaseInactive's three passes)
};
static_assert(sizeof(cChoreoHandlerIK) == cChoreoHandlerIK::kSize, "cChoreoHandlerIK layout");

struct cChoreoHandlerIKAdapters {
    static void __fastcall Destruct(cChoreoHandlerIK *self, void *);
    static cChoreoHandlerIK *__fastcall DeletingDestructor(cChoreoHandlerIK *self, void *, uint32_t flags);
    static void __fastcall ReleaseInactive(cChoreoHandlerIK *self, void *);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
    static void __fastcall Update(void *face, void *, int32_t now);
    static bool __fastcall Handle(void *face, void *, void *request, bool add);
    static void __fastcall ResetUnowned(void *face, void *);
};

extern "C" const uint8_t AN_cChoreoHandlerIK_Constructor;

} // namespace nGZSceneDBAnim

#pragma warning(pop)
