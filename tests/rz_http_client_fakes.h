#pragma once
// A cRZHTTPClient of either side, for the tests of its requests (gz_www_system_client.cpp) and of its worker thread
// (rz_http_worker.cpp). No thread starts (NoThreads), and nothing is reported to the log service.
#include "gz_www_system_fakes.h"

#include "rz/cRZStd.h"

namespace wwwfx {

inline int32_t __cdecl StandReport(cRZStd *self, const char *group, int32_t level, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    const char *text = va_arg(args, const char *);
    va_end(args);
    const difftest::NotCounted bookkeeping;
    gSide->Log("report %s:%u mode %u group %s level %d format %s", self->mFile, self->mLine, self->Mode(), group, level, format);
    gSide->Text("text", std::string(text));
    return 0;
}

// What the clients' tests stand in for.
struct World {
    NoThreads threads;
    shape::StandIn report{0x1bfb92, shape::OurVirtualBody<cRZStd>(&cRZStd::Report), &StandReport};
};

// The workers the client started (each once).
inline std::vector<cRZHTTPWorker *> StartedWorkers()
{
    std::vector<cRZHTTPWorker *> workers;
    for (const auto &[routine, data] : gStarted) {
        auto *worker = static_cast<cRZHTTPWorker *>(data);
        if (routine == 0x99134b && std::find(workers.begin(), workers.end(), worker) == workers.end()) workers.push_back(worker);
    }
    return workers;
}

// A client built by the side's constructor. `viaHooks`: ours with the image's table, our hook rows in it.
struct SideClient {
    Side &side;
    Noise<cRZHTTPClient> memory;
    hookedtable::HookedTable hooked{cRZHTTPClient::kVTable, 6};
    cRZHTTPClient *client;

    explicit SideClient(Side &on, bool viaHooks = false) : side(on)
    {
        gStarted.clear();
        client = Build(memory.bytes, viaHooks);
    }
    cRZHTTPClient *Build(void *at, bool viaHooks)
    {
        auto *built = side.Code<cRZHTTPClient *(__thiscall *)(void *)>(0x98d74e)(at);
        if (side.ours && viaHooks) *reinterpret_cast<uint32_t *>(built) = hooked.Word();
        return built;
    }
    void Destroy()
    {
        side.Code<void(__thiscall *)(cRZHTTPClient *)>(0x98d8f7)(client);
        client = nullptr;
    }
    ~SideClient()
    {
        if (client != nullptr) Destroy();
        for (cRZHTTPWorker *worker : StartedWorkers()) delete worker;
        gStarted.clear();
    }

    template <class R, class... A> R Call(uint32_t rva, A... arguments)
    {
        return side.Code<R(__thiscall *)(cRZHTTPClient *, A...)>(rva)(client, arguments...);
    }
    uint32_t Request(uint32_t method, const cRZString *url, const cRZString *body, bool bodyIsFile,
                     const rzhttp::HeaderField *headers, uint32_t headerCount, void *userData)
    {
        return Call<uint32_t>(0x98db95, method, url, body, bodyIsFile, headers, headerCount, userData);
    }

    void Dump(const cRZHTTPTransaction &transaction)
    {
        side.Log("transaction %u: status %u start %u attempts %u progress %u data %p 20 %u %u response %d", transaction.mId,
                 transaction.mStatus, transaction.mStartTime, transaction.mAttempts, transaction.mProgress,
                 transaction.mUserData, transaction.mDownloadSize, transaction.mUploadSize,
                 transaction.mResponse != nullptr);
        wwwfx::Dump(side, transaction.mRequest);
    }
    void Dump(const cRZHTTPWorker *worker)
    {
        if (worker == nullptr) {
            side.Log("no worker");
            return;
        }
        side.Log("worker: client %d running %d stop %d abort %d hold %d stream %d kind %u current %d",
                 worker->mClient == client, worker->mRunning, worker->mStop, worker->mAbort, worker->mHoldCount,
                 worker->mStream != nullptr, worker->mConnectionKind, worker->mCurrent != nullptr);
    }
    void Dump()
    {
        const cRZHTTPClient &c = *client;
        side.Log("client: started %d refs %u c %u target %d last %u log %d %d %d lookup %d", c.mStarted, c.mRefCount,
                 c.mUnusedC, c.mTarget != nullptr, c.mLastRequestId, c.mLogToFiles, c.mReceivedLog != nullptr,
                 c.mSentLog != nullptr, c.mNameLookup != nullptr);
        side.Log("proxy port %u timeout %u sent %u received %u result %u body %u", c.mProxyPort, c.mTimeoutSeconds,
                 c.mBytesSent, c.mBytesReceived, c.mBodyBytesReceived, c.mBodyBytesSent);
        for (const cRZString *text : {&c.mUnused14, &c.mUnused34, &c.mTempDirectory, &c.mTempExtension,
                                      &c.mUnused9C, &c.mUnusedBC, &c.mProxyHost, &c.mAddress.mHostName}) {
            side.Text("text", *text);
        }
        side.Log("address: %u %u %08x %u %u", c.mAddress.mFamily, c.mAddress.mPort, c.mAddress.mAddress,
                 c.mAddress.mPadding[0], c.mAddress.mPadding[1]);
        Dump(c.mWorker);
        side.Log("queue: %u", static_cast<uint32_t>(c.mQueue.size()));
        for (const cRZHTTPTransaction &transaction : c.mQueue) Dump(transaction);
    }

    // The queue's references, which nothing in the client gives back.
    void ReleaseQueue()
    {
        for (const cRZHTTPTransaction &transaction : client->mQueue) {
            side.Code<uint32_t(__thiscall *)(cRZHTTPMessage *)>(0x99108b)(transaction.mRequest);
        }
        client->mQueue.clear();
    }
};

} // namespace wwwfx
