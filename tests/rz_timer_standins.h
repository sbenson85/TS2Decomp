#pragma once
// Stand-ins for the cRZCallbackTimer calls of a class that embeds the timer (cGZWinBtn, cGZWinScrollbar2), for tests
// whose timer is a drawfx fake embedded at the member (its table word at the timer's +0). The original calls the
// timer's slots through its table, so its calls reach the fake; ours call the member's bodies directly (a value member
// devirtualizes), so while a TimerStandIns is alive each body jumps to a stand-in that makes the same slot call on the
// object's table: both sides' calls are logged and answered by the fake alike.
#include "code_patch.h"
#include "rz/cRZCallbackTimer.h"

namespace timer_standins {

inline void *const *Table(void *timer) { return *static_cast<void *const *const *>(timer); }

inline uint32_t __fastcall SetPeriod(void *timer, void *, uint32_t period)
{
    return reinterpret_cast<uint32_t(__thiscall *)(void *, uint32_t)>(Table(timer)[3])(timer, period);
}
inline uint32_t __fastcall StartRepeating(void *timer, void *, uint32_t period, void *holder)
{
    return reinterpret_cast<uint32_t(__thiscall *)(void *, uint32_t, void *)>(Table(timer)[5])(timer, period, holder);
}
inline uint32_t __fastcall Stop(void *timer, void *)
{
    return reinterpret_cast<uint32_t(__thiscall *)(void *)>(Table(timer)[7])(timer);
}
inline uint32_t __fastcall IsActive(void *timer, void *)
{
    return reinterpret_cast<uint32_t(__thiscall *)(void *)>(Table(timer)[8])(timer);
}
inline uint32_t __fastcall SetCallback(void *timer, void *, void *callback, void *data)
{
    return reinterpret_cast<uint32_t(__thiscall *)(void *, void *, void *)>(Table(timer)[9])(timer, callback, data);
}

} // namespace timer_standins

// Our bodies (the value member's calls are direct, so each body is patched, not a table slot).
template <class M> void *TimerBody(M member) { return shape::OurVirtualBody<cRZCallbackTimer>(member); }

struct TimerStandIns {
    shape::CodePatch setPeriod{TimerBody(&cRZCallbackTimer::SetPeriod), shape::CodeOf(&timer_standins::SetPeriod)};
    shape::CodePatch startRepeating{TimerBody(&cRZCallbackTimer::StartRepeating),
                                    shape::CodeOf(&timer_standins::StartRepeating)};
    shape::CodePatch stop{TimerBody(&cRZCallbackTimer::Stop), shape::CodeOf(&timer_standins::Stop)};
    shape::CodePatch isActive{TimerBody(&cRZCallbackTimer::IsActive), shape::CodeOf(&timer_standins::IsActive)};
    shape::CodePatch setCallback{TimerBody(&cRZCallbackTimer::SetCallback),
                                 shape::CodeOf(&timer_standins::SetCallback)};
};
