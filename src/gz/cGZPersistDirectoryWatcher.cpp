#include "gz/cGZPersistDirectoryWatcher.h"

#include "game/import_slots.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessageTarget2.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZStopwatch.h"

#include <windows.h>

namespace {

constexpr IatSlot kIatFindCloseChangeNotification = &ts2_rva_d9a100;
constexpr IatSlot kIatFindFirstChangeNotificationA = &ts2_rva_d9a104;
constexpr IatSlot kIatFindNextChangeNotification = &ts2_rva_d9a108;
constexpr IatSlot kIatSetEvent = &ts2_rva_d9a10c;
constexpr IatSlot kIatCloseHandle = &ts2_rva_d9a17c;
constexpr IatSlot kIatCreateEventA = &ts2_rva_d9a244;
constexpr IatSlot kIatWaitForMultipleObjects = &ts2_rva_d9a3d4;
constexpr uint32_t kStopTimeoutMs = 3000;
constexpr uint32_t kStopPollSleepUs = 100000;

// The Win32 change filter for a watcher's notify filter.
uint32_t Win32ChangeFilter(uint32_t notifyFilter)
{
    constexpr uint32_t kSameBits = FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME |
                                   FILE_NOTIFY_CHANGE_ATTRIBUTES | FILE_NOTIFY_CHANGE_SIZE |
                                   FILE_NOTIFY_CHANGE_LAST_WRITE;
    uint32_t filter = notifyFilter & kSameBits;
    if ((notifyFilter & cGZPersistDirectoryWatcher::kNotifySecurity) != 0) filter |= FILE_NOTIFY_CHANGE_SECURITY;
    return filter;
}

// Waits for a change (true) or the stop event (false, as for a failed wait).
bool WaitForChange(const cGZPersistDirectoryWatcher::WatcherState &state)
{
    const HANDLE handles[] = {state.mChangeHandle, state.mStopEvent};
    return ImportSlot<decltype(&::WaitForMultipleObjects), kIatWaitForMultipleObjects>()(2, handles, FALSE,
                                                                                         INFINITE) == WAIT_OBJECT_0;
}

} // namespace

cGZPersistDirectoryWatcher *__cdecl cGZPersistDirectoryWatcher::Create()
{
    return new cGZPersistDirectoryWatcher();
}

cGZPersistDirectoryWatcher::cGZPersistDirectoryWatcher()
{
    mState = new WatcherState();
}

cGZPersistDirectoryWatcher::~cGZPersistDirectoryWatcher()
{
    if (mState != nullptr) {
        mState->mLock.Lock();
        if (mState->mRunning) Stop();
        mState->mLock.Unlock();
    }
    if (mTarget != nullptr) {
        cIGZMessageTarget2 *old = mTarget;
        mTarget = nullptr;
        old->Release();
    }
    delete mState;
    mState = nullptr;
}

bool cGZPersistDirectoryWatcher::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (ppvObj != nullptr && (riid == kIidUnknown || riid == kIID)) {
        *ppvObj = this;
        AddRef();
        return true;
    }
    return false;
}

uint32_t cGZPersistDirectoryWatcher::Release()
{
    const uint32_t next = --mRefCount;
    if (next == 0) {
        delete this;
        return 0;
    }
    return next;
}

bool cGZPersistDirectoryWatcher::Shutdown()
{
    mState->mLock.Lock();
    if (mState->mRunning) Stop();
    mState->mLock.Unlock();
    if (mTarget != nullptr) {
        cIGZMessageTarget2 *old = mTarget;
        mTarget = nullptr;
        old->Release();
    }
    return true;
}

bool cGZPersistDirectoryWatcher::Start()
{
    bool started = false;
    mState->mLock.Lock();
    if (!mState->mRunning && mNotifyFilter != 0 && !mDirectory.mString.empty()) {
        mState->mStopRequested = false;
        mState->mRunning = true;
        mState->mThread.SetName("cGZPersistDirectoryWatcher");
        if (mState->mThread.StartRoutine(&WatchThreadProc, this) != 0) {
            started = true;
        } else {
            mState->mRunning = false;
        }
    }
    mState->mLock.Unlock();
    return started;
}

// Original 0x9c19f0 also invokes folded no-op 0x140fe0; omitted here as it has no observable effect.
bool cGZPersistDirectoryWatcher::Stop()
{
    mState->mLock.Lock();
    if (!mState->mRunning) {
        mState->mLock.Unlock();
        return false;
    }
    void *stopEvent = mState->mStopEvent;
    mState->mStopRequested = true;
    mState->mLock.Unlock();
    // ORIGINAL-BUG (0x9c19f0): the thread may have closed the event by now, since it closes it without the lock.
    if (stopEvent != nullptr) {
        ImportSlot<int(__stdcall *)(void *), kIatSetEvent>()(stopEvent);
    }
    cRZStopwatch watch(4);
    watch.Start();
    while (mState->mRunning && watch.Elapsed() < kStopTimeoutMs) {
        cRZThread::SleepMicroseconds(kStopPollSleepUs);
    }
    return true;
}

void cGZPersistDirectoryWatcher::SetTarget(cIGZMessageTarget2 *target)
{
    cIGZMessageTarget2 *old = mTarget;
    if (target == old) return;
    if (target != nullptr) target->AddRef();
    mTarget = target;
    if (old != nullptr) old->Release();
}

void cGZPersistDirectoryWatcher::SetDirectory(cIGZString *directory, uint32_t filter, uint32_t subtree)
{
    mState->mLock.Lock();
    if (!mState->mRunning) {
        mDirectory.Copy(*directory);
        mNotifyFilter = filter;
        mWatchFlags = subtree;
    }
    mState->mLock.Unlock();
}

bool cGZPersistDirectoryWatcher::IsRunning()
{
    return mState->mRunning;
}

bool cGZPersistDirectoryWatcher::GetDirectory(cIGZString *out)
{
    out->Copy(*mDirectory.AsInterface());
    return false; // even though the directory was copied, as in the original
}

uint32_t __stdcall cGZPersistDirectoryWatcher::WatchThreadProc(void *data)
{
    auto *const watcher = static_cast<cGZPersistDirectoryWatcher *>(data);
    WatcherState &state = *watcher->mState;
    const uint32_t watchFlags = watcher->GetWatchFlags();
    const bool watchOnce = (watchFlags & kWatchOnce) != 0;
    const uint32_t notifyFilter = watcher->GetNotifyFilter();
    cRZString directory;
    watcher->GetDirectory(&directory);

    uint32_t result = kThreadFailed;
    if (notifyFilter != 0 && !directory.mString.empty()) {
        state.mChangeHandle =
            ImportSlot<decltype(&::FindFirstChangeNotificationA), kIatFindFirstChangeNotificationA>()(
                directory.ToChar(), watchFlags & kWatchSubdirectories, Win32ChangeFilter(notifyFilter));
        if (state.mChangeHandle != INVALID_HANDLE_VALUE) {
            // ORIGINAL-BUG (0x9c1a90): a Stop between this test and the event's creation finds no event to set, and the
            // thread waits for a change.
            if (!state.mStopRequested) {
                if (state.mStopEvent == nullptr) {
                    state.mStopEvent = ImportSlot<decltype(&::CreateEventA), kIatCreateEventA>()(nullptr, TRUE,
                                                                                                 FALSE, nullptr);
                }
                while (WaitForChange(state)) {
                    watcher->PostChangeNotification();
                    if (watchOnce || state.mStopRequested) break;
                    if (!ImportSlot<decltype(&::FindNextChangeNotification), kIatFindNextChangeNotification>()(
                            state.mChangeHandle)) {
                        break;
                    }
                }
            }
            if (state.mChangeHandle != nullptr) {
                ImportSlot<decltype(&::FindCloseChangeNotification), kIatFindCloseChangeNotification>()(
                    state.mChangeHandle);
                state.mChangeHandle = nullptr;
            }
            if (state.mStopEvent != nullptr) {
                ImportSlot<decltype(&::CloseHandle), kIatCloseHandle>()(state.mStopEvent);
                state.mStopEvent = nullptr;
            }
            result = 0;
        }
    }
    state.mRunning = false;
    return result;
}

void cGZPersistDirectoryWatcher::PostChangeNotification()
{
    mState->mLock.Lock();
    if (auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())) {
        // ORIGINAL-BUG (0x9c16d0): the original uses the message unchecked when its allocation fails.
        if (auto *const message = new cRZMessage2Standard()) {
            message->AddRef();
            message->SetType(kChangedMessage);
            message->SetData1(mUserData);
            message->SetString(new cRZString(mDirectory));
            if (mTarget != nullptr) {
                server->GeneralMessagePostToTarget(message, mTarget);
            } else {
                server->MessagePost(message, false);
            }
            message->Release();
        }
    }
    mState->mLock.Unlock();
}

cGZPersistDirectoryWatcher *__cdecl cGZPersistDirectoryWatcherAdapters::Create()
{
    return cGZPersistDirectoryWatcher::Create();
}

cGZPersistDirectoryWatcher *__fastcall cGZPersistDirectoryWatcherAdapters::DeletingDestruct(
    cGZPersistDirectoryWatcher *self, void *, uint32_t flags)
{
    self->cGZPersistDirectoryWatcher::~cGZPersistDirectoryWatcher();
    if ((flags & 1u) != 0) ::operator delete(self, sizeof(cGZPersistDirectoryWatcher));
    return self;
}

bool __fastcall cGZPersistDirectoryWatcherAdapters::QueryInterface(cGZPersistDirectoryWatcher *self, void *,
                                                                   uint32_t riid, void **ppvObj)
{
    return self->cGZPersistDirectoryWatcher::QueryInterface(riid, ppvObj);
}

bool __fastcall cGZPersistDirectoryWatcherAdapters::Shutdown(cGZPersistDirectoryWatcher *self, void *)
{
    return self->cGZPersistDirectoryWatcher::Shutdown();
}

bool __fastcall cGZPersistDirectoryWatcherAdapters::Start(cGZPersistDirectoryWatcher *self, void *)
{
    return self->cGZPersistDirectoryWatcher::Start();
}

bool __fastcall cGZPersistDirectoryWatcherAdapters::Stop(cGZPersistDirectoryWatcher *self, void *)
{
    return self->cGZPersistDirectoryWatcher::Stop();
}

void __fastcall cGZPersistDirectoryWatcherAdapters::SetTarget(cGZPersistDirectoryWatcher *self, void *,
                                                              cIGZMessageTarget2 *target)
{
    self->cGZPersistDirectoryWatcher::SetTarget(target);
}

void __fastcall cGZPersistDirectoryWatcherAdapters::SetDirectory(cGZPersistDirectoryWatcher *self, void *,
                                                                 cIGZString *directory, uint32_t filter,
                                                                 uint32_t subtree)
{
    self->cGZPersistDirectoryWatcher::SetDirectory(directory, filter, subtree);
}

bool __fastcall cGZPersistDirectoryWatcherAdapters::IsRunning(cGZPersistDirectoryWatcher *self, void *)
{
    return self->cGZPersistDirectoryWatcher::IsRunning();
}

bool __fastcall cGZPersistDirectoryWatcherAdapters::GetDirectory(cGZPersistDirectoryWatcher *self, void *,
                                                                 cIGZString *out)
{
    return self->cGZPersistDirectoryWatcher::GetDirectory(out);
}

void __fastcall cGZPersistDirectoryWatcherAdapters::PostChangeNotification(cGZPersistDirectoryWatcher *self, void *)
{
    self->PostChangeNotification();
}
