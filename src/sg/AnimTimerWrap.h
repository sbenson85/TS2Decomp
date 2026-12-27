#pragma once
#include "game/vtable.h"
#include "ifaces/AnimTimerListener.h"
#include "rz/cRZStopwatch.h"

#include <cstdint>
#include <vector>

namespace nGZSceneDBAnim {

// What cAnimTimer and nTSSG::cCustomAnimTimer2 (lane 261118j, row AN-3a) do alike, written once (sg/cAnimTimer.cpp).
namespace anim_timer {

// The stopwatch's IsRunning (cRZStopwatch::IsRunning, 0x1c95cf).
bool IsStopwatchRunning(cRZStopwatch *stopwatch);

// The end of Update once the ticks reach the wrap count, all through the timer's slots (virtual calls): running = slot
// 9; slot 2 (0); slot 0 if it ran; slot 3 of each listener (slot 15 count, signed; slot 13 each) with `delta`; then
// each callback (slot 18 count, unsigned; slot 16 each) called cdecl with `delta`. `Timer` is the class: each call
// finds the face again through the object's virtual-base table, as the image's bodies do (a cIAnimTimer pointer taken
// once would not see a table a slot changed).
template <class Timer> void Wrap(Timer *timer, int32_t delta)
{
    const bool running = timer->IsRunning();
    timer->Reset(0);
    if (running) timer->Start();
    const int32_t listeners = timer->ListenerCount();
    for (int32_t i = 0; i < listeners; ++i) As<ifaces::AnimTimerListener>(timer->GetListener(i))->OnTimerWrap(delta);
    const uint32_t callbacks = timer->CallbackCount();
    for (uint32_t i = 0; i < callbacks; ++i) reinterpret_cast<void(__cdecl *)(int32_t)>(timer->GetCallback(i))(delta);
}

// The first index holding `item` (the count taken signed), or -1.
int32_t IndexOf(const std::vector<void *> &items, const void *item);

// The element at `index` erased, the later ones moved down; no range check.
void EraseAt(std::vector<void *> &items, int32_t index);

} // namespace anim_timer
} // namespace nGZSceneDBAnim
