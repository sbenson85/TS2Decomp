#pragma once
#include "gz/cIGZUnknown.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#pragma warning(push)
#pragma warning(disable : 4324) // the 8-aligned stopwatches pad the records, as the original's are

// The simulation's profiler records (cITSObjectProbe::GetFrame hands them to a reader). Their class names are not in the
// image; all times are stopwatch units (mode 3).

// What one behaviour tree, or one numbered step of a tree, took. 0x3c bytes.
struct ObjectProbeStats {
    ObjectProbeStats() {} // 0xc0ba4b

    int32_t mId = 0;            // +0x00 a step's number (EndStep's argument); 0 for a tree
    cRZString mName;            // +0x04 a tree's name; empty for a step
    uint32_t mCalls = 0;        // +0x24 a tree's calls without the flag (BeginTree)
    uint32_t mCount = 0;        // +0x28 a step's calls
    uint32_t mFlaggedCalls = 0; // +0x2c a tree's calls with the flag
    uint32_t mElapsed = 0;      // +0x30
    // UNKNOWN: +0x34 and +0x36 are BeginTree's second and third arguments, stored when the tree is first seen (0x4de1ff,
    // 0x4de207) and copied (0x4ddae9, 0x4ddaf1); nothing in the image calls BeginTree or reads them.
    uint16_t mUnidentified34 = 0;
    uint16_t mUnidentified36 = 0;
    int32_t mLongest = 0;       // +0x38 the longest single run of a tree
};
static_assert(sizeof(ObjectProbeStats) == 0x3c);
static_assert(offsetof(ObjectProbeStats, mCalls) == 0x24);
static_assert(offsetof(ObjectProbeStats, mElapsed) == 0x30);
static_assert(offsetof(ObjectProbeStats, mLongest) == 0x38);

// One behaviour tree's part of a frame. 0x80 bytes.
struct ObjectProbeTree {
    ObjectProbeTree();                                      // 0xc0bb3a
    ObjectProbeTree(const ObjectProbeTree &other) = default; // 0x4dd9f0
    ~ObjectProbeTree() { mSteps.clear(); }                  // 0xc0bbd6

    std::vector<ObjectProbeStats> mSteps; // +0x00
    alignas(8) cRZStopwatch mStepTimer;   // +0x10 the running step
    // UNKNOWN: +0x28 is zeroed by the constructor (0xc0bb67) and copied (0x4ddaaf); no other access in the image.
    uint32_t mUnidentified28 = 0;
    ObjectProbeStats mStats;              // +0x2c
    alignas(8) cRZStopwatch mTimer;       // +0x68 the running call
};
static_assert(sizeof(ObjectProbeTree) == 0x80);
static_assert(offsetof(ObjectProbeTree, mStepTimer) == 0x10);
static_assert(offsetof(ObjectProbeTree, mStats) == 0x2c);
static_assert(offsetof(ObjectProbeTree, mTimer) == 0x68);

// One simulator frame. 0x50 bytes. Tree 0 is named "unknown tree": steps outside any tree are counted there.
struct ObjectProbeFrame {
    ObjectProbeFrame();                      // 0xc0ba76
    ObjectProbeFrame(const ObjectProbeFrame &other) = default;
    ~ObjectProbeFrame() { mTrees.clear(); }  // 0xc0bbb6

    ObjectProbeTree &CurrentTree() { return mTrees[mCurrentTree]; }

    std::vector<ObjectProbeTree> mTrees; // +0x00
    // UNKNOWN: +0x10 and +0x28 are stopwatches slots 11 / 12 (0x4dde30, 0x4de2d0) and 9 / 10 (0x4dde00) run; nothing in
    // the image calls those slots or reads the watches, so what they time is not known.
    alignas(8) cRZStopwatch mUnidentified10;
    alignas(8) cRZStopwatch mUnidentified28;
    // UNKNOWN: +0x40 is zeroed by the constructor (0xc0bab6); no other access in the image.
    int32_t mUnidentified40 = 0;
    int32_t mCurrentTree = 0;            // +0x44 an index into mTrees
    int32_t mTime = -1;                  // +0x48 the simulator's ticks at BeginFrame
};
static_assert(sizeof(ObjectProbeFrame) == 0x50);
static_assert(offsetof(ObjectProbeFrame, mUnidentified10) == 0x10);
static_assert(offsetof(ObjectProbeFrame, mUnidentified28) == 0x28);
static_assert(offsetof(ObjectProbeFrame, mCurrentTree) == 0x44);
static_assert(offsetof(ObjectProbeFrame, mTime) == 0x48);

#pragma warning(pop)

// cITSObjectProbe (interface id 0xb43591): a profiler of object behaviour: the time each frame takes, and within a frame
// that of each behaviour tree and of its steps. RTTI: cITSObjectProbe > cIGZUnknown; slot order from the game's table
// 0xdcd840. No code in the image asks for the interface, so the slots are named from their bodies alone.
class cITSObjectProbe : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xb43591;

    virtual void Disable() = 0;                // slot 3: the recording slots (6, 7, 9 to 16) then do nothing
    virtual void Enable() = 0;                 // slot 4
    virtual bool IsDisabled() = 0;             // slot 5
    virtual void BeginFrame() = 0;             // slot 6
    virtual void EndFrame() = 0;               // slot 7: ends every tree of the frame and moves on to the next one
    virtual double GetAverageFrameTime() = 0;  // slot 8: whole units, over the samples kept
    virtual void RestartUnidentified28() = 0;  // slot 9 (see ObjectProbeFrame::mUnidentified28)
    virtual void RestartUnidentified28Again() = 0; // slot 10: the same body
    virtual void RestartUnidentified10() = 0;  // slot 11 (see ObjectProbeFrame::mUnidentified10)
    virtual void StopUnidentified10() = 0;     // slot 12
    virtual void BeginStep() = 0;              // slot 13: of the current tree
    virtual void EndStep(int32_t id) = 0;      // slot 14
    virtual void BeginTree(const cRZString *name, uint16_t unidentified34, uint16_t unidentified36, bool flagged) = 0; // slot 15
    virtual void EndTree() = 0;                // slot 16
    virtual uint32_t GetFrameCount() = 0;      // slot 17: how many frames are kept
    virtual ObjectProbeFrame *GetFrame(int32_t offset) = 0; // slot 18: counted from the current one
    virtual ~cITSObjectProbe() = default;      // slot 19
};

// cTSObjectProbe: 0x50 bytes, made by Create 0x4de6c0 (class 0x01043951 of the cTSSimCOMDirector), the only creation site.
//
// Standalone shape (docs/standalone-shape.md): the compiler emits the vtable. Create hooks directly; the slot bodies and
// the records' members are then reached only through the game's vtable and are trapped ("in_effect": "callers").
class cTSObjectProbe : public cITSObjectProbe {
public:
    static constexpr uint32_t kVTable = 0xdcd840; // the game's, 20 slots
    static constexpr uint32_t kSize = 0x50;
    static constexpr int32_t kFrames = 300;       // frames kept, and frame times averaged

    cTSObjectProbe();
    ~cTSObjectProbe() override = default; // slot 19: deleting destructor 0x4ddd80
    cTSObjectProbe(const cTSObjectProbe &) = delete;
    cTSObjectProbe &operator=(const cTSObjectProbe &) = delete;

    static cTSObjectProbe *Create(); // 0x4de6c0 (cdecl); null when the allocation fails

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x4dea80
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x44cc60

    // cITSObjectProbe
    void Disable() override { mDisabled = true; }        // slot 3, 0x4dea70
    void Enable() override { mDisabled = false; }        // slot 4, 0x4deae0
    bool IsDisabled() override { return mDisabled; }     // slot 5, 0x4dea60 (4 bytes)
    void BeginFrame() override;                          // slot 6, 0x4ddec0
    void EndFrame() override;                            // slot 7, 0x4de550
    double GetAverageFrameTime() override;               // slot 8, 0x4de910
    void RestartUnidentified28() override;               // slot 9, 0x4dde00
    void RestartUnidentified28Again() override;          // slot 10, 0x4dde00
    void RestartUnidentified10() override;               // slot 11, 0x4dde30
    void StopUnidentified10() override;                  // slot 12, 0x4de2d0
    void BeginStep() override;                           // slot 13, 0x4dde70
    void EndStep(int32_t id) override;                   // slot 14, 0x4de380
    void BeginTree(const cRZString *name, uint16_t unidentified34, uint16_t unidentified36, bool flagged) override; // slot 15, 0x4de010
    void EndTree() override;                             // slot 16, 0x4de640
    uint32_t GetFrameCount() override { return static_cast<uint32_t>(mFrames.size()); } // slot 17, 0x4de2b0
    ObjectProbeFrame *GetFrame(int32_t offset) override; // slot 18, 0x4dea20

    uint32_t mRefCount = 0;                // +0x04
    alignas(8) cRZStopwatch mFrameTimer;   // +0x08
    std::unique_ptr<double[]> mFrameTimes; // +0x20 the last kFrames frame times, a ring
    int32_t mFrameTimeCount = 0;           // +0x24 ever written
    int32_t mFrameTimeCapacity = kFrames;  // +0x28
    bool mAverageStale = true;             // +0x2c
    double mAverageFrameTime = 0.0;        // +0x30
    std::vector<ObjectProbeFrame> mFrames; // +0x38 a ring
    int32_t mFrameIndex = 0;               // +0x44 the current frame's number, not wrapped
    bool mDisabled = false;                // +0x48

private:
    ObjectProbeFrame &CurrentFrame() { return mFrames[mFrameIndex % kFrames]; }
};
static_assert(sizeof(cTSObjectProbe) == 0x50, "cTSObjectProbe layout (Create news 0x50)");
static_assert(offsetof(cTSObjectProbe, mRefCount) == 0x04);
static_assert(offsetof(cTSObjectProbe, mFrameTimer) == 0x08);
static_assert(offsetof(cTSObjectProbe, mFrameTimes) == 0x20);
static_assert(offsetof(cTSObjectProbe, mFrameTimeCount) == 0x24);
static_assert(offsetof(cTSObjectProbe, mFrameTimeCapacity) == 0x28);
static_assert(offsetof(cTSObjectProbe, mAverageStale) == 0x2c);
static_assert(offsetof(cTSObjectProbe, mAverageFrameTime) == 0x30);
static_assert(offsetof(cTSObjectProbe, mFrames) == 0x38);
static_assert(offsetof(cTSObjectProbe, mFrameIndex) == 0x44);
static_assert(offsetof(cTSObjectProbe, mDisabled) == 0x48);
