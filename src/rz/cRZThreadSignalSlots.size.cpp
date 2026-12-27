// cRZThreadSignal's signalling slots (lane LO, foundations F1; src/rz/cRZThreadSignal.h). Size profile, as the
// original's. Every event call goes through its import slot (game/import_slots.h).
#include "rz/cRZThreadSignal.h"

#include "game/import_slots.h"

#define NOMINMAX
#include <windows.h>

namespace {
constexpr IatSlot kIatSetEvent = &ts2_rva_d9a10c, kIatPulseEvent = &ts2_rva_d9a3dc, kIatResetEvent = &ts2_rva_d9a3d8,
                  kIatWaitForSingleObject = &ts2_rva_d9a184;
}

uint32_t cRZThreadSignal::Release()
{
    delete this; // the deleting destructor, slot 5 of this signal's vtable
    return 0;
}

bool cRZThreadSignal::Signal()
{
    cRZThreadSignalState *state = mState;
    if (state->mManualReset == 0) return ImportSlot<decltype(&::PulseEvent), kIatPulseEvent>()(state->mEvent) != 0;
    ImportSlot<decltype(&::SetEvent), kIatSetEvent>()(state->mEvent);
    return false;
}

bool cRZThreadSignal::Pulse() { return ImportSlot<decltype(&::PulseEvent), kIatPulseEvent>()(mState->mEvent) != 0; }

uint32_t cRZThreadSignal::Wait(uint32_t microseconds)
{
    const DWORD milliseconds = microseconds == 0xffffffffu ? INFINITE : microseconds / 1000u;
    const DWORD result = ImportSlot<decltype(&::WaitForSingleObject), kIatWaitForSingleObject>()(mState->mEvent, milliseconds);
    if (result == WAIT_FAILED) return 0;
    return result == WAIT_TIMEOUT ? 2 : 1;
}

bool cRZThreadSignal::IsValid() { return mState->mEvent != nullptr; }

bool cRZThreadSignal::Reset() { return ImportSlot<decltype(&::ResetEvent), kIatResetEvent>()(mState->mEvent) != 0; }

uint32_t cRZThreadSignal::GetHandle(void **out)
{
    *out = mState->mEvent;
    return 1;
}

bool __fastcall cRZThreadSignalAdapters::Signal(Self *self) { return self->cRZThreadSignal::Signal(); }

bool __fastcall cRZThreadSignalAdapters::Pulse(Self *self) { return self->cRZThreadSignal::Pulse(); }

uint32_t __fastcall cRZThreadSignalAdapters::Wait(Self *self, void *, uint32_t microseconds)
{
    return self->cRZThreadSignal::Wait(microseconds);
}

bool __fastcall cRZThreadSignalAdapters::IsValid(Self *self) { return self->cRZThreadSignal::IsValid(); }

bool __fastcall cRZThreadSignalAdapters::Reset(Self *self) { return self->cRZThreadSignal::Reset(); }
