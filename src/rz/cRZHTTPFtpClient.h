#pragma once
// cRZFTPClient (0x5c bytes; RVAs 1.18.0.187): the FTP downloads of cGZWWWSystem. A worker thread (cRZFTPClientWorker.cpp) brings
// one file after another over a cRZFTPClientLowLevel. misc/ClassesRound3.h has slots 0, 2, 4 and 5 under the same name with a
// partial layout, and their hooks; the namespace keeps the two apart until that one is dropped for this class.
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZNameLookup.h"
#include "rz/cRZString.h"
#include "rz/cRZThread.h"

#include <cstddef>
#include <cstdint>
#include <list>

// What a progress message carries, from either client.
struct cRZTransferProgress {
    uint32_t mBytesDone;
    uint32_t mBytesTotal;
    uint32_t mPercent;
};

namespace rzftp {

struct cRZFTPTransfer {
    enum Status : uint32_t {
        kStatusDone = 0,
        kStatusQueued = 1, // also at the end, when the file could not be had for any reason but those below
        kStatusUnknownHost = 3,
        kStatusAborted = 7,
    };

    cRZFTPTransfer() = default;
    cRZFTPTransfer(const cRZFTPTransfer &other) = default;
    ~cRZFTPTransfer();                                      // 0x2144b9, one body with the music manager's stations': not hooked
    cRZFTPTransfer &operator=(const cRZFTPTransfer &other); // 0x994bdc

    uint32_t mId = 0;                 // +0x00
    uint32_t mStatus = kStatusQueued; // +0x04
    cRZString mUrl;                   // +0x08
    cRZString mFile;                  // +0x28 the directory to download to; when done, the file
    uint32_t mStartTime = 0;          // +0x48 when the worker took it (seconds since 1970)
    uint32_t mProgress = 0;           // +0x4c in percent: 0, and 100 at the end
    uint32_t mUserData = 0;           // +0x50
};
static_assert(sizeof(cRZFTPTransfer) == 0x54 && offsetof(cRZFTPTransfer, mFile) == 0x28 &&
                  offsetof(cRZFTPTransfer, mUserData) == 0x50,
              "cRZFTPTransfer layout");

class cRZFTPClient;

// The state the client shares with its worker thread, which frees it when it ends.
struct cRZFTPWorker {
    cRZFTPClient *mClient = nullptr;     // +0x00
    bool mRunning = false;               // +0x04
    bool mStop = false;                  // +0x05
    bool mAbort = false;                 // +0x06
    int32_t mHoldCount = 0;              // +0x08 above 0 the thread takes no transfer, and does not end. Nothing raises it
    cRZFTPTransfer *mCurrent = nullptr;  // +0x0c
};
static_assert(sizeof(cRZFTPWorker) == 0x10 && offsetof(cRZFTPWorker, mCurrent) == 0xc, "cRZFTPWorker layout");

class cRZFTPClient : public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kIid = 0x452294aa; // cGZWWWSystem's primary face answers to it too
    static constexpr uint32_t kVTable = 0xe5d738; // the game's
    static const void *OwnVTable();

    // From the worker's connection: data 2 is the bytes done, data 3 all of them.
    static constexpr uint32_t kMessageBytes = 0x5738692f;
    // To the target: void 1 is this client, void 2 the cRZTransferProgress, void 3 the cRZFTPTransfer.
    static constexpr uint32_t kMessageProgress = 0xc4eccd8d;
    // To the target: void 1 is this client, data 2 whether the file is there, void 3 the cRZFTPTransfer.
    static constexpr uint32_t kMessageDone = 0xc4eccd8c;

    cRZFTPClient(); // 0x99477f
    cRZFTPClient(const cRZFTPClient &) = delete;
    cRZFTPClient &operator=(const cRZFTPClient &) = delete;

    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, 0x997c9e
    uint32_t AddRef() override;                             // slot 1, folded
    uint32_t Release() override;                            // slot 2, 0x997e91
    bool DoMessage(void *message) override;                 // slot 3, 0x99580e: the worker's progress, passed on
    virtual ~cRZFTPClient();                                // slot 4, 0x994c1f (the body 0x994a69)
    virtual void Destroy();                                 // slot 5, 0x997654

    bool Start();    // 0x99783a: always true
    bool Shutdown(); // 0x9984f3: lets the target go
    void ReportProgress(cRZFTPTransfer *transfer, cRZTransferProgress *progress); // 0x9980f2
    void SetTarget(cIGZMessageTarget2 *target);    // 0x9981d0 (one body with RZRefField::AssignRef)
    void SetDirectory(const cRZString *directory); // 0x99818f: closed with a backslash

    // 0x994c60: queues a download and returns its id, 0 for an empty URL. A null or empty directory: the client's own.
    uint32_t Download(const cRZString *url, const cRZString *directory, uint32_t userData);
    void StartWorker(); // 0x995758

    static uint32_t __stdcall WorkerThread(void *worker); // 0x9985f6: Run, then lets the client go
    uint32_t Run(cRZFTPWorker *worker);                   // 0x998616: works the queue off, then deletes `worker`. Always 0
    bool Complete(cRZFTPTransfer *transfer);              // 0x9957f8: always true
    void ReportDone(cRZFTPTransfer *transfer);            // 0x997f73

    uint32_t mRefCount = 0;                // +0x04
    bool mStarted = false;                 // +0x08
    uint32_t mLastTransferId = 0;          // +0x0c
    cIGZMessageTarget2 *mTarget = nullptr; // +0x10 counted
    uint32_t mUnused14 = 0;          // +0x14 unused: 0 from the constructor
    uint32_t mTimeoutSeconds = 15;         // +0x18 for each wait on a server
    cRZString mDirectory;                  // +0x1c
    std::list<cRZFTPTransfer> mQueue;      // +0x3c
    cRZNameLookup *mNameLookup = nullptr;  // +0x44 owned, by pointer not by count
    cRZThread mThread;                     // +0x48
    cRZCriticalSection mLock;              // +0x50
    cRZFTPWorker *mWorker = nullptr;       // +0x58
};
static_assert(sizeof(cRZFTPClient) == 0x5c, "cRZFTPClient size");
static_assert(offsetof(cRZFTPClient, mStarted) == 8 && offsetof(cRZFTPClient, mTarget) == 0x10 &&
                  offsetof(cRZFTPClient, mDirectory) == 0x1c && offsetof(cRZFTPClient, mQueue) == 0x3c &&
                  offsetof(cRZFTPClient, mThread) == 0x48 && offsetof(cRZFTPClient, mLock) == 0x50 &&
                  offsetof(cRZFTPClient, mWorker) == 0x58,
              "cRZFTPClient layout");

} // namespace rzftp

extern "C" const uint8_t cRZFTPClient_Constructor; // 0x99477f
extern "C" const uint8_t cRZFTPClient_Destructor;  // 0x994a69
extern "C" const OwnedVTable ts2_cRZFTPClient_vftable;
inline const void *rzftp::cRZFTPClient::OwnVTable() { return &ts2_cRZFTPClient_vftable; }

struct cRZFTPClientAdapters {
    static bool __fastcall DoMessage(rzftp::cRZFTPClient *self, void *, void *message);  // 0x99580e
    static __declspec(noinline) void __fastcall Destruct(rzftp::cRZFTPClient *self, void *);  // 0x994a69
    static __declspec(noinline) bool __fastcall Shutdown(rzftp::cRZFTPClient *self, void *);  // 0x9984f3
};
