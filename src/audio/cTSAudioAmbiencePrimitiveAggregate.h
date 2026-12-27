#pragma once
// cTSAudioAmbiencePrimitiveAggregate and cTSAudioAmbienceGlobalTuningPrimitive: global primitives made of others, for the
// ambience layers' volumes, filters and conditions. The layers hold the aggregates as members and make a tuning primitive
// where their property set gives a primitive a response curve. RVAs are 1.18.0.187.
#include "audio/cITSAudioAmbiencePrimitive.h"
#include "audio/cTSAudioSoundManager.h" // AudioCurve
#include "gz/cRZAutoRefCount.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// The product of its primitives' values, worked out once until Invalidate; without primitives, a given value.
class cTSAudioAmbiencePrimitiveAggregate : public cITSAudioAmbienceGlobalPrimitive {
public:
    static constexpr uint32_t kVTable = 0xdaddf4;

    explicit cTSAudioAmbiencePrimitiveAggregate(float valueWhenEmpty) : mValueWhenEmpty(valueWhenEmpty) {} // 0x243a7f
    virtual ~cTSAudioAmbiencePrimitiveAggregate() = default; // 0x243ab0 / deleting 0x243abe (slot 8)
    cTSAudioAmbiencePrimitiveAggregate(const cTSAudioAmbiencePrimitiveAggregate &) = delete;
    cTSAudioAmbiencePrimitiveAggregate &operator=(const cTSAudioAmbiencePrimitiveAggregate &) = delete;

    // ---- cIGZUnknown ----
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0 (folded 0x237da7)
    uint32_t AddRef() override;                              // slot 1 (folded 0x148fb0)
    uint32_t Release() override;                             // slot 2 (folded 0x178b60)

    // ---- cITSAudioAmbienceGlobalPrimitive ----
    bool Init() override;                  // slot 3 (folded 0x144910)
    bool Shutdown() override;              // slot 4 (0x243b73)
    uint32_t GetId() override;             // slot 5 (folded 0x6c6b0)
    void Update(uint32_t seconds) override; // slot 6 (0x243b7e)
    float GetValue() override;             // slot 7 (0x243bb4)

    bool Add(cITSAudioAmbienceGlobalPrimitive *primitive); // 0x243add: false when it has it already
    void Clear();                                          // 0x243b66
    void Invalidate();                                     // 0x243b6e

    uint32_t mRefCount = 0;                                                  // +0x04
    float mValue = 0.0f;                                                     // +0x08
    bool mValid = false;                                                     // +0x0c mValue is the product
    float mValueWhenEmpty;                                                   // +0x10
    std::vector<cRZAutoRefCount<cITSAudioAmbienceGlobalPrimitive>> mPrimitives; // +0x14
};

static_assert(sizeof(cTSAudioAmbiencePrimitiveAggregate) == 0x20, "cTSAudioAmbiencePrimitiveAggregate size");
static_assert(offsetof(cTSAudioAmbiencePrimitiveAggregate, mPrimitives) == 0x14, "mPrimitives");

// Another primitive's value through a curve.
class cTSAudioAmbienceGlobalTuningPrimitive : public cITSAudioAmbienceGlobalPrimitive {
public:
    static constexpr uint32_t kVTable = 0xdade2c;

    cTSAudioAmbienceGlobalTuningPrimitive() = default;          // 0x243c31
    virtual ~cTSAudioAmbienceGlobalTuningPrimitive() = default; // 0x243c67 / deleting 0x243cb2 (slot 8)
    cTSAudioAmbienceGlobalTuningPrimitive(const cTSAudioAmbienceGlobalTuningPrimitive &) = delete;
    cTSAudioAmbienceGlobalTuningPrimitive &operator=(const cTSAudioAmbienceGlobalTuningPrimitive &) = delete;

    // ---- cIGZUnknown ----
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0 (folded 0x243a1a)
    uint32_t AddRef() override;                              // slot 1 (folded 0x148fb0)
    uint32_t Release() override;                             // slot 2 (folded 0x178b60)

    // ---- cITSAudioAmbienceGlobalPrimitive: the source's answers, but for the value ----
    bool Init() override;                  // slot 3 (0x243ce0)
    bool Shutdown() override;              // slot 4 (0x243d1b): lets the source go
    uint32_t GetId() override;             // slot 5 (0x243cd1)
    void Update(uint32_t seconds) override; // slot 6 (0x243d3d)
    float GetValue() override;             // slot 7 (0x243d4c)

    void SetSource(cIGZUnknown *primitive); // 0x243cef
    bool LoadCurve(const cRZString &points); // 0x243d13

    uint32_t mRefCount = 0;                                     // +0x04
    AudioCurve mCurve;                                          // +0x08
    cRZAutoRefCount<cITSAudioAmbienceGlobalPrimitive> mSource;  // +0x18
};

static_assert(sizeof(cTSAudioAmbienceGlobalTuningPrimitive) == 0x1c, "cTSAudioAmbienceGlobalTuningPrimitive size");
static_assert(offsetof(cTSAudioAmbienceGlobalTuningPrimitive, mSource) == 0x18, "mSource");
