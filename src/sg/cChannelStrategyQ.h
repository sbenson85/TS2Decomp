#pragma once
#include "sg/cChannelStrategy.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cChannelStrategyQ (lane 261117r, row AN-2c; real C++ inheritance since lane 261122s): the strategy
// singleton for quaternion channels (x, y, z, w). RVAs are 1.18.0.187. It blends by spherical interpolation (QuatSlerp)
// or by composing half-angle rotations (QuatMultiply), and its key slots turn Euler angles in degrees from the keys
// proxy into quaternions.
//
// The RTTI's bases: virtual cIChannelStrategyQ (on virtual cIChannelStrategy, on virtual cIGZUnknown). Unlike
// cChannelStrategyXYZ it is not a cChannelStrategy: its constructor writes everything itself. The layout is the
// compiler's (checked below and by the tests against the image's words):
// cChannelStrategyQ (0x28 bytes):
//   +0x00 primary vtable 0xe62c48 (1 slot: the deleting destructor)
//   +0x04 vbptr 0xe62c80 {-4, 0x10, 0x18, 0x20}: word 1 the cIGZUnknown face (+0x14), word 2 the cIChannelStrategy face
//         (+0x1c), word 3 the cIChannelStrategyQ part (+0x24), all from +4
//   +0x08 reference count (AddRef / Release: bodies the image folds with other classes')
//   +0x0c mode byte (0 at construction): key slots 5 and 6 take a single key set (slot 56) when it is non-zero, else
//         the two neighbouring keys (slot 54) and a slerp between them
//   +0x10 vtordisp of the unknown face, +0x14 the cIGZUnknown face, vtable 0xe62c50 (QI 0x9e09d0)
//   +0x18 vtordisp of the strategy face, +0x1c the cIChannelStrategy face, vtable 0xe62c60 (slot 7 is cChannelStrategy's
//         Evaluate body)
//   +0x20 the cIChannelStrategy part's vbptr 0xe62c90, +0x24 the cIChannelStrategyQ part's vbptr 0xe62c98
// Face slots are vtordisp thunks (the image's), so a hooked body's `this` is the face: the hook rows take the adapters
// below.
namespace nGZSceneDBAnim {

// The quaternion strategy's interface: no slots of its own (iid 0xdb115e90).
class cIChannelStrategyQ : public virtual cIChannelStrategy {
public:
    static constexpr uint32_t kIid = 0xdb115e90;
};

// The quaternion keys cache slot 5 keeps (0x68 bytes): for each of the two keys, the radian Euler angles last seen,
// the sine and cosine of each half angle, and the quaternion they compose to.
struct QKeyCache {
    float euler[3];         // +0x00
    float sinCos[6];        // +0x0c: sin x, cos x, sin y, cos y, sin z, cos z
    float quat[4];          // +0x24
    float eulerB[3];        // +0x34
    float sinCosB[6];       // +0x40
    float quatB[4];         // +0x58
};
static_assert(sizeof(QKeyCache) == 0x68);

class cChannelStrategyQ : public virtual cIChannelStrategyQ {
public:
    static constexpr uint32_t kSize = 0x28;
    static constexpr uint32_t kClassId = 0x9b11af6f;
    static constexpr uint32_t kCell = 0x10f5ba0; // the singleton
    static constexpr ptrdiff_t kUnknownFaceOffset = 0x14, kStrategyFaceOffset = 0x1c;

    cChannelStrategyQ();                      // 0x9df280, ret 4 (the most-derived flag)
    virtual ~cChannelStrategyQ();             // 0x9df330; primary slot 0 the deleting destructor, 0x9df380
    static void *__cdecl Instance();          // 0x9e05b0: the singleton (cell 0x10f5ba0)
    static void *__cdecl InstanceUnknown();   // 0x9e0580
    static uint32_t __cdecl ClassId();        // 0x9e05a0

    // cIGZUnknown.
    bool QueryInterface(uint32_t riid, void **ppv) override;  // 0x9e09d0
    uint32_t AddRef() override;
    uint32_t Release() override;

    // cIChannelStrategy. `dst`, `src`, `a`, `b` and the `sources` are cIChannelData faces holding 4 floats.
    // Slot 0, 0x9df3b0: the product of each source's rotation scaled by its weight (half angle acos(w) scaled, about the
    // same axis), in source order; dst's flag set when a source with a positive weight has its flag. One source at least.
    void Blend(ifaces::cIChannelData *dst, uint32_t count, ifaces::cIChannelData *const *sources,
            const float *weights) override;
    // Slot 1, 0x9e0600: one source is copied; otherwise each next source is slerped in at weight / (running sum).
    void BlendNormalized(ifaces::cIChannelData *dst, uint32_t count, ifaces::cIChannelData *const *sources,
            const float *weights, bool normalize) override;
    // Slot 2, 0x9e0750: slerp from a to b at wb (both scaled by 1 / their sum when `normalize` and it is not 0).
    void Blend2(ifaces::cIChannelData *dst, ifaces::cIChannelData *a, float wa, ifaces::cIChannelData *b, float wb,
            bool normalize) override;
    // slot 3, 0x9e0950: x, y, z negated, w kept, src's flag
    void Negate(ifaces::cIChannelData *dst, ifaces::cIChannelData *src) override;
    void Clear(ifaces::cIChannelData *dst) override;              // slot 4, 0x9e0a50: the identity (0, 0, 0, 1)
    // Slot 5, 0x9dfda0: the keys' rotation at `time` into `out` through `cache` (a QKeyCache; only what changed is
    // recomputed).
    bool ApplyKeysCached(float time, int32_t *ids, void *cache, float *out, cISharedChannelCubicKeys *keys) override;
    // Slot 6, 0x9df670: the keys' rotation at `time` into dst, and dst's flag from keys slot 27. Returns true.
    bool ApplyKeys(float time, int32_t *ids, ifaces::cIChannelData *dst, cISharedChannelCubicKeys *keys) override;
    // Slot 7: the image's table holds cChannelStrategy's body (0x9de0d0): ZeroKeyRange.
    uint32_t Evaluate(cISharedChannelCubicKeys *keys, float t1, float t2, float end, uint32_t refuseEmpty) override;

    uint32_t mRefCount = 0; // +0x08
    uint8_t mMode = 0;      // +0x0c
};
static_assert(offsetof(cChannelStrategyQ, mRefCount) == 8 && offsetof(cChannelStrategyQ, mMode) == 0xc);

// The hook rows' entry points: `this` as the image passes it (the object for the destructors, the face for the face
// slots), in ecx (__fastcall, edx unused).
struct cChannelStrategyQAdapters {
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
    static bool __fastcall ApplyKeysCached(void *face, void *, float time, int32_t *ids, QKeyCache *cache,
                                           float *out, cISharedChannelCubicKeys *keys);
    static bool __fastcall ApplyKeys(void *face, void *, float time, int32_t *ids, ifaces::cIChannelData *dst,
            cISharedChannelCubicKeys *keys);
};

// Our compiler's constructor (thiscall, the most-derived flag on the stack), named for the hook row.
extern "C" const uint8_t AN_cChannelStrategyQ_Constructor;

} // namespace nGZSceneDBAnim

TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelStrategyQ *, 10f5ba0); // the singleton's cell
