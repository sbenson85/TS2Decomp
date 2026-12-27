// Differential tests for cGZPersistDirectoryWatcher (COM class 0xe953da68, vtable 0xe61184).
// Covers Create, DeletingDestruct, QueryInterface, AddRef/Release (folded 0x151920), GetWatchFlags/Init/
// SetUserData (folded 0x3bdc80)/GetNotifyFilter, SetTarget, SetDirectory, IsRunning, GetDirectory, Start, Stop,
// and Shutdown. PostChangeNotification and the watch thread's body (WatchThreadProc) run against a recording message
// server in the cell both sides read, and scripted fakes of the Win32 imports: no real directory, event or thread.
// The original's null dereference after a failed message allocation (PostChangeNotification, ORIGINAL-BUG) is not run.
#include "code_patch.h"
#include "difftest.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPersistDirectoryWatcher.h"
#include "gz/cIGZMessageTarget2.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "vt_pairs.h"

#include <Windows.h>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <tuple>
#include <vector>

namespace {

struct IatGuard {
    void **slot;
    void *saved;
    IatGuard(difftest::Context &ctx, uint32_t rva, const void *fn) : slot(ctx.image.At<void *>(rva)), saved(*slot)
    {
        DWORD old = 0;
        VirtualProtect(slot, sizeof(void *), PAGE_READWRITE, &old);
        *slot = const_cast<void *>(fn);
    }
    ~IatGuard() { *slot = saved; }
};

enum EvKind : int64_t {
    kTargetAddRef = 1,
    kTargetRelease = 2,
    kLock = 3,
    kUnlock = 4,
    kThreadSetName = 5,
    kThreadStart = 6,
    kSetEvent = 7,
    kSleepEx = 8,
    kMessagePost = 9,
    kPostToTarget = 10,
    kMessageWords = 11,
    kMessageText = 12,
    kFindFirst = 13,
    kFindNext = 14,
    kFindClose = 15,
    kCreateEvent = 16,
    kCreateEventArgs = 17,
    kWait = 18,
    kWaitHandles = 19,
    kCloseHandle = 20,
};

struct Ev {
    int64_t kind;
    int64_t a;
    int64_t b;
    bool operator==(const Ev &) const = default;
};

std::vector<Ev> gEv;

struct FakeTarget : cIGZMessageTarget2 {
    int id = 0;
    uint32_t refs = 10;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        gEv.push_back({kTargetAddRef, id, static_cast<int64_t>(refs + 1)});
        return ++refs;
    }
    uint32_t Release() override
    {
        gEv.push_back({kTargetRelease, id, static_cast<int64_t>(refs - 1)});
        return --refs;
    }
    bool DoMessage(void *) override { return false; }
};

// Fake lock / thread vtables for deterministic Start / Stop / Shutdown / SetDirectory testing.
void *gFakeLockVt[4]{};
void *gFakeThreadVt[17]{};
uint32_t gFakeStartRet = 1;
const void *gExpectedWatcher = nullptr;
std::string gLastThreadName;

uint32_t __fastcall FakeLock(void *, void *)
{
    gEv.push_back({kLock, 0, 0});
    return 1;
}

uint32_t __fastcall FakeUnlock(void *, void *)
{
    gEv.push_back({kUnlock, 0, 0});
    return 1;
}

bool __fastcall FakeThreadSetName(void *, void *, const char *name)
{
    gLastThreadName = name ? name : "";
    gEv.push_back({kThreadSetName, static_cast<int64_t>(gLastThreadName.size()), 0});
    return true;
}

uint32_t __fastcall FakeThreadStartRoutine(void *, void *, cRZThread::Routine proc, void *data)
{
    gEv.push_back({kThreadStart, proc != nullptr ? 1 : 0, data == gExpectedWatcher ? 1 : 0});
    return gFakeStartRet;
}

// Fake Win32 IATs for Stop(): SetEvent (0xd9a10c), QPF (0xd9a250), QPC (0xd9a24c), SleepEx (0xd9a188).
int64_t gFakeTicks = 0;
int gClearRunningAfterSleeps = -1; // -1 = never clear (hit 3000ms timeout); 0 = clear on SetEvent; N = clear on Nth sleep
int gSleepCount = 0;
std::atomic<bool> *gRunningFlagPtr = nullptr;

BOOL WINAPI FakeSetEvent(HANDLE h)
{
    gEv.push_back({kSetEvent, static_cast<int64_t>(reinterpret_cast<uintptr_t>(h)), 0});
    if (gClearRunningAfterSleeps == 0 && gRunningFlagPtr != nullptr) *gRunningFlagPtr = false;
    return TRUE;
}

BOOL WINAPI FakeQPF(LARGE_INTEGER *out)
{
    out->QuadPart = 1000; // 1 tick = 1 ms
    return TRUE;
}

BOOL WINAPI FakeQPC(LARGE_INTEGER *out)
{
    out->QuadPart = gFakeTicks;
    return TRUE;
}

DWORD WINAPI FakeSleepEx(DWORD ms, BOOL alertable)
{
    gEv.push_back({kSleepEx, static_cast<int64_t>(ms), alertable ? 1 : 0});
    ++gSleepCount;
    gFakeTicks += 1000; // advance 1000 ms per poll
    if (gClearRunningAfterSleeps > 0 && gSleepCount >= gClearRunningAfterSleeps && gRunningFlagPtr != nullptr) {
        *gRunningFlagPtr = false;
    }
    return 0;
}

void InitFakes()
{
    gFakeLockVt[1] = reinterpret_cast<void *>(&FakeLock);
    gFakeLockVt[2] = reinterpret_cast<void *>(&FakeUnlock);
    gFakeThreadVt[2] = reinterpret_cast<void *>(&FakeThreadStartRoutine);
    gFakeThreadVt[12] = reinterpret_cast<void *>(&FakeThreadSetName);
}

const void *ReadVptr(const void *obj)
{
    const void *vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    return vt;
}

void WriteVptr(void *obj, const void *vt)
{
    std::memcpy(obj, &vt, sizeof(vt));
}

// RAII helper to temporarily swap a WatcherState's mThread and mLock vtables to our recording fakes.
struct StateFakeScope {
    cGZPersistDirectoryWatcher::WatcherState *st;
    const void *savedThreadVt;
    const void *savedLockVt;
    explicit StateFakeScope(cGZPersistDirectoryWatcher::WatcherState *s) : st(s)
    {
        savedThreadVt = ReadVptr(&st->mThread);
        savedLockVt = ReadVptr(&st->mLock);
        WriteVptr(&st->mThread, gFakeThreadVt);
        WriteVptr(&st->mLock, gFakeLockVt);
    }
    ~StateFakeScope()
    {
        WriteVptr(&st->mThread, savedThreadVt);
        WriteVptr(&st->mLock, savedLockVt);
    }
};

// The message server: records each post, with what the message holds.
std::vector<std::string> gTexts;

struct FakeServer final : cIGZMessageServer2 {
    static void Record(cIGZMessage2 *message)
    {
        const auto *const standard = static_cast<const cRZMessage2Standard *>(message);
        gEv.push_back({kMessageWords, standard->mType, standard->mData[0]});
        gEv.push_back({kMessageText, standard->mRefCount, standard->mFlags});
        gTexts.push_back(standard->mString ? standard->mString->ToChar() : "(none)");
    }
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool MessageSend(cIGZMessage2 *) override { return true; }
    bool MessagePost(cIGZMessage2 *message, bool urgent) override
    {
        gEv.push_back({kMessagePost, urgent, 0});
        Record(message);
        return true;
    }
    bool AddNotification(cIGZMessageTarget2 *, uint32_t) override { return true; }
    bool RemoveNotification(cIGZMessageTarget2 *, uint32_t) override { return true; }
    int32_t GeneralMessagePostToTarget(cIGZMessage2 *message, cIGZMessageTarget2 *target) override
    {
        gEv.push_back({kPostToTarget, static_cast<FakeTarget *>(target)->id, 0});
        Record(message);
        return 1;
    }
    int32_t CancelGeneralMessagePostsToTarget(cIGZMessageTarget2 *) override { return 0; }
    bool OnTick(uint32_t) override { return true; }
    uint32_t GetMessageQueueSize() override { return 0; }
    void SetAlwaysClearQueueOnTick(bool) override {}
    uint32_t RefCount() override { return 1; }
    bool CreateMessage(uint32_t, uint32_t, void **) override { return false; }
};

// Puts `server` in the cell both sides' GetCachedMessageServer reads.
struct ServerScope {
    void **cell;
    void *saved;
    ServerScope(difftest::Context &ctx, cIGZMessageServer2 *server) : cell(ctx.image.At<void *>(0x10f519c)), saved(*cell)
    {
        *cell = server;
    }
    ~ServerScope() { *cell = saved; }
};

// The change message's memory: the game's allocator is not set up here, so both sides' Malloc and Free are the test's, which
// count the blocks still held.
int gMessageBlocks = 0;
void *__cdecl MessageMalloc(uint32_t size)
{
    ++gMessageBlocks;
    return std::malloc(size);
}
void __cdecl MessageFree(void *block)
{
    --gMessageBlocks;
    std::free(block);
}
struct MessageMemory {
    shape::StandIn mallocs{0x1be3b0, &RZMemory::Malloc, &MessageMalloc};
    shape::StandIn frees{0x1be3a1, &RZMemory::Free, &MessageFree};
};

// The watch thread's imports, driven by one script.
struct WatchScript {
    const char *directory;
    uint32_t notifyFilter;
    uint32_t watchFlags;
    bool hasEvent;            // the stop event exists already
    bool hasTarget;
    bool stopFirst;           // Stop was asked for before the thread got going
    intptr_t changeHandle;    // FindFirstChangeNotificationA's answer
    intptr_t createdEvent;    // CreateEventA's answer
    int changes;              // how many waits answer with a change
    DWORD lastWait;           // what the wait after those answers
    int stopAtWait;           // Stop is asked for during this wait (0 none)
    int failNextAt;           // this FindNextChangeNotification fails (0 none)
};
const WatchScript *gWatch = nullptr;
cGZPersistDirectoryWatcher::WatcherState *gWatchState = nullptr;
int gWaits = 0;
int gNexts = 0;

int64_t Word(const void *handle) { return static_cast<int64_t>(reinterpret_cast<intptr_t>(handle)); }

HANDLE WINAPI FakeFindFirst(const char *directory, BOOL subtree, DWORD filter)
{
    gTexts.push_back(directory);
    gEv.push_back({kFindFirst, subtree, filter});
    return reinterpret_cast<HANDLE>(gWatch->changeHandle);
}

BOOL WINAPI FakeFindNext(HANDLE handle)
{
    gEv.push_back({kFindNext, Word(handle), 0});
    return ++gNexts != gWatch->failNextAt;
}

BOOL WINAPI FakeFindClose(HANDLE handle)
{
    gEv.push_back({kFindClose, Word(handle), 0});
    return TRUE;
}

HANDLE WINAPI FakeCreateEvent(SECURITY_ATTRIBUTES *security, BOOL manualReset, BOOL initialState, const char *name)
{
    gEv.push_back({kCreateEvent, manualReset, initialState});
    gEv.push_back({kCreateEventArgs, security != nullptr, name != nullptr});
    return reinterpret_cast<HANDLE>(gWatch->createdEvent);
}

DWORD WINAPI FakeWait(DWORD count, const HANDLE *handles, BOOL waitAll, DWORD milliseconds)
{
    gEv.push_back({kWait, count * 2 + (waitAll != 0), milliseconds});
    gEv.push_back({kWaitHandles, Word(handles[0]), Word(handles[1])});
    ++gWaits;
    if (gWaits == gWatch->stopAtWait) gWatchState->mStopRequested = 1;
    return gWaits <= gWatch->changes ? WAIT_OBJECT_0 : gWatch->lastWait;
}

BOOL WINAPI FakeCloseHandle(HANDLE handle)
{
    gEv.push_back({kCloseHandle, Word(handle), 0});
    return TRUE;
}

} // namespace

DIFF_TEST(cGZPersistDirectoryWatcher_CreateDestructAndQI, 0x9c15c0)
{
    InitFakes();
    using CreateFn = cGZPersistDirectoryWatcher *(__cdecl *)();
    using DtorFn = cGZPersistDirectoryWatcher *(__thiscall *)(void *, uint32_t);
    using QiFn = bool(__thiscall *)(void *, uint32_t, void **);
    using RelFn = uint32_t(__thiscall *)(void *);
    using SetU32Fn = void(__thiscall *)(void *, uint32_t);
    auto origCreate = ctx.Original<CreateFn>(0x9c15c0);
    auto origDtor = ctx.Original<DtorFn>(0x9c14b0);
    auto origQi = ctx.Original<QiFn>(0x9c16a0);
    auto origRel = ctx.Original<RelFn>(0x151920);
    auto origSetUser = ctx.Original<SetU32Fn>(0x3bdc80);

    // 1. Create() + DeletingDestruct(flags=1)
    cGZPersistDirectoryWatcher *a = origCreate();
    cGZPersistDirectoryWatcher *b = cGZPersistDirectoryWatcherAdapters::Create();
    if (!a || !b) ctx.Fail("Create returned null");
    if (ReadVptr(a) != ctx.image.At<void>(cGZPersistDirectoryWatcher::kVTable))
        ctx.Fail("orig Create vtable mismatch");
    if (ReadVptr(b) != cGZPersistDirectoryWatcher::OwnVTable())
        ctx.Fail("our Create vtable mismatch");
    if (a->mRefCount != 0 || b->mRefCount != 0 || !a->mState || !b->mState || a->mState->mRunning != 0 ||
        b->mState->mRunning != 0 || a->mState->mStopRequested != 0 || b->mState->mStopRequested != 0)
        ctx.Fail("Create initial state mismatch");
    origDtor(a, 1);
    cGZPersistDirectoryWatcherAdapters::DeletingDestruct(b, nullptr, 1);

    // 2. DeletingDestruct(flags=0 and flags=1) with non-null target and long directory string: bit 0 alone frees the
    // object.
    shape::DeleteRecorder deletes;
    for (uint32_t flags : {0u, 1u}) {
        FakeTarget t;
        t.id = 42;
        auto run = [&](bool useOrig) {
            t.refs = 10;
            gEv.clear();
            auto *w = useOrig ? origCreate() : cGZPersistDirectoryWatcherAdapters::Create();
            w->mTarget = &t;
            t.refs++;
            // Synthetic path literal: all filesystem/thread calls are intercepted, nothing touches host disk.
            w->mDirectory.mString = "C:\\VeryLongDirectoryPath\\SubFolder\\WatchTarget";
            deletes.Begin();
            auto *ret = useOrig ? origDtor(w, flags)
                                : cGZPersistDirectoryWatcherAdapters::DeletingDestruct(w, nullptr, flags);
            deletes.End();
            if (ret != w) ctx.Fail("DeletingDestruct returned wrong ptr");
            const bool frees = (flags & 1u) != 0;
            if (deletes.Deleted(w) != frees ||
                (frees && !deletes.Is(deletes.Count() - 1, w, sizeof(cGZPersistDirectoryWatcher))))
                ctx.Fail("DeletingDestruct flags=%u orig=%d: wrong delete of the object", flags, useOrig);
            deletes.Release();
            if (!frees) ::operator delete(w, sizeof(cGZPersistDirectoryWatcher));
            return std::pair<uint32_t, std::vector<Ev>>(t.refs, gEv);
        };
        if (run(true) != run(false)) ctx.Fail("DeletingDestruct(flags=%u) mismatch", flags);
    }

    // 3. QueryInterface (slot 0) + folded AddRef (slot 1) + folded Release (slot 2, 0x151920)
    static const uint32_t kIids[] = {0, 1, cIGZPersistDirectoryWatcher::kIID, 0x12345678};
    for (uint32_t iid : kIids) {
        for (bool nullOut : {false, true}) {
            auto run = [&](int mode) {
                auto *w = new cGZPersistDirectoryWatcher();
                w->mRefCount = 3;
                void *out = reinterpret_cast<void *>(0xdeadbeef);
                void **pout = nullOut ? nullptr : &out;
                bool r = false;
                if (mode == 0) {
                    WriteVptr(w, ctx.image.At<void>(cGZPersistDirectoryWatcher::kVTable));
                    r = origQi(w, iid, pout);
                    WriteVptr(w, cGZPersistDirectoryWatcher::OwnVTable());
                } else if (mode == 1) {
                    r = cGZPersistDirectoryWatcherAdapters::QueryInterface(w, nullptr, iid, pout);
                } else {
                    cIGZPersistDirectoryWatcher *iface = w;
                    r = iface->QueryInterface(iid, pout);
                }
                uint32_t rc = w->mRefCount;
                bool match = (out == w);
                delete w;
                return std::tuple<bool, uint32_t, bool>(r, rc, match);
            };
            auto ra = run(0), rb = run(1), rc = run(2);
            if (ra != rb || ra != rc) ctx.Fail("QueryInterface mismatch iid=0x%x nullOut=%d", iid, nullOut);
        }
    }

    // Release (folded 0x151920) for count 1 (deletes) and count 2 (decrements).
    for (uint32_t count : {1u, 2u}) {
        auto run = [&](bool useOrig) {
            auto *w = useOrig ? origCreate() : new cGZPersistDirectoryWatcher();
            w->mRefCount = count;
            uint32_t r = useOrig ? origRel(w) : static_cast<cIGZPersistDirectoryWatcher *>(w)->Release();
            if (r != 0) {
                if (useOrig) origDtor(w, 1);
                else delete w;
            }
            return r;
        };
        if (run(true) != run(false)) ctx.Fail("Release(0x151920) mismatch for count=%u", count);
    }

    // Exercise folded simple slots through our compiler-emitted vtable: AddRef, Init, SetUserData (0x3bdc80),
    // GetWatchFlags, GetNotifyFilter.
    cGZPersistDirectoryWatcher w;
    cIGZPersistDirectoryWatcher *iface = &w;
    if (iface->AddRef() != 1 || iface->AddRef() != 2) ctx.Fail("AddRef mismatch");
    if (!iface->Init()) ctx.Fail("Init returned false");
    w.mWatchFlags = 0x12345678u;
    w.mNotifyFilter = 0x18u;
    if (iface->GetWatchFlags() != 0x12345678u) ctx.Fail("GetWatchFlags mismatch");
    if (iface->GetNotifyFilter() != 0x18u) ctx.Fail("GetNotifyFilter mismatch");

    cGZPersistDirectoryWatcher wOrig;
    origSetUser(&wOrig, 0xabcdef01u);
    iface->SetUserData(0xabcdef01u);
    if (wOrig.mUserData != w.mUserData || w.mUserData != 0xabcdef01u) ctx.Fail("SetUserData(0x3bdc80) mismatch");
}

DIFF_TEST(cGZPersistDirectoryWatcher_TargetDirectoryAndLifecycle, 0x9c1930)
{
    InitFakes();
    IatGuard iatSetEvent(ctx, 0xd9a10c, reinterpret_cast<const void *>(&FakeSetEvent));
    IatGuard iatQpf(ctx, 0xd9a250, reinterpret_cast<const void *>(&FakeQPF));
    IatGuard iatQpc(ctx, 0xd9a24c, reinterpret_cast<const void *>(&FakeQPC));
    IatGuard iatSleep(ctx, 0xd9a188, reinterpret_cast<const void *>(&FakeSleepEx));
    float *scaleSlot = ctx.image.At<float>(cRZStopwatch::kScalesRva + 2 * sizeof(float));
    float savedScale = *scaleSlot;
    *scaleSlot = 1.0f;
    struct ScaleRestore {
        float *slot;
        float saved;
        ~ScaleRestore() { *slot = saved; }
    } scaleRestore{scaleSlot, savedScale};

    using BoolFn = bool(__thiscall *)(void *);
    using SetTargetFn = void(__thiscall *)(void *, cIGZMessageTarget2 *);
    using SetDirFn = void(__thiscall *)(void *, cIGZString *, uint32_t, uint32_t);
    using GetDirFn = bool(__thiscall *)(void *, cIGZString *);

    auto origShutdown = ctx.Original<BoolFn>(0x9c1930);
    auto origStart = ctx.Original<BoolFn>(0x9c1970);
    auto origStop = ctx.Original<BoolFn>(0x9c19f0);
    auto origSetTarget = ctx.Original<SetTargetFn>(0x9c1900);
    auto origSetDir = ctx.Original<SetDirFn>(0x9c18b0);
    auto origIsRunning = ctx.Original<BoolFn>(0x9c1690);
    auto origGetDir = ctx.Original<GetDirFn>(0x9c15a0);

    // 1. SetTarget: null->t1, t1->t1 (same), t1->t2, t2->null
    {
        FakeTarget t1, t2;
        t1.id = 1;
        t2.id = 2;
        cIGZMessageTarget2 *seq[] = {&t1, &t1, &t2, nullptr};
        auto run = [&](int mode) {
            t1.refs = 10;
            t2.refs = 10;
            gEv.clear();
            cGZPersistDirectoryWatcher w;
            for (auto *tgt : seq) {
                if (mode == 0) origSetTarget(&w, tgt);
                else if (mode == 1) cGZPersistDirectoryWatcherAdapters::SetTarget(&w, nullptr, tgt);
                else static_cast<cIGZPersistDirectoryWatcher *>(&w)->SetTarget(tgt);
            }
            return std::tuple<void *, uint32_t, uint32_t, std::vector<Ev>>(w.mTarget, t1.refs, t2.refs, gEv);
        };
        auto a = run(0), b = run(1), c = run(2);
        if (a != b || a != c) ctx.Fail("SetTarget mismatch");
    }

    // 2. SetDirectory + GetDirectory + IsRunning (both running=0 and running=1)
    for (uint8_t running : {uint8_t{0}, uint8_t{1}}) {
        // Synthetic path literal: all filesystem/thread calls are intercepted, nothing touches host disk.
        cRZString inDir("C:\\WatchMe\\Dir");
        auto run = [&](int mode) {
            gEv.clear();
            cGZPersistDirectoryWatcher w;
            w.mDirectory.mString = "OldDir";
            w.mNotifyFilter = 7;
            w.mWatchFlags = 9;
            w.mState->mRunning = running;
            StateFakeScope fakes(w.mState);
            cRZString outDir("Initial");
            bool isRun = false, getRet = false;
            if (mode == 0) {
                origSetDir(&w, inDir.AsInterface(), 0x18u, 0x3u);
                isRun = origIsRunning(&w);
                getRet = origGetDir(&w, outDir.AsInterface());
            } else if (mode == 1) {
                cGZPersistDirectoryWatcherAdapters::SetDirectory(&w, nullptr, inDir.AsInterface(), 0x18u, 0x3u);
                isRun = cGZPersistDirectoryWatcherAdapters::IsRunning(&w, nullptr);
                getRet = cGZPersistDirectoryWatcherAdapters::GetDirectory(&w, nullptr, outDir.AsInterface());
            } else {
                cIGZPersistDirectoryWatcher *iface = &w;
                iface->SetDirectory(inDir.AsInterface(), 0x18u, 0x3u);
                isRun = iface->IsRunning();
                getRet = iface->GetDirectory(outDir.AsInterface());
            }
            w.mState->mRunning = 0;
            return std::tuple<std::string, uint32_t, uint32_t, bool, bool, std::string, std::vector<Ev>>(
                w.mDirectory.mString, w.mNotifyFilter, w.mWatchFlags, isRun, getRet, outDir.mString, gEv);
        };
        auto a = run(0), b = run(1), c = run(2);
        if (a != b || a != c) ctx.Fail("SetDirectory/GetDirectory/IsRunning mismatch (running=%u)", running);
    }

    // 3. Start(): already running, filter==0, empty dir, StartRoutine fails, StartRoutine succeeds
    struct StartCase {
        uint8_t running;
        uint32_t filter;
        const char *dir;
        uint32_t startRet;
    };
    // Synthetic path literals below: all filesystem/thread calls are intercepted, nothing touches host disk.
    static const StartCase kStartCases[] = {
        {1, 0x18, "C:\\Dir", 1},
        {0, 0, "C:\\Dir", 1},
        {0, 0x18, "", 1},
        {0, 0x18, "C:\\Dir", 0},
        {0, 0x18, "C:\\Dir", 1},
    };
    for (const auto &sc : kStartCases) {
        auto run = [&](int mode) {
            gEv.clear();
            gFakeStartRet = sc.startRet;
            cGZPersistDirectoryWatcher w;
            w.mState->mRunning = sc.running;
            w.mState->mStopRequested = 1;
            w.mNotifyFilter = sc.filter;
            w.mDirectory.mString = sc.dir;
            StateFakeScope fakes(w.mState);
            gExpectedWatcher = &w;
            bool r = false;
            if (mode == 0) r = origStart(&w);
            else if (mode == 1) r = cGZPersistDirectoryWatcherAdapters::Start(&w, nullptr);
            else r = static_cast<cIGZPersistDirectoryWatcher *>(&w)->Start();
            gExpectedWatcher = nullptr;
            uint8_t runAfter = w.mState->mRunning;
            uint8_t stopReqAfter = w.mState->mStopRequested;
            w.mState->mRunning = 0; // avoid Stop() in ~cGZPersistDirectoryWatcher
            return std::tuple<bool, uint8_t, uint8_t, std::vector<Ev>>(r, runAfter, stopReqAfter, gEv);
        };
        auto a = run(0), b = run(1), c = run(2);
        if (a != b || a != c) ctx.Fail("Start mismatch");
    }

    // 4. Stop() and Shutdown(): not running, running+nullEvent, running+event+immediate clear, running+2 sleeps,
    // running+timeout (3000ms), plus target release in Shutdown.
    struct StopCase {
        uint8_t running;
        void *eventHandle;
        int clearAfter;
        bool withTarget;
        bool callShutdown;
    };
    static const StopCase kStopCases[] = {
        {0, nullptr, -1, false, false},
        {1, nullptr, 1, false, false},
        {1, reinterpret_cast<void *>(0x1234), 0, false, false},
        {1, reinterpret_cast<void *>(0x5678), 2, false, false},
        {1, reinterpret_cast<void *>(0x9abc), -1, false, false},
        {0, nullptr, -1, true, true},
        {1, reinterpret_cast<void *>(0xdef0), 1, true, true},
    };
    for (const auto &sc : kStopCases) {
        FakeTarget tgt;
        tgt.id = 99;
        auto run = [&](int mode) {
            tgt.refs = 10;
            gEv.clear();
            gFakeTicks = 10000;
            gSleepCount = 0;
            gClearRunningAfterSleeps = sc.clearAfter;
            cGZPersistDirectoryWatcher w;
            w.mState->mRunning = sc.running;
            w.mState->mStopEvent = sc.eventHandle;
            gRunningFlagPtr = &w.mState->mRunning;
            if (sc.withTarget) {
                w.mTarget = &tgt;
                tgt.refs++;
            }
            StateFakeScope fakes(w.mState);
            bool r = false;
            if (mode == 0) {
                WriteVptr(&w, ctx.image.At<void>(cGZPersistDirectoryWatcher::kVTable));
                r = sc.callShutdown ? origShutdown(&w) : origStop(&w);
                WriteVptr(&w, cGZPersistDirectoryWatcher::OwnVTable());
            } else if (mode == 1) {
                r = sc.callShutdown ? cGZPersistDirectoryWatcherAdapters::Shutdown(&w, nullptr)
                                    : cGZPersistDirectoryWatcherAdapters::Stop(&w, nullptr);
            } else {
                cIGZPersistDirectoryWatcher *iface = &w;
                r = sc.callShutdown ? iface->Shutdown() : iface->Stop();
            }
            uint8_t runAfter = w.mState->mRunning;
            uint8_t stopReqAfter = w.mState->mStopRequested;
            void *tgtAfter = w.mTarget;
            w.mState->mRunning = 0;
            w.mTarget = nullptr;
            gRunningFlagPtr = nullptr;
            return std::tuple<bool, uint8_t, uint8_t, void *, uint32_t, std::vector<Ev>>(r, runAfter, stopReqAfter,
                                                                                          tgtAfter, tgt.refs, gEv);
        };
        auto a = run(0), b = run(1), c = run(2);
        if (a != b || a != c) ctx.Fail("Stop/Shutdown mismatch (shutdown=%d clearAfter=%d)", sc.callShutdown, sc.clearAfter);
    }

    // 5. Destructor with mRunning == 1: must invoke Stop() under the lock on both sides before releasing mTarget.
    {
        using CreateFn = cGZPersistDirectoryWatcher *(__cdecl *)();
        using DtorFn = cGZPersistDirectoryWatcher *(__thiscall *)(void *, uint32_t);
        auto origCreate = ctx.Original<CreateFn>(0x9c15c0);
        auto origDtor = ctx.Original<DtorFn>(0x9c14b0);
        for (uint32_t flags : {0u, 1u}) {
            FakeTarget tgt;
            tgt.id = 77;
            auto run = [&](int mode) {
                tgt.refs = 10;
                gEv.clear();
                gFakeTicks = 20000;
                gSleepCount = 0;
                gClearRunningAfterSleeps = 1;
                auto *w = (mode == 0) ? origCreate() : cGZPersistDirectoryWatcherAdapters::Create();
                w->mState->mRunning = 1;
                w->mState->mStopEvent = reinterpret_cast<void *>(0x4321);
                gRunningFlagPtr = &w->mState->mRunning;
                w->mTarget = &tgt;
                tgt.refs++;
                if (mode == 0) {
                    auto *ret = origDtor(w, flags);
                    if (ret != w) ctx.Fail("orig dtor(running=1) returned wrong ptr");
                    if ((flags & 1u) == 0) ::operator delete(w, sizeof(cGZPersistDirectoryWatcher));
                } else if (mode == 1) {
                    auto *ret = cGZPersistDirectoryWatcherAdapters::DeletingDestruct(w, nullptr, flags);
                    if (ret != w) ctx.Fail("adapter dtor(running=1) returned wrong ptr");
                    if ((flags & 1u) == 0) ::operator delete(w, sizeof(cGZPersistDirectoryWatcher));
                } else {
                    if ((flags & 1u) != 0) {
                        delete w;
                    } else {
                        w->~cGZPersistDirectoryWatcher();
                        ::operator delete(w, sizeof(cGZPersistDirectoryWatcher));
                    }
                }
                gRunningFlagPtr = nullptr;
                return std::pair<uint32_t, std::vector<Ev>>(tgt.refs, gEv);
            };
            auto a = run(0), b = run(1), c = run(2);
            if (a != b || a != c) ctx.Fail("Destructor(running=1, flags=%u) mismatch", flags);
            if (a.second.size() < 3) ctx.Fail("Destructor(running=1) expected SetEvent + SleepEx + target Release");
        }
    }
}

// Narrowed: a failed message allocation is not run. The original then writes through a null message (ORIGINAL-BUG);
// ours posts nothing.
DIFF_TEST(cGZPersistDirectoryWatcher_PostChangeNotification, 0x9c16d0)
{
    InitFakes();
    MessageMemory memory;
    auto original = ctx.Original<uint32_t(__thiscall *)(void *)>(0x9c16d0);
    FakeServer server;
    FakeTarget target;
    target.id = 5;
    // Synthetic path literals: nothing opens them.
    for (const char *directory : {"", "C:\\Dir", "C:\\A directory name long enough for a heap block\\Downloads"}) {
        for (const bool hasServer : {true, false}) {
            for (const bool hasTarget : {true, false}) {
                auto run = [&](bool useOriginal) {
                    ServerScope scope(ctx, hasServer ? &server : nullptr);
                    gEv.clear();
                    gTexts.clear();
                    gMessageBlocks = 0;
                    target.refs = 10;
                    cGZPersistDirectoryWatcher watcher;
                    watcher.mDirectory.mString = directory;
                    watcher.mUserData = 0x8badf00d;
                    watcher.mTarget = hasTarget ? &target : nullptr;
                    {
                        StateFakeScope fakes(watcher.mState);
                        if (useOriginal) original(&watcher);
                        else cGZPersistDirectoryWatcherAdapters::PostChangeNotification(&watcher, nullptr);
                    }
                    watcher.mTarget = nullptr;
                    return std::tuple(gEv, gTexts, target.refs, watcher.mDirectory.mString, gMessageBlocks);
                };
                const auto theirs = run(true), ours = run(false);
                ++ctx.cases;
                if (theirs != ours) ctx.Fail("posts differ: '%s' server %d target %d", directory, hasServer, hasTarget);
                if (std::get<1>(theirs).size() != (hasServer ? 1u : 0u)) ctx.Fail("the original posted %zu messages", std::get<1>(theirs).size());
            }
        }
    }
}

DIFF_TEST(cGZPersistDirectoryWatcher_WatchThreadProc, 0x9c1a90)
{
    InitFakes();
    IatGuard findClose(ctx, 0xd9a100, reinterpret_cast<const void *>(&FakeFindClose));
    IatGuard findFirst(ctx, 0xd9a104, reinterpret_cast<const void *>(&FakeFindFirst));
    IatGuard findNext(ctx, 0xd9a108, reinterpret_cast<const void *>(&FakeFindNext));
    IatGuard closeHandle(ctx, 0xd9a17c, reinterpret_cast<const void *>(&FakeCloseHandle));
    IatGuard createEvent(ctx, 0xd9a244, reinterpret_cast<const void *>(&FakeCreateEvent));
    IatGuard wait(ctx, 0xd9a3d4, reinterpret_cast<const void *>(&FakeWait));
    auto original = ctx.Original<uint32_t(__stdcall *)(void *)>(0x9c1a90);
    MessageMemory memory;
    FakeServer server;
    ServerScope scope(ctx, &server);
    FakeTarget target;
    target.id = 6;

    // Synthetic path literals: every import that would open them is a fake.
    std::vector<WatchScript> scripts = {
        {"C:\\Dir", 0, 1, false, true, false, 0x100, 0x200, 1, 1, 0, 0},                // no filter
        {"", 0x10, 1, false, true, false, 0x100, 0x200, 1, 1, 0, 0},                    // no directory
        {"C:\\Dir", 0x10, 1, false, true, false, -1, 0x200, 1, 1, 0, 0},                // cannot be watched
        {"C:\\Dir", 0x10, 1, true, true, false, -1, 0x200, 1, 1, 0, 0},                 // the same, the event kept
        {"C:\\Dir", 0x10, 1, false, true, false, 0, 0x200, 1, 1, 0, 0},                 // a null change handle
        {"C:\\Dir", 0x10, 0, false, true, true, 0x100, 0x200, 1, 1, 0, 0},              // stopped before the wait
        {"C:\\Dir", 0x10, 0, true, true, true, 0x100, 0x200, 1, 1, 0, 0},
        {"C:\\Dir", 0x10, 0, false, true, false, 0x100, 0, 1, 1, 0, 0},                 // no event could be made
        {"C:\\Dir", 0x10, 0, true, false, false, 0x100, 0x200, 2, 1, 0, 0},             // the event exists
        {"C:\\Dir", 0x10, 0, false, true, false, 0x100, 0x200, 0, 1, 0, 0},             // the stop event at once
        {"C:\\Dir", 0x10, 0, false, true, false, 0x100, 0x200, 2, WAIT_FAILED, 0, 0},   // the wait fails
        {"C:\\Dir", 0x10, 2, false, true, false, 0x100, 0x200, 3, 1, 0, 0},             // once
        {"C:\\Dir", 0x10, 3, false, false, false, 0x100, 0x200, 3, 1, 0, 0},
        {"C:\\Dir", 0x10, 0, false, true, false, 0x100, 0x200, 5, 1, 1, 0},             // stopped during a wait
        {"C:\\Dir", 0x10, 0, false, true, false, 0x100, 0x200, 5, 1, 3, 0},
        {"C:\\Dir", 0x10, 1, false, true, false, 0x100, 0x200, 5, 1, 0, 1},             // cannot go on watching
        {"C:\\Dir", 0x10, 1, false, true, false, 0x100, 0x200, 5, 1, 0, 3},
    };
    for (uint32_t filter = 1; filter < 0x100; ++filter)
        scripts.push_back({"C:\\Filtered", filter, filter * 5, false, true, false, 0x100, 0x200, 1, 1, 0, 0});
    scripts.push_back({"C:\\Filtered", 0xffffff00, 0xfffffffc, false, true, false, 0x100, 0x200, 1, 1, 0, 0});

    for (size_t i = 0; i < scripts.size(); ++i) {
        const WatchScript &script = scripts[i];
        auto run = [&](bool useOriginal) {
            gEv.clear();
            gTexts.clear();
            gWaits = gNexts = 0;
            cGZPersistDirectoryWatcher watcher;
            cGZPersistDirectoryWatcher::WatcherState &state = *watcher.mState;
            gWatch = &script;
            gWatchState = &state;
            watcher.mDirectory.mString = script.directory;
            watcher.mNotifyFilter = script.notifyFilter;
            watcher.mWatchFlags = script.watchFlags;
            watcher.mUserData = 0x1234;
            watcher.mTarget = script.hasTarget ? &target : nullptr;
            state.mRunning = 1;
            state.mStopRequested = script.stopFirst;
            state.mStopEvent = script.hasEvent ? reinterpret_cast<void *>(0x300) : nullptr;
            uint32_t result;
            {
                StateFakeScope fakes(&state);
                if (useOriginal) {
                    WriteVptr(&watcher, ctx.image.At<void>(cGZPersistDirectoryWatcher::kVTable));
                    result = original(&watcher);
                    WriteVptr(&watcher, cGZPersistDirectoryWatcher::OwnVTable());
                } else {
                    result = cGZPersistDirectoryWatcher::WatchThreadProc(&watcher);
                }
            }
            const auto after = std::tuple(result, state.mRunning.load(), state.mStopRequested.load(), Word(state.mChangeHandle),
                                          Word(state.mStopEvent), gEv, gTexts);
            state.mRunning = 0;
            state.mChangeHandle = nullptr;
            state.mStopEvent = nullptr;
            watcher.mTarget = nullptr;
            return after;
        };
        const auto theirs = run(true), ours = run(false);
        ++ctx.cases;
        if (theirs != ours) ctx.Fail("script %zu: result %x, original %x (%zu events, original %zu)", i, std::get<0>(ours), std::get<0>(theirs), std::get<5>(ours).size(), std::get<5>(theirs).size());
    }
}
