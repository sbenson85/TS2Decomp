#pragma once
// cITSAudioAmbienceLayer: one ambient sound of the ambience system. Slot order is ABI: it must match the game (vtable
// 0xdacfd4, 11 slots). The system walks its layers over the scene's active partitions; the layers' primitives pick the
// partitions their sound comes from.
#include "compgeom/CompGeom.h"
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cITSAudioAmbienceScenePartition;

// Where the ambience is heard from.
struct AudioAmbienceState {
    nGZCompGeom::Vec3 position; // +0x00 the listener's focus point
    float minZ;                 // +0x0c the lowest partitions used: the focus point's height
    float radius;               // +0x10 how far partitions are used: the zoom's radius curve
    uint32_t seconds;           // +0x14 since the layers' last OnSeconds
};
static_assert(sizeof(AudioAmbienceState) == 0x18, "AudioAmbienceState layout");

class cITSAudioAmbienceLayer : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6c1e7679;

    virtual bool Init() = 0;                                                    // 3
    virtual bool Shutdown() = 0;                                                // 4
    virtual void OnSeconds(uint32_t seconds) = 0;                               // 5
    virtual void BeginPass(const AudioAmbienceState *state) = 0;                // 6: the partitions are visited after this
    virtual void VisitPartition(cITSAudioAmbienceScenePartition *partition) = 0; // 7
    virtual void EndPass() = 0;                                                 // 8: plays what the visited partitions give
    virtual void SetActive(bool active) = 0;                                    // 9
    virtual ~cITSAudioAmbienceLayer() = default;                                // 10: the deleting destructor
};
