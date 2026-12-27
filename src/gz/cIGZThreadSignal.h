#pragma once
#include <cstdint>

// The game's event interface (RTTI cIGZThreadSignal; not a cIGZUnknown). Slot order is ABI (cRZThreadSignal's vtable
// 0xe61b7c, 8 slots). Callers that only hold a game object use the generated ifaces::cIGZThreadSignal.
class cIGZThreadSignal {
public:
    virtual uint32_t Release() = 0;                     // slot 0: destroys the signal (no reference count); returns 0
    virtual bool Signal() = 0;                          // slot 1: wakes waiters (pulse or set, by the reset mode)
    virtual bool Pulse() = 0;                           // slot 2: pulses the event
    virtual uint32_t Wait(uint32_t microseconds) = 0;   // slot 3: 1 signalled, 2 timed out, 0 failed
    virtual bool IsValid() = 0;                         // slot 4: whether the event exists
    virtual ~cIGZThreadSignal() = default;              // slot 5: the deleting destructor
    virtual bool Reset() = 0;                           // slot 6: resets the event
    virtual uint32_t GetHandle(void **out) = 0;         // slot 7: the event handle; returns 1
};
