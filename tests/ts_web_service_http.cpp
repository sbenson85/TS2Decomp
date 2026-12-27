// What cTSWebService needs of the HTTP classes under it: cRZHTTPPing at work, the client's transactions looked up by id,
// and the messages' base64 and body files.
//
// No network: the Winsock functions the ping calls are replaced in the image's import table, which our code calls
// through too, and no thread is started (ts_web_service_fakes.h). The timer the original's socket makes for a connection
// with a time limit (0x999bf7) is stubbed out: the ping gives none (0x9926ba), so the timer never starts.
//
// Narrowings:
//  - 0x9924e5 (the ping's Job): it makes the address's family (0x9924f0 calls 0x998b19) and the host's name and leaves the
//    other members as they were; ours clears them (DEVIATION(init)): only the members the caller sets are compared.
#include "ts_web_service_fakes.h"

#include "rz/PathFileOps.h"
#include "rz/WinApiTables.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {

using namespace webfx;

// ---- the ping ----

// The network as the ping sees it.
struct Network {
    bool hasSocket = true, connects = true, resolves = true;
    static inline Network *current = nullptr;

    struct Import {
        void **slot;
        void *before;
        Import(uint32_t rva, const void *function) : slot(GameAddress<void *>(rva)), before(*slot)
        {
            DWORD old;
            VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &old);
            *slot = const_cast<void *>(function);
        }
        ~Import() { *slot = before; }
        Import(const Import &) = delete;
        Import &operator=(const Import &) = delete;
    };
    Import connect_{0xd9a664, reinterpret_cast<const void *>(&Connect)};
    Import bind_{0xd9a694, reinterpret_cast<const void *>(&Bind)};
    Import lastError{0xd9a6a0, reinterpret_cast<const void *>(&LastError)};
    Import getHostByName{0xd9a6a8, reinterpret_cast<const void *>(&GetHostByName)};
    Import socket_{0xd9a6ac, reinterpret_cast<const void *>(&Socket)};
    Import closeSocket{0xd9a6b0, reinterpret_cast<const void *>(&CloseSocket)};
    Import inetAddr{0xd9a6b4, reinterpret_cast<const void *>(&InetAddr)};
    // The time a connection takes.
    shape::StandIn elapsed{0x1c9256, &cRZStopwatch::Elapsed, &Elapsed};

    Network() { current = this; }
    ~Network() { current = nullptr; }

    static void LogAddress(const char *what, uint32_t handle, const void *address, int size)
    {
        const auto *words = static_cast<const uint16_t *>(address);
        uint32_t host;
        std::memcpy(&host, words + 2, sizeof host);
        gSide->Log("%s(%x, family %u port %04x address %08x, %d)", what, handle, words[0], words[1], host, size);
    }
    static uint32_t __stdcall Socket(int family, int type, int protocol)
    {
        gSide->Log("socket(%d, %d, %d)", family, type, protocol);
        return current->hasSocket ? 0x77u : 0xffffffffu;
    }
    static int __stdcall Bind(uint32_t handle, const void *address, int size)
    {
        LogAddress("bind", handle, address, size);
        return handle == 0xffffffff ? -1 : 0;
    }
    static int __stdcall Connect(uint32_t handle, const void *address, int size)
    {
        LogAddress("connect", handle, address, size);
        return current->connects && handle != 0xffffffff ? 0 : -1;
    }
    static int __stdcall CloseSocket(uint32_t handle)
    {
        gSide->Log("closesocket(%x)", handle);
        return 0;
    }
    static int __stdcall LastError()
    {
        gSide->Log("WSAGetLastError()");
        return 10061;
    }
    static uint32_t __stdcall InetAddr(const char *text)
    {
        unsigned a, b, c, d;
        if (std::sscanf(text, "%u.%u.%u.%u", &a, &b, &c, &d) != 4) return 0xffffffff;
        return a | b << 8 | c << 16 | d << 24;
    }
    struct HostEntry {
        char *name;
        char **aliases;
        short addressType, length;
        char **addresses;
    };
    static const HostEntry *__stdcall GetHostByName(const char *name)
    {
        gSide->Log("gethostbyname(%s)", name);
        static uint32_t address = 0x04030201;
        static char *addresses[] = {reinterpret_cast<char *>(&address), nullptr};
        static const HostEntry entry = {nullptr, nullptr, 2, 4, addresses};
        return current->resolves ? &entry : nullptr;
    }
    static uint32_t __fastcall Elapsed(const cRZStopwatch *) { return 1234; }

    // The original's socket makes a timer for a connection's time limit; the ping sets no limit, so it is never started.
    static void *__fastcall NoTimer(void *timer) { return timer; }
    shape::CodePatch timerConstructor{0x9ccf32, reinterpret_cast<const void *>(&NoTimer)};
    shape::CodePatch timerDestructor{0x9ccfa9, reinterpret_cast<const void *>(&NoTimer)};
};

struct PingTarget : FakeTarget {
    void Received(cIGZMessage2Standard *message) override
    {
        const auto *job = static_cast<const cRZHTTPPing::Job *>(message->GetVoid3());
        gSide->Log("  ping %p connected %u number %u", message->GetVoid1(), message->GetData2(), job->mId);
        gSide->Text("  host", job->mAddress.mHostName);
        gSide->Log("  elapsed %u", *job->mElapsed);
    }
};

const char *const kHosts[] = {"www.ea.com", "www.ea.com:8080", "host:", "host:x", "a:1:65537", "1.2.3.4", "1.2.3.4:90", "", ":"};

// Covers 0x9925f0 0x992714 0x99264d
DIFF_TEST(HTTPPing_Ping, 0x9925f0)
{
    Services world;
    const Threads threads;
    Network network;
    for (const char *host : kHosts) {
        for (int i = 0; i < 32; ++i) {
            Compare(ctx, std::string("ping '") + host + "', case " + std::to_string(i), [&](Side &side) {
                network.hasSocket = (i & 1) == 0;
                network.connects = (i & 2) == 0;
                network.resolves = (i & 4) == 0;
                const Statics statics;
                cRZHTTPPing ping;
                const cRZString name(host);
                uint32_t id = 5, elapsed = 6;
                const bool connected = side.Code<bool(__thiscall *)(void *, const cRZString *, uint32_t *, void *, uint32_t *)>(0x9925f0)(
                    &ping, &name, (i & 8) != 0 ? nullptr : &id, nullptr, (i & 16) != 0 ? nullptr : &elapsed);
                side.Log("%d id %u elapsed %u, count %u", connected, id, elapsed, ts2_rva_10f4fc8);
                side.Text("host", name);
            });
        }
    }
}

// Covers 0x9925f0 0x992566 0x992868 0x9924e5 0x99253d
DIFF_TEST(HTTPPing_Thread, 0x992868)
{
    Services world;
    const Threads threads;
    Network network;
    for (const char *host : kHosts) {
        for (int i = 0; i < 4; ++i) {
            Compare(ctx, std::string("ping on a thread '") + host + "'", [&](Side &side) {
                network.connects = (i & 1) == 0;
                const Statics statics;
                PingTarget target;
                cRZHTTPPing ping;
                const cRZString name(host);
                uint32_t id = 0, elapsed = 9;
                side.Log("%d", side.Code<bool(__thiscall *)(void *, const cRZString *, uint32_t *, void *, uint32_t *)>(0x9925f0)(
                                   &ping, &name, &id, &target, (i & 2) != 0 ? nullptr : &elapsed));
                side.Log("id %u, references %u", id, target.mReferences);
                cRZHTTPPing::Job *job = Threads::pings.at(0);
                Threads::pings.clear();
                side.Log("job of this ping %d, of this target %d", job->mPing == &ping, job->mTarget == &target);
                job->mPing = nullptr;  // logged, so the same on both sides
                if (host[0] == '\0') { // then the address counts
                    job->mAddress.Set(0x5000, 0x01020304);
                    side.Log("family %u", job->mAddress.mFamily);
                }
                side.Log("thread %u", side.Code<uint32_t(__stdcall *)(void *)>(0x992868)(job));
                side.Log("elapsed %u, references %u", elapsed, target.mReferences);
            });
        }
    }
    // Without a target nobody hears of it.
    Compare(ctx, "a thread without a target", [&](Side &side) {
        void *block = ::operator new(sizeof(cRZHTTPPing::Job));
        std::memset(block, 0x44, sizeof(cRZHTTPPing::Job));
        auto *job = side.Code<cRZHTTPPing::Job *(__thiscall *)(void *)>(0x9924e5)(block);
        side.Log("%d family %u refs %u", job == block, job->mAddress.mFamily, job->mAddress.mHostName.mRefCount);
        side.Text("host", job->mAddress.mHostName);
        job->mPing = nullptr;
        job->mElapsed = nullptr;
        job->mTarget = nullptr;
        job->mAddress.mHostName.mString = "a host whose name is a long one";
        side.Log("thread %u", side.Code<uint32_t(__stdcall *)(void *)>(0x992868)(job));
    });
    Compare(ctx, "the job's destructor", [&](Side &side) {
        for (const uint32_t flags : {0u, 1u}) {
            void *block = ::operator new(sizeof(cRZHTTPPing::Job));
            auto *job = side.Code<cRZHTTPPing::Job *(__thiscall *)(void *)>(0x9924e5)(block);
            job->mAddress.mHostName.mString = "a host whose name is a long one";
            side.Log("%d", side.Code<void *(__thiscall *)(void *, uint32_t)>(0x99253d)(job, flags) == block);
            if (flags == 0) ::operator delete(block);
        }
    });
}

// ---- the client ----

// Covers 0x98f196 0x98f21e 0x99127a
DIFF_TEST(HTTPClient_Transactions, 0x98f196)
{
    Services world;
    const Threads threads;
    for (int i = 0; i < 3; ++i) {
        Compare(ctx, "transactions, case " + std::to_string(i), [&](Side &side) {
            cRZHTTPClient client;
            side.Code<void(__thiscall *)(void *, uint32_t)>(0x99127a)(&client, 0xdeadbeef);
            side.Log("timeout %x", client.mTimeoutSeconds);
            for (const uint32_t id : {3u, 4u, 9u, 4u}) {
                cRZHTTPTransaction transaction;
                transaction.mId = id;
                transaction.mUserData = reinterpret_cast<void *>(100 + client.mQueue.size());
                transaction.mUploadSize = id;
                client.mQueue.push_back(transaction);
            }
            cRZHTTPWorker worker;
            cRZHTTPTransaction current;
            current.mId = 7;
            current.mUserData = reinterpret_cast<void *>(70);
            if (i > 0) client.mWorker = &worker;
            if (i > 1) worker.mCurrent = &current;
            for (uint32_t id = 0; id < 11; ++id) {
                auto *found = &current;
                const bool has = side.Code<bool(__thiscall *)(void *, uint32_t, cRZHTTPTransaction **)>(0x98f196)(&client, id, &found);
                side.Log("%u: %d %p", id, has, found != nullptr ? found->mUserData : nullptr);
                cRZHTTPTransaction copy;
                copy.mUserData = nullptr;
                const bool copied = side.Code<bool(__thiscall *)(void *, uint32_t, cRZHTTPTransaction *)>(0x98f21e)(&client, id, &copy);
                side.Log("copy %d: %u %p %u", copied, copy.mId, copy.mUserData, copy.mUploadSize);
            }
            client.mWorker = nullptr;
            client.mQueue.clear();
        });
    }
}

// ---- the messages ----

// Covers 0x98ed9b
DIFF_TEST(HTTPMessage_Base64, 0x98ed9b)
{
    std::mt19937 rng(9);
    std::vector<uint8_t> data(600);
    for (uint8_t &byte : data) byte = static_cast<uint8_t>(rng());
    for (uint32_t size = 0; size < 260; ++size) {
        const uint8_t *from = data.data() + Below(rng, 200);
        Compare(ctx, "base64 of " + std::to_string(size), [&](Side &side) {
            std::string text(600, '#');
            uint32_t length = 77;
            side.Log("%d", side.Code<bool(__cdecl *)(const uint8_t *, uint32_t, char *, uint32_t *)>(0x98ed9b)(from, size, text.data(), &length));
            side.Log("length %u", length);
            side.Text("text", text.substr(0, 390));
            side.Text("rest", text.substr(390));
        });
    }
}

// The system's temporary directory: the sandbox's.
// Covers 0x98f440
DIFF_TEST(HTTPMessage_MakeBodyFile, 0x98f440)
{
    Services world;
    PrepareTimeZone(ctx);
    for (uint32_t taken = 0; taken < 4; ++taken) {
        for (const char *extension : {"", ".txt"}) {
            Compare(ctx, "a new file, " + std::to_string(taken) + " taken", [&](Side &side) {
                WithinOneSecond(side, [&](uint32_t now) {
                    const std::string directory = SandboxFile("web\\");
                    const auto name = [&](uint32_t number) { return directory + std::to_string(number) + extension; };
                    for (uint32_t i = 0; i < taken; ++i) MakeFile(name(now - i));
                    const cRZString first(directory), second(extension);
                    cRZString path("before");
                    const bool made = side.Code<bool(__cdecl *)(const cRZString *, const cRZString *, cRZString *)>(0x98f440)(&first, &second, &path);
                    side.Log("%d expected %d there %d", made, path.mString == name(now - taken), FileThere(path.mString));
                    for (uint32_t i = 0; i <= taken; ++i) RemoveFile(name(now - i));
                    if (path.mString != name(now - taken)) RemoveFile(path.mString);
                });
            });
        }
    }
    Compare(ctx, "nowhere to make it", [&](Side &side) {
        const cRZString directory(SandboxFile("web\\no such directory\\")), extension(".x");
        cRZString path("before");
        side.Log("%d", side.Code<bool(__cdecl *)(const cRZString *, const cRZString *, cRZString *)>(0x98f440)(&directory, &extension, &path));
        side.Text("path", path);
    });
}

// Covers 0x98e527
DIFF_TEST(HTTPMessage_SaveBody, 0x98e527)
{
    Services world;
    TemporaryDirectory temporary;
    PrepareTimeZone(ctx);
    for (const char *url : {"http://a/b/file.htm?x.y", "http://a/b", "", "http://a/b.package"}) {
        for (const std::string &body : {std::string(), std::string("a\0body", 6), std::string(9000, 'b')}) {
            for (int i = 0; i < 4; ++i) { // in memory, in a file already, no directory, failing to write
                Compare(ctx, std::string("save the body of '") + url + "', case " + std::to_string(i), [&](Side &side) {
                    TemporaryDirectory::path = SandboxFile(i == 2 ? "web\\no such directory\\" : "web\\");
                    std::optional<shape::StandIn> stand;
                    if (i == 3) stand.emplace(0x1c3bec, shape::OurVirtualBody<cRZFile>(&cRZFile::Write), &StandNoTransfer);
                    cRZHTTPMessage message;
                    message.mUrl.mString = url;
                    message.mBody = body;
                    message.mBodyIsFile = i == 1;
                    side.Log("%d", side.Code<bool(__thiscall *)(void *)>(0x98e527)(&message));
                    side.Log("in a file %d", message.mBodyIsFile);
                    if (message.mBodyIsFile && i != 1) {
                        const size_t dot = message.mBody.rfind('.');
                        side.Log("in the directory %d", message.mBody.rfind(TemporaryDirectory::path, 0) == 0);
                        side.Text("extension", message.mBody.substr(dot));
                        side.Text("saved", FileText(message.mBody));
                    } else {
                        side.Text("body", message.mBody);
                    }
                    if (i == 1) message.mBodyIsFile = false;
                });
            }
        }
    }
}

} // namespace
