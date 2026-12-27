#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cIGZNetSocket.h"
#include "rz/cRZSocketError.h"

#include <cstddef>
#include <cstdint>

class cIGZMessage2Standard;
struct HWND__;

// The network sockets over Winsock (RVAs 1.18.0.187): cRZNetSocket, the plain one, and the datagram and stream sockets, which have it as
// their second base. cIGZNetManager::CreateSocket makes the two; the HTTP client's worker makes stream sockets for its connections. The
// game's three constructors are hooked to ours, so every socket carries our vtables; the original's other members were reached only from
// its own, but for the destructor.
//
// A socket answers "events" (SetEvents) through a hidden window of its own: Winsock posts them there, and the window procedure, on the
// thread that made the window, hands them to OnSocketEvent, which tells the message target.
class cRZNetSocket : public cIGZNetSocket {
public:
    static constexpr uint32_t kVTable = 0xe5d98c; // the game's, 66 slots

    cRZNetSocket(); // 0x999919
    cRZNetSocket(const cRZNetSocket &) = delete;
    cRZNetSocket &operator=(const cRZNetSocket &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // 0x99adcc
    uint32_t AddRef() override;                              // folded 0x145260
    uint32_t Release() override;                             // 0x99afef: the last one runs OnFinalRelease

    bool Init() override;     // folded 0x98f811
    bool Shutdown() override; // 0x99b44a
    uint32_t GetUnidentified14() override;           // folded 0x149d00
    void SetUnidentified14(uint32_t value) override; // folded 0x20daf0
    bool IsOpen() override;                          // 0x99aa72
    NetSocketHandle GetHandle() override;            // folded 0x149cf0
    bool SetHandle(NetSocketHandle handle) override; // folded 0x1eec40
    bool Close() override;                           // 0x999b89
    bool CloseDirection(int32_t which) override;     // 0x99b3f0
    bool Open() override;                            // 0x999cb2
    bool Bind() override;                            // 0x999b7f
    bool BindTo(const cRZSocketAddress *address) override;                 // 0x999b2a: which becomes the local address
    bool SetType(int32_t family, int32_t type, int32_t protocol) override; // 0x99b3d6
    void SetKeepOpen(bool keep) override;                                  // folded 0x6b7da0

    bool GetLocalAddressOf(cRZSocketAddress *out, const NetSocketHandle *handle) override;  // 0x99a729
    bool GetLocalAddress(cRZSocketAddress *out) override;                                   // 0x99a462
    bool SetLocalAddress(const cRZSocketAddress *address) override;                         // 0x99b196
    bool GetRemoteAddressOf(cRZSocketAddress *out, const NetSocketHandle *handle) override; // 0x99a4e1
    bool GetRemoteAddress(cRZSocketAddress *out) override;                                  // 0x99a472
    bool SetRemoteAddress(const cRZSocketAddress *address) override;                        // 0x99b1fb

    cIGZMessageTarget2 *GetMessageTarget() override;            // folded 0x1dff70
    bool SetMessageTarget(cIGZMessageTarget2 *target) override; // 0x99b007
    bool WatchConnection() override;                            // 0x99b55f
    bool WatchAccept() override;                                // 0x99b4f0
    bool SetEvents(int32_t events) override;                    // 0x99b4f8
    bool StopEvents() override;                                 // folded 0x93e7e0
    uint32_t GetUnidentifiedC() override;                       // folded 0x145770
    void SetUnidentifiedC(uint32_t value) override;             // folded 0x149c60
    int32_t GetError() override;                                // folded 0x169f60

    bool GetAvailable(uint32_t *size, uint32_t timeout) override; // 0x99a773
    bool CanReceive(uint32_t timeout) override;                   // 0x99aa7a
    bool CanSend(uint32_t timeout) override;                      // 0x99aafd
    int32_t Poll(uint32_t which, uint32_t timeout) override;      // 0x99a928: its error is not kept

    bool GetBroadcast(bool *on) override;                      // 0x999da1
    bool GetDebug(bool *on) override;                          // 0x999dfd
    bool GetLinger(bool *on, uint32_t *seconds) override;      // 0x99a3f3
    bool GetRoute(bool *on) override;                          // 0x99a629
    bool GetKeepAlive(bool *on) override;                      // 0x99a397
    bool GetOutOfBandInline(bool *on) override;                // 0x99a482
    bool GetReceiveBufferSize(int32_t *size) override;         // 0x99a52b
    bool GetSendBufferSize(int32_t *size) override;            // 0x99a685
    bool GetReuseAddress(bool *on) override;                   // 0x99a5cf
    bool GetDebugToo(bool *on) override;                       // 0x999dfd
    bool GetSendTimeout(int32_t *milliseconds) override;       // 0x99a6d7
    bool GetReceiveTimeout(int32_t *milliseconds) override;    // 0x99a57d
    bool SetBroadcast(bool on) override;                       // 0x99b035
    bool SetDebug(bool on) override;                           // 0x99b083
    bool SetLinger(bool on, uint16_t seconds) override;        // 0x99b11f
    bool SetRoute(bool on) override;                           // 0x99b2f1
    bool SetKeepAlive(bool on) override;                       // 0x99b0d1
    bool SetOutOfBandInline(bool on) override;                 // 0x99b1aa
    bool SetReceiveBufferSize(int32_t size) override;          // 0x99b20f
    bool SetSendBufferSize(int32_t size) override;             // 0x99b342
    bool SetReuseAddress(bool on) override;                    // 0x99b2a3
    bool SetDebugToo(bool on) override;                        // 0x99b083
    bool SetSendTimeout(int32_t milliseconds) override;        // 0x99b38c
    bool SetReceiveTimeout(int32_t milliseconds) override;     // 0x99b259

    // slot 60, 0x99ab7c: an event of `handle` for the target, with Winsock's error code or 0. False when it is another socket's.
    virtual bool OnSocketEvent(NetSocketHandle handle, int32_t event, int32_t error);
    virtual bool OnMessage(cIGZMessage2Standard *message); // slot 61, folded 0x148260: before the target gets it. True
    virtual ~cRZNetSocket() {}                             // slot 62, 0x999a20 (0x9999d2 without the delete)
    virtual void OnFinalRelease();                         // slot 63, 0x999d8b: Shutdown, then delete
    virtual bool CreateMessageWindow();                    // slot 64, 0x99a855
    virtual bool DestroyMessageWindow();                   // slot 65, 0x99b486

protected:
    int32_t RecordLastError(); // Winsock's error kept in mError; returned
    bool Check(int result);    // whether a Winsock call that returned `result` succeeded (0); records the error of one that did not
    template <class T> bool GetOption(int option, T *value);
    template <class T> bool SetOption(int option, const T &value);
    bool GetFlag(int option, bool *on);
    bool SetFlag(int option, bool on);

public:
    bool mInitialized = false;       // +0x04
    uint32_t mRefCount = 0;          // +0x08
    uint32_t mUnidentifiedC = 0;     // +0x0c only slots 29 and 30 use it, and nothing calls them
    NetSocketHandle mHandle = kNoNetSocket; // +0x10
    // +0x14: only slots 5 and 6 use it, and nothing calls them. DEVIATION(init): 0x999919 leaves it unset.
    uint32_t mUnidentified14 = 0;
    bool mBound = false;             // +0x18 the last Bind succeeded; nothing asks
    // DEVIATION(init): 0x998b19 clears the family only.
    cRZSocketAddress mLocalAddress;  // +0x1a
    cRZSocketAddress mRemoteAddress; // +0x2a
    int32_t mFamily = 2;             // +0x3c AF_INET
    int32_t mType = 1;               // +0x40 SOCK_STREAM
    int32_t mProtocol = 0;           // +0x44
    cRZSocketError mError;           // +0x48
    bool mKeepOpen = false;          // +0x54
    cIGZMessageTarget2 *mTarget = nullptr; // +0x58 counted, until Shutdown
    int32_t mEvents = 0;             // +0x5c
    HWND__ **mWindow = nullptr;      // +0x60 a cell of its own on the heap that holds the event window
};
static_assert(sizeof(cRZNetSocket) == 0x64, "cRZNetSocket size");
static_assert(offsetof(cRZNetSocket, mHandle) == 0x10 && offsetof(cRZNetSocket, mBound) == 0x18 &&
                  offsetof(cRZNetSocket, mLocalAddress) == 0x1a && offsetof(cRZNetSocket, mRemoteAddress) == 0x2a &&
                  offsetof(cRZNetSocket, mFamily) == 0x3c && offsetof(cRZNetSocket, mError) == 0x48 &&
                  offsetof(cRZNetSocket, mKeepOpen) == 0x54 && offsetof(cRZNetSocket, mTarget) == 0x58 &&
                  offsetof(cRZNetSocket, mWindow) == 0x60,
              "cRZNetSocket layout");

// The size cRZNetDatagramSocket's slots 4 and 5 read and write, 512 at first.
TS2_OWNED_STATIC(uint32_t, 10623f0);

class cRZNetDatagramSocket : public cIGZNetDatagramSocket, public cRZNetSocket {
public:
    static constexpr uint32_t kVTable = 0xe5da98;       // the game's, +0
    static constexpr uint32_t kSocketVTable = 0xe5dac4; // +4

    cRZNetDatagramSocket(); // 0x9998e2; the deleting destructor is 0x9999fe

    bool QueryInterface(uint32_t riid, void **out) override; // 0x99ada2 (thunk 0x99adc4)
    uint32_t AddRef() override;                              // folded 0x999b1a (0x999b22)
    uint32_t Release() override;                             // folded 0x99afdf (0x99afe7)

    cIGZNetSocket *GetSocket() override;             // folded 0x1c04e0
    uint32_t GetMaxDatagramSize() override;          // 0x99a45c
    bool SetMaxDatagramSize(uint32_t size) override; // 0x99b188
    bool Receive(void *buffer, int32_t *size, cRZSocketAddress *from) override;            // 0x99ae2e
    bool Peek(void *buffer, int32_t *size, cRZSocketAddress *from) override;               // 0x99ac95
    bool Send(const void *data, int32_t *size) override;                                   // 0x99b603
    bool SendTo(const void *data, int32_t *size, const cRZSocketAddress *address) override; // 0x99b617
};
static_assert(sizeof(cRZNetDatagramSocket) == 0x68, "cRZNetDatagramSocket size");

class cRZNetStreamSocket : public cIGZNetStreamSocket, public cRZNetSocket {
public:
    static constexpr uint32_t kVTable = 0xe5dbd0;       // the game's, +0
    static constexpr uint32_t kSocketVTable = 0xe5dc28; // +4

    cRZNetStreamSocket(); // 0x999970; the deleting destructor is 0x999a3f

    bool QueryInterface(uint32_t riid, void **out) override; // 0x99ae04 (thunk 0x99ae26)
    uint32_t AddRef() override;                              // folded 0x999b1a (0x999b22)
    uint32_t Release() override;                             // folded 0x99afdf (0x99afe7)

    cIGZNetSocket *GetSocket() override;         // folded 0x1c04e0
    bool IsConnected() override;                 // 0x99aa01
    bool Close() override;                       // 0x999bcf (0x999bdb): both faces' slot
    bool CloseDirection(int32_t which) override; // 0x99b433 (0x99b442): both faces' slot
    bool Listen(int32_t backlog) override;       // 0x99b567
    bool StopListening() override;               // 0x99b5ab
    bool ConnectTo(const cRZSocketAddress *address, bool *connected, uint32_t timeout) override; // 0x999c90
    bool Connect(bool *connected, uint32_t timeout) override;                                    // 0x999be3
    StreamState GetState() override;                   // folded 0x254bb0
    bool SetState(StreamState state) override;         // folded 0x4cb370
    bool Accept(NetSocketHandle *handle, cRZSocketAddress *from, bool *accepted) override; // 0x999a61
    bool AcceptInto(cIGZNetStreamSocket *socket, bool *accepted) override;                 // 0x999ac6
    bool Attach(NetSocketHandle handle, const cRZSocketAddress *remote, StreamState state, int32_t family, int32_t type,
                int32_t protocol) override;                                     // 0x999cfd
    bool Receive(void *buffer, int32_t *size) override;                         // 0x99aeb7
    bool Peek(void *buffer, int32_t *size) override;                            // 0x99ad15
    bool Send(const void *data, int32_t *size, int32_t flags) override;         // 0x99b686
    bool ReceiveOutOfBand(void *buffer, int32_t *size) override;                // 0x99af52
    bool SendOutOfBand(const void *data, int32_t *size, int32_t flags) override; // 0x99b6f1

    bool OnMessage(cIGZMessage2Standard *message) override; // 0x999d32: the socket face's slot 61

    static void __cdecl CloseOnTimeout(void *handle); // 0x99b5f1: Connect's timer closes the socket, which ends the call

private:
    bool ReceiveBytes(void *buffer, int32_t *size, int flags);

public:
    StreamState mState = kStateIdle; // +0x68
};
static_assert(sizeof(cRZNetStreamSocket) == 0x6c && offsetof(cRZNetStreamSocket, mState) == 0x68, "cRZNetStreamSocket layout");

struct cRZNetSocketAdapters {
    static cRZNetDatagramSocket *__fastcall ConstructDatagram(void *memory); // 0x9998e2
    static cRZNetStreamSocket *__fastcall ConstructStream(void *memory);     // 0x999970
    static void __fastcall Destruct(cRZNetSocket *self);                     // 0x9999d2: of the FTP client's, which are members
};
