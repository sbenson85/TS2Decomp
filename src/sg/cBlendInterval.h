#pragma once
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cBlendInterval (lane 261119a, row AN-3e; real C++ inheritance since lane 261123a): one linear blend
// over a duration, from a start value A at time 0 to an end value B at time D, with the integral of that ramp and its
// inverse (the time at which the integral reaches a value). RVAs are 1.18.0.187. Objects come from the class's own pool
// (0xa1fa90, 0x30-byte elements; the block list is freed at exit by 0xd95b00, the image's).
namespace nGZSceneDBAnim {

// cIBlendInterval (iid 0x4b96aa0d): the interval's interface, on the virtual cIGZUnknown (its vbptr after its vtable).
// The image's own tables: 0xe66dcc (this one) and 0xe66e04 (its cIGZUnknown). Float results come back on the x87 stack.
class cIBlendInterval : public virtual cIGZUnknown {
public:
    virtual void SetMode(uint32_t mode) = 0;       // 0
    virtual void SetStart(float value) = 0;        // 1: A
    virtual void SetEnd(float value) = 0;          // 2: B
    virtual void SetDuration(float value) = 0;     // 3: D
    virtual uint32_t Mode() = 0;                   // 4
    virtual float Start() = 0;                     // 5
    virtual float End() = 0;                       // 6
    virtual float Duration() = 0;                  // 7
    virtual bool IsConstant() = 0;                 // 8: A == B
    virtual bool AnyNegative() = 0;                // 9: A or B below 0
    virtual float Evaluate(float t) = 0;           // 10: the ramp at t
    virtual float Integral(float from, float to) = 0; // 11: its area over [from, to]
    // 12: the time from `from` at which the area reaches `amount`, into *at; the amount left past D. st0 unrounded on
    // one path (a double; the callers' float return reads the same register).
    virtual double Solve(float from, float amount, float *at) = 0;
};

// cBlendInterval (0x30 bytes, from the compiler, checked below): the RTTI's base virtual cIBlendInterval.
//   +0x00 primary vtable (the image's 0xe66e14: 0 the deleting destructor 0xa1fb30)
//   +0x04 vbptr (the image's 0xe66e60 {-4, 0x1c, 0x24}: the cIGZUnknown and the face)
//   +0x08 reference count (the image's shared AddRef 0x9d8e10 / Release 0x9d8ee0)
//   +0x0c mode, 1 at construction; +0x10 A; +0x14 B; +0x18 D (face slots 0, 2-7: bodies the image shares, not hooked;
//         slot 3's also cBlendFunction2's)
//   +0x1c vtordisp, +0x20 cIGZUnknown (the image's 0xe66e1c; QueryInterface 0xa1fc80)
//   +0x24 vtordisp, +0x28 the cIBlendInterval face (the image's 0xe66e2c, 13 slots), its vbptr +0x2c (0xe66e6c)
// The image's face bodies take `this` = object + 0x28 (every face slot a vtordisp thunk `sub ecx, [ecx - 4]; jmp body`,
// the image's, not hooked; six bodies sit in one db function with their thunk, db/missed-functions.jsonl), the
// cIGZUnknown's QueryInterface object + 0x20; the hooks reach our overrides through cBlendIntervalAdapters.
class cBlendInterval : public virtual cIBlendInterval {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr int32_t kUnknownOffset = 0x20; // the cIGZUnknown's static place
    static constexpr int32_t kFaceOffset = 0x28;    // the cIBlendInterval face's

    // 0xa1f9b0 (ret 4, the most-derived flag): mode 1, A, B and D 0, reference count 0.
    cBlendInterval();
    // 0xa1fa50: nothing to destroy.
    virtual ~cBlendInterval(); // primary slot 0: the deleting destructor 0xa1fb30 (back to the pool)
    cBlendInterval(const cBlendInterval &) = delete;
    cBlendInterval &operator=(const cBlendInterval &) = delete;

    // 0xa1fb70 (__cdecl): a new interval from the pool; its cIGZUnknown.
    static cIGZUnknown *__cdecl Create();
    // 0xa1fa90 (__cdecl, the size not read): an element of the pool.
    static void *__cdecl PoolAlloc(uint32_t size);
    // 0xa1fb10 (__cdecl): an element back to the pool (null ignored).
    static void __cdecl PoolFree(void *element);
    static void *operator new(size_t size) { return PoolAlloc(uint32_t(size)); }
    static void operator delete(void *element) { PoolFree(element); }

    // ---- cIGZUnknown (this = object + 0x20) ----
    // 0xa1fc80: false with no ppv; iid 1 gives the cIGZUnknown, 0x4b96aa0d the face, each AddRef'd; any other false.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override;  // 1 (0x9d8e10, shared): the count, incremented
    uint32_t Release() override; // 2 (0x9d8ee0, shared): the count decremented; at 0 the object deleted, 0 returned

    // ---- cIBlendInterval (this = object + 0x28) ----
    void SetMode(uint32_t mode) override;        // 0 (0x2b6b80, shared)
    void SetStart(float value) override;         // 1, 0xa1fce0
    void SetEnd(float value) override;           // 2 (0x9d6fe0, shared)
    void SetDuration(float value) override;      // 3 (0xa1f5e0, shared)
    uint32_t Mode() override;                    // 4 (0x2b6340, shared)
    float Start() override;                      // 5 (0x9e3680, shared)
    float End() override;                        // 6 (0x9d6640, shared)
    float Duration() override;                   // 7 (0xa0be70, shared)
    bool IsConstant() override;                  // 8, 0xa1fc40
    bool AnyNegative() override;                 // 9, 0xa1fc60
    float Evaluate(float t) override;            // 10, 0xa1fed0
    float Integral(float from, float to) override; // 11, 0xa1fbc0
    double Solve(float from, float amount, float *at) override; // 12, 0xa1fd00

    uint32_t mRefCount; // +0x08
    uint32_t mMode;     // +0x0c
    float mStart;       // +0x10 A
    float mEnd;         // +0x14 B
    float mDuration;    // +0x18 D
};
static_assert(offsetof(cBlendInterval, mRefCount) == 8 && offsetof(cBlendInterval, mMode) == 0xc &&
                  offsetof(cBlendInterval, mStart) == 0x10 && offsetof(cBlendInterval, mEnd) == 0x14 &&
                  offsetof(cBlendInterval, mDuration) == 0x18 && sizeof(cBlendInterval) == cBlendInterval::kSize,
              "cBlendInterval layout");

// The RVA hooks' entry points (src/hook/tables/AnimBlend.cpp): each the class's member, called qualified, `this` from
// the static place the image's body takes (the cIGZUnknown's, the face's); the destructors take the object.
struct cBlendIntervalAdapters {
    static void __fastcall Destruct(cBlendInterval *self, void *);                                // 0xa1fa50
    static cBlendInterval *__fastcall DeletingDestructor(cBlendInterval *self, void *, uint32_t flags); // 0xa1fb30
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);      // 0xa1fc80
    static void __fastcall SetStart(void *face, void *, float value);                            // 0xa1fce0
    static bool __fastcall IsConstant(void *face, void *);                                        // 0xa1fc40
    static bool __fastcall AnyNegative(void *face, void *);                                       // 0xa1fc60
    static float __fastcall Evaluate(void *face, void *, float t);                                // 0xa1fed0
    static float __fastcall Integral(void *face, void *, float from, float to);                   // 0xa1fbc0
    static double __fastcall Solve(void *face, void *, float from, float amount, float *at);      // 0xa1fd00
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4), by a C name
// the linker resolves (/alternatename in cBlendInterval.cpp). A code address.
extern "C" const uint8_t AN_cBlendInterval_Constructor;

} // namespace nGZSceneDBAnim
