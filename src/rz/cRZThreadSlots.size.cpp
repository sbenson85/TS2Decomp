// cRZThread's slots and thread routines (lane LO, foundations F1; src/rz/cRZThread.h). Size profile, as the original's.
// Win32 calls go through the game's import slots (ImportSlot, game/import_slots.h); _beginthreadex / _endthreadex and operator new /
// delete are library code (our CRT's).
#include "rz/cRZThread.h"

#include "game/import_slots.h"

#define NOMINMAX
#include <bit>
#include <windows.h>
#include <malloc.h>
#include <process.h>

#include <iterator>
#include <new>

namespace {

constexpr IatSlot kIatSuspendThread = &ts2_rva_d9a1a4, kIatResumeThread = &ts2_rva_d9a1a8;
constexpr IatSlot kIatSleepEx = &ts2_rva_d9a188, kIatQueueUserAPC = &ts2_rva_d9a18c;
constexpr IatSlot kIatGetCurrentThread = &ts2_rva_d9a190;
constexpr IatSlot kIatGetCurrentThreadId = &ts2_rva_d9a194, kIatWaitForSingleObject = &ts2_rva_d9a184;
constexpr IatSlot kIatGetThreadPriority = &ts2_rva_d9a19c, kIatSetThreadPriority = &ts2_rva_d9a198;
constexpr IatSlot kIatGetExitCodeThread = &ts2_rva_d9a1a0, kIatCloseHandle = &ts2_rva_d9a17c;

// What Suspend / Resume / Wake return without a thread: the state block's address, left in eax by the original.
// ORIGINAL-BUG: an address where a status is expected.
uint32_t ResultWithoutThread(const cRZThreadState *state) { return std::bit_cast<uint32_t>(state); }

// The Win32 priority of each level (the original's table 0xda31b0).
constexpr int32_t kWin32Priority[7] = {THREAD_PRIORITY_IDLE, THREAD_PRIORITY_LOWEST, THREAD_PRIORITY_BELOW_NORMAL,
                                       THREAD_PRIORITY_NORMAL, THREAD_PRIORITY_ABOVE_NORMAL, THREAD_PRIORITY_HIGHEST,
                                       THREAD_PRIORITY_TIME_CRITICAL};

uint32_t SleepEx(uint32_t microseconds)
{
    // (us + 999) / 1000 in 32 bits, as the original (the sum wraps for the largest values).
    const uint32_t milliseconds = (microseconds + 999u) / 1000u;
    return ImportSlot<decltype(&::SleepEx), kIatSleepEx>()(milliseconds, TRUE);
}

// Calls a slot-2 routine whatever its convention: the game hands the slot both __stdcall routines (the directory
// watcher's 0x9c1a90) and __cdecl ones (the speculative loader's 0x1f9860), and the original calls them as __stdcall
// (a cdecl routine leaves its argument on the stack, harmless there because _endthreadex never returns). The _alloca
// gives this function a frame whose epilogue restores esp from ebp, so either kind returns here cleanly.
__declspec(noinline) uint32_t CallRoutine(cRZThread::Routine routine, void *data)
{
    void *volatile anchor = _alloca(sizeof(void *));
    (void)anchor;
    return routine(data);
}

} // namespace

// The empty APC slot 7 queues (the original's is the shared `ret 4` at 0x300a0).
void __stdcall cRZThreadWakeApc(ULONG_PTR) {}

uint32_t cRZThread::Release()
{
    delete this;
    return 0;
}

uint32_t cRZThread::StartStartable(cIGZThreadStartable *startable)
{
    cRZThreadState *state = mState;
    IsRunning();
    if (state->mHandle != nullptr) return 0;
    auto *args = static_cast<cRZThreadStartableArgs *>(::operator new(sizeof(cRZThreadStartableArgs)));
    args->mStartable = startable;
    args->mThread = this;
    args->mState = state;
    state->AddRef();
    state->mHandle = reinterpret_cast<void *>(_beginthreadex(nullptr, 0, reinterpret_cast<_beginthreadex_proc_type>(&RunStartable), args, 0,
                                                          reinterpret_cast<unsigned *>(&state->mThreadId)));
    if (state->mHandle != nullptr) return 1;
    state->Release();
    ::operator delete(args);
    return 0;
}

uint32_t cRZThread::StartRoutine(Routine routine, void *data)
{
    cRZThreadState *state = mState;
    IsRunning();
    if (state->mHandle != nullptr) return 0;
    auto *args = static_cast<cRZThreadRoutineArgs *>(::operator new(sizeof(cRZThreadRoutineArgs)));
    args->mRoutine = routine;
    args->mData = data;
    args->mThread = this;
    args->mState = state;
    state->AddRef();
    state->mHandle = reinterpret_cast<void *>(_beginthreadex(nullptr, 0, reinterpret_cast<_beginthreadex_proc_type>(&RunRoutine), args, 0,
                                                          reinterpret_cast<unsigned *>(&state->mThreadId)));
    if (state->mHandle != nullptr) return 1;
    state->Release();
    ::operator delete(args);
    return 0;
}

void cRZThread::Exit(uint32_t exitCode) { ExitWith(mState, exitCode); }

uint32_t cRZThread::Suspend()
{
    cRZThreadState *state = mState;
    if (state->mHandle == nullptr) return ResultWithoutThread(state);
    return ImportSlot<decltype(&::SuspendThread), kIatSuspendThread>()(state->mHandle);
}

uint32_t cRZThread::Resume()
{
    cRZThreadState *state = mState;
    if (state->mHandle == nullptr) return ResultWithoutThread(state);
    return ImportSlot<decltype(&::ResumeThread), kIatResumeThread>()(state->mHandle);
}

uint32_t cRZThread::Sleep(uint32_t microseconds) { return SleepEx(microseconds); }

uint32_t cRZThread::Wake()
{
    cRZThreadState *state = mState;
    if (state->mHandle == nullptr) return ResultWithoutThread(state);
    return ImportSlot<decltype(&::QueueUserAPC), kIatQueueUserAPC>()(&cRZThreadWakeApc, state->mHandle, 0);
}

uint32_t cRZThread::Join(uint32_t)
{
    cRZThreadState *state = mState;
    if (ImportSlot<decltype(&::GetCurrentThreadId), kIatGetCurrentThreadId>()() == state->mThreadId) return 0;
    const DWORD result = ImportSlot<decltype(&::WaitForSingleObject), kIatWaitForSingleObject>()(state->mHandle, INFINITE);
    if (result == WAIT_FAILED) return 0;
    return result == WAIT_TIMEOUT ? 2 : 1;
}

int32_t cRZThread::GetPriority()
{
    cRZThreadState *state = mState;
    if (state->mHandle == nullptr) return state->mPriority == cRZThreadState::kPriorityUnset ? 3 : static_cast<int32_t>(state->mPriority);
    switch (ImportSlot<decltype(&::GetThreadPriority), kIatGetThreadPriority>()(state->mHandle)) {
    case THREAD_PRIORITY_IDLE: return 0;
    case THREAD_PRIORITY_LOWEST: return 1;
    case THREAD_PRIORITY_BELOW_NORMAL: return 2;
    case THREAD_PRIORITY_ABOVE_NORMAL: return 4;
    case THREAD_PRIORITY_HIGHEST: return 5;
    case THREAD_PRIORITY_TIME_CRITICAL: return 6;
    default: return 3; // normal, and anything else (THREAD_PRIORITY_ERROR_RETURN)
    }
}

bool cRZThread::SetPriority(int32_t level)
{
    cRZThreadState *state = mState;
    if (state->mHandle == nullptr) {
        state->mPriority = static_cast<uint32_t>(level);
        return true;
    }
    // Only levels 0..6 have a priority (see the header).
    if (static_cast<uint32_t>(level) >= std::size(kWin32Priority)) return false;
    return ImportSlot<decltype(&::SetThreadPriority), kIatSetThreadPriority>()(state->mHandle, kWin32Priority[level]) != 0;
}

uint32_t cRZThread::IsRunning()
{
    cRZThreadState *state = mState;
    if (state->mHandle == nullptr) return 0;
    DWORD exitCode;
    if (!ImportSlot<decltype(&::GetExitCodeThread), kIatGetExitCodeThread>()(state->mHandle, &exitCode)) return 0;
    if (exitCode == STILL_ACTIVE) return 1;
    ImportSlot<decltype(&::CloseHandle), kIatCloseHandle>()(state->mHandle);
    state->mHandle = nullptr;
    return 0;
}

bool cRZThread::GetExitCode(uint32_t *out)
{
    *out = mState->mExitCode;
    return IsRunning() == 0;
}

uint32_t cRZThread::GetThreadId(uint32_t *out)
{
    *out = mState->mThreadId;
    return IsRunning();
}

bool cRZThread::GetHandle(void **out)
{
    *out = mState->mHandle;
    return true;
}

uint32_t __cdecl cRZThread::SleepMicroseconds(uint32_t microseconds) { return SleepEx(microseconds); }

uint32_t __cdecl cRZThread::SuspendCurrent()
{
    const HANDLE thread = ImportSlot<decltype(&::GetCurrentThread), kIatGetCurrentThread>()();
    return ImportSlot<decltype(&::SuspendThread), kIatSuspendThread>()(thread);
}

void __cdecl cRZThread::ExitWith(cRZThreadState *state, uint32_t exitCode)
{
    state->mThreadId = 0;
    state->mExitCode = exitCode;
    state->Release();
    _endthreadex(exitCode);
}

uint32_t __stdcall cRZThread::RunStartable(cRZThreadStartableArgs *args)
{
    cIGZThreadStartable *startable = args->mStartable;
    cRZThread *thread = args->mThread;
    cRZThreadState *state = args->mState;
    ::operator delete(args);
    const uint32_t exitCode = startable->Run(thread);
    ExitWith(state, exitCode);
    return exitCode;
}

uint32_t __stdcall cRZThread::RunRoutine(cRZThreadRoutineArgs *args)
{
    const Routine routine = args->mRoutine;
    void *data = args->mData;
    cRZThreadState *state = args->mState;
    ::operator delete(args);
    const uint32_t exitCode = CallRoutine(routine, data);
    ExitWith(state, exitCode);
    return exitCode;
}

cRZThreadState *__fastcall cRZThreadAdapters::ConstructState(cRZThreadState *self) { return ::new (self) cRZThreadState; }
void __fastcall cRZThreadAdapters::DestroyState(cRZThreadState *self) { self->~cRZThreadState(); }
uint32_t __fastcall cRZThreadAdapters::ReleaseState(cRZThreadState *self) { return self->Release(); }
cRZThread *__fastcall cRZThreadAdapters::Construct(cRZThread *self) { return ::new (self) cRZThread; }
uint32_t __fastcall cRZThreadAdapters::Destroy(cRZThread *self)
{
    const uint32_t count = self->mState->mRefCount;
    self->cRZThread::~cRZThread();
    return count > 1 ? count - 1 : 0;
}

uint32_t __fastcall cRZThreadAdapters::Release(cRZThread *self)
{
    return self ? self->cRZThread::Release() : 0;
}

uint32_t __fastcall cRZThreadAdapters::StartStartable(cRZThread *self, void *, cIGZThreadStartable *startable)
{
    return self->cRZThread::StartStartable(startable);
}

uint32_t __fastcall cRZThreadAdapters::StartRoutine(cRZThread *self, void *, cRZThread::Routine routine, void *data)
{
    return self->cRZThread::StartRoutine(routine, data);
}

void __fastcall cRZThreadAdapters::Exit(cRZThread *self, void *, uint32_t exitCode) { self->cRZThread::Exit(exitCode); }
uint32_t __fastcall cRZThreadAdapters::Suspend(cRZThread *self) { return self->cRZThread::Suspend(); }
uint32_t __fastcall cRZThreadAdapters::Resume(cRZThread *self) { return self->cRZThread::Resume(); }

uint32_t __fastcall cRZThreadAdapters::Sleep(cRZThread *self, void *, uint32_t microseconds)
{
    return self->cRZThread::Sleep(microseconds);
}

uint32_t __fastcall cRZThreadAdapters::Wake(cRZThread *self) { return self->cRZThread::Wake(); }

uint32_t __fastcall cRZThreadAdapters::Join(cRZThread *self, void *, uint32_t timeoutIgnored)
{
    return self->cRZThread::Join(timeoutIgnored);
}

int32_t __fastcall cRZThreadAdapters::GetPriority(cRZThread *self) { return self->cRZThread::GetPriority(); }

bool __fastcall cRZThreadAdapters::SetPriority(cRZThread *self, void *, int32_t level)
{
    return self->cRZThread::SetPriority(level);
}

uint32_t __fastcall cRZThreadAdapters::IsRunning(cRZThread *self) { return self->cRZThread::IsRunning(); }

bool __fastcall cRZThreadAdapters::SetName(cRZThread *self, void *, const char *name)
{
    return self->cRZThread::SetName(name);
}

cRZThread *__fastcall cRZThreadAdapters::DeletingDestructor(cRZThread *self, void *, uint32_t flags)
{
    self->cRZThread::~cRZThread();
    if (flags & 1) ::operator delete(self, sizeof(cRZThread));
    return self;
}

bool __fastcall cRZThreadAdapters::GetExitCode(cRZThread *self, void *, uint32_t *out)
{
    return self->cRZThread::GetExitCode(out);
}

uint32_t __fastcall cRZThreadAdapters::GetThreadId(cRZThread *self, void *, uint32_t *out)
{
    return self->cRZThread::GetThreadId(out);
}

bool __fastcall cRZThreadAdapters::GetHandle(cRZThread *self, void *, void **out)
{
    return self->cRZThread::GetHandle(out);
}
