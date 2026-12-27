// cTSWebService: the service, what its callers ask of it, and connecting. What goes out and comes back over HTTP is in
// ts/cTSWebServiceMessages.size.cpp.
#include "ts/cTSWebService.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "app/ReportFinish.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZXmlWriter.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "rz/PathFileOps.h"
#include "rz/RZMessageServer.h"
#include "rz/RZTextParse.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZLock.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZNetManager.h"
#include "rz/cRZNetSSLManager.h"
#include "rz/cRZStopwatch.h"
#include "ts/cCheckForPatchCheat.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSString.h"
#include "ui/cTSUIServiceManager.h" // AcquireSettingsService

#include <cstdlib>
#include <iterator>

#pragma comment(linker, "/alternatename:_cTSWebService_Constructor=??0cTSWebService@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWebService_Destructor=??1cTSWebService@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWebService_vftable=??_7cTSWebService@@6BcIGZSystemService@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWebService_unknown_vftable=??_7cTSWebService@@6BcRZUnknownMT@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWebService_target_vftable=??_7cTSWebService@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWebService_web_vftable=??_7cTSWebService@@6BcITSWebService@@@")

namespace {

constexpr uint32_t kTimeoutSeconds = 600;
constexpr const char *kPingHost = "www.ea.com";

// GetAppOptionText's ids.
constexpr uint32_t kOptionDownloadDirectory = 0xce02aeb0;
constexpr uint32_t kOptionCertificateDirectory = 0xcc9f7591;
constexpr uint32_t kOptionIniDirectory = 0x2bcfce83;

constexpr const char *kCertificateFile = "RootCerts.pem";
constexpr const char *kIniUrl = "http://thesims2.ea.com/TSWebServiceIni_final.txt";
constexpr const char *kIniFile = "TSWebService.ini";
constexpr const char *kLocalIniMarker = "web_test"; // beside the ini file: that one is used as it is, and kept
constexpr const char *kIniSection = "Paths";
constexpr const char *kIniServerKey = "Server";
constexpr const char *kIniPathKeys[cITSWebService::kPathCount] = {
    "UploadSim",         "UploadLot",   "UploadStory",   "ContentHomepage", "DownloadFile",
    "CheckIfFilesExist", "ObtainLkey", "AlbumKeywords", "PatchCheck",      "UploadPet",
};

constexpr const char *kAutoLoginSetting = "autoLogin";
constexpr const char *kLoginInfoSetting = "autoLoginInfo";

// The site's answer to a login: "0,<?>,<session>,<login info>" or "<error>,...".
constexpr uint32_t kLoginAnswerMaxParts = 5;
constexpr uint32_t kLoginAnswerSession = 2;
constexpr uint32_t kLoginAnswerInfo = 3;

template <class Service, uint32_t kService, uint32_t kIid> cRZAutoRefCount<Service> GetService()
{
    cRZAutoRefCount<Service> service;
    QueryServiceInto<kService, kIid>(service.AsPPVoid());
    return service;
}
cRZAutoRefCount<cITSCommonSystem> GetCommonSystem()
{
    return GetService<cITSCommonSystem, 0x8af76dc8, cITSCommonSystem::kIid>();
}
cRZAutoRefCount<cIGZNetManager> GetNetManager()
{
    return GetService<cIGZNetManager, 0x654383c9, cIGZNetManager::kIidAlternate>();
}
cRZAutoRefCount<cIGZNetSSLManager> GetSSLManager()
{
    return GetService<cIGZNetSSLManager, 0x2c805c54, cIGZNetSSLManager::kIidAlternate>();
}

// A service kept in a ScopedRef, for as long as this lives.
struct HeldService : ScopedRef {
    HeldService() : ScopedRef{nullptr} {}
    ~HeldService() { ReleaseObject(); }
    HeldService(const HeldService &) = delete;
    HeldService &operator=(const HeldService &) = delete;
};
class Settings : HeldService {
public:
    Settings() { AcquireSettingsService(this); }
    cIGZPropertySetString *operator->() const { return static_cast<cIGZPropertySetString *>(mObject); }
};
class TestingService : HeldService {
public:
    TestingService() { as2::AcquireTestingService(*this); }
    explicit operator bool() const { return mObject != nullptr; }
    cIGZPropertyManagerString *operator->() const { return static_cast<cIGZPropertyManagerString *>(mObject); }
};

cRZString OptionPath(uint32_t option, const char *file)
{
    cRZString path;
    appinit::GetAppOptionText(option, &path, 1, 0, -1);
    path.mString += file;
    return path;
}

cRZString LanguageNumber()
{
    cRZString number;
    number.Sprintf("%d", appinit::LanguageManager()->GetLanguage());
    return number;
}

cRZString FileVersion()
{
    cRZString version;
    appbase::cRZVersion().GetFileVersion(&version);
    return version;
}

std::string TableText(uint16_t table, uint16_t entry, uint32_t group)
{
    union Loader {
        Loader() {}
        ~Loader() { value.Destruct(); }
        cTSString value;
    } text;
    text.value.Construct(table, entry, group, cTSString::kStringTableType);
    return text.value.mString.mString;
}

const char *AssetTypeName(uint32_t kind)
{
    switch (kind) {
    case cITSWebService::kSim: return "sim";
    case cITSWebService::kLot: return "lot";
    case cITSWebService::kStory: return "story";
    case cITSWebService::kObject: return "object";
    case cITSWebService::kPet: return "pet";
    default: return nullptr;
    }
}

// What can be downloaded, and what the site can be asked about.
bool IsDownloadable(uint32_t kind) { return AssetTypeName(kind) != nullptr && kind != cITSWebService::kStory; }
bool IsUploadable(uint32_t kind) { return AssetTypeName(kind) != nullptr && kind != cITSWebService::kObject; }

void Append(cRZString *url, const char *name, const cIGZString &value)
{
    const cRZString text(name);
    url->Append(text);
    url->Append(value);
}

void PostError(uint32_t type, uint32_t error)
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(type);
    message->SetData1(error);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}

} // namespace

bool __cdecl tswebservice::HasLocalIniMarker()
{
    return cRZFile::PathExists(OptionPath(kOptionIniDirectory, kLocalIniMarker));
}

// ---- the steps ----

void cTSWebServiceSteps::Reset() { Push(cTSWebService::kStepNone); }

void cTSWebServiceSteps::Push(uint32_t step)
{
    const cRZLock hold(&lock);
    items.push_back(step);
}

void cTSWebServiceSteps::Clear()
{
    const cRZLock hold(&lock);
    while (!items.empty()) items.pop_back();
    Push(cTSWebService::kStepNone);
}

uint32_t cTSWebServiceSteps::Next()
{
    const cRZLock hold(&lock);
    return items.empty() ? 0 : items.back();
}

uint32_t cTSWebServiceSteps::Pop()
{
    const cRZLock hold(&lock);
    if (items.empty()) return 0;
    const uint32_t step = items.back();
    items.pop_back();
    return step;
}

// ---- the service ----

cTSWebService::cTSWebService() : cRZSystemService(kServiceId, 0) { mRandom.ConstructAt(0xffffffff, 0x1cbc65); }

cTSWebService::~cTSWebService() {}

cIGZUnknown *__cdecl cTSWebService::Create() { return static_cast<cITSWebService *>(new cTSWebService); }

bool cTSWebService::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case cITSWebService::kIid: *out = static_cast<cITSWebService *>(this); break;
    case kMessageTargetIid: *out = static_cast<cIGZMessageTarget2 *>(this); break;
    default: return cRZSystemService::QueryInterface(riid, out);
    }
    AddRef();
    return true;
}

uint32_t cTSWebService::AddRef() { return cRZSystemService::AddRef(); }
uint32_t cTSWebService::Release() { return cRZSystemService::Release(); }

bool cTSWebService::Init()
{
    mMessageIds.AddNotifications(this, nullptr);

    TestingService testing;
    {
        const GZServiceString key(kAutoLoginSetting);
        gz::AnyBoolean off(false);
        testing->AddNotification(this, kMessageAutoLoginChanged, &key, &off);
    }
    Settings settings;
    gz::AnyString loginInfo;
    {
        const GZServiceString key(kLoginInfoSetting);
        if (settings->GetPropertyValue(&key, &loginInfo)) mLoginInfo.mString = loginInfo.mString->ToChar();
    }

    mClient = new cRZHTTPClient;
    mClient->AddRef();
    mClient->Init();
    mClient->SetTimeout(kTimeoutSeconds);
    const cRZString directory = OptionPath(kOptionDownloadDirectory, "");
    mClient->SetTempDirectory(&directory);
    mClient->SetTarget(this);

    mPing = new cRZHTTPPing;
    mPing->AddRef();
    mPing->Init();

    cCheckForPatchCheat::Register();
    ts2_rva_10cb7e4.Reset();
    tswebservice::InitHeaders();
    uint64_t ticks;
    cRZStopwatch::ReadTsc(&ticks);
    mRandom.Seed(static_cast<uint32_t>(ticks));

    // Asking for the site must not dial a number.
    mAutodialWasEnabled = GetNetManager()->IsAutodialEnabled();
    GetNetManager()->SetAutodialEnabled(false);

    const cRZString certificates = OptionPath(kOptionCertificateDirectory, kCertificateFile);
    GetSSLManager()->SetCertificateFile(certificates.ToChar());
    return cRZSystemService::Init();
}

bool cTSWebService::Shutdown()
{
    mMessageIds.RemoveNotifications(this, nullptr);
    if (const TestingService testing; testing) {
        const GZServiceString key(kAutoLoginSetting);
        testing->RemoveNotification(this, kMessageAutoLoginChanged, &key);
    }
    GetNetManager()->SetAutodialEnabled(mAutodialWasEnabled);
    if (mClient != nullptr) {
        mClient->Shutdown();
        mClient->Release();
        mClient = nullptr;
    }
    if (mPing != nullptr) {
        mPing->Shutdown();
        mPing->Release();
        mPing = nullptr;
    }
    if (mPaths != nullptr) {
        // ORIGINAL-BUG: 0x1cdcb6 the array itself is not freed.
        for (uint32_t i = 0; i < kPathCount; ++i) mPaths[i]->Release();
        mPaths = nullptr;
    }
    return cRZSystemService::Shutdown();
}

bool cTSWebService::DoMessage(void *message)
{
    if (message == nullptr) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid());
    if (standard.Get() == nullptr) return false;

    switch (standard->GetType()) {
    case kMessageAutoLoginChanged: {
        if (!standard->HasData2()) return false;
        const bool autoLogin = static_cast<const gz::AnyBoolean *>(standard->GetVoid2())->mValue != 0;
        if (!autoLogin) ForgetLogin();
        mAutoLogin = autoLogin;
        return true;
    }
    case cRZHTTPPing::kMessageDone: return Advance(standard->GetData2() != 0);
    case kMessageHTTPDone: return OnRequestDone(standard.Get());
    case kMessageHTTPProgress: return OnProgress(standard.Get());
    default: return false;
    }
}

// ---- cITSWebService ----

bool cTSWebService::IsReady()
{
    return mPaths != nullptr && !mServer.mString.empty() && !mSession.mString.empty() &&
           !mTransactionId.mString.empty() && !mLoginInfo.mString.empty();
}

bool cTSWebService::NeedsLogin()
{
    if (mLoginInfo.mString.empty()) return true;
    return !mAutoLogin && mSession.mString.empty();
}

bool cTSWebService::SetCredentials(const cIGZString *userName, const cIGZString *password)
{
    if (userName->Strlen() == 0 || password->Strlen() == 0) {
        SetError(kErrorBadFile);
        return false;
    }
    mUserName = *userName;
    mPassword = *password;
    return true;
}

bool cTSWebService::Connect()
{
    cTSWebServiceSteps &steps = ts2_rva_10cb7e4;
    const bool loggedIn = !mSession.mString.empty() && !mLoginInfo.mString.empty();
    SetError(kErrorNone);
    steps.Push(kStepConnected);
    if (mPaths == nullptr) {
        steps.Push(loggedIn ? kStepAlreadyLoggedIn : kStepLogIn);
        steps.Push(kStepGetIni);
    } else {
        // ORIGINAL-BUG: 0x1cf04a kStepConnected stays on the stack; the next request to end runs it.
        if (loggedIn) return false;
        steps.Push(kStepLogIn);
    }
    return Advance(true);
}

bool cTSWebService::LoadPaths()
{
    if (mPaths != nullptr) return true;
    ts2_rva_10cb7e4.Push(kStepGetIni);
    return Advance(true);
}

bool cTSWebService::DownloadPackage(const cIGZString *name, const cIGZString *path, uint32_t kind,
                                    const cIGZString *assetId)
{
    SetError(kErrorNone);
    if (name->Strlen() == 0 || path->Strlen() == 0) {
        SetError(kErrorBadArgument);
        return false;
    }
    cRZString url(mServer.mString + mPaths[kDownloadFile]->mString);
    AddIdentity(&url, false);
    url.mString += "&action=downloadPackage&fileName=";
    url.Append(*name);
    if (!IsDownloadable(kind)) {
        SetError(kErrorUnexpected);
        return false;
    }
    url.mString.append("&asset_type=").append(AssetTypeName(kind));
    if (assetId->Strlen() != 0) {
        url.mString += "&asset_id=";
        url.Append(*assetId);
    }
    return Fetch(url, new Request(kRequestDownload, cRZString(*path))) != 0;
}

bool cTSWebService::DownloadXml(const cIGZString *assetId, const cIGZString *path, uint32_t kind)
{
    SetError(kErrorNone);
    if (assetId->Strlen() == 0 || path->Strlen() == 0) {
        SetError(kErrorBadArgument);
        return false;
    }
    cRZString url(mServer.mString + mPaths[kDownloadFile]->mString);
    AddIdentity(&url, false);
    url.mString += "&action=downloadXml";
    if (!IsDownloadable(kind)) {
        SetError(kErrorUnexpected);
        return false;
    }
    url.mString.append("&asset_type=").append(AssetTypeName(kind)).append("&asset_id=");
    url.Append(*assetId);
    return Fetch(url, new Request(kRequestDownload, cRZString(*path))) != 0;
}

uint32_t cTSWebService::RequestAlbumKeywords(const cIGZString *path)
{
    SetError(kErrorNone);
    cRZString language = LanguageNumber();
    if (language.mString.empty()) language.mString = "1";
    const cRZString url(mServer.mString + mPaths[kAlbumKeywords]->mString + "?asset_type=story&language=" +
                        language.mString);
    return Fetch(url, new Request(kRequestAlbumKeywords, cRZString(*path)));
}

bool cTSWebService::CheckIfFilesExist(const ServiceRefVector *names, uint32_t kind, bool byChecksum)
{
    SetError(kErrorNone);
    if (names->Size() == 0) return false;

    const cRZAutoRefCount<cRZHTTPMessage> message =
        tswebservice::NewPost(mServer.mString + mPaths[cITSWebService::kCheckIfFilesExist]->mString);
    std::string &url = message->mUrl.mString;
    AddIdentity(&message->mUrl, true);
    if (!IsUploadable(kind)) {
        SetError(kErrorUnexpected);
        return false;
    }
    url.append("&asset_type=").append(AssetTypeName(kind));
    url += byChecksum ? "&action=fileCRCExists" : "&action=fileExists";

    auto *files = new cCheckIfFilesExistOnServerList;
    files->AddRef();
    for (uint32_t i = 0; i < names->Size(); ++i) {
        const auto *name = static_cast<const cIGZString *>(names->mFirst[i]);
        AddPart(&message->mBody, name->ToChar(), name->Strlen(), "fileName[]", nullptr, nullptr);
        auto *copy = new cRZString(*name);
        copy->AddRef();
        files->mEntries.push_back(new cCheckIfFilesExistOnServerList::Entry(copy, false));
    }
    CloseBody(&message->mBody);
    WriteHeaders(message.Get());

    auto *request = new Request(kRequestCheckFiles, cRZString());
    request->mFiles = files;
    return Send(message.Get(), request) != 0;
}

bool cTSWebService::CheckForPatch()
{
    const cRZString version = FileVersion();
    const cRZString language = LanguageNumber();
    const cRZAutoRefCount<cITSCommonSystem> common = GetCommonSystem();
    if (common.Get() == nullptr) return false;
    cRZString product, gameVersion;
    common->GetRegionCode(&product);
    common->GetContentVersions(&gameVersion);

    SetError(kErrorNone);
    ts2_rva_10cb7e4.Push(kStepPatchChecked);
    std::string url = mServer.mString;
    if (mPaths != nullptr) url += mPaths[kPatchCheck]->mString;
    const cRZAutoRefCount<cRZHTTPMessage> message = tswebservice::NewPost(url);
    AddIdentity(&message->mUrl, false);
    AddTextPart(&message->mBody, "AppVersion", version);
    AddTextPart(&message->mBody, "GameVersion", gameVersion);
    AddTextPart(&message->mBody, "LanguageId", language);
    AddTextPart(&message->mBody, "SKU", product);
    CloseBody(&message->mBody);
    WriteHeaders(message.Get());
    return Send(message.Get(), new Request(kRequestPatchCheck, cRZString())) != 0;
}

bool cTSWebService::CheckConnection()
{
    SetError(kErrorNone);
    const cRZString host(kPingHost);
    if (!mPing->Ping(&host, nullptr, this, nullptr)) {
        SetError(kErrorNotSent);
        return false;
    }
    ts2_rva_10cb7e4.Push(kStepPinged);
    return true;
}

bool cTSWebService::IsBusy() { return !mPending.empty(); }

bool cTSWebService::AddIdentity(cRZString *url, bool withLogin)
{
    if (withLogin && mSession.mString.empty()) {
        SetError(kErrorNotLoggedIn);
        return false;
    }
    if (mTransactionId.mString.empty()) MakeTransactionId();
    const cRZString version = FileVersion();
    const cRZAutoRefCount<cITSCommonSystem> common = GetCommonSystem();
    if (common.Get() == nullptr) return false;
    cRZString gameVersion;
    common->GetContentVersions(&gameVersion);
    Append(url, "?exchange=sims2&transactionId=", mTransactionId);
    Append(url, "&gameVersion=", gameVersion);
    Append(url, "&appVersion=", version);
    if (withLogin) {
        Append(url, "&lkey=", mSession);
        Append(url, "&encryptedLoginInfo=", mLoginInfo);
    }
    return true;
}

bool cTSWebService::IsRequestDone(uint32_t id)
{
    cRZHTTPTransaction transaction;
    if (!mClient->GetTransaction(id, &transaction)) return true;
    for (const uint32_t pending : mPending) {
        if (pending == id) return false;
    }
    return true;
}

void cTSWebService::Cancel()
{
    ts2_rva_10cb7e4.Clear();
    if (mClient != nullptr) mClient->AbortWorker();
}

void cTSWebService::SetTimeout(uint32_t seconds) { mClient->SetTimeout(seconds); }
void cTSWebService::MakeTransactionId() { mTransactionId.Sprintf("%u", mRandom.RandomUint32Uniform(0xffffffff)); }
bool cTSWebService::GetAutoLogin() { return mAutoLogin; }

// The settings tell the testing service, whose message (kMessageAutoLoginChanged) changes mAutoLogin.
void cTSWebService::SetAutoLogin(bool autoLogin)
{
    if (autoLogin == mAutoLogin) return;
    const Settings settings;
    const GZServiceString key(kAutoLoginSetting);
    gz::AnyBoolean value(autoLogin);
    settings->SetProperty(&key, &value);
}

bool cTSWebService::WriteClientEnvironment(cRZAutoRefCount<cIGZXmlWriter> xml, const char *versions)
{
    const auto writeText = [&xml](const char *name, const char *text) {
        xml->StartElement(name);
        xml->Text(text);
        xml->EndElement(name);
    };
    constexpr const char *kRoot = "ClientEnvironment";
    xml->StartElement(kRoot);
    writeText("AppVersion", FileVersion().ToChar());
    writeText("LanguageCode", tswebservice::LanguageTag().c_str());
    writeText("LanguageId", LanguageNumber().ToChar());
    const cRZAutoRefCount<cITSCommonSystem> common = GetCommonSystem();
    if (common.Get() == nullptr) return false; // ORIGINAL-BUG: 0x1ce12f the element stays open
    cRZString text;
    common->GetRegionCode(&text);
    writeText("SKU", text.ToChar());
    if (versions == nullptr) {
        text.mString.erase();
        common->GetContentVersions(&text);
        versions = text.ToChar();
    }
    writeText("GameVersion", versions);
    xml->EndElement(kRoot);
    return true;
}

uint32_t cTSWebService::GetErrorCode() { return mErrorCode; }
const cIGZString *cTSWebService::GetErrorText() { return &mErrorText; }

const cIGZString *cTSWebService::GetPath(uint32_t path)
{
    if (mPaths != nullptr) return mPaths[path];
    SetError(kErrorNoData);
    return &ts2_rva_10cb728;
}

const cIGZString *cTSWebService::GetServer(bool secure)
{
    if (mPaths != nullptr) return secure ? &mSecureServer : &mServer;
    SetError(kErrorNoData);
    return &ts2_rva_10cb728;
}

void cTSWebService::SetProgressWindow(cIGZUnknown *window) { mProgressWindow = window; }
cIGZUnknown *cTSWebService::GetProgressWindow() { return mProgressWindow; }
void cTSWebService::SetUnidentified148(uint32_t value) { mUnidentified148 = value; }

// ---- connecting ----

bool cTSWebService::Advance(bool succeeded)
{
    cTSWebServiceSteps &steps = ts2_rva_10cb7e4;
    const uint32_t step = steps.Next();
    if (step == kStepNone) return succeeded;
    steps.Pop();
    switch (step) {
    case kStepConnected: {
        const bool connected = succeeded && !mSession.mString.empty() && !mTransactionId.mString.empty();
        uint32_t error = GetErrorCode();
        if (!connected && error == kErrorNone) error = kErrorLogin;
        PostError(kMessageConnected, error);
        return Advance(succeeded);
    }
    case kStepPinged:
        if (!succeeded) SetError(kErrorNoConnection);
        PostError(kMessagePinged, GetErrorCode());
        return Advance(succeeded);
    case kStepGetIni: return GetIni(succeeded);
    case kStepReadIni: return ReadIniFile(succeeded);
    case kStepLogIn: return LogIn(succeeded);
    case kStepReadLogin: return ReadLogin(succeeded);
    case kStepAlreadyLoggedIn: return Advance(false);
    case kStepPatchChecked: return Advance(succeeded);
    default: SetError(kErrorUnexpected); return false;
    }
}

bool cTSWebService::GetIni(bool succeeded)
{
    if (!succeeded) return Advance(false);
    const cRZString path = OptionPath(kOptionIniDirectory, kIniFile);
    if (cRZFile::PathExists(path) && tswebservice::HasLocalIniMarker()) {
        ts2_rva_10cb7e4.Push(kStepReadIni);
        return Advance(true);
    }
    if (Fetch(cRZString(kIniUrl), new Request(kRequestIni, path)) == 0) return Advance(false);
    ts2_rva_10cb7e4.Push(kStepReadIni);
    return true;
}

bool cTSWebService::ReadIniFile(bool succeeded)
{
    if (!succeeded) return Advance(false);
    const cRZString path = OptionPath(kOptionIniDirectory, kIniFile);
    const bool read = ReadIni();
    if (!read) SetError(kErrorBadFile);
    if (!tswebservice::HasLocalIniMarker()) PathDelete(&path);
    return Advance(read);
}

bool cTSWebService::ReadIni()
{
    const cRZString path = OptionPath(kOptionIniDirectory, kIniFile);
    if (!cRZFile::PathExists(path)) return false;
    cRZIniFile ini;
    ini.SetPath(path);
    const cRZString section(kIniSection);
    cRZString server;
    if (!ini.GetString(section, cRZString(kIniServerKey), &server)) return false;
    mServer.mString = "http://" + server.mString;
    mSecureServer.mString = "https://" + server.mString;

    bool complete = true;
    mPaths = new cRZString *[kPathCount];
    for (uint32_t i = 0; i < kPathCount; ++i) {
        mPaths[i] = new cRZString;
        mPaths[i]->AddRef();
        if (!ini.GetString(section, cRZString(kIniPathKeys[i]), mPaths[i])) complete = false;
    }
    return complete;
}

bool cTSWebService::LogIn(bool succeeded)
{
    if (!succeeded) return Advance(false);
    const std::string address = mSecureServer.mString + mPaths[kObtainLkey]->mString;
    uint32_t id;
    if (mAutoLogin && !mLoginInfo.mString.empty()) {
        cRZString url(address);
        AddIdentity(&url, false);
        url.mString.append("&login=true&encryptedLoginInfo=").append(mLoginInfo.mString);
        id = Fetch(url, new Request(kRequestLogin, cRZString()));
    } else {
        if (mUserName.mString.empty() || mPassword.mString.empty()) {
            SetError(kErrorLogin);
            return Advance(false);
        }
        const cRZAutoRefCount<cRZHTTPMessage> message = tswebservice::NewPost(address);
        AddIdentity(&message->mUrl, false);
        message->mUrl.mString += "&login=true";
        AddTextPart(&message->mBody, "screenname", mUserName);
        AddTextPart(&message->mBody, "password", mPassword);
        CloseBody(&message->mBody);
        WriteHeaders(message.Get());
        id = Send(message.Get(), new Request(kRequestLogin, cRZString()));
    }
    if (id == 0) {
        ForgetLogin();
        return Advance(false);
    }
    ts2_rva_10cb7e4.Push(kStepReadLogin);
    return true;
}

bool cTSWebService::ReadLogin(bool succeeded)
{
    if (!succeeded) return Advance(false);
    const bool usedLoginInfo = mAutoLogin && !mLoginInfo.mString.empty();
    const auto fail = [this, usedLoginInfo](uint32_t error) {
        if (usedLoginInfo) ForgetLogin();
        SetError(error);
        return false;
    };
    bool loggedIn = false;
    if (mResponseText.mString.empty()) {
        loggedIn = fail(kErrorNoData);
    } else {
        cRZString parts[kLoginAnswerMaxParts];
        uint32_t count = kLoginAnswerMaxParts;
        const bool split = rztext::SplitText(mResponseText.ToChar(), mResponseText.Strlen(), ',', parts, &count);
        const uint32_t code = split && count >= 2 ? static_cast<uint32_t>(std::atoi(parts[0].ToChar())) : 0;
        if (!split || count < 2 || (code == 0 && count <= kLoginAnswerInfo)) {
            loggedIn = fail(kErrorBadAnswer);
        } else if (code != 0) {
            loggedIn = fail(code);
        } else {
            mSession.mString = parts[kLoginAnswerSession].mString;
            const Settings settings;
            const GZServiceString key(kLoginInfoSetting);
            gz::AnyString value(parts[kLoginAnswerInfo]);
            settings->SetProperty(&key, &value);
            mLoginInfo.mString = parts[kLoginAnswerInfo].mString;
            loggedIn = true;
        }
        mResponseText.mString.erase();
    }
    return Advance(loggedIn);
}

void cTSWebService::ForgetLogin()
{
    const Settings settings;
    const GZServiceString key(kLoginInfoSetting);
    settings->RemoveProperty(&key);
    mLoginInfo.mString.erase();
}

// ---- errors ----

void cTSWebService::SetError(uint32_t code)
{
    // The string table's entries: the messages in the order of the errors, then the words around them.
    constexpr uint16_t kTable = 0xac;
    constexpr uint32_t kGroup = 0x7f2128d7, kSharedGroup = 0x7fa7dc7c;
    constexpr uint16_t kEntries[] = {2,  3,  17, 4,  5,  6,  7,  8,  9,  10, 11, 1,  12, 13, 14, 15, 16, 17, 18, 19, 20, 21,
                                     22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 38, 39, 40, 41, 42, 0,  0};
    constexpr uint16_t kCodeLabelEntry = 0x25, kTransactionLabelEntry = 0x26;
    // Errors 0x27 ... 0x29 are the site's 0x87, 0x66 and 0x67.
    constexpr uint32_t kError27 = 0x27, kError28 = 0x28, kError29 = 0x29;

    uint32_t error = code >= kSiteErrorBase ? code - kSiteErrorBase : code;
    if (code == kSiteMessage) {
        error = kErrorFromSite;
    } else if (error >= std::size(kEntries)) {
        switch (code) {
        case 0x66: error = kError28; break;
        case 0x67: error = kError29; break;
        case 0x87: error = kError27; break;
        default: error = code >= kSiteErrorBase ? kErrorFromSite : kErrorUnexpected; break;
        }
    }
    mErrorCode = error;

    std::string text;
    if (code == kSiteMessage) {
        text = mResponseText.mString;
    } else if (error == kError28) {
        text = TableText(kTable, 0x25, kSharedGroup);
    } else if (error == kError29) {
        text = TableText(0xa7, 9, kSharedGroup);
    } else if (error == kError27) {
        text = TableText(kTable, 0x2a, kGroup);
    } else {
        text = TableText(kTable, static_cast<uint16_t>(kEntries[error] + 1), kGroup);
    }
    const std::string codeLabel = TableText(kTable, kCodeLabelEntry, kGroup);
    const std::string transactionLabel = TableText(kTable, kTransactionLabelEntry, kGroup);
    mErrorText.mString.erase();
    mErrorText.Sprintf("%s\n\n%s %d\n%s %s", text.c_str(), codeLabel.c_str(), code, transactionLabel.c_str(),
                       mTransactionId.ToChar());
}
