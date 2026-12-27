#pragma once
#include "gz/cIGZUnknown.h"
#include "rz/GameAllocator.h" // GZServiceAllocator
#include "rz/cRZStopwatch.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// Times the simulator's loops (iid 0xb43592, 11 slots with the destructor): how long each object took in each of the last
// loops, in the stopwatch's unit of mode 3. Nothing in the game asks for one.
class cITSSimLoopProbe : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xb43592;

    struct Sample {
        int16_t mObjectId;
        uint32_t mElapsed;
    };
    struct Loop {
        Loop() = default;
        Loop(const Loop &) = default; // copied, never moved: a grown list holds samples without room to spare
        Loop &operator=(const Loop &) = default;

        int32_t mTicks = 0;                                       // +0x00: the simulator's time as it began
        std::vector<Sample, GZServiceAllocator<Sample>> mSamples; // +0x04
    };

    virtual void BeginLoop() = 0;                    // slot 3, 0x4ddf10
    virtual void EndLoop() = 0;                      // slot 4, 0x4de630
    virtual void BeginObject(int16_t objectId) = 0;  // slot 5, 0x4dde60
    virtual void EndObject(int16_t objectId) = 0;    // slot 6, 0x4de300
    virtual uint32_t GetLoopCount() = 0;             // slot 7, 0x4de2a0: the loops held
    virtual const Loop *GetLoop(int32_t index) = 0;  // slot 8, 0x4de9f0: the oldest first, once kMaxLoops are held
    virtual int32_t GetMaxLoops() = 0;               // slot 9, 0x4de9e0
    virtual ~cITSSimLoopProbe() = default;           // slot 10
};
static_assert(sizeof(cITSSimLoopProbe::Sample) == 8);
static_assert(sizeof(cITSSimLoopProbe::Loop) == 0x10);

// cTSSimLoopProbe (0x48 bytes, the game's vtable 0xdcd894). COM class 0x01043952, made only by the factory Create. Lane
// 261226g. RVAs are 1.18.0.187.
class cTSSimLoopProbe : public cITSSimLoopProbe {
public:
    static constexpr uint32_t kVTable = 0xdcd894; // the game's
    static constexpr int32_t kMaxLoops = 300;

    static cTSSimLoopProbe *__cdecl Create(); // 0x4de850: the COM factory, a new one, not counted

    cTSSimLoopProbe();
    ~cTSSimLoopProbe() override = default; // slot 10, 0x4dddc0 (the scalar deleting destructor)
    cTSSimLoopProbe(const cTSSimLoopProbe &) = delete;
    cTSSimLoopProbe &operator=(const cTSSimLoopProbe &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x4deab0
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x451970

    void BeginLoop() override;
    void EndLoop() override;
    void BeginObject(int16_t objectId) override;
    void EndObject(int16_t objectId) override;
    uint32_t GetLoopCount() override { return static_cast<uint32_t>(mLoops.size()); }
    const Loop *GetLoop(int32_t index) override;
    int32_t GetMaxLoops() override { return kMaxLoops; }

    uint32_t mRefCount = 0;      // +0x04
    int32_t mLoopNumber = 0;     // +0x08: the loops ended so far
    std::vector<Loop> mLoops;    // +0x0c: the last ones, a ring once it is full
    cRZStopwatch mObjectWatch;   // +0x18
    cRZStopwatch mLoopWatch;     // +0x30
};
static_assert(offsetof(cTSSimLoopProbe, mLoops) == 0x0c);
static_assert(offsetof(cTSSimLoopProbe, mObjectWatch) == 0x18);
static_assert(offsetof(cTSSimLoopProbe, mLoopWatch) == 0x30);
static_assert(sizeof(cTSSimLoopProbe) == 0x48);
