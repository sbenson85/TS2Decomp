// cRZHTTPClient, its requests, worker bookkeeping and stream draining, cRZNetAddress, cRZHTTPPing and cRZFTPClient. The
// original's functions run on objects its own constructors built; ours on objects ours built, their slots called through
// our compiler's table and through the image's table with our hook rows in it. For cRZFTPClient those rows include the
// older ones of misc/ClassesRound3 (slots 0, 2, 4, 5).
//
// No network: gz_www_system_fakes.h. The HTTP worker's thread (0x99134b) has its own tests, tests/rz_http_worker.cpp, and the
// FTP worker's (0x9985f6) tests/rz_ftp_worker.cpp; here what they are started with is compared.
// cRZStd::Report (0x1bfb92, verified on its own) is stood in for: it would write to the log service.
//
// Narrowings: 0x98db95 (Request) gets the methods 1 ... 10, which have names: for another number the original (and
// ours) would copy a null text. The workers 0x98e6b9 and 0x995758 make are freed here, as their threads would.
#include "rz_http_client_fakes.h"
#include "ts_services_fixture.h"

#include "rz/cRZMessage2Standard.h"
#include "rz/cRZNetSocket.h"
#include "rz/cRZStd.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <string>

namespace {

using namespace wwwfx;

const vtpair::Entry kVtPairs[] = {
    {"cRZHTTPClient", cRZHTTPClient::kVTable, &cRZHTTPClient::OwnVTable},
    {"cRZHTTPPing", cRZHTTPPing::kVTable, &cRZHTTPPing::OwnVTable},
    {"cRZFTPClient", rzftp::cRZFTPClient::kVTable, &rzftp::cRZFTPClient::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr size_t kPingSlots = 7;
constexpr size_t kFTPSlots = 6;

class FakeSocket : public cRZNetSocket {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool IsOpen() override
    {
        gSide->Log("socket.IsOpen");
        return mValid;
    }
    bool CanReceive(uint32_t timeout) override
    {
        gSide->Log("socket.CanReceive(%u)", timeout);
        return mWaits-- > 0;
    }
    bool mValid = true;
    int mWaits = 0;
};

// Gives the sizes of mPieces, one per Receive; -1 for a failure.
class FakeStream : public cRZNetStreamSocket {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        gSide->Log("stream.AddRef");
        return 1;
    }
    uint32_t Release() override
    {
        gSide->Log("stream.Release");
        return 1;
    }
    cIGZNetSocket *GetSocket() override
    {
        gSide->Log("stream.GetSocket");
        return &mSocket;
    }
    bool IsConnected() override
    {
        gSide->Log("stream.IsConnected");
        return mOpen-- > 0;
    }
    bool Close() override
    {
        gSide->Log("stream.Close");
        return true;
    }
    bool CloseDirection(int32_t which) override
    {
        gSide->Log("stream.CloseDirection(%d)", which);
        return true;
    }
    bool Receive(void *buffer, int32_t *size) override
    {
        gSide->Log("stream.Receive(%d)", *size);
        const int piece = mNext < mPieceCount ? mPieces[mNext] : 0;
        ++mNext;
        if (piece < 0) return false;
        std::memset(buffer, 'a' + mNext, static_cast<size_t>(piece));
        *size = piece;
        return true;
    }
    FakeSocket mSocket;
    int mOpen = 0;
    const int *mPieces = nullptr;
    int mPieceCount = 0;
    int mNext = 0;
};

// ---- cRZHTTPClient ----

DIFF_TEST(HTTPClient_Lifetime, 0x98d74e)
{
    const World world;
    const std::string path = SandboxFile("received.log");
    for (int i = 0; i < 24; ++i) {
        const bool viaHooks = i % 2 != 0;
        const int logs = i / 2 % 3; // none, open, closed
        const bool started = i / 6 % 2 != 0;
        const bool withTarget = i >= 12;
        Compare(ctx, "client lifetime, case " + std::to_string(i), [&](Side &side) {
            FakeTarget target;
            SideClient made(side, viaHooks);
            side.Log("this %d table %d", made.client == made.memory.Get(),
                     viaHooks || HasTable(side, made.client, cRZHTTPClient::kVTable, cRZHTTPClient::OwnVTable()));
            made.Dump();
            made.client->mStarted = started;
            if (withTarget) {
                if (side.ours) made.client->SetTarget(&target);
                else ctx.Original<void(__thiscall *)(cRZHTTPClient *, cIGZMessageTarget2 *)>(0x991253)(made.client, &target);
            }
            if (logs != 0) {
                for (cRZFile **log : {&made.client->mReceivedLog, &made.client->mSentLog}) {
                    *log = new cRZFile(path.c_str());
                    if (logs == 1) side.Log("opened %d", (*log)->Open(2, 3, 3));
                }
            }
            made.client->mTempDirectory.mString = "a directory with a name that is long";
            made.client->mProxyHost.mString = "another text that does not fit inside";
            made.Destroy();
            side.Log("target left %d", made.memory.Get()->mTarget != nullptr);
        });
    }
}

// 0x9910b0 (Release) and 0x98da71 (the deleting destructor).
DIFF_TEST(HTTPClient_Slots, 0x9910b0)
{
    const World world;
    for (const bool viaHooks : {false, true}) {
        Compare(ctx, "client slots", [&](Side &side) {
            SideClient made(side, viaHooks);
            cRZHTTPClient *client = made.client;
            void *out = nullptr;
            side.Log("%d", client->QueryInterface(1, &out));
            side.Log("%d", out == client);
            out = nullptr;
            side.Log("%d", client->QueryInterface(2, &out));
            side.Log("%d", out == nullptr);
            for (int i = 0; i < 3; ++i) side.Log("%u", client->AddRef());
            side.Log("%d", client->Init());
            side.Log("%d", client->mStarted);
            for (int i = 0; i < 3; ++i) side.Log("%u", client->Release());
            for (int i = 0; i < 2; ++i) {
                side.Log("%d", client->Shutdown());
                side.Log("%d", client->mStarted);
            }

            // Slots 2 and 3 on the heap.
            for (const uint32_t flags : {0u, 1u, 2u, 3u, 4u}) {
                void *heap = ::operator new(sizeof(cRZHTTPClient));
                cRZHTTPClient *other = made.Build(heap, viaHooks);
                other->mRefCount = 1;
                difftest::FreeRecorder frees;
                if (flags < 4) {
                    using Deleting = void *(__thiscall *)(void *, uint32_t);
                    void *result = SlotCode<Deleting>(other, 3)(other, flags);
                    frees.Stop();
                    side.Log("deleting %u: this %d", flags, result == heap);
                } else {
                    const uint32_t left = other->Release();
                    frees.Stop();
                    side.Log("last release %u", left);
                }
                const bool freed = frees.Freed(heap);
                side.Log("freed %d", freed);
                if (!freed) ::operator delete(heap);
            }
        });
    }
}

DIFF_TEST(HTTPClient_TempFileNames, 0x9911ff)
{
    for (const char *text : {"", "C:\\dir", "C:\\dir\\", "C:/dir/", "x", "\\", ".cache"}) {
        Compare(ctx, std::string("temp names '") + text + "'", [&](Side &side) {
            SideClient made(side);
            const cRZString string(text);
            made.client->mTempDirectory.mString = "old";
            made.Call<void>(0x9911ff, &string);
            made.Call<void>(0x991240, &string);
            made.Dump();
        });
    }
}

DIFF_TEST(HTTPClient_Request, 0x98db95)
{
    const World world;
    const rzhttp::HeaderField headers[] = {{"Request line", ""}, {"Accept", "text/html, and all else"}, {"Cookie", ""}};
    const rzhttp::HeaderField *const starts[] = {headers, headers + 1, nullptr};
    const std::string upload = SandboxFile("no such file.txt"); // a refused request deletes its body's file
    uint32_t queued = 0;
    for (uint32_t method = 1; method <= 10; ++method) {
        for (int i = 0; i < 24; ++i) {
            const auto *first = starts[i % 3];
            const uint32_t count = first == nullptr ? 0 : first == headers ? 3 : 2;
            const std::string log = Compare(ctx, "request " + std::to_string(method) + "/" + std::to_string(i), [&](Side &side) {
                SideClient made(side);
                const cRZString url(i / 3 % 4 == 0 ? "" : "http://www.example.com/a/long/path.html");
                const cRZString body(upload);
                for (int repeat = 0; repeat < 2; ++repeat) {
                    side.Log("id %u", made.Request(method, &url, i % 2 != 0 ? &body : nullptr, i >= 12, first, count, reinterpret_cast<void *>(0x1234 + i)));
                }
                made.Dump();
                made.ReleaseQueue();
            });
            if (log.find("id 2") != std::string::npos) ++queued;
        }
    }
    if (queued == 0) ctx.Fail("no request was queued");
}

DIFF_TEST(HTTPClient_Send, 0x98da93)
{
    const World world;
    const auto send = [](SideClient &made, cRZHTTPMessage *message) {
        made.side.Log("id %u", made.Call<uint32_t>(0x98da93, message, 77u));
    };
    Compare(ctx, "send nothing", [&](Side &side) {
        SideClient made(side);
        send(made, nullptr);
        made.Dump();
    });
    for (const char *method : {"", "GET", "OPTIONS", "POST", "NONSENSE", "get"}) {
        for (const char *url : {"", "http://host/"}) {
            for (int i = 0; i < 6; ++i) {
                Compare(ctx, std::string("send ") + method + "/" + std::to_string(i), [&](Side &side) {
                    SideClient made(side);
                    void *memory = ::operator new(sizeof(cRZHTTPMessage));
                    cRZHTTPMessage *message = side.Code<cRZHTTPMessage *(__thiscall *)(void *)>(0x98d6c3)(memory);
                    message->mRefCount = 1;
                    message->mMethod.mString = method;
                    message->mUrl.mString = url;
                    if (i % 2 != 0) message->mHeaderText = "GET / HTTP/1.1\r\nHost: here\r\n";
                    if (i / 2 == 1) message->mHeaders.emplace_back("Mine", "");
                    if (i / 2 == 2) message->mHeaders.emplace_back("Mine", "x");
                    send(made, message);
                    made.Dump();
                    Dump(side, message);
                    made.ReleaseQueue();
                    side.Log("left %u", side.Code<uint32_t(__thiscall *)(cRZHTTPMessage *)>(0x99108b)(message));
                });
            }
        }
    }
}

// The queue and the worker's state over random calls, as the callers and the worker thread change them.
DIFF_TEST(HTTPClient_QueueAndWorker, 0x98e35d)
{
    const World world;
    const char *const names[] = {"send", "cancel", "cancel all", "hold", "unhold", "abort", "start", "take", "finish"};
    uint32_t reached[std::size(names)] = {};
    uint32_t cancelled = 0;
    for (uint32_t seed = 0; seed < 400; ++seed) {
        const std::string log = Compare(ctx, "queue, seed " + std::to_string(seed), [&](Side &side) {
            Rng rng(seed);
            SideClient made(side);
            cRZHTTPClient *client = made.client;
            cRZHTTPTransaction current;
            for (int step = 0; step < 14; ++step) {
                const uint32_t action = Below(rng, 3) == 0 ? 0 : Below(rng, static_cast<uint32_t>(std::size(names)));
                const uint32_t id = Below(rng, client->mLastRequestId + 3);
                side.Log("-- %s", names[action]);
                switch (action) {
                case 0: {
                    const cRZString url("http://host/");
                    side.Log("%u", made.Request(rzhttp::kMethodGet, &url, nullptr, false, nullptr, 0, reinterpret_cast<void *>(id)));
                    break;
                }
                case 1: side.Log("cancelled %d", made.Call<bool>(0x98e35d, id)); break;
                case 2: side.Log("%d", made.Call<bool>(0x98e28b)); break;
                case 3: side.Log("%d", made.Call<int32_t>(0x99027a, true)); break;
                case 4: side.Log("%d", made.Call<int32_t>(0x99027a, false)); break;
                case 5: side.Log("%d", made.Call<bool>(0x98e2e6)); break;
                case 6: made.Call<void>(0x98e6b9); break;
                case 7: // the thread takes a request
                    if (client->mWorker != nullptr && !client->mQueue.empty()) {
                        current = client->mQueue.front();
                        client->mQueue.pop_front();
                        client->mWorker->mCurrent = &current;
                    }
                    break;
                default: // the thread is done with it, or with everything
                    if (client->mWorker != nullptr) {
                        client->mWorker->mCurrent = nullptr;
                        if (client->mQueue.empty()) client->mWorker->mRunning = false;
                    }
                    break;
                }
                side.Log("last %u refs %u queue", client->mLastRequestId, client->mRefCount);
                for (const cRZHTTPTransaction &transaction : client->mQueue) {
                    side.Log("  %u: %d", transaction.mId, transaction.mRequest->mRefCount);
                }
                made.Dump(client->mWorker);
                for (const cRZHTTPWorker *worker : StartedWorkers()) made.Dump(worker);
            }
        });
        for (size_t i = 0; i < std::size(names); ++i) {
            if (log.find(std::string("-- ") + names[i] + "\n") != std::string::npos) ++reached[i];
        }
        if (log.find("cancelled 1") != std::string::npos) ++cancelled;
    }
    for (size_t i = 0; i < std::size(names); ++i) {
        if (reached[i] == 0) ctx.Fail("never reached: %s", names[i]);
    }
    if (cancelled == 0) ctx.Fail("nothing was cancelled");
}

DIFF_TEST(HTTPClient_ShutdownWithWorker, 0x9912b2)
{
    const World world;
    static const int pieces[] = {5};
    for (int i = 0; i < 32; ++i) {
        const bool viaHooks = i % 2 != 0;
        const bool started = i / 2 % 2 != 0;
        const bool running = i / 4 % 2 != 0;
        const bool withStream = i / 8 % 2 != 0;
        const bool withQueue = i / 16 != 0;
        Compare(ctx, "shutdown, case " + std::to_string(i), [&](Side &side) {
            SideClient made(side, viaHooks);
            FakeStream stream;
            stream.mOpen = 1;
            stream.mSocket.mWaits = 1;
            stream.mPieces = pieces;
            stream.mPieceCount = 1;
            made.Call<void>(0x98e6b9);
            cRZHTTPWorker *worker = made.client->mWorker;
            worker->mRunning = running;
            if (withStream) worker->mStream = &stream;
            if (withQueue) made.client->mQueue.emplace_back();
            made.client->mStarted = started;
            side.Log("%d", made.client->Shutdown());
            made.Dump();
            made.Dump(worker);
            made.client->mStarted = false;
        });
    }
}

DIFF_TEST(HTTPClient_DrainStream, 0x98e473)
{
    const World world;
    struct Script {
        bool valid;
        int open, waits;
        std::vector<int> pieces;
    };
    const Script scripts[] = {
        {false, 3, 3, {5}},         {true, 0, 3, {5}},        {true, 3, 0, {5}},       {true, 3, 3, {}},
        {true, 9, 9, {5, 1024, 1}}, {true, 9, 9, {5, -1, 7}}, {true, 2, 9, {5, 6, 7}}, {true, 9, 2, {5, 6, 7}},
        {true, 9, 9, {0, 5}},
    };
    Compare(ctx, "drain nothing", [&](Side &side) {
        SideClient made(side);
        made.Call<void>(0x98e473, static_cast<cIGZNetStreamSocket *>(nullptr));
        made.Dump();
    });
    for (const Script &script : scripts) {
        Compare(ctx, "drain, script " + std::to_string(&script - scripts), [&](Side &side) {
            SideClient made(side);
            FakeStream stream;
            stream.mSocket.mValid = script.valid;
            stream.mSocket.mWaits = script.waits;
            stream.mOpen = script.open;
            stream.mPieces = script.pieces.data();
            stream.mPieceCount = static_cast<int>(script.pieces.size());
            made.client->mBytesReceived = 100;
            made.Call<void>(0x98e473, static_cast<cIGZNetStreamSocket *>(&stream));
            side.Log("received %u", made.client->mBytesReceived);
        });
    }
}

DIFF_TEST(HTTPClient_LogReceived, 0x9902d8)
{
    const World world;
    const WideFunctions files;
    const std::string path = SandboxFile("received.log");
    for (const bool toFile : {false, true}) {
        for (const uint32_t size : {0u, 1u, 7u, 0xffffffffu}) {
            for (const char *data : {"received data", "a \0 in it"}) {
                Compare(ctx, "log received " + std::to_string(size), [&](Side &side) {
                    RemoveFile(path); // what the other side wrote
                    {
                        SideClient made(side);
                        made.client->mLogToFiles = toFile;
                        made.client->mReceivedLog = new cRZFile(path.c_str());
                        side.Log("opened %d", made.client->mReceivedLog->Open(2, 3, 1));
                        made.Call<void>(0x9902d8, data, size);
                    }
                    side.Text("file", FileText(path));
                });
            }
        }
    }
}

// ---- cRZNetAddress ----

DIFF_TEST(HTTPClient_NetAddress, 0x998ae8)
{
    for (const uint32_t port : {0u, 80u, 0xffffu}) {
        for (const uint32_t address : {0u, 0x7f000001u, 0xffffffffu}) {
            Compare(ctx, "address " + std::to_string(port), [&](Side &side) {
                Noise<cRZNetAddress> memory;
                // The port's upper half is noise: a caller pushes a whole word.
                auto *made = side.Code<cRZNetAddress *(__thiscall *)(void *, uint32_t, uint32_t)>(0x998ae8)(
                    memory.bytes, port | 0xabcd0000, address);
                const auto dump = [&] {
                    side.Log("%u %u %08x %08x %08x", made->mFamily, made->mPort, made->mAddress, made->mPadding[0],
                             made->mPadding[1]);
                    side.Text("name", made->mHostName);
                };
                side.Log("this %d", made == memory.Get());
                dump();
                made->mPadding[0] = made->mPadding[1] = 5;
                made->mHostName.mString = "a host's name that is a longer text";
                side.Code<void(__thiscall *)(cRZNetAddress *, uint32_t)>(0x998bd8)(made, 0xabcd1234);
                dump();
                side.Code<void(__thiscall *)(cRZNetAddress *)>(0x998be4)(made);
                dump();
                made->mPadding[0] = made->mPadding[1] = 5;
                side.Code<void(__thiscall *)(cRZNetAddress *, uint32_t, uint32_t)>(0x998bb6)(made, 0xabcd0050, ~address);
                dump();
                made->~cRZNetAddress();
            });
        }
    }
}

// ---- cRZHTTPPing ----

// The object, its slots and 0x992844 (Release).
DIFF_TEST(HTTPPing_Object, 0x992502)
{
    for (const bool viaHooks : {false, true}) {
        Compare(ctx, "ping", [&](Side &side) {
            hookedtable::HookedTable hooked(cRZHTTPPing::kVTable, kPingSlots);
            const auto build = [&](void *memory) {
                auto *ping = side.Code<cRZHTTPPing *(__thiscall *)(void *)>(0x992502)(memory);
                side.Log("table %d", HasTable(side, ping, cRZHTTPPing::kVTable, cRZHTTPPing::OwnVTable()));
                if (side.ours && viaHooks) *reinterpret_cast<uint32_t *>(ping) = hooked.Word();
                return ping;
            };
            Noise<cRZHTTPPing> memory;
            cRZHTTPPing *ping = build(memory.bytes);
            side.Log("this %d started %d refs %u value %u", ping == memory.Get(), ping->mStarted, ping->mRefCount, ping->mValue);
            void *out = nullptr;
            side.Log("%d", ping->QueryInterface(1, &out));
            side.Log("%d", out == ping);
            out = nullptr;
            side.Log("%d", ping->QueryInterface(3, &out));
            side.Log("%d", out == nullptr);
            for (int i = 0; i < 3; ++i) side.Log("%u", ping->AddRef());
            for (int i = 0; i < 3; ++i) side.Log("%u", ping->Release());
            side.Log("%d", ping->Init());
            side.Log("%d", ping->mStarted);
            for (int i = 0; i < 2; ++i) {
                side.Log("%d", ping->Shutdown());
                side.Log("%d", ping->mStarted);
            }
            ping->SetValue(0x12345678);
            side.Log("%x %x", ping->GetValue(), ping->mValue);
            *reinterpret_cast<uint32_t *>(ping) = 0;
            side.Code<void(__thiscall *)(cRZHTTPPing *)>(0x99252e)(ping);
            side.Log("table %d value %x", HasTable(side, ping, cRZHTTPPing::kVTable, cRZHTTPPing::OwnVTable()), ping->mValue);

            void *heap = ::operator new(sizeof(cRZHTTPPing));
            ping = build(heap);
            ping->AddRef();
            difftest::FreeRecorder frees;
            const uint32_t left = ping->Release();
            frees.Stop();
            side.Log("%u freed %d", left, frees.Freed(heap));
        });
    }
}

// ---- cRZFTPClient ----

// Reads the FTP client's progress messages.
class FTPListener : public FakeTarget {
public:
    void Received(cIGZMessage2Standard *message) override
    {
        const auto *progress = static_cast<const cRZTransferProgress *>(message->GetVoid2());
        gSide->Log("  from the client %d transfer %d", message->GetVoid1() == mClient, message->GetVoid3() == mTransfer);
        gSide->Log("  progress %u of %u, %u%%", progress->mBytesDone, progress->mBytesTotal, progress->mPercent);
    }
    const void *mClient = nullptr;
    const void *mTransfer = nullptr;
};

// An FTP client built by the side's constructor (0x99477f). `viaHooks`: ours with the image's table, our hook rows in it.
struct SideFTP {
    using Client = rzftp::cRZFTPClient;
    Side &side;
    bool viaHooks;
    hookedtable::HookedTable hooked{Client::kVTable, kFTPSlots};
    Noise<Client> memory;
    Client *client;

    SideFTP(Side &on, bool useHooks) : side(on), viaHooks(useHooks), client(Build(memory.bytes)) {}
    ~SideFTP() // slot 4 without the free
    {
        using Deleting = void *(__thiscall *)(void *, uint32_t);
        side.Log("-- destructor");
        side.Log("this %d", SlotCode<Deleting>(client, 4)(client, 0) == client);
    }
    Client *Build(void *at)
    {
        auto *built = side.Code<Client *(__thiscall *)(void *)>(0x99477f)(at);
        if (side.ours && viaHooks) *reinterpret_cast<uint32_t *>(at) = hooked.Word();
        return built;
    }
    void Dump() const
    {
        side.Log("ftp: refs %u started %d last %u target %d 14 %u timeout %u queue %u worker %d", client->mRefCount, client->mStarted,
                 client->mLastTransferId, client->mTarget != nullptr, client->mUnused14, client->mTimeoutSeconds,
                 static_cast<uint32_t>(client->mQueue.size()), client->mWorker != nullptr);
        side.Text("directory", client->mDirectory);
        side.Log("lookup %d refs %u", client->mNameLookup->mInitialized, client->mNameLookup->mRefCount);
    }
};

void CheckFTP(Side &side, bool viaHooks, const char *own, const char *given, const char *url)
{
    using Client = rzftp::cRZFTPClient;
    using TargetFn = void(__thiscall *)(Client *, cIGZMessageTarget2 *);
    using DownloadFn = uint32_t(__thiscall *)(Client *, const cRZString *, const cRZString *, uint32_t);

    gStarted.clear();
    SideFTP made(side, viaHooks);
    Client &client = *made.client;
    FakeTarget target;
    side.Log("%d", side.Code<bool(__thiscall *)(Client *)>(0x99783a)(&client));
    side.Log("started %d", client.mStarted);
    cIGZMessageTarget2 *const targets[] = {&target, &target, nullptr};
    for (cIGZMessageTarget2 *to : targets) {
        if (side.ours) client.SetTarget(to);
        else side.ctx.Original<TargetFn>(0x9981d0)(&client, to);
        side.Log("target %d", client.mTarget != nullptr);
    }
    if (own != nullptr) {
        const cRZString directory(own);
        side.Code<void(__thiscall *)(Client *, const cRZString *)>(0x99818f)(&client, &directory);
    }
    side.Text("own", client.mDirectory);

    const cRZString address(url);
    const cRZString directory(given != nullptr ? given : "");
    for (const uint32_t userData : {5u, 6u}) {
        side.Log("%u", side.Code<DownloadFn>(0x994c60)(&client, &address, given != nullptr ? &directory : nullptr, userData));
    }
    if (client.mWorker != nullptr) { // the thread has ended, and is asked for again
        client.mWorker->mStop = true;
        client.mWorker->mRunning = false;
    }
    for (int i = 0; i < 2; ++i) side.Code<void(__thiscall *)(Client *)>(0x995758)(&client);

    side.Log("last %u refs %u", client.mLastTransferId, client.mRefCount);
    for (const rzftp::cRZFTPTransfer &transfer : client.mQueue) {
        side.Log("transfer %u status %u start %u progress %u data %u", transfer.mId, transfer.mStatus, transfer.mStartTime,
                 transfer.mProgress, transfer.mUserData);
        side.Text("url", transfer.mUrl);
        side.Text("file", transfer.mFile);
    }
    rzftp::cRZFTPWorker *worker = client.mWorker;
    side.Log("worker: client %d running %d stop %d abort %d hold %d current %d", worker->mClient == &client, worker->mRunning,
             worker->mStop, worker->mAbort, worker->mHoldCount, worker->mCurrent != nullptr);
    for (const auto &[routine, data] : gStarted) side.Log("started with the worker %d", data == worker);
    gStarted.clear();
    client.mWorker = nullptr;
    delete worker;
}

DIFF_TEST(HTTPClient_FTPClient, 0x994c60)
{
    const World world;
    const char *const directories[] = {nullptr, "", "C:\\down", "C:\\down\\", "down/"};
    for (const char *own : directories) {
        for (const char *given : directories) {
            for (const char *url : {"", "ftp://host/a/file/with/a/long/name.zip"}) {
                for (const bool viaHooks : {false, true}) {
                    Compare(ctx, std::string("download '") + url + "'", [&](Side &side) { CheckFTP(side, viaHooks, own, given, url); });
                }
            }
        }
    }
}

// The object: 0x99477f and the slots 0x997c9e, 0x997e91, 0x994c1f and 0x997654 (hooked by misc/ClassesRound3), with
// 0x994a69 and 0x9984f3 inside.
DIFF_TEST(HTTPClient_FTPLifetime, 0x99477f)
{
    const World world;
    for (const bool viaHooks : {false, true}) {
        for (int i = 0; i < 4; ++i) {
            Compare(ctx, "ftp object, case " + std::to_string(i), [&](Side &side) {
                FakeTarget target;
                SideFTP made(side, viaHooks);
                rzftp::cRZFTPClient *client = made.client;
                side.Log("this %d", client == made.memory.Get());
                if (!viaHooks) side.Log("table %d", HasTable(side, client, rzftp::cRZFTPClient::kVTable, rzftp::cRZFTPClient::OwnVTable()));
                made.Dump();
                for (const uint32_t iid : {0u, 1u, 2u, 0x452294aau}) {
                    void *found = nullptr;
                    side.Log("%08x: %d", iid, client->QueryInterface(iid, &found));
                    side.Log("found %d", found == client);
                }
                side.Log("%u", client->AddRef());
                side.Log("%u", client->Release());
                if ((i & 1) != 0) side.Log("%d", side.Code<bool(__thiscall *)(rzftp::cRZFTPClient *)>(0x99783a)(client));
                if ((i & 2) != 0) client->SetTarget(&target);
                for (int again = 0; again < 2; ++again) {
                    side.Log("%d", side.ours ? client->Shutdown() : side.ctx.Original<bool(__thiscall *)(void *)>(0x9984f3)(client));
                    made.Dump();
                }
                if ((i & 1) != 0) side.Log("%d", side.Code<bool(__thiscall *)(rzftp::cRZFTPClient *)>(0x99783a)(client));
                const cRZString url("ftp://host/file");
                side.Code<uint32_t(__thiscall *)(void *, const cRZString *, const cRZString *, uint32_t)>(0x994c60)(client, &url, nullptr, 1);
                delete client->mWorker; // as its thread would
                client->mWorker = nullptr;
                if ((i & 2) != 0) client->SetTarget(&target); // let go of at the end when started
            });
        }
        for (int how = 0; how < 4; ++how) { // on the heap: flags 0 and 1, Destroy, the last Release
            Compare(ctx, "ftp object freed, case " + std::to_string(how), [&](Side &side) {
                using Deleting = void *(__thiscall *)(void *, uint32_t);
                SideFTP made(side, viaHooks); // for its table
                void *heap = ::operator new(sizeof(rzftp::cRZFTPClient));
                rzftp::cRZFTPClient *client = made.Build(heap);
                client->AddRef();
                difftest::FreeRecorder frees;
                if (how < 2) SlotCode<Deleting>(client, 4)(client, how);
                else if (how == 2) client->Destroy();
                else client->Release();
                frees.Stop();
                const bool freed = frees.Freed(heap);
                side.Log("freed %d", freed);
                if (!freed) ::operator delete(heap);
            });
        }
    }
}

// The worker's reports, 0x99580e and 0x9980f2.
DIFF_TEST(HTTPClient_FTPProgress, 0x99580e)
{
    const World world;
    const svcfx::AllocatorScope allocator; // the messages' blocks
    for (const bool viaHooks : {false, true}) {
        for (int i = 0; i < 8; ++i) {
            for (const uint32_t total : {0u, 1u, 400u}) {
                Compare(ctx, "ftp progress, case " + std::to_string(i) + " of " + std::to_string(total), [&](Side &side) {
                    FTPListener target;
                    SideFTP made(side, viaHooks);
                    rzftp::cRZFTPTransfer transfer;
                    rzftp::cRZFTPWorker worker;
                    target.mClient = made.client;
                    target.mTransfer = &transfer;
                    if ((i & 1) == 0) made.client->SetTarget(&target);
                    if ((i & 2) == 0) made.client->mWorker = &worker;
                    if ((i & 4) == 0) worker.mCurrent = &transfer;
                    for (const uint32_t type : {rzftp::cRZFTPClient::kMessageBytes, 0x5738692eu}) {
                        cRZMessage2Standard message;
                        message.SetType(type);
                        message.SetData2(200);
                        message.SetData3(total);
                        side.Log("handled %d", made.client->DoMessage(static_cast<cIGZMessage2Standard *>(&message)));
                    }
                    cRZTransferProgress progress = {1, total, 77};
                    side.Code<void(__thiscall *)(void *, void *, void *)>(0x9980f2)(made.client, &transfer, &progress);
                    made.client->mWorker = nullptr;
                    made.client->SetTarget(nullptr);
                });
            }
        }
    }
}

} // namespace
