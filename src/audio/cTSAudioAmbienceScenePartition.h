#pragma once
// cTSAudioAmbienceScenePartition (lane 261218za): spatial partition cell holding ambience scene nodes.
// Standalone shape (docs/standalone-shape.md): real C++ inheritance from cITSAudioAmbienceScenePartition : cIGZUnknown,
// compiler-emitted vtable (paired with 0xdade64), /O1 (.size.cpp).
//
// Created exclusively by cTSAudioAmbienceSceneCache::SetupPartitions (0x23ea24); all own functions are
// unreachable once cTSAudioAmbienceSystem::Init constructs our cTSAudioAmbienceSceneCache (in_effect: "callers").
#include "compgeom/CompGeom.h"
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>
#include <list>

// cITSAudioAmbienceSceneNode (vtable 0xdad3b4, 9 slots): node stored in ambience scene partitions.
class cITSAudioAmbienceSceneNode : public cIGZUnknown {
public:
    virtual uint32_t GetTypeId() = 0;                                // slot 3 (0x46390, +0x08)
    virtual uint32_t GetFlags() = 0;                                 // slot 4 (0x145770, +0x0c)
    // Slot 5 (0x149cf0, +0x10): always 0. The scene, its cache and the partitions do not ask for it; only the tests call it
    // (src/, tests/ and standalone/ searched by slot name).
    virtual uint32_t GetUnidentified10() = 0;
    virtual const nGZCompGeom::Vec3 *GetPosition() = 0;              // slot 6 (0x23e5c0, +0x14)
    virtual void SetPosition(const nGZCompGeom::Vec3 *position) = 0; // slot 7 (0x23e5c4)
    virtual ~cITSAudioAmbienceSceneNode() = default;                 // slot 8 (0x23e597)
};

// cITSAudioAmbienceScenePartition (vtable 0xdade64, 13 slots).
class cITSAudioAmbienceScenePartition : public cIGZUnknown {
public:
    virtual bool ContainsPosition(const nGZCompGeom::Vec3 *position) = 0;                // slot 3 (0x243fc0)
    virtual void AddNode(cITSAudioAmbienceSceneNode *node, bool mergeIfDuplicate) = 0;   // slot 4 (0x243e6c)
    virtual bool HasTypeMask(uint32_t mask) = 0;                                         // slot 5 (0x243faf)
    virtual bool HasFlagsMask(uint32_t mask) = 0;                                        // slot 6 (0x243f9e)
    virtual void RemoveNode(cITSAudioAmbienceSceneNode *node) = 0;                       // slot 7 (0x244075)
    virtual void ClearNodes() = 0;                                                       // slot 8 (0x243f47)
    virtual const nGZCompGeom::Vec3 *GetPosition() = 0;                                  // slot 9 (folded 0x142840)
    virtual const nGZCompGeom::BoundBox *GetBoundBox() = 0;                              // slot 10 (folded 0x158f90)
    virtual std::list<cITSAudioAmbienceSceneNode *> *GetNodes() = 0;                     // slot 11 (folded 0x1c6e40)
    virtual ~cITSAudioAmbienceScenePartition() = default;                                // slot 12 (0x243e4d)
};

class cTSAudioAmbienceScenePartition : public cITSAudioAmbienceScenePartition {
public:
    static constexpr uint32_t kSize = 0x40;
    static constexpr uint32_t kVTable = 0xdade64;

    cTSAudioAmbienceScenePartition(const nGZCompGeom::Vec3 *center, float size); // 0x243d65
    ~cTSAudioAmbienceScenePartition() override;                                  // 0x243e3f / deleting 0x243e4d (slot 12)

    // ---- cIGZUnknown ----
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0 (folded 0x237da7)
    uint32_t AddRef() override;                              // slot 1 (folded 0x148fb0)
    uint32_t Release() override;                             // slot 2 (folded 0x244060)

    // ---- cITSAudioAmbienceScenePartition ----
    bool ContainsPosition(const nGZCompGeom::Vec3 *position) override;              // slot 3 (0x243fc0)
    void AddNode(cITSAudioAmbienceSceneNode *node, bool mergeIfDuplicate) override; // slot 4 (0x243e6c)
    bool HasTypeMask(uint32_t mask) override;                                       // slot 5 (0x243faf)
    bool HasFlagsMask(uint32_t mask) override;                                      // slot 6 (0x243f9e)
    void RemoveNode(cITSAudioAmbienceSceneNode *node) override;                     // slot 7 (0x244075)
    void ClearNodes() override;                                                     // slot 8 (0x243f47)
    const nGZCompGeom::Vec3 *GetPosition() override;                                // slot 9 (folded 0x142840)
    const nGZCompGeom::BoundBox *GetBoundBox() override;                            // slot 10 (folded 0x158f90)
    std::list<cITSAudioAmbienceSceneNode *> *GetNodes() override;                   // slot 11 (folded 0x1c6e40)

    // ---- internal helpers ----
    cITSAudioAmbienceSceneNode *FindNodeByType(uint32_t typeId); // 0x243f75

    uint32_t mRefCount = 0;                          // +0x04
    nGZCompGeom::Vec3 mCenter{};                     // +0x08
    float mBoundingRadius = 0.0f;                    // +0x14: sqrt(2) * size
    nGZCompGeom::BoundBox mBoundBox{};               // +0x18: [center - size/2, center + size/2]
    std::list<cITSAudioAmbienceSceneNode *> mNodes;  // +0x30 (8 bytes)
    uint32_t mTypeMask = 0;                          // +0x38
    uint32_t mFlagsMask = 0;                         // +0x3c
};

static_assert(sizeof(cTSAudioAmbienceScenePartition) == cTSAudioAmbienceScenePartition::kSize,
              "cTSAudioAmbienceScenePartition size");
static_assert(offsetof(cTSAudioAmbienceScenePartition, mRefCount) == 0x04, "mRefCount");
static_assert(offsetof(cTSAudioAmbienceScenePartition, mCenter) == 0x08, "mCenter");
static_assert(offsetof(cTSAudioAmbienceScenePartition, mBoundingRadius) == 0x14, "mBoundingRadius");
static_assert(offsetof(cTSAudioAmbienceScenePartition, mBoundBox) == 0x18, "mBoundBox");
static_assert(offsetof(cTSAudioAmbienceScenePartition, mNodes) == 0x30, "mNodes");
static_assert(offsetof(cTSAudioAmbienceScenePartition, mTypeMask) == 0x38, "mTypeMask");
static_assert(offsetof(cTSAudioAmbienceScenePartition, mFlagsMask) == 0x3c, "mFlagsMask");
