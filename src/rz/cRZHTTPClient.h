#pragma once
// cRZHTTPClient (0x164 bytes) and cRZHTTPPing (0x10 bytes), RVAs 1.18.0.187. The client queues requests
// (cRZHTTPMessage) and starts a worker thread that sends them one after another; the worker (rz/cRZHTTPClientWorker.cpp)
// reports progress and completion to the client's message target (cGZWWWSystem or cTSWebService).
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "rz/cIGZNetSocket.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZFile.h"
#include "rz/cRZHTTPMessage.h"
#include "rz/cRZNameLookup.h"
#include "rz/cRZString.h"
#include "rz/cRZThread.h"

#include <cstddef>
#include <cstdint>
#include <list>

// An IPv4 address in the layout of sockaddr_in, with the host's name.
struct cRZNetAddress {
    static constexpr uint16_t kFamilyInternet = 2; // AF_INET

    cRZNetAddress() = default;                      // no address yet
    cRZNetAddress(uint16_t port, uint32_t address); // 0x998ae8

    void Set(uint16_t port, uint32_t address); // 0x998bb6
    void SetPort(uint16_t port);               // 0x998bd8
    void SetAddress(uint32_t address);         // folded 0x1489e0 (not hooked)
    void SetAddressText(const char *text);     // 0x998bf5: "1.2.3.4", as ParseAddress reads it
    void SetHostName(const char *name);        // 0x998bed
    void ClearPadding();                       // 0x998be4
    uint16_t GetPort() const;                  // 0x998b64
    uint8_t GetPortByte(int32_t index) const;    // 0x998b69: the first (0) is the high one, 2 and 3 are 0
    uint8_t GetAddressByte(int32_t index) const; // 0x998b8f: the first (0) is the "1" of 1.2.3.4
    cRZSocketAddress GetSocketAddress() const; // what the sockets take
    void SetSocketAddress(const cRZSocketAddress &address); // and give

    // 0x998ba6 (__cdecl): whether Winsock reads the text as an address in numbers.
    static bool __cdecl IsAddress(const char *text);
    // 0x998b21 (__cdecl): the address (network order) in "1.2.3.4" or in digits alone (one number); kNoAddress for others.
    static constexpr uint32_t kNoAddress = 0xffffffff;
    static uint32_t __cdecl ParseAddress(const char *text);

    uint16_t mFamily = 0;  // +0x00
    uint16_t mPort = 0;    // +0x02 in network order
    uint32_t mAddress = 0; // +0x04 in network order
    uint32_t mPadding[2] = {}; // +0x08
    cRZString mHostName;   // +0x10
};
static_assert(sizeof(cRZNetAddress) == 0x30 && offsetof(cRZNetAddress, mHostName) == 0x10, "cRZNetAddress layout");

struct cRZHTTPTransaction {
    enum Status : uint32_t {
        kStatusDone = 0,
        kStatusQueued = 1,
        kStatusNoStream = 2,       // no socket could be made
        kStatusBadRequest = 3,     // the method is none we know
        kStatusUnknownHost = 4,    // the name lookup failed
        kStatusNotConnected = 5,
        kStatusTimedOut = 6,
        kStatusTransferFailed = 7,
        kStatusAborted = 8,
        kStatusRefused = 9,        // the server's answer is an error, or a redirection that leads nowhere
        kStatusUnauthorized = 10,  // that error is 401
    };
    static constexpr uint32_t kMaxAttempts = 3; // over a connection that was kept from the request before

    uint32_t mId = 0;                    // +0x00
    uint32_t mStatus = kStatusQueued;    // +0x04
    uint32_t mStartTime = 0;             // +0x08 when the worker took it (seconds since 1970); the timeout counts from it
    uint32_t mAttempts = 1;              // +0x0c redirections count too
    uint32_t mProgress = 0;              // +0x10 in percent: 0, and 100 at the end
    cRZHTTPMessage *mRequest = nullptr;  // +0x14 counted
    cRZHTTPMessage *mResponse = nullptr; // +0x18 counted
    void *mUserData = nullptr;           // +0x1c
    uint32_t mDownloadSize = 0;          // +0x20 the size of the body a GET brought
    uint32_t mUploadSize = 0;            // +0x24 the size of the body a POST or PUT sent
};
static_assert(sizeof(cRZHTTPTransaction) == 0x28 && offsetof(cRZHTTPTransaction, mRequest) == 0x14 &&
                  offsetof(cRZHTTPTransaction, mUserData) == 0x1c,
              "cRZHTTPTransaction layout");

class cRZHTTPClient;
class cRZURL;

// The state the client shares with its worker thread, which frees it when it ends.
struct cRZHTTPWorker {
    cRZHTTPClient *mClient = nullptr;          // +0x00
    bool mRunning = false;                     // +0x04
    bool mStop = false;                        // +0x05
    bool mAbort = false;                       // +0x06
    int32_t mHoldCount = 0;                    // +0x08 above 0 the thread takes no request, and does not end
    cIGZNetStreamSocket *mStream = nullptr;    // +0x0c the open connection
    uint32_t mConnectionKind = 0;              // +0x10 mStream's cRZHTTPClient::ConnectionKind
    cRZHTTPTransaction *mCurrent = nullptr;    // +0x14
    cRZThread mThread;                         // +0x18
};
static_assert(sizeof(cRZHTTPWorker) == 0x20 && offsetof(cRZHTTPWorker, mHoldCount) == 8 &&
                  offsetof(cRZHTTPWorker, mStream) == 0xc && offsetof(cRZHTTPWorker, mCurrent) == 0x14 &&
                  offsetof(cRZHTTPWorker, mThread) == 0x18,
              "cRZHTTPWorker layout");

class cRZHTTPClient : public cIGZUnknown {
public:
    static constexpr uint32_t kVTable = 0xe5d2e4; // the game's
    static const void *OwnVTable();

    cRZHTTPClient();                                         // 0x98d74e (Ghidra's 0x98d75b is inside it)
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, folded 0x1b945c (id 1)
    uint32_t AddRef() override;                              // slot 1, folded 0x145260
    uint32_t Release() override;                             // slot 2, 0x9910b0
    virtual ~cRZHTTPClient();                                // slot 3, 0x98da71; the destructor 0x98d8f7
    virtual bool Init();                                     // slot 4, folded 0x98f811
    virtual bool Shutdown();                                 // slot 5, 0x9912b2
    cRZHTTPClient(const cRZHTTPClient &) = delete;
    cRZHTTPClient &operator=(const cRZHTTPClient &) = delete;

    void SetTarget(cIGZMessageTarget2 *target);        // 0x991253 (one body with RZRefField::AssignRefAlways)
    void SetTempDirectory(const cRZString *directory); // 0x9911ff: closed with a backslash
    void SetTempExtension(const cRZString *extension); // 0x991240
    void SetTimeout(uint32_t seconds);                 // 0x99127a

    // 0x98db95: queues a request and returns its id, 0 when it was refused. `body` (for kMethodPut, which needs one) is
    // the text to send, or with `bodyIsFile` the name of the file to send.
    uint32_t Request(uint32_t method, const cRZString *url, const cRZString *body, bool bodyIsFile,
                     const rzhttp::HeaderField *headers, uint32_t headerCount, void *userData);
    // 0x98da93: queues a message (which needs a method and a URL); its id, or 0.
    uint32_t Send(cRZHTTPMessage *message, void *userData);

    // 0x98f196: the transaction with that id, waiting or being worked on; false (and null) when there is none.
    bool FindTransaction(uint32_t id, cRZHTTPTransaction **transaction);
    // 0x98f21e: a copy of it, taken under the lock. Its messages are not counted for the copy.
    bool GetTransaction(uint32_t id, cRZHTTPTransaction *copy);

    bool Cancel(uint32_t id); // 0x98e35d: false for an unknown id
    bool CancelAll();         // 0x98e28b
    // 0x99027a: adds or takes away one hold on the worker; returns the holds left (0 without a worker).
    int32_t HoldWorker(bool hold);

    void StartWorker();                           // 0x98e6b9
    bool AbortWorker();                           // 0x98e2e6: gives the worker up; a new one takes the rest of the queue
    void DrainStream(cIGZNetStreamSocket *stream); // 0x98e473: reads what is left, then closes
    // 0x9902d8: received data to the log file (when that is on) and the report service. `size` -1: a C string.
    void LogReceived(const char *data, uint32_t size);

    // The worker thread and its steps: rz/cRZHTTPClientWorker.cpp.

    // The messages to the target: void 1 the client, void 3 the cRZHTTPTransaction.
    static constexpr uint32_t kMessageDone = 0x789af322;     // data 2: whether it went well
    static constexpr uint32_t kMessageProgress = 0x789af323; // void 2: a cRZTransferProgress
    enum Connection : uint32_t { kConnectionPlain = 1, kConnectionSecure = 2 };
    // The length ReadBody takes for a body that ends when the server closes the connection.
    static constexpr int32_t kUntilClosed = 0x7fffffff;

    // 0x99134b: the thread's routine. `worker` is a cRZHTTPWorker; the reference StartWorker took for it is released.
    static uint32_t __stdcall WorkerThread(void *worker);
    // 0x99159e: takes requests from the queue until it is empty or the worker is told to stop, then frees the worker.
    uint32_t Run(cRZHTTPWorker *worker);

    uint32_t ConnectionKind(cRZURL *url); // 0x98f53b
    // 0x98dc78: a new socket for that URL's kind of connection, not connected; false (and null) when there is none.
    bool CreateStream(cRZURL *url, cIGZNetStreamSocket **stream);
    void CloseStream(cIGZNetStreamSocket *stream); // 0x98ef05: drained, shut down and released

    // 0x98dd4a: writes the request line and the header fields to mHeaderText, a Host field added when there is none.
    // False for a method it does not know.
    bool FormatRequest(cRZHTTPMessage *request);
    // 0x990e09: receives until the response's header is whole, parses it and returns the status code; 0 when that failed
    // (the transaction's status may tell why). What came after the header is in the body then. With `skipInformational`
    // (nobody asks for it) a 1xx header is passed over.
    uint32_t ReadHeaders(cRZHTTPWorker *worker, cRZHTTPMessage *response, cRZHTTPTransaction *transaction,
                         bool skipInformational);
    // 0x990380: receives the rest of the response's body, `length` bytes in all or in chunks; one that gets large goes on
    // in a file. Returns its size, 0 when that failed. What was received beyond the body goes to `excess`.
    uint32_t ReadBody(cRZHTTPWorker *worker, cRZHTTPMessage *response, std::string *excess, cRZHTTPTransaction *transaction,
                      int32_t length, bool chunked);
    // 0x98e903: sets the transaction's status from the response's code, or follows a redirection: the request goes back to
    // the queue, and the answer is kRequeued. The worker, `excess` and `keepAlive` are not used.
    enum AnswerResult : uint32_t { kAnswered = 0, kRequeued = 1 };
    uint32_t HandleAnswer(cRZHTTPWorker *worker, cRZHTTPTransaction *transaction, uint32_t method, uint32_t code,
                          std::string *excess, bool keepAlive);
    void Requeue(cRZHTTPTransaction *transaction); // to the front of the queue, for another attempt
    // 0x98e81c: tells the target, and releases the transaction's messages. Always true.
    bool Complete(cRZHTTPTransaction *transaction);

    // 0x98ed2a: tells the target of a transfer of more than 2 KB when it has got ten percent further than *lastPercent,
    // which is then brought up to date; whether it did.
    bool ReportProgress(cRZHTTPTransaction *transaction, uint32_t done, int32_t total, uint32_t *lastPercent);
    // 0x991139: a message with `sender` as void 1, `value` as void 2 and the transaction as void 3.
    void Notify(uint32_t type, cRZHTTPClient *sender, void *value, cRZHTTPTransaction *transaction);
    void LogSent(const char *data, uint32_t size); // 0x99237d: as LogReceived

    bool mStarted = false;                    // +0x004
    uint32_t mRefCount = 0;                   // +0x008
    uint32_t mUnusedC = 0;              // +0x00c unused: 0 from the constructor
    cIGZMessageTarget2 *mTarget = nullptr;    // +0x010 counted
    // Unused, as +0x34, +0x9c and +0xbc: made by 0x98d74e, never read or written
    cRZString mUnused14; // +0x014
    cRZString mUnused34;                // +0x034
    uint32_t mLastRequestId = 0;              // +0x054
    cRZString mTempDirectory;                 // +0x058 for the bodies kept in files
    cRZString mTempExtension;                 // +0x078
    bool mLogToFiles = false;                 // +0x098
    cRZString mUnused9C;                // +0x09c
    cRZString mUnusedBC;                // +0x0bc
    cRZFile *mReceivedLog = nullptr;          // +0x0dc owned
    cRZFile *mSentLog = nullptr;              // +0x0e0 owned
    cRZCriticalSection mLock;                 // +0x0e4 guards the queue and mWorker
    cRZHTTPWorker *mWorker = nullptr;         // +0x0ec
    std::list<cRZHTTPTransaction> mQueue;     // +0x0f0
    cRZNameLookup *mNameLookup = nullptr;     // +0x0f8 owned
    cRZNetAddress mAddress{0, 0};             // +0x0fc
    cRZString mProxyHost;                     // +0x12c
    uint16_t mProxyPort = 0;                  // +0x14c
    uint32_t mTimeoutSeconds = 15;            // +0x150
    uint32_t mBytesSent = 0;                  // +0x154
    uint32_t mBytesReceived = 0;              // +0x158
    uint32_t mBodyBytesReceived = 0;          // +0x15c of the last response
    uint32_t mBodyBytesSent = 0;              // +0x160 of the current request
};
static_assert(sizeof(cRZHTTPClient) == 0x164, "cRZHTTPClient size");
static_assert(offsetof(cRZHTTPClient, mTarget) == 0x10 && offsetof(cRZHTTPClient, mLastRequestId) == 0x54 &&
                  offsetof(cRZHTTPClient, mTempDirectory) == 0x58 && offsetof(cRZHTTPClient, mTempExtension) == 0x78 &&
                  offsetof(cRZHTTPClient, mLogToFiles) == 0x98 && offsetof(cRZHTTPClient, mReceivedLog) == 0xdc &&
                  offsetof(cRZHTTPClient, mLock) == 0xe4 && offsetof(cRZHTTPClient, mWorker) == 0xec &&
                  offsetof(cRZHTTPClient, mQueue) == 0xf0 && offsetof(cRZHTTPClient, mNameLookup) == 0xf8 &&
                  offsetof(cRZHTTPClient, mAddress) == 0xfc && offsetof(cRZHTTPClient, mProxyHost) == 0x12c &&
                  offsetof(cRZHTTPClient, mProxyPort) == 0x14c && offsetof(cRZHTTPClient, mTimeoutSeconds) == 0x150 &&
                  offsetof(cRZHTTPClient, mBodyBytesSent) == 0x160,
              "cRZHTTPClient layout");

// How many pings were asked for: the number of the last one.
TS2_OWNED_STATIC(uint32_t, 10f4fc8);

// Measures how long connecting to a host takes. cTSWebService has one, to see whether the network is there.
class cRZHTTPPing : public cIGZUnknown {
public:
    static constexpr uint32_t kVTable = 0xe5d690; // the game's
    static const void *OwnVTable();

    static constexpr uint32_t kMessageDone = 0x243fc6fc; // void 1: the ping, data 2: whether it connected, void 3: the Job
    static constexpr uint32_t kNoAnswer = 0xffffffff;
    static constexpr uint16_t kDefaultPort = 80;

    // One ping on its way to its thread, which deletes it.
    struct Job {
        // DEVIATION(init): 0x9924e5 makes the address's family (0) and the host's name only; StartPing stores the rest.
        Job();
        ~Job() {} // its scalar deleting destructor is 0x99253d

        cRZHTTPPing *mPing = nullptr;          // +0x00
        uint32_t mId = 0;                      // +0x04
        cRZNetAddress mAddress;                // +0x08 the host's name; without one, the address
        uint32_t *mElapsed = nullptr;          // +0x38
        cIGZMessageTarget2 *mTarget = nullptr; // +0x3c a reference the thread releases
    };

    cRZHTTPPing();  // 0x992502
    ~cRZHTTPPing(); // 0x99252e, not virtual
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, folded 0x1b945c (id 1)
    uint32_t AddRef() override;                              // slot 1, folded 0x145260
    uint32_t Release() override;                             // slot 2, 0x992844
    virtual bool Init();                                     // slot 3, folded 0x98f811
    virtual bool Shutdown();                                 // slot 4, folded 0x79c53b
    virtual uint32_t GetValue();                             // slot 5, folded 0x145770
    virtual void SetValue(uint32_t value);                   // slot 6, folded 0x149c60

    // 0x9925f0: whether `host` ("name", "name:port" or "1.2.3.4") takes a connection, and after how many milliseconds.
    // With a target the ping runs on a thread of its own, the answer is true at once and the target gets kMessageDone.
    // `id` and `elapsed` may be null.
    bool Ping(const cRZString *host, uint32_t *id, cIGZMessageTarget2 *target, uint32_t *elapsed);
    void StartPing(const cRZString *host, uint32_t *elapsed, cIGZMessageTarget2 *target, uint32_t id); // 0x992566
    bool PingHost(const cRZString *host, uint32_t *elapsed);           // 0x992714: looks the address up
    bool PingAddress(const cRZNetAddress *address, uint32_t *elapsed); // 0x99264d: kNoAnswer when it fails
    static uint32_t __stdcall RunJob(void *job);                       // 0x992868: the thread

    bool mStarted = false;  // +0x04
    uint32_t mRefCount = 0; // +0x08
    uint32_t mValue = 0;    // +0x0c read and written by slots 5 and 6 only
};
static_assert(sizeof(cRZHTTPPing) == 0x10 && offsetof(cRZHTTPPing, mValue) == 0xc, "cRZHTTPPing layout");
static_assert(sizeof(cRZHTTPPing::Job) == 0x40 && offsetof(cRZHTTPPing::Job, mAddress) == 8 &&
                  offsetof(cRZHTTPPing::Job, mElapsed) == 0x38 && offsetof(cRZHTTPPing::Job, mTarget) == 0x3c,
              "cRZHTTPPing::Job layout");

namespace rzhttp {

// 0x98e416 (__cdecl): formats into `text` and returns the length. A text of 0x400 characters or more is dropped: `text` is
// emptied then.
int __cdecl FormatText(std::string *text, const char *format, ...);

} // namespace rzhttp

extern "C" const uint8_t cRZNetAddress_Constructor; // 0x998ae8
extern "C" const uint8_t cRZHTTPClient_Constructor; // 0x98d74e
extern "C" const uint8_t cRZHTTPClient_Destructor;  // 0x98d8f7
extern "C" const uint8_t cRZHTTPPing_Constructor;   // 0x992502
extern "C" const uint8_t cRZHTTPPing_Destructor;    // 0x99252e
extern "C" const OwnedVTable ts2_cRZHTTPClient_vftable;
extern "C" const OwnedVTable ts2_cRZHTTPPing_vftable;
inline const void *cRZHTTPClient::OwnVTable() { return &ts2_cRZHTTPClient_vftable; }
inline const void *cRZHTTPPing::OwnVTable() { return &ts2_cRZHTTPPing_vftable; }

struct cRZHTTPClientAdapters {
    static uint32_t __fastcall Release(cRZHTTPClient *self);                                            // 0x9910b0
    static cRZHTTPClient *__fastcall DeletingDestructor(cRZHTTPClient *self, void *, uint32_t flags);   // 0x98da71
    static bool __fastcall Shutdown(cRZHTTPClient *self);                                               // 0x9912b2
};
struct cRZHTTPPingAdapters {
    using Job = cRZHTTPPing::Job;
    static Job *__fastcall ConstructJob(Job *self);                                  // 0x9924e5
    static Job *__fastcall DeletingDestructorJob(Job *self, void *, uint32_t flags); // 0x99253d
    static uint32_t __fastcall Release(cRZHTTPPing *self); // 0x992844
};
