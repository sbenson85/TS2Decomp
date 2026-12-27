#pragma once
// The game's smoothed values (lane 261124f; bodies in sg/cTSCameraSmoothValue.cpp). Named for the camera that first
// needed them here; the image has no RTTI for them.
#include "compgeom/CompGeom.h"
#include "misc/Quaternion.h"

#include <cstdint>

// A smoothed value: counted steps (mSteps) toward a target; the first target set also becomes the current value.
// Reset 0xb4a000 gives each one its smallest change (+0x0c, and its square +0x08: 0.05 for the follow motion, 0.01 for
// the rest). The game's general smoothed value: the audio (cTSAudioSoundInstance, the ambience layers, the listener's
// SmoothedPoint, src/audio/cTSAudioListener.h), the UI's cTSWin classes and the first-person camera step the same three
// bodies (Step below). The word +0x00 is never written or read by any of them (not initialised).
struct cTSCameraSmoothFloat {
    // UNKNOWN: never written or read by 0xb4a000 or the three step bodies.
    uint32_t mUnidentified00;           // +0x00 (not initialised)
    int32_t mSteps = 10;        // +0x04
    float mMinChangeSq = 0.0f;  // +0x08: the smallest change, squared
    float mMinChange = 0.0f;    // +0x0c
    float mCurrent = 0.0f; // +0x10
    float mTarget = 0.0f;  // +0x14
    bool mStarted = false; // +0x18
    // 0x98b980 (thiscall, ret 4; src/sg/cTSCameraSmoothValue.cpp): one frame of `ms` milliseconds: a step of
    // (ms * (target - current) / 50) / steps; when that step is below the smallest change, the smallest change toward
    // the target instead; the target itself when the step would pass it (or the distance left is within the smallest
    // change).
    __declspec(noinline) void Step(uint32_t ms);
    // 0x98b870 (thiscall, ret 4): Step for an angle: the current value wrapped into [0, 2 pi) first, the distance into
    // [-pi, pi), then as Step from the wrapped value (so the stored value is wrapped unless it lands on the target).
    __declspec(noinline) void StepAngle(uint32_t ms);
    void SetTarget(float v)
    {
        mTarget = v;
        if (!mStarted) {
            mCurrent = v;
            mStarted = true;
        }
    }
    void Snap(float v)
    {
        SetTarget(v);
        mCurrent = v;
    }
};
static_assert(sizeof(cTSCameraSmoothFloat) == 0x1c, "cTSCameraSmoothFloat size");

struct cTSCameraSmoothVec3 {
    uint32_t mUnidentified00;             // +0x00 (as cTSCameraSmoothFloat's)
    int32_t mSteps = 10;          // +0x04
    float mMinChangeSq = 0.0f;    // +0x08
    float mMinChange = 0.0f;      // +0x0c
    nGZCompGeom::Vec3 mCurrent{}; // +0x10
    nGZCompGeom::Vec3 mTarget{};  // +0x1c
    bool mStarted = false;        // +0x28
    // 0x98ba40 (thiscall, ret 4): Step for a point, on the distance: the step vector's squared length against the
    // smallest change's square, the smallest change along the direction when it is below (the squared lengths through
    // the x87 Dot87, the direction's length in SSE).
    __declspec(noinline) void Step(uint32_t ms);
    void SetTarget(const nGZCompGeom::Vec3 &v)
    {
        mTarget = v;
        if (!mStarted) {
            mCurrent = v;
            mStarted = true;
        }
    }
    void Snap(const nGZCompGeom::Vec3 &v)
    {
        SetTarget(v);
        mCurrent = v;
    }
};
static_assert(sizeof(cTSCameraSmoothVec3) == 0x2c, "cTSCameraSmoothVec3 size");

// A smoothed quaternion (lane 261124i: the first-person camera's orientation). Step 0x98bca0 (thiscall, ret 4; lane
// 261127d) is the point's step four-wide.
struct cTSCameraSmoothQuat {
    uint32_t mUnidentified00;              // +0x00 (as cTSCameraSmoothFloat's)
    int32_t mSteps = 10;           // +0x04
    float mMinChangeSq = 0.0f;     // +0x08
    float mMinChange = 0.0f;       // +0x0c
    math::Quaternion mCurrent{};   // +0x10
    math::Quaternion mTarget{};    // +0x20
    bool mStarted = false;         // +0x30
    void Step(uint32_t ms);
    void SetTarget(const math::Quaternion &q)
    {
        mTarget = q;
        if (!mStarted) {
            mCurrent = q;
            mStarted = true;
        }
    }
};
static_assert(sizeof(cTSCameraSmoothQuat) == 0x34, "cTSCameraSmoothQuat size");
