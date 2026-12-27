#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

namespace nGZSceneDBAnim {

// cIAnimTimer (iid 0x3afef2ed): an animation clock's interface, on the virtual cIGZUnknown (its vbptr after its vtable).
// Implemented by cAnimTimer (sg/cAnimTimer.h) and nTSSG::cCustomAnimTimer2. Listeners are AnimTimerListener faces;
// callbacks are cdecl void(int32_t delta). Slots 10 and 11 were found by lane 261123c from the bodies cAnimTimer's table
// holds (0xa106b0 loads the rate as a float, 0x262980 returns the ticks word).
class cIAnimTimer : public virtual cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x3afef2ed;

    virtual void Start() = 0;                         // 0
    virtual void Stop() = 0;                          // 1
    virtual void Reset(int32_t ticks) = 0;            // 2
    virtual void SetRate(float rate) = 0;             // 3
    virtual int32_t Update() = 0;                     // 4: the ticks after counting the time since the last call
    virtual void AddListener(void *listener) = 0;     // 5
    virtual void RemoveListenerAt(int32_t index) = 0; // 6
    virtual void AddCallback(void *callback) = 0;     // 7
    virtual void RemoveCallbackAt(int32_t index) = 0; // 8
    virtual bool IsRunning() = 0;                     // 9
    virtual float GetRate() = 0;                      // 10
    virtual int32_t GetTicks() = 0;                   // 11
    virtual uint32_t GetTime() = 0;                   // 12: the stopwatch's elapsed time
    virtual void *GetListener(int32_t index) = 0;     // 13
    virtual int32_t FindListener(void *listener) = 0; // 14: the first index holding it, or -1
    virtual int32_t ListenerCount() = 0;              // 15
    virtual void *GetCallback(uint32_t index) = 0;    // 16
    virtual int32_t FindCallback(void *callback) = 0; // 17: the first index holding it, or -1
    virtual uint32_t CallbackCount() = 0;             // 18
};

} // namespace nGZSceneDBAnim
