#pragma once
// The ambience's partition primitives: each tells whether a scene partition has one kind of thing, and where. The audio
// director's factories make them by class id; the "PrimitiveClassIds" property set names the ids for the layers. RVAs are
// 1.18.0.187; bodies in cTSAudioAmbiencePartitionPrimitives.size.cpp.
//
// Standalone shape (docs/standalone-shape.md): only the factories make them and all are hooked, so every live primitive
// carries our vtable.
#include "audio/cITSAudioAmbiencePrimitive.h"

#include <cstdint>

namespace audioambience {

// The type bits of the scene's nodes (cTSAudioAmbienceSystem fills the scene).
enum NodeType : uint32_t {
    kFloraNode = 0x2,
    kTombstoneNode = 0x40, // with the flag bit kTombstoneFlag
    kWaterNode = 0x80,
    kIndoorsNode = 0x100,
    kLotNode = 0x400,   // a lot, in the neighbourhood
    kBeachNode = 0x800, // on a lot, a road tile too
};
constexpr uint32_t kTombstoneFlag = 0x1;

} // namespace audioambience

// The base: a reference count and the primitive's id. Init and Shutdown succeed, Update does nothing.
class cTSAudioAmbiencePartitionPrimitiveBase : public cITSAudioAmbiencePartitionPrimitive {
public:
    static constexpr uint32_t kVTable = 0xdadd84;

    explicit cTSAudioAmbiencePartitionPrimitiveBase(uint32_t id); // 0x243866
    virtual ~cTSAudioAmbiencePartitionPrimitiveBase();            // 0x24387c / deleting 0x243883 (slot 8)

    // ---- cIGZUnknown ----
    bool QueryInterface(uint32_t riid, void **out) override;  // slot 0 (0x24399d)
    uint32_t AddRef() override { return ++mRefCount; }        // slot 1 (folded 0x148fb0)
    uint32_t Release() override;                              // slot 2 (folded 0x178b60)

    // ---- cITSAudioAmbiencePartitionPrimitive ----
    bool Init() override { return true; }     // slot 3 (folded 0x144910)
    bool Shutdown() override { return true; } // slot 4 (folded 0x144910)
    uint32_t GetId() override { return mId; } // slot 5 (folded 0x46390)
    void Update(uint32_t) override {}         // slot 6 (folded 0x300a0)

protected:
    // 0x2438a2: adds the average position of the partition's nodes of exactly this type; false when it has none.
    bool AddMiddleOfNodes(cITSAudioAmbienceScenePartition *partition, uint32_t typeId, AudioAmbiencePointList *points);

    uint32_t mRefCount = 0; // +4
    uint32_t mId;           // +8
};
static_assert(sizeof(cTSAudioAmbiencePartitionPrimitiveBase) == 0xc, "cTSAudioAmbiencePartitionPrimitiveBase layout");

// The middle of its trees and plants.
class cTSAudioAmbiencePartitionPrimitiveIsFlora : public cTSAudioAmbiencePartitionPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdabdb4, kClassId = 0x2c228a82;

    cTSAudioAmbiencePartitionPrimitiveIsFlora() : cTSAudioAmbiencePartitionPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x2349ac; the deleting destructor (slot 8): 0x234842
    bool Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points) override; // slot 7 (0x234bc4)
};

// Its centre, when nothing is in it.
class cTSAudioAmbiencePartitionPrimitiveIsEmpty : public cTSAudioAmbiencePartitionPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdabddc, kClassId = 0xcc4a4992;

    cTSAudioAmbiencePartitionPrimitiveIsEmpty() : cTSAudioAmbiencePartitionPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x234966; the deleting destructor (slot 8): 0x23481d
    bool Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points) override; // slot 7 (0x234b95)
};

// The middle of its water.
class cTSAudioAmbiencePartitionPrimitiveIsWater : public cTSAudioAmbiencePartitionPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdabe04, kClassId = 0x6c4ce78d;

    cTSAudioAmbiencePartitionPrimitiveIsWater() : cTSAudioAmbiencePartitionPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x234b0a; the deleting destructor (slot 8): 0x2348fb
    bool Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points) override; // slot 7 (0x234ca0)
};

// Its centre, unless it has a room.
class cTSAudioAmbiencePartitionPrimitiveIsOutside : public cTSAudioAmbiencePartitionPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdabe2c, kClassId = 0x2c55f0bb;

    cTSAudioAmbiencePartitionPrimitiveIsOutside() : cTSAudioAmbiencePartitionPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x234a7e; the deleting destructor (slot 8): 0x2348b1
    bool Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points) override; // slot 7 (0x234c32)
};

// Its centre, when it has a room.
class cTSAudioAmbiencePartitionPrimitiveIsInside : public cTSAudioAmbiencePartitionPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdabe54, kClassId = 0x2c55f0bf;

    cTSAudioAmbiencePartitionPrimitiveIsInside() : cTSAudioAmbiencePartitionPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x234a38; the deleting destructor (slot 8): 0x23488c
    bool Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points) override; // slot 7 (0x234c04)
};

// Its centre, when a lot of the neighbourhood stands there.
class cTSAudioAmbiencePartitionPrimitiveIsImposter : public cTSAudioAmbiencePartitionPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdabe7c, kClassId = 0xcccc9f34;

    cTSAudioAmbiencePartitionPrimitiveIsImposter() : cTSAudioAmbiencePartitionPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x2349f2; the deleting destructor (slot 8): 0x234867
    bool Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points) override; // slot 7 (0x234bd6)
};

// Its centre, when it has a tombstone.
class cTSAudioAmbiencePartitionPrimitiveIsTombstone : public cTSAudioAmbiencePartitionPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdabea4, kClassId = 0x6dcad834;

    cTSAudioAmbiencePartitionPrimitiveIsTombstone() : cTSAudioAmbiencePartitionPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x234ac4; the deleting destructor (slot 8): 0x2348d6
    bool Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points) override; // slot 7 (0x234c64)
};

// The middle of its shore.
class cTSAudioAmbiencePartitionPrimitiveIsBeach : public cTSAudioAmbiencePartitionPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdabecc, kClassId = 0x732a0d5f;

    cTSAudioAmbiencePartitionPrimitiveIsBeach() : cTSAudioAmbiencePartitionPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x234920; the deleting destructor (slot 8): 0x2347f8
    bool Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points) override; // slot 7 (0x234b80)
};
