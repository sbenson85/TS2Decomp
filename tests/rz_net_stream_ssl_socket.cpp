// Differential tests for cRZNetStreamSSLSocket (src/rz/cRZNetStreamSSLSocket.*), on the fixture of the network sockets
// (tests/rz_net_socket_fx.h). OpenSSL is stood in for, the image's copy and ours alike: the fakes log their calls and answer from the
// fixture's random sequence. The BIO is a real BIO struct with the method each side gave BIO_new, whose functions are called too.
//
// Narrowings:
// - the original's Close clears the SSL also when there is none (DEVIATION(ub-fix): 0xc65402; the call at 0xc65415), a crash: without an SSL the calls that
//   close are left out, and the object goes by its destructor;
// - GetPeerName (0xc655b1) gets an empty string, as it reads past the address for another (0xc655c4); what it does with another is in cRZNetStreamSSLSocket_PeerName.
// cRZNetStreamSSLSocket over the real OpenSSL: tests/rz_openssl097d_library.cpp.
//
// The functions covered, by class:
// - cRZNetStreamSSLSocket: 0x1fc030 GetUseSSL, 0x1fc0f0 SetUseSSL, 0x37b3c3 AddRef (+4 thunk), 0x473592 AddRef (+8 thunk), 0xc650a9
//   BioWrite, 0xc650fa BioRead, 0xc6514a BioPuts, 0xc6516c BioCtrl, 0xc65203 BioCreate, 0xc65219 BioDestroy, 0xc6524c
//   cRZNetStreamSSLSocket, 0xc652b2 ~cRZNetStreamSSLSocket, 0xc65325 deleting destructor (+8 thunk), 0xc6532d the deleting destructor,
//   0xc6534f Accept, 0xc65402 Close, 0xc65440 Close (+8 thunk), 0xc65448 Connect, 0xc65511 Open, 0xc65591 OnFinalRelease, 0xc655b1
//   GetPeerName, 0xc655f7 GetSessionName, 0xc65667 Init, 0xc65681 Init (+8 thunk), 0xc65689 QueryInterface, 0xc656ab QueryInterface (+4
//   thunk), 0xc656b3 QueryInterface (+8 thunk), 0xc656bb Receive, 0xc65711 Release, 0xc6572c Release (+4 thunk), 0xc65734 Release (+8
//   thunk), 0xc6573c RestoreSession, 0xc657c2 BioShouldRetry, 0xc657f2 SaveSession, 0xc65876 SetSSL, 0xc65882 SetPeerName, 0xc658aa
//   SetManager, 0xc658bb Shutdown, 0xc658d4 Shutdown (+8 thunk), 0xc658dc Send.
#include "rz_net_socket_fx.h"

#include "rz/cRZNetStreamSSLSocket.h"

#include <openssl/bio.h>
#include <openssl/ssl.h>

namespace {

using namespace sockfx;
using Socket = cRZNetStreamSSLSocket;

const Kind kSSL{"cRZNetStreamSSLSocket", sizeof(Socket), 0xc6524c,
                [](void *memory) -> void * { return cRZNetStreamSSLSocketAdapters::Construct(memory); },
                {{0, Socket::kVTable}, {4, Socket::kStreamVTable}, {8, Socket::kSocketVTable}}};

// n the manager or none, N the string gText, L an SSL or none
const std::vector<SlotCall> kSSLCalls = {
    {0, "ip", 'b'}, {1, "", 'w'}, {3, "", 'p'}, {4, "", 'b'}, {5, "", 'b'}, {6, "", 'b'}, {7, "b", 'v'},
    {8, "", 'p'}, {9, "L", 'b'}, {10, "N", 'v'}, {11, "N", 'v'}, {12, "", 'p'}, {13, "n", 'b'},
};

constexpr uint32_t kThingsTag = 0x50f00000;

// What OpenSSL and the manager hand out.
struct Things {
    uint32_t context, ssl[2], session[2];
    BIO bio;
};
Things gThings;
cRZString gText;
const char *const kNames[] = {"", "example.com", "a-host-name-of-more-than-sixteen-letters.example.com"};

template <class T> T *Any(uint32_t &thing) { return reinterpret_cast<T *>(&thing); }

class Manager : public cIGZNetSSLManager {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return Count("manager.AddRef", ++mRefCount); }
    uint32_t Release() override { return Count("manager.Release", --mRefCount); }
    bool Init() override { return false; }
    bool Shutdown() override { return false; }
    ssl_ctx_st *GetContext() override
    {
        Note("manager.GetContext", 0);
        return OneIn(5) ? nullptr : Any<ssl_ctx_st>(gThings.context);
    }
    bool SetContext(ssl_ctx_st *) override { return false; }
    cIGZNetStreamSSLSocket *CreateSocket() override { return nullptr; }
    uint32_t GetMode() override { return 0; }
    void SetMode(uint32_t) override {}
    void SeedRandom(const void *, int32_t) override {}
    bool SetCertificateFile(const char *) override { return false; }
    ssl_session_st *GetSession(const char *name, bool take) override
    {
        Note("manager.GetSession", {TextHash(name), take});
        return OneIn(2) ? nullptr : Any<ssl_session_st>(gThings.session[0]);
    }
    bool AddSession(ssl_session_st *session, const char *name) override
    {
        Note("manager.AddSession", {NormWord(session), TextHash(name)});
        return true;
    }
    bool RemoveSession(const char *) override { return false; }
    bool FreeSession(ssl_session_st *) override { return false; }
    void ClearSessions() override {}
    void Destroy() override {}
    int mRefCount = 0;

private:
    static uint32_t Count(const char *name, int count)
    {
        Note(name, uint32_t(count));
        return uint32_t(count);
    }
};
Manager gManager;

// ---- OpenSSL --------------------------------------------------------------------------------------------------------

SSL *__cdecl StandNew(SSL_CTX *context)
{
    Note("SSL_new", NormWord(context));
    return OneIn(5) ? nullptr : Any<SSL>(gThings.ssl[1]);
}
void __cdecl StandFree(SSL *ssl) { Note("SSL_free", NormWord(ssl)); }
int __cdecl StandClear(SSL *ssl)
{
    Note("SSL_clear", NormWord(ssl));
    return 1;
}
int __cdecl StandShutdown(SSL *ssl)
{
    Note("SSL_shutdown", NormWord(ssl));
    return 0;
}
int __cdecl StandGetShutdown(const SSL *ssl)
{
    Note("SSL_get_shutdown", NormWord(ssl));
    return int(gWorld.rng() % 4);
}
long __cdecl StandCtrl(SSL *ssl, int command, long number, void *pointer)
{
    Note("SSL_ctrl", {NormWord(ssl), uint32_t(command), uint32_t(number), P(pointer)});
    return 0;
}
void __cdecl StandSetBio(SSL *ssl, BIO *read, BIO *write) { Note("SSL_set_bio", {NormWord(ssl), NormWord(read), NormWord(write)}); }
int Handshake(const char *name, SSL *ssl)
{
    Note(name, NormWord(ssl));
    return int(gWorld.rng() % 4) - 1; // -1, 0, or a success
}
int __cdecl StandConnect(SSL *ssl) { return Handshake("SSL_connect", ssl); }
int __cdecl StandAccept(SSL *ssl) { return Handshake("SSL_accept", ssl); }
int __cdecl StandRead(SSL *ssl, void *buffer, int size)
{
    Note("SSL_read", {NormWord(ssl), uint32_t(size)});
    return Receive(static_cast<char *>(buffer), size);
}
int __cdecl StandWrite(SSL *ssl, const void *data, int size)
{
    Note("SSL_write", {NormWord(ssl), BytesHash(data, size_t(size)), uint32_t(size)});
    return OneIn(3) ? int(gWorld.rng() % 2) - 1 : 1 + int(gWorld.rng() % uint32_t(size));
}
int __cdecl StandSetSession(SSL *ssl, SSL_SESSION *session)
{
    Note("SSL_set_session", {NormWord(ssl), NormWord(session)});
    return 1;
}
SSL_SESSION *__cdecl StandGetSession(SSL *ssl)
{
    Note("SSL_get1_session", NormWord(ssl));
    return OneIn(4) ? nullptr : Any<SSL_SESSION>(gThings.session[1]);
}
void __cdecl StandSessionFree(SSL_SESSION *session) { Note("SSL_SESSION_free", NormWord(session)); }
BIO *__cdecl StandBioNew(BIO_METHOD *method)
{
    Note("BIO_new", {uint32_t(method->type), TextHash(method->name), method->bgets != nullptr, method->callback_ctrl != nullptr});
    if (OneIn(5)) return nullptr;
    std::memset(&gThings.bio, 0x5a, sizeof gThings.bio);
    gThings.bio.method = method;
    gThings.bio.shutdown = 1;
    method->create(&gThings.bio);
    Note("BIO made", {uint32_t(gThings.bio.init), uint32_t(gThings.bio.num), P(gThings.bio.ptr), uint32_t(gThings.bio.flags)});
    return &gThings.bio;
}
long __cdecl StandCheckPeerName(SSL *ssl, const char *host)
{
    Note("CheckPeerName", {NormWord(ssl), TextHash(host)});
    return OneIn(3) ? X509_V_ERR_APPLICATION_VERIFICATION : X509_V_OK;
}

struct StandIns {
    shape::StandIn bioNew{0xf2e50, &BIO_new, &StandBioNew};
    shape::StandIn setBio{0xf7100, &SSL_set_bio, &StandSetBio};
    shape::StandIn read{0xf71e0, &SSL_read, &StandRead};
    shape::StandIn write{0xf7270, &SSL_write, &StandWrite};
    shape::StandIn ctrl{0xf72e0, &SSL_ctrl, &StandCtrl};
    shape::StandIn getShutdown{0xf7f90, &SSL_get_shutdown, &StandGetShutdown};
    shape::StandIn clear{0xf8010, &SSL_clear, &StandClear};
    shape::StandIn create{0xf8130, &SSL_new, &StandNew};
    shape::StandIn free{0xf8360, &SSL_free, &StandFree};
    shape::StandIn shutdown{0xf84b0, &SSL_shutdown, &StandShutdown};
    shape::StandIn accept{0xf8790, &SSL_accept, &StandAccept};
    shape::StandIn connect{0xf87d0, &SSL_connect, &StandConnect};
    shape::StandIn getSession{0xf8810, &SSL_get1_session, &StandGetSession};
    shape::StandIn sessionFree{0xf8940, &SSL_SESSION_free, &StandSessionFree};
    shape::StandIn setSession{0xf8a00, &SSL_set_session, &StandSetSession};
    shape::StandIn check{0xc64812, &netssl::CheckPeerName, &StandCheckPeerName};
};

// ---- the sequences --------------------------------------------------------------------------------------------------

uint32_t ExtraArgument(char kind, uint32_t random)
{
    switch (kind) {
    case 'n': return random % 4 == 0 ? 0u : P(static_cast<cIGZNetSSLManager *>(&gManager));
    case 'L': return random % 4 == 0 ? 0u : P(&gThings.ssl[0]);
    default: return P(static_cast<cIGZString *>(&gText));
    }
}

void Begin(void *object)
{
    auto &socket = *static_cast<Socket *>(object);
    gManager.mRefCount = 0;
    gThings = {};
    gText.mString.clear();
    drawfx::AddRange(&gThings, sizeof gThings, kThingsTag);
    drawfx::AddRange(&gManager, sizeof gManager, kThingsTag + 0x1000);
    CallSlot(&socket, 0, 13, {P(static_cast<cIGZNetSSLManager *>(&gManager))}); // as cIGZNetSSLManager::CreateSocket leaves it
}

void Fields(void *object)
{
    const auto &socket = *static_cast<const Socket *>(object);
    Note("ssl socket", {socket.mState, socket.mUseSSL, socket.mOpenedWithSSL, NormWord(socket.mSSL), NormWord(socket.mBio), socket.mCloseState,
                        NormWord(socket.mManager.Get()), TextHash(socket.mPeerName.mString.c_str()), TextHash(gText.mString.c_str())});
}

bool MayClose(void *object) { return static_cast<const Socket *>(object)->mSSL != nullptr; }

bool MayCall(void *object, const SlotCall &call, uint32_t face)
{
    const auto &socket = *static_cast<const Socket *>(object);
    const uint32_t slot = call.slot;
    if (face == 0 && (slot == 10 || slot == 11)) gText.mString = slot == 10 ? "" : kNames[gWorld.rng() % 3];
    const bool closes = face == 0 ? slot == 5 : face == 4 ? slot == 5 : slot == 4 || slot == 10;
    if (closes && socket.mSSL == nullptr) return false;
    // Open asks the manager for its context.
    return !(face == 8 && slot == 12) || socket.mManager || !socket.mUseSSL;
}

// OpenSSL calls the BIO.
void CallBioOnce(std::mt19937 &rng)
{
    BIO &bio = gThings.bio;
    BIO_METHOD &method = *bio.method;
    char buffer[40] = "a line for the peer";
    int size = int(rng() % 41);
    int word = int(rng() % 1000);
    // what earlier calls may have left
    static const int flags[] = {0, BIO_FLAGS_READ | BIO_FLAGS_SHOULD_RETRY, BIO_FLAGS_WRITE | BIO_FLAGS_SHOULD_RETRY};
    bio.flags = flags[rng() % std::size(flags)];
    bio.init = rng() % 4 != 0;
    bio.shutdown = rng() % 4 != 0;
    const uint32_t which = rng() % 8;
    Note("BIO", which);
    long result = 0;
    switch (which) {
    case 0: result = method.bwrite(&bio, rng() % 8 == 0 ? nullptr : buffer, size); break;
    case 1:
    case 2: result = method.bread(&bio, rng() % 8 == 0 ? nullptr : buffer, size); break;
    case 3: result = method.bputs(&bio, buffer); break;
    case 4: result = rng() % 4 == 0 ? method.destroy(nullptr) : method.destroy(&bio); break;
    default: {
        static const int commands[] = {BIO_CTRL_RESET, BIO_CTRL_EOF, BIO_CTRL_INFO, BIO_CTRL_SET, BIO_CTRL_GET, BIO_CTRL_PUSH, BIO_CTRL_POP,
                                       BIO_CTRL_GET_CLOSE, BIO_CTRL_SET_CLOSE, BIO_CTRL_PENDING, BIO_CTRL_FLUSH, BIO_CTRL_DUP, BIO_CTRL_WPENDING,
                                       BIO_C_SET_CONNECT, BIO_C_SET_FD, BIO_C_GET_FD, BIO_C_GET_FD, BIO_C_SET_FILE_PTR, 0};
        const int command = commands[rng() % std::size(commands)];
        Note("command", uint32_t(command));
        result = method.ctrl(&bio, command, long(rng() % 2), command == BIO_C_GET_FD && rng() % 3 == 0 ? nullptr : &word);
        break;
    }
    }
    Note("BIO =", {uint32_t(result), uint32_t(bio.init), uint32_t(bio.shutdown), uint32_t(bio.flags), uint32_t(bio.retry_reason), uint32_t(bio.num),
                   NormWord(bio.ptr), BytesHash(buffer, sizeof buffer), uint32_t(word)});
}
void CallBio(void *object, std::mt19937 &rng)
{
    const auto &socket = *static_cast<const Socket *>(object);
    // A BIO that finds the connection closed closes the socket, which takes an SSL (see the narrowing of Close).
    for (int i = 0; i < 6 && socket.mBio == &gThings.bio && socket.mSSL != nullptr; ++i) CallBioOnce(rng);
}

} // namespace

// Every byte; the peer's name has a string's table, and its characters after the end stay unset on both sides.
DIFF_TEST(cRZNetStreamSSLSocket_Construct, 0xc6524c)
{
    CompareConstructed(ctx, kSSL, {offsetof(Socket, mPeerName)});
    alignas(Socket) uint8_t memory[2][sizeof(Socket)];
    Build(ctx, kSSL, true, memory[0]);
    Build(ctx, kSSL, false, memory[1]);
    if (!vtpair::Same(vtpair::WordAt(memory[0], offsetof(Socket, mPeerName)), vtpair::WordAt(memory[1], offsetof(Socket, mPeerName))))
        ctx.Fail("the name's table");
    for (uint8_t *object : memory) CallSlot(object, 8, 62, {0});
}

DIFF_TEST(cRZNetStreamSSLSocket_Sequences, 0xc65511)
{
    const Globals globals;
    const StandIns stands;
    gExtraArgument = &ExtraArgument;
    gText.mString.reserve(64); // no side is the one to make room
    Sequences(ctx, kSSL, {kSSLCalls, kStreamCalls, kSocketCalls}, 3000, {&Begin, &Fields, &MayCall, &MayClose, &CallBio});
    gText.mString = {};
}

// Connect and Accept of a socket with window events: refused before any call. No event can be set on this class (SetEvents, WatchConnection
// and WatchAccept refuse), so the test writes the field.
DIFF_TEST(cRZNetStreamSSLSocket_WithEvents, 0xc65448)
{
    const Globals globals;
    const StandIns stands;
    for (const uint32_t slot : {9u, 13u}) {
        const auto side = [&](bool original) {
            return drawfx::Side(
                [&] {
                    gWorld = World{};
                    gWorld.rng.seed(slot);
                },
                [&] {
                    alignas(Socket) uint8_t memory[sizeof(Socket)];
                    Build(ctx, kSSL, original, memory);
                    auto &socket = *reinterpret_cast<Socket *>(memory);
                    socket.mEvents = 0x10;
                    bool done = false;
                    NetSocketHandle handle = 0x77;
                    cRZSocketAddress address{2, 0x5000, {1, 2}, {}};
                    const uint32_t result = slot == 9 ? CallSlot(memory, 4, slot, {P(&address), P(&done), 0}) : CallSlot(memory, 4, slot, {P(&handle), P(&address), P(&done)});
                    Note("refused", {result & 0xff, done, uint32_t(handle), socket.mState});
                    socket.mEvents = 0;
                    CallSlot(memory, 8, 62, {0});
                });
        };
        const auto a = side(true), b = side(false);
        ++ctx.cases;
        drawfx::Same(ctx, a.first, b.first, "with events", slot, a.second.empty() ? b.second : a.second);
    }
}

// GetPeerName for a string that is not empty: "" from both, and not the name set, while the socket has no error of Winsock's (see the
// source: the original reads past the address).
DIFF_TEST(cRZNetStreamSSLSocket_PeerName, 0xc655b1)
{
    std::string got[2];
    for (int side = 0; side < 2; ++side) {
        alignas(Socket) uint8_t memory[sizeof(Socket)]{};
        Build(ctx, kSSL, side == 0, memory);
        cRZString name, text;
        name.mString = "example.com";
        text.mString = "something";
        CallSlot(memory, 0, 11, {P(static_cast<cIGZString *>(&name))});
        CallSlot(memory, 0, 10, {P(static_cast<cIGZString *>(&text))});
        got[side] = text.mString;
        CallSlot(memory, 8, 62, {0});
    }
    ++ctx.cases;
    if (got[0] != got[1] || !got[1].empty()) ctx.Fail("\"%s\", ours \"%s\"", got[0].c_str(), got[1].c_str());
}
