#pragma once
// The network as a cRZHTTPClient's worker sees it: a web server and the sockets to it, the managers that make the sockets,
// the name lookup and the clock. Everything the fakes answer is drawn from one random sequence, the same on both sides as
// long as their calls are, and every call is logged.
#include "rz_name_lookup_fakes.h" // first: winsock2.h
#include "rz_http_client_fakes.h"
#include "ts_services_fixture.h"

#include "rz/cRZMessage2Standard.h"
#include "rz/cRZNetManager.h"
#include "rz/cRZNetSSLManager.h"
#include "rz/cRZNetSocket.h"

#include <algorithm>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace wwwfx {

// What the server and the wire do. Faults are per 1000 calls.
struct Network {
    explicit Network(uint32_t seed) : rng(seed) { current = this; }
    ~Network() { current = nullptr; }
    static inline Network *current = nullptr;

    bool Fault() { return faults != 0 && Below(rng, 1000) < faults; }
    // Another thread may tell the worker something at any time.
    void OtherThreads()
    {
        if (worker != nullptr && interruptions != 0 && Below(rng, 1000) < interruptions) Interrupt();
    }
    void Interrupt()
    {
        const uint32_t what = Below(rng, 4);
        if (what == 0) worker->mAbort = true;
        else if (what <= 2) worker->mStop = true;
        if (what >= 2) worker->mHoldCount = 1;
        gSide->Log("(interrupted: abort %d stop %d hold %d)", worker->mAbort, worker->mStop, worker->mHoldCount);
    }
    void Disconnect()
    {
        connected = open = closing = false;
        incoming.clear();
    }

    Rng rng;
    uint32_t faults = 0, interruptions = 0;
    cRZHTTPWorker *worker = nullptr;
    bool open = false, connected = false;
    bool closing = false;  // the server closes the connection once `incoming` is read
    std::string incoming;  // sent by the server, on its way
    std::string request;   // what the server has got of the request
    bool answered = false;
    uint32_t pieceSize = 0x400; // the most one call moves
    std::function<void(Network &)> answer; // the server's: from `request` to `incoming`
};

class FakeStreamSocket;
class FakeSecureSocket;

class FakeNetSocket : public cRZNetSocket {
public:
    explicit FakeNetSocket(FakeStreamSocket &stream) : mStream(stream) {}
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override;
    uint32_t Release() override;

    bool Init() override { return Did("Init"); }
    bool Shutdown() override
    {
        Network::current->Disconnect();
        return Did("Shutdown");
    }
    bool IsOpen() override
    {
        gSide->Log("socket.IsOpen %d", Network::current->open);
        return Network::current->open;
    }
    bool Open() override
    {
        Network &net = *Network::current;
        net.Disconnect();
        net.open = !net.Fault();
        gSide->Log("socket.Open %d", net.open);
        return net.open;
    }
    bool BindTo(const cRZSocketAddress *address) override { return !Refused("BindTo", *address); }
    bool GetReceiveBufferSize(int32_t *size) override { return GetSize("GetReceiveBufferSize", size); }
    bool GetSendBufferSize(int32_t *size) override { return GetSize("GetSendBufferSize", size); }
    bool SetReceiveBufferSize(int32_t size) override { return SetSize("SetReceiveBufferSize", size); }
    bool SetSendBufferSize(int32_t size) override { return SetSize("SetSendBufferSize", size); }
    bool SetReceiveTimeout(int32_t milliseconds) override
    {
        gSide->Log("socket.SetReceiveTimeout(%d)", milliseconds);
        return true;
    }
    bool SetSendTimeout(int32_t milliseconds) override
    {
        gSide->Log("socket.SetSendTimeout(%d)", milliseconds);
        return true;
    }
    bool CanSend(uint32_t timeout) override
    {
        Network &net = *Network::current;
        net.OtherThreads();
        const bool can = net.connected && !net.Fault();
        if (!can) StillClock::now += timeout / 1000;
        gSide->Log("socket.CanSend(%u) %d", timeout, can);
        return can;
    }
    bool CanReceive(uint32_t timeout) override
    {
        Network &net = *Network::current;
        net.OtherThreads();
        const bool can = net.connected && (!net.incoming.empty() || net.closing) && Below(net.rng, 10) != 0;
        if (!can) StillClock::now += timeout / 1000;
        gSide->Log("socket.CanReceive(%u) %d", timeout, can);
        return can;
    }

    static bool Refused(const char *call, const cRZSocketAddress &address)
    {
        const bool refused = Network::current->Fault();
        gSide->Log("%s %u:%u %04x%04x %x%x%x%x refused %d", call, address.mFamily, address.mPort, address.mAddress[1],
                   address.mAddress[0], address.mPadding[0], address.mPadding[1], address.mPadding[2], address.mPadding[3], refused);
        return refused;
    }

private:
    static bool Did(const char *what)
    {
        gSide->Log("socket.%s", what);
        return true;
    }
    static bool GetSize(const char *what, int32_t *size)
    {
        Network &net = *Network::current;
        const bool told = Below(net.rng, 5) != 0;
        if (told) *size = Pick(net.rng, {1, 0x2000, 0x7fff, 0x8000, 0x8001, 0x10000, 0x1ffff, 0x20000, 0x20001, 0x40000});
        gSide->Log("socket.%s %d", what, told ? *size : -1);
        return told;
    }
    static bool SetSize(const char *what, int32_t size)
    {
        const bool taken = Below(Network::current->rng, 2) == 0;
        gSide->Log("socket.%s(%d) %d", what, size, taken);
        return taken;
    }
    FakeStreamSocket &mStream;
};

class FakeSecureSocket : public cIGZNetStreamSSLSocket {
public:
    explicit FakeSecureSocket(FakeStreamSocket &stream) : mStream(stream) {}
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override;
    uint32_t Release() override;
    cIGZNetStreamSocket *GetStreamSocket() override;
    bool Init() override { return Unexpected(); }
    bool Shutdown() override { return Unexpected(); }
    bool GetUseSSL() override { return Unexpected(); }
    void SetUseSSL(bool) override { Unexpected(); }
    ssl_st *GetSSL() override { return Unexpected(), nullptr; }
    bool SetSSL(ssl_st *) override { return Unexpected(); }
    void GetPeerName(cIGZString *) override { Unexpected(); }
    void SetPeerName(const cIGZString *name) override { gSide->Log("ssl.SetPeerName '%s'", static_cast<const cRZString *>(name)->ToChar()); }
    cIGZNetSSLManager *GetManager() override { return Unexpected(), nullptr; }
    bool SetManager(cIGZNetSSLManager *) override { return Unexpected(); }

private:
    static bool Unexpected()
    {
        gSide->Log("ssl: an unexpected call");
        return false;
    }
    FakeStreamSocket &mStream;
};

// One connection's socket, with its other faces. The Network keeps what they say.
class FakeStreamSocket : public cRZNetStreamSocket {
public:
    FakeStreamSocket(uint32_t number, bool isSecure) : mNumber(number), mIsSecure(isSecure) {}
    bool QueryInterface(uint32_t iid, void **out) override
    {
        gSide->Log("stream %u.QueryInterface %08x", mNumber, iid);
        if (iid == cIGZNetStreamSSLSocket::kIid && mIsSecure) *out = static_cast<cIGZNetStreamSSLSocket *>(&mSecure);
        else if (iid == cIGZNetStreamSocket::kIid && !Network::current->Fault()) *out = static_cast<cIGZNetStreamSocket *>(this);
        else return false;
        AddRef();
        return true;
    }
    uint32_t AddRef() override
    {
        gSide->Log("stream %u.AddRef", mNumber);
        return ++mReferences;
    }
    uint32_t Release() override
    {
        gSide->Log("stream %u.Release", mNumber);
        return --mReferences;
    }
    cIGZNetSocket *GetSocket() override { return &mPlain; }
    bool IsConnected() override
    {
        Network &net = *Network::current;
        if (net.Fault()) net.Disconnect();
        gSide->Log("stream %u.IsConnected %d", mNumber, net.connected);
        return net.connected;
    }
    bool Close() override
    {
        gSide->Log("stream %u.Close", mNumber);
        Network::current->Disconnect();
        return true;
    }
    bool CloseDirection(int32_t which) override
    {
        gSide->Log("stream %u.CloseDirection(%d)", mNumber, which);
        return true;
    }
    bool ConnectTo(const cRZSocketAddress *address, bool *connected, uint32_t timeout) override
    {
        Network &net = *Network::current;
        gSide->Log("timeout %u", timeout);
        *connected = net.connected = !FakeNetSocket::Refused("stream.ConnectTo", *address);
        net.request.clear();
        net.answered = false;
        return *connected;
    }
    bool Send(const void *data, int32_t *size, int32_t flags) override
    {
        Network &net = *Network::current;
        gSide->Log("stream %u.Send(%d, %d)", mNumber, *size, flags);
        if (!net.connected || net.Fault()) {
            net.Disconnect();
            return false;
        }
        if (net.Fault()) {
            *size = 0;
            return true;
        }
        *size = static_cast<int32_t>((std::min)(static_cast<uint32_t>(*size), 1 + Below(net.rng, 4 * net.pieceSize)));
        if (net.answered) net.request.clear();
        net.answered = false;
        net.request.append(static_cast<const char *>(data), static_cast<size_t>(*size));
        if (net.request.find("\r\n\r\n") != std::string::npos) { // the body does not matter to it
            net.answer(net);
            net.answered = true;
        }
        return true;
    }
    bool Receive(void *buffer, int32_t *size) override
    {
        Network &net = *Network::current;
        net.OtherThreads();
        const bool ended = net.incoming.empty() && net.closing;
        if (!net.connected || ended || net.Fault()) {
            gSide->Log("stream %u.Receive(%d) failed", mNumber, *size);
            net.Disconnect();
            return false;
        }
        const uint32_t most = (std::min)({static_cast<uint32_t>(*size), static_cast<uint32_t>(net.incoming.size()), 1 + Below(net.rng, net.pieceSize)});
        gSide->Log("stream %u.Receive(%d) %u", mNumber, *size, most);
        std::memcpy(buffer, net.incoming.data(), most);
        net.incoming.erase(0, most);
        *size = static_cast<int32_t>(most);
        if (most == 0) ++StillClock::now; // the socket's own waiting
        return true;
    }

    const uint32_t mNumber;
    const bool mIsSecure;
    int mReferences = 0;
    FakeNetSocket mPlain{*this};
    FakeSecureSocket mSecure{*this};
};

inline bool FakeNetSocket::QueryInterface(uint32_t iid, void **out) { return mStream.QueryInterface(iid, out); }
inline uint32_t FakeNetSocket::AddRef() { return mStream.AddRef(); }
inline uint32_t FakeNetSocket::Release() { return mStream.Release(); }
inline uint32_t FakeSecureSocket::AddRef() { return mStream.AddRef(); }
inline uint32_t FakeSecureSocket::Release() { return mStream.Release(); }
inline cIGZNetStreamSocket *FakeSecureSocket::GetStreamSocket() { return &mStream; }

// The framework and its two managers, as tables with the slots the client calls.
class NetworkServices {
public:
    NetworkServices()
    {
        current = this;
        mDirector[12] = Slot(&Framework);
        mFrameworkTable[5] = Slot(&GetSystemService);
        for (Service *service : {&mPlain, &mSecure}) {
            service->table = service->slots;
            service->slots[1] = Slot(&AddRef);
            service->slots[2] = Slot(&Release);
        }
        mPlain.slots[10] = Slot(&CreatePlainSocket);
        mSecure.slots[7] = Slot(&CreateSecureSocket);
        mGlobals.Set(0x10c9390, mDirector);
        mGlobals.Set(0x10c9378, &mFramework);
    }
    ~NetworkServices() { current = nullptr; }

    // Before each side runs.
    void Reset()
    {
        const difftest::NotCounted bookkeeping;
        mStreams.clear();
    }
    void Dump(Side &side)
    {
        side.Log("managers' references %d %d", mPlain.references, mSecure.references);
        for (const auto &stream : mStreams) side.Log("stream %u: %d references", stream->mNumber, stream->mReferences);
    }
    FakeStreamSocket *MakeStream(bool secure, int references)
    {
        const difftest::NotCounted bookkeeping;
        mStreams.push_back(std::make_unique<FakeStreamSocket>(static_cast<uint32_t>(mStreams.size()), secure));
        mStreams.back()->mReferences = references;
        return mStreams.back().get();
    }

    bool hasManagers = true;

private:
    struct Service {
        void **table = nullptr;
        int references = 0;
        void *slots[24] = {};
    };
    template <class Fn> static void *Slot(Fn *function) { return reinterpret_cast<void *>(function); }

    static void *__fastcall Framework(void *, void *) { return &current->mFramework; }
    static bool __fastcall GetSystemService(void *, void *, uint32_t service, uint32_t iid, void **out)
    {
        gSide->Log("service %08x %08x", service, iid);
        Service *found = nullptr;
        if (service == cRZNetManager::kServiceId && iid == cIGZNetManager::kIidAlternate) found = &current->mPlain;
        if (service == cRZNetSSLManager::kServiceId && iid == cIGZNetSSLManager::kIidAlternate) found = &current->mSecure;
        if (found == nullptr || !current->hasManagers || Network::current->Fault()) return false;
        ++found->references;
        *out = found;
        return true;
    }
    static uint32_t __fastcall AddRef(Service *self) { return static_cast<uint32_t>(++self->references); }
    static uint32_t __fastcall Release(Service *self) { return static_cast<uint32_t>(--self->references); }
    static cIGZNetSocket *__fastcall CreatePlainSocket(Service *, void *, uint32_t type)
    {
        gSide->Log("CreateSocket(%u)", type);
        return Network::current->Fault() ? nullptr : current->MakeStream(false, 1)->GetSocket();
    }
    static cIGZNetStreamSSLSocket *__fastcall CreateSecureSocket(Service *)
    {
        gSide->Log("CreateSocket, secure");
        return Network::current->Fault() ? nullptr : &current->MakeStream(true, 1)->mSecure;
    }

    static inline NetworkServices *current = nullptr;
    svcfx::Globals mGlobals;
    void *mDirector[16] = {};
    void *mFrameworkTable[24] = {};
    void **mFramework = mFrameworkTable;
    Service mPlain, mSecure;
    std::vector<std::unique_ptr<FakeStreamSocket>> mStreams;
};

// Tells what the client's messages say.
class ClientTarget : public FakeTarget {
public:
    using FakeTarget::FakeTarget;
    void Received(cIGZMessage2Standard *message) override
    {
        const auto *transaction = static_cast<const cRZHTTPTransaction *>(message->GetVoid3());
        gSide->Log("from %d, transaction %u status %u attempts %u progress %u down %u up %u", message->GetVoid1() == mClient,
                   transaction->mId, transaction->mStatus, transaction->mAttempts, transaction->mProgress, transaction->mDownloadSize,
                   transaction->mUploadSize);
        if (message->GetType() == cRZHTTPClient::kMessageProgress) {
            const auto *progress = static_cast<const cRZTransferProgress *>(message->GetVoid2());
            gSide->Log("progress %u of %u, %u", progress->mBytesDone, progress->mBytesTotal, progress->mPercent);
            ++progressCount;
            return;
        }
        gSide->Log("well %u", message->GetData2());
        if (transaction->mStatus < std::size(statusCount)) ++statusCount[transaction->mStatus];
        redirected += transaction->mStatus == cRZHTTPTransaction::kStatusDone && transaction->mRequest->mRedirects != 0;
        retried += transaction->mAttempts > 1 && transaction->mRequest->mRedirects == 0;
        Dump(*gSide, transaction->mRequest);
        Dump(*gSide, transaction->mResponse);
        if (transaction->mResponse == nullptr || !transaction->mResponse->mBodyIsFile) return;
        gSide->Text("file", FileText(transaction->mResponse->mBody));
        ++files;
    }
    const cRZHTTPClient *mClient = nullptr;
    static void ForgetCounts()
    {
        std::fill(std::begin(statusCount), std::end(statusCount), 0u);
        progressCount = redirected = retried = files = 0;
    }
    // Over all cases, to show that they happened.
    static inline uint32_t statusCount[11] = {}, progressCount = 0, redirected = 0, retried = 0, files = 0;
};


// cRZFile::Write on both sides: the first `successes` calls only make the file longer, the others fail.
struct RefusedWrites {
    explicit RefusedWrites(int successes) { left = successes; }
    static inline int left = 0;
    static bool __fastcall Write(cRZFile *file, void *, const void *data, uint32_t size)
    {
        if (left-- <= 0) return StandNoTransfer(file, nullptr, nullptr, size);
        gSide->Text("file: written", std::string(static_cast<const char *>(data), size));
        return file->SetLength(static_cast<uint32_t>(file->Position()) + size) && file->SeekToEnd() >= 0;
    }
    shape::StandIn write{0x1c3bec, shape::OurVirtualBody<cRZFile>(&cRZFile::Write), &Write};
};

// What the worker's tests stand in for.
struct WorkerWorld {
    const World world;
    const LookupImports imports;
    const ImportFake threadId{0xd9a194, Code(&::GetCurrentThreadId)}; // the original keeps it in the log's globals
    const StillClock clock;
    const WideFunctions files;
    const svcfx::AllocatorScope allocator;
    const LoggedLocks locks;
    LookupState lookups;
    NetworkServices services;

    void Reset()
    {
        StillClock::now = StillClock::kStart;
        lookups.Reset();
        services.Reset();
    }
};

inline constexpr const char *kUrls[] = {
    "http://www.sims.example/index.html", "http://www.sims.example/index.html", "http://www.sims.example/a/b.jpg;p=1?x=2&y=3#top",
    "http://WWW.Sims.example/again.html", "http://www.sims.example:8080/",      "http://other.example",
    "http://10.0.0.7/number.dat",         "http://10.0.0.7:443/",               "https://www.sims.example/secret.html",
    "https://www.sims.example/secret2",   "https://10.0.0.7:8443/",             "http://unknown.example/",
    "ftp://other.example/file.txt",       "http://168430090/",                  "www.sims.example/no/scheme",
};

// A message built and released by the side's own functions. The holder has one reference.
class SideMessage {
public:
    explicit SideMessage(Side &on)
        : mSide(on), mMessage(on.Code<cRZHTTPMessage *(__thiscall *)(void *)>(0x98d6c3)(::operator new(sizeof(cRZHTTPMessage))))
    {
        mMessage->AddRef();
    }
    ~SideMessage() { mSide.Code<uint32_t(__thiscall *)(cRZHTTPMessage *)>(0x99108b)(mMessage); }
    SideMessage(const SideMessage &) = delete;
    SideMessage &operator=(const SideMessage &) = delete;
    cRZHTTPMessage *Get() const { return mMessage; }
    cRZHTTPMessage &operator*() const { return *mMessage; }
    cRZHTTPMessage *operator->() const { return mMessage; }

private:
    Side &mSide;
    cRZHTTPMessage *mMessage;
};

// Watches the client's lock: the queue, the worker and the request it is at. Once it is given up is when the other threads
// get to do what they do under it.
inline void WatchLock(const cRZHTTPClient *client)
{
    LoggedLocks::Watch(&client->mLock, [client] {
        std::string text = std::to_string(client->mQueue.size()) + " queued";
        if (client->mWorker == nullptr) return text + ", no worker";
        const cRZHTTPTransaction *current = client->mWorker->mCurrent;
        if (current == nullptr) return text + ", none taken up";
        return text + ", at " + std::to_string(current->mId) + " since " + std::to_string(current->mStartTime);
    });
}

// One step of the worker, for a GET on a connection that is open.
struct Step {
    WorkerWorld &world;
    Side &side;
    Network net;
    ClientTarget target;
    SideClient made;
    SideMessage request;
    FakeStreamSocket *stream;
    cRZHTTPWorker worker;
    cRZHTTPTransaction transaction;

    Step(Side &on, WorkerWorld &around, uint32_t seed, bool secure = false)
        : world(around), side(on), net(seed), made(on), request(on), stream((world.Reset(), world.services.MakeStream(secure, 5)))
    {
        world.services.hasManagers = true;
        target.mClient = made.client;
        made.client->mTempDirectory.mString = SandboxFile("");
        made.client->mTempExtension.mString = ".cache";
        made.client->SetTarget(&target);
        made.client->mRefCount = 1; // Notify takes one more for a while
        WatchLock(made.client);
        net.open = net.connected = true;
        net.worker = &worker;
        worker.mClient = made.client;
        worker.mStream = stream;
        worker.mConnectionKind = secure ? cRZHTTPClient::kConnectionSecure : cRZHTTPClient::kConnectionPlain;
        transaction.mStartTime = StillClock::now;
        transaction.mRequest = request.Get();
        request->mMethod.mString = "GET";
        request->mUrl.mString = "http://www.sims.example/a/b.jpg";
    }
    ~Step()
    {
        LoggedLocks::watched = nullptr;
        world.lookups.Reset();
    }
    void DumpTransaction()
    {
        side.Log("status %u attempts %u progress %u, abort %d stop %d", transaction.mStatus, transaction.mAttempts,
                 transaction.mProgress, worker.mAbort, worker.mStop);
    }
};

} // namespace wwwfx
