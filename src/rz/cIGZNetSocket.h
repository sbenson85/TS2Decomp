#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

// The framework's network sockets, as their users see them: a plain socket, and the datagram, stream and SSL stream sockets built on
// one. cRZNetSocket and the classes that derive from it implement them; cIGZNetManager::CreateSocket and
// cIGZNetSSLManager::CreateSocket make them. Slot numbers are those of the game's vtables (RVAs 1.18.0.187).
//
// A call answers false when it failed; GetError then tells why.

class cIGZMessageTarget2;
class cIGZNetSSLManager;
class cIGZString;
struct ssl_st; // OpenSSL's SSL

// A Winsock SOCKET.
using NetSocketHandle = uintptr_t;
constexpr NetSocketHandle kNoNetSocket = ~NetSocketHandle{0}; // INVALID_SOCKET

// An Internet address as Winsock has it (sockaddr_in), in words of 16 bits: the sockets hold theirs at odd multiples of 2.
struct cRZSocketAddress {
    uint16_t mFamily = 0;
    uint16_t mPort = 0;       // in network order
    uint16_t mAddress[2] = {}; // in network order
    uint16_t mPadding[4] = {};
};
static_assert(sizeof(cRZSocketAddress) == 0x10 && alignof(cRZSocketAddress) == 2, "cRZSocketAddress layout");

// 60 slots. The class goes on with virtuals of its own; that the interface ends here is an assumption (its table is not in the image).
class cIGZNetSocket : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcc7ccc99;
    static constexpr uint32_t kWaitForever = 0xffffffff; // a timeout; the others are milliseconds
    static constexpr int32_t kReceiving = 0, kSending = 1, kBothDirections = 2; // of CloseDirection

    virtual bool Init() = 0;     // slot 3
    virtual bool Shutdown() = 0; // slot 4: closes the socket (unless SetKeepOpen), stops the events, lets the message target go

    // A word the class only keeps (+0x14; the original's constructor leaves it unset). Nothing calls either slot.
    virtual uint32_t GetUnidentified14() = 0;           // slot 5
    virtual void SetUnidentified14(uint32_t value) = 0; // slot 6

    virtual bool IsOpen() = 0;                          // slot 7: there is a handle
    virtual NetSocketHandle GetHandle() = 0;            // slot 8
    virtual bool SetHandle(NetSocketHandle handle) = 0; // slot 9
    virtual bool Close() = 0;                           // slot 10
    virtual bool CloseDirection(int32_t which) = 0;     // slot 11: Winsock's shutdown
    virtual bool Open() = 0;                            // slot 12: a new handle of the type set; false when there is one already
    virtual bool Bind() = 0;                            // slot 13: to the local address set
    virtual bool BindTo(const cRZSocketAddress *address) = 0;                     // slot 14
    virtual bool SetType(int32_t family, int32_t type, int32_t protocol) = 0;     // slot 15: socket's arguments
    virtual void SetKeepOpen(bool keep) = 0;                                      // slot 16: Shutdown leaves the handle open

    virtual bool GetLocalAddressOf(cRZSocketAddress *out, const NetSocketHandle *handle) = 0;  // slot 17
    virtual bool GetLocalAddress(cRZSocketAddress *out) = 0;                                   // slot 18
    virtual bool SetLocalAddress(const cRZSocketAddress *address) = 0;                         // slot 19: for Bind
    virtual bool GetRemoteAddressOf(cRZSocketAddress *out, const NetSocketHandle *handle) = 0; // slot 20
    virtual bool GetRemoteAddress(cRZSocketAddress *out) = 0;                                  // slot 21
    virtual bool SetRemoteAddress(const cRZSocketAddress *address) = 0;                        // slot 22: for Connect and Send

    // The target is told of the events asked for, by a message of type kMessageEvents + event: void 1 the cIGZNetSocket, data 2 whether
    // it is an error. The events are Winsock's FD_ bits.
    static constexpr uint32_t kMessageEvents = 0xab2045c2;
    static constexpr int32_t kEventRead = 1, kEventWrite = 2, kEventOutOfBand = 4, kEventAccept = 8, kEventConnect = 0x10,
                             kEventClose = 0x20;
    virtual cIGZMessageTarget2 *GetMessageTarget() = 0;            // slot 23
    virtual bool SetMessageTarget(cIGZMessageTarget2 *target) = 0; // slot 24
    virtual bool WatchConnection() = 0;                            // slot 25: every event but accept
    virtual bool WatchAccept() = 0;                                // slot 26
    virtual bool SetEvents(int32_t events) = 0;                    // slot 27
    virtual bool StopEvents() = 0;                                 // slot 28

    // A word the class only keeps (+0x0c, 0 at first). Nothing calls either slot.
    virtual uint32_t GetUnidentifiedC() = 0;           // slot 29
    virtual void SetUnidentifiedC(uint32_t value) = 0; // slot 30

    virtual int32_t GetError() = 0; // slot 31: the last one, in the framework's codes (cRZSocketError)

    // slot 32: how many bytes can be read, after waiting for any
    virtual bool GetAvailable(uint32_t *size, uint32_t timeout) = 0;
    virtual bool CanReceive(uint32_t timeout) = 0; // slot 33: waits until it can or the time is over. An error drops the handle
    virtual bool CanSend(uint32_t timeout) = 0;    // slot 34
    static constexpr uint32_t kPollReceive = 1, kPollSend = 2;
    static constexpr int32_t kPollError = -4;
    virtual int32_t Poll(uint32_t which, uint32_t timeout) = 0; // slot 35: the kPoll bits that can now, or kPollError

    // Winsock's options.
    virtual bool GetBroadcast(bool *on) = 0;                        // slot 36
    virtual bool GetDebug(bool *on) = 0;                            // slot 37
    virtual bool GetLinger(bool *on, uint32_t *seconds) = 0;        // slot 38
    virtual bool GetRoute(bool *on) = 0;                            // slot 39: not SO_DONTROUTE
    virtual bool GetKeepAlive(bool *on) = 0;                        // slot 40
    virtual bool GetOutOfBandInline(bool *on) = 0;                  // slot 41
    virtual bool GetReceiveBufferSize(int32_t *size) = 0;           // slot 42
    virtual bool GetSendBufferSize(int32_t *size) = 0;              // slot 43
    virtual bool GetReuseAddress(bool *on) = 0;                     // slot 44
    virtual bool GetDebugToo(bool *on) = 0;                         // slot 45: the same function as slot 37 in the image
    virtual bool GetSendTimeout(int32_t *milliseconds) = 0;         // slot 46
    virtual bool GetReceiveTimeout(int32_t *milliseconds) = 0;      // slot 47
    virtual bool SetBroadcast(bool on) = 0;                         // slot 48
    virtual bool SetDebug(bool on) = 0;                             // slot 49
    virtual bool SetLinger(bool on, uint16_t seconds) = 0;          // slot 50
    virtual bool SetRoute(bool on) = 0;                             // slot 51
    virtual bool SetKeepAlive(bool on) = 0;                         // slot 52
    virtual bool SetOutOfBandInline(bool on) = 0;                   // slot 53
    virtual bool SetReceiveBufferSize(int32_t size) = 0;            // slot 54
    virtual bool SetSendBufferSize(int32_t size) = 0;               // slot 55
    virtual bool SetReuseAddress(bool on) = 0;                      // slot 56
    virtual bool SetDebugToo(bool on) = 0;                          // slot 57: the same function as slot 49 in the image
    virtual bool SetSendTimeout(int32_t milliseconds) = 0;          // slot 58
    virtual bool SetReceiveTimeout(int32_t milliseconds) = 0;       // slot 59
};

// The transfers of the two kinds below take the size of the buffer in *size and leave there what was moved. With no room (0) they answer
// true and do nothing. A call that would have had to wait moves nothing and answers true.

// The game's vtable 0xe5d8f8, 10 slots.
class cIGZNetDatagramSocket : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xec7ccc9c;

    virtual cIGZNetSocket *GetSocket() = 0;             // slot 3
    virtual uint32_t GetMaxDatagramSize() = 0;          // slot 4: one number for all sockets, which none of them looks at
    virtual bool SetMaxDatagramSize(uint32_t size) = 0; // slot 5
    virtual bool Receive(void *buffer, int32_t *size, cRZSocketAddress *from) = 0;            // slot 6
    virtual bool Peek(void *buffer, int32_t *size, cRZSocketAddress *from) = 0;               // slot 7: it stays to be received
    virtual bool Send(const void *data, int32_t *size) = 0;                                   // slot 8: to the remote address set
    virtual bool SendTo(const void *data, int32_t *size, const cRZSocketAddress *address) = 0; // slot 9
};

// The game's vtable 0xe5d924, 21 slots.
class cIGZNetStreamSocket : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xec7cccb5;
    enum StreamState : uint32_t { kStateIdle = 0, kStateConnected = 2, kStateListening = 3, kStateClosing = 4 };

    virtual cIGZNetSocket *GetSocket() = 0;                 // slot 3
    virtual bool IsConnected() = 0;                         // slot 4: the handle is still good. An error drops it
    virtual bool Close() = 0;                               // slot 5
    virtual bool CloseDirection(int32_t which) = 0;         // slot 6: as cIGZNetSocket's
    virtual bool Listen(int32_t backlog) = 0;               // slot 7
    virtual bool StopListening() = 0;                       // slot 8
    // slot 9: Connect to `address`
    virtual bool ConnectTo(const cRZSocketAddress *address, bool *connected, uint32_t timeout) = 0;
    // slot 10: to the remote address set. True with *connected false: it goes on (a socket with events). `timeout` in milliseconds, 0 for
    // Winsock's own.
    virtual bool Connect(bool *connected, uint32_t timeout) = 0;
    virtual StreamState GetState() = 0;                           // slot 11
    virtual bool SetState(StreamState state) = 0;                 // slot 12
    // slot 13: the next connection's handle and address. True with *accepted false: there is none yet (a socket with events).
    virtual bool Accept(NetSocketHandle *handle, cRZSocketAddress *from, bool *accepted) = 0;
    virtual bool AcceptInto(cIGZNetStreamSocket *socket, bool *accepted) = 0; // slot 14: `socket` takes the connection
    virtual bool Attach(NetSocketHandle handle, const cRZSocketAddress *remote, StreamState state, int32_t family, int32_t type,
                        int32_t protocol) = 0;                               // slot 15
    virtual bool Receive(void *buffer, int32_t *size) = 0;                   // slot 16: false, and closed, at the end of the stream
    virtual bool Peek(void *buffer, int32_t *size) = 0;                      // slot 17: it stays to be received
    virtual bool Send(const void *data, int32_t *size, int32_t flags) = 0;   // slot 18: Winsock's flags
    virtual bool ReceiveOutOfBand(void *buffer, int32_t *size) = 0;          // slot 19
    virtual bool SendOutOfBand(const void *data, int32_t *size, int32_t flags) = 0; // slot 20
};

// The game's vtable 0xe9e13c, 14 slots.
class cIGZNetStreamSSLSocket : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4c7ccd39;

    virtual cIGZNetStreamSocket *GetStreamSocket() = 0; // slot 3
    virtual bool Init() = 0;                            // slot 4: false without a manager
    virtual bool Shutdown() = 0;                        // slot 5
    virtual bool GetUseSSL() = 0;                       // slot 6
    virtual void SetUseSSL(bool use) = 0;               // slot 7: before Open
    virtual ssl_st *GetSSL() = 0;                       // slot 8
    virtual bool SetSSL(ssl_st *ssl) = 0;               // slot 9
    virtual void GetPeerName(cIGZString *name) = 0;     // slot 10: the host name the peer's certificate must have
    virtual void SetPeerName(const cIGZString *name) = 0;      // slot 11
    virtual cIGZNetSSLManager *GetManager() = 0;               // slot 12
    virtual bool SetManager(cIGZNetSSLManager *manager) = 0;   // slot 13
};
