#pragma once
// The path a `path` block of the particle blocks (gz/ParticleCommands.h) builds from its commands: positions, and for each
// one a velocity, a speed or a time (0x34 bytes; the game's own error texts call it cPath). RVAs are 1.18.0.187.
#include "ts/cTSParticlesDescription.h"

#include <cstdint>
#include <vector>

class cTSParticlePathBuilder {
public:
    cTSParticlePathBuilder();  // 0xbfa4a0: ended, so that nothing can be added before BeginPath
    ~cTSParticlePathBuilder(); // 0xbe19f0

    void BeginPath(); // 0xbfaaa0
    // Each throws a cError when the path has not begun.
    void AddPosition(const fxdesc::Vector3 &position);   // 0xbfa890
    void AddDeltaPosition(const fxdesc::Vector3 &delta); // 0xbfa6b0: from the last position, or from the origin
    void AddVelocity(const fxdesc::Vector3 &velocity);   // 0xbfaa10: a path has velocities or speeds, not both
    void AddSpeed(float speed);                          // 0xbfa8f0
    void AddTime(float time);                            // 0xbfa980: not before the last one
    void AddDeltaTime(float delta);                      // 0xbfa790: from the last time, or from 0
    // 0xbfac30: the times or the speeds that were not given worked out from the lengths between the positions.
    void EndPath();
    void GetPoints(std::vector<cTSParticlePathPoint> *points) const; // 0xbfb1f0: the finished path's points, appended

    void Clear();       // 0xbfac00: no values, and ended
    void Check() const; // 0xbfaab0: throws a cError when the numbers of values do not fit together

private:
    void CheckBegun(const char *function) const;
    float SegmentLength(size_t end) const; // from the position before `end`
    float TotalLength() const;

    std::vector<fxdesc::Vector3> mPositions;  // +0x00
    std::vector<float> mSpeeds;               // +0x0c none, one for the whole path, or one per position
    std::vector<fxdesc::Vector3> mVelocities; // +0x18 the same
    std::vector<float> mTimes;                // +0x24 none, one (the whole path's), or one per position
    bool mEnded;                              // +0x30
};
static_assert(sizeof(cTSParticlePathBuilder) == 0x34);
