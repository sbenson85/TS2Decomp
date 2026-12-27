#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

#include "gz/cIGZPersistDirectoryWatcher.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZString.h"
#include "rz/cRZThread.h"

// cGZPersistDirectoryWatcher (COM class 0xe953da68, interface 0xe953da64; vtable 0xe61184, 15 slots).
// Watches a filesystem directory on a background cRZThread and notifies a cIGZMessageTarget2 on change.
// RVAs are 1.18.0.187.
class cGZPersistDirectoryWatcher : public cIGZPersistDirectoryWatcher {
public:
    static constexpr uint32_t kVTable = 0xe61184;
    static constexpr uint32_t kIidUnknown = 0x00000001;
    static const void *OwnVTable();

    static constexpr uint32_t kWatchSubdirectories = 1; // mWatchFlags
    static constexpr uint32_t kWatchOnce = 2;
    // mNotifyFilter: the first five bits are Win32's FILE_NOTIFY_CHANGE_ flags of the same value.
    static constexpr uint32_t kNotifySecurity = 0x20;         // FILE_NOTIFY_CHANGE_SECURITY (0x100)
    static constexpr uint32_t kChangedMessage = 0x6ae76406;   // data 1: the user data; the string: the directory
    static constexpr uint32_t kThreadFailed = 0xffffffff;

    // Shared by the watcher's callers and its thread. The atomic fields are read or written outside mLock.
    struct WatcherState {
        std::atomic<bool> mRunning = false;          // +0x00
        std::atomic<void *> mChangeHandle = nullptr; // +0x04
        std::atomic<void *> mStopEvent = nullptr;    // +0x08: made and closed by the thread, set by Stop
        cRZThread mThread;                           // +0x0c
        std::atomic<bool> mStopRequested = false;    // +0x14
        cRZCriticalSection mLock;                    // +0x18
    };

    static cGZPersistDirectoryWatcher *__cdecl Create(); // COM factory 0x9c15c0

    cGZPersistDirectoryWatcher();
    virtual ~cGZPersistDirectoryWatcher(); // slot 14, 0x9c14b0

    bool QueryInterface(uint32_t riid, void **ppvObj) override;                        // slot 0, 0x9c16a0
    uint32_t AddRef() override { return ++mRefCount; }                                 // slot 1, folded 0x148fb0
    uint32_t Release() override;                                                       // slot 2, folded 0x151920
    uint32_t GetWatchFlags() override { return mWatchFlags; }                          // slot 3, folded 0x147770
    bool Init() override { return true; }                                              // slot 4, folded 0x144910
    bool Shutdown() override;                                                          // slot 5, 0x9c1930
    bool Start() override;                                                             // slot 6, 0x9c1970
    bool Stop() override;                                                              // slot 7, 0x9c19f0
    void SetTarget(cIGZMessageTarget2 *target) override;                               // slot 8, 0x9c1900
    void SetUserData(uint32_t data) override { mUserData = data; }                     // slot 9, folded 0x3bdc80
    void SetDirectory(cIGZString *directory, uint32_t filter, uint32_t subtree) override;// slot 10, 0x9c18b0
    bool IsRunning() override;                                                         // slot 11, 0x9c1690
    bool GetDirectory(cIGZString *out) override;                                       // slot 12, 0x9c15a0
    uint32_t GetNotifyFilter() override { return mNotifyFilter; }                      // slot 13, folded 0x15f390

    // 0x9c1a90: the thread Start runs, with the watcher as its argument. Posts a message for each change under the
    // directory until Stop asks for the end, or after the first with kWatchOnce. Returns kThreadFailed when there is
    // nothing to watch or the directory cannot be watched, 0 otherwise.
    static uint32_t __stdcall WatchThreadProc(void *watcher);
    // 0x9c16d0: tells the target that the directory changed, or every target registered for the message when there is none.
    void PostChangeNotification();

    uint32_t mRefCount = 0;                 // +0x04
    cRZString mDirectory;                   // +0x08 (0x20 bytes)
    uint32_t mNotifyFilter = 0;             // +0x28
    uint32_t mWatchFlags = 0;               // +0x2c
    cIGZMessageTarget2 *mTarget = nullptr;  // +0x30
    uint32_t mUserData = 0;                 // +0x34
    WatcherState *mState = nullptr;         // +0x38
};

static_assert(sizeof(std::atomic<bool>) == 1 && sizeof(std::atomic<void *>) == 4, "WatcherState: plain-sized atomics");
static_assert(offsetof(cGZPersistDirectoryWatcher::WatcherState, mRunning) == 0x00, "WatcherState: mRunning");
static_assert(offsetof(cGZPersistDirectoryWatcher::WatcherState, mChangeHandle) == 0x04, "WatcherState: mChangeHandle");
static_assert(offsetof(cGZPersistDirectoryWatcher::WatcherState, mStopEvent) == 0x08, "WatcherState: mStopEvent");
static_assert(offsetof(cGZPersistDirectoryWatcher::WatcherState, mThread) == 0x0c, "WatcherState: mThread");
static_assert(offsetof(cGZPersistDirectoryWatcher::WatcherState, mStopRequested) == 0x14, "WatcherState: mStopRequested");
static_assert(offsetof(cGZPersistDirectoryWatcher::WatcherState, mLock) == 0x18, "WatcherState: mLock");
static_assert(sizeof(cGZPersistDirectoryWatcher::WatcherState) == 0x20, "WatcherState: size 0x20");

static_assert(offsetof(cGZPersistDirectoryWatcher, mRefCount) == 0x04, "cGZPersistDirectoryWatcher: mRefCount");
static_assert(offsetof(cGZPersistDirectoryWatcher, mDirectory) == 0x08, "cGZPersistDirectoryWatcher: mDirectory");
static_assert(offsetof(cGZPersistDirectoryWatcher, mNotifyFilter) == 0x28, "cGZPersistDirectoryWatcher: mNotifyFilter");
static_assert(offsetof(cGZPersistDirectoryWatcher, mWatchFlags) == 0x2c, "cGZPersistDirectoryWatcher: mWatchFlags");
static_assert(offsetof(cGZPersistDirectoryWatcher, mTarget) == 0x30, "cGZPersistDirectoryWatcher: mTarget");
static_assert(offsetof(cGZPersistDirectoryWatcher, mUserData) == 0x34, "cGZPersistDirectoryWatcher: mUserData");
static_assert(offsetof(cGZPersistDirectoryWatcher, mState) == 0x38, "cGZPersistDirectoryWatcher: mState");
static_assert(sizeof(cGZPersistDirectoryWatcher) == 0x3c, "cGZPersistDirectoryWatcher: size 0x3c");

extern "C" const uint8_t ts2_cGZPersistDirectoryWatcher_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZPersistDirectoryWatcher_vftable=??_7cGZPersistDirectoryWatcher@@6B@")
inline const void *cGZPersistDirectoryWatcher::OwnVTable() { return &ts2_cGZPersistDirectoryWatcher_vftable; }

struct cGZPersistDirectoryWatcherAdapters {
    static cGZPersistDirectoryWatcher *__cdecl Create();
    static cGZPersistDirectoryWatcher *__fastcall DeletingDestruct(cGZPersistDirectoryWatcher *self, void *,
                                                                   uint32_t flags);
    static bool __fastcall QueryInterface(cGZPersistDirectoryWatcher *self, void *, uint32_t riid, void **ppvObj);
    static bool __fastcall Shutdown(cGZPersistDirectoryWatcher *self, void *);
    static bool __fastcall Start(cGZPersistDirectoryWatcher *self, void *);
    static bool __fastcall Stop(cGZPersistDirectoryWatcher *self, void *);
    static void __fastcall SetTarget(cGZPersistDirectoryWatcher *self, void *, cIGZMessageTarget2 *target);
    static void __fastcall SetDirectory(cGZPersistDirectoryWatcher *self, void *, cIGZString *directory,
                                        uint32_t filter, uint32_t subtree);
    static bool __fastcall IsRunning(cGZPersistDirectoryWatcher *self, void *);
    static bool __fastcall GetDirectory(cGZPersistDirectoryWatcher *self, void *, cIGZString *out);
    static void __fastcall PostChangeNotification(cGZPersistDirectoryWatcher *self, void *);
};
