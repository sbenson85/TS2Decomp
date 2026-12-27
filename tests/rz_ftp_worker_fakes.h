#pragma once
// The network as a cRZFTPClient's worker sees it: Winsock's functions in the image's import slots, which the sockets of both
// sides call, with a made-up FTP server behind them, the name lookup and the clock. Everything the fakes answer is drawn from one
// random sequence, the same on both sides as long as their calls are, and every call is logged.
#include "rz_name_lookup_fakes.h" // first: winsock2.h
#include "rz_net_socket_fakes.h"
#include "rz_http_client_fakes.h"
#include "ts_services_fixture.h"

#include "rz/cRZCallbackTimer.h"
#include "rz/cRZFTPClientLowLevel.h"
#include "rz/cRZFile.h"
#include "rz/cRZHTTPFtpClient.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZNetSocket.h"

#include <algorithm>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace ftpfx {

using namespace wwwfx;
using Client = rzftp::cRZFTPClient;
using Connection = rzftp::cRZFTPClientLowLevel;
using Transfer = rzftp::cRZFTPTransfer;
using Worker = rzftp::cRZFTPWorker;

// What the server and the wire do. Faults and interruptions are per 1000 calls.
struct Network {
    explicit Network(uint32_t seed) : rng(seed) { current = this; }
    ~Network() { current = nullptr; }
    static inline Network *current = nullptr;

    struct Socket {
        bool connected = false, listening = false;
        bool closing = false; // the server closes the connection once `incoming` is read
        std::string incoming; // sent by the server, on its way
    };

    bool Fault(int kind)
    {
        if (faults == 0 || Below(rng, 1000) >= faults) return false;
        error = kind;
        gSide->Log("  fails with %d", kind);
        return true;
    }
    // Another thread may tell the worker something at any time.
    void OtherThreads()
    {
        if (worker == nullptr || interruptions == 0 || Below(rng, 1000) >= interruptions) return;
        const uint32_t what = Below(rng, 4);
        if (what <= 1) worker->mAbort = true;
        if (what >= 1) worker->mStop = true;
        if (what == 3) worker->mHoldCount = 1;
        gSide->Log("(interrupted: abort %d stop %d hold %d)", worker->mAbort, worker->mStop, worker->mHoldCount);
    }
    Socket *Find(SOCKET handle)
    {
        const auto found = sockets.find(handle);
        return found != sockets.end() ? &found->second : nullptr;
    }
    SOCKET Add() { return sockets.emplace(nextHandle += 4, Socket{}).first->first; }
    // How far the connection says it is.
    void Watch() const
    {
        if (watched == nullptr) return;
        gSide->Log("  state %u command %u steps %u %u modes %u %u async %d", watched->mState, watched->mCommand, watched->mConnectStep,
                   watched->mTransferStep, watched->mWantedMode, watched->mMode, watched->mAsyncRunning);
        if (watched->mTransferStep == Connection::kTransferReply && watched->mBytesTransferred != 0) LogFile(watched->mLocalPath);
    }
    // Whether the connection still has the file open, which it shares for reading only; once closed, all of it is there.
    static void LogFile(const std::string &path)
    {
        const HANDLE file = CreateFileA(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                        OPEN_EXISTING, 0, nullptr);
        if (file == INVALID_HANDLE_VALUE) {
            gSide->Log(GetLastError() == ERROR_SHARING_VIOLATION ? "  the file is open" : "  no file");
            return;
        }
        gSide->Log("  the file is closed, %u bytes", GetFileSize(file, nullptr));
        CloseHandle(file);
    }
    // What the server got: it acts on each whole line.
    void Heard(Socket &from, const char *data, size_t size)
    {
        heard.append(data, size);
        for (size_t end; (end = heard.find('\n')) != std::string::npos;) {
            const std::string command = heard.substr(0, end + 1);
            heard.erase(0, end + 1);
            if (answer) answer(*this, from, command);
        }
    }

    Rng rng;
    uint32_t faults = 0, interruptions = 0;
    uint32_t pieceSize = 0x800; // the most that one call moves
    Worker *worker = nullptr;
    const Connection *watched = nullptr;
    std::string greeting = "220 ready\r\n";
    std::function<void(Network &, Socket &, const std::string &)> answer; // a command: its reply goes to `incoming`
    bool fileOnItsWay = false; // the server connects to the listening socket
    bool breaksOff = false;    // it does not close the data connection
    std::string file;

    std::map<SOCKET, Socket> sockets; // those open
    SOCKET nextHandle = 0x100;
    std::string heard;
    int error = 0; // Winsock's last
};

inline int WSAAPI FakeLastError()
{
    const int error = Network::current != nullptr ? Network::current->error : 0;
    return error != 0 ? error : WSAHOST_NOT_FOUND;
}
inline SOCKET WSAAPI FakeSocket(int family, int type, int protocol)
{
    const difftest::NotCounted bookkeeping;
    gSide->Log("socket %d %d %d", family, type, protocol);
    Network::current->Watch();
    return Network::current->Fault(WSAEMFILE) ? INVALID_SOCKET : Network::current->Add();
}
inline int WSAAPI FakeCloseSocket(SOCKET handle)
{
    const difftest::NotCounted bookkeeping;
    gSide->Log("closesocket %x, there %d", static_cast<uint32_t>(handle), Network::current->Find(handle) != nullptr);
    Network::current->Watch();
    Network::current->sockets.erase(handle);
    return Network::current->Fault(WSAENETDOWN) ? SOCKET_ERROR : 0;
}
inline std::string AddressText(const sockaddr *address)
{
    const auto &in = *reinterpret_cast<const sockaddr_in *>(address);
    char text[48];
    std::snprintf(text, sizeof text, "%u %08lx:%04x", in.sin_family, in.sin_addr.s_addr, in.sin_port);
    return text;
}
inline int WSAAPI FakeBind(SOCKET handle, const sockaddr *address, int size)
{
    const difftest::NotCounted bookkeeping;
    gSide->Log("bind %x to %s (%d)", static_cast<uint32_t>(handle), AddressText(address).c_str(), size);
    return Network::current->Fault(WSAEADDRINUSE) ? SOCKET_ERROR : 0;
}
inline int WSAAPI FakeListen(SOCKET handle, int backlog)
{
    const difftest::NotCounted bookkeeping;
    gSide->Log("listen %x %d", static_cast<uint32_t>(handle), backlog);
    if (Network::current->Fault(WSAEADDRINUSE)) return SOCKET_ERROR;
    if (Network::Socket *socket = Network::current->Find(handle)) socket->listening = true;
    return 0;
}
inline int WSAAPI FakeConnect(SOCKET handle, const sockaddr *address, int)
{
    const difftest::NotCounted bookkeeping;
    Network &net = *Network::current;
    gSide->Log("connect %x to %s", static_cast<uint32_t>(handle), AddressText(address).c_str());
    Network::current->Watch();
    net.OtherThreads();
    if (net.Fault(Below(net.rng, 2) == 0 ? WSAECONNREFUSED : WSAEWOULDBLOCK)) return SOCKET_ERROR;
    if (Network::Socket *socket = net.Find(handle)) {
        socket->connected = true;
        socket->incoming = net.greeting;
    }
    return 0;
}
inline SOCKET WSAAPI FakeAccept(SOCKET handle, sockaddr *from, int *size)
{
    const difftest::NotCounted bookkeeping;
    Network &net = *Network::current;
    const Network::Socket *listener = net.Find(handle);
    gSide->Log("accept %x, listening %d, size %d", static_cast<uint32_t>(handle), listener != nullptr && listener->listening, *size);
    if (net.Fault(Below(net.rng, 2) == 0 ? WSAECONNRESET : WSAEWOULDBLOCK)) return INVALID_SOCKET;
    if (!std::exchange(net.fileOnItsWay, false)) { // it would wait for good
        net.error = WSAEINTR;
        return INVALID_SOCKET;
    }
    sockaddr_in server{};
    server.sin_family = AF_INET;
    server.sin_addr.s_addr = 0x0100000a;
    server.sin_port = 0x1400;
    std::memcpy(from, &server, sizeof server);
    const SOCKET made = net.Add();
    Network::Socket &data = *net.Find(made);
    data.connected = true;
    data.closing = !net.breaksOff;
    data.incoming = net.file;
    return made;
}
inline int NameOf(const char *call, SOCKET handle, sockaddr *address)
{
    const difftest::NotCounted bookkeeping;
    gSide->Log("%s %x", call, static_cast<uint32_t>(handle));
    if (Network::current->Fault(WSAENOTCONN)) return SOCKET_ERROR;
    sockaddr_in name{};
    name.sin_family = AF_INET;
    name.sin_addr.s_addr = 0x8f0200c0; // 192.0.2.143
    name.sin_port = static_cast<uint16_t>(0xc4e1 + handle);
    std::memcpy(address, &name, sizeof name);
    return 0;
}
inline int WSAAPI FakeGetSockName(SOCKET handle, sockaddr *address, int *) { return NameOf("getsockname", handle, address); }
inline int WSAAPI FakeGetPeerName(SOCKET handle, sockaddr *address, int *) { return NameOf("getpeername", handle, address); }
inline int WSAAPI FakeSelect(int, fd_set *read, fd_set *write, fd_set *, const timeval *timeout)
{
    const difftest::NotCounted bookkeeping;
    Network &net = *Network::current;
    const long seconds = timeout != nullptr ? timeout->tv_sec : -1;
    gSide->Log("select %x %d for %ld.%06ld", read != nullptr && read->fd_count != 0 ? static_cast<uint32_t>(read->fd_array[0]) : 0,
               write != nullptr, seconds, timeout != nullptr ? timeout->tv_usec : 0);
    Network::current->Watch();
    net.OtherThreads();
    if (net.Fault(WSAENOTSOCK)) return SOCKET_ERROR;
    if (write != nullptr) return 1;
    const Network::Socket *socket = net.Find(read->fd_array[0]);
    if (socket != nullptr && (!socket->incoming.empty() || socket->closing)) return 1;
    read->fd_count = 0; // the time is over
    if (seconds > 0) StillClock::now += static_cast<uint32_t>(seconds);
    return 0;
}
inline int WSAAPI FakeFDIsSet(SOCKET handle, fd_set *set) { return set->fd_count != 0 && set->fd_array[0] == handle; }
inline int WSAAPI FakeRecv(SOCKET handle, char *buffer, int size, int flags)
{
    const difftest::NotCounted bookkeeping;
    Network &net = *Network::current;
    gSide->Log("recv %x %d %d", static_cast<uint32_t>(handle), size, flags);
    net.OtherThreads();
    if (net.Fault(Below(net.rng, 2) == 0 ? WSAECONNRESET : WSAEWOULDBLOCK)) return SOCKET_ERROR;
    Network::Socket *socket = net.Find(handle);
    if (socket == nullptr || (socket->incoming.empty() && !socket->closing)) {
        net.error = socket == nullptr ? WSAENOTSOCK : WSAEWOULDBLOCK;
        return SOCKET_ERROR;
    }
    const uint32_t most = (std::min)({static_cast<uint32_t>(size), net.pieceSize, static_cast<uint32_t>(socket->incoming.size())});
    if (most == 0) return 0;
    const uint32_t received = Below(net.rng, 3) != 0 ? most : 1 + Below(net.rng, most);
    std::memcpy(buffer, socket->incoming.data(), received);
    socket->incoming.erase(0, received);
    return static_cast<int>(received);
}
inline int WSAAPI FakeSend(SOCKET handle, const char *data, int size, int flags)
{
    const difftest::NotCounted bookkeeping;
    Network &net = *Network::current;
    gSide->Log("send %x flags %d", static_cast<uint32_t>(handle), flags);
    Network::current->Watch();
    gSide->Text("  text", std::string(data, size));
    net.OtherThreads();
    if (net.Fault(Below(net.rng, 2) == 0 ? WSAECONNRESET : WSAEWOULDBLOCK)) return SOCKET_ERROR;
    Network::Socket *socket = net.Find(handle);
    if (socket == nullptr || !socket->connected) {
        net.error = WSAENOTCONN;
        return SOCKET_ERROR;
    }
    const int taken = net.faults != 0 && Below(net.rng, 40) == 0 ? static_cast<int>(Below(net.rng, size + 1)) : size;
    if (taken != size) gSide->Log("  takes %d", taken);
    net.Heard(*socket, data, taken);
    return taken;
}

struct SocketImports {
    ImportFake peerName{0xd9a658, Code(&FakeGetPeerName)};
    ImportFake sockName{0xd9a65c, Code(&FakeGetSockName)};
    ImportFake connect{0xd9a664, Code(&FakeConnect)};
    ImportFake listen{0xd9a66c, Code(&FakeListen)};
    ImportFake send{0xd9a680, Code(&FakeSend)};
    ImportFake select{0xd9a690, Code(&FakeSelect)};
    ImportFake bind{0xd9a694, Code(&FakeBind)};
    ImportFake accept{0xd9a698, Code(&FakeAccept)};
    ImportFake isSet{0xd9a69c, Code(&FakeFDIsSet)};
    ImportFake lastError{0xd9a6a0, Code(&FakeLastError)};
    ImportFake socket{0xd9a6ac, Code(&FakeSocket)};
    ImportFake closeSocket{0xd9a6b0, Code(&FakeCloseSocket)};
    ImportFake recv{0xd9a6c0, Code(&FakeRecv)};
};

// The timer that ends a stream socket's Connect (tests/rz_net_socket_fx.h has it run): only that it is started.
inline bool __fastcall StandStartOnce(cRZCallbackTimer *, void *, uint32_t delay, cIGZUnknown *holder)
{
    const difftest::NotCounted bookkeeping;
    gSide->Log("timer: once, after %u, holder %d", delay, holder != nullptr);
    return true;
}

// cRZFile::Write on both sides. While `gWritesLeft` is not negative, that many calls work and the others fail.
inline int gWritesLeft = -1;
inline bool __fastcall StandWrite(cRZFile *file, void *, const void *data, uint32_t size)
{
    if (gWritesLeft == 0) return StandNoTransfer(file, nullptr, nullptr, size);
    if (gWritesLeft > 0) --gWritesLeft;
    gSide->Log("file: %u bytes", size);
    uint32_t written = size;
    return file->WriteWithCount(data, written);
}

inline hostent *WSAAPI FakeHostByName(const char *name)
{
    hostent *const found = StandHostByName(name);
    if (Network::current != nullptr) Network::current->Watch();
    return found;
}

// What the tests stand in for.
struct FTPWorld {
    const World world;
    const LookupImports lookupImports;
    const ImportFake hostByName{0xd9a6a8, Code(&FakeHostByName)};
    const SocketImports socketImports; // after those: WSAGetLastError is the sockets'
    const ImportFake threadId{0xd9a194, Code(&::GetCurrentThreadId)}; // the original keeps it in the log's globals
    const sockfx::TimerGlobals timers;
    const shape::StandIn startOnce{0x9cd249, shape::OurVirtualBody<cRZCallbackTimer>(&cRZCallbackTimer::StartOnce), &StandStartOnce};
    const StillClock clock;
    const WideFunctions files;
    const svcfx::AllocatorScope allocator;
    const LoggedLocks locks;
    const shape::StandIn write{0x1c3bec, shape::OurVirtualBody<cRZFile>(&cRZFile::Write), &StandWrite};
    LookupState lookups;

    void Reset()
    {
        StillClock::now = StillClock::kStart;
        lookups.Reset();
        gStarted.clear();
        gWritesLeft = -1;
    }
};

// ---- the server -----------------------------------------------------------------------------------------------------

inline std::string Letters(Rng &rng, uint32_t size)
{
    std::string text(size, ' ');
    uint32_t value = rng();
    for (char &c : text) c = static_cast<char>('a' + (value = value * 69069 + 1) % 26);
    return text;
}

// A reply as servers write them, `odd` times in 100 with something else about it.
inline std::string Reply(Rng &rng, const std::string &code, const std::string &text, uint32_t odd)
{
    const std::string last = code + " " + text + "\r\n";
    if (Below(rng, 100) >= odd) return last;
    switch (Below(rng, 12)) {
    case 0: return code + "-" + text + "\r\n" + code + "-more\r\n" + last;
    case 1: return code + "-" + text + "\r\n    and more\r\n" + last; // the line between is taken for the last
    case 2: return code + "-" + text + "\r\n---- more\r\n" + last;
    case 3: return "1" + Letters(rng, 2) + " wait\r\n120 soon\r\n" + last;
    case 4: return code + " " + text + "\n";
    case 5: return code + " " + text + "  \r \r\n";
    case 6: return "\r\n" + last;
    case 7: return Pick(rng, {"ok\r\n", "2\r\n", " \n", "-\r\n", "20\r\n"}) + last;
    case 8: return code + "\r\n";
    case 9: return code + " " + Letters(rng, 100 + Below(rng, 500)) + "\r\n";
    case 10: return code + " no line end";
    default: return "";
    }
}

// In how many of 100 cases it does not do what it is told, or replies oddly.
struct ServerManners {
    uint32_t refuses = 0, odd = 0;
};

inline void AnswerFTP(Network &net, Network::Socket &control, const std::string &command, ServerManners manners)
{
    Rng &rng = net.rng;
    const bool refused = Below(rng, 100) < manners.refuses;
    const auto reply = [&](const char *code, const std::string &text) { control.incoming += Reply(rng, code, text, manners.odd); };
    const auto verb = [&command](const char *text) { return command.compare(0, 4, text) == 0; };
    if (verb("USER")) {
        if (refused) reply(Pick(rng, {"530", "421", "230", "332", "431"}), "no");
        else reply("331", "password please");
    } else if (verb("PASS")) {
        if (refused) reply(Pick(rng, {"530", "421", "332", "332", "202"}), "no");
        else reply("230", "logged in");
    } else if (verb("ACCT")) {
        reply(refused ? Pick(rng, {"530", "421", "331"}) : "230", "account");
    } else if (verb("SYST")) {
        static const char *const kSystems[] = {"UNIX Type: L8", "Windows_NT", "WINDOWS NT Type: L8", "MultiNet Unix", "VMS V7", "PC Type: L8", "x"};
        if (refused) reply(Pick(rng, {"502", "421", "331"}), "unknown");
        else reply("215", Pick(rng, kSystems));
    } else if (verb("TYPE") || verb("PORT")) {
        reply(refused ? Pick(rng, {"504", "421", "350", "099"}) : "200", "done");
    } else if (verb("RETR")) {
        if (refused) {
            reply(Pick(rng, {"550", "425", "226", "350"}), "no such file");
            return;
        }
        reply(Pick(rng, {"150", "125"}), "here it comes");
        net.fileOnItsWay = true;
        if (Below(rng, 100) >= manners.odd / 4) reply(Below(rng, 100) < manners.refuses ? "426" : "226", "all of it");
    } else if (verb("QUIT")) {
        reply("221", "bye");
        control.closing = true;
    } else {
        reply("500", "what?");
    }
}

inline uint32_t FileSize(Rng &rng)
{
    switch (Below(rng, 8)) {
    case 0: return 0;
    case 1: return 0x3fff + Below(rng, 3); // told of from 0x4000 on
    case 2: return 0x7fff + Below(rng, 0x6000);
    default: return 1 + Below(rng, 0x1200);
    }
}

inline std::string PathOnly(const std::string &path) // without the sandbox's own
{
    const std::string sandbox = SandboxFile("");
    return path.compare(0, sandbox.size(), sandbox) == 0 ? "<sandbox>" + path.substr(sandbox.size()) : path;
}

// The text of a file in the sandbox, which is then removed.
inline void TakeFile(Side &side, const std::string &path)
{
    const difftest::NotCounted bookkeeping;
    if (path.empty() || path.back() == '\\' || !FileThere(path)) return;
    side.Text("content", FileText(path));
    RemoveFile(path);
}

// ---- one connection ---------------------------------------------------------------------------------------------------

struct ConnectionTarget : FakeTarget {
    ConnectionTarget() : FakeTarget("listener") {}
    void Received(cIGZMessage2Standard *message) override
    {
        gSide->Log("  %u %u %u from it %d", message->GetVoid1() == connection ? 0 : message->GetData1(), message->GetData2(),
                   message->GetData3(), message->GetVoid1() == connection);
        gSide->Log("  state %u command %u steps %u %u async %d bytes %u", connection->mState, connection->mCommand, connection->mConnectStep,
                   connection->mTransferStep, connection->mAsyncRunning, connection->mBytesTransferred);
    }
    const Connection *connection = nullptr;
};

// A connection built by the side's constructor over noise. `viaHooks`: ours with the image's table, our hook rows in it.
struct SideConnection {
    Side &side;
    Noise<Connection> memory;
    hookedtable::HookedTable hooked{Connection::kVTable, 5};
    Connection *connection;

    explicit SideConnection(Side &on, bool viaHooks = false) : side(on) { connection = Build(memory.bytes, viaHooks); }
    Connection *Build(void *at, bool viaHooks)
    {
        auto *built = side.Code<Connection *(__thiscall *)(void *)>(0x994814)(at);
        if (side.ours && viaHooks) *reinterpret_cast<uint32_t *>(built) = hooked.Word();
        return built;
    }
    void Destroy()
    {
        side.Code<void(__thiscall *)(Connection *)>(0x994ad5)(connection);
        connection = nullptr;
    }
    ~SideConnection()
    {
        if (connection != nullptr) Destroy();
    }
    Connection *operator->() const { return connection; }

    template <class R, class... A> R Call(uint32_t rva, A... arguments)
    {
        return side.Code<R(__thiscall *)(Connection *, A...)>(rva)(connection, arguments...);
    }

    void Dump(const char *name, cRZNetStreamSocket &socket)
    {
        const cRZSocketAddress &local = socket.mLocalAddress, &remote = socket.mRemoteAddress;
        side.Log("%s: handle %x state %d bound %d error %d type %d %d %d", name, static_cast<uint32_t>(socket.mHandle), socket.mState,
                 socket.mBound, socket.GetError(), socket.mFamily, socket.mType, socket.mProtocol);
        // The original's constructor (0x998b19) sets the family alone.
        for (const cRZSocketAddress *address : {&local, &remote}) {
            if (address->mFamily == 0) side.Log("  no address");
            else side.Log("  address %u %04x %04x%04x", address->mFamily, address->mPort, address->mAddress[1], address->mAddress[0]);
        }
    }
    void Dump()
    {
        Connection &c = *connection;
        side.Log("connection: refs %u 8 %u system %u modes %u %u 18 %d start %u timeout %u bytes %u target %d", c.mRefCount, c.mUnused8,
                 c.mServerSystem, c.mWantedMode, c.mMode, c.mUnused18, c.mStartTime, c.mTimeout, c.mBytesTransferred,
                 c.mTarget != nullptr);
        side.Log("port %04x initialized %d 228 %u state %u command %u steps %u %u async %d %d argument %d b18 %u", c.mPort, c.mInitialized,
                 c.mUnused228, c.mState, c.mCommand, c.mConnectStep, c.mTransferStep, c.mAsync, c.mAsyncRunning,
                 c.mLocalArgument != nullptr, c.mListingArgument);
        side.Log("address: %u %04x %08x %u %u", c.mAddress.mFamily, c.mAddress.mPort, c.mAddress.mAddress, c.mAddress.mPadding[0],
                 c.mAddress.mPadding[1]);
        for (const cRZString *text : {&c.mUser, &c.mPassword, &c.mAccount, &c.mHost, &c.mAddress.mHostName, &c.mArgument, &c.mSecondArgument}) {
            side.Text("text", *text);
        }
        for (const std::string *text : {&c.mCommandText, &c.mRemotePath, &c.mReply, &c.mCurrentDirectory}) side.Text("text", *text);
        side.Text("local path", PathOnly(c.mLocalPath));
        side.Text("buffer", c.mBuffer);
        side.Log("received %u", c.mReceivedSize);
        side.Text("received", std::string(c.mReceived, sizeof c.mReceived)); // what is over, too
        Dump("control", c.mControl);
        Dump("listener", c.mListener);
        Dump("data", c.mData);
    }
};

// ---- the client -------------------------------------------------------------------------------------------------------

// A client built by the side's constructor.
struct SideFTPClient {
    Side &side;
    Noise<Client> memory;
    Client *client;

    explicit SideFTPClient(Side &on) : side(on), client(on.Code<Client *(__thiscall *)(void *)>(0x99477f)(memory.bytes)) {}
    ~SideFTPClient() { side.Code<void(__thiscall *)(Client *)>(0x994a69)(client); }
    template <class R, class... A> R Call(uint32_t rva, A... arguments)
    {
        return side.Code<R(__thiscall *)(Client *, A...)>(rva)(client, arguments...);
    }
};

inline void Dump(Side &side, const Transfer &transfer)
{
    side.Log("transfer %u: status %u start %u progress %u data %u", transfer.mId, transfer.mStatus, transfer.mStartTime, transfer.mProgress,
             transfer.mUserData);
    side.Text("url", transfer.mUrl);
    side.Text("file", PathOnly(transfer.mFile.mString));
}

} // namespace ftpfx
