#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "sg/cSharedChannelCubicKeys.h"
#include "ifaces/cIChannelData.h"
#include "ifaces/cIChannelType.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cChannelStrategy and cChannelStrategyXYZ (lane 261117o, row AN-2b; real C++ inheritance since lane
// 261122s): the stateless singletons a channel type hands out (framework GetClassObject, iid 0xdb0170e7) to blend,
// negate, clear and key channel data. RVAs are 1.18.0.187. Every strategy slot takes cIChannelData faces
// (sg/cChannelData.h: slot 1 the values to write, 7 the values to read, 5 the channel type, 4 SetFlag, 8 the flag, 3
// SetValues) and never reads `this`.
//
// The RTTI's bases: cChannelStrategy on virtual cIChannelStrategy (itself on virtual cIGZUnknown); cChannelStrategyXYZ on
// virtual cIChannelStrategyXYZ (on virtual cIChannelStrategy), then cChannelStrategy. The layouts are the compiler's
// (checked below and by the tests against the image's words):
// cChannelStrategy (0x20 bytes):
//   +0x00 primary vtable 0xe62b1c (1 slot: the deleting destructor)
//   +0x04 vbptr 0xe62b54: word 1 = the cIGZUnknown face (+0x10), word 2 = the cIChannelStrategy face (+0x18), from +4
//   +0x08 reference count
//   +0x0c vtordisp of the unknown face, +0x10 cIGZUnknown face, vtable 0xe62b24 (QI 0x9de950; AddRef, Release: bodies
//         the image folds with other classes')
//   +0x14 vtordisp of the strategy face, +0x18 cIChannelStrategy face, vtable 0xe62b34 (8 slots)
//   +0x1c the cIChannelStrategy part's vbptr 0xe62b60
// cChannelStrategyXYZ (0x28 bytes): vbptr 0xe62bd8 (word 1 = +0x14, word 2 = +0x1c, word 3 = the cIChannelStrategyXYZ
// part, +0x24), its own reference count +0xc (the base's at +8 stays 0), vtables 0xe62ba0 / 0xe62ba8 / 0xe62bb8 (the
// strategy slots are vtordisp thunks to the base's bodies), parts' vbptrs at +0x20 (0xe62be8) and +0x24 (0xe62bf0).
//
// The image's face slots are vtordisp thunks `sub ecx, [ecx - 4]; jmp body`, so a hooked body's `this` is the face: the
// hook rows take the adapters below, which find the object at the face's offset and call the member.
namespace nGZSceneDBAnim {

// The strategy interface (cIChannelStrategy::vftable 0xe62ae8; slot order = declaration order). `dst`, `src`, `a`, `b`
// and the `sources` are cIChannelData faces.
class cIChannelStrategy : public virtual cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xdb0170e7;

    // Slot 0: dst = sum of weights[k] * sources[k].
    virtual void Blend(ifaces::cIChannelData *dst, uint32_t count, ifaces::cIChannelData *const *sources,
            const float *weights) = 0;
    // Slot 1: Blend with the weights normalised.
    virtual void BlendNormalized(ifaces::cIChannelData *dst, uint32_t count, ifaces::cIChannelData *const *sources,
            const float *weights, bool normalize) = 0;
    // Slot 2: dst = wa * a + wb * b.
    virtual void Blend2(ifaces::cIChannelData *dst, ifaces::cIChannelData *a, float wa, ifaces::cIChannelData *b,
            float wb, bool normalize) = 0;
    virtual void Negate(ifaces::cIChannelData *dst, ifaces::cIChannelData *src) = 0; // slot 3
    virtual void Clear(ifaces::cIChannelData *dst) = 0;             // slot 4
    // Slot 5: the keys' values at `time` into `out` through a per-caller cache (cChannelStrategyQ's).
    virtual bool ApplyKeysCached(float time, int32_t *ids, void *cache, float *out, cISharedChannelCubicKeys *keys) = 0;
    // Slot 6: the keys' values at `time` into dst.
    virtual bool ApplyKeys(float time, int32_t *ids, ifaces::cIChannelData *dst, cISharedChannelCubicKeys *keys) = 0;
    // Slot 7: a key range cut to zero (ZeroKeyRange).
    virtual uint32_t Evaluate(cISharedChannelCubicKeys *keys, float t1, float t2, float end, uint32_t refuseEmpty) = 0;
};

// The XYZ strategy's interface: no slots of its own (iid 0xbbd60393).
class cIChannelStrategyXYZ : public virtual cIChannelStrategy {
public:
    static constexpr uint32_t kIid = 0xbbd60393;
};

class cChannelStrategy : public virtual cIChannelStrategy {
public:
    static constexpr uint32_t kSize = 0x20;
    static constexpr uint32_t kClassId = 0xdbd60b2f;
    static constexpr uint32_t kCell = 0x10f5b98;       // the singleton
    static constexpr ptrdiff_t kUnknownFaceOffset = 0x10, kStrategyFaceOffset = 0x18;

    cChannelStrategy();                       // 0x9ddc10, ret 4 (the most-derived flag)
    virtual ~cChannelStrategy();              // 0x9ddc90; primary slot 0 the deleting destructor, 0x9ddce0
    static void *__cdecl Instance();          // 0x9de140: the singleton (cell 0x10f5b98)
    static void *__cdecl InstanceUnknown();   // 0x9de110: the singleton as its cIGZUnknown
    static uint32_t __cdecl ClassId();        // 0x9de130

    // cIGZUnknown.
    bool QueryInterface(uint32_t riid, void **ppv) override;  // 0x9de950
    uint32_t AddRef() override;
    uint32_t Release() override;

    // cIChannelStrategy (each described at its body in cChannelStrategy.cpp).
    void Blend(ifaces::cIChannelData *dst, uint32_t count, ifaces::cIChannelData *const *sources,
            const float *weights) override;  // 0x9ddd10
    void BlendNormalized(ifaces::cIChannelData *dst, uint32_t count, ifaces::cIChannelData *const *sources,
            const float *weights,
                         bool normalize) override;                                                // 0x9de190
    void Blend2(ifaces::cIChannelData *dst, ifaces::cIChannelData *a, float wa, ifaces::cIChannelData *b, float wb,
            bool normalize) override;  // 0x9de560
    void Negate(ifaces::cIChannelData *dst, ifaces::cIChannelData *src) override;  // 0x9de800
    void Clear(ifaces::cIChannelData *dst) override;  // 0x9def90
    bool ApplyKeysCached(float time, int32_t *ids, void *cache, float *out, cISharedChannelCubicKeys *keys) override;
    bool ApplyKeys(float time, int32_t *ids, ifaces::cIChannelData *dst,
                   cISharedChannelCubicKeys *keys) override;  // 0x9de040
    uint32_t Evaluate(cISharedChannelCubicKeys *keys, float t1, float t2, float end, uint32_t refuseEmpty) override;    // 0x9de0d0

    uint32_t mRefCount = 0; // +0x08
};
static_assert(offsetof(cChannelStrategy, mRefCount) == 8);

// 0x9de9b0 (cdecl, sg/cChannelEvaluate.cpp, lane 261118c): `keys` is a cubic keys channel's keys face (face 2 of
// cSharedChannelCubicKeys). Nothing when t1 > t2, or when the low byte of `refuseEmpty` is set and t1 == t2 (an empty
// range); else for each component (the target's slot 3 count) the curve between t1 and t2 is cut to zero: the whole
// curve becomes one zero
// key when t1 is 0 and t2 is `end`; otherwise the keys inside the range are erased and zero keys put at t1 and (when
// t2 < end) t2, beside keys holding the curve's value and slope there, the tangents made per time unit around the edit.
// Returns 0. eax-ignored: the original's eax at return is whatever its last call left (Evaluate passes it on, and its
// callers do not read it); the test stands the function in on both sides.
uint32_t __cdecl ZeroKeyRange(cISharedChannelCubicKeys *keys, float t1, float t2, float end, uint32_t refuseEmpty);

class cChannelStrategyXYZ : public virtual cIChannelStrategyXYZ, public cChannelStrategy {
public:
    static constexpr uint32_t kSize = 0x28;
    static constexpr uint32_t kClassId = 0x3b11af68;
    static constexpr uint32_t kCell = 0x10f5b9c;
    static constexpr ptrdiff_t kUnknownFaceOffset = 0x14, kStrategyFaceOffset = 0x1c;

    cChannelStrategyXYZ();                    // 0x9defd0, ret 4
    ~cChannelStrategyXYZ() override;          // 0x9df080; primary slot 0 0x9df0d0
    static void *__cdecl Instance();          // 0x9df150: the singleton (cell 0x10f5b9c)
    static void *__cdecl InstanceUnknown();   // 0x9df120
    static uint32_t __cdecl ClassId();        // 0x9df140

    bool QueryInterface(uint32_t riid, void **ppv) override;  // 0x9df1f0
    uint32_t AddRef() override;
    uint32_t Release() override;                               // 0x9df250

    // The class's own count, the one its AddRef and Release keep; it hides the base's (+8), which stays 0.
    uint32_t mRefCount = 0; // +0x0c
};
static_assert(offsetof(cChannelStrategyXYZ, mRefCount) == 0xc);

// The hook rows' entry points: `this` as the image passes it (the object for the constructor and destructors, the face
// for the face slots), in ecx (__fastcall, edx unused).
struct cChannelStrategyAdapters {
    static void __fastcall Destruct(void *self, void *);
    static void *__fastcall DeletingDestructor(void *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
    static void __fastcall Blend(void *face, void *, ifaces::cIChannelData *dst, uint32_t count,
            ifaces::cIChannelData *const *sources, const float *weights);
    static void __fastcall BlendNormalized(void *face, void *, ifaces::cIChannelData *dst, uint32_t count,
            ifaces::cIChannelData *const *sources,
                                           const float *weights, bool normalize);
    static void __fastcall Blend2(void *face, void *, ifaces::cIChannelData *dst, ifaces::cIChannelData *a, float wa,
            ifaces::cIChannelData *b, float wb, bool normalize);
    static void __fastcall Negate(void *face, void *, ifaces::cIChannelData *dst, ifaces::cIChannelData *src);
    static void __fastcall Clear(void *face, void *, ifaces::cIChannelData *dst);
    static bool __fastcall ApplyKeys(void *face, void *, float time, int32_t *ids, ifaces::cIChannelData *dst,
            cISharedChannelCubicKeys *keys);
    static uint32_t __fastcall Evaluate(void *face, void *, cISharedChannelCubicKeys *keys, float t1, float t2, float end,
                                        uint32_t refuseEmpty);
};
struct cChannelStrategyXYZAdapters {
    static void __fastcall Destruct(void *self, void *);
    static void *__fastcall DeletingDestructor(void *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
    static uint32_t __fastcall Release(void *unknown, void *);
};

// Our compiler's constructors (thiscall, the most-derived flag on the stack), named for the hook rows.
extern "C" const uint8_t AN_cChannelStrategy_Constructor;
extern "C" const uint8_t AN_cChannelStrategyXYZ_Constructor;

} // namespace nGZSceneDBAnim

TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelStrategy *, 10f5b98);
TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelStrategyXYZ *, 10f5b9c); // its cell
