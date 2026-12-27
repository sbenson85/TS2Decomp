#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#define _WINSOCK_DEPRECATED_NO_WARNINGS // gethostbyname, as the original
#include <winsock2.h>
#include <windows.h>

#include "rz/cRZNameLookup.h"

#include "game/import_slots.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZHTTPClient.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZThread.h"

#include <algorithm>
#include <ctime>
#include <iterator>
#include <new>

namespace {

constexpr IatSlot kIatGetHostByName = &ts2_rva_d9a6a8;
constexpr uint32_t kDefaultLifetime = 1800;

std::list<RZNameLookupEntry> &PendingLookupQueue() { return ts2_rva_10f4ff0; } // 0x10f4ff0
cRZCriticalSection &PendingLookupLock() { return ts2_rva_10f4ff8; }            // 0x10f4ff8
auto &LookupThreads() { return ts2_rva_10f4fd0; }
auto &ThreadSuspended() { return ts2_rva_10f4fdc; }
auto &ThreadStops() { return ts2_rva_10f4fe0; }
uint32_t &LastRequestId() { return ts2_rva_10f4fe4; }
RZAddressCache &AddressCache() { return ts2_rva_10f4fe8; }

struct LookupLock {
    LookupLock() { PendingLookupLock().cRZCriticalSection::Lock(); }
    ~LookupLock() { PendingLookupLock().cRZCriticalSection::Unlock(); }
    LookupLock(const LookupLock &) = delete;
    LookupLock &operator=(const LookupLock &) = delete;
};

uint32_t Now() { return static_cast<uint32_t>(_time64(nullptr)); }

uint32_t NextRequestId()
{
    const LookupLock lock;
    return ++LastRequestId();
}

// Asks the system; it may take its time. False when it knows no such host.
bool ResolveHost(const cRZString &name, uint32_t *address)
{
    const hostent *found = ImportSlot<decltype(&gethostbyname), kIatGetHostByName>()(name.ToChar());
    if (found == nullptr) return false;
    *address = *reinterpret_cast<const uint32_t *>(found->h_addr_list[0]);
    return true;
}

void AnswerRequest(RZNameLookupEntry &request, void *threadData)
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(cRZNameLookup::kMessageAnswer);
    // ORIGINAL-BUG: 0x999678 a pointer to memory the thread has freed; the request's number was probably meant.
    message->SetVoid1(threadData);
    uint32_t address = 0;
    if (ResolveHost(request.mName, &address)) cRZNameLookup::CacheAddress(&request.mName, address, 0);
    message->SetData2(address);
    message->SetVoid3(&request.mName);
    request.mCallback->DoMessage(message.Get());
    request.mOwner->Release();
    request.mCallback->Release();
}

} // namespace

cRZNameLookup::cRZNameLookup()
    : mInitialized(false), mRefCount(0), mUnused0C(0), mUnused10(10), mUnused14(1800)
{
}

cRZNameLookup::~cRZNameLookup()
{
    cRZNameLookup::Shutdown();
}

bool cRZNameLookup::Init()
{
    if (!mInitialized) {
        mInitialized = true;
    }
    return true;
}

bool cRZNameLookup::Shutdown()
{
    if (mInitialized) {
        CancelRequests(&mPendingRequests);
        mPendingRequests.clear();
        mInitialized = false;
    }
    return true;
}

uint32_t cRZNameLookup::AddRef()
{
    return ++mRefCount;
}

uint32_t cRZNameLookup::Release()
{
    if (mRefCount > 1) {
        return --mRefCount;
    }
    delete this;
    return 0;
}

uint32_t cRZNameLookup::Lookup(const char *name, uint32_t *requestId, cIGZMessageTarget2 *target, uint32_t *address)
{
    const cRZString text(name);
    return Lookup(&text, requestId, target, address);
}

uint32_t cRZNameLookup::Lookup(const cRZString *name, uint32_t *requestId, cIGZMessageTarget2 *target, uint32_t *address)
{
    uint32_t unusedId, unusedAddress;
    if (requestId == nullptr) requestId = &unusedId;
    if (address == nullptr) address = &unusedAddress;

    if (cRZNetAddress::IsAddress(name->ToChar())) {
        *address = cRZNetAddress::ParseAddress(name->ToChar());
        *requestId = NextRequestId();
        return *address != 0 ? kFound : kNotFound;
    }
    {
        const LookupLock lock;
        RZCachedAddress cached;
        if (FindCachedAddress(name, &cached)) {
            *address = cached.mAddress;
            *requestId = NextRequestId();
            return kFound;
        }
    }
    if (target != nullptr) {
        const LookupLock lock;
        *requestId = NextRequestId();
        // ORIGINAL-BUG: 0x999103 the number is not added to mPendingRequests, so Shutdown cancels nothing.
        RZNameLookupEntry request;
        request.mOwner = this;
        request.mRequestId = *requestId;
        request.mName.mString = name->mString;
        request.mCallback = target;
        AddRef();
        target->AddRef();
        PendingLookupQueue().push_back(request);
        WakeThread();
        return kPending;
    }
    if (!ResolveHost(*name, address)) {
        *address = 0;
        return kNotFound;
    }
    *requestId = NextRequestId();
    cRZString key(*name);
    CacheAddress(&key, *address, 0);
    return kFound;
}

bool __cdecl cRZNameLookup::CacheAddress(cRZString *name, uint32_t address, uint32_t lifetime)
{
    rzstring::LowerCase(*name);
    const LookupLock lock;
    AddressCache()[*name] = {address, lifetime != 0 ? lifetime : kDefaultLifetime, Now()};
    return true;
}

bool __cdecl cRZNameLookup::FindCachedAddress(const cRZString *name, RZCachedAddress *out)
{
    cRZString key(*name);
    rzstring::LowerCase(key);
    RZAddressCache &cache = AddressCache();
    const auto found = cache.find(key);
    if (found == cache.end()) return false;
    const RZCachedAddress &cached = found->second;
    if (cached.mStored + cached.mLifetime <= Now()) {
        cache.erase(found);
        return false;
    }
    *out = cached;
    return true;
}

void __cdecl cRZNameLookup::WakeThread()
{
    auto &threads = LookupThreads();
    for (uint32_t i = 0; i < kMaxThreads; ++i) {
        if (threads[i] != nullptr && ThreadSuspended()[i]) {
            ThreadSuspended()[i] = false;
            threads[i]->Resume();
            return;
        }
    }
    cRZThread **const free = std::find(std::begin(threads), std::end(threads), nullptr);
    if (free == std::end(threads)) return;
    *free = new cRZThread;
    (*free)->StartRoutine(&RunThread, new uint32_t(static_cast<uint32_t>(free - threads)));
}

uint32_t __stdcall cRZNameLookup::RunThread(void *data)
{
    auto *number = static_cast<uint32_t *>(data);
    const uint32_t index = *number;
    delete number;
    auto &threads = LookupThreads();
    auto &queue = PendingLookupQueue();
    cRZCriticalSection &lock = PendingLookupLock();

    lock.cRZCriticalSection::Lock();
    while (!ThreadStops()[index]) {
        if (queue.empty()) {
            // The last thread waits for more; the others end.
            if (std::count(std::begin(threads), std::end(threads), nullptr) < static_cast<ptrdiff_t>(kMaxThreads) - 1) break;
            // ORIGINAL-BUG: 0x999678 a WakeThread between the unlocking and the suspending is lost: the thread sleeps on.
            ThreadSuspended()[index] = true;
            lock.cRZCriticalSection::Unlock();
            cRZThread::SuspendCurrent();
            ThreadSuspended()[index] = false;
        } else {
            RZNameLookupEntry request = queue.front();
            queue.pop_front();
            lock.cRZCriticalSection::Unlock();
            if (request.mCallback != nullptr) AnswerRequest(request, data);
        }
        lock.cRZCriticalSection::Lock();
    }
    delete threads[index];
    threads[index] = nullptr;
    lock.cRZCriticalSection::Unlock();
    return 0;
}

bool __cdecl cRZNameLookup::CancelRequest(uint32_t requestId)
{
    cIGZUnknown *callback = nullptr;
    cRZNameLookup *owner = nullptr;
    auto &lock = PendingLookupLock();
    auto &queue = PendingLookupQueue();

    lock.cRZCriticalSection::Lock();
    for (auto it = queue.begin(); it != queue.end(); ++it) {
        if (it->mRequestId == requestId) {
            callback = it->mCallback;
            owner = it->mOwner;
            queue.erase(it);
            break;
        }
    }
    lock.cRZCriticalSection::Unlock();

    if (callback != nullptr) {
        callback->Release();
    }
    if (owner != nullptr) {
        owner->Release();
    }
    return callback != nullptr;
}

uint32_t __cdecl cRZNameLookup::CancelRequests(std::set<uint32_t> *requestIds)
{
    auto &lock = PendingLookupLock();
    lock.cRZCriticalSection::Lock();
    uint32_t cancelled = 0;
    for (uint32_t id : *requestIds) {
        if (CancelRequest(id)) {
            ++cancelled;
        }
    }
    lock.cRZCriticalSection::Unlock();
    return cancelled;
}

cRZNameLookup *__fastcall cRZNameLookupAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cRZNameLookup();
}

void __fastcall cRZNameLookupAdapters::Destruct(cRZNameLookup *self, void *)
{
    self->cRZNameLookup::~cRZNameLookup();
}

cRZNameLookup *__fastcall cRZNameLookupAdapters::DeletingDestructor(cRZNameLookup *self, void *, uint32_t flags)
{
    self->cRZNameLookup::~cRZNameLookup();
    if ((flags & 1u) != 0) {
        ::operator delete(self, sizeof(cRZNameLookup));
    }
    return self;
}

bool __fastcall cRZNameLookupAdapters::Shutdown(cRZNameLookup *self, void *)
{
    return self->cRZNameLookup::Shutdown();
}
