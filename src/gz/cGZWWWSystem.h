#pragma once
// cGZWWWSystem (0x78 bytes; RVAs 1.18.0.187): the framework's web service. It turns a URL into data for a message
// target: from a registered protocol handler, a file, the disk cache, or the HTTP and FTP clients it owns. Users are the
// HTML window (cGZWinHTML) and the credits panel. Vtables: +0 cIGZMessageTarget2 with the class's own slots (0xe5b83c),
// +4 cIGZWWWSystem (0xe5b884), +8 / +12 rz::cRZSystemService (0xe5b910, 0xe5b948).
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "rz/RZSystemServiceBase.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZHTTPClient.h"
#include "rz/cRZHTTPCookies.h"
#include "rz/cRZHTTPFileCache.h"
#include "rz/cRZHTTPFtpClient.h"
#include "rz/cRZHTTPMessage.h"
#include "rz/cRZHTTPUrl.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <string>
#include <vector>

class cIGZMessage2Standard;

// How the caller wants the data (cGZWWWOperation::mMode).
enum cGZWWWDelivery : uint32_t {
    kDeliverInMemory = 0,       // whatever its size
    kDeliverMediumInMemory = 1, // in memory below 2 MB (a file: URL below 500 KB), else as a file
    kDeliverSmallInMemory = 2,  // in memory below 500 KB (a file: URL never)
    kDeliverAsFile = 3,
    kDeliverByType = 4,         // Request picks: web pages as 1, all else as 3
};

// One request and, when it is done, its result: what the target's messages carry.
struct cGZWWWOperation {
    enum Kind : uint32_t { kFile = 0, kHTTP = 1, kHTTPOther = 2, kFTP = 3 };

    // DEVIATION(init): 0x974989 constructs the two texts only; each use then stores the other members.
    cGZWWWOperation();                                        // 0x974989
    cGZWWWOperation(const cGZWWWOperation &) = default;
    ~cGZWWWOperation();                                       // 0x974b6d
    cGZWWWOperation &operator=(const cGZWWWOperation &other); // 0x974e71

    uint32_t mId = 0;                        // +0x00
    uint32_t mKind = kFile;                  // +0x04 (kHTTPOther is tested for, never stored)
    cRZString mUrl;                          // +0x08
    uint32_t mSucceeded = 0;                 // +0x28 0 or 1
    uint32_t mStartTime = 0;                 // +0x2c seconds since 1970
    uint32_t mPercent = 0;                   // +0x30
    uint32_t mMode = kDeliverInMemory;       // +0x34 cGZWWWDelivery
    bool mDataIsFileName = false;            // +0x38
    std::string mData;                       // +0x3c the data, or the name of the file with it
    uint32_t mRequestId = 0;                 // +0x54 the client's number for it
    void *mTransaction = nullptr;            // +0x58 cRZHTTPTransaction or cRZFTPTransfer, while the target hears of it
    void *mClient = nullptr;                 // +0x5c the HTTP or FTP client that has it
    cIGZMessageTarget2 *mTarget = nullptr;   // +0x60 counted by hand: Release after the last message
    uint32_t mUserData = 0;                  // +0x64
};
static_assert(sizeof(cGZWWWOperation) == 0x68, "cGZWWWOperation size");
static_assert(offsetof(cGZWWWOperation, mUrl) == 8 && offsetof(cGZWWWOperation, mSucceeded) == 0x28 &&
                  offsetof(cGZWWWOperation, mMode) == 0x34 && offsetof(cGZWWWOperation, mData) == 0x3c &&
                  offsetof(cGZWWWOperation, mRequestId) == 0x54 && offsetof(cGZWWWOperation, mTarget) == 0x60 &&
                  offsetof(cGZWWWOperation, mUserData) == 0x64,
              "cGZWWWOperation layout");

using cGZWWWProgress = cRZTransferProgress;

// A plug-in that answers for its own URLs before the built-in protocols do.
class cIGZWWWProtocolHandler : public cIGZUnknown {
public:
    virtual bool Init() = 0;                               // slot 3
    virtual bool Shutdown() = 0;                           // slot 4
    virtual bool CanLoad(cRZURL *url) = 0;                 // slot 5
    virtual bool Load(cRZURL *url, std::string *data) = 0; // slot 6
};

class cIGZWWWSystem : public cIGZUnknown {
public:
    static constexpr uint32_t kCLSID = 0x849b190a;
    static constexpr uint32_t kIID = 0x449b1912;

    enum State : uint32_t { kStateUnknown = 0, kStateRunning = 2 };

    virtual bool Init() = 0;                                   // slot 3
    virtual bool Shutdown() = 0;                               // slot 4: cancels everything
    virtual bool Start() = 0;                                  // slot 5: Init, then the parts'
    virtual void SetTarget(cIGZMessageTarget2 *target) = 0;    // slot 6: for requests that name none
    virtual cIGZMessageTarget2 *GetTarget() = 0;               // slot 7
    virtual void SetUserData(uint32_t userData) = 0;           // slot 8: likewise
    virtual uint32_t GetUserData() = 0;                        // slot 9
    virtual bool GetDirectory(cRZString *directory) = 0;       // slot 10
    virtual bool SetDirectory(const cRZString *directory) = 0; // slot 11: for the cache, the cookies, the downloads
    virtual void SetUseCookies(bool use) = 0;                  // slot 12
    virtual bool GetUseCookies() = 0;                          // slot 13
    virtual void SetUseCache(bool use) = 0;                    // slot 14
    virtual bool GetUseCache() = 0;                            // slot 15
    virtual void SetHeaders(std::vector<rzhttp::HeaderField> headers) = 0; // slot 16: sent with every HTTP request
    virtual std::vector<rzhttp::HeaderField> GetHeaders() = 0;             // slot 17
    // slot 18: starts a request and returns its id, 0 when it could not start. The target gets kMessageDone, before the
    // return when the data is at hand. 0 for `userData`: the system's. slot 19: the same for a URL's text.
    virtual uint32_t Request(cRZURL *url, cIGZMessageTarget2 *target, uint32_t mode, uint32_t userData,
                             bool useCache) = 0;
    virtual uint32_t RequestText(const cRZString *url, cIGZMessageTarget2 *target, uint32_t mode, uint32_t userData,
                                 bool useCache) = 0;
    virtual uint32_t GetState(uint32_t id) = 0;                      // slot 20
    virtual cGZWWWOperation *FindOperation(uint32_t id) = 0;         // slot 21: null when done or waiting
    virtual uint32_t GetHTTPRequestId(uint32_t id) = 0;              // slot 22: the client's id, 0 for another kind
    virtual uint32_t GetFTPRequestId(uint32_t id) = 0;               // slot 23
    virtual bool Cancel(uint32_t id) = 0;                            // slot 24
    virtual uint32_t CancelAll() = 0;                                // slot 25: how many there were
    virtual bool IsCached(const cRZString *url) = 0;                 // slot 26
    virtual bool AddHandler(cIGZWWWProtocolHandler *handler) = 0;    // slot 27
    virtual void RemoveHandler(cIGZWWWProtocolHandler *handler) = 0; // slot 28
    virtual void RemoveAllHandlers() = 0;                            // slot 29
    virtual cRZHTTPClient *GetHTTPClient() = 0;                      // slot 30
    virtual rzftp::cRZFTPClient *GetFTPClient() = 0;                 // slot 31
    virtual NetworkFileCache *GetCache() = 0;                        // slot 32
    virtual cRZCookieManager *GetCookieManager() = 0;                // slot 33
};

class cGZWWWSystem : public cIGZMessageTarget2, public cIGZWWWSystem, public rz::cRZSystemService {
public:
    static constexpr uint32_t kSize = 0x78;
    static constexpr uint32_t kVTable = 0xe5b83c;        // the game's
    static constexpr uint32_t kWWWVTable = 0xe5b884;     // +4
    static constexpr uint32_t kServiceVTable = 0xe5b910; // +8
    static constexpr uint32_t kUnknownVTable = 0xe5b948; // +12
    static const void *OwnVTable();
    static const void *OwnWWWVTable();
    static const void *OwnServiceVTable();
    static const void *OwnUnknownVTable();

    static constexpr uint32_t kServiceId = 0x449b1939;

    // To the target: void 1 is this system (cIGZWWWSystem), void 3 the cGZWWWOperation.
    static constexpr uint32_t kMessageDone = 0x75758483;     // data 2: whether it succeeded
    static constexpr uint32_t kMessageProgress = 0x75758484; // void 2: the cGZWWWProgress

    // From the clients: void 3 is the transaction.
    static constexpr uint32_t kMessageHTTPDone = 0x789af322;     // data 2: whether it succeeded
    static constexpr uint32_t kMessageHTTPProgress = 0x789af323; // void 2: the cGZWWWProgress
    static constexpr uint32_t kMessageFTPDone = 0xc4eccd8c;
    static constexpr uint32_t kMessageFTPProgress = 0xc4eccd8d;

    cGZWWWSystem();           // 0x9749b2
    ~cGZWWWSystem() override; // 0x974b88; deleting 0x974f63 (+12 slot 3: thunk 0x974f5b)
    cGZWWWSystem(const cGZWWWSystem &) = delete;
    cGZWWWSystem &operator=(const cGZWWWSystem &) = delete;

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **out) override; // 0x977d5a
    uint32_t AddRef() override;                              // 0x975a60
    uint32_t Release() override;                             // the service's (0x1b9517)

    bool DoMessage(void *message) override; // slot 3, 0x9763a5

    // The class's own slots. The four that start a request take over a reference to the target.
    // slot 4, 0x97712d
    virtual uint32_t LoadFile(cRZURL *url, cIGZMessageTarget2 *target, uint32_t mode, uint32_t userData);
    // slot 5, 0x977325
    virtual uint32_t RequestHTTP(cRZURL *url, cIGZMessageTarget2 *target, uint32_t mode, uint32_t userData, bool useCache);
    // slot 6, 0x977042
    virtual uint32_t RequestFTP(cRZURL *url, cIGZMessageTarget2 *target, uint32_t mode, uint32_t userData);
    // slot 7, folded 0x18a5b0
    virtual uint32_t RequestNews(cRZURL *url, cIGZMessageTarget2 *target, uint32_t mode, uint32_t userData);
    virtual bool CacheResponse(cGZWWWOperation *operation, cRZHTTPTransaction *transaction); // slot 8, 0x97542b
    virtual bool GuessMode(cRZURL *url, uint32_t *mode);                                     // slot 9, 0x976cbd
    virtual bool StoreCookies(cRZHTTPMessage *response);                                     // slot 10, 0x9781d8
    virtual bool OnHTTPProgress(cIGZMessage2Standard *message);                              // slot 11, 0x97631f
    virtual bool OnHTTPDone(cIGZMessage2Standard *message);                                  // slot 12, 0x975f3a
    virtual bool OnFTPProgress(cIGZMessage2Standard *message);                               // slot 13, 0x975ea2
    virtual bool OnFTPDone(cIGZMessage2Standard *message);                                   // slot 14, 0x975cb8
    virtual void NotifyDone(cIGZMessageTarget2 *target, cGZWWWOperation *operation);         // slot 15, 0x9782a3
    virtual void NotifyProgress(cIGZMessageTarget2 *target, cGZWWWOperation *operation,
                                cGZWWWProgress *progress);                                   // slot 16, 0x978320

    // cIGZWWWSystem (Init / Shutdown also the service's slots 8 / 9: thunks 0x976db5 / 0x978596)
    bool Init() override;                                               // 0x976da8
    bool Shutdown() override;                                           // 0x978555
    bool Start() override;                                              // 0x977d2e
    void SetTarget(cIGZMessageTarget2 *target) override;                // 0x97851e
    cIGZMessageTarget2 *GetTarget() override;                           // folded 0x147800
    void SetUserData(uint32_t userData) override;                       // 0x978511
    uint32_t GetUserData() override;                                    // folded 0x1694c0
    bool GetDirectory(cRZString *directory) override;                   // 0x976494
    bool SetDirectory(const cRZString *directory) override;             // 0x978396
    void SetUseCookies(bool use) override;                              // folded 0x9784e9
    bool GetUseCookies() override;                                      // folded 0x3736d0
    void SetUseCache(bool use) override;                                // 0x978490
    bool GetUseCache() override;                                        // folded 0x78e677
    void SetHeaders(std::vector<rzhttp::HeaderField> headers) override; // 0x9784f6
    std::vector<rzhttp::HeaderField> GetHeaders() override;             // 0x976b92
    uint32_t Request(cRZURL *url, cIGZMessageTarget2 *target, uint32_t mode, uint32_t userData,
                     bool useCache) override; // 0x976e43
    uint32_t RequestText(const cRZString *url, cIGZMessageTarget2 *target, uint32_t mode, uint32_t userData,
                         bool useCache) override;                 // 0x976ffa
    uint32_t GetState(uint32_t id) override;                      // 0x976ba8
    cGZWWWOperation *FindOperation(uint32_t id) override;         // 0x976c96
    uint32_t GetHTTPRequestId(uint32_t id) override;              // 0x976d82
    uint32_t GetFTPRequestId(uint32_t id) override;               // 0x976474
    bool Cancel(uint32_t id) override;                            // 0x975bb7
    uint32_t CancelAll() override;                                // 0x975afc
    bool IsCached(const cRZString *url) override;                 // 0x976e0c
    bool AddHandler(cIGZWWWProtocolHandler *handler) override;    // 0x975abf
    void RemoveHandler(cIGZWWWProtocolHandler *handler) override; // 0x978192
    void RemoveAllHandlers() override;                            // 0x97800f
    cRZHTTPClient *GetHTTPClient() override;                      // folded 0x230120
    rzftp::cRZFTPClient *GetFTPClient() override;                 // folded 0x22fca0
    NetworkFileCache *GetCache() override;                        // folded 0x229b60
    cRZCookieManager *GetCookieManager() override;                // folded 0x254bb0

    bool mReady = false;                           // +0x24 between Init and Shutdown
    uint32_t mUnused28 = 0;                  // +0x28 unused: 0 from the constructor, never touched again
    uint32_t mLastOperationId = 1;                 // +0x2c
    cRZCriticalSection mLock;                      // +0x30 guards the lists, the ids and the reference count
    cIGZMessageTarget2 *mTarget = nullptr;         // +0x38 counted
    uint32_t mUserData = 0;                        // +0x3c
    std::list<cGZWWWOperation> mActive;            // +0x40 with a client
    std::list<cGZWWWOperation> mPending;           // +0x48 waiting for an active one with the same URL
    bool mUseCookies = true;                       // +0x50
    bool mUseCache = false;                        // +0x51
    std::vector<rzhttp::HeaderField> mHeaders;     // +0x54
    NetworkFileCache *mCache = nullptr;            // +0x60 counted, as the next three
    cRZHTTPClient *mHTTPClient = nullptr;          // +0x64
    rzftp::cRZFTPClient *mFTPClient = nullptr;     // +0x68
    cRZCookieManager *mCookies = nullptr;          // +0x6c
    std::list<cIGZWWWProtocolHandler *> mHandlers; // +0x70 counted by hand

private:
    // Fills in the result of a cached URL; false (nothing changed) when the cache cannot give it after all.
    bool LoadFromCache(cGZWWWOperation *operation);
    // The active operation the client's request belongs to, null when it is gone.
    cGZWWWOperation *FindActive(uint32_t requestId);
    // Moves that operation out of the list; false when it is gone.
    bool TakeActive(uint32_t requestId, cGZWWWOperation *operation);
    // Moves a response's body from memory to a file of the cache's.
    void SaveBody(cRZHTTPMessage *response);
};
static_assert(sizeof(cGZWWWSystem) == cGZWWWSystem::kSize, "cGZWWWSystem size");
static_assert(offsetof(cGZWWWSystem, mServiceId) == 0x14 && offsetof(cGZWWWSystem, mReady) == 0x24 &&
                  offsetof(cGZWWWSystem, mLastOperationId) == 0x2c && offsetof(cGZWWWSystem, mLock) == 0x30 &&
                  offsetof(cGZWWWSystem, mTarget) == 0x38 && offsetof(cGZWWWSystem, mActive) == 0x40 &&
                  offsetof(cGZWWWSystem, mPending) == 0x48 && offsetof(cGZWWWSystem, mUseCookies) == 0x50 &&
                  offsetof(cGZWWWSystem, mHeaders) == 0x54 && offsetof(cGZWWWSystem, mCache) == 0x60 &&
                  offsetof(cGZWWWSystem, mHTTPClient) == 0x64 && offsetof(cGZWWWSystem, mFTPClient) == 0x68 &&
                  offsetof(cGZWWWSystem, mCookies) == 0x6c && offsetof(cGZWWWSystem, mHandlers) == 0x70,
              "cGZWWWSystem layout");

extern "C" const uint8_t cGZWWWSystem_Constructor; // 0x9749b2
extern "C" const uint8_t cGZWWWSystem_Destructor;  // 0x974b88
extern "C" const OwnedVTable ts2_cGZWWWSystem_vftable;
extern "C" const OwnedVTable ts2_cGZWWWSystem_www_vftable;
extern "C" const OwnedVTable ts2_cGZWWWSystem_service_vftable;
extern "C" const OwnedVTable ts2_cGZWWWSystem_unknown_vftable;
inline const void *cGZWWWSystem::OwnVTable() { return &ts2_cGZWWWSystem_vftable; }
inline const void *cGZWWWSystem::OwnWWWVTable() { return &ts2_cGZWWWSystem_www_vftable; }
inline const void *cGZWWWSystem::OwnServiceVTable() { return &ts2_cGZWWWSystem_service_vftable; }
inline const void *cGZWWWSystem::OwnUnknownVTable() { return &ts2_cGZWWWSystem_unknown_vftable; }

struct cGZWWWSystemAdapters {
    using Self = cGZWWWSystem;
    using Face = cIGZWWWSystem; // the +4 face the slots of 0xe5b884 receive
    using Target = cIGZMessageTarget2;
    using Headers = std::vector<rzhttp::HeaderField>;

    static cGZWWWOperation *__fastcall ConstructOperation(cGZWWWOperation *self); // 0x974989
    static void __fastcall DestructOperation(cGZWWWOperation *self);              // 0x974b6d

    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags); // 0x974f63
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall AddRef(Self *self);
    static bool __fastcall DoMessage(Self *self, void *, void *message);
    static uint32_t __fastcall LoadFile(Self *self, void *, cRZURL *url, Target *target, uint32_t mode, uint32_t userData);
    static uint32_t __fastcall RequestHTTP(Self *self, void *, cRZURL *url, Target *target, uint32_t mode,
                                           uint32_t userData, bool useCache);
    static uint32_t __fastcall RequestFTP(Self *self, void *, cRZURL *url, Target *target, uint32_t mode,
                                          uint32_t userData);
    static bool __fastcall CacheResponse(Self *self, void *, cGZWWWOperation *operation, cRZHTTPTransaction *transaction);
    static bool __fastcall GuessMode(Self *self, void *, cRZURL *url, uint32_t *mode);
    static bool __fastcall StoreCookies(Self *self, void *, cRZHTTPMessage *response);
    static bool __fastcall OnHTTPProgress(Self *self, void *, cIGZMessage2Standard *message);
    static bool __fastcall OnHTTPDone(Self *self, void *, cIGZMessage2Standard *message);
    static bool __fastcall OnFTPProgress(Self *self, void *, cIGZMessage2Standard *message);
    static bool __fastcall OnFTPDone(Self *self, void *, cIGZMessage2Standard *message);
    static void __fastcall NotifyDone(Self *self, void *, Target *target, cGZWWWOperation *operation);
    static void __fastcall NotifyProgress(Self *self, void *, Target *target, cGZWWWOperation *operation,
                                          cGZWWWProgress *progress);

    static bool __fastcall Init(Face *face);
    static bool __fastcall Shutdown(Face *face);
    static bool __fastcall Start(Face *face);
    static void __fastcall SetTarget(Face *face, void *, Target *target);
    static void __fastcall SetUserData(Face *face, void *, uint32_t userData);
    static bool __fastcall GetDirectory(Face *face, void *, cRZString *directory);
    static bool __fastcall SetDirectory(Face *face, void *, const cRZString *directory);
    static void __fastcall SetUseCache(Face *face, void *, bool use);
    static void __fastcall SetHeaders(Face *face, void *, Headers headers);
    static Headers *__fastcall GetHeaders(Face *face, void *, Headers *result);
    static uint32_t __fastcall Request(Face *face, void *, cRZURL *url, Target *target, uint32_t mode, uint32_t userData,
                                       bool useCache);
    static uint32_t __fastcall RequestText(Face *face, void *, const cRZString *url, Target *target, uint32_t mode,
                                           uint32_t userData, bool useCache);
    static uint32_t __fastcall GetState(Face *face, void *, uint32_t id);
    static cGZWWWOperation *__fastcall FindOperation(Face *face, void *, uint32_t id);
    static uint32_t __fastcall GetHTTPRequestId(Face *face, void *, uint32_t id);
    static uint32_t __fastcall GetFTPRequestId(Face *face, void *, uint32_t id);
    static bool __fastcall Cancel(Face *face, void *, uint32_t id);
    static uint32_t __fastcall CancelAll(Face *face);
    static bool __fastcall IsCached(Face *face, void *, const cRZString *url);
    static bool __fastcall AddHandler(Face *face, void *, cIGZWWWProtocolHandler *handler);
    static void __fastcall RemoveHandler(Face *face, void *, cIGZWWWProtocolHandler *handler);
    static void __fastcall RemoveAllHandlers(Face *face);
};
