#pragma once
// cTSAudioAmbienceSceneCache (lane 261218za): 3D uniform-grid spatial cache of ambience scene partitions.
// Standalone shape (docs/standalone-shape.md): real C++ inheritance from cITSAudioAmbienceSceneCache : cIGZUnknown,
// compiler-emitted vtable (paired with 0xdad3ec), /O1 (.size.cpp).
//
// Created exclusively by cTSAudioAmbienceSystem::Init (0x224bd4 -> NewScene); all own functions are
// unreachable once cTSAudioAmbienceSystem constructs ours (in_effect: "callers").
#include "audio/cTSAudioAmbienceScenePartition.h"
#include "compgeom/CompGeom.h"
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <vector>

// cITSAudioAmbienceSceneCache (vtable 0xdad3ec, 12 slots).
class cITSAudioAmbienceSceneCache : public cIGZUnknown {
public:
    virtual bool Init() = 0;                                                                // slot 3 (folded 0x144910)
    virtual bool Shutdown() = 0;                                                            // slot 4 (0x23efb9)
    virtual void SetupPartitions(const nGZCompGeom::BoundBox *bounds, float partitionSize) = 0; // slot 5 (0x23ea24)
    virtual void Clear() = 0;                                                               // slot 6 (0x23ef09)
    virtual void AddNode(cITSAudioAmbienceSceneNode *node, bool mergeIfDuplicate) = 0;      // slot 7 (0x23e723)
    virtual void RemoveNode(cITSAudioAmbienceSceneNode *node) = 0;                          // slot 8 (0x23ef6d)
    virtual std::list<cITSAudioAmbienceScenePartition *> *GetActivePartitions() = 0;        // slot 9 (folded 0x23eec0)
    virtual std::list<cITSAudioAmbienceScenePartition *> *QueryActivePartitions(
        const nGZCompGeom::Vec3 *position, float minZ, float radius) = 0;                   // slot 10 (0x23efc1)
    virtual ~cITSAudioAmbienceSceneCache() = default;                                       // slot 11 (0x23e704)
};

class cTSAudioAmbienceSceneCache : public cITSAudioAmbienceSceneCache {
public:
    static constexpr uint32_t kSize = 0x5c;
    static constexpr uint32_t kVTable = 0xdad3ec;
    static constexpr uint32_t kMaxPartitions = 4000;

    cTSAudioAmbienceSceneCache();               // 0x23e694
    ~cTSAudioAmbienceSceneCache() override;     // 0x23e6ea / deleting 0x23e704 (slot 11)

    // ---- cIGZUnknown ----
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0 (folded 0x237da7)
    uint32_t AddRef() override;                              // slot 1 (folded 0x148fb0)
    uint32_t Release() override;                             // slot 2 (folded 0x153f70)

    // ---- cITSAudioAmbienceSceneCache ----
    bool Init() override;                                                               // slot 3 (folded 0x144910)
    bool Shutdown() override;                                                           // slot 4 (0x23efb9)
    void SetupPartitions(const nGZCompGeom::BoundBox *bounds, float partitionSize) override; // slot 5 (0x23ea24)
    void Clear() override;                                                              // slot 6 (0x23ef09)
    void AddNode(cITSAudioAmbienceSceneNode *node, bool mergeIfDuplicate) override;     // slot 7 (0x23e723)
    void RemoveNode(cITSAudioAmbienceSceneNode *node) override;                         // slot 8 (0x23ef6d)
    std::list<cITSAudioAmbienceScenePartition *> *GetActivePartitions() override;       // slot 9 (folded 0x23eec0)
    std::list<cITSAudioAmbienceScenePartition *> *QueryActivePartitions(
        const nGZCompGeom::Vec3 *position, float minZ, float radius) override;          // slot 10 (0x23efc1)

    // ---- internal helpers ----
    bool GetPartitionRange(const nGZCompGeom::Vec3 *position, float radius,
                           int32_t outMin[3], int32_t outMax[3]);                       // 0x23e780
    cITSAudioAmbienceScenePartition *FindPartitionContainingNode(
        cITSAudioAmbienceSceneNode *node);                                              // 0x23ecce
    cITSAudioAmbienceScenePartition *FindPartitionContainingPosition(
        const nGZCompGeom::Vec3 *position);                                             // 0x23edc5
    bool IsPartitionAboveMinZ(cITSAudioAmbienceScenePartition *partition);              // 0x23eec4

    uint32_t mRefCount = 0;                                               // +0x04
    nGZCompGeom::Vec3 mCachedPosition{};                                  // +0x08 (not written by original ctor)
    float mCachedMinZ = 0.0f;                                             // +0x14
    float mCachedRadius = 0.0f;                                           // +0x18
    std::vector<cITSAudioAmbienceScenePartition *> mPartitions;           // +0x1c (12 bytes)
    std::list<cITSAudioAmbienceScenePartition *> mActivePartitions;       // +0x28 (8 bytes)
    nGZCompGeom::BoundBox mBounds{};                                      // +0x30 (not written by original ctor)
    float mPartitionSize = 0.0f;                                          // +0x48
    uint32_t mCountX = 0;                                                 // +0x4c
    uint32_t mCountY = 0;                                                 // +0x50
    uint32_t mCountZ = 0;                                                 // +0x54
    uint32_t mTotalPartitions = 0;                                        // +0x58
};

static_assert(sizeof(cTSAudioAmbienceSceneCache) == cTSAudioAmbienceSceneCache::kSize,
              "cTSAudioAmbienceSceneCache size");
static_assert(offsetof(cTSAudioAmbienceSceneCache, mRefCount) == 0x04, "mRefCount");
static_assert(offsetof(cTSAudioAmbienceSceneCache, mCachedPosition) == 0x08, "mCachedPosition");
static_assert(offsetof(cTSAudioAmbienceSceneCache, mCachedMinZ) == 0x14, "mCachedMinZ");
static_assert(offsetof(cTSAudioAmbienceSceneCache, mCachedRadius) == 0x18, "mCachedRadius");
static_assert(offsetof(cTSAudioAmbienceSceneCache, mPartitions) == 0x1c, "mPartitions");
static_assert(offsetof(cTSAudioAmbienceSceneCache, mActivePartitions) == 0x28, "mActivePartitions");
static_assert(offsetof(cTSAudioAmbienceSceneCache, mBounds) == 0x30, "mBounds");
static_assert(offsetof(cTSAudioAmbienceSceneCache, mPartitionSize) == 0x48, "mPartitionSize");
static_assert(offsetof(cTSAudioAmbienceSceneCache, mCountX) == 0x4c, "mCountX");
static_assert(offsetof(cTSAudioAmbienceSceneCache, mCountY) == 0x50, "mCountY");
static_assert(offsetof(cTSAudioAmbienceSceneCache, mCountZ) == 0x54, "mCountZ");
static_assert(offsetof(cTSAudioAmbienceSceneCache, mTotalPartitions) == 0x58, "mTotalPartitions");

// Alias to the compiler-emitted constructor symbol (for caller test StandIn).
extern "C" const uint8_t TS_cTSAudioAmbienceSceneCache_Constructor;
