// The SSL manager service, cRZNetSSLManager (lane PW). The original is speed-built (/O2) code: a .cpp.
#include "rz/cRZNetSSLManager.h"

#include "game/import_slots.h"
#include "game/vtable.h"
#include "ifaces/cIGZCriticalSection.h"
#include "rz/RZTextConvert.h"
#include "rz/StringKeyParser.h" // cRZStringHelpers::LowerCase
#include "rz/cRZFile.h"
#include "rz/cRZNetStreamSSLSocket.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZStd.h"

#include <windows.h> // first: wincrypt.h has a macro X509_NAME, which OpenSSL's x509.h removes

#include <openssl/bio.h>
#include <openssl/pem.h>
#include <openssl/rand.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>

#include <cstdlib>
#include <cstring>
#include <ctime>
#include <new>

struct CRYPTO_dynlock_value {
    HANDLE mMutex;
};

namespace {

// What the context is told.
constexpr long kOptions = SSL_OP_ALL | SSL_OP_NO_SSLv2 | SSL_OP_SINGLE_DH_USE;
static_assert(kOptions == 0x1100fff);
constexpr int kVerifyDepth = 4;
constexpr const char kCipherList[] = "ALL:!ADH:!LOW:!EXP:!MD5:@STRENGTH";
// The source file the original names to CRYPTO_add_lock (only a lock callback would read it; ours ignores it).
constexpr const char kSourceFile[] = "C:\\dev\\sims2remaster\\DL\\GZFrame\\Net\\RZNetSSL\\source\\RZNetSSLManager.cpp";

// The import slots the original calls through.
constexpr IatSlot kIatCreateMutexA = &ts2_rva_d9a3ec;
constexpr IatSlot kIatReleaseMutex = &ts2_rva_d9a3f0;
constexpr IatSlot kIatWaitForSingleObject = &ts2_rva_d9a184;
constexpr IatSlot kIatCloseHandle = &ts2_rva_d9a17c;
constexpr IatSlot kIatGetCurrentThreadId = &ts2_rva_d9a194;
constexpr IatSlot kIatGetCurrentProcessId = &ts2_rva_d9a1bc;

HANDLE NewMutex() { return ImportSlot<decltype(&CreateMutexA), kIatCreateMutexA>()(nullptr, FALSE, nullptr); }
void Acquire(HANDLE mutex) { ImportSlot<decltype(&WaitForSingleObject), kIatWaitForSingleObject>()(mutex, INFINITE); }
void Free(HANDLE mutex) { ImportSlot<decltype(&ReleaseMutex), kIatReleaseMutex>()(mutex); }
void Close(HANDLE handle) { ImportSlot<decltype(&CloseHandle), kIatCloseHandle>()(handle); }

// The cache's lock, held for a scope (through the lock's vtable, slots 1 and 2, as the original).
struct Locked {
    explicit Locked(cRZCriticalSection *lock) : mLock(As<ifaces::cIGZCriticalSection>(lock)) { mLock->Lock(); }
    ~Locked() { mLock->Unlock(); }
    Locked(const Locked &) = delete;
    Locked &operator=(const Locked &) = delete;
    ifaces::cIGZCriticalSection *mLock;
};

// A cache key for a lookup: the name lowercased (AddSession stores names as given).
struct LowerKey : netssl::SessionKey {
    explicit LowerKey(const char *name) : SessionKey(name) { reinterpret_cast<cRZStringHelpers *>(this)->LowerCase(); }
};

} // namespace

// ---- OpenSSL's thread locks -----------------------------------------------------------------------------------------

void **netssl::Locks::sMutexes = nullptr;

bool netssl::Locks::Setup()
{
    sMutexes = static_cast<void **>(std::malloc(CRYPTO_num_locks() * sizeof(void *)));
    if (!sMutexes) return false;
    const int count = CRYPTO_num_locks();
    for (int i = 0; i < count; ++i) sMutexes[i] = NewMutex();
    CRYPTO_set_id_callback(&ThreadId);
    CRYPTO_set_locking_callback(&Lock);
    CRYPTO_set_dynlock_create_callback(&CreateDynamic);
    CRYPTO_set_dynlock_lock_callback(&LockDynamic);
    CRYPTO_set_dynlock_destroy_callback(&DestroyDynamic);
    return true;
}

bool netssl::Locks::Teardown()
{
    if (sMutexes) {
        CRYPTO_set_id_callback(nullptr);
        CRYPTO_set_locking_callback(nullptr);
        CRYPTO_set_dynlock_create_callback(nullptr);
        CRYPTO_set_dynlock_lock_callback(nullptr);
        CRYPTO_set_dynlock_destroy_callback(nullptr);
        const int count = CRYPTO_num_locks();
        for (int i = 0; i < count; ++i) Close(sMutexes[i]);
        std::free(sMutexes);
        sMutexes = nullptr;
    }
    return true;
}

unsigned long __cdecl netssl::Locks::ThreadId()
{
    return ImportSlot<decltype(&GetCurrentThreadId), kIatGetCurrentThreadId>()();
}

void __cdecl netssl::Locks::Lock(int mode, int index, const char *, int)
{
    if (mode & 1) Acquire(sMutexes[index]);
    else Free(sMutexes[index]);
}

CRYPTO_dynlock_value *__cdecl netssl::Locks::CreateDynamic(const char *, int)
{
    auto *const lock = static_cast<CRYPTO_dynlock_value *>(std::malloc(sizeof(CRYPTO_dynlock_value)));
    if (lock != nullptr) lock->mMutex = NewMutex();
    return lock;
}

void __cdecl netssl::Locks::LockDynamic(int mode, CRYPTO_dynlock_value *lock, const char *, int)
{
    if (mode & 1) Acquire(lock->mMutex);
    else Free(lock->mMutex);
}

void __cdecl netssl::Locks::DestroyDynamic(CRYPTO_dynlock_value *lock, const char *, int)
{
    Close(lock->mMutex);
    std::free(lock);
}

// ---- OpenSSL's callbacks, and the peer's name ---------------------------------------------------------------------------

int __cdecl netssl::VerifyCertificate(int ok, x509_store_ctx_st *store)
{
    if (ok) return ok;
    X509 *const certificate = X509_STORE_CTX_get_current_cert(store);
    const int depth = X509_STORE_CTX_get_error_depth(store);
    const int error = X509_STORE_CTX_get_error(store);
    char name[0x100];
    cRZStd(8, kSourceFile, 0xeb).Report("RZNetSSL", 2, "SSL: Error with certificate at depth: %i.\n", depth);
    X509_NAME_oneline(X509_get_issuer_name(certificate), name, sizeof name);
    cRZStd(8, kSourceFile, 0xed).Report("RZNetSSL", 2, "  Issuer  = %s.\n", name);
    X509_NAME_oneline(X509_get_subject_name(certificate), name, sizeof name);
    cRZStd(8, kSourceFile, 0xef).Report("RZNetSSL", 2, "  Subject = %s.\n", name);
    cRZStd(8, kSourceFile, 0xf0).Report("RZNetSSL", 2, "  Error %d: %s.\n", error, X509_verify_cert_error_string(error));
    return ok;
}

dh_st *netssl::ServerParameters::s512 = nullptr;
dh_st *netssl::ServerParameters::s1024 = nullptr;

dh_st *__cdecl netssl::ServerParameters::Get(ssl_st *, int, int keyLength)
{
    const auto load = [](DH *&parameters, const char *path) {
        if (parameters != nullptr) return;
        if (BIO *const file = BIO_new_file(path, "r")) {
            parameters = PEM_read_bio_DHparams(file, nullptr, nullptr, nullptr);
            BIO_free(file);
        }
    };
    load(s512, "dh512.pem");
    load(s1024, "dh1024.pem");
    return keyLength == 512 ? s512 : s1024;
}

namespace {

// Whether an extension of a certificate, its alternative names, has the DNS name `host`.
bool HasDnsName(X509_EXTENSION *extension, X509V3_EXT_METHOD *method, const char *host)
{
    unsigned char *data = extension->value->data;
    const long length = extension->value->length;
    // DEVIATION(ub-fix): 0xc64812 takes method->it for the ASN1_ITEM; in OpenSSL's Windows build it is a function that returns it. The
    // original decodes by the bytes of that function.
    void *const decoded = method->it != nullptr ? ASN1_item_d2i(nullptr, &data, length, ASN1_ITEM_ptr(method->it))
                                                : method->d2i(nullptr, &data, length);
    STACK_OF(CONF_VALUE) *const values = method->i2v(method, decoded, nullptr);
    bool found = false;
    for (int i = 0; i < sk_CONF_VALUE_num(values) && !found; ++i) {
        const CONF_VALUE *const value = sk_CONF_VALUE_value(values, i);
        found = std::strcmp(value->name, "DNS") == 0 && std::strcmp(value->value, host) == 0;
    }
    // DEVIATION(leak-fix): 0xc64812 keeps both.
    sk_CONF_VALUE_pop_free(values, &X509V3_conf_free);
    if (method->it != nullptr) ASN1_item_free(static_cast<ASN1_VALUE *>(decoded), ASN1_ITEM_ptr(method->it));
    else method->ext_free(decoded);
    return found;
}

// Whether the certificate is `host`'s.
bool IsCertificateOf(X509 *certificate, const char *host)
{
    const int count = X509_get_ext_count(certificate);
    for (int i = 0; i < count; ++i) {
        X509_EXTENSION *const extension = X509_get_ext(certificate, i);
        if (std::strcmp(OBJ_nid2sn(OBJ_obj2nid(X509_EXTENSION_get_object(extension))), "subjectAltName") != 0) continue;
        X509V3_EXT_METHOD *const method = X509V3_EXT_get(extension);
        if (method == nullptr) break;
        if (HasDnsName(extension, method, host)) return true;
    }
    // ORIGINAL-BUG: a certificate with no common name is anybody's (0xc64812).
    char name[0x100];
    X509_NAME *const subject = X509_get_subject_name(certificate);
    if (subject == nullptr || X509_NAME_get_text_by_NID(subject, NID_commonName, name, sizeof name) <= 0) return true;
    return _stricmp(name, host) == 0;
}

} // namespace

long __cdecl netssl::CheckPeerName(ssl_st *ssl, const char *host)
{
    X509 *const certificate = SSL_get_peer_certificate(ssl);
    if (certificate == nullptr) return X509_V_ERR_APPLICATION_VERIFICATION;
    const bool matches = host != nullptr && IsCertificateOf(certificate, host);
    X509_free(certificate);
    return matches ? SSL_get_verify_result(ssl) : X509_V_ERR_APPLICATION_VERIFICATION;
}

// ---- construction ---------------------------------------------------------------------------------------------------

cRZNetSSLManager::cRZNetSSLManager() : rz::cRZSystemService(kServiceId, kPriority) {}

// ---- cIGZUnknown ----------------------------------------------------------------------------------------------------

bool cRZNetSSLManager::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kIid || riid == kIidAlternate) {
        *out = static_cast<cIGZNetSSLManager *>(this);
    } else if (riid == cIGZSystemService::kIID) {
        *out = static_cast<cIGZSystemService *>(this);
    } else {
        return rz::cRZSystemService::QueryInterface(riid, out);
    }
    AddRef(); // through the vtable, as the original
    return true;
}

uint32_t cRZNetSSLManager::AddRef() { return rz::cRZSystemService::AddRef(); }

uint32_t cRZNetSSLManager::Release()
{
    if (mRefCount > 1) return RZAtomicAdd(reinterpret_cast<volatile int32_t *>(&mRefCount), -1);
    Destroy();
    return 0;
}

// ---- cIGZNetSSLManager ----------------------------------------------------------------------------------------------

bool cRZNetSSLManager::Init()
{
    if (mInitialized) return true;
    // ORIGINAL-BUG: a failed SSL_library_init leaves the lock callbacks registered, and an Init after a failed certificate
    // load sets them up again over the first array (its mutexes leak).
    if (!netssl::Locks::Setup()) return true;
    if (!SSL_library_init()) return true;
    SeedRandom(nullptr, 0);
    if (mMode != 1 && mMode != 2) mMode = 3;
    ssl_ctx_st *ctx = mContext;
    if (!ctx) {
        SSL_METHOD *const method = mMode == 1 ? SSLv23_client_method() : mMode == 2 ? SSLv23_server_method() : SSLv23_method();
        ctx = SSL_CTX_new(method);
        if (!ctx) {
            // ORIGINAL-BUG: marked done without a context.
            mInitialized = true;
            return true;
        }
    }
    mContext = ctx;
    {
        OwnedString file;
        RZText::ConvertStringToString(*mCertificateFile.AsInterface(), *file.AsInterface(), -1);
        if (SSL_CTX_load_verify_locations(ctx, file.ToChar(), nullptr) != 1 || SSL_CTX_set_default_verify_paths(ctx) != 1) return false;
        if (mMode == 2 || mMode == 3) {
            SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, &netssl::VerifyCertificate);
            SSL_CTX_set_tmp_dh_callback(ctx, &netssl::ServerParameters::Get);
        } else {
            SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT, &netssl::VerifyCertificate);
        }
        SSL_CTX_set_verify_depth(ctx, kVerifyDepth);
        SSL_CTX_set_options(ctx, kOptions);
        SSL_CTX_set_cipher_list(ctx, kCipherList);
        SSL_CTX_set_mode(ctx, SSL_MODE_AUTO_RETRY);
    }
    mInitialized = true;
    return true;
}

bool cRZNetSSLManager::Shutdown()
{
    if (mInitialized) {
        mInitialized = false;
        ClearSessions();
        if (mContext) {
            SSL_CTX_free(mContext);
            mContext = nullptr;
        }
        netssl::Locks::Teardown();
    }
    return true;
}

ssl_ctx_st *cRZNetSSLManager::GetContext() { return mContext; }

bool cRZNetSSLManager::SetContext(ssl_ctx_st *context)
{
    mContext = context;
    return true;
}

cIGZNetStreamSSLSocket *cRZNetSSLManager::CreateSocket()
{
    cIGZNetStreamSSLSocket *const socket = new cRZNetStreamSSLSocket;
    socket->AddRef();
    socket->SetManager(this);
    return socket;
}

uint32_t cRZNetSSLManager::GetMode() { return mMode; }

void cRZNetSSLManager::SetMode(uint32_t mode) { mMode = mode <= 4 ? mode : 3; }

void cRZNetSSLManager::SeedRandom(const void *data, int32_t length)
{
    if (data && length) {
        RAND_seed(data, length);
        return;
    }
    // 16 bytes: the time, the process id, and the seed's own address.
    struct {
        __time64_t time;
        DWORD process;
        const void *self;
    } seed;
    seed.time = _time64(nullptr);
    seed.process = ImportSlot<decltype(&GetCurrentProcessId), kIatGetCurrentProcessId>()();
    seed.self = &seed;
    RAND_seed(&seed, sizeof(seed));
}

bool cRZNetSSLManager::SetCertificateFile(const char *path)
{
    bool exists;
    {
        netssl::SessionKey text(path);
        exists = cRZFile::PathExists(*text.AsInterface());
    }
    if (exists) mCertificateFile.mString.assign(path);
    return exists;
}

ssl_session_st *cRZNetSSLManager::GetSession(const char *name, bool take)
{
    const LowerKey key(name);
    const auto found = mSessions.find(key);
    if (found == mSessions.end()) return nullptr;
    ssl_session_st *const session = found->second;
    if (!session) return nullptr;
    if (take) mSessions.erase(found);
    else CRYPTO_add_lock(&session->references, 1, CRYPTO_LOCK_SSL_SESSION, kSourceFile, 0x2e5);
    return session;
}

bool cRZNetSSLManager::AddSession(ssl_session_st *session, const char *name)
{
    const Locked locked(&mLock);
    RemoveSession(name);
    CRYPTO_add_lock(&session->references, 1, CRYPTO_LOCK_SSL_SESSION, kSourceFile, 0x2ff);
    // ORIGINAL-BUG: the name is stored as given but looked up lowercased, so an entry under a name with capitals is
    // never found, nor removed here; inserting the same name again then keeps the old entry and the reference just added
    // leaks.
    mSessions.insert(netssl::SessionMap::value_type(netssl::SessionKey(name), session));
    return true;
}

bool cRZNetSSLManager::RemoveSession(const char *name)
{
    const Locked locked(&mLock);
    const LowerKey key(name);
    const auto found = mSessions.find(key);
    if (found != mSessions.end()) mSessions.erase(found);
    return false;
}

bool cRZNetSSLManager::FreeSession(ssl_session_st *session)
{
    const Locked locked(&mLock);
    for (auto it = mSessions.begin(); it != mSessions.end(); ++it) {
        if (it->second == session) {
            SSL_SESSION_free(session);
            mSessions.erase(it);
            return true;
        }
    }
    return false;
}

void cRZNetSSLManager::ClearSessions()
{
    const Locked locked(&mLock);
    for (auto &entry : mSessions) SSL_SESSION_free(entry.second);
    mSessions.clear();
}

void cRZNetSSLManager::Destroy()
{
    Shutdown();
    delete this;
}

// ---- adapters ---------------------------------------------------------------------------------------------------------

cRZNetSSLManager *__fastcall cRZNetSSLManagerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cRZNetSSLManager;
}
