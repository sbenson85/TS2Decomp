#pragma once
// cTSAudioAmbienceSceneNode: a place in the ambience scene and what is there. The ambience system's loaders make the nodes
// and add them to the scene cache; its partitions count and release them. RVAs are 1.18.0.187.
#include "audio/cTSAudioAmbienceScenePartition.h" // cITSAudioAmbienceSceneNode

#include <cstddef>
#include <cstdint>

class cTSAudioAmbienceSceneNode : public cITSAudioAmbienceSceneNode {
public:
    static constexpr uint32_t kSize = 0x20;
    static constexpr uint32_t kVTable = 0xdad3b4;

    cTSAudioAmbienceSceneNode() = default;           // 0x23e579: the position is left as it was
    ~cTSAudioAmbienceSceneNode() override = default; // 0x23e590 / deleting 0x23e597 (slot 8)
    cTSAudioAmbienceSceneNode(const cTSAudioAmbienceSceneNode &) = delete;
    cTSAudioAmbienceSceneNode &operator=(const cTSAudioAmbienceSceneNode &) = delete;

    // ---- cIGZUnknown ----
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0 (folded 0x237da7)
    uint32_t AddRef() override;                              // slot 1 (folded 0x148fb0)
    uint32_t Release() override;                             // slot 2 (folded 0x178b60)

    // ---- cITSAudioAmbienceSceneNode ----
    uint32_t GetTypeId() override;                                // slot 3 (folded 0x46390)
    uint32_t GetFlags() override;                                 // slot 4 (folded 0x145770)
    uint32_t GetUnidentified10() override;                        // slot 5 (folded 0x149cf0)
    const nGZCompGeom::Vec3 *GetPosition() override;              // slot 6 (0x23e5c0)
    void SetPosition(const nGZCompGeom::Vec3 *position) override; // slot 7 (0x23e5c4)

    void SetTypeId(uint32_t typeId) { mTypeId = typeId; } // folded 0x14a260
    void SetFlags(uint32_t flags) { mFlags = flags; }     // folded 0x149c60

    uint32_t mRefCount = 0;       // +0x04
    uint32_t mTypeId = 0;         // +0x08
    uint32_t mFlags = 0;          // +0x0c
    uint32_t mUnidentified10 = 0; // +0x10: always the constructor's 0; slot 5 returns it
    nGZCompGeom::Vec3 mPosition;  // +0x14
};

static_assert(sizeof(cTSAudioAmbienceSceneNode) == cTSAudioAmbienceSceneNode::kSize, "cTSAudioAmbienceSceneNode size");
static_assert(offsetof(cTSAudioAmbienceSceneNode, mTypeId) == 0x08, "mTypeId");
static_assert(offsetof(cTSAudioAmbienceSceneNode, mFlags) == 0x0c, "mFlags");
static_assert(offsetof(cTSAudioAmbienceSceneNode, mPosition) == 0x14, "mPosition");
