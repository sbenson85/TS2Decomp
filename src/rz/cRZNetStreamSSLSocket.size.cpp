// cRZNetStreamSSLSocket (src/rz/cRZNetStreamSSLSocket.h). The original is size-built (/O1) code.
#include "rz/cRZNetStreamSSLSocket.h"

#include <openssl/bio.h>
#include <openssl/ssl.h>

#include <cstdlib>
#include <cstring>
#include <new>
#include <string>

cRZNetStreamSSLSocket::cRZNetStreamSSLSocket() {}

bool cRZNetStreamSSLSocket::QueryInterface(uint32_t riid, void **out)
{
    // ORIGINAL-BUG: the stream's own id is not known here (0xc65689).
    if (riid != cIGZNetStreamSSLSocket::kIid) return cRZNetSocket::QueryInterface(riid, out);
    *out = static_cast<cIGZNetStreamSSLSocket *>(this);
    AddRef();
    return true;
}
uint32_t cRZNetStreamSSLSocket::AddRef() { return cRZNetSocket::AddRef(); }
uint32_t cRZNetStreamSSLSocket::Release() { return cRZNetSocket::Release(); }

void cRZNetStreamSSLSocket::OnFinalRelease()
{
    Shutdown();
    delete this;
}

// ---- cIGZNetStreamSSLSocket -----------------------------------------------------------------------------------------

cIGZNetStreamSocket *cRZNetStreamSSLSocket::GetStreamSocket() { return this; }

bool cRZNetStreamSSLSocket::Init() { return mManager && cRZNetSocket::Init(); }

bool cRZNetStreamSSLSocket::Shutdown()
{
    mManager.Assign(nullptr);
    return cRZNetSocket::Shutdown();
}

bool cRZNetStreamSSLSocket::GetUseSSL() { return mUseSSL; }
void cRZNetStreamSSLSocket::SetUseSSL(bool use) { mUseSSL = use; }
ssl_st *cRZNetStreamSSLSocket::GetSSL() { return mSSL; }

bool cRZNetStreamSSLSocket::SetSSL(ssl_st *ssl)
{
    mSSL = ssl;
    return true;
}

void cRZNetStreamSSLSocket::GetPeerName(cIGZString *name)
{
    // ORIGINAL-BUG: a text that is not empty gets the host name of the remote address, which has none, and not the name set (0xc655b1).
    // DEVIATION(ub-fix): 0xc655b1 looks for that name beyond the address, and finds "" there as long as the socket has no error; ours is
    // always "".
    if (name->Strlen() != 0) name->FromChar("");
    else name->FromChar(mPeerName.mString.data(), static_cast<uint32_t>(mPeerName.mString.size()));
}

void cRZNetStreamSSLSocket::SetPeerName(const cIGZString *name) { mPeerName.mString.assign(name->Data(), name->Strlen()); }

cIGZNetSSLManager *cRZNetStreamSSLSocket::GetManager() { return mManager.Get(); }

bool cRZNetStreamSSLSocket::SetManager(cIGZNetSSLManager *manager)
{
    mManager.Assign(manager);
    return true;
}

// ---- the connection -------------------------------------------------------------------------------------------------

bool cRZNetStreamSSLSocket::Open()
{
    if (!cRZNetSocket::Open()) return false;
    mCloseState = kCloseUnknown;
    if (!mUseSSL) return true;
    mOpenedWithSSL = true;
    SSL_CTX *const context = mManager->GetContext();
    if (context == nullptr) return true;
    if (mSSL == nullptr) mSSL = SSL_new(context);
    if (mSSL == nullptr) return true;
    if (mBio == nullptr) mBio = BIO_new(const_cast<BIO_METHOD *>(BioMethod()));
    if (mBio == nullptr) return true;
    SSL_set_bio(mSSL, mBio, mBio);
    mBio->ptr = this;
    SSL_set_mode(mSSL, SSL_MODE_AUTO_RETRY);
    return true;
}

bool cRZNetStreamSSLSocket::Close()
{
    // DEVIATION(ub-fix): 0xc65402 clears the SSL also when there is none, a crash: of a socket that was never opened, or is closed twice.
    if (mSSL != nullptr) {
        if (mCloseState == kCloseNotified) SSL_shutdown(mSSL);
        else SSL_clear(mSSL);
    }
    mBio = nullptr;
    if (mSSL != nullptr) {
        SSL_free(mSSL); // and its BIO
        mSSL = nullptr;
    }
    return cRZNetStreamSocket::Close();
}

bool cRZNetStreamSSLSocket::Handshake(int result)
{
    if (result > 0) {
        cRZString name;
        GetPeerName(&name);
        if (netssl::CheckPeerName(mSSL, name.ToChar()) == X509_V_OK) return true;
    }
    SSL_shutdown(mSSL);
    cRZNetStreamSocket::CloseDirection(kSending);
    // ORIGINAL-BUG: the stream's Close: the SSL stays, for the next Open to use again (0xc65448, 0xc6534f).
    cRZNetStreamSocket::Close();
    return false;
}

bool cRZNetStreamSSLSocket::Connect(bool *connected, uint32_t timeout)
{
    if (mEvents != 0 || !cRZNetStreamSocket::Connect(connected, timeout)) return false;
    RestoreSession();
    if (!Handshake(SSL_connect(mSSL))) {
        *connected = false;
        return false;
    }
    SaveSession();
    return true;
}

bool cRZNetStreamSSLSocket::Accept(NetSocketHandle *handle, cRZSocketAddress *from, bool *accepted)
{
    // ORIGINAL-BUG: the handshake is with the listening socket, not with the connection; and when it fails *accepted stays true (0xc6534f).
    return mEvents == 0 && cRZNetStreamSocket::Accept(handle, from, accepted) && Handshake(SSL_accept(mSSL));
}

bool cRZNetStreamSSLSocket::KeepResult(int result, int32_t *size)
{
    if (result > 0) {
        *size = result;
        return true;
    }
    mCloseState = (SSL_get_shutdown(mSSL) & SSL_RECEIVED_SHUTDOWN) != 0 ? kCloseNotified : kCloseBroken;
    return false;
}

bool cRZNetStreamSSLSocket::Receive(void *buffer, int32_t *size)
{
    if (*size <= 0) return *size == 0;
    return KeepResult(SSL_read(mSSL, buffer, *size), size);
}

bool cRZNetStreamSSLSocket::Send(const void *data, int32_t *size, int32_t)
{
    if (*size <= 0) return *size == 0;
    return KeepResult(SSL_write(mSSL, data, *size), size);
}

bool cRZNetStreamSSLSocket::Peek(void *, int32_t *) { return false; }
bool cRZNetStreamSSLSocket::ReceiveOutOfBand(void *, int32_t *) { return false; }
bool cRZNetStreamSSLSocket::SendOutOfBand(const void *, int32_t *, int32_t) { return false; }
bool cRZNetStreamSSLSocket::WatchConnection() { return false; }
bool cRZNetStreamSSLSocket::WatchAccept() { return false; }
bool cRZNetStreamSSLSocket::SetEvents(int32_t) { return false; }
bool cRZNetStreamSSLSocket::StopEvents() { return false; }

// ---- the sessions ---------------------------------------------------------------------------------------------------

bool cRZNetStreamSSLSocket::GetSessionName(cRZString *name)
{
    GetPeerName(name);
    if (name->IsEmpty()) return false;
    name->mString += ':' + std::to_string(_byteswap_ushort(mRemoteAddress.mPort));
    return true;
}

void cRZNetStreamSSLSocket::RestoreSession()
{
    if (mSSL == nullptr || !mManager) return;
    cRZString name;
    GetSessionName(&name);
    if (SSL_SESSION *const session = mManager->GetSession(name.ToChar(), true)) {
        SSL_set_session(mSSL, session);
        SSL_SESSION_free(session);
    }
}

void cRZNetStreamSSLSocket::SaveSession()
{
    if (mSSL == nullptr || !mManager) return;
    SSL_SESSION *const session = SSL_get1_session(mSSL);
    if (session == nullptr) return;
    cRZString name;
    GetSessionName(&name);
    mManager->AddSession(session, name.ToChar());
    SSL_SESSION_free(session);
}

// ---- the BIO --------------------------------------------------------------------------------------------------------

const bio_method_st *cRZNetStreamSSLSocket::BioMethod()
{
    static const BIO_METHOD method = {BIO_TYPE_SOCKET, "Socket",   &BioWrite,   &BioRead, &BioPuts,
                                      nullptr,         &BioCtrl, &BioCreate, &BioDestroy, nullptr};
    return &method;
}

bool cRZNetStreamSSLSocket::BioShouldRetry(bio_st *bio)
{
    // ORIGINAL-BUG: the framework's code, where OpenSSL looks for Winsock's: a call that would have to wait (8) is not one to retry after,
    // but access denied (4) and a handle that is not a socket (11) are, having the numbers of EINTR and EAGAIN (0xc657c2).
    auto *const socket = static_cast<cRZNetStreamSSLSocket *>(bio->ptr);
    return BIO_sock_non_fatal_error(socket != nullptr ? socket->GetError() : 0) != 0;
}

int __cdecl cRZNetStreamSSLSocket::BioWrite(bio_st *bio, const char *data, int size)
{
    if (data == nullptr) return 0;
    int32_t sent = size;
    const bool ok = static_cast<cRZNetStreamSSLSocket *>(bio->ptr)->cRZNetStreamSocket::Send(data, &sent, 0);
    BIO_clear_retry_flags(bio);
    if (ok) return sent;
    if (BioShouldRetry(bio)) BIO_set_retry_write(bio);
    return 0;
}

int __cdecl cRZNetStreamSSLSocket::BioRead(bio_st *bio, char *buffer, int size)
{
    if (buffer == nullptr) return 0;
    int32_t received = size;
    const bool ok = static_cast<cRZNetStreamSSLSocket *>(bio->ptr)->cRZNetStreamSocket::Receive(buffer, &received);
    BIO_clear_retry_flags(bio);
    if (ok) return received;
    if (BioShouldRetry(bio)) BIO_set_retry_read(bio);
    return 0;
}

int __cdecl cRZNetStreamSSLSocket::BioPuts(bio_st *bio, const char *text)
{
    return BioWrite(bio, text, static_cast<int>(std::strlen(text)));
}

long __cdecl cRZNetStreamSSLSocket::BioCtrl(bio_st *bio, int command, long number, void *pointer)
{
    switch (command) {
    case BIO_CTRL_RESET: BioDestroy(bio); return 0;
    case BIO_CTRL_GET_CLOSE: return bio->shutdown;
    case BIO_CTRL_SET_CLOSE: bio->shutdown = number; return 1;
    case BIO_CTRL_FLUSH:
    case BIO_CTRL_DUP: return 1;
    case BIO_C_SET_FD:
        bio->num = *static_cast<int *>(pointer);
        bio->shutdown = number;
        bio->init = 1;
        return 1;
    case BIO_C_GET_FD:
        if (!bio->init) return -1;
        if (pointer != nullptr) *static_cast<int *>(pointer) = bio->num;
        return bio->num;
    default: return 0;
    }
}

int __cdecl cRZNetStreamSSLSocket::BioCreate(bio_st *bio)
{
    bio->init = 1;
    bio->num = 0;
    bio->ptr = nullptr;
    bio->flags = 0;
    return 1;
}

int __cdecl cRZNetStreamSSLSocket::BioDestroy(bio_st *bio)
{
    if (bio == nullptr) return 0;
    if (bio->shutdown) {
        if (bio->init) static_cast<cRZNetStreamSSLSocket *>(bio->ptr)->CloseDirection(kBothDirections);
        bio->init = 0;
        bio->flags = 0;
    }
    return 1;
}

// ---- adapters -------------------------------------------------------------------------------------------------------

cRZNetStreamSSLSocket *__fastcall cRZNetStreamSSLSocketAdapters::Construct(void *memory)
{
    return ::new (memory) cRZNetStreamSSLSocket;
}
