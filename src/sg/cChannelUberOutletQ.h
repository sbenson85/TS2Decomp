#pragma once

#include "sg/cChannelUberOutlet.h"

namespace nGZSceneDBAnim {

// cIChannelUberOutletQ (iid 0xebb6bf80): the quaternion outlet's own face, 2 slots on the outlet face (a virtual base,
// with its own vbptr).
class cIChannelUberOutletQ : public virtual cIChannelUberOutlet {
public:
    virtual void SetApplyAdditiveWithoutSample(uint8_t enabled) = 0; // 0
    virtual bool SampleRotation(uint32_t time, float *out) = 0;     // 1: out the blended quaternion
};

// nGZSceneDBAnim::cChannelUberOutletQ (real C++ inheritance since lane 261122s): blends the channel records'
// quaternions (slerp by layer weight, the additive records multiplied on top) and hands the rotation to the target
// transform node. The RTTI's bases: virtual cIChannelUberOutletQ, then cChannelUberOutlet. Objects come from the
// class's own pool (0x9ec540 / 0x9ec5c0: the free list at 0x1064320).
//
// Layout (0x11c bytes; the compiler's, checked below and by the slots test):
//   +0x00..+0xdf the base's part (its primary vtable the image's 0xe63d00, one slot: the deleting destructor 0x9ec5e0;
//         the vbptr the image's vbtable 0xe63e2c; the referent face the image's 0xe63d08)
//   +0xe0..+0xf3 the fields below
//   +0xf4 vtordisp, +0xf8 cIGZUnknown (the image's 0xe63d28)
//   +0xfc vtordisp, +0x100 the cIChannelUberOutlet face (0xe63d38), +0x104 its vbptr (0xe63e40)
//   +0x108 vtordisp, +0x10c the cIChannelUberOutletQ face (0xe63db4), +0x110 its vbptr (0xe63e48)
//   +0x114 vtordisp, +0x118 cIExtension (0xe63dc0)
#pragma warning(push)
#pragma warning(disable : 4250)
class cChannelUberOutletQ : public virtual cIChannelUberOutletQ, public cChannelUberOutlet {
public:
    static constexpr uint32_t kIid = 0xebb6bf80;
    static constexpr uint32_t kClassId = 0x2bb6bfb3;
    static constexpr size_t kSize = 0x11c;
    static constexpr uint32_t kPoolHead = 0x1064320;
    static constexpr int32_t kOutletFaceOffset = 0x100, kQFaceOffset = 0x10c, kExtensionFaceOffset = 0x118;

    // 0x9ec380 (ret 4: the most-derived flag): the base's part, the class's vtables, then additive-without-sample off
    // (the rotation is left as it was).
    cChannelUberOutletQ();
    // 0x9ec4b0: the class's vtables back, then the base's destructor (no members of its own to release).
    ~cChannelUberOutletQ() override;

    // The class's pool (the deleting destructor 0x9ec5e0 frees through it; Create 0x9ecb60 allocates from it).
    static void *__cdecl PoolAllocate(uint32_t bytes); // 0x9ec540
    static void __cdecl PoolFree(void *block);         // 0x9ec5c0
    static void *operator new(size_t bytes) { return PoolAllocate(uint32_t(bytes)); }
    static void operator delete(void *block) { PoolFree(block); }
    static cIGZUnknown *__cdecl Create(); // 0x9ecb60: a new object's cIGZUnknown (uncounted)
    static uint32_t __cdecl ClassId();    // 0x9ecbe0

    // ---- cIGZUnknown, the referent face (+0xc) ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0x9eccb0: kIid the quaternion face, else the base's
    cPersistTypeInfo GetTypeInfo() override;                // 0x9ece20: {"cChannelUberOutletQ", kClassId, 1}

    // ---- cIExtension (this = object + 0x118) ----
    nGZSceneGraph::cIExtension *Clone() override; // 15, folded return-zero
    bool IsKindOf(uint32_t iid) override;         // 23, 0x9ecdf0
    const char *GetTypeName() override;           // 25, 0x9ecb30

    // ---- cIChannelUberOutlet (this = object + 0x100) ----
    void Apply(uint32_t time) override; // 2, 0x9ec660

    // ---- cIChannelUberOutletQ (this = object + 0x10c) ----
    void SetApplyAdditiveWithoutSample(uint8_t enabled) override; // 0, 0x9ecd60
    bool SampleRotation(uint32_t time, float *out) override;     // 1, 0x9ec730

    uint8_t applyAdditiveWithoutSample; // +0xe0: the additive records apply even when no layer sampled
    float rotation[4];                 // +0xe4, the last blend
};
#pragma warning(pop)

static_assert(sizeof(cChannelUberOutletQ) == cChannelUberOutletQ::kSize);
static_assert(offsetof(cChannelUberOutletQ, applyAdditiveWithoutSample) == 0xe0);
static_assert(offsetof(cChannelUberOutletQ, rotation) == 0xe4);

// The RVA hooks' entry points (src/hook/tables/AnimChannels.cpp): each the class's member called qualified, `this` from
// the static place of the face the image's body takes (+0xc the referent face, +0x100 the outlet face, +0x10c the
// quaternion face, +0x118 cIExtension).
struct cChannelUberOutletQAdapters {
    using Self = cChannelUberOutletQ;
    static void __fastcall Destruct(Self *self, void *);                                            // 0x9ec4b0
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                 // 0x9ec5e0
    static bool __fastcall QueryInterface(void *referent, void *, uint32_t iid, void **out);        // 0x9eccb0
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *referent, void *, cPersistTypeInfo *out); // 0x9ece20
    static bool __fastcall IsKindOf(void *extension, void *, uint32_t iid);                         // 0x9ecdf0
    static const char *__fastcall GetTypeName(void *extension, void *);                             // 0x9ecb30
    static void __fastcall Apply(void *outlet, void *, uint32_t time);                              // 0x9ec660
    static void __fastcall SetApplyAdditiveWithoutSample(void *face, void *, uint8_t enabled);      // 0x9ecd60
    static bool __fastcall SampleRotation(void *face, void *, uint32_t time, float *out);           // 0x9ec730
};

using cChannelUberOutletQPool = cOutletPool<0x11c, 0x8e00>;

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4).
extern "C" const uint8_t AN_cChannelUberOutletQ_Constructor;

} // namespace nGZSceneDBAnim

TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelUberOutletQPool, 1064314);
