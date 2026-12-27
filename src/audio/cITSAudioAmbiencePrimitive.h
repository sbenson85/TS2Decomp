#pragma once
#include "compgeom/CompGeom.h"
#include "gz/cIGZUnknown.h"

#include <cstdint>
#include <list>

class cITSAudioAmbienceScenePartition;

// The ambience system's primitives (interface ids from db/interface-ids.jsonl). Slot order is ABI: it must match the
// game.
class cITSAudioAmbiencePrimitive : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xcbba8c73;

    virtual bool Init() = 0;                    // slot 3
    virtual bool Shutdown() = 0;                // slot 4
    virtual uint32_t GetId() = 0;               // slot 5
    virtual void Update(uint32_t seconds) = 0;  // slot 6: whole seconds since the last update
};

// A primitive with a value over the whole game (season, weather, the mode the game is in...).
class cITSAudioAmbienceGlobalPrimitive : public cITSAudioAmbiencePrimitive {
public:
    static constexpr uint32_t kIID = 0xebbaa07d;

    virtual float GetValue() = 0; // slot 7: 1 or 0 for the yes/no primitives
};

// Points in the scene, as the partitions' primitives gather them.
using AudioAmbiencePointList = std::list<nGZCompGeom::Vec3>;

// A primitive that tells whether a scene partition has something (water, trees, a kind of object...).
class cITSAudioAmbiencePartitionPrimitive : public cITSAudioAmbiencePrimitive {
public:
    static constexpr uint32_t kIID = 0xabbaa13a;

    // slot 7: adds where the things are to `points`
    virtual bool Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points) = 0;
};
