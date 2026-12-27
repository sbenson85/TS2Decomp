// cTSWebService: what goes out over HTTP and what comes back: uploads, the parts of a form, the client's messages, the
// site's answers, and the list CheckIfFilesExist answers with. The service itself is in ts/cTSWebService.size.cpp.
#include "ts/cTSWebService.h"

#include "app/AppInit.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cGZXmlWriter.h"
#include "gz/cIGZMessage2Standard.h"
#include "misc/UtilitiesC.h"
#include "rz/RZMessageServer.h"
#include "rz/RZTextParse.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZHTTPFtpClient.h" // cRZTransferProgress
#include "rz/cRZIniFile.h"       // rzini::TrimBoth
#include "rz/cRZMessage2Standard.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <memory>

#pragma comment(linker, "/alternatename:_ts2_cTSWebService_list_vftable=??_7cCheckIfFilesExistOnServerList@cTSWebService@@6B@")

namespace {

constexpr const char *kBoundary = "------M-A-X-I-S--S-I-M-S-2--R-E-Q-U-E-S-T------";
constexpr const char *kUserAgent = "Sims2";
constexpr const char *kLineEnd = "\r\n";

constexpr const char *kStatusCodeHeader = "X-MaxisStatusCode";
constexpr const char *kStatusMessageHeader = "X-MaxisStatusMessage";
constexpr const char *kSessionHeader = "X-MaxisSession";

// cRZFile::Open's modes.
constexpr uint32_t kAccessRead = 1, kAccessReadWrite = 3;
constexpr uint32_t kOpenExisting = 2, kCreateAlways = 1;
constexpr uint32_t kShareRead = 1;

// What an upload of each kind needs: how the XML file ends, and where it goes.
struct UploadKind {
    uint32_t mKind;
    const char *mClosingTag;
    const char *mAssetType;
    cITSWebService::Path mPath;
};
constexpr UploadKind kUploadKinds[] = {
    {cITSWebService::kSim, "</sacas>", "sim", cITSWebService::kUploadSim},
    {cITSWebService::kLot, "</LotCreator>", "lot", cITSWebService::kUploadLot},
    {cITSWebService::kStory, "</StoryCreator>", "story", cITSWebService::kUploadStory},
    {cITSWebService::kPet, "</PetCreator>", "pet", cITSWebService::kUploadPet},
};

cRZAutoRefCount<cRZMessage2Standard> NewMessage(uint32_t type)
{
    cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(type);
    return message;
}
void Post(const cRZAutoRefCount<cRZMessage2Standard> &message)
{
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}
void TellWindow(cIGZUnknown *window, uint32_t type, uint32_t a, uint32_t b, uint32_t c)
{
    static_cast<cIGZWinMgr *>(GetCachedServiceObjectD())->PostWinMessage(window, type, a, b, c);
}

const cRZHTTPTransaction *TransactionOf(cIGZMessage2Standard *message)
{
    return message != nullptr ? static_cast<const cRZHTTPTransaction *>(message->GetVoid3()) : nullptr;
}
// Null for a request that is not the service's.
cTSWebService::Request *RequestOf(const cRZHTTPTransaction *transaction)
{
    if (transaction == nullptr) return nullptr;
    auto *request = static_cast<cTSWebService::Request *>(transaction->mUserData);
    return request != nullptr && request->mKind != 0 ? request : nullptr;
}

} // namespace

std::string tswebservice::LanguageTag()
{
    cRZString language, country;
    appinit::LanguageManager()->GetLanguageCode(&language, 0);
    appinit::LanguageManager()->GetCountryCode(&country, 0);
    return language.mString + "-" + country.mString;
}

void __cdecl tswebservice::InitHeaders()
{
    rzhttp::HeaderField *headers = ts2_rva_10cb748;
    headers[0] = {"User-Agent", kUserAgent};
    headers[1] = {"Accept-Language", LanguageTag()};
    headers[2] = {"Accept-Language-Id", std::to_string(appinit::LanguageManager()->GetLanguage())};
}

cRZAutoRefCount<cRZHTTPMessage> tswebservice::NewPost(const std::string &url)
{
    cRZAutoRefCount<cRZHTTPMessage> message(new cRZHTTPMessage);
    message->mMethod.mString = "POST";
    message->mUrl.mString = url;
    return message;
}

cTSWebService::Request::Request(uint32_t kind, const cRZString &path) : mKind(kind), mPath(path) {}

// ---- sending ----

uint32_t cTSWebService::SubmitUpload(uint32_t kind, const ServiceRefVector *files, const cIGZString *xmlPath,
                                     const cIGZString *description)
{
    SetError(kErrorNone);
    if (!IsReady()) return 0;
    const auto upload = std::find_if(std::begin(kUploadKinds), std::end(kUploadKinds),
                                     [kind](const UploadKind &known) { return known.mKind == kind; });
    if (!cRZFile::PathExists(*xmlPath) || upload == std::end(kUploadKinds)) {
        SetError(kErrorBadFile);
        return 0;
    }

    char *data;
    uint32_t size;
    if (!ReadFile(&data, &size, xmlPath->ToChar())) {
        // DEVIATION(ub-fix): 0x1d0322 goes on with the block a failed read left (freed, or never made).
        SetError(kErrorBadFile);
        return 0;
    }
    cRZString xml(data, size);
    delete[] data;

    // The description of the upload goes in front of the closing tag.
    const uint32_t tagLength = static_cast<uint32_t>(std::strlen(upload->mClosingTag));
    rzini::TrimBoth(xml);
    xml.Erase(xml.Strlen() - tagLength, tagLength);
    xml.mString.append("<teleport>\r\n<transactionid>").append(mTransactionId.mString);
    xml.mString.append("</transactionid>\r\n<version>1</version>\r\n<description><![CDATA[").append(description->ToChar());
    xml.mString += "]]></description>\r\n"
                   "<ProductDependency><Product>Sims2</Product></ProductDependency>\r\n"
                   "</teleport>\r\n";
    xml.mString.append(upload->mClosingTag).append(kLineEnd);

    const cRZAutoRefCount<cRZHTTPMessage> message =
        tswebservice::NewPost(mServer.mString + mPaths[upload->mPath]->mString);
    AddIdentity(&message->mUrl, true);
    message->mUrl.mString.append("&asset_type=").append(upload->mAssetType);
    std::string *body = &message->mBody;
    AddPart(body, xml.ToChar(), xml.Strlen(), "metaFile", "text/xml", "metaFile.xml");
    for (uint32_t i = 0; i < files->Size(); ++i) {
        const cRZString path(*static_cast<const cIGZString *>(files->mFirst[i]));
        if (!cRZFile::PathExists(path)) {
            SetError(kErrorBadFile);
            return 0;
        }
        cRZString drive, directory, name, extension;
        cRZFileName::SplitInto(&path, &drive, &directory, &name, &extension);
        const std::string part = "uploadFile[" + std::to_string(i) + "]";
        const std::string fileName = name.mString + extension.mString;
        AddFilePart(body, path.ToChar(), part.c_str(), false, "application/octet-stream", fileName.c_str());
    }
    CloseBody(body);
    WriteHeaders(message.Get());
    return Send(message.Get(), new Request(kRequestUpload, cRZString()));
}

uint32_t cTSWebService::Fetch(const cRZString &url, Request *request)
{
    return Track(mClient->Request(rzhttp::kMethodGet, &url, nullptr, false, ts2_rva_10cb748, 3, request));
}

uint32_t cTSWebService::Send(cRZHTTPMessage *message, Request *request)
{
    return Track(mClient->Send(message, request));
}

uint32_t cTSWebService::Track(uint32_t id)
{
    if (id != 0) {
        mPending.push_back(id);
    } else {
        SetError(kErrorNotSent);
    }
    return id;
}

// ---- forms ----

void cTSWebService::AddPart(std::string *body, const char *data, uint32_t size, const char *name,
                            const char *contentType, const char *fileName)
{
    body->append("--").append(kBoundary).append(kLineEnd);
    body->append("Content-Disposition: form-data; name=\"").append(name).append("\"");
    if (fileName != nullptr) body->append("; filename=\"").append(fileName).append("\"");
    *body += kLineEnd;
    if (contentType != nullptr) body->append("Content-Type: ").append(contentType).append(kLineEnd);
    body->append(kLineEnd).append(data, size).append(kLineEnd);
}

void cTSWebService::AddTextPart(std::string *body, const char *name, const cRZString &value)
{
    AddPart(body, value.ToChar(), value.Strlen(), name, nullptr, nullptr);
}

void cTSWebService::AddFilePart(std::string *body, const char *path, const char *name, bool asBase64,
                                const char *contentType, const char *fileName)
{
    char *data;
    uint32_t size;
    // DEVIATION(ub-fix): 0x1cbfd2 adds (and frees) whatever a failed read left; here the part stays out.
    if (!ReadFile(&data, &size, path)) return;
    if (asBase64) {
        uint32_t length;
        // ORIGINAL-BUG: 0x1cbfe1 allocates size * 2 + 1 bytes, which is 1 byte short for a 1-byte file (4 base64 chars);
        // SubmitUpload always passes asBase64 = false.
        const std::unique_ptr<char[]> text(new char[size * 2 + 1]);
        rzhttp::EncodeBase64(reinterpret_cast<const uint8_t *>(data), size, text.get(), &length);
        AddPart(body, text.get(), length, name, contentType, fileName);
    } else {
        AddPart(body, data, size, name, contentType, fileName);
    }
    delete[] data;
}

// ORIGINAL-BUG: 0x1cbfa9 a form's last boundary should end in "--"; this one does not.
void cTSWebService::CloseBody(std::string *body) { body->append("--").append(kBoundary).append(kLineEnd); }

void cTSWebService::WriteHeaders(cRZHTTPMessage *message)
{
    std::string text = "Content-Length: " + std::to_string(message->mBody.size()) + kLineEnd;
    text.append("Content-Type: multipart/form-data; boundary=").append(kBoundary).append(kLineEnd);
    text.append("User-Agent: ").append(kUserAgent).append(kLineEnd);
    text.append("Accept-Language: ").append(tswebservice::LanguageTag()).append(kLineEnd);
    text.append("Accept-Language-Id: ").append(std::to_string(appinit::LanguageManager()->GetLanguage()));
    message->mHeaderText = text.append("\r\n\r\n");
}

bool cTSWebService::ReadFile(char **data, uint32_t *size, const char *path)
{
    cRZFile file(path);
    if (!file.Open(kAccessRead, kOpenExisting, kShareRead)) return false;
    *size = file.Length();
    *data = new char[*size];
    if (!file.Read(*data, *size)) {
        delete[] *data;
        return false;
    }
    return file.Close();
}

// ---- the client's messages ----

bool cTSWebService::OnRequestDone(cIGZMessage2Standard *message)
{
    const cRZHTTPTransaction *transaction = TransactionOf(message);
    const Request *request = RequestOf(transaction);
    if (request == nullptr) return false;

    const bool received = transaction->mStatus == 0;
    bool succeeded = received;
    if (received) {
        const cRZAutoRefCount<cRZHTTPMessage> response(transaction->mResponse);
        if (response.Get() == nullptr) return false;
        mResponseText.mString = response->mBody;
        if (request->mKind != kRequestIni) succeeded = CheckHeaders(response.Get());
    } else if (GetErrorCode() == kErrorNone) {
        SetError(transaction->mStatus);
    }

    if (succeeded) {
        succeeded = HandleResponse(message);
    } else {
        NotifyFailure(message);
    }
    const auto pending = std::find(mPending.begin(), mPending.end(), transaction->mId);
    if (pending != mPending.end()) mPending.erase(pending);
    delete request;
    const bool advanced = Advance(received);
    return succeeded && advanced;
}

bool cTSWebService::OnProgress(cIGZMessage2Standard *message)
{
    const auto *progress = static_cast<const cRZTransferProgress *>(message->GetVoid2());
    const cRZHTTPTransaction *transaction = TransactionOf(message);
    if (progress == nullptr || transaction == nullptr) return false;
    const uint32_t count = ++ts2_rva_10cb7d8;
    if (mProgressWindow != nullptr) {
        TellWindow(mProgressWindow, message->GetType(), transaction->mStatus, progress->mBytesDone, count);
    }
    return true;
}

bool cTSWebService::HandleResponse(cIGZMessage2Standard *message)
{
    const cRZHTTPTransaction *transaction = TransactionOf(message);
    const Request *request = RequestOf(transaction);
    if (request == nullptr) return false;
    const cRZAutoRefCount<cRZHTTPMessage> response(transaction->mResponse);
    if (response.Get() == nullptr) return false;

    switch (request->mKind) {
    case kRequestIni: {
        const bool saved = SaveBody(response.Get(), request);
        PostResult(kMessageIniLoaded, transaction->mId);
        return saved;
    }
    case kRequestAlbumKeywords: {
        const bool saved = SaveBody(response.Get(), request);
        PostResult(kMessageAlbumKeywords, transaction->mId);
        return saved;
    }
    case kRequestPatchCheck: {
        const cRZAutoRefCount<cRZString> answer(new cRZString(mResponseText));
        const auto result = NewMessage(kMessagePatchChecked);
        result->SetData1(GetErrorCode());
        result->SetData2(transaction->mId);
        result->SetString(answer.Get());
        Post(result);
        return true;
    }
    case kRequestCheckFiles: return HandleFileList(request);
    case kRequestDownload:
    case kRequestUpload: {
        const bool upload = request->mKind == kRequestUpload;
        if (mProgressWindow != nullptr) {
            const uint32_t total = upload ? transaction->mUploadSize : transaction->mDownloadSize;
            if (total == 0) return false;
            TellWindow(mProgressWindow, message->GetType(), transaction->mStatus, total, 0);
        }
        const bool saved = upload || SaveBody(response.Get(), request);
        PostResult(upload ? kMessageUploaded : kMessageDownloaded, transaction->mId);
        return saved;
    }
    default: return true;
    }
}

// The answer is a list, "1,0,1": whether the site has each of the files asked about.
bool cTSWebService::HandleFileList(const Request *request)
{
    if (mResponseText.mString.empty()) return false;
    cCheckIfFilesExistOnServerList *files = request->mFiles;
    if (files != nullptr) {
        uint32_t count = static_cast<uint32_t>(files->mEntries.size());
        const std::unique_ptr<cRZString[]> parts(new cRZString[count]);
        if (!rztext::SplitText(mResponseText.ToChar(), mResponseText.Strlen(), ',', parts.get(), &count)) {
            SetError(kErrorBadAnswer);
            files->ReleaseWithEntries();
            PostFileList(nullptr, GetErrorCode());
            return false;
        }
        for (uint32_t i = 0; i < count; ++i) files->mEntries[i]->second = parts[i].mString != "0";
    }
    PostFileList(files, GetErrorCode());
    return true;
}

void cTSWebService::PostFileList(cCheckIfFilesExistOnServerList *files, uint32_t error)
{
    const auto result = NewMessage(kMessageFilesChecked);
    result->SetVoid1(files);
    result->SetData2(error);
    Post(result);
    mResponseText.mString.erase();
}

void cTSWebService::NotifyFailure(cIGZMessage2Standard *message)
{
    const cRZHTTPTransaction *transaction = TransactionOf(message);
    const Request *request = RequestOf(transaction);
    if (request == nullptr) return;
    if (mProgressWindow != nullptr) TellWindow(mProgressWindow, message->GetType(), transaction->mStatus, 0, 0);

    switch (request->mKind) {
    case kRequestCheckFiles: {
        // ORIGINAL-BUG: 0x1cc8fd the list with the names leaks.
        const auto result = NewMessage(kMessageFilesChecked);
        result->SetVoid1(nullptr);
        result->SetData2(GetErrorCode());
        Post(result);
        break;
    }
    case kRequestUpload: PostResult(kMessageUploaded, transaction->mId); break;
    case kRequestDownload: PostResult(kMessageDownloaded, transaction->mId); break;
    case kRequestAlbumKeywords: PostResult(kMessageAlbumKeywords, transaction->mId); break;
    case kRequestPatchCheck: PostResult(kMessagePatchChecked, transaction->mId); break;
    default: break;
    }
}

void cTSWebService::PostResult(uint32_t type, uint32_t id)
{
    const auto result = NewMessage(type);
    result->SetData1(GetErrorCode());
    result->SetData2(id);
    Post(result);
}

bool cTSWebService::CheckHeaders(cRZHTTPMessage *response)
{
    std::string code, text, session;
    for (const auto &[name, value] : response->mHeaders) {
        if (name == kStatusCodeHeader) code = value;
        if (name == kStatusMessageHeader) text = value;
        if (name == kSessionHeader) session = value;
    }
    bool succeeded = false;
    if (code.empty() || text.empty()) {
        SetError(kErrorBadAnswer);
    } else if (code == "0") {
        SetError(kErrorNone);
        succeeded = true;
    } else {
        SetError(static_cast<uint32_t>(std::atoi(code.c_str())));
    }
    // The site may go on with another session.
    if (!session.empty() && !mSession.mString.empty() && mSession.mString != session) mSession.mString = session;
    return succeeded;
}

bool cTSWebService::SaveBody(cRZHTTPMessage *response, const Request *request)
{
    if (request == nullptr || request->mPath.mString.empty()) {
        SetError(kErrorUnexpected);
        return false;
    }
    if (!response->mBodyIsFile) response->SaveBodyToFile();
    char *data;
    uint32_t size;
    // DEVIATION(ub-fix): 0x1cd84f writes (0x1cd884) and frees (0x1cd897) whatever a failed read left.
    if (!ReadFile(&data, &size, response->mBody.c_str())) return false;
    cRZFile file(request->mPath);
    file.Open(kAccessReadWrite, kCreateAlways, kShareRead);
    file.Write(data, size);
    file.Close();
    delete[] data;
    return true;
}

// ---- cCheckIfFilesExistOnServerList ----

bool cTSWebService::cCheckIfFilesExistOnServerList::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr || (riid != 1 && riid != kIid)) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSWebService::cCheckIfFilesExistOnServerList::AddRef() { return ++mRefCount; }

// ORIGINAL-BUG: 0x1cf7aa the last reference frees the table but not the entries and the names (see ReleaseWithEntries).
uint32_t cTSWebService::cCheckIfFilesExistOnServerList::Release()
{
    if (mRefCount == 0) return 0;
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

const cIGZString *cTSWebService::cCheckIfFilesExistOnServerList::GetName(uint32_t index)
{
    static cRZString empty;
    return index < mEntries.size() ? mEntries[index]->first : &empty;
}

bool cTSWebService::cCheckIfFilesExistOnServerList::Exists(uint32_t index)
{
    return index < mEntries.size() && mEntries[index]->second;
}

uint32_t cTSWebService::cCheckIfFilesExistOnServerList::ReleaseWithEntries()
{
    if (mRefCount == 0) return 0;
    if (mRefCount == 1) {
        for (Entry *entry : mEntries) {
            if (entry == nullptr) continue;
            if (entry->first != nullptr) entry->first->Release();
            delete entry;
        }
    }
    return Release();
}

// ---- hooked entry points ----

using Adapters = cTSWebServiceAdapters;
using List = cTSWebService::cCheckIfFilesExistOnServerList;

namespace {
cTSWebService *Service(cITSWebService *face) { return static_cast<cTSWebService *>(face); }
} // namespace

cTSWebService *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWebService::~cTSWebService();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    return self->cTSWebService::QueryInterface(riid, out);
}
bool __fastcall Adapters::Init(Self *self) { return self->cTSWebService::Init(); }
bool __fastcall Adapters::Shutdown(Self *self) { return self->cTSWebService::Shutdown(); }
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->cTSWebService::DoMessage(message);
}

bool __fastcall Adapters::IsReady(Face *face) { return Service(face)->cTSWebService::IsReady(); }
bool __fastcall Adapters::NeedsLogin(Face *face) { return Service(face)->cTSWebService::NeedsLogin(); }
bool __fastcall Adapters::SetCredentials(Face *face, void *, const cIGZString *userName, const cIGZString *password)
{
    return Service(face)->cTSWebService::SetCredentials(userName, password);
}
bool __fastcall Adapters::Connect(Face *face) { return Service(face)->cTSWebService::Connect(); }
bool __fastcall Adapters::DownloadPackage(Face *face, void *, const cIGZString *name, const cIGZString *path,
                                          uint32_t kind, const cIGZString *assetId)
{
    return Service(face)->cTSWebService::DownloadPackage(name, path, kind, assetId);
}
bool __fastcall Adapters::DownloadXml(Face *face, void *, const cIGZString *assetId, const cIGZString *path,
                                      uint32_t kind)
{
    return Service(face)->cTSWebService::DownloadXml(assetId, path, kind);
}
uint32_t __fastcall Adapters::SubmitUpload(Face *face, void *, uint32_t kind, const ServiceRefVector *files,
                                           const cIGZString *xmlPath, const cIGZString *description)
{
    return Service(face)->cTSWebService::SubmitUpload(kind, files, xmlPath, description);
}
uint32_t __fastcall Adapters::RequestAlbumKeywords(Face *face, void *, const cIGZString *path)
{
    return Service(face)->cTSWebService::RequestAlbumKeywords(path);
}
bool __fastcall Adapters::CheckIfFilesExist(Face *face, void *, const ServiceRefVector *names, uint32_t kind,
                                            bool byChecksum)
{
    return Service(face)->cTSWebService::CheckIfFilesExist(names, kind, byChecksum);
}
bool __fastcall Adapters::CheckForPatch(Face *face) { return Service(face)->cTSWebService::CheckForPatch(); }
bool __fastcall Adapters::CheckConnection(Face *face) { return Service(face)->cTSWebService::CheckConnection(); }
bool __fastcall Adapters::LoadPaths(Face *face) { return Service(face)->cTSWebService::LoadPaths(); }
bool __fastcall Adapters::IsBusy(Face *face) { return Service(face)->cTSWebService::IsBusy(); }
bool __fastcall Adapters::AddIdentity(Face *face, void *, cRZString *url, bool withLogin)
{
    return Service(face)->cTSWebService::AddIdentity(url, withLogin);
}
bool __fastcall Adapters::IsRequestDone(Face *face, void *, uint32_t id)
{
    return Service(face)->cTSWebService::IsRequestDone(id);
}
void __fastcall Adapters::Cancel(Face *face) { Service(face)->cTSWebService::Cancel(); }
void __fastcall Adapters::SetTimeout(Face *face, void *, uint32_t seconds)
{
    Service(face)->cTSWebService::SetTimeout(seconds);
}
void __fastcall Adapters::MakeTransactionId(Face *face) { Service(face)->cTSWebService::MakeTransactionId(); }
void __fastcall Adapters::SetAutoLogin(Face *face, void *, bool autoLogin)
{
    Service(face)->cTSWebService::SetAutoLogin(autoLogin);
}
bool __fastcall Adapters::WriteClientEnvironment(Face *face, void *, XmlRef xml, const char *versions)
{
    return Service(face)->cTSWebService::WriteClientEnvironment(xml, versions);
}
const cIGZString *__fastcall Adapters::GetPath(Face *face, void *, uint32_t path)
{
    return Service(face)->cTSWebService::GetPath(path);
}
const cIGZString *__fastcall Adapters::GetServer(Face *face, void *, bool secure)
{
    return Service(face)->cTSWebService::GetServer(secure);
}

Adapters::Request *__fastcall Adapters::ConstructRequest(Request *self, void *, uint32_t kind, const cRZString *path)
{
    return ::new (self) Request(kind, *path);
}
Adapters::Request *__fastcall Adapters::DeletingDestructorRequest(Request *self, void *, uint32_t flags)
{
    self->Request::~Request();
    if (flags & 1) ::operator delete(self, sizeof(Request));
    return self;
}
uint32_t __fastcall Adapters::PopStep(cTSWebServiceSteps *self, void *, uint32_t, uint32_t) { return self->Pop(); }

bool __fastcall Adapters::ListQueryInterface(List *self, void *, uint32_t riid, void **out)
{
    return self->List::QueryInterface(riid, out);
}
uint32_t __fastcall Adapters::ListRelease(List *self) { return self->List::Release(); }
const cIGZString *__fastcall Adapters::ListGetName(List *self, void *, uint32_t index)
{
    return self->List::GetName(index);
}
bool __fastcall Adapters::ListExists(List *self, void *, uint32_t index) { return self->List::Exists(index); }
uint32_t __fastcall Adapters::ListReleaseWithEntries(List *self) { return self->List::ReleaseWithEntries(); }
