#pragma once
#include "gz/cIGZUnknown.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// The thread classes (RVAs 1.18.0.187). cRZThread is a value member of other classes (cRZCallbackThread,
// nGZLog's asynchronous output, the speculative loader, cTSPersistSystem's background thread). All real classes: the
// compiler stores their vtables, and the game's RVAs are hooked to the *Adapters structs below, which run the members
// qualified on objects built with either table (docs/subsystems/foundations.md, "F1").

class cRZThread;

// What a thread started with an object runs (its one slot).
class cIGZThreadStartable {
public:
    virtual uint32_t Run(cRZThread *thread) = 0; // 0
};

// A cRZThread's shared state (0x3c bytes, reference counted under its own lock).
struct cRZThreadState {
    static constexpr uint32_t kPriorityUnset = 0x12345678;

    cRZThreadState();              // 0x1b9aec
    // 0x1b9b47: closes the thread handle when there is one, then the lock and the name are destroyed.
    ~cRZThreadState();
    uint32_t AddRef();             // 0x1b9b9e: under the lock; returns the new count
    // 0x1b9e7b: under the lock, a count above 1 is decremented and returned; otherwise (1, or 0; compared unsigned)
    // the state is deleted and 0 returned.
    uint32_t Release();

    uint32_t mExitCode = 0;        // 0x00 (Exit, the thread routines' end)
    void *mHandle = nullptr;       // 0x04 the thread handle (_beginthreadex), null when none
    uint32_t mThreadId = 0;        // 0x08 0 until the thread is created; cleared when it exits
    uint32_t mPriority = kPriorityUnset; // 0x0c the priority level set before the thread exists
    cRZString mName;               // 0x10
    uint32_t mRefCount = 0;        // 0x30
    cRZCriticalSection mLock;      // 0x34
};
static_assert(sizeof(cRZThreadState) == 0x3c, "cRZThreadState size");
static_assert(offsetof(cRZThreadState, mName) == 0x10 && offsetof(cRZThreadState, mLock) == 0x34, "cRZThreadState layout");

// The blocks the two Start slots hand their thread (operator new; the thread routine frees them first).
struct cRZThreadStartableArgs { // 12 bytes, slot 1
    cIGZThreadStartable *mStartable; // runs with the thread (this) as argument
    cRZThread *mThread;
    cRZThreadState *mState;
};
struct cRZThreadRoutineArgs {   // 16 bytes, slot 2
    uint32_t(__stdcall *mRoutine)(void *data);
    void *mData;
    cRZThread *mThread;
    cRZThreadState *mState;
};
static_assert(sizeof(cRZThreadStartableArgs) == 12 && sizeof(cRZThreadRoutineArgs) == 16, "thread argument blocks");

// The empty APC cRZThread::Wake queues (an alertable wait of the thread returns); the original's is the shared `ret 4`
// at 0x300a0. ULONG_PTR argument.
void __stdcall cRZThreadWakeApc(unsigned long data);

// The thread object (8 bytes): the vtable (17 slots, 0xda3168) and the shared state.
class cRZThread {
public:
    static constexpr uint32_t kVTable = 0xda3168;
    static constexpr uint32_t kThreadNameException = 0x406d1388;
    using Routine = uint32_t(__stdcall *)(void *data);

    cRZThread();                           // 0x1b9b19: a new state block, AddRef'd
    cRZThread(const cRZThread &) = delete;
    cRZThread &operator=(const cRZThread &) = delete;

    // Slot 0, 0x1b9ebb: deletes the thread object (a null this does nothing, in the adapter); returns 0.
    virtual uint32_t Release();
    // Slot 1, 0x1b9c32 (ret 4): when no thread runs (IsRunning first, which closes a finished one's handle), starts
    // one that runs startable with this; 1 if a thread was created, else 0.
    virtual uint32_t StartStartable(cIGZThreadStartable *startable);
    // Slot 2, 0x1b9bc1 (ret 8): the same with routine(data). The game also hands this slot __cdecl routines through the
    // __stdcall type; calling through the wrong convention is undefined behaviour in C++, kept because those callers
    // are the game's (CallRoutine in cRZThreadSlots.size.cpp restores the stack from its own frame).
    virtual uint32_t StartRoutine(Routine routine, void *data);
    // Slot 3, 0x1b9c9c (ret 4): ends the calling thread with this exit code (ExitWith).
    virtual void Exit(uint32_t exitCode);
    // Slots 4 / 5, 0x1b9fb1 / 0x1b9ec9: SuspendThread / ResumeThread on the thread when there is one; their result,
    // else (no thread) the state block's address, what eax held.
    // ORIGINAL-BUG: without a thread the result is that left-over address, not a status.
    virtual uint32_t Suspend();
    virtual uint32_t Resume();
    // Slot 6, 0x1b9f77 (ret 4): SleepEx(microseconds rounded up to milliseconds, alertable).
    virtual uint32_t Sleep(uint32_t microseconds);
    // Slot 7, 0x1b9ff1: wakes an alertable wait of the thread with an empty APC (0x300a0); QueueUserAPC's result,
    // else the state block's address (as Suspend).
    // ORIGINAL-BUG: without a thread the result is that left-over address, not a status.
    virtual uint32_t Wake();
    // Slot 8, 0x1b9df1 (ret 4): waits for the thread to end (always INFINITE: the argument is ignored); 0 on the
    // thread itself or a failed wait, 2 on a timeout, else 1.
    virtual uint32_t Join(uint32_t timeoutIgnored);
    // Slot 9, 0x1b9cd2: the priority level 0..6 (idle, lowest, below normal, normal, above normal, highest, time
    // critical) from GetThreadPriority, or the level set before the thread exists (3 when none).
    virtual int32_t GetPriority();
    // Slot 10, 0x1b9edc (ret 4): SetThreadPriority with the level's Win32 priority, or remembers the level when no
    // thread exists. The levels are 0..6 (the callers pass 2 and 4); the original indexes its table at 0xda31b0 without
    // a check, ours returns false for any other level instead of reading past the table.
    virtual bool SetPriority(int32_t level);
    // Slot 11, 0x1b9db2: 1 while the thread's exit code is STILL_ACTIVE; a finished thread's handle is closed and
    // cleared (0); no thread or a failed query: 0.
    virtual uint32_t IsRunning();
    // Slot 12, 0x1b9f30: sets the state's name (null clears it); with a thread id already assigned
    // it also announces the name to a debugger and returns true, else false.
    virtual bool SetName(const char *name);
    // Slot 13, 0x1b9b7f (the deleting destructor); the destructor body (0x1b9b71) releases the state.
    virtual ~cRZThread();
    // Slot 14, 0x1b9cba (ret 4): *out = the exit code; true when the thread is not running (slot 11).
    virtual bool GetExitCode(uint32_t *out);
    // Slot 15, 0x1b9d42 (ret 4): *out = the thread id; slot 11's result.
    virtual uint32_t GetThreadId(uint32_t *out);
    // Slot 16, 0x1b9d30 (ret 4): *out = the thread handle; true.
    virtual bool GetHandle(void **out);

    // 0x1b9f95 (cdecl): SleepEx(microseconds rounded up to milliseconds, alertable), the static form of slot 6.
    static uint32_t __cdecl SleepMicroseconds(uint32_t microseconds);
    // 0x1b9fc4 (cdecl): SuspendThread on the calling thread; its result, once another thread has resumed this one.
    static uint32_t __cdecl SuspendCurrent();
    // 0x1b9fd2 (cdecl): the end of a thread: the exit code stored, the thread id cleared, the state released, then
    // _endthreadex(exitCode).
    static void __cdecl ExitWith(cRZThreadState *state, uint32_t exitCode);
    // 0x1b9d82 / 0x1b9d56 (stdcall): the routines _beginthreadex runs for slots 1 and 2: free the block, run, ExitWith.
    static uint32_t __stdcall RunStartable(cRZThreadStartableArgs *args);
    static uint32_t __stdcall RunRoutine(cRZThreadRoutineArgs *args);
    // 0x1b9e26 (cdecl): the MSVC "SetThreadName" exception (0x406d1388, four arguments) inside a
    // handler that continues execution.
    static void __cdecl AnnounceThreadName(const char *name, uint32_t threadId);

    cRZThreadState *mState;  // 0x04
};
static_assert(sizeof(cRZThread) == 8 && offsetof(cRZThread, mState) == 4, "cRZThread layout");

// The game's RVAs of the classes above (hook tables Threads, ServicesB, AppDebugger).
struct cRZThreadAdapters {
    static cRZThreadState *__fastcall ConstructState(cRZThreadState *self);                  // 0x1b9aec
    static void __fastcall DestroyState(cRZThreadState *self);                               // 0x1b9b47
    static uint32_t __fastcall ReleaseState(cRZThreadState *self);                           // 0x1b9e7b
    static cRZThread *__fastcall Construct(cRZThread *self);                                 // 0x1b9b19
    // 0x1b9b71: the destructor body as the game's callers see it: the state released, that result returned.
    static uint32_t __fastcall Destroy(cRZThread *self);
    static uint32_t __fastcall Release(cRZThread *self);
    static uint32_t __fastcall StartStartable(cRZThread *self, void *, cIGZThreadStartable *startable);
    static uint32_t __fastcall StartRoutine(cRZThread *self, void *, cRZThread::Routine routine, void *data);
    static void __fastcall Exit(cRZThread *self, void *, uint32_t exitCode);
    static uint32_t __fastcall Suspend(cRZThread *self);
    static uint32_t __fastcall Resume(cRZThread *self);
    static uint32_t __fastcall Sleep(cRZThread *self, void *, uint32_t microseconds);
    static uint32_t __fastcall Wake(cRZThread *self);
    static uint32_t __fastcall Join(cRZThread *self, void *, uint32_t timeoutIgnored);
    static int32_t __fastcall GetPriority(cRZThread *self);
    static bool __fastcall SetPriority(cRZThread *self, void *, int32_t level);
    static uint32_t __fastcall IsRunning(cRZThread *self);
    static bool __fastcall SetName(cRZThread *self, void *, const char *name);
    static cRZThread *__fastcall DeletingDestructor(cRZThread *self, void *, uint32_t flags); // 0x1b9b7f
    static bool __fastcall GetExitCode(cRZThread *self, void *, uint32_t *out);
    static uint32_t __fastcall GetThreadId(cRZThread *self, void *, uint32_t *out);
    static bool __fastcall GetHandle(cRZThread *self, void *, void **out);
};

// The callback thread's interface (cIGZCallbackThread: slots 3-7; its Callback is a plain function and its data).
class cIGZCallbackThread : public cIGZUnknown {
public:
    using Callback = void(__cdecl *)(void *data);
    virtual uint32_t AddCallback(Callback callback, void *data, uint32_t delay, bool once, bool fixedRate) = 0; // 3
    virtual bool RemoveCallback(uint32_t id) = 0;      // 4
    virtual bool SetPriority(int32_t level) = 0;       // 5
    virtual int32_t GetPriority() = 0;                 // 6
    virtual uint32_t GetThreadId() = 0;                // 7
};

// The callback thread (0x50 bytes): runs queued callbacks for cRZCallbackSystemService. vtables at
// +0 (cIGZCallbackThread, 9 slots, 0xe61bf4) and +4 (cIGZThreadStartable, 1 slot, 0xe61c1c).
class cRZCallbackThread : public cIGZCallbackThread, public cIGZThreadStartable {
public:
    static constexpr uint32_t kVTable = 0xe61bf4;          // the game's
    static constexpr uint32_t kStartableVTable = 0xe61c1c; // the game's, the +4 face
    static constexpr uint32_t kSize = 0x50;
    static constexpr uint32_t kIid = 0x276c77c8;           // cIGZCallbackThread

    // A queued callback (28 bytes, the queue at +0x10 is a std::vector of them, in the order added).
    struct Entry {
        uint32_t mId;          // 0x00 from mNextId, counting up
        Callback mCallback;    // 0x04 called with mData on the thread, outside the lock
        void *mData;           // 0x08
        uint8_t mOnce;         // 0x0c removed once it has run; else it repeats every mInterval
        uint32_t mInterval;    // 0x10 the delay, and a repeating entry's period (stopwatch units: milliseconds)
        uint32_t mDue;         // 0x14 the stopwatch time it is due at (0xffffffff: never, after a wrap)
        uint8_t mFixedRate;    // 0x18 a repeat is due mInterval after its last due time, else after the run
    };
    cRZCallbackThread();                   // 0x9cfa5d
    cRZCallbackThread(const cRZCallbackThread &) = delete;
    cRZCallbackThread &operator=(const cRZCallbackThread &) = delete;

    // The slots (src/rz/cRZCallbackThreadSlots.size.cpp). The lock and the thread are called through their vtables
    // (slots 1 / 2 of the lock; the thread's slots as named), as the original does.
    // Slot 0, 0x9cfc6f (ret 8): IIDs 1 and kIid: *out = this, AddRef through slot 1, true; else false.
    bool QueryInterface(uint32_t iid, void **out) override;
    // Slot 1, 0x9cfc40: with mOwnedByCaller the count (mRefCount) incremented and returned; else 1.
    uint32_t AddRef() override;
    // Slot 2, 0x9cfc93: with mOwnedByCaller the count decremented and returned while above 1, else slot 8 (flags 1)
    // and 0; without it, 1.
    uint32_t Release() override;
    // Slot 3, 0x9cfb5d (ret 0x14): queues callback(data) due `delay` from now and returns its id (0 when not running).
    // Under the lock: the id is mNextId++; into an empty queue the due time saturates at 0xffffffff and the thread is
    // started when not running (slot 1 with the startable face), then resumed (5); a later entry's due time wraps.
    // Then the thread is woken (7).
    uint32_t AddCallback(Callback callback, void *data, uint32_t delay, bool once, bool fixedRate) override;
    // Slot 4, 0x9cfcb4 (ret 4): removes the entry with this id under the lock; whether one was (false when not running).
    bool RemoveCallback(uint32_t id) override;
    // Slots 5 / 6, 0x9cfd09 / 0x9cfc67: the thread's slots 10 / 9 (SetPriority, ret 4 / GetPriority).
    bool SetPriority(int32_t level) override;
    int32_t GetPriority() override;
    // Slot 7, 0x9cfc52: the thread's id (the thread's slot 15).
    uint32_t GetThreadId() override;
    // Slot 8, 0x9cfb3e (the deleting destructor). The destructor body is 0x9cfac2
    // (src/rz/cRZCallbackThreadDestroy.size.cpp): under the lock the running flag is cleared and the queue emptied,
    // and a running thread is resumed, woken and waited for.
    virtual ~cRZCallbackThread();
    // The startable face's slot, 0x9cfd11 (the thread argument unused): the thread body.
    // While running: under the lock, collect every entry due by now (a copy, in queue order; once-entries removed,
    // repeating ones get their next due time) and the time to the next due entry; outside it, run the collected
    // callbacks; then sleep that long less the time spent (10 ms when that much has passed already) through 0x1b9f95.
    // An empty queue suspends the thread (slot 4) until AddCallback resumes it. Returns 0.
    uint32_t Run(cRZThread *thread) override;

    // The ownership byte's accessors (folded 0x4e9cc0 and 0x4ea470).
    uint8_t IsOwnedByCaller() const { return mOwnedByCaller; }
    void SetOwnedByCaller(uint8_t owned) { mOwnedByCaller = owned; }

    // mLock through its vtable, as the original calls it.
    void Lock();
    void Unlock();

    uint8_t mRunning = 0;           // 0x08 set to 1 once the stopwatch has started; cleared to stop
    uint8_t mOwnedByCaller = 0;     // 0x09 (the service sets it, 0x4ea470): the count below is used
    uint32_t mRefCount = 0;         // 0x0c (AddRef / Release, with mOwnedByCaller)
    std::vector<Entry> mQueue;      // 0x10
    // +0x1c, unused: neither the constructor (0x9cfa5d) nor any other body touches it.
    uint32_t mUnused1C;
    cRZStopwatch mStopwatch;        // 0x20 mode 4, started
    cRZThread mThread;              // 0x38
    uint32_t mNextId = 1;           // 0x40 the next callback id
    cRZCriticalSection mLock;       // 0x44
    // +0x4c, unused, as +0x1c.
    uint32_t mUnused4C;
};
static_assert(sizeof(cRZCallbackThread) == cRZCallbackThread::kSize, "cRZCallbackThread size");
static_assert(sizeof(cRZCallbackThread::Entry) == 28 && offsetof(cRZCallbackThread::Entry, mDue) == 0x14 &&
                  offsetof(cRZCallbackThread::Entry, mFixedRate) == 0x18 &&
                  offsetof(cRZCallbackThread::Entry, mInterval) == 0x10,
              "cRZCallbackThread entry layout");
static_assert(offsetof(cRZCallbackThread, mStopwatch) == 0x20 && offsetof(cRZCallbackThread, mThread) == 0x38 && offsetof(cRZCallbackThread, mLock) == 0x44, "cRZCallbackThread layout");
static_assert(offsetof(cRZCallbackThread, mRunning) == 8 && offsetof(cRZCallbackThread, mOwnedByCaller) == 9 &&
                  offsetof(cRZCallbackThread, mRefCount) == 0xc &&
                  offsetof(cRZCallbackThread, mQueue) == 0x10 && offsetof(cRZCallbackThread, mNextId) == 0x40,
              "cRZCallbackThread members");

// C names for the constructor and destructor, for the stand-ins of tests (/alternatename,
// cRZCallbackThreadSlots.size.cpp).
extern "C" const uint8_t cRZCallbackThread_Constructor;
extern "C" const uint8_t cRZCallbackThread_Destructor;

struct cRZCallbackThreadAdapters {
    static cRZCallbackThread *__fastcall Construct(cRZCallbackThread *self);                  // 0x9cfa5d
    static void __fastcall Destruct(cRZCallbackThread *self);                                 // 0x9cfac2
    static cRZCallbackThread *__fastcall DeletingDestructor(cRZCallbackThread *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cRZCallbackThread *self, void *, uint32_t iid, void **out);
    static uint32_t __fastcall AddRef(cRZCallbackThread *self);
    static uint32_t __fastcall Release(cRZCallbackThread *self);
    static uint32_t __fastcall AddCallback(cRZCallbackThread *self, void *, cIGZCallbackThread::Callback callback,
                                           void *data, uint32_t delay, bool once, bool fixedRate);
    static bool __fastcall RemoveCallback(cRZCallbackThread *self, void *, uint32_t id);
    static bool __fastcall SetPriority(cRZCallbackThread *self, void *, int32_t level);
    static int32_t __fastcall GetPriority(cRZCallbackThread *self);
    static uint32_t __fastcall GetThreadId(cRZCallbackThread *self);
    static uint32_t __fastcall Run(cIGZThreadStartable *self, void *, cRZThread *thread); // this: the +4 face
};
