// The OpenSSL 0.9.7d we link (ts2openssl, CMakeLists.txt "OpenSSL 0.9.7d") against the copy in the image. Two parts, each writing a log per
// side; the logs must be equal:
// - OpenSSL097d_Library: the same calls on each library, as a client and as a server, of every function that the hook table sends from
//   the image's copy to ours (src/hook/tables/OpenSSL097dRedirect.cpp). Library code, so no status row rests on this: it says that
//   swapping the library changes nothing and that the table names the right pairs. The image's functions are found through the table and
//   called as they are here (no hook, no patch), so each library runs whole on its own side. The three setters of the dynamic locks'
//   callbacks are only called: what would use them is not in the table.
// - cRZNetSSLManager_Connections: the manager and its sockets, the original's over the image's library and ours over ours, connect to
//   servers over a Winsock that leads to them; with it OpenSSL's callbacks (the verification's report, 0xc64f6f; the server's parameters, 0xc64ee9) and the
//   check of the peer's name run for real.
// The other end of every connection is our library's (Peer), in memory and on the same thread: it runs when its answer is asked for.
//
// Narrowings:
// - RAND_poll is stood in for on both sides: it would walk the machine's heaps and processes (from 0x117464 on). Both generators are seeded by the test;
// - certificates with alternative names are not shown to the original's socket: it decodes them by the bytes of a function
//   (DEVIATION(ub-fix): 0xc64812). What ours makes of them is checked by itself (cRZNetSSLManager_AlternativeNames).
#include "rz_net_socket_fakes.h"

#include "impfx.h"
#include "service_shape.h"

#include "hook/hooks.h"
#include "rz/cRZNetSSLManager.h"
#include "rz/cRZNetStreamSSLSocket.h"
#include "rz/cRZStd.h"

#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/rand.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

bool gImage = false; // whose library runs
std::vector<std::string> gLog;
std::set<std::string> gUsed; // the hook entries that were called

// The running library's function: ours, or the one the hook table replaces with it.
template <class Fn> Fn *On(Fn *ours)
{
    for (const HookSpec *hook : RegisteredHooks()) {
        if (hook->replacement != reinterpret_cast<const void *>(ours)) continue;
        gUsed.insert(hook->name);
        return gImage ? reinterpret_cast<Fn *>(GameAddress<void>(hook->rva)) : ours;
    }
    std::abort(); // use only what the table holds
}

void Log(const char *format, ...)
{
    char text[2048];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    gLog.emplace_back(text);
}

std::string Hex(const std::string &bytes)
{
    std::string out;
    for (const char c : bytes) {
        char code[4];
        std::snprintf(code, sizeof code, "%02x", static_cast<unsigned char>(c));
        out += code;
    }
    return out;
}

// Runs `side` over each library and compares what it logged.
template <class Side> void Compare(difftest::Context &ctx, const char *name, Side &&side)
{
    std::vector<std::string> logs[2];
    for (int which = 0; which < 2; ++which) {
        gImage = which == 0;
        gLog.clear();
        side();
        logs[which].swap(gLog);
    }
    gImage = false;
    ++ctx.cases;
    for (size_t i = 0; i < std::max(logs[0].size(), logs[1].size()); ++i) {
        const char *const a = i < logs[0].size() ? logs[0][i].c_str() : "(the end)", *const b = i < logs[1].size() ? logs[1][i].c_str() : "(the end)";
        if (std::strcmp(a, b) == 0) continue;
        ctx.Fail("%s, line %zu: \"%s\", ours \"%s\"", name, i, a, b);
        return;
    }
}

// ---- certificates and files, by our library --------------------------------------------------------------------------

struct Identity {
    EVP_PKEY *key = nullptr;
    X509 *certificate = nullptr;
};

// A certificate for `commonName` (null for none) and `alternativeNames` (OpenSSL's text form, null for none), signed by `issuer` (null:
// by itself), good until `days` from now.
Identity MakeIdentity(const char *commonName, const Identity *issuer, int days = 30, const char *alternativeNames = nullptr)
{
    Identity made;
    made.key = EVP_PKEY_new();
    EVP_PKEY_assign_RSA(made.key, RSA_generate_key(512, RSA_F4, nullptr, nullptr));
    X509 *const certificate = made.certificate = X509_new();
    static long serial = 0;
    X509_set_version(certificate, 2);
    ASN1_INTEGER_set(X509_get_serialNumber(certificate), ++serial);
    X509_gmtime_adj(X509_get_notBefore(certificate), -60 * 24 * 3600);
    X509_gmtime_adj(X509_get_notAfter(certificate), days * 24 * 3600);
    X509_set_pubkey(certificate, made.key);
    X509_NAME *const subject = X509_get_subject_name(certificate);
    const auto add = [&](const char *field, const char *text) {
        X509_NAME_add_entry_by_txt(subject, const_cast<char *>(field), MBSTRING_ASC, reinterpret_cast<unsigned char *>(const_cast<char *>(text)), -1, -1, 0);
    };
    add("O", "The makers of the test");
    if (commonName != nullptr) add("CN", commonName);
    X509_set_issuer_name(certificate, issuer != nullptr ? X509_get_subject_name(issuer->certificate) : subject);
    const auto extend = [&](int nid, const char *text) {
        X509_EXTENSION *const extension = X509V3_EXT_conf_nid(nullptr, nullptr, nid, const_cast<char *>(text));
        X509_add_ext(certificate, extension, -1);
        X509_EXTENSION_free(extension);
    };
    extend(NID_basic_constraints, issuer == nullptr ? "critical,CA:TRUE" : "CA:FALSE");
    if (alternativeNames != nullptr) extend(NID_subject_alt_name, alternativeNames);
    X509_sign(certificate, issuer != nullptr ? issuer->key : made.key, EVP_sha1());
    return made;
}
void FreeIdentity(Identity &identity)
{
    X509_free(identity.certificate);
    EVP_PKEY_free(identity.key);
}

// A Diffie-Hellman group of `bits`: its prime is not a safe one, which nobody checks.
DH *MakeGroup(int bits)
{
    DH *const group = DH_new();
    group->p = BN_generate_prime(nullptr, bits, 0, nullptr, nullptr, nullptr, nullptr);
    group->g = BN_new();
    BN_set_word(group->g, 5);
    return group;
}

// What both tests need: the generators, the identities, the files, and the working directory they are in.
struct Fixture {
    shape::StandIn poll{0x117000, &RAND_poll, &NoPoll};
    Identity authority, server, expired, nameless, alternative, stranger;
    DH *group512, *group1024;
    char previousDirectory[MAX_PATH];

    explicit Fixture(difftest::Context &ctx)
    {
        // The image's C runtime opens files too; the harness leaves its streams unmade: __acrt_initialize_stdio (0x838d0d) makes them.
        if (*GameAddress<void *>(0x10dfcb4) == nullptr) ctx.Original<int(__cdecl *)()>(0x838d0d)();
        SSL_library_init();
        for (uint32_t i = 0; i < 64; ++i) mSeed[i] = uint8_t(i * 7);
        RAND_seed(mSeed, sizeof mSeed);
        authority = MakeIdentity("The authority", nullptr);
        server = MakeIdentity("server.example", &authority);
        expired = MakeIdentity("server.example", &authority, -1);
        nameless = MakeIdentity(nullptr, &authority);
        alternative = MakeIdentity("server.example", &authority, 30, "email:someone@other.example,DNS:first.example,DNS:second.example");
        stranger = MakeIdentity("server.example", nullptr);
        group512 = MakeGroup(512);
        group1024 = MakeGroup(1024);
        GetCurrentDirectoryA(sizeof previousDirectory, previousDirectory);
        SetCurrentDirectoryW(difftest::SandboxDir().c_str());
        WriteFile("authority.pem", [&](BIO *file) { PEM_write_bio_X509(file, authority.certificate); });
        WriteParameters();
    }
    ~Fixture()
    {
        RemoveParameters();
        std::remove("authority.pem");
        SetCurrentDirectoryA(previousDirectory);
        for (Identity *identity : {&authority, &server, &expired, &nameless, &alternative, &stranger}) FreeIdentity(*identity);
        DH_free(group512);
        DH_free(group1024);
        ERR_remove_state(0);
    }
    Fixture(const Fixture &) = delete;
    Fixture &operator=(const Fixture &) = delete;

    void WriteParameters() const
    {
        WriteFile("dh512.pem", [&](BIO *file) { PEM_write_bio_DHparams(file, group512); });
        WriteFile("dh1024.pem", [&](BIO *file) { PEM_write_bio_DHparams(file, group1024); });
    }
    static void RemoveParameters()
    {
        std::remove("dh512.pem");
        std::remove("dh1024.pem");
    }
    const uint8_t *Seed() const { return mSeed; }

private:
    template <class Write> static void WriteFile(const char *name, Write &&write)
    {
        BIO *const file = BIO_new_file(name, "w");
        write(file);
        BIO_free(file);
    }
    static int __cdecl NoPoll() { return 1; }
    uint8_t mSeed[64];
};

// ---- the other end --------------------------------------------------------------------------------------------------

class Peer {
public:
    explicit Peer(SSL_CTX *context, bool server) : mSSL(SSL_new(context)), mIn(BIO_new(BIO_s_mem())), mOut(BIO_new(BIO_s_mem()))
    {
        BIO_set_mem_eof_return(mIn, -1);
        BIO_set_mem_eof_return(mOut, -1);
        SSL_set_bio(mSSL, mIn, mOut);
        if (server) SSL_set_accept_state(mSSL);
        else SSL_set_connect_state(mSSL);
    }
    ~Peer() { SSL_free(mSSL); }
    Peer(const Peer &) = delete;
    Peer &operator=(const Peer &) = delete;

    void Take(const char *data, int size)
    {
        if (mFirst.empty()) mFirst.assign(data, size_t(size));
        BIO_write(mIn, data, size);
    }
    // What it has to say, after hearing what it was told; -1 when it has nothing.
    int Give(char *buffer, int size)
    {
        if (BIO_pending(mOut) == 0) Work();
        return BIO_read(mOut, buffer, size);
    }
    bool IsFinished() const { return SSL_is_init_finished(mSSL) != 0; }
    void HangUp() { mHangUp = true; }
    const std::string &First() const { return mFirst; }
    std::string Describe()
    {
        SSL_CIPHER *const cipher = SSL_get_current_cipher(mSSL);
        return std::string(IsFinished() ? "connected" : "not connected") + ", " + SSL_get_version(mSSL) + ", " +
               (cipher != nullptr ? SSL_CIPHER_get_name(cipher) : "no cipher") + (SSL_session_reused(mSSL) ? ", again" : ", new");
    }

private:
    // Shakes hands, then sends what it gets back in capitals, and says goodbye when it was told to hang up.
    void Work()
    {
        if (!IsFinished() && SSL_do_handshake(mSSL) <= 0) return;
        char text[256];
        const int size = SSL_read(mSSL, text, sizeof text);
        for (int i = 0; i < size; ++i) text[i] = char(std::toupper(static_cast<unsigned char>(text[i])));
        if (size > 0) SSL_write(mSSL, text, size);
        else if (mHangUp) SSL_shutdown(mSSL);
    }
    SSL *mSSL;
    BIO *mIn, *mOut;
    std::string mFirst; // what it was told first
    bool mHangUp = false;
};

SSL_CTX *ServerContext(const Identity &identity)
{
    SSL_CTX *const context = SSL_CTX_new(SSLv23_server_method());
    SSL_CTX_use_certificate(context, identity.certificate);
    SSL_CTX_use_PrivateKey(context, identity.key);
    SSL_CTX_set_cipher_list(context, "ALL");
    return context;
}

// ---- OpenSSL097d_Library --------------------------------------------------------------------------------------------

int __cdecl WirePuts(BIO *, const char *) { return 0; }
int __cdecl WireWrite(BIO *bio, const char *data, int size)
{
    static_cast<Peer *>(bio->ptr)->Take(data, size);
    return size;
}
int __cdecl WireRead(BIO *bio, char *buffer, int size) { return static_cast<Peer *>(bio->ptr)->Give(buffer, size); }
long __cdecl WireControl(BIO *, int command, long, void *) { return command == BIO_CTRL_FLUSH ? 1 : 0; }
int __cdecl WireCreate(BIO *bio)
{
    bio->init = 1;
    return 1;
}
int __cdecl WireDestroy(BIO *) { return 1; }
BIO_METHOD gWire = {BIO_TYPE_SOURCE_SINK, "wire", &WireWrite, &WireRead, &WirePuts, nullptr, &WireControl, &WireCreate, &WireDestroy, nullptr};

int gLocked = 0;
void __cdecl CountLock(int mode, int type, const char *, int)
{
    if (type < 0 || type >= CRYPTO_num_locks()) Log("a lock %d", type);
    gLocked += (mode & CRYPTO_LOCK) != 0 ? 1 : -1;
}
unsigned long __cdecl ThreadId() { return 7; }

void DescribeCertificate(X509 *certificate)
{
    char name[256];
    On(&X509_NAME_oneline)(On(&X509_get_subject_name)(certificate), name, sizeof name);
    Log("subject %s", name);
    On(&X509_NAME_oneline)(On(&X509_get_issuer_name)(certificate), name, sizeof name);
    Log("issuer %s", name);
    name[0] = 0;
    const int length = On(&X509_NAME_get_text_by_NID)(On(&X509_get_subject_name)(certificate), NID_commonName, name, sizeof name);
    Log("common name %d %s", length, name);
    const int count = On(&X509_get_ext_count)(certificate);
    for (int i = 0; i <= count; ++i) { // one too many is none
        X509_EXTENSION *const extension = On(&X509_get_ext)(certificate, i);
        if (extension == nullptr) {
            Log("no extension %d of %d", i, count);
            continue;
        }
        const int nid = On(&OBJ_obj2nid)(On(&X509_EXTENSION_get_object)(extension));
        X509V3_EXT_METHOD *const method = On(&X509V3_EXT_get)(extension);
        Log("extension %d %s, method %d", nid, On(&OBJ_nid2sn)(nid), method->ext_nid);
        unsigned char *data = extension->value->data;
        void *const value = On(&ASN1_item_d2i)(nullptr, &data, extension->value->length, ASN1_ITEM_ptr(method->it));
        Log("%d bytes left", int(extension->value->data + extension->value->length - data));
        STACK_OF(CONF_VALUE) *const texts = method->i2v(method, value, nullptr);
        for (int j = 0; j < On(&sk_num)(reinterpret_cast<const STACK *>(texts)); ++j) {
            const auto *const text = reinterpret_cast<const CONF_VALUE *>(On(&sk_value)(reinterpret_cast<const STACK *>(texts), j));
            Log("  %s = %s", text->name, text->value);
        }
    }
}

bool gAcceptAll = false;
int __cdecl Verify(int ok, X509_STORE_CTX *store)
{
    char name[256];
    const int error = On(&X509_STORE_CTX_get_error)(store);
    On(&X509_NAME_oneline)(On(&X509_get_subject_name)(On(&X509_STORE_CTX_get_current_cert)(store)), name, sizeof name);
    Log("verify %d: %d at %d (%s) %s", ok, error, On(&X509_STORE_CTX_get_error_depth)(store), On(&X509_verify_cert_error_string)(error), name);
    return ok || gAcceptAll;
}

struct ClientCase {
    const char *name;
    const Identity Fixture::*server;
    SSL_METHOD *(*method)();
    long options;
    const char *ciphers;
    bool authority, acceptAll;
};
const ClientCase kClientCases[] = {
    {"as the manager", &Fixture::server, &SSLv23_client_method, SSL_OP_ALL | SSL_OP_NO_SSLv2 | SSL_OP_SINGLE_DH_USE,
     "ALL:!ADH:!LOW:!EXP:!MD5:@STRENGTH", true, false},
    {"either method", &Fixture::alternative, &SSLv23_method, SSL_OP_NO_SSLv2, "DES-CBC3-SHA", true, false},
    {"AES", &Fixture::server, &SSLv23_client_method, SSL_OP_NO_SSLv2, "AES256-SHA", true, false},
    {"RC4, an SSL 2 hello", &Fixture::server, &SSLv23_client_method, 0, "RC4-MD5:RC4-SHA", true, false},
    {"SSL 3", &Fixture::server, &SSLv23_client_method, SSL_OP_NO_SSLv2 | SSL_OP_NO_TLSv1, "ALL:!ADH", true, false},
    {"no authority", &Fixture::server, &SSLv23_client_method, SSL_OP_NO_SSLv2, "ALL", false, false},
    {"no authority, but accepted", &Fixture::server, &SSLv23_client_method, SSL_OP_NO_SSLv2, "ALL", false, true},
    {"expired", &Fixture::expired, &SSLv23_client_method, SSL_OP_NO_SSLv2, "ALL", true, false},
    {"no name", &Fixture::nameless, &SSLv23_client_method, SSL_OP_NO_SSLv2, "ALL", true, false},
    {"no cipher in common", &Fixture::server, &SSLv23_client_method, SSL_OP_NO_SSLv2, "ADH", true, false},
    {"no such cipher", &Fixture::server, &SSLv23_client_method, SSL_OP_NO_SSLv2, "NONSENSE", true, false},
};

// One connection of the running library to `context`'s server, resuming `session`; its session. `checkName`: CheckPeerName too.
SSL_SESSION *Connect(SSL_CTX *client, SSL_CTX *server, SSL_SESSION *session, bool checkName)
{
    Peer peer(server, true);
    SSL *const ssl = On(&SSL_new)(client);
    BIO *const wire = On(&BIO_new)(&gWire);
    wire->ptr = &peer;
    On(&SSL_set_bio)(ssl, wire, wire);
    Log("mode %ld", On(&SSL_ctrl)(ssl, SSL_CTRL_MODE, SSL_MODE_AUTO_RETRY, nullptr));
    if (session != nullptr) Log("set session %d", On(&SSL_set_session)(ssl, session));
    const int connected = On(&SSL_connect)(ssl);
    Log("connect %d; %s; verified %ld", connected, peer.Describe().c_str(), On(&SSL_get_verify_result)(ssl));
    if (checkName) {
        const auto check = gImage ? reinterpret_cast<decltype(&netssl::CheckPeerName)>(GameAddress<void>(0xc64812)) : &netssl::CheckPeerName;
        for (const char *const host : {"server.example", "other.example"}) Log("%s: %ld", host, check(ssl, host));
    }
    if (session == nullptr && peer.First().size() > 43 && peer.First()[0] == 0x16) // but the time and the random bytes
        Log("hello %s", Hex(std::string(peer.First()).replace(11, 32, "")).c_str());
    if (X509 *const certificate = On(&SSL_get_peer_certificate)(ssl)) {
        DescribeCertificate(certificate);
        On(&X509_free)(certificate);
    }
    SSL_SESSION *kept = nullptr;
    if (connected > 0) {
        char text[64] = {};
        Log("write %d", On(&SSL_write)(ssl, "a line for the peer", 19));
        const int first = On(&SSL_read)(ssl, text, 6); // in two pieces
        const int second = On(&SSL_read)(ssl, text + 6, sizeof text - 7);
        Log("read %d, %d: %s", first, second, text);
        kept = On(&SSL_get1_session)(ssl);
        Log("shutdown %d", On(&SSL_get_shutdown)(ssl));
        peer.HangUp();
        const int end = On(&SSL_read)(ssl, text, sizeof text);
        Log("the end %d, shutdown %d", end, On(&SSL_get_shutdown)(ssl));
        Log("goodbye %d, shutdown %d", On(&SSL_shutdown)(ssl), On(&SSL_get_shutdown)(ssl));
    }
    Log("clear %d, shutdown %d", On(&SSL_clear)(ssl), On(&SSL_get_shutdown)(ssl));
    On(&SSL_free)(ssl);
    return kept;
}

void RunClient(const Fixture &fixture, const ClientCase &test)
{
    SSL_CTX *const server = ServerContext(fixture.*test.server);
    SSL_CTX *const client = On(&SSL_CTX_new)(On(test.method)());
    Log("options %lx", On(&SSL_CTX_ctrl)(client, SSL_CTRL_OPTIONS, test.options, nullptr));
    Log("ciphers %d", On(&SSL_CTX_set_cipher_list)(client, test.ciphers));
    On(&SSL_CTX_set_verify)(client, SSL_VERIFY_PEER, &Verify);
    On(&SSL_CTX_set_verify_depth)(client, 4);
    gAcceptAll = test.acceptAll;
    const bool checkName = test.server != &Fixture::alternative; // whose names the original decodes wrongly (0xc64812)
    if (test.authority) Log("authority %d", On(&SSL_CTX_load_verify_locations)(client, "authority.pem", nullptr));
    else Log("no file %d", On(&SSL_CTX_load_verify_locations)(client, "none.pem", nullptr));
    SSL_SESSION *const session = Connect(client, server, nullptr, checkName);
    if (session != nullptr) {
        SSL_SESSION *const again = Connect(client, server, session, checkName);
        On(&SSL_SESSION_free)(session);
        if (again != nullptr) On(&SSL_SESSION_free)(again);
    }
    On(&SSL_CTX_free)(client);
    SSL_CTX_free(server);
}

DH *gGroup = nullptr;
DH *__cdecl GiveGroup(SSL *, int isExport, int bits)
{
    Log("parameters: %d, %d", isExport, bits);
    return gGroup;
}

// The running library as a server without a certificate, with the parameters of a file.
void RunServer(SSL_METHOD *(*method)())
{
    BIO *const none = On(&BIO_new_file)("none.pem", "r");
    Log("no file %d", none != nullptr);
    BIO *const file = On(&BIO_new_file)("dh1024.pem", "r");
    gGroup = On(&PEM_read_bio_DHparams)(file, nullptr, nullptr, nullptr);
    Log("close %d", On(&BIO_free)(file));
    Log("%d bits", BN_num_bits(gGroup->p));
    SSL_CTX *const context = On(&SSL_CTX_new)(On(method)());
    Log("ciphers %d", On(&SSL_CTX_set_cipher_list)(context, "ADH-DES-CBC3-SHA"));
    On(&SSL_CTX_set_tmp_dh_callback)(context, &GiveGroup);

    SSL_CTX *const clientContext = SSL_CTX_new(SSLv23_client_method());
    SSL_CTX_set_options(clientContext, SSL_OP_NO_SSLv2);
    SSL_CTX_set_cipher_list(clientContext, "ADH");
    Peer peer(clientContext, false);
    SSL *const ssl = On(&SSL_new)(context);
    BIO *const wire = On(&BIO_new)(&gWire);
    wire->ptr = &peer;
    On(&SSL_set_bio)(ssl, wire, wire);
    const int accepted = On(&SSL_accept)(ssl);
    Log("accept %d; %s", accepted, peer.Describe().c_str());
    On(&SSL_free)(ssl);
    On(&SSL_CTX_free)(context);
    SSL_CTX_free(clientContext);
}

// The callbacks for locks made later. Nothing in the game makes one, so what is compared is where each callback is kept: the image's
// variables are the ones its setters write (0xf2184, 0xf2194, 0xf21a4), and its CRYPTO_lock calls the second (0xf2229).
void SetDynamicLocks()
{
    const auto create = [](const char *, int) -> CRYPTO_dynlock_value * { return nullptr; };
    const auto lock = [](int, CRYPTO_dynlock_value *, const char *, int) {};
    const auto destroy = [](CRYPTO_dynlock_value *, const char *, int) {};
    On(&CRYPTO_set_dynlock_create_callback)(create);
    On(&CRYPTO_set_dynlock_lock_callback)(lock);
    On(&CRYPTO_set_dynlock_destroy_callback)(destroy);
    const auto image = [](uint32_t rva) { return *GameAddress<void *>(rva); };
    Log("kept %d %d %d", (gImage ? image(0x1108064) : reinterpret_cast<void *>(CRYPTO_get_dynlock_create_callback())) == reinterpret_cast<void *>(+create),
        (gImage ? image(0x1108068) : reinterpret_cast<void *>(CRYPTO_get_dynlock_lock_callback())) == reinterpret_cast<void *>(+lock),
        (gImage ? image(0x110806c) : reinterpret_cast<void *>(CRYPTO_get_dynlock_destroy_callback())) == reinterpret_cast<void *>(+destroy));
    On(&CRYPTO_set_dynlock_create_callback)(nullptr);
    On(&CRYPTO_set_dynlock_lock_callback)(nullptr);
    On(&CRYPTO_set_dynlock_destroy_callback)(nullptr);
}

void RunLocks()
{
    Log("%d locks", On(&CRYPTO_num_locks)());
    On(&CRYPTO_set_id_callback)(&ThreadId);
    SetDynamicLocks();
    int count = 5;
    Log("count %d", On(&CRYPTO_add_lock)(&count, 2, CRYPTO_LOCK_X509, "file", 1));
    On(&CRYPTO_set_locking_callback)([](int mode, int type, const char *file, int line) {
        CountLock(mode, type, file, line);
        Log("lock %d %d %s %d", mode, type, file, line);
    });
    Log("count %d", On(&CRYPTO_add_lock)(&count, -3, CRYPTO_LOCK_SSL, "file", 2));
    On(&CRYPTO_set_locking_callback)(&CountLock); // for the rest
    // Winsock's codes, and the framework's (cRZSocketError: 1 to 52), which the SSL socket passes
    for (const int error : {10004, 10035, 10036, 10037, 10054, 10056, 10057, 10060, 10061})
        Log("error %d: %d", error, On(&BIO_sock_non_fatal_error)(error));
    for (int error = 0; error <= 52; ++error) Log("error %d: %d", error, On(&BIO_sock_non_fatal_error)(error));
}

// OpenSSL's default files (/usr/local/ssl/...) are not there: the sandbox (harness/sandbox.h) would stop the image's side from looking.
class NoDefaultFiles {
public:
    NoDefaultFiles() : mSlot(*GameAddress<decltype(&::CreateFileW)>(impfx::FindImport("CreateFileW"))) { sNext = std::exchange(mSlot, &Open); }
    ~NoDefaultFiles() { mSlot = sNext; }
    NoDefaultFiles(const NoDefaultFiles &) = delete;
    NoDefaultFiles &operator=(const NoDefaultFiles &) = delete;

private:
    static HANDLE WINAPI Open(const wchar_t *path, DWORD access, DWORD share, SECURITY_ATTRIBUTES *security, DWORD how, DWORD flags, HANDLE from)
    {
        if (*path != L'/') return sNext(path, access, share, security, how, flags, from);
        SetLastError(ERROR_PATH_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    static inline decltype(&::CreateFileW) sNext = nullptr;
    decltype(&::CreateFileW) &mSlot;
};
void RunDefaultPaths()
{
    const NoDefaultFiles files;
    SSL_CTX *const context = On(&SSL_CTX_new)(On(&SSLv23_method)());
    Log("default paths %d", On(&SSL_CTX_set_default_verify_paths)(context));
    On(&SSL_CTX_free)(context);
}

// ---- cRZNetSSLManager_Connections -----------------------------------------------------------------------------------

// Winsock leads to `gPeer`.
Peer *gPeer = nullptr;
SOCKET WSAAPI PeerSocket(int, int, int) { return 0x700; }
int WSAAPI PeerConnect(SOCKET, const sockaddr *, int) { return 0; }
int WSAAPI PeerClose(SOCKET) { return 0; }
int WSAAPI PeerShutdown(SOCKET, int how)
{
    Log("shutdown %d", how);
    return 0;
}
int WSAAPI PeerSend(SOCKET, const char *data, int size, int)
{
    gPeer->Take(data, size);
    return size;
}
int WSAAPI PeerReceive(SOCKET, char *buffer, int size, int)
{
    const int received = gPeer->Give(buffer, size);
    return received > 0 ? received : 0; // nothing more: the connection is closed
}

// The image's import slots of these names, while this is alive.
class Imports {
public:
    Imports()
    {
        Set(0xd9a664, &PeerConnect);
        Set(0xd9a678, &PeerShutdown);
        Set(0xd9a680, &PeerSend);
        Set(0xd9a6ac, &PeerSocket);
        Set(0xd9a6b0, &PeerClose);
        Set(0xd9a6c0, &PeerReceive);
        Set(impfx::FindImport("GetFullPathNameW"), &::GetFullPathNameW);
        Set(impfx::FindImport("CreateMutexA"), &::CreateMutexA);
        Set(impfx::FindImport("WaitForSingleObject"), &::WaitForSingleObject);
        Set(impfx::FindImport("ReleaseMutex"), &::ReleaseMutex);
        Set(impfx::FindImport("CloseHandle"), &::CloseHandle);
    }
    ~Imports()
    {
        for (const auto &[rva, word] : mSaved) *GameAddress<void *>(rva) = word;
    }
    Imports(const Imports &) = delete;
    Imports &operator=(const Imports &) = delete;

private:
    template <class Fn> void Set(uint32_t rva, Fn *function)
    {
        mSaved.emplace_back(rva, *GameAddress<void *>(rva));
        *GameAddress<void *>(rva) = reinterpret_cast<void *>(function);
    }
    std::vector<std::pair<uint32_t, void *>> mSaved;
};

int32_t __cdecl StandReport(cRZStd *self, const char *group, int32_t level, const char *format, ...)
{
    char text[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    Log("report %s:%u %s %d: %s", self->mFile, self->mLine, group, level, text);
    return 0;
}

struct ManagerWorld {
    sockfx::Globals globals;
    NoDefaultFiles files;
    Imports imports;
    shape::StandIn report{0x1bfb92, shape::OurVirtualBody<cRZStd>(&cRZStd::Report), &StandReport};
};

// A slot of the side's object: the original's and ours are called alike.
uint32_t Call(void *object, uint32_t face, uint32_t slot, std::initializer_list<uint32_t> args = {})
{
    return svc::CallWords(svc::VTableAt(object, face)[slot], static_cast<uint8_t *>(object) + face, unsigned(args.size()), args.begin());
}
uint32_t Word(const void *p) { return svc::P(p); }

// The manager of the running side, started with the certificate file; Release ends it.
cRZNetSSLManager *StartManager(difftest::Context &ctx, const Fixture &fixture, const char *certificateFile, uint32_t mode)
{
    void *const memory = ::operator new(sizeof(cRZNetSSLManager));
    std::memset(memory, 0xcd, sizeof(cRZNetSSLManager));
    if (gImage) ctx.Original<void *(__thiscall *)(void *)>(0xc644aa)(memory);
    else cRZNetSSLManagerAdapters::Construct(memory, nullptr);
    auto *const manager = static_cast<cRZNetSSLManager *>(memory);
    Call(manager, 0, 1);
    Call(manager, 0, 9, {mode});
    Log("certificate file %u", Call(manager, 0, 11, {Word(certificateFile)}) & 0xff);
    Call(manager, 0, 10, {Word(fixture.Seed()), 64});
    Log("init %u", Call(manager, 0, 3) & 0xff);
    return manager;
}

void Describe(const char *what, bool ok, const cRZNetStreamSSLSocket &socket)
{
    Log("%s %d: handle %d, state %d, error %d, closed %d, ssl %d", what, ok, int(socket.mHandle), int(socket.mState), int(socket.mError.mCode),
        int(socket.mCloseState), socket.mSSL != nullptr);
}

// A connection of a socket of `manager` to a server that calls itself something, for a peer called `name`.
void Talk(cRZNetSSLManager *manager, SSL_CTX *server, const char *name, bool peerHangsUp)
{
    Peer peer(server, true);
    gPeer = &peer;
    auto &socket = *reinterpret_cast<cRZNetStreamSSLSocket *>(uintptr_t(Call(manager, 0, 7)));
    cRZString text;
    text.mString = name;
    Call(&socket, 0, 11, {Word(static_cast<cIGZString *>(&text))});
    const cRZSocketAddress address{2, 0xbb01, {0x100, 0x7f}, {}};
    bool connected = false;
    Describe("init", Call(&socket, 0, 4) & 0xff, socket);
    Describe("open", Call(&socket, 8, 12) & 0xff, socket);
    const bool ok = (Call(&socket, 4, 9, {Word(&address), Word(&connected), 0}) & 0xff) != 0;
    Describe("connect", ok, socket);
    Log("connected %d; %s", connected, peer.Describe().c_str());
    if (ok) {
        char buffer[64] = "a line for the peer";
        int32_t size = 19;
        Describe("send", Call(&socket, 4, 18, {Word(buffer), Word(&size), 0}) & 0xff, socket);
        Log("%d sent", size);
        std::memset(buffer, 0, sizeof buffer);
        size = sizeof buffer - 1;
        Describe("receive", Call(&socket, 4, 16, {Word(buffer), Word(&size)}) & 0xff, socket);
        Log("%d received: %s", size, buffer);
        if (peerHangsUp) {
            peer.HangUp();
            size = sizeof buffer - 1;
            Describe("receive", Call(&socket, 4, 16, {Word(buffer), Word(&size)}) & 0xff, socket);
        }
    }
    Log("release %u", Call(&socket, 0, 2));
    gPeer = nullptr;
}

} // namespace

DIFF_TEST(OpenSSL097d_Library, 0xfa570)
{
    const Fixture fixture(ctx);
    Compare(ctx, "locks", &RunLocks);
    Compare(ctx, "start", [&] {
        Log("library %d", On(&SSL_library_init)());
        On(&RAND_seed)(fixture.Seed(), 64);
    });
    for (const ClientCase &test : kClientCases) Compare(ctx, test.name, [&] { RunClient(fixture, test); });
    Compare(ctx, "server", [] { RunServer(&SSLv23_server_method); });
    Compare(ctx, "server by either method", [] { RunServer(&SSLv23_method); });
    Compare(ctx, "default paths", &RunDefaultPaths);
    Compare(ctx, "end", [] {
        Log("%d locked", gLocked != 0);
        On(&CRYPTO_set_locking_callback)(nullptr);
        On(&CRYPTO_set_id_callback)(nullptr);
    });
    for (const HookSpec *hook : RegisteredHooks())
        if (std::strncmp(hook->name, "OpenSSL097d_", 12) == 0 && gUsed.count(hook->name) == 0) ctx.Fail("%s was not called", hook->name);
}

DIFF_TEST(cRZNetSSLManager_Connections, 0xc64812)
{
    const Fixture fixture(ctx);
    const ManagerWorld world;
    struct {
        const char *what;
        const Identity Fixture::*server;
        const char *name;
    } const cases[] = {
        {"the name", &Fixture::server, "server.example"},     {"other letters", &Fixture::server, "SERVER.example"},
        {"another name", &Fixture::server, "other.example"},  {"no name asked", &Fixture::server, ""},
        {"a nameless server", &Fixture::nameless, "anybody"}, {"expired", &Fixture::expired, "server.example"},
        {"an unknown authority", &Fixture::stranger, "server.example"},
    };
    for (const auto &test : cases) {
        for (const uint32_t mode : {1u, 3u}) {
            Compare(ctx, test.what, [&] {
                SSL_CTX *const server = ServerContext(fixture.*test.server);
                cRZNetSSLManager *const manager = StartManager(ctx, fixture, "authority.pem", mode);
                Talk(manager, server, test.name, false);
                Talk(manager, server, test.name, true); // goes on with the session of the first, when there was one
                Log("release %u", Call(manager, 0, 2));
                SSL_CTX_free(server);
            });
        }
    }
}

// The parameters the running library's callback keeps (0xc64ee9: the image's 0x1103040 and 0x1103044; ours): none while this lives.
// What was read meanwhile is given back to the library that read it, and what was kept before is put back, however the scope ends.
class NoParametersKept {
public:
    NoParametersKept()
        : mParameters{gImage ? GameAddress<DH *>(0x1103040) : &netssl::ServerParameters::s512,
                      gImage ? GameAddress<DH *>(0x1103044) : &netssl::ServerParameters::s1024},
          mBefore{*mParameters[0], *mParameters[1]}, mFree(gImage ? GameAddress<void __cdecl(DH *)>(0x107200) : &DH_free)
    {
        for (DH **const parameters : mParameters) *parameters = nullptr;
    }
    ~NoParametersKept()
    {
        for (int i = 0; i < 2; ++i) {
            mFree(*mParameters[i]); // (null: nothing)
            *mParameters[i] = mBefore[i];
        }
    }
    NoParametersKept(const NoParametersKept &) = delete;
    NoParametersKept &operator=(const NoParametersKept &) = delete;

private:
    DH **mParameters[2]; // of dh512.pem and dh1024.pem
    DH *mBefore[2];
    void(__cdecl *mFree)(DH *);
};

// OpenSSL's callback for a server's parameters (0xc64ee9): read once from the files; without them none.
DIFF_TEST(cRZNetSSLManager_ServerParameters, 0xc64ee9)
{
    const Fixture fixture(ctx);
    const auto get = [&](int bits) {
        DH *const group = gImage ? ctx.Original<DH *(__cdecl *)(SSL *, int, int)>(0xc64ee9)(nullptr, 0, bits)
                                 : netssl::ServerParameters::Get(nullptr, 0, bits);
        Log("%d: %d", bits, group != nullptr ? BN_num_bits(group->p) : 0);
        return group;
    };
    Compare(ctx, "parameters", [&] {
        const NoParametersKept none;
        fixture.RemoveParameters();
        for (const int bits : {512, 1024}) get(bits);
        fixture.WriteParameters();
        DH *const first = get(512);
        for (const int bits : {1024, 768, 0}) get(bits);
        fixture.RemoveParameters();
        Log("again %d", get(512) == first);
        fixture.WriteParameters();
    });
    // Whatever another test left there is there again.
    DH *const kept[] = {fixture.group512, fixture.group1024};
    Compare(ctx, "what was kept", [&] {
        DH **const cells[] = {gImage ? GameAddress<DH *>(0x1103040) : &netssl::ServerParameters::s512,
                              gImage ? GameAddress<DH *>(0x1103044) : &netssl::ServerParameters::s1024};
        DH *const before[] = {*cells[0], *cells[1]};
        for (int i = 0; i < 2; ++i) *cells[i] = kept[i];
        {
            const NoParametersKept none;
            get(512);
            get(1024);
        }
        for (int i = 0; i < 2; ++i) {
            if (*cells[i] != kept[i]) ctx.Fail("%s: the parameters kept before are lost", gImage ? "the image" : "ours");
            *cells[i] = before[i];
        }
    });
}

// Ours alone: a certificate's alternative names count, besides its common name (0xc64812; the original decodes them wrongly).
DIFF_TEST(cRZNetSSLManager_AlternativeNames, 0xc64812)
{
    const Fixture fixture(ctx);
    SSL_CTX *const server = ServerContext(fixture.alternative);
    SSL_CTX *const client = SSL_CTX_new(SSLv23_client_method());
    SSL_CTX_load_verify_locations(client, "authority.pem", nullptr);
    Peer peer(server, true);
    SSL *const ssl = SSL_new(client);
    BIO *const wire = BIO_new(&gWire);
    wire->ptr = &peer;
    SSL_set_bio(ssl, wire, wire);
    if (netssl::CheckPeerName(ssl, "server.example") != X509_V_ERR_APPLICATION_VERIFICATION) ctx.Fail("a name without a certificate");
    if (SSL_connect(ssl) != 1) ctx.Fail("no connection");
    const auto check = [&](const char *host, long expected) {
        ++ctx.cases;
        const long result = netssl::CheckPeerName(ssl, host);
        if (result != expected) ctx.Fail("%s: %ld", host != nullptr ? host : "(null)", result);
    };
    check("first.example", X509_V_OK);
    check("second.example", X509_V_OK);
    check("server.example", X509_V_OK);
    check("Server.Example", X509_V_OK);
    check("someone@other.example", X509_V_ERR_APPLICATION_VERIFICATION); // a mail address
    check("third.example", X509_V_ERR_APPLICATION_VERIFICATION);
    check(nullptr, X509_V_ERR_APPLICATION_VERIFICATION);
    SSL_free(ssl);
    SSL_CTX_free(client);
    SSL_CTX_free(server);
}
