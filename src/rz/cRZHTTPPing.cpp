// cRZHTTPPing's work: a connection made and closed again, timed. The class itself is in rz/cRZHTTPClient.cpp.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN // winspool.h would rename SetPort
#define _WINSOCK_DEPRECATED_NO_WARNINGS // inet_addr and gethostbyname, as the original
#include <winsock2.h>
#include <windows.h>

#include "rz/cRZHTTPClient.h"

#include "game/import_slots.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZStopwatch.h"

#include <cstdlib>

namespace {

// The import slots the original calls through.
constexpr IatSlot kIatConnect = &ts2_rva_d9a664, kIatBind = &ts2_rva_d9a694, kIatWSAGetLastError = &ts2_rva_d9a6a0;
constexpr IatSlot kIatGetHostByName = &ts2_rva_d9a6a8, kIatSocket = &ts2_rva_d9a6ac, kIatCloseSocket = &ts2_rva_d9a6b0;
constexpr IatSlot kIatInetAddr = &ts2_rva_d9a6b4;

constexpr int32_t kStopwatchMilliseconds = 4; // cRZStopwatch's mode

uint32_t ParseAddress(const char *text) { return ImportSlot<decltype(&inet_addr), kIatInetAddr>()(text); }

const sockaddr *SocketAddress(const cRZNetAddress *address) { return reinterpret_cast<const sockaddr *>(address); }

// The Winsock error of a call that failed is fetched, as the original's socket class does, and nothing looks at it.
bool Succeeded(int result)
{
    if (result == 0) return true;
    ImportSlot<decltype(&WSAGetLastError), kIatWSAGetLastError>()();
    return false;
}

} // namespace

cRZHTTPPing::Job::Job() {}

bool cRZHTTPPing::Ping(const cRZString *host, uint32_t *id, cIGZMessageTarget2 *target, uint32_t *elapsed)
{
    const uint32_t number = ++ts2_rva_10f4fc8;
    if (id != nullptr) *id = number;
    if (target != nullptr) {
        target->AddRef();
        StartPing(host, elapsed, target, number);
        return true;
    }
    uint32_t unused;
    return PingHost(host, elapsed != nullptr ? elapsed : &unused);
}

void cRZHTTPPing::StartPing(const cRZString *host, uint32_t *elapsed, cIGZMessageTarget2 *target, uint32_t id)
{
    cRZThread thread;
    Job *job = new Job;
    job->mPing = this;
    job->mId = id;
    job->mElapsed = elapsed;
    job->mTarget = target;
    job->mAddress.mHostName.mString = host->mString;
    thread.StartRoutine(&RunJob, job);
}

uint32_t __stdcall cRZHTTPPing::RunJob(void *data)
{
    Job *job = static_cast<Job *>(data);
    cRZHTTPPing ping;
    ping.AddRef();
    uint32_t unused;
    if (job->mElapsed == nullptr) job->mElapsed = &unused;
    const bool connected = job->mAddress.mHostName.mString.empty()
                               ? ping.PingAddress(&job->mAddress, job->mElapsed)
                               : ping.PingHost(&job->mAddress.mHostName, job->mElapsed);
    if (job->mTarget != nullptr) {
        const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
        message->SetType(kMessageDone);
        message->SetVoid1(job->mPing);
        message->SetData2(connected);
        message->SetVoid3(job);
        job->mTarget->DoMessage(message.Get());
        job->mTarget->Release();
    }
    delete job;
    return 0;
}

bool cRZHTTPPing::PingHost(const cRZString *host, uint32_t *elapsed)
{
    std::string name = host->mString;
    cRZNetAddress address(0, 0);
    if (ParseAddress(name.c_str()) != INADDR_NONE) {
        // ORIGINAL-BUG: 0x992785 the port stays 0 for an address in numbers, so nothing can answer there.
        address.SetAddress(ParseAddress(name.c_str()));
    } else {
        uint16_t port = kDefaultPort;
        const size_t colon = name.rfind(':');
        if (colon != std::string::npos) {
            port = static_cast<uint16_t>(std::atoi(name.c_str() + colon + 1));
            name.erase(colon);
        }
        const hostent *found = ImportSlot<decltype(&gethostbyname), kIatGetHostByName>()(name.c_str());
        if (found == nullptr) return false;
        address.SetAddress(*reinterpret_cast<const uint32_t *>(found->h_addr_list[0]));
        address.SetPort(static_cast<uint16_t>(port << 8 | port >> 8)); // network order
    }
    return PingAddress(&address, elapsed);
}

bool cRZHTTPPing::PingAddress(const cRZNetAddress *address, uint32_t *elapsed)
{
    cRZStopwatch stopwatch;
    stopwatch.Construct(kStopwatchMilliseconds);
    const SOCKET handle = ImportSlot<decltype(&socket), kIatSocket>()(AF_INET, SOCK_STREAM, 0);
    if (handle == INVALID_SOCKET) Succeeded(SOCKET_ERROR);
    const cRZNetAddress anyAddress(0, 0);
    Succeeded(ImportSlot<decltype(&bind), kIatBind>()(handle, SocketAddress(&anyAddress), sizeof(sockaddr)));

    stopwatch.Start();
    if (!Succeeded(ImportSlot<decltype(&connect), kIatConnect>()(handle, SocketAddress(address), sizeof(sockaddr)))) {
        // ORIGINAL-BUG: 0x9926e8 the socket is not closed.
        *elapsed = kNoAnswer;
        return false;
    }
    *elapsed = stopwatch.Elapsed();
    Succeeded(ImportSlot<decltype(&closesocket), kIatCloseSocket>()(handle));
    return true;
}

cRZHTTPPing::Job *__fastcall cRZHTTPPingAdapters::ConstructJob(Job *self) { return ::new (self) Job; }

cRZHTTPPing::Job *__fastcall cRZHTTPPingAdapters::DeletingDestructorJob(Job *self, void *, uint32_t flags)
{
    self->Job::~Job();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(Job));
    return self;
}
