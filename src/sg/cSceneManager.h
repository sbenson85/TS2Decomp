// nTSSG::cSceneManager (lanes IR, 261123j): the scene graph's scene manager (class 0x69512c6d, made by the COM director's
// factory 0x2be660). It owns the scene root (a cISceneNode, +8) with a viewer-ref node under it (+0xc) that the camera
// controller manager draws through, and a window of frame "levels" (explicit-bound nodes tagged "level%08x", children of
// the root, numbered from mFirstFrame; a std::deque at +0x10). It also keeps the frame-time statistics the debug display
// shows: eleven named counters, a vector of 64-bit samples, a ring of 100 frame times, two stopwatches and the process
// memory statistics.
//
// One interface, cISceneManager (vtable 0xdb5344, 34 slots, iids 0x69512c64 and 0x69512c6d); 0x528 bytes.
//
// Standalone shape (docs/standalone-shape.md, "Converting a hand-built class to real inheritance"): the factory 0x2be660
// (registered for class 0x69512c6d by cDllCOMDirector, src/rz/COMDirectorData.cpp) is hooked to Create. The constructor
// 0x2bd480 is called only by it, the destructor 0x2bd900 only by the deleting destructor 0x2bde20, and the vtable only by
// those two, so every scene manager is ours and its slots are in effect through callers (UpdateStats, slot 15, included:
// lane 261126c).
#pragma once

#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZProcessMemoryInfo.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SceneStatisticsInterfaces.h"
#include "sg/cIViewerRefNode.h"
#include "ts/cTSFamilyRelationshipArray.h" // cRZAutoRefCount

#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

class cIGZString;

// Slot 23's calls so far, modulo its period (the scene is counted at zero).
TS2_OWNED_STATIC(uint32_t, 10d92dc);

namespace nTSSG {

// cISceneManager (iid 0x69512c64): slots 3-33. The deleting destructor is slot 28, after the statistics slots.
class cISceneManager : public cIGZUnknown {
public:
    virtual bool Init() = 0;                                                      // 3
    virtual bool Shutdown() = 0;                                                  // 4
    virtual void SetFrameRange(int32_t first, int32_t last) = 0;                  // 5
    virtual void CreateScene(int32_t first, int32_t last) = 0;                    // 6
    virtual void AddNode(nGZSceneGraph::cICompositionTreeNode *node) = 0;         // 7
    virtual void AddNodeToFrame(nGZSceneGraph::cICompositionTreeNode *node, int32_t frame) = 0; // 8
    virtual void RemoveNode(nGZSceneGraph::cICompositionTreeNode *node) = 0;      // 9
    virtual void RemoveNodeFromFrame(nGZSceneGraph::cICompositionTreeNode *node, int32_t frame) = 0; // 10
    virtual void AddChildNode(nGZSceneGraph::cICompositionTreeNode *parent, nGZSceneGraph::cICompositionTreeNode *node) = 0; // 11
    virtual void SetFrameFlag(int32_t frame, uint32_t flag) = 0;                  // 12 (flag: a bool, passed on as a word)
    virtual void SetFrameBoundFlag(int32_t frame, uint32_t value, uint32_t mask) = 0; // 13
    virtual void SetBlendFrames(bool blend) = 0;                                  // 14
    virtual void UpdateStats() = 0;                                               // 15
    virtual void SetStatsSink(cIUnidentifiedFrameStatsSink *sink) = 0;            // 16
    virtual nGZSceneGraph::cISceneNode *GetScene() = 0;                           // 17
    virtual nGZSceneGraph::cIViewerRefNode *GetViewer() = 0;                      // 18
    virtual int32_t FirstFrame() = 0;                                             // 19
    virtual int32_t LastFrame() = 0;                                              // 20
    virtual nGZSceneGraph::cIExplicitBoundNode *FrameNode(int32_t frame) = 0;     // 21
    virtual uint8_t FrameFlag(int32_t frame) = 0;                                 // 22
    virtual cICustomStatisticsTraversal *Tick() = 0;                              // 23
    virtual const char *FpsLine() = 0;                                            // 24
    virtual const char *AllLines() = 0;                                           // 25
    virtual void ResetSamples() = 0;                                              // 26
    virtual void PrintFrameStats(cIGZString *out) = 0;                            // 27
    virtual ~cISceneManager() = default;                                          // 28 (deleting)
    virtual float AverageFrameMs() = 0;                                           // 29
    virtual float MinFrameMs() = 0;                                               // 30
    virtual float MaxFrameMs() = 0;                                               // 31
    virtual void AddFrame(bool back, int32_t number) = 0;                         // 32
    virtual void RemoveFrame(bool back) = 0;                                      // 33
};

// One frame level (8 bytes; the deque keeps two per block).
struct cSceneFrame {
    cRZAutoRefCount<nGZSceneGraph::cIExplicitBoundNode> mNode; // slot 21
    uint8_t mFlag = 0;                                          // slot 22
};
static_assert(sizeof(cSceneFrame) == 8, "cSceneFrame");
// MSVC 14.40 std::deque as in the game: container proxy, map, map size, offset, count.
using SceneFrames = std::deque<cSceneFrame>;
static_assert(sizeof(SceneFrames) == 0x14, "MSVC 14.40 deque");

// A cRZString member (built and destroyed by hand, as the original's inlined code does).
struct SceneManagerString {
    union {
        cRZString s;
    };
    SceneManagerString() { s.Construct(); }
    explicit SceneManagerString(const char *text) { s.Construct(text); }
    SceneManagerString(const SceneManagerString &) = delete;
    SceneManagerString &operator=(const SceneManagerString &) = delete;
    ~SceneManagerString() { s.Destruct(); }
};
static_assert(sizeof(SceneManagerString) == 0x20, "cRZString");

// A stopwatch member started in a given mode.
struct SceneManagerStopwatch {
    cRZStopwatch w;
    explicit SceneManagerStopwatch(int32_t mode) { w.Construct(mode); }
    SceneManagerStopwatch(const SceneManagerStopwatch &) = delete;
    SceneManagerStopwatch &operator=(const SceneManagerStopwatch &) = delete;
};
static_assert(sizeof(SceneManagerStopwatch) == 0x18, "cRZStopwatch");

class cSceneManager : public cISceneManager {
public:
    static constexpr uint32_t kSize = 0x528;
    static constexpr uint32_t kClassId = 0x69512c6d;
    static constexpr uint32_t kIid = 0x69512c64;
    static constexpr uint32_t kFrameCount = 100; // the ring of frame times

    cSceneManager();                    // 0x2bd480
    ~cSceneManager() noexcept override; // 0x2bd900; deleting 0x2bde20 (slot 28)
    cSceneManager(const cSceneManager &) = delete;
    cSceneManager &operator=(const cSceneManager &) = delete;

    static cSceneManager *__cdecl Create(); // 0x2be660: new 0x528, the constructor

    // ---- cIGZUnknown ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0x2bfa90
    uint32_t AddRef() override { return ++mRefCount; }       // folded 0x148fb0
    uint32_t Release() override;                             // 0x2bfac0

    // ---- cISceneManager ----
    bool Init() override;                                    // 0x2be750
    bool Shutdown() override;                                // 0x2bffd0
    void SetFrameRange(int32_t first, int32_t last) override; // 0x2bfd00
    void CreateScene(int32_t first, int32_t last) override;  // 0x2be200
    void AddNode(nGZSceneGraph::cICompositionTreeNode *node) override;                    // 0x2bde50
    void AddNodeToFrame(nGZSceneGraph::cICompositionTreeNode *node, int32_t frame) override; // 0x2bde80
    void RemoveNode(nGZSceneGraph::cICompositionTreeNode *node) override;                 // 0x2bfae0
    void RemoveNodeFromFrame(nGZSceneGraph::cICompositionTreeNode *node, int32_t frame) override; // 0x2bfaf0
    void AddChildNode(nGZSceneGraph::cICompositionTreeNode *parent, nGZSceneGraph::cICompositionTreeNode *node) override; // 0x2bfa10
    void SetFrameFlag(int32_t frame, uint32_t flag) override;                         // 0x2bfe30
    void SetFrameBoundFlag(int32_t frame, uint32_t value, uint32_t mask) override;    // 0x2bfcc0
    void SetBlendFrames(bool blend) override { mBlendFrames = blend; }                // shared body 0x2bfcb0 (sg_scene_manager_blend_frames)
    void UpdateStats() override;                                                      // 0x2be9e0
    void SetStatsSink(cIUnidentifiedFrameStatsSink *sink) override { mStatsSink.Assign(sink); } // 0x2bff90
    nGZSceneGraph::cISceneNode *GetScene() override { return mScene.Get(); }          // folded 0x46390
    nGZSceneGraph::cIViewerRefNode *GetViewer() override { return mViewer.Get(); }    // folded 0x145770
    int32_t FirstFrame() override { return mFirstFrame; }                             // folded 0x15e970
    int32_t LastFrame() override;                                                     // 0x2be740
    nGZSceneGraph::cIExplicitBoundNode *FrameNode(int32_t frame) override;            // 0x2be7f0
    uint8_t FrameFlag(int32_t frame) override;                                        // 0x2be820
    cICustomStatisticsTraversal *Tick() override;                                     // 0x2be6f0
    const char *FpsLine() override;                                                   // 0x2be6e0
    const char *AllLines() override;                                                  // 0x2be6d0
    void ResetSamples() override;                                                     // 0x2c00c0
    void PrintFrameStats(cIGZString *out) override;                                   // 0x2be340
    float AverageFrameMs() override;                                                  // 0x2bdee0
    float MinFrameMs() override;                                                      // 0x2be920
    float MaxFrameMs() override;                                                      // 0x2be850
    void AddFrame(bool back, int32_t number) override;                                // 0x2bdf50
    void RemoveFrame(bool back) override;                                             // 0x2bfb40

    cSceneFrame &Frame(int32_t frame) { return mFrames[static_cast<uint32_t>(frame - mFirstFrame)]; }

    // UpdateStats' gates, each settled on its first call (thread-safe statics in the original: guard, then the flag):
    // the render statistics service exists, testing cheats are on, the Esper statistics service exists.
    struct StatsGate {
        bool ready;
        bool on;
    };
    static StatsGate sRenderStats, sTestingCheats, sEsperStats;
    // The FPS line's spinner: '-', '\\', '/' in turn (the original's global 0xffce38, '-' at start).
    static char sSpinner;

    // +0 vtable 0xdb5344
    uint32_t mRefCount = 0;                                       // 0x004
    cRZAutoRefCount<nGZSceneGraph::cISceneNode> mScene;           // 0x008 class 0x25232b11 (CreateScene)
    cRZAutoRefCount<nGZSceneGraph::cIViewerRefNode> mViewer;      // 0x00c class 0xdca76dbb, a child of mScene
    SceneFrames mFrames;                                          // 0x010
    int32_t mFirstFrame = 0;                                      // 0x024 the number of mFrames' first level
    uint8_t mBlendFrames = 0;                                     // 0x028 blend adjacent levels (slot 14)
    uint8_t mPadding29[7];                                         // 0x029 before the 8-aligned stopwatch
    SceneManagerStopwatch mFrameWatch{3};                            // 0x030 started by Init
    SceneManagerString mCounters[11];                             // 0x048 0, 1 and 8 are debug display entries
    uint8_t mSamplesReset = 0;                                    // 0x1a8 slot 26 sets it, slot 27 clears it
    uint8_t mPadding1A9[3];                                        // 0x1a9
    std::vector<uint64_t> mSamples;                               // 0x1ac frame samples (UpdateStats)
    uint64_t mSampleCount = 0;                                    // 0x1b8 the samples slot 27 reads
    uint64_t mTimes[kFrameCount];                                 // 0x1c0 frame times (Init zeroes them; UpdateStats)
    uint32_t mFrameIndex = 0;                                            // 0x4e0 (UpdateStats)
    uint32_t mPadding4E4;                                         // 0x4e4 before the 8-aligned stopwatch
    SceneManagerStopwatch mSecondWatch{5};                           // 0x4e8 started at construction
    rz::cRZProcessMemoryInfo mMemoryInfo;                         // 0x500
    uint32_t mLastPageFaults = 0;                                            // 0x518 (UpdateStats)
    cRZAutoRefCount<cICustomStatisticsTraversal> mStatistics;     // 0x51c class 0xfa2e6efa as 0x7a2e6d6f (Init; slot 23)
    cRZAutoRefCount<cIUnidentifiedFrameStatsSink> mStatsSink;     // 0x520 (slot 16)
    uint32_t mPadding524;                                         // 0x524 the tail
};

static_assert(sizeof(cSceneManager) == cSceneManager::kSize, "cSceneManager size");
static_assert(offsetof(cSceneManager, mRefCount) == 0x4, "mRefCount");
static_assert(offsetof(cSceneManager, mScene) == 0x8, "mScene");
static_assert(offsetof(cSceneManager, mViewer) == 0xc, "mViewer");
static_assert(offsetof(cSceneManager, mFrames) == 0x10, "mFrames");
static_assert(offsetof(cSceneManager, mFirstFrame) == 0x24, "mFirstFrame");
static_assert(offsetof(cSceneManager, mBlendFrames) == 0x28, "mBlendFrames");
static_assert(offsetof(cSceneManager, mFrameWatch) == 0x30, "mFrameWatch");
static_assert(offsetof(cSceneManager, mCounters) == 0x48, "mCounters");
static_assert(offsetof(cSceneManager, mSamplesReset) == 0x1a8, "mSamplesReset");
static_assert(offsetof(cSceneManager, mSamples) == 0x1ac, "mSamples");
static_assert(offsetof(cSceneManager, mSampleCount) == 0x1b8, "mSampleCount");
static_assert(offsetof(cSceneManager, mTimes) == 0x1c0, "mTimes");
static_assert(offsetof(cSceneManager, mFrameIndex) == 0x4e0, "mFrameIndex");
static_assert(offsetof(cSceneManager, mSecondWatch) == 0x4e8, "mSecondWatch");
static_assert(offsetof(cSceneManager, mMemoryInfo) == 0x500, "mMemoryInfo");
static_assert(offsetof(cSceneManager, mLastPageFaults) == 0x518, "mLastPageFaults");
static_assert(offsetof(cSceneManager, mStatistics) == 0x51c, "mStatistics");
static_assert(offsetof(cSceneManager, mStatsSink) == 0x520, "mStatsSink");

// Tests' entry points.
struct cSceneManagerAdapters {
    static cSceneManager *__fastcall Construct(void *memory, void *edx); // 0x2bd480 (tests; not hooked)
};

} // namespace nTSSG
