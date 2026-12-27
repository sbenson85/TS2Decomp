#pragma once
#include "gz/cIGZUnknown.h"
#include "ui/cIGZWinBitmap.h"

#include <cstdint>

// The controls of cTSWinAnimatedBMP, a bitmap window that plays its image as an animation. Times are in milliseconds.
// 25 slots; the RVAs are of cTSWinAnimatedBMP's bodies (1.18.0.187).
class cITSWinAnimatedBMP : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4d9ccdad;
    // What it posts to the window its user data names while it plays, param1 its own id (0x629686).
    static constexpr uint32_t kMsgStarted = 0xadcc34f8; // the delay, if there is one, is over
    static constexpr uint32_t kMsgFinished = 0xad9ddd08;
    static constexpr uint32_t kMsgNextFrame = 0xee963b5e;

    enum Mode : uint32_t {
        kStrip = 0,      // the image holds the frames side by side, each as wide as the window
        kPixelStrip = 1, // left out: a script can ask for it, but nothing drawn changes from frame to frame (0x62a03a)
        kAlphaFade = 2,  // the whole image, from transparent to opaque
    };
    enum Flags : uint32_t {
        kRandomStart = 1,  // starts at any of its frames
        kPingPong = 2,     // plays forward, then backward
        kHideWhenDone = 4, // hides once it is over or stopped
        kReversed = 8,     // shows the last frame first
    };

    virtual void *GetWindow() = 0;                        // 3 (folded 0x5b8509)
    virtual cIGZWinBitmap *GetBitmapFace() = 0;           // 4 (0x62962e)
    virtual void SetFaceFlag(uint32_t mask, bool on) = 0; // 5 (0x629fbf): Flags
    virtual bool IsFaceFlagSet(uint32_t mask) = 0;        // 6 (0x6298ff)
    virtual void SetMode(uint32_t mode) = 0;              // 7 (0x629fe8)
    virtual void SetFPS(uint32_t fps) = 0;                // 8 (0x62a180)
    virtual uint32_t SetDuration(uint32_t duration) = 0;  // 9 (folded 0x2109b0): 0 for no limit; returns `duration`
    virtual void SetDelayMs(uint32_t delay) = 0;          // 10 (folded 0x1f9ac0): before the animation starts
    virtual void SetFirstFrameHold(uint32_t time) = 0;    // 11 (folded 0x3bdc80)
    virtual void SetLastFrameHold(uint32_t time) = 0;     // 12 (folded 0x220010)
    virtual void SetStartFrameOffset(uint32_t frame) = 0; // 13 (folded 0x20daf0)
    virtual void SetLoopCount(uint32_t loops) = 0;        // 14 (folded 0x5506e0): 0 for no limit
    virtual void SetFrameCount(uint32_t frames) = 0;      // 15 (folded 0x229f50)
    virtual void Start() = 0;                             // 16 (0x629e6e)
    virtual void Stop() = 0;                              // 17 (0x62a1fc)
    virtual void SetStartSound(const char *name) = 0;     // 18 (0x62a1ef)
    virtual void SetAnimationSound(const char *name) = 0; // 19 (0x629fdd): stopped when the animation is over
    virtual void SetEndSound(const char *name) = 0;       // 20 (0x62a175)
    virtual bool IsRunning() = 0;                         // 21 (thunk to 0x1c95cf)
    virtual uint32_t GetCurrentFrame() = 0;               // 22
    virtual uint32_t GetFrameCount() = 0;                 // 23: with the held frames, once the parameters are read
    virtual uint32_t GetAnimationDuration() = 0;          // 24 (0x62990c): of the image's frames, once through
};
