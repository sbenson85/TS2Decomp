#pragma once
#include "gz/cIGZUnknown.h"
#include "rz/RZSystemServiceBase.h"
#include "rz/cRZRandom.h"
#include "sg/cIAnimManager.h" // cIAnimManager (lane 261124q; the managers this system keeps)
#include "sg/cIAnimTimer.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace ifaces {
class cIGZIStream;
class cIGZOStream;
} // namespace ifaces

namespace nGZNumerics {
class cIPerlinNoise;
} // namespace nGZNumerics

// nGZSceneDBAnim::cSceneDBAnimSystem: the animation system service (service id 0xbafeed76, priority 0x30d3f, COM class
// 0x5afeed72 of the scene-db director). It keeps the animation timers and managers alive, two lists of loaded animation
// resources (resident ones, held until flushed, and cached ones, evicted least-recently-used past a size limit in KB),
// a key -> resource map over both, the "predictive" history (for each animation key, the last eight keys recorded after
// it, written to and read from a stream), a random generator and a lazily created Perlin noise object.
//
// Original vtables (1.18.0.187): 0xe62544 (cISceneDBAnimSystem, 46 slots) at +0, 0xe62600 (cIGZSystemService, 13 slots)
// at +4, 0xe62638 (cRZUnknownMT part, 6 slots) at +8; the constructor stores the interface's 0xe62488 first. Created only
// by 0x9dae50 (the scene-db director's creator, hooked to our Create); the vtables are referenced by the constructor
// 0x9d9f90 and the destructor 0x9da500 alone, so the game's objects are all ours.
namespace nGZSceneDBAnim {

class cIAnimResource;

// An animation resource key: the resource's instance and resource words (cIAnimResource slot 32).
struct AnimKey {
    uint32_t mInstance;
    uint32_t mResource;
};
// The maps' hash: the sum of the two words (the image's bucket index is that sum masked).
struct AnimKeyHash {
    size_t operator()(const AnimKey &key) const { return key.mInstance + key.mResource; }
};
struct AnimKeyEqual {
    bool operator()(const AnimKey &a, const AnimKey &b) const
    {
        return a.mInstance == b.mInstance && a.mResource == b.mResource;
    }
};

// The keys recorded after one key, most recent first (entry 0); an empty entry is all zero.
struct PredictiveHistory {
    static constexpr int32_t kSize = 8;
    AnimKey mEntries[kSize];
};
static_assert(sizeof(PredictiveHistory) == 0x40, "PredictiveHistory: eight keys");

// The system's interface (game vtable 0xe62488 then the class's 0xe62544; RTTI cISceneDBAnimSystem, iid 0xfafeed6c).
// Slot numbers are the vtable's; Get*At are a second slot sharing the body of the getter before them.
class cISceneDBAnimSystem : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xfafeed6c;

    virtual cIAnimTimer *GetTimer(int32_t index) = 0;                                            // 3
    virtual cIAnimTimer *GetTimerAt(int32_t index) = 0;                                          // 4
    virtual void AddTimer(cIAnimTimer *timer) = 0;                                               // 5
    virtual void RemoveTimerAt(int32_t index) = 0;                                               // 6
    virtual cIAnimManager *GetManager(int32_t index) = 0;                                        // 7
    virtual cIAnimManager *GetManagerAt(int32_t index) = 0;                                      // 8
    virtual cIAnimManager *FindManager(nGZSceneGraph::cISceneNode *node) = 0;                    // 9: the node's
    virtual void AddManager(cIAnimManager *manager) = 0;                                         // 10
    virtual void RemoveManagerAt(int32_t index, bool dropTimer) = 0;                             // 11
    virtual void SetChannelStrategyMode(uint8_t mode) = 0;                                       // 12
    virtual void AddResident(cIAnimResource *resource) = 0;                                      // 13
    virtual void AddKey(const AnimKey *key) = 0;                                                 // 14
    virtual void AddCached(cIAnimResource *resource, uint32_t unused) = 0;                       // 15
    virtual void RemoveResource(cIAnimResource *resource) = 0;                                   // 16
    virtual bool FindResource(const AnimKey *key, const char *name, cIAnimResource **out) = 0;   // 17
    virtual cIAnimResource *CachedHead() = 0;                                                    // 18
    virtual cIAnimResource *CachedTail() = 0;                                                    // 19
    virtual void SetCacheLimit(uint32_t limitKB) = 0;                                            // 20
    virtual void FlushCached() = 0;                                                              // 21
    virtual void FlushResident() = 0;                                                            // 22
    virtual void RecordPredictive(const AnimKey *key, const AnimKey *next, uint32_t, uint32_t) = 0; // 23
    virtual void ErasePredictive(const AnimKey *key) = 0;                                        // 24
    virtual void ClearPredictive() = 0;                                                          // 25
    virtual void ResetPredictiveStats() = 0;                                                     // 26
    virtual bool Read(ifaces::cIGZIStream *stream) = 0;                                          // 27
    virtual bool Write(ifaces::cIGZOStream *stream) = 0;                                         // 28
    virtual int32_t IndexOfTimer(cIAnimTimer *timer) = 0;                                        // 29
    virtual int32_t TimerCount() = 0;                                                            // 30
    virtual int32_t IndexOfManager(cIAnimManager *manager) = 0;                                  // 31
    virtual int32_t ManagerCount() = 0;                                                          // 32
    virtual uint32_t CacheLimit() = 0;                                                           // 33
    virtual uint32_t CachedBytes() = 0;                                                          // 34
    virtual uint32_t ResidentBytes() = 0;                                                        // 35
    virtual uint32_t CachedCount() = 0;                                                          // 36
    virtual uint32_t ResidentCount() = 0;                                                        // 37
    virtual const PredictiveHistory *FindPredictive(const AnimKey *key) = 0;                     // 38
    virtual uint32_t PredictiveCount() = 0;                                                      // 39
    virtual int32_t PredictiveHistogram(int32_t out[PredictiveHistory::kSize]) = 0;              // 40
    virtual uint32_t Lookups() = 0;                                                              // 41
    virtual uint32_t Evictions() = 0;                                                            // 42
    virtual nGZNumerics::cIPerlinNoise *GetPerlin() = 0;                                         // 43
    virtual uint32_t RandomUint32() = 0;                                                         // 44
    virtual float RandomFloat() = 0;                                                             // 45
};

class cSceneDBAnimSystem : public cISceneDBAnimSystem, public rz::cRZSystemService {
public:
    static constexpr uint32_t kVTable = 0xe62544; // the game's, for tests
    static constexpr uint32_t kSystemServiceVTable = 0xe62600;
    static constexpr uint32_t kUnknownVTable = 0xe62638;
    static constexpr uint32_t kSize = 0xc0;
    static constexpr uint32_t kServiceId = 0xbafeed76;
    static constexpr int32_t kPriority = 0x30d3f;
    static constexpr uint32_t kClassId = 0x5afeed72; // also accepted by QueryInterface
    static constexpr uint32_t kCacheLimitKB = 0x1800;
    static constexpr uint32_t kStreamMagic = 0x8cc0a14b;
    static constexpr uint32_t kStreamVersion = 2;

    cSceneDBAnimSystem();                     // 0x9d9f90
    ~cSceneDBAnimSystem() noexcept override;  // 0x9da500; deleting 0x9da600 (+8 slot 3, thunk 0x9da5ec)

    cSceneDBAnimSystem(const cSceneDBAnimSystem &) = delete;
    cSceneDBAnimSystem &operator=(const cSceneDBAnimSystem &) = delete;

    static cSceneDBAnimSystem *__cdecl Create(); // 0x9dae50

    // cIGZUnknown (all three faces; the +4 / +8 ones through the compiler's thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x9db320
    uint32_t AddRef() override;
    uint32_t Release() override;

    // cIGZSystemService (the +4 face's slots 8 / 9)
    bool Init() override;     // 0x9daf20
    bool Shutdown() override; // 0x9dba40

    // cISceneDBAnimSystem
    cIAnimTimer *GetTimer(int32_t index) override;                                  // 3, 0x9dac40
    cIAnimTimer *GetTimerAt(int32_t index) override;                                // 4, 0x9dac40
    void AddTimer(cIAnimTimer *timer) override;                                     // 5
    void RemoveTimerAt(int32_t index) override;                                     // 6
    cIAnimManager *GetManager(int32_t index) override;                              // 7, 0x9dabe0
    cIAnimManager *GetManagerAt(int32_t index) override;                            // 8, 0x9dabe0
    cIAnimManager *FindManager(nGZSceneGraph::cISceneNode *node) override;          // 9, 0x9dabf0
    void AddManager(cIAnimManager *manager) override;                               // 10
    void RemoveManagerAt(int32_t index, bool dropTimer) override;                   // 11
    void SetChannelStrategyMode(uint8_t mode) override;                             // 12
    void AddResident(cIAnimResource *resource) override;                            // 13
    void AddKey(const AnimKey *key) override;                                       // 14
    void AddCached(cIAnimResource *resource, uint32_t unused) override;             // 15
    void RemoveResource(cIAnimResource *resource) override;                         // 16
    bool FindResource(const AnimKey *key, const char *name, cIAnimResource **out) override; // 17
    cIAnimResource *CachedHead() override;                                          // 18
    cIAnimResource *CachedTail() override;                                          // 19
    void SetCacheLimit(uint32_t limitKB) override;                                  // 20, 0x9dba10
    void FlushCached() override;                                                    // 21, 0x9dada0
    void FlushResident() override;                                                  // 22, 0x9dadd0
    void RecordPredictive(const AnimKey *key, const AnimKey *next, uint32_t, uint32_t) override; // 23
    void ErasePredictive(const AnimKey *key) override;                              // 24
    void ClearPredictive() override;                                                // 25
    void ResetPredictiveStats() override;                                           // 26, 0x9db870
    bool Read(ifaces::cIGZIStream *stream) override;                                // 27
    bool Write(ifaces::cIGZOStream *stream) override;                               // 28
    int32_t IndexOfTimer(cIAnimTimer *timer) override;                              // 29, 0x9daef0
    int32_t TimerCount() override;                                                  // 30
    int32_t IndexOfManager(cIAnimManager *manager) override;                        // 31, 0x9daec0
    int32_t ManagerCount() override;                                                // 32, 0x9db270
    uint32_t CacheLimit() override;                                                 // 33
    uint32_t CachedBytes() override;                                                // 34
    uint32_t ResidentBytes() override;                                              // 35
    uint32_t CachedCount() override;                                                // 36
    uint32_t ResidentCount() override;                                              // 37
    const PredictiveHistory *FindPredictive(const AnimKey *key) override;           // 38
    uint32_t PredictiveCount() override;                                            // 39
    int32_t PredictiveHistogram(int32_t out[PredictiveHistory::kSize]) override;    // 40
    uint32_t Lookups() override;                                                    // 41
    uint32_t Evictions() override;                                                  // 42
    nGZNumerics::cIPerlinNoise *GetPerlin() override;                               // 43
    uint32_t RandomUint32() override;                                               // 44, 0x9db390
    float RandomFloat() override;                                                   // 45, 0x9db370

    using ResourceMap = std::unordered_map<AnimKey, fx::CountedRef<cIAnimResource>, AnimKeyHash, AnimKeyEqual>;
    using PredictiveMap = std::unordered_map<AnimKey, PredictiveHistory, AnimKeyHash, AnimKeyEqual>;

    // What FindPredictive returns for a key with no history (image 0x10f5b20, zeroed by every constructor).
    static PredictiveHistory sEmptyHistory;

    std::vector<fx::CountedRef<cIAnimTimer>> mTimers;     // 0x20
    std::vector<fx::CountedRef<cIAnimManager>> mManagers; // 0x2c
    cRZRandom mRandom;                                    // 0x38
    uint32_t mUnused44[3];                                // 0x44 never touched
    fx::CountedRef<nGZNumerics::cIPerlinNoise> mPerlin;   // 0x50 created by GetPerlin
    uint32_t mResidentBytes = 0;                          // 0x54 KB
    uint32_t mResidentCount = 0;                          // 0x58
    fx::CountedRef<cIAnimResource> mResidentHead;         // 0x5c the newest resident resource (links: Held = next)
    cIAnimResource *mResidentTail = nullptr;              // 0x60 the oldest (links: PreviousLink = previous)
    uint32_t mCacheLimit = kCacheLimitKB;                 // 0x64 KB
    uint32_t mCachedBytes = 0;                            // 0x68 KB
    uint32_t mCachedCount = 0;                            // 0x6c
    fx::CountedRef<cIAnimResource> mCachedHead;           // 0x70 the most recently used cached resource
    cIAnimResource *mCachedTail = nullptr;                // 0x74 the least recently used (evicted first)
    ResourceMap mResources;                               // 0x78 key -> resource (null for AddKey's keys)
    PredictiveMap mPredictive;                            // 0x98 key -> the keys recorded after it
    uint32_t mLookups = 0;                                // 0xb8 RecordPredictive calls
    uint32_t mEvictions = 0;                              // 0xbc histories that dropped a key
};

static_assert(sizeof(cSceneDBAnimSystem) == cSceneDBAnimSystem::kSize, "cSceneDBAnimSystem size");
static_assert(offsetof(cSceneDBAnimSystem, mServiceId) == 0x10, "cSceneDBAnimSystem layout: the service part at +4");
static_assert(offsetof(cSceneDBAnimSystem, mTimers) == 0x20 && offsetof(cSceneDBAnimSystem, mManagers) == 0x2c &&
                  offsetof(cSceneDBAnimSystem, mRandom) == 0x38 && offsetof(cSceneDBAnimSystem, mPerlin) == 0x50 &&
                  offsetof(cSceneDBAnimSystem, mResidentHead) == 0x5c && offsetof(cSceneDBAnimSystem, mCacheLimit) == 0x64 &&
                  offsetof(cSceneDBAnimSystem, mCachedHead) == 0x70 && offsetof(cSceneDBAnimSystem, mResources) == 0x78 &&
                  offsetof(cSceneDBAnimSystem, mPredictive) == 0x98 && offsetof(cSceneDBAnimSystem, mLookups) == 0xb8,
              "cSceneDBAnimSystem layout");

// Hook entry points for the slots whose bodies our compiler reproduces byte for byte (docs/verification.md, match rows):
// each is one statement onto our class, `this` in ecx (the primary face), the dummy edx.
struct cSceneDBAnimSystemAdapters {
    static cIAnimTimer *__fastcall GetTimer(cISceneDBAnimSystem *face, void *, int32_t index);     // 0x9dac40
    static cIAnimManager *__fastcall GetManager(cISceneDBAnimSystem *face, void *, int32_t index); // 0x9dabe0
    static void __fastcall SetCacheLimit(cISceneDBAnimSystem *face, void *, uint32_t limitKB);     // 0x9dba10
    static void __fastcall FlushCached(cISceneDBAnimSystem *face, void *);                         // 0x9dada0
    static void __fastcall FlushResident(cISceneDBAnimSystem *face, void *);                       // 0x9dadd0
    static void __fastcall ResetPredictiveStats(cISceneDBAnimSystem *face, void *);                // 0x9db870
    static int32_t __fastcall ManagerCount(cISceneDBAnimSystem *face, void *);                     // 0x9db270
    static uint32_t __fastcall RandomUint32(cISceneDBAnimSystem *face, void *);                    // 0x9db390
    static float __fastcall RandomFloat(cISceneDBAnimSystem *face, void *);                        // 0x9db370
};

} // namespace nGZSceneDBAnim
