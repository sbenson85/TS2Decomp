#pragma once
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZNetSSLManager.h"
#include "rz/cRZNetSocket.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

struct bio_st;           // OpenSSL's BIO
struct bio_method_st;    // BIO_METHOD

// A stream socket that talks SSL (RVAs 1.18.0.187), made by cIGZNetSSLManager::CreateSocket. OpenSSL reads and writes the plain stream
// through a BIO of ours over it. It has no events: it always waits.
class cRZNetStreamSSLSocket : public cIGZNetStreamSSLSocket, public cRZNetStreamSocket {
public:
    static constexpr uint32_t kVTable = 0xe9e178;       // the game's, +0
    static constexpr uint32_t kStreamVTable = 0xe9e1b4; // +4
    static constexpr uint32_t kSocketVTable = 0xe9e20c; // +8

    cRZNetStreamSSLSocket(); // 0xc6524c
    // 0xc652b2; the deleting destructor is 0xc6532d, reached from the socket face's slot 62, 0xc65325
    ~cRZNetStreamSSLSocket() noexcept override {}

    bool QueryInterface(uint32_t riid, void **out) override; // 0xc65689 (thunks 0xc656ab, 0xc656b3)
    uint32_t AddRef() override;                              // folded 0x146a40 (0x37b3c3, 0x473592)
    uint32_t Release() override;                             // 0xc65711 (0xc6572c, 0xc65734)

    // cIGZNetStreamSSLSocket; Init, Shutdown and Close are the other faces' too
    cIGZNetStreamSocket *GetStreamSocket() override;      // folded 0x1c04e0
    bool Init() override;                                 // 0xc65667 (0xc65681)
    bool Shutdown() override;                             // 0xc658bb (0xc658d4)
    bool GetUseSSL() override;                            // folded 0x1fc030
    void SetUseSSL(bool use) override;                    // folded 0x1fc0f0
    ssl_st *GetSSL() override;                            // folded 0x251bf0
    bool SetSSL(ssl_st *ssl) override;                    // 0xc65876
    void GetPeerName(cIGZString *name) override;          // 0xc655b1
    void SetPeerName(const cIGZString *name) override;    // 0xc65882
    cIGZNetSSLManager *GetManager() override;             // folded 0x239670
    bool SetManager(cIGZNetSSLManager *manager) override; // 0xc658aa

    // cIGZNetStreamSocket
    bool Close() override;                                                                 // 0xc65402 (0xc65440)
    bool Connect(bool *connected, uint32_t timeout) override;                              // 0xc65448
    bool Accept(NetSocketHandle *handle, cRZSocketAddress *from, bool *accepted) override; // 0xc6534f
    bool Receive(void *buffer, int32_t *size) override;                                    // 0xc656bb
    bool Peek(void *buffer, int32_t *size) override;                                       // folded 0x1474b0: false
    bool Send(const void *data, int32_t *size, int32_t flags) override;                    // 0xc658dc: without the flags
    bool ReceiveOutOfBand(void *buffer, int32_t *size) override;                           // folded 0x1474b0: false
    bool SendOutOfBand(const void *data, int32_t *size, int32_t flags) override;           // folded 0x1474a0: false

    // cIGZNetSocket and what cRZNetSocket adds
    bool Open() override;                    // 0xc65511
    bool WatchConnection() override;         // folded 0x147480: false
    bool WatchAccept() override;             // folded 0x147480: false
    bool SetEvents(int32_t events) override; // folded 0x18a7a0: false
    bool StopEvents() override;              // folded 0x147480: false
    void OnFinalRelease() override;          // 0xc65591: Shutdown, then delete

    // The BIO's functions, for OpenSSL. They get the stream in BIO::ptr.
    static int __cdecl BioWrite(bio_st *bio, const char *data, int size);        // 0xc650a9
    static int __cdecl BioRead(bio_st *bio, char *buffer, int size);             // 0xc650fa
    static int __cdecl BioPuts(bio_st *bio, const char *text);                   // 0xc6514a
    static long __cdecl BioCtrl(bio_st *bio, int command, long number, void *pointer); // 0xc6516c
    static int __cdecl BioCreate(bio_st *bio);                                   // 0xc65203
    static int __cdecl BioDestroy(bio_st *bio);                                  // 0xc65219

private:
    bool Handshake(int result);                      // what Connect and Accept share: the peer's name checked, or all closed
    bool KeepResult(int result, int32_t *size);      // what Receive and Send share
    bool GetSessionName(cRZString *name);            // 0xc655f7: "host:port"; false without a host
    void RestoreSession();                           // 0xc6573c: goes on with the manager's session for the peer, if it has one
    void SaveSession();                              // 0xc657f2

    static const bio_method_st *BioMethod();                                     // 0x1085bf0
    static bool BioShouldRetry(bio_st *bio);                                     // 0xc657c2

public:
    // How the peer left, as the last read or write found it.
    enum CloseState : uint32_t { kCloseUnknown = 0, kCloseBroken = 1, kCloseNotified = 2 };

    bool mUseSSL = true;           // +0x70
    bool mOpenedWithSSL = false;   // +0x71 set by Open; nothing asks
    ssl_st *mSSL = nullptr;        // +0x74 owned
    bio_st *mBio = nullptr;        // +0x78 the SSL's
    CloseState mCloseState = kCloseUnknown;       // +0x7c
    cRZAutoRefCount<cIGZNetSSLManager> mManager;  // +0x80 until Shutdown
    cRZString mPeerName;           // +0x84
};
static_assert(sizeof(cRZNetStreamSSLSocket) == 0xa4, "cRZNetStreamSSLSocket size");
static_assert(offsetof(cRZNetStreamSSLSocket, mUseSSL) == 0x70 && offsetof(cRZNetStreamSSLSocket, mSSL) == 0x74 &&
                  offsetof(cRZNetStreamSSLSocket, mCloseState) == 0x7c && offsetof(cRZNetStreamSSLSocket, mManager) == 0x80 &&
                  offsetof(cRZNetStreamSSLSocket, mPeerName) == 0x84,
              "cRZNetStreamSSLSocket layout");

struct cRZNetStreamSSLSocketAdapters {
    static cRZNetStreamSSLSocket *__fastcall Construct(void *memory); // 0xc6524c
};
