#pragma once
// cITSWebService (iid 0x0bfc2ed0; RVAs 1.18.0.187): the game's connection to its web site, the exchange: logging in,
// sending and fetching packages, and asking which files the site has. Implemented by cTSWebService (ts/cTSWebService.h);
// used by cTSCustomContentSupport, the content browser and the upload dialogs.
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"

#include <cstdint>

class cIGZString;
class cIGZXmlWriter;
class cRZString;
struct ServiceRefVector;

class cITSWebService : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0bfc2ed0;
    static constexpr uint32_t kServiceId = 0x8bfc2f67;

    // What a package holds.
    enum ContentKind : uint32_t { kSim = 0, kLot = 1, kStory = 2, kObject = 3, kPet = 4 };

    // The addresses the site's ini file gives, by its keys.
    enum Path : uint32_t {
        kUploadSim = 0,
        kUploadLot = 1,
        kUploadStory = 2,
        kContentHomepage = 3,
        kDownloadFile = 4,
        kCheckIfFilesExist = 5,
        kObtainLkey = 6,
        kAlbumKeywords = 7,
        kPatchCheck = 8,
        kUploadPet = 9,
        kPathCount = 10,
    };

    // Why the last request failed: an index into the table of messages. Others come from the site.
    enum Error : uint32_t {
        kErrorNone = 0,
        kErrorNoConnection = 0x05,
        kErrorLogin = 0x0b,
        kErrorBadAnswer = 0x0d,
        kErrorBadFile = 0x0e,
        kErrorNotSent = 0x0f,
        kErrorFromSite = 0x10, // the text is the site's
        kErrorUnexpected = 0x11,
        kErrorNoData = 0x12,
        kErrorNotLoggedIn = 0x19,
        kErrorBadArgument = 0x1b,
    };

    // The files CheckIfFilesExist asked about, with the site's answers; message kMessageFilesChecked hands it over.
    class cICheckIfFilesExistOnServerList : public cIGZUnknown {
    public:
        static constexpr uint32_t kIid = 0x0d7ea665;
        virtual const cIGZString *GetName(uint32_t index) = 0; // slot 3: an empty text past the end
        virtual bool Exists(uint32_t index) = 0;               // slot 4
        // slot 5: Release for the receiver: the last reference drops the entries too, which Release leaves behind.
        virtual uint32_t ReleaseWithEntries() = 0;
    };

    // The messages it posts. Data 1 is the error (GetErrorCode) and, unless noted, data 2 the request's id.
    static constexpr uint32_t kMessageConnected = 0x4d4e0cd8;      // the end of Connect; no data 2
    static constexpr uint32_t kMessagePinged = 0x0ded5a11;         // the end of CheckConnection; no data 2
    static constexpr uint32_t kMessageUploaded = 0x6d7ea6c4;
    static constexpr uint32_t kMessageDownloaded = 0xad96a9a4;
    static constexpr uint32_t kMessageAlbumKeywords = 0x6da4e757;
    static constexpr uint32_t kMessagePatchChecked = 0x0e023833;   // with the site's answer as its string
    static constexpr uint32_t kMessageIniLoaded = 0x0d462773;
    static constexpr uint32_t kMessageFilesChecked = 0x6d5dffb7;   // void 1: the list or null, data 2: the error

    virtual bool IsReady() = 0;    // slot 3: connected and logged in
    virtual bool NeedsLogin() = 0; // slot 4: a user name and a password are needed
    virtual bool SetCredentials(const cIGZString *userName, const cIGZString *password) = 0; // slot 5: both not empty
    // slot 6: gets the site's addresses and logs in, as far as that is still to be done; kMessageConnected follows.
    virtual bool Connect() = 0;
    // slots 7, 8: fetch a package, or the XML file about it, into the file `path`; kMessageDownloaded follows. `assetId`
    // may be empty.
    virtual bool DownloadPackage(const cIGZString *name, const cIGZString *path, uint32_t kind,
                                 const cIGZString *assetId) = 0;
    virtual bool DownloadXml(const cIGZString *assetId, const cIGZString *path, uint32_t kind) = 0;
    // slot 9: sends the files (cIGZStrings) and the XML file about them; the request's id, or 0. kMessageUploaded follows.
    virtual uint32_t SubmitUpload(uint32_t kind, const ServiceRefVector *files, const cIGZString *xmlPath,
                                  const cIGZString *description) = 0;
    virtual uint32_t RequestAlbumKeywords(const cIGZString *path) = 0; // slot 10: into that file; the id, or 0
    // slot 11: asks which of the files (cIGZStrings) the site has, by name or by checksum; kMessageFilesChecked follows.
    virtual bool CheckIfFilesExist(const ServiceRefVector *names, uint32_t kind, bool byChecksum) = 0;
    virtual bool CheckForPatch() = 0;     // slot 12: kMessagePatchChecked follows
    virtual bool CheckConnection() = 0;   // slot 13: kMessagePinged follows
    virtual bool LoadPaths() = 0;         // slot 14: Connect without the login
    virtual bool IsBusy() = 0;            // slot 15
    // slot 16: appends who is asking to an address: the game's version, this session's id and, `withLogin`, the login.
    virtual bool AddIdentity(cRZString *url, bool withLogin) = 0;
    virtual bool IsRequestDone(uint32_t id) = 0;           // slot 17
    virtual void Cancel() = 0;                             // slot 18
    virtual void SetTimeout(uint32_t seconds) = 0;         // slot 19
    virtual void MakeTransactionId() = 0;                  // slot 20: a new random one
    virtual bool GetAutoLogin() = 0;                       // slot 21
    virtual void SetAutoLogin(bool autoLogin) = 0;         // slot 22
    // slot 23: writes the element that describes this installation; without `versions`, those installed.
    virtual bool WriteClientEnvironment(cRZAutoRefCount<cIGZXmlWriter> xml, const char *versions) = 0;
    virtual uint32_t GetErrorCode() = 0;                   // slot 24
    virtual const cIGZString *GetErrorText() = 0;          // slot 25
    virtual const cIGZString *GetPath(uint32_t path) = 0;  // slot 26: empty before the addresses are known
    virtual const cIGZString *GetServer(bool secure) = 0;  // slot 27: likewise
    // slots 28, 29: the window that hears of a transfer's progress and end (uncounted).
    virtual void SetProgressWindow(cIGZUnknown *window) = 0;
    virtual cIGZUnknown *GetProgressWindow() = 0;
    virtual void SetUnidentified148(uint32_t value) = 0;   // slot 30 UNKNOWN: 0x1cdbab stores it, nothing reads it
};
