#pragma once
// cTSConfigurationChangeManager (0x60 bytes, game vtable 0xeb9d14, 28 slots, clsid 0x2d1a2550, iid 0xed1a2513):
// owns the configuration manager (cITSConfigurationManager at +0x08) and the configuration targets listener
// (cTSConfigTargets at +0x0c), listens for CurrentDeviceEvent (0xca7ccbbc) from the graphics system to invalidate the
// render strategy, forwards viewer/post-processing/watch calls to mTargets, and computes video-memory status text
// through its embedded cTSVideoMemoryStats (+0x10).
//
// Standalone shape (docs/standalone-shape.md, lane 261217q): real polymorphic C++ class deriving from
// nGZEvent::cAbstractBehaviorTypeST<cITSConfigurationChangeManager, cTSConfigurationChangeManagerTraits>; compiler
// emits the vtable. Its only creation site in the game is the COM factory 0xcd62a0 (hooked in
// src/hook/tables/cTSConfigurationChangeManager.cpp), so every instance carries our vtable and all slots and helpers
// are in effect through callers. RVAs are 1.18.0.187.
#include "gz/DeviceTargetSize.h"
#include "gz/cAbstractBehaviorTypeST.h"
#include "gz/cGZEventReflector.h"
#include "ts/TSBehaviorCopies.h"
#include "ts/cTSConfigTargets.h"
#include "ts/cTSConfigurationManager.h"

#include <cstddef>
#include <cstdint>

class cIGZString;

namespace nGZGraphic4 {
class cIDeviceDX;
class cIPixelFormat;
} // namespace nGZGraphic4

namespace nGZSceneGraph {
class cIViewerRefNode;
} // namespace nGZSceneGraph

// cITSConfigurationChangeManager (iid 0xed1a2513, slots 0-14 from cIAbstractBehavior, slots 15-26 below; the deleting
// destructor from cAbstractBehaviorTypeST lands at slot 27).
class cITSConfigurationChangeManager : public nGZEvent::cIAbstractBehavior {
public:
    static constexpr uint32_t kIid = 0xed1a2513u;
    static constexpr uint32_t kClassId = 0x2d1a2550u;

    virtual bool Init() = 0;                                                               // 15 (0xcd6a10)
    virtual bool Shutdown() = 0;                                                           // 16 (0xcd7460)
    virtual cITSConfigurationManager *GetConfigurationManager() = 0;                       // 17 (folded 0x46390)
    virtual void StartWatching() = 0;                                                      // 18 (0xcd7150)
    virtual void SetViewer(nGZSceneGraph::cIViewerRefNode *viewer) = 0;                    // 19 (0xcd7420)
    virtual void *GetRenderStrategy() = 0;                                                 // 20 (0xcd6310 -> 0x147770)
    virtual void SetBloomParams(float a, float b, float c, float d) = 0;                   // 21 (0xcd7330)
    virtual void SetVignetteParams(float a, float b, float c) = 0;                         // 22 (0xcd73b0)
    virtual void SetFilmGrainParam(float a) = 0;                                           // 23 (0xcd7370)
    virtual void SetLetterboxParam(float a) = 0;                                           // 24 (0xcd7390)
    // UNKNOWN: slot 25 (0xcd6630) tail-jumps with ecx=mTargets into shared 0x1474a0 (xor al, al; ret 0xc); original name unknown
    virtual bool UnidentifiedConfigStub(uint32_t first, uint32_t second, uint32_t third) = 0; // 25 (0xcd6630 -> 0x1474a0)
    virtual void PrintStatus(cIGZString *out) = 0;                                         // 26 (0xcd7230 -> 0xcd7200)
};

// The cITSConfigurationChangeManager event attribute registry (0xcd6c00, holder 0xcd5630): base events plus
// CurrentDeviceEvent (0xca7ccbbc).
struct cTSConfigurationChangeManagerRegistry {
    static constexpr nGZEvent::cEventAttribute kCurrentDeviceEvent = {0xca7ccbbcu, "CurrentDeviceEvent", 1u,
                                                                      0x3b6c3e0au, 2u, 4u};

    __declspec(noinline) static nGZEvent::cEventAttributeMap *__cdecl RegistryFor(
        uint32_t id, const nGZEvent::cEventAttribute *attribute); // 0xcd6c00 + 0xcd5630
    static nGZEvent::cEventAttributeMap *Registry();
    static void ResetRegistryForTest();
};

struct cTSConfigurationChangeManagerTraits {
    static nGZEvent::cIConnectionManager *&EventManagerCell() { return ts2_rva_1107a5c; }
    static nGZEvent::cEventAttributeMap *Registry() { return cTSConfigurationChangeManagerRegistry::Registry(); }
};

// Video-memory status helper embedded at +0x10 of cTSConfigurationChangeManager (0x50 bytes, ctor 0xcd5740).
struct cTSVideoMemoryStats {
    static constexpr size_t kSize = 0x50;

    // Matches nGZGraphic4::cDisplayMode (0x14 bytes) without pulling <d3d9.h>/<windows.h> into this header.
    struct DesktopMode {
        uint32_t mWidth;
        uint32_t mHeight;
        float mAspect;
        uint32_t mRefresh;
        nGZGraphic4::cIPixelFormat *mFormat;
    };
    static_assert(sizeof(DesktopMode) == 0x14, "DesktopMode size");

    cTSVideoMemoryStats(); // 0xcd5740: zeroes mDesktopMode (+0x04..+0x17)

    void QueryDevice();                              // 0xcd6320
    void ReadSettings();                             // 0xcd63e0: the graphics settings that cost video memory
    void ComputeEstimate();                          // 0xcd6080
    uint64_t DesktopSurfaceBytes() const;            // 0xcd63b0
    uint64_t TargetSurfaceBytes(bool doubleSize) const; // 0xcd63c0
    void FormatStatus(cIGZString *out) const;        // 0xcd6640: "AA:1,DR:0,RFL:n,FAD:y,FHhVD,RT:<estimate>/<available MB>"
    void PrintStatus(cIGZString *out);               // 0xcd7200

    nGZGraphic4::cIDeviceDX *mDevice;           // +0x00 (set by QueryDevice)
    DesktopMode mDesktopMode;                   // +0x04 (zeroed by ctor, filled by QueryDevice)
    nGZGraphic4::cDeviceDisplaySize mTargetSize; // +0x18 (filled by QueryDevice)
    int32_t mBytesPerPixel;                     // +0x28 (filled by QueryDevice)
    // +0x2c .. +0x3f: filled by ReadSettings
    uint8_t mDynamicRenderStrategy2;            // +0x2c ("dynamicRenderStrategy" is 2)
    uint8_t mDynamicRenderStrategy1;            // +0x2d (it is 1)
    uint8_t mReflections;                       // +0x2e
    // UNKNOWN: neither 0xcd63e0, which fills its neighbours, nor the readers 0xcd6640 and 0xcd7200 use it
    uint8_t mUnidentified2f;                    // +0x2f
    uint8_t mSnapshots;                         // +0x30
    uint8_t mAntialiasing;                      // +0x31
    int32_t mAntialiasingQuality;               // +0x34 (the setting less one: negative when off)
    int32_t mSampleCount;                       // +0x38 (0 without antialiasing)
    int32_t mBackBufferCount;                   // +0x3c (always 1)
    uint64_t mAvailableMemory;                  // +0x40 (deviceEnum->GetLimit(0), zero-extended)
    int64_t mEstimatedUsage;                    // +0x48 (computed by ComputeEstimate)
};
static_assert(offsetof(cTSVideoMemoryStats, mDesktopMode) == 0x04, "cTSVideoMemoryStats +0x04");
static_assert(offsetof(cTSVideoMemoryStats, mTargetSize) == 0x18, "cTSVideoMemoryStats +0x18");
static_assert(offsetof(cTSVideoMemoryStats, mBytesPerPixel) == 0x28, "cTSVideoMemoryStats +0x28");
static_assert(offsetof(cTSVideoMemoryStats, mDynamicRenderStrategy2) == 0x2c, "cTSVideoMemoryStats +0x2c");
static_assert(offsetof(cTSVideoMemoryStats, mAntialiasing) == 0x31, "cTSVideoMemoryStats +0x31");
static_assert(offsetof(cTSVideoMemoryStats, mAntialiasingQuality) == 0x34, "cTSVideoMemoryStats +0x34");
static_assert(offsetof(cTSVideoMemoryStats, mSampleCount) == 0x38, "cTSVideoMemoryStats +0x38");
static_assert(offsetof(cTSVideoMemoryStats, mAvailableMemory) == 0x40, "cTSVideoMemoryStats +0x40");
static_assert(offsetof(cTSVideoMemoryStats, mEstimatedUsage) == 0x48, "cTSVideoMemoryStats +0x48");
static_assert(sizeof(cTSVideoMemoryStats) == cTSVideoMemoryStats::kSize, "cTSVideoMemoryStats size");

class cTSConfigurationChangeManager
    : public nGZEvent::cAbstractBehaviorTypeST<cITSConfigurationChangeManager, cTSConfigurationChangeManagerTraits> {
    using Behavior =
        nGZEvent::cAbstractBehaviorTypeST<cITSConfigurationChangeManager, cTSConfigurationChangeManagerTraits>;

public:
    static constexpr size_t kSize = 0x60;
    static constexpr uint32_t kVTable = 0xeb9d14;
    static constexpr uint32_t kCurrentDeviceEvent = 0xca7ccbbcu;
    static const void *OwnVTable();

    // Event payload layout for kCurrentDeviceEvent (0xca7ccbbc): event header word at +0, reason code at +4 (1 = invalidate).
    struct CurrentDeviceEvent {
        const void *mHeader;
        int32_t mReason;
    };

    // 0xcd62a0 (__cdecl COM factory): allocates and constructs a new manager (null on allocation failure).
    static cTSConfigurationChangeManager *__cdecl Create();

    cTSConfigurationChangeManager();           // 0xcd5800
    ~cTSConfigurationChangeManager() override; // 0xcd58f0 (deleting dtor 0xcd59a0, slot 27)
    cTSConfigurationChangeManager(const cTSConfigurationChangeManager &) = delete;
    cTSConfigurationChangeManager &operator=(const cTSConfigurationChangeManager &) = delete;

    // cIGZUnknown / cIAbstractBehavior overrides
    bool QueryInterface(uint32_t riid, void **out) override;                              // slot 0 (0xcd6bd0)
    void OnEvent(uint32_t type, uint32_t arg1, void *data, cIGZUnknown *arg3) override;   // slot 3 (0xcd6980)

    // cITSConfigurationChangeManager (slots 15-26)
    bool Init() override;                                                              // 15 (0xcd6a10)
    bool Shutdown() override;                                                          // 16 (0xcd7460)
    cITSConfigurationManager *GetConfigurationManager() override;                      // 17 (folded 0x46390)
    void StartWatching() override;                                                     // 18 (0xcd7150)
    void SetViewer(nGZSceneGraph::cIViewerRefNode *viewer) override;                   // 19 (0xcd7420)
    void *GetRenderStrategy() override;                                                // 20 (0xcd6310 -> 0x147770)
    void SetBloomParams(float a, float b, float c, float d) override;                  // 21 (0xcd7330)
    void SetVignetteParams(float a, float b, float c) override;                        // 22 (0xcd73b0)
    void SetFilmGrainParam(float a) override;                                          // 23 (0xcd7370)
    void SetLetterboxParam(float a) override;                                          // 24 (0xcd7390)
    bool UnidentifiedConfigStub(uint32_t first, uint32_t second, uint32_t third) override; // 25 (0xcd6630 -> 0x1474a0)
    void PrintStatus(cIGZString *out) override;                                        // 26 (0xcd7230 -> 0xcd7200)

    tsconfig::CountedMember<cITSConfigurationManager> mConfigManager; // +0x08
    tsconfig::CountedMember<cTSConfigTargets> mTargets;               // +0x0c
    cTSVideoMemoryStats mMemoryStats;                                 // +0x10
};
static_assert(offsetof(cTSConfigurationChangeManager, mConfigManager) == 0x08, "cTSConfigurationChangeManager +0x08");
static_assert(offsetof(cTSConfigurationChangeManager, mTargets) == 0x0c, "cTSConfigurationChangeManager +0x0c");
static_assert(offsetof(cTSConfigurationChangeManager, mMemoryStats) == 0x10, "cTSConfigurationChangeManager +0x10");
static_assert(sizeof(cTSConfigurationChangeManager) == cTSConfigurationChangeManager::kSize,
              "cTSConfigurationChangeManager size");

extern "C" const uint8_t ts2_cTSConfigurationChangeManager_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSConfigurationChangeManager_vftable=??_7cTSConfigurationChangeManager@@6B@")
inline const void *cTSConfigurationChangeManager::OwnVTable() { return &ts2_cTSConfigurationChangeManager_vftable; }
