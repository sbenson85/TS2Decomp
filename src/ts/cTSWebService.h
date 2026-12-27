#pragma once
// cTSWebService (0x190 bytes, framework class 0x8bfc2f5c; RVAs 1.18.0.187): the service behind cITSWebService. Requests
// go through an HTTP client of its own; its answers come back as messages, are checked and go on as messages of the
// service. Connecting takes several of them, one after another: the steps still to do are kept on a stack (mSteps).
//
// Faces: +0 / +4 rz::cRZSystemService (0xda49d0, 0xda4a08), +0x1c cIGZMessageTarget2 (0xda4a24), +0x20 cITSWebService
// (0xda4a38).
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/StartupObjects.h"
#include "rz/GameAllocator.h"
#include "rz/MessageIdSet.h"
#include "rz/RZSystemServiceBase.h"
#include "rz/cRZHTTPClient.h"
#include "rz/cRZHTTPMessage.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cITSWebService.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <string>
#include <utility>
#include <vector>

class cIGZMessage2Standard;

// The steps of connecting still to do, the next one last. A step of 0 lies at the bottom.
struct cTSWebServiceSteps : startupobj::ListAndLock {
    void Reset();              // 0x1ce4f6: puts the 0 there
    void Push(uint32_t step);  // 0x1ce551
    void Clear();              // 0x1ce44a: everything but the 0
    uint32_t Next();           // 0x1ce4aa: 0 when there is none
    uint32_t Pop();            // the last one, taken off; 0 when there is none
};
static_assert(sizeof(cTSWebServiceSteps) == sizeof(startupobj::ListAndLock));

TS2_OWNED_STATIC(cTSWebServiceSteps, 10cb7e4);
TS2_OWNED_STATIC(cRZString, 10cb728);               // an empty text, handed out when there is no address
TS2_OWNED_STATIC(rzhttp::HeaderField, 10cb748)[3];  // sent with every GET (InitHeaders)
TS2_OWNED_STATIC(uint32_t, 10cb7d8);                // progress messages so far

#pragma warning(push)
#pragma warning(disable : 4324) // padded for the 8-aligned generator, as the original is
class cTSWebService : public rz::cRZSystemService, public cIGZMessageTarget2, public cITSWebService {
public:
    static constexpr uint32_t kSize = 0x190;
    static constexpr uint32_t kVTable = 0xda49d0; // the game's
    static constexpr uint32_t kUnknownVTable = 0xda4a08;
    static constexpr uint32_t kTargetVTable = 0xda4a24;
    static constexpr uint32_t kWebVTable = 0xda4a38;
    static const void *OwnVTable();
    static const void *OwnUnknownVTable();
    static const void *OwnTargetVTable();
    static const void *OwnWebVTable();

    static constexpr uint32_t kClassId = 0x8bfc2f5c;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;
    static constexpr uint32_t kMessageAutoLoginChanged = 0x0c8c1fca; // the testing service's: void 2 is the AnyBoolean
    // The HTTP client's. Void 3 is the cRZHTTPTransaction.
    static constexpr uint32_t kMessageHTTPDone = 0x789af322;
    static constexpr uint32_t kMessageHTTPProgress = 0x789af323; // void 2 is the cRZTransferProgress

    // The steps of connecting.
    enum Step : uint32_t {
        kStepNone = 0,
        kStepConnected = 1,
        kStepPinged = 2,
        kStepGetIni = 3,
        kStepReadIni = 4,
        kStepLogIn = 5,
        kStepReadLogin = 6,
        kStepAlreadyLoggedIn = 7, // UNKNOWN: 0x1d006f ends it as a failure; no reason found
        kStepPatchChecked = 9,
    };

    // What a request was for: goes with it as its user data.
    enum RequestKind : uint32_t {
        kRequestIni = 0x0d462773,
        kRequestLogin = 0x0c841d2f,
        kRequestDownload = 0x0c903126,
        kRequestAlbumKeywords = 0x0cd8935c,
        kRequestCheckFiles = 0x0c8c0b77,
        kRequestPatchCheck = 0x0e023833,
        kRequestUpload = 0x0bfc574c,
    };

    class cCheckIfFilesExistOnServerList;

    struct Request {
        Request(uint32_t kind, const cRZString &path); // 0x1ce710
        ~Request() {}                                  // its scalar deleting destructor is 0x1c4a13

        uint32_t mKind;                                   // +0x00 RequestKind
        cRZString mPath;                                  // +0x04 the file the answer goes to
        cCheckIfFilesExistOnServerList *mFiles = nullptr; // +0x24 counted by hand; kMessageFilesChecked passes it on
    };

    cTSWebService();           // 0x1cbbf2
    ~cTSWebService() override; // 0x1cbdde; deleting 0x1cbf61 (+4 slot 3: thunk 0x1cbf30)
    cTSWebService(const cTSWebService &) = delete;
    cTSWebService &operator=(const cTSWebService &) = delete;

    static cIGZUnknown *__cdecl Create(); // 0x1cc5c7: the framework's factory

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **out) override; // 0x1cd3ce
    uint32_t AddRef() override;                              // the service's
    uint32_t Release() override;                             // the service's

    // cIGZSystemService
    bool Init() override;     // 0x1ccf3b
    bool Shutdown() override; // 0x1cdbd3

    bool DoMessage(void *message) override; // 0x1cc464

    // cITSWebService
    bool IsReady() override;    // 0x1cf700
    bool NeedsLogin() override; // 0x1cf6c3
    bool SetCredentials(const cIGZString *userName, const cIGZString *password) override; // 0x1cf7bd
    bool Connect() override;    // 0x1cefd8
    bool DownloadPackage(const cIGZString *name, const cIGZString *path, uint32_t kind,
                         const cIGZString *assetId) override;                             // 0x1cf072
    bool DownloadXml(const cIGZString *assetId, const cIGZString *path, uint32_t kind) override; // 0x1cf264
    uint32_t SubmitUpload(uint32_t kind, const ServiceRefVector *files, const cIGZString *xmlPath,
                          const cIGZString *description) override;                        // 0x1d01a7
    uint32_t RequestAlbumKeywords(const cIGZString *path) override;                       // 0x1cf49e
    bool CheckIfFilesExist(const ServiceRefVector *names, uint32_t kind, bool byChecksum) override; // 0x1cecda
    bool CheckForPatch() override;   // 0x1cea44
    bool CheckConnection() override; // 0x1ce9ab
    bool LoadPaths() override;       // 0x1cefb0
    bool IsBusy() override;          // 0x1cf765
    bool AddIdentity(cRZString *url, bool withLogin) override; // 0x1ce754
    bool IsRequestDone(uint32_t id) override;      // 0x1cd38d
    void Cancel() override;                        // 0x1cc3dc
    void SetTimeout(uint32_t seconds) override;    // 0x1cdbc5
    void MakeTransactionId() override;             // 0x1cc60d
    bool GetAutoLogin() override;                  // folded 0x1cc650
    void SetAutoLogin(bool autoLogin) override;    // 0x1cd8ca
    bool WriteClientEnvironment(cRZAutoRefCount<cIGZXmlWriter> xml, const char *versions) override; // 0x1cdf55
    uint32_t GetErrorCode() override;              // folded 0x1cc660
    const cIGZString *GetErrorText() override;     // folded 0x142710
    const cIGZString *GetPath(uint32_t path) override; // 0x1cc677
    const cIGZString *GetServer(bool secure) override; // 0x1cc69c
    void SetProgressWindow(cIGZUnknown *window) override; // folded 0x1cdbb8
    cIGZUnknown *GetProgressWindow() override;     // folded 0x1cc670
    void SetUnidentified148(uint32_t value) override; // one body with cRZURL::SetPort, 0x1cdbab

    // ---- its own ----

    // 0x1cd940: `code` is an Error, or what the site said (6000 more than an Error; 0x66, 0x67, 0x87 have texts of their
    // own; kSiteMessage: the text it sent). The text for the player names the code and the transaction.
    void SetError(uint32_t code);
    // 0x1cf80e: goes on with connecting after a step that went well or not; false when that cannot go on.
    bool Advance(bool succeeded);
    void ForgetLogin(); // 0x1cc3f6: the login kept in the settings

    // The HTTP client's messages. 0x1cc6ca: a request ended; 0x1cc988: well; 0x1cc829: badly.
    bool OnRequestDone(cIGZMessage2Standard *message);
    bool HandleResponse(cIGZMessage2Standard *message);
    void NotifyFailure(cIGZMessage2Standard *message);
    bool OnProgress(cIGZMessage2Standard *message);
    void PostResult(uint32_t type, uint32_t id);                     // 0x1cc33d
    bool CheckHeaders(cRZHTTPMessage *response);                     // 0x1cdd48: the site's own status, and the session
    bool SaveBody(cRZHTTPMessage *response, const Request *request); // 0x1cd7bd: the answer to the request's file

    bool ReadIni(); // 0x1cd4c1: the site's addresses; false when one is missing

    // The body of a form (multipart/form-data), part by part, and the headers that go with it. The game's are members too.
    // `contentType` and `fileName` may be null.
    void AddPart(std::string *body, const char *data, uint32_t size, const char *name, const char *contentType,
                 const char *fileName);                              // 0x1cc051
    void AddFilePart(std::string *body, const char *path, const char *name, bool asBase64, const char *contentType,
                     const char *fileName);                          // 0x1cbfb6
    void CloseBody(std::string *body);                               // 0x1cbf83
    void WriteHeaders(cRZHTTPMessage *message);                      // 0x1cc122
    bool ReadFile(char **data, uint32_t *size, const char *path);    // 0x1cd423: into a new[] block

    cRZHTTPClient *mClient = nullptr;    // +0x24 counted
    cRZHTTPPing *mPing = nullptr;        // +0x28 counted
    MessageIdSet mMessageIds;            // +0x2c none
    std::list<uint32_t> mPending;        // +0x34 the requests under way
    alignas(8) cRZRandom mRandom;        // +0x40 (8-aligned, as the original lays it out) for the transaction ids
    uint32_t mUnidentified4C[3];         // +0x4c nothing touches them (as in cTerrainGeometryData's RandomBlock)
    cRZString mResponseText;             // +0x58
    cRZString mServer;                   // +0x78 "http://..."
    cRZString mSecureServer;             // +0x98 "https://..."
    cRZString mLoginInfo;                // +0xb8 encrypted by the site; kept in the settings for the automatic login
    cRZString mSession;                  // +0xd8
    cRZString **mPaths = nullptr;        // +0xf8 kPathCount counted texts
    cRZString mTransactionId;            // +0xfc
    cRZString mErrorText;                // +0x11c
    uint32_t mErrorCode = kErrorNone;    // +0x13c
    bool mAutoLogin = false;             // +0x140
    bool mAutodialWasEnabled = false;    // +0x141 what Shutdown restores
    cIGZUnknown *mProgressWindow = nullptr; // +0x144
    uint32_t mUnidentified148 = 0x4cbc9fc0; // +0x148 UNKNOWN: 0x1cdbab stores it, nothing reads it
    cRZString mUserName;                 // +0x14c
    cRZString mPassword;                 // +0x16c

private:
    static constexpr uint32_t kSiteMessage = 6099;
    static constexpr uint32_t kSiteErrorBase = 6000;

    // Queues the request and keeps its id; 0, with the error set, when the client refuses it.
    // ORIGINAL-BUG: 0x1cf80e (and the slots that send) the Request leaks then; that takes an empty address.
    uint32_t Fetch(const cRZString &url, Request *request);
    uint32_t Send(cRZHTTPMessage *message, Request *request);
    uint32_t Track(uint32_t id);
    void AddTextPart(std::string *body, const char *name, const cRZString &value);

    bool GetIni(bool succeeded);     // the steps, for Advance
    bool ReadIniFile(bool succeeded);
    bool LogIn(bool succeeded);
    bool ReadLogin(bool succeeded);
    bool HandleFileList(const Request *request);
    void PostFileList(cCheckIfFilesExistOnServerList *files, uint32_t error);
};
#pragma warning(pop)
static_assert(sizeof(cTSWebService) == cTSWebService::kSize, "cTSWebService size");
static_assert(offsetof(cTSWebService, mClient) == 0x24 && offsetof(cTSWebService, mMessageIds) == 0x2c &&
                  offsetof(cTSWebService, mPending) == 0x34 && offsetof(cTSWebService, mRandom) == 0x40 &&
                  offsetof(cTSWebService, mResponseText) == 0x58 && offsetof(cTSWebService, mServer) == 0x78 &&
                  offsetof(cTSWebService, mSecureServer) == 0x98 && offsetof(cTSWebService, mLoginInfo) == 0xb8 &&
                  offsetof(cTSWebService, mSession) == 0xd8 && offsetof(cTSWebService, mPaths) == 0xf8 &&
                  offsetof(cTSWebService, mTransactionId) == 0xfc && offsetof(cTSWebService, mErrorText) == 0x11c &&
                  offsetof(cTSWebService, mErrorCode) == 0x13c && offsetof(cTSWebService, mAutoLogin) == 0x140 &&
                  offsetof(cTSWebService, mProgressWindow) == 0x144 && offsetof(cTSWebService, mUserName) == 0x14c &&
                  offsetof(cTSWebService, mPassword) == 0x16c,
              "cTSWebService layout");
static_assert(sizeof(cTSWebService::Request) == 0x28 && offsetof(cTSWebService::Request, mPath) == 4 &&
                  offsetof(cTSWebService::Request, mFiles) == 0x24,
              "cTSWebService::Request layout");

namespace tswebservice {

bool __cdecl HasLocalIniMarker(); // 0x1cdcde: a file beside the ini file tells to use that one, not the site's
void __cdecl InitHeaders();       // 0x1cd223: fills in ts2_rva_10cb748
std::string LanguageTag();        // "en-us"
cRZAutoRefCount<cRZHTTPMessage> NewPost(const std::string &url);

} // namespace tswebservice

// The answer to CheckIfFilesExist (0x14 bytes).
class cTSWebService::cCheckIfFilesExistOnServerList : public cITSWebService::cICheckIfFilesExistOnServerList {
public:
    static constexpr uint32_t kVTable = 0xda4cb8; // the game's
    static const void *OwnVTable();

    using Entry = std::pair<cIGZString *, bool>; // a counted name; whether the site has it
    static_assert(sizeof(Entry) == 8);

    bool QueryInterface(uint32_t riid, void **out) override; // 0x1cf76d
    uint32_t AddRef() override;                              // folded 0x146a40
    uint32_t Release() override;                             // 0x1cf795
    const cIGZString *GetName(uint32_t index) override;      // 0x1cf629
    bool Exists(uint32_t index) override;                    // 0x1cf6a3
    uint32_t ReleaseWithEntries() override;                  // 0x1cf43f

    std::vector<Entry *, GZServiceAllocator<Entry *>> mEntries; // +0x04 owned, but see Release
    uint32_t mRefCount = 0;                                     // +0x10
};
static_assert(sizeof(cTSWebService::cCheckIfFilesExistOnServerList) == 0x14 &&
                  offsetof(cTSWebService::cCheckIfFilesExistOnServerList, mEntries) == 4 &&
                  offsetof(cTSWebService::cCheckIfFilesExistOnServerList, mRefCount) == 0x10,
              "cCheckIfFilesExistOnServerList layout");

extern "C" const uint8_t cTSWebService_Constructor; // 0x1cbbf2
extern "C" const uint8_t cTSWebService_Destructor;  // 0x1cbdde
extern "C" const OwnedVTable ts2_cTSWebService_vftable;
extern "C" const OwnedVTable ts2_cTSWebService_unknown_vftable;
extern "C" const OwnedVTable ts2_cTSWebService_target_vftable;
extern "C" const OwnedVTable ts2_cTSWebService_web_vftable;
extern "C" const OwnedVTable ts2_cTSWebService_list_vftable;
inline const void *cTSWebService::OwnVTable() { return &ts2_cTSWebService_vftable; }
inline const void *cTSWebService::OwnUnknownVTable() { return &ts2_cTSWebService_unknown_vftable; }
inline const void *cTSWebService::OwnTargetVTable() { return &ts2_cTSWebService_target_vftable; }
inline const void *cTSWebService::OwnWebVTable() { return &ts2_cTSWebService_web_vftable; }
inline const void *cTSWebService::cCheckIfFilesExistOnServerList::OwnVTable() { return &ts2_cTSWebService_list_vftable; }

struct cTSWebServiceAdapters {
    using Self = cTSWebService;
    using Face = cITSWebService; // the +0x20 face the slots of 0xda4a38 receive
    using List = cTSWebService::cCheckIfFilesExistOnServerList;
    using Request = cTSWebService::Request;
    using XmlRef = cRZAutoRefCount<cIGZXmlWriter>;

    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static bool __fastcall Init(Self *self);
    static bool __fastcall Shutdown(Self *self);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);

    static bool __fastcall IsReady(Face *face);
    static bool __fastcall NeedsLogin(Face *face);
    static bool __fastcall SetCredentials(Face *face, void *, const cIGZString *userName, const cIGZString *password);
    static bool __fastcall Connect(Face *face);
    static bool __fastcall DownloadPackage(Face *face, void *, const cIGZString *name, const cIGZString *path,
                                           uint32_t kind, const cIGZString *assetId);
    static bool __fastcall DownloadXml(Face *face, void *, const cIGZString *assetId, const cIGZString *path,
                                       uint32_t kind);
    static uint32_t __fastcall SubmitUpload(Face *face, void *, uint32_t kind, const ServiceRefVector *files,
                                            const cIGZString *xmlPath, const cIGZString *description);
    static uint32_t __fastcall RequestAlbumKeywords(Face *face, void *, const cIGZString *path);
    static bool __fastcall CheckIfFilesExist(Face *face, void *, const ServiceRefVector *names, uint32_t kind,
                                             bool byChecksum);
    static bool __fastcall CheckForPatch(Face *face);
    static bool __fastcall CheckConnection(Face *face);
    static bool __fastcall LoadPaths(Face *face);
    static bool __fastcall IsBusy(Face *face);
    static bool __fastcall AddIdentity(Face *face, void *, cRZString *url, bool withLogin);
    static bool __fastcall IsRequestDone(Face *face, void *, uint32_t id);
    static void __fastcall Cancel(Face *face);
    static void __fastcall SetTimeout(Face *face, void *, uint32_t seconds);
    static void __fastcall MakeTransactionId(Face *face);
    static void __fastcall SetAutoLogin(Face *face, void *, bool autoLogin);
    static bool __fastcall WriteClientEnvironment(Face *face, void *, XmlRef xml, const char *versions);
    static const cIGZString *__fastcall GetPath(Face *face, void *, uint32_t path);
    static const cIGZString *__fastcall GetServer(Face *face, void *, bool secure);

    static Request *__fastcall ConstructRequest(Request *self, void *, uint32_t kind, const cRZString *path);
    static Request *__fastcall DeletingDestructorRequest(Request *self, void *, uint32_t flags);
    // Its two arguments (0 from every caller) are not read.
    // 0x1ce4fe: Pop. The original is passed two more words and reads neither.
    static uint32_t __fastcall PopStep(cTSWebServiceSteps *self, void *, uint32_t, uint32_t);

    static bool __fastcall ListQueryInterface(List *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall ListRelease(List *self);
    static const cIGZString *__fastcall ListGetName(List *self, void *, uint32_t index);
    static bool __fastcall ListExists(List *self, void *, uint32_t index);
    static uint32_t __fastcall ListReleaseWithEntries(List *self);
};
