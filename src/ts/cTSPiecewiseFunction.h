#pragma once
// cTSPiecewiseFunction (0x24 bytes, game vtable 0xdca4a0, 16 slots): piecewise-linear float function sorted by x,
// caching inverse segment widths (1 / dx) for evaluation. Implements cITSPiecewiseFunction (iid 0x1b5a2143) and serves
// as the primary base of cTSMotiveCurve.
//
// Standalone shape (docs/standalone-shape.md): real C++ class deriving from cITSPiecewiseFunction; the compiler emits
// the vtable. Hook-table RVAs forward through cTSPiecewiseFunctionAdapters (qualified non-virtual calls).
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSPiecewiseFunction : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x1b5a2143;

    virtual void Clear() = 0;                                             // slot 3  (0x54c260)
    virtual void Reset(int32_t capacity) = 0;                             // slot 4  (0x54c280)
    virtual void AddPoint(void *point) = 0;                               // slot 5  (0x54ba70)
    virtual void ParsePoints(const char *text) = 0;                       // slot 6  (0x54ba80)
    virtual int32_t GetMonotonicity() = 0;                                // slot 7  (0x54bd40)
    virtual float Evaluate(float x) = 0;                                  // slot 8  (0x54bdb0)
    virtual int32_t GetPointCount() = 0;                                  // slot 9  (0x54be50)
    virtual void *GetPoint(void *out, int32_t index) = 0;                 // slot 10 (0x54c1e0)
    virtual float *GetXRange(float *out) = 0;                             // slot 11 (0x54bb50)
    virtual float *GetYRangeInXInterval(float *out, const float *x) = 0;  // slot 12 (0x54bba0)
    virtual float *GetYRange(float *out) = 0;                             // slot 13 (0x54bcd0)
    virtual ~cITSPiecewiseFunction() = default;                           // slot 14 (0x47e350)
    virtual uint32_t ReleaseNoDelete() = 0;                               // slot 15 (0x54c250)
};

class cTSPiecewiseFunction : public cITSPiecewiseFunction {
public:
    static constexpr uint32_t kVTable = 0xdca4a0;
    static constexpr uint32_t kIid = cITSPiecewiseFunction::kIid;

    struct Point {
        float x;
        float y;
    };
    static_assert(sizeof(Point) == 8, "cTSPiecewiseFunction::Point size");

    enum Monotonicity : int32_t {
        kEmpty = 0,
        kConstant = 1,
        kNonDecreasing = 2,
        kNonIncreasing = 3,
        kNonMonotonic = 4,
    };

    cTSPiecewiseFunction();                                               // 0x54b890
    cTSPiecewiseFunction(const cTSPiecewiseFunction &other);              // 0x47e070
    cTSPiecewiseFunction &operator=(const cTSPiecewiseFunction &) = default;
    ~cTSPiecewiseFunction() override;                                     // 0x54b8e0 / slot 14 (0x47e350)

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override;              // slot 0  (0x54c220)
    uint32_t AddRef() override;                                           // slot 1  (0x148fb0, folded)
    uint32_t Release() override;                                          // slot 2  (0x1f0210, folded)

    // cITSPiecewiseFunction
    void Clear() override;                                                // slot 3  (0x54c260)
    void Reset(int32_t capacity) override;                                // slot 4  (0x54c280)
    void AddPoint(void *point) override;                                  // slot 5  (0x54ba70)
    void ParsePoints(const char *text) override;                          // slot 6  (0x54ba80)
    int32_t GetMonotonicity() override;                                   // slot 7  (0x54bd40)
    float Evaluate(float x) override;                                     // slot 8  (0x54bdb0)
    int32_t GetPointCount() override;                                     // slot 9  (0x54be50)
    void *GetPoint(void *out, int32_t index) override;                    // slot 10 (0x54c1e0)
    float *GetXRange(float *out) override;                                // slot 11 (0x54bb50)
    float *GetYRangeInXInterval(float *out, const float *x) override;     // slot 12 (0x54bba0)
    float *GetYRange(float *out) override;                                // slot 13 (0x54bcd0)
    uint32_t ReleaseNoDelete() override;                                  // slot 15 (0x54c250)

    // Non-virtual helpers
    void AddPointSorted(const Point *point, bool recomputeInvDx);         // 0x54b990
    void RecomputeInvDx();                                                // 0x54c2f0
    void Simplify();                                                      // 0x54be60

    uint32_t mRefCount;           // +0x04
    std::vector<Point> mPoints;   // +0x08
    std::vector<float> mInvDx;    // +0x14
    int32_t mMaxPoints;           // +0x20 (-1 = unbounded)
};

static_assert(sizeof(cTSPiecewiseFunction) == 0x24, "cTSPiecewiseFunction size");
static_assert(offsetof(cTSPiecewiseFunction, mRefCount) == 0x04, "mRefCount");
static_assert(offsetof(cTSPiecewiseFunction, mPoints) == 0x08, "mPoints");
static_assert(offsetof(cTSPiecewiseFunction, mInvDx) == 0x14, "mInvDx");
static_assert(offsetof(cTSPiecewiseFunction, mMaxPoints) == 0x20, "mMaxPoints");

// Qualified non-virtual forwarders for the hook table (never hook a virtual method pointer directly).
struct cTSPiecewiseFunctionAdapters {
    using Self = cTSPiecewiseFunction;
    static Self *__fastcall Construct(Self *self, void *);
    static Self *__fastcall CopyConstruct(Self *self, void *, const Self *other);
    static void __fastcall Destruct(Self *self, void *);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static void __fastcall Clear(Self *self, void *);
    static void __fastcall Reset(Self *self, void *, int32_t capacity);
    static void __fastcall AddPoint(Self *self, void *, void *point);
    static void __fastcall ParsePoints(Self *self, void *, const char *text);
    static int32_t __fastcall GetMonotonicity(Self *self, void *);
    static float __fastcall Evaluate(Self *self, void *, float x);
    static int32_t __fastcall GetPointCount(Self *self, void *);
    static void *__fastcall GetPoint(Self *self, void *, void *out, int32_t index);
    static float *__fastcall GetXRange(Self *self, void *, float *out);
    static float *__fastcall GetYRangeInXInterval(Self *self, void *, float *out, const float *x);
    static float *__fastcall GetYRange(Self *self, void *, float *out);
    static uint32_t __fastcall ReleaseNoDelete(Self *self, void *);
    static void __fastcall AddPointSorted(Self *self, void *, const Self::Point *point, uint8_t recomputeInvDx);
    static void __fastcall RecomputeInvDx(Self *self, void *);
    static void __fastcall Simplify(Self *self, void *);
};
