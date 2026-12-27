#pragma once
// cTSMotiveCurve (0x2c bytes, game vtables +0 0xdca504 [16 slots] and +0x24 0xdca548 [7 slots]): a piecewise-linear
// motive curve stored inside cTSMotiveCurveSet. Derives from cTSPiecewiseFunction (+0) and cITSMotiveCurve (+0x24,
// iid 0x7bcdf303). Release is non-deleting (matches 0x54c250) because curve elements are owned by their vector.
//
// Standalone shape (docs/standalone-shape.md): real 2-face MI C++ class; the compiler emits both vtables and all
// +0x24 adjustor thunks.
#include "gz/cIGZUnknown.h"
#include "ts/cTSPiecewiseFunction.h"

#include <cstddef>
#include <cstdint>

class cITSMotiveCurve : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x7bcdf303;

    virtual cITSPiecewiseFunction *GetFunction() = 0;          // slot 3 (0x47e380, 4 B adjustor)
    virtual void SetMotiveIndex(int32_t index) = 0;            // slot 4 (0x1489e0, folded)
    virtual int32_t GetMotiveIndex() = 0;                      // slot 5 (0x147a30, 4 B folded)
    virtual float Evaluate(float x) = 0;                       // slot 6 (0x47e464 -> 0x47e450)
};

class cTSMotiveCurve : public cTSPiecewiseFunction, public cITSMotiveCurve {
public:
    static constexpr uint32_t kVTable = 0xdca504;
    static constexpr uint32_t kCurveFaceVTable = 0xdca548;
    static constexpr uint32_t kIid = cITSMotiveCurve::kIid;

    cTSMotiveCurve();                                          // default ctor (inlined in 0x47df80)
    cTSMotiveCurve(const cTSMotiveCurve &other) = default;     // copy ctor (inlined in 0x47dd60)
    cTSMotiveCurve &operator=(const cTSMotiveCurve &) = default;
    ~cTSMotiveCurve() override;                                // slot 14 (0x47e2f0)

    // cIGZUnknown (shared across +0 and +0x24; Release is non-deleting on both faces)
    bool QueryInterface(uint32_t riid, void **out) override;   // +0 slot 0 (0x47eaa0), +0x24 slot 0 thunk (0x47ead1)
    uint32_t AddRef() override;                                // +0 slot 1 (0x146a50), +0x24 slot 1 thunk (0x47e370)
    uint32_t Release() override;                               // +0 slot 2 (0x47eb10->0x54c250), +0x24 slot 2 thunk (0x47eb15)

    // cITSPiecewiseFunction / cITSMotiveCurve
    float Evaluate(float x) override;                          // +0 slot 8 (0x47e450), +0x24 slot 6 thunk (0x47e464)
    cITSPiecewiseFunction *GetFunction() override;             // +0x24 slot 3 (0x47e380, 4 B)
    void SetMotiveIndex(int32_t index) override;               // +0x24 slot 4 (0x1489e0, folded)
    int32_t GetMotiveIndex() override;                         // +0x24 slot 5 (0x147a30, 4 B folded)

    int32_t mMotiveIndex; // +0x28 (-1 = unset)
};

static_assert(sizeof(cTSMotiveCurve) == 0x2c, "cTSMotiveCurve size");
static_assert(offsetof(cTSMotiveCurve, mMotiveIndex) == 0x28, "mMotiveIndex");

struct cTSMotiveCurveAdapters {
    using Self = cTSMotiveCurve;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static float __fastcall Evaluate(Self *self, void *, float x);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
};
