#pragma once
#include "compgeom/CompGeom.h" // RigidTransform3
#include "gz/cIGZUnknown.h"
#include "sg/cChoreoRequest.h"
#include "sg/cIChoreoRequestAnim.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// nGZSceneDBAnim::cChoreoRequestAnim (lane 261124s): a request that plays an animation clip (its cIAnimResource, base
// slot 34) on a scene node: kind 1 (slot 27). Its Update moves the clip's time (AnimTime) and progress with the rate,
// wraps them for each loop and counts the loops down, or follows another request (its source) at a phase; then the
// weight follows the blend and the base does the rest. It also keeps the clip's IK targets (cIChoreoRequestAnim slots
// 0..1, 5..7). nTSSG::cChoreoRequestAnimFromCamera derives from it. RVAs are 1.18.0.187.
//
// The RTTI's bases: cChoreoRequestAnim on cChoreoRequest, and on virtual cIChoreoRequestAnim (on virtual cIChoreoRequest).
// MSVC 14.40 lays it out as the game's compiler did:
//   +0x00 the primary vtable (0xe621f4: the deleting destructor 0x9d7810, then the base's two)
//   +0x04 vbptr (0xe62344): words 1..3 the cIGZUnknown (+0xf0), the cIChoreoRequest (+0xf8), the cIChoreoRequestAnim
//         (+0x104), relative to +4
//   +0x08 .. +0xc8 the base's members, +0xc8 .. +0xec ours (below)
//   +0xec vtordisp, +0xf0 the cIGZUnknown face (0xe62204: QI 0x9d84f0 behind a thunk; the base's AddRef and Release)
//   +0xf4 vtordisp, +0xf8 the cIChoreoRequest face (0xe62214), +0xfc its vbptr (0xe62354)
//   +0x100 vtordisp, +0x104 the cIChoreoRequestAnim face (0xe62318, 11 slots), +0x108 its vbptr (0xe6235c)
// Every face slot is a vtordisp thunk: a body's `this` is the face's place in this layout (the base's bodies get theirs
// in the base layout: 0x24 lower), so the hook rows take the adapters below.
namespace nGZSceneDBAnim {

#pragma warning(push)
#pragma warning(disable : 4250) // cChoreoRequest's overrides inherited via dominance (the intent)
class cChoreoRequestAnim : public cChoreoRequest, public virtual cIChoreoRequestAnim {
public:
    static constexpr uint32_t kSize = 0x10c;
    static constexpr int32_t kUnknown = 0xf0, kFace = 0xf8, kAnimFace = 0x104; // the virtual bases' places
    static constexpr uint32_t kKind = 1;

    // 0x9d83c0: the factory of class 0xc9de69b6 (cDllCOMDirector's table): a new request (counted 0), its cIGZUnknown
    // (the allocator throws when out of memory).
    static void *Create();

    // 0x9d7600(ret 4: the most-derived flag): the base's defaults, no targets, phase 0.
    cChoreoRequestAnim();
    // 0x9d7750: the targets removed one by one from the front, LocoRequest cleared, then the lists freed and the base's.
    ~cChoreoRequestAnim() override; // primary slot 0 (the deleting destructor 0x9d7810)

    // cIGZUnknown (this = object + 0xf0).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x9d84f0: 0xc9de69ad, else the base's

    // cIChoreoRequest (this = object + 0xf8); the rest are the base's.
    bool Read(ifaces::cIGZIStream *stream) override;   // 0, 0x9d8450: the base's, then the phase (version 2)
    bool Write(ifaces::cIGZOStream *stream) override;  // 1, 0x9d8bf0
    void Update(int32_t now) override;                 // 2, 0x9d7980
    uint32_t Kind() override;                          // 27, shared_vf_2bc28f (folded; not hooked)
    int32_t EndTickEstimate(bool forever) override;    // 36, 0x9d8290
    int32_t TicksToTime(float time) override;          // 37, 0x9d8550
    int32_t DurationTicks(bool forever) override;      // 38, 0x9d87d0

    // cIChoreoRequestAnim (this = object + 0x104).
    void AddTarget(cIGZUnknown *object, const nGZCompGeom::RigidTransform3 *transform) override; // 0, 0x9d7840
    void RemoveTarget(int32_t index) override;          // 1, 0x9d8b10
    void SetLocoRequest(uint32_t value) override;            // 2, shared 0x326070 (folded; not hooked)
    void SetHoldTime(bool value) override;              // 3, 0x9d8c40
    void SetPhase(float phase) override;                // 4, shared 0x9d8c50 (folded; not hooked)
    cIGZUnknown *Target(int32_t index) override;        // 5, 0x9d84d0
    const nGZCompGeom::RigidTransform3 *TargetTransform(int32_t index) override; // 6, 0x9d84b0
    int32_t TargetCount() override;                     // 7, 0x9d84a0
    uint32_t LocoRequest() override;                         // 8, 0x9d30c0 (4 bytes)
    bool HoldTime() override;                           // 9, 0x9d83b0 (4 bytes)
    float Phase() override;                             // 10, 0x9d6280 (4 bytes)

    std::vector<fx::CountedRef<cIGZUnknown>> mTargets;           // +0xc8 counted through their own vtables
    std::vector<nGZCompGeom::RigidTransform3> mTargetTransforms; // +0xd4 one for each target
    uint32_t mLocoRequest = 0;                                   // +0xe0 the walk this animation runs on (not counted)
    bool mHoldTime = false;                                      // +0xe4
    float mPhase = 0.0f;                                         // +0xe8
};
#pragma warning(pop)
static_assert(sizeof(cChoreoRequestAnim) == cChoreoRequestAnim::kSize &&
                  offsetof(cChoreoRequestAnim, mTargets) == 0xc8 &&
                  offsetof(cChoreoRequestAnim, mTargetTransforms) == 0xd4 &&
                  offsetof(cChoreoRequestAnim, mLocoRequest) == 0xe0 && offsetof(cChoreoRequestAnim, mHoldTime) == 0xe4 &&
                  offsetof(cChoreoRequestAnim, mPhase) == 0xe8,
              "cChoreoRequestAnim layout");
static_assert(sizeof(std::vector<fx::CountedRef<cIGZUnknown>>) == 12 &&
                  sizeof(nGZCompGeom::RigidTransform3) == 0x1c,
              "cChoreoRequestAnim's lists");

// The hook entries' targets: the image's entry points (the bodies behind the image's vtordisp thunks, and the direct
// calls the destructor and the subclasses make), each the class's member called qualified (no dispatch).
struct cChoreoRequestAnimAdapters {
    static void __fastcall Destruct(cChoreoRequestAnim *self, void *);
    static cChoreoRequestAnim *__fastcall DeletingDestructor(cChoreoRequestAnim *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
    static bool __fastcall Read(void *face, void *, ifaces::cIGZIStream *stream);
    static bool __fastcall Write(void *face, void *, ifaces::cIGZOStream *stream);
    static void __fastcall Update(void *face, void *, int32_t now);
    static int32_t __fastcall EndTickEstimate(void *face, void *, bool forever);
    static int32_t __fastcall TicksToTime(void *face, void *, float time);
    static int32_t __fastcall DurationTicks(void *face, void *, bool forever);
    static void __fastcall AddTarget(void *anim, void *, cIGZUnknown *object, const nGZCompGeom::RigidTransform3 *t);
    static void __fastcall RemoveTarget(void *anim, void *, int32_t index);
    static void __fastcall SetHoldTime(void *anim, void *, bool value);
    static cIGZUnknown *__fastcall Target(void *anim, void *, int32_t index);
    static const nGZCompGeom::RigidTransform3 *__fastcall TargetTransform(void *anim, void *, int32_t index);
    static int32_t __fastcall TargetCount(void *anim, void *);
};

// The compiler's constructor (`??0cChoreoRequestAnim@nGZSceneDBAnim@@QAE@XZ`): the hook on 0x9d7600.
extern "C" const uint8_t AN_cChoreoRequestAnim_Constructor;

} // namespace nGZSceneDBAnim
