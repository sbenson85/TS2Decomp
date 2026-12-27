#include "gz/cGZWWWSystem.h"

#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/PathFileOps.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZFile.h"
#include "rz/cRZLock.h"
#include "rz/cRZMessage2Standard.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <new>

#pragma comment(linker, "/alternatename:_cGZWWWSystem_Constructor=??0cGZWWWSystem@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cGZWWWSystem_Destructor=??1cGZWWWSystem@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cGZWWWSystem_vftable=??_7cGZWWWSystem@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWWWSystem_www_vftable=??_7cGZWWWSystem@@6BcIGZWWWSystem@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWWWSystem_service_vftable=??_7cGZWWWSystem@@6BcIGZSystemService@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWWWSystem_unknown_vftable=??_7cGZWWWSystem@@6BcRZUnknownMT@@@")

namespace {

constexpr const char *kCookieFile = "CookieData.ini";
constexpr const char *kCacheExtension = ".cache";

constexpr uint32_t kMediumSize = 2000000;
constexpr uint32_t kSmallSize = 500000;
constexpr uint32_t kDefaultLifetime = 3 * 24 * 60 * 60; // seconds
constexpr uint32_t kMaxCookiesPerResponse = 32;

// cRZFile::Open's arguments.
constexpr uint32_t kAccessRead = 1;
constexpr uint32_t kAccessWrite = 2;
constexpr uint32_t kOpenExisting = 2;
constexpr uint32_t kCreateAlways = 3;
constexpr uint32_t kShareRead = 1;

uint32_t Now() { return static_cast<uint32_t>(_time64(nullptr)); }

bool FitsInMemory(uint32_t mode, uint32_t size)
{
    switch (mode) {
    case kDeliverInMemory: return true;
    case kDeliverMediumInMemory: return size < kMediumSize;
    case kDeliverSmallInMemory: return size < kSmallSize;
    default: return false;
    }
}

// `data` holds a file's name: replaced with the file's contents when the mode wants them in memory. False when it
// still holds the name.
bool LoadIntoMemory(std::string *data, uint32_t mode)
{
    const cRZString name(*data);
    cRZFile file(name);
    if (!file.Open(kAccessRead, kOpenExisting, kShareRead)) return false;
    const uint32_t size = file.Length();
    bool loaded = false;
    if (FitsInMemory(mode, size)) {
        data->resize(size);
        loaded = file.Read(data->data(), size);
        if (!loaded) *data = name.mString;
    }
    file.Close();
    return loaded;
}

// The date in that header, as seconds since 1970; false without the header.
bool ReadDateHeader(cRZHTTPMessage *response, uint32_t header, uint32_t *time)
{
    std::string value;
    if (!response->GetHeader(header, &value, 0)) return false;
    const cRZString text(value);
    *time = rzhttp::TimeFromDate(&text);
    return true;
}

} // namespace

cGZWWWOperation::cGZWWWOperation() {}

cGZWWWOperation::~cGZWWWOperation() {}

cGZWWWOperation &cGZWWWOperation::operator=(const cGZWWWOperation &other)
{
    mId = other.mId;
    mKind = other.mKind;
    mUrl.mString = other.mUrl.mString; // the text only: the string object keeps its own reference count
    mSucceeded = other.mSucceeded;
    mStartTime = other.mStartTime;
    mPercent = other.mPercent;
    mMode = other.mMode;
    mDataIsFileName = other.mDataIsFileName;
    mData = other.mData;
    mRequestId = other.mRequestId;
    mTransaction = other.mTransaction;
    mClient = other.mClient;
    mTarget = other.mTarget;
    mUserData = other.mUserData;
    return *this;
}

cGZWWWSystem::cGZWWWSystem() : cRZSystemService(kServiceId, 0)
{
    mCache = new NetworkFileCache;
    mCache->AddRef();
    mCookies = new cRZCookieManager;
    mCookies->AddRef();
    mHTTPClient = new cRZHTTPClient;
    mHTTPClient->AddRef();
    mHTTPClient->SetTarget(this);
    mFTPClient = new rzftp::cRZFTPClient;
    mFTPClient->AddRef();
    mFTPClient->SetTarget(this);
}

cGZWWWSystem::~cGZWWWSystem()
{
    cGZWWWSystem::Shutdown();
    const auto release = [](auto *&part) {
        if (part != nullptr) part->Release();
        part = nullptr;
    };
    release(mCache);
    release(mCookies);
    release(mHTTPClient);
    release(mFTPClient);
    release(mTarget);
}

bool cGZWWWSystem::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case 1:
    case cIGZWWWSystem::kIID: *out = static_cast<cIGZWWWSystem *>(this); break;
    case cIGZSystemService::kIID: *out = static_cast<cIGZSystemService *>(this); break;
    case rzftp::cRZFTPClient::kIid: *out = static_cast<cIGZMessageTarget2 *>(this); break;
    default: return false;
    }
    AddRef();
    return true;
}

uint32_t cGZWWWSystem::AddRef()
{
    const cRZLock lock(&mLock);
    return cRZSystemService::AddRef();
}

uint32_t cGZWWWSystem::Release() { return cRZSystemService::Release(); }

bool cGZWWWSystem::DoMessage(void *message)
{
    auto *standard = static_cast<cIGZMessage2Standard *>(message);
    switch (standard->GetType()) {
    case kMessageHTTPDone: return OnHTTPDone(standard);
    case kMessageHTTPProgress: return OnHTTPProgress(standard);
    case kMessageFTPDone: return OnFTPDone(standard);
    case kMessageFTPProgress: return OnFTPProgress(standard);
    default: return true;
    }
}

uint32_t cGZWWWSystem::LoadFile(cRZURL *url, cIGZMessageTarget2 *target, uint32_t mode, uint32_t userData)
{
    cRZString path(*url->GetPath());
    if (target == nullptr) return 0;

    cGZWWWOperation operation;
    {
        const cRZLock lock(&mLock);
        operation.mId = ++mLastOperationId;
    }
    operation.mKind = cGZWWWOperation::kFile;
    operation.mUrl.mString = url->mText.mString;
    operation.mStartTime = Now();
    operation.mMode = mode;
    operation.mTarget = target;
    operation.mUserData = userData;

    rzurl::FileURLToPath(&path, &path);
    bool exists = cRZFile::PathExists(path);
    if (!exists) { // the same name in the current directory
        FileNameOf(&path, &path, true);
        exists = cRZFile::PathExists(path);
    }

    uint32_t result = 0;
    if (exists) {
        result = operation.mId; // also when reading it fails
        operation.mSucceeded = 1;
        cRZFile file(path);
        bool byName = true;
        if (mode < kDeliverSmallInMemory && file.Open(kAccessRead, kOpenExisting, kShareRead)) {
            const uint32_t size = file.Length();
            if (mode == kDeliverInMemory || size < kSmallSize) {
                byName = false;
                operation.mData.resize(size);
                operation.mSucceeded = file.Read(operation.mData.data(), size) ? 1 : 0;
            }
            file.Close();
        }
        if (byName) {
            operation.mData = path.mString;
            operation.mDataIsFileName = true;
        }
    }
    operation.mPercent = operation.mSucceeded != 0 ? 100 : 0;
    NotifyDone(target, &operation);
    target->Release();
    return result;
}

bool cGZWWWSystem::LoadFromCache(cGZWWWOperation *operation)
{
    const cRZString *url = &operation->mUrl;
    NetworkFileCacheBuffer *buffer = nullptr;
    if (FitsInMemory(operation->mMode, mCache->GetSize(url)) && mCache->ReadData(url, &buffer)) {
        operation->mData.assign(buffer->mData, buffer->mSize);
        buffer->Release();
        operation->mDataIsFileName = false;
        return true;
    }
    cRZString name;
    if (!mCache->GetFileName(url, &name)) return false;
    operation->mData = name.mString;
    operation->mDataIsFileName = true;
    return true;
}

// ORIGINAL-BUG: 0x977325 (and 0x977042, RequestNews) the reference to the target is not released when the request cannot
// start, so the target leaks.
uint32_t cGZWWWSystem::RequestHTTP(cRZURL *url, cIGZMessageTarget2 *target, uint32_t mode, uint32_t userData,
                                   bool useCache)
{
    const uint32_t startTime = Now();
    if (target == nullptr) return 0;

    cGZWWWOperation operation;
    operation.mKind = cGZWWWOperation::kHTTP;
    operation.mUrl.mString = url->mText.mString;
    operation.mStartTime = startTime;
    operation.mMode = mode;
    operation.mTarget = target;
    operation.mUserData = userData;

    bool cached = false;
    {
        const cRZLock lock(&mLock);
        cached = mUseCache && useCache && mCache->Contains(&operation.mUrl) && LoadFromCache(&operation);
        const bool alreadyActive =
            !cached && std::any_of(mActive.begin(), mActive.end(), [&operation](const cGZWWWOperation &active) {
                return active.mUrl.mString == operation.mUrl.mString;
            });
        if (cached || alreadyActive) operation.mId = ++mLastOperationId;
        if (alreadyActive) {
            operation.mClient = mHTTPClient;
            mPending.push_back(operation);
            return operation.mId;
        }
    }
    if (cached) {
        operation.mSucceeded = 1;
        operation.mPercent = 100;
        NotifyDone(target, &operation);
        target->Release();
        return operation.mId;
    }

    std::vector<rzhttp::HeaderField> headers = mHeaders;
    std::string cookie;
    if (mUseCookies && mCookies->GetCookieHeader(&operation.mUrl, &cookie)) headers.emplace_back("Cookie", cookie);

    // Held, so that a worker already running does not end before the request reaches it.
    // ORIGINAL-BUG: 0x977325 when there is no worker yet the hold is lost, but the release below still counts: the new
    // worker is left with a hold count of -1.
    mHTTPClient->HoldWorker(true);
    operation.mRequestId = mHTTPClient->Request(rzhttp::kMethodGet, &operation.mUrl, nullptr, false, headers.data(),
                                                static_cast<uint32_t>(headers.size()), nullptr);
    if (operation.mRequestId != 0) {
        operation.mClient = mHTTPClient;
        const cRZLock lock(&mLock);
        operation.mId = ++mLastOperationId;
        mActive.push_back(operation);
    }
    mHTTPClient->HoldWorker(false);
    return operation.mId;
}

uint32_t cGZWWWSystem::RequestFTP(cRZURL *url, cIGZMessageTarget2 *target, uint32_t mode, uint32_t userData)
{
    const uint32_t startTime = Now();
    if (target == nullptr) return 0;

    cGZWWWOperation operation;
    operation.mKind = cGZWWWOperation::kFTP;
    operation.mUrl.mString = url->mText.mString;
    operation.mStartTime = startTime;
    operation.mMode = mode;
    operation.mTarget = target;
    operation.mUserData = userData;
    operation.mClient = mFTPClient;
    operation.mRequestId = mFTPClient->Download(&operation.mUrl, nullptr, 0);
    if (operation.mRequestId != 0) {
        const cRZLock lock(&mLock);
        operation.mId = ++mLastOperationId;
        mActive.push_back(operation);
    }
    return operation.mId;
}

uint32_t cGZWWWSystem::RequestNews(cRZURL *, cIGZMessageTarget2 *, uint32_t, uint32_t) { return 0; } // not supported

// ORIGINAL-BUG: 0x97542b the cache wants a lifetime in seconds and gets the time the response expires, in seconds since
// 1970. Added to the time now that passes the largest number since 2004: the entry counts as expired at once.
bool cGZWWWSystem::CacheResponse(cGZWWWOperation *, cRZHTTPTransaction *transaction)
{
    if (transaction == nullptr || transaction->mRequest == nullptr || transaction->mResponse == nullptr) return false;
    const cRZString *url = &transaction->mRequest->mUrl;
    cRZHTTPMessage *response = transaction->mResponse;

    std::string value;
    if (response->GetHeader(rzhttp::kHeaderPragma, &value, 0) && value.find("no-cache") != std::string::npos) {
        return false;
    }

    uint32_t date;
    if (!ReadDateHeader(response, rzhttp::kHeaderDate, &date)) date = Now();
    uint32_t expires;
    if (!ReadDateHeader(response, rzhttp::kHeaderExpires, &expires)) expires = date + kDefaultLifetime;

    if (response->GetHeader(rzhttp::kHeaderCacheControl, &value, 0)) {
        constexpr uint32_t kMaxDirectives = 6;
        std::string directives[kMaxDirectives];
        const uint32_t count = rzhttp::SplitList(&value, directives, kMaxDirectives, true, ',', true);
        // ORIGINAL-BUG: 0x97542b "max-age" is looked for as a whole directive, so "max-age=60" is never recognised and
        // the lifetime it gives is ignored.
        for (uint32_t i = 0; i < count; ++i) {
            for (const char *forbidding : {"private", "no-cache", "no-store"}) {
                if (_stricmp(directives[i].c_str(), forbidding) == 0) return false;
            }
        }
    }

    if (!mUseCache || response->mBody.empty()) return false;
    const cRZLock lock(&mLock);
    if (response->mBodyIsFile) {
        const cRZString name(response->mBody);
        return mCache->StoreFile(url, &name, false, true, static_cast<int32_t>(expires));
    }
    return mCache->StoreData(url, response->mBody.data(), static_cast<uint32_t>(response->mBody.size()), true, true,
                             static_cast<int32_t>(expires));
}

bool cGZWWWSystem::GuessMode(cRZURL *url, uint32_t *mode)
{
    const cRZString path(*url->GetPath());
    cRZString extension;
    *mode = kDeliverAsFile;
    if (!ExtensionOf(&path, &extension)) return true;
    rzstring::LowerCase(extension);
    for (const char *page : {".html", ".htm", ".shtml", ".asp", ".plg"}) {
        if (extension.mString == page) *mode = kDeliverMediumInMemory;
    }
    return true;
}

bool cGZWWWSystem::StoreCookies(cRZHTTPMessage *response)
{
    if (!mUseCookies) return true;
    std::string value;
    for (const uint32_t header : {rzhttp::kHeaderSetCookie2, rzhttp::kHeaderSetCookie}) {
        for (uint32_t i = 0; i < kMaxCookiesPerResponse && response->GetHeader(header, &value, i); ++i) {
            mCookies->SetCookie(&value, &response->mUrl);
        }
    }
    return true;
}

// ORIGINAL-BUG: 0x97631f, 0x975f3a, 0x975ea2, 0x975cb8 the HTTP and FTP clients number their requests separately, and
// only the number is compared: with both at work, one's report can go to the other's operation.
cGZWWWOperation *cGZWWWSystem::FindActive(uint32_t requestId)
{
    const cRZLock lock(&mLock);
    for (cGZWWWOperation &operation : mActive) {
        if (operation.mRequestId == requestId) return &operation;
    }
    return nullptr;
}

bool cGZWWWSystem::TakeActive(uint32_t requestId, cGZWWWOperation *operation)
{
    const cRZLock lock(&mLock);
    for (auto it = mActive.begin(); it != mActive.end(); ++it) {
        if (it->mRequestId == requestId) {
            *operation = *it;
            mActive.erase(it);
            return true;
        }
    }
    return false;
}

bool cGZWWWSystem::OnHTTPProgress(cIGZMessage2Standard *message)
{
    const auto *transaction = static_cast<const cRZHTTPTransaction *>(message->GetVoid3());
    cGZWWWOperation *operation = FindActive(transaction->mId);
    if (operation == nullptr || operation->mTarget == nullptr) return true;
    const auto *reported = static_cast<const cGZWWWProgress *>(message->GetVoid2());
    if (reported == nullptr) return true;
    cGZWWWProgress progress = *reported;
    NotifyProgress(operation->mTarget, operation, &progress);
    return true;
}

bool cGZWWWSystem::OnFTPProgress(cIGZMessage2Standard *message)
{
    const auto *transfer = static_cast<const rzftp::cRZFTPTransfer *>(message->GetVoid3());
    if (transfer == nullptr) return true;
    cGZWWWOperation *operation = FindActive(transfer->mId);
    if (operation == nullptr || operation->mTarget == nullptr) return true;
    const auto *reported = static_cast<const cGZWWWProgress *>(message->GetVoid2());
    if (reported == nullptr) return true;
    cGZWWWProgress progress = *reported;
    NotifyProgress(operation->mTarget, operation, &progress);
    return true;
}

void cGZWWWSystem::SaveBody(cRZHTTPMessage *response)
{
    cRZString name;
    if (!mCache->MakeFileName(&response->mUrl, &name, nullptr)) return;
    cRZFile file(name);
    if (!file.Open(kAccessWrite, kCreateAlways, kShareRead)) return;
    if (file.Write(response->mBody.data(), static_cast<uint32_t>(response->mBody.size()))) {
        response->mBodyIsFile = true;
        response->mBody = name.mString;
    }
    file.Close();
}

bool cGZWWWSystem::OnHTTPDone(cIGZMessage2Standard *message)
{
    auto *transaction = static_cast<cRZHTTPTransaction *>(message->GetVoid3());
    const bool succeeded = message->GetData2() != 0;
    if (transaction == nullptr) return true;
    cRZHTTPMessage *response = transaction->mResponse;

    cGZWWWOperation operation;
    if (!TakeActive(transaction->mId, &operation) || operation.mTarget == nullptr) return true;
    operation.mTransaction = transaction;
    if (succeeded && response != nullptr) {
        if (operation.mMode == kDeliverAsFile) {
            if (!response->mBodyIsFile) SaveBody(response);
        } else if (response->mBodyIsFile && LoadIntoMemory(&response->mBody, operation.mMode)) {
            response->mBodyIsFile = false;
        }
        operation.mSucceeded = 1;
        operation.mPercent = 100;
        operation.mDataIsFileName = response->mBodyIsFile;
        operation.mData = response->mBody;
        CacheResponse(&operation, transaction);
        StoreCookies(response);
    } else {
        operation.mSucceeded = 0;
        operation.mPercent = 0;
    }
    NotifyDone(operation.mTarget, &operation);
    operation.mTarget->Release();

    // The same answer for everyone who asked for this URL in the meantime.
    std::list<cGZWWWOperation> waiting;
    {
        const cRZLock lock(&mLock);
        for (auto it = mPending.begin(); it != mPending.end();) {
            const auto current = it++;
            if (current->mUrl.mString == operation.mUrl.mString) waiting.splice(waiting.end(), mPending, current);
        }
    }
    for (const cGZWWWOperation &other : waiting) {
        operation.mId = other.mId;
        operation.mTarget = other.mTarget;
        operation.mUserData = other.mUserData;
        NotifyDone(operation.mTarget, &operation);
        operation.mTarget->Release();
    }

    if (response != nullptr) { // a file with the body now belongs to the targets: the message must not delete it
        response->mBodyIsFile = false;
        response->mBody.erase();
    }
    return true;
}

bool cGZWWWSystem::OnFTPDone(cIGZMessage2Standard *message)
{
    auto *transfer = static_cast<rzftp::cRZFTPTransfer *>(message->GetVoid3());
    const bool succeeded = message->GetData2() != 0;
    cGZWWWOperation operation;
    if (!TakeActive(transfer->mId, &operation) || operation.mTarget == nullptr) return true;

    operation.mTransaction = transfer;
    operation.mSucceeded = succeeded ? 1 : 0;
    operation.mPercent = succeeded ? 100 : 0;
    operation.mDataIsFileName = succeeded;
    operation.mData.erase();
    if (succeeded) {
        operation.mData = transfer->mFile.mString;
        if (operation.mMode != kDeliverAsFile && LoadIntoMemory(&operation.mData, operation.mMode)) {
            operation.mDataIsFileName = false;
        }
    }
    NotifyDone(operation.mTarget, &operation);
    operation.mTarget->Release();
    return true;
}

void cGZWWWSystem::NotifyDone(cIGZMessageTarget2 *target, cGZWWWOperation *operation)
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kMessageDone);
    message->SetVoid1(static_cast<cIGZWWWSystem *>(this));
    message->SetData2(operation->mSucceeded != 0);
    message->SetVoid3(operation);
    target->DoMessage(message.Get());
}

void cGZWWWSystem::NotifyProgress(cIGZMessageTarget2 *target, cGZWWWOperation *operation, cGZWWWProgress *progress)
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kMessageProgress);
    message->SetVoid1(static_cast<cIGZWWWSystem *>(this));
    message->SetVoid2(progress);
    message->SetVoid3(operation);
    target->DoMessage(message.Get());
}

bool cGZWWWSystem::Init()
{
    mReady = true;
    return true;
}

bool cGZWWWSystem::Shutdown()
{
    if (!mReady) return true;
    CancelAll();
    RemoveAllHandlers();
    mHTTPClient->SetTarget(nullptr);
    mFTPClient->SetTarget(nullptr);
    mCache->Shutdown();
    mCookies->Shutdown();
    mReady = false;
    return true;
}

bool cGZWWWSystem::Start()
{
    Init();
    mCache->Init();
    mCookies->Init();
    mHTTPClient->Init();
    mFTPClient->Start();
    return true;
}

void cGZWWWSystem::SetTarget(cIGZMessageTarget2 *target)
{
    if (target != nullptr) target->AddRef();
    if (mTarget != nullptr) mTarget->Release();
    mTarget = target;
}

cIGZMessageTarget2 *cGZWWWSystem::GetTarget() { return mTarget; }
void cGZWWWSystem::SetUserData(uint32_t userData) { mUserData = userData; }
uint32_t cGZWWWSystem::GetUserData() { return mUserData; }
bool cGZWWWSystem::GetDirectory(cRZString *directory) { return mCache->GetDirectory(directory); }

bool cGZWWWSystem::SetDirectory(const cRZString *directory)
{
    cRZString path(*directory);
    std::string &text = path.mString;
    if (!text.empty() && text.back() != '\\' && text.back() != '/') text.push_back('\\');

    const cRZString cookieFile(text + kCookieFile);
    mCookies->SetFile(&cookieFile);
    mHTTPClient->SetTempDirectory(&path);
    const cRZString extension(kCacheExtension);
    mHTTPClient->SetTempExtension(&extension);
    mFTPClient->SetDirectory(&path);
    return mCache->SetDirectory(&path);
}

void cGZWWWSystem::SetUseCookies(bool use) { mUseCookies = use; }
bool cGZWWWSystem::GetUseCookies() { return mUseCookies; }
void cGZWWWSystem::SetUseCache(bool use) { mUseCache = use; }
bool cGZWWWSystem::GetUseCache() { return mUseCache; }
void cGZWWWSystem::SetHeaders(std::vector<rzhttp::HeaderField> headers) { mHeaders = headers; }
std::vector<rzhttp::HeaderField> cGZWWWSystem::GetHeaders() { return mHeaders; }

uint32_t cGZWWWSystem::Request(cRZURL *url, cIGZMessageTarget2 *target, uint32_t mode, uint32_t userData, bool useCache)
{
    if (target == nullptr) target = mTarget;
    if (target == nullptr) return 0;
    target->AddRef(); // released after the done message
    if (userData == 0) userData = mUserData;
    if (mode == kDeliverByType) GuessMode(url, &mode);

    for (cIGZWWWProtocolHandler *handler : mHandlers) {
        if (!handler->CanLoad(url)) continue;
        cGZWWWOperation operation;
        {
            const cRZLock lock(&mLock);
            operation.mId = ++mLastOperationId;
        }
        operation.mKind = cGZWWWOperation::kFile;
        operation.mUrl.mString = url->mText.mString;
        operation.mStartTime = Now();
        operation.mMode = mode;
        operation.mTarget = target;
        operation.mUserData = userData;
        const bool loaded = handler->Load(url, &operation.mData);
        operation.mSucceeded = loaded ? 1 : 0;
        operation.mPercent = loaded ? 100 : 0;
        NotifyDone(target, &operation);
        target->Release();
        return operation.mId;
    }

    switch (url->GetKind()) {
    case cRZURL::kHttp:
    case cRZURL::kHttps: return RequestHTTP(url, target, mode, userData, useCache);
    case cRZURL::kFile: return LoadFile(url, target, mode, userData);
    case cRZURL::kFtp: return RequestFTP(url, target, mode, userData);
    case cRZURL::kNews: return RequestNews(url, target, mode, userData);
    default: target->Release(); return 0;
    }
}

uint32_t cGZWWWSystem::RequestText(const cRZString *url, cIGZMessageTarget2 *target, uint32_t mode, uint32_t userData,
                                   bool useCache)
{
    cRZURL parsed(url);
    return Request(&parsed, target, mode, userData, useCache);
}

uint32_t cGZWWWSystem::GetState(uint32_t id)
{
    const cRZLock lock(&mLock);
    for (const auto *operations : {&mActive, &mPending}) {
        for (const cGZWWWOperation &operation : *operations) {
            if (operation.mId == id) return kStateRunning;
        }
    }
    return kStateUnknown;
}

cGZWWWOperation *cGZWWWSystem::FindOperation(uint32_t id)
{
    for (cGZWWWOperation &operation : mActive) {
        if (operation.mId == id) return &operation;
    }
    return nullptr;
}

uint32_t cGZWWWSystem::GetHTTPRequestId(uint32_t id)
{
    const cGZWWWOperation *operation = FindOperation(id);
    if (operation == nullptr) return 0;
    const bool isHTTP = operation->mKind == cGZWWWOperation::kHTTP || operation->mKind == cGZWWWOperation::kHTTPOther;
    return isHTTP ? operation->mRequestId : 0;
}

uint32_t cGZWWWSystem::GetFTPRequestId(uint32_t id)
{
    const cGZWWWOperation *operation = FindOperation(id);
    return operation != nullptr && operation->mKind == cGZWWWOperation::kFTP ? operation->mRequestId : 0;
}

// ORIGINAL-BUG: 0x975bb7 the operation's reference to its target is not released, so the target leaks; and an FTP
// download goes on, only its result is dropped.
bool cGZWWWSystem::Cancel(uint32_t id)
{
    const cRZLock lock(&mLock);
    const auto hasId = [id](const cGZWWWOperation &operation) { return operation.mId == id; };
    const auto active = std::find_if(mActive.begin(), mActive.end(), hasId);
    if (active != mActive.end()) { // never a kFile: those are done when their request returns
        if (active->mKind != cGZWWWOperation::kFTP) mHTTPClient->Cancel(active->mRequestId);
        mActive.erase(active);
        return true;
    }
    const auto pending = std::find_if(mPending.begin(), mPending.end(), hasId);
    if (pending == mPending.end()) return false;
    mPending.erase(pending);
    return true;
}

uint32_t cGZWWWSystem::CancelAll()
{
    const cRZLock lock(&mLock);
    std::vector<uint32_t> ids;
    for (const cGZWWWOperation &operation : mActive) ids.push_back(operation.mId);
    for (const cGZWWWOperation &operation : mPending) ids.push_back(operation.mId);
    for (const uint32_t id : ids) Cancel(id);
    mActive.clear();
    mPending.clear();
    return static_cast<uint32_t>(ids.size());
}

bool cGZWWWSystem::IsCached(const cRZString *url)
{
    const cRZLock lock(&mLock);
    return mCache != nullptr && mCache->Contains(url);
}

bool cGZWWWSystem::AddHandler(cIGZWWWProtocolHandler *handler)
{
    handler->AddRef();
    if (!handler->Init()) {
        handler->Release();
        return false;
    }
    mHandlers.push_back(handler);
    return true;
}

void cGZWWWSystem::RemoveHandler(cIGZWWWProtocolHandler *handler)
{
    const auto it = std::find(mHandlers.begin(), mHandlers.end(), handler);
    if (it == mHandlers.end()) return;
    mHandlers.erase(it);
    handler->Shutdown();
    handler->Release();
}

void cGZWWWSystem::RemoveAllHandlers()
{
    for (cIGZWWWProtocolHandler *handler : mHandlers) {
        handler->Shutdown();
        handler->Release();
    }
    mHandlers.clear();
}

cRZHTTPClient *cGZWWWSystem::GetHTTPClient() { return mHTTPClient; }
rzftp::cRZFTPClient *cGZWWWSystem::GetFTPClient() { return mFTPClient; }
NetworkFileCache *cGZWWWSystem::GetCache() { return mCache; }
cRZCookieManager *cGZWWWSystem::GetCookieManager() { return mCookies; }

using Adapters = cGZWWWSystemAdapters;

cGZWWWOperation *__fastcall Adapters::ConstructOperation(cGZWWWOperation *self)
{
    return ::new (self) cGZWWWOperation;
}

void __fastcall Adapters::DestructOperation(cGZWWWOperation *self)
{
    self->cGZWWWOperation::~cGZWWWOperation();
}

cGZWWWSystem *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cGZWWWSystem::~cGZWWWSystem();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cGZWWWSystem));
    return self;
}

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    return self->Self::QueryInterface(riid, out);
}

uint32_t __fastcall Adapters::AddRef(Self *self)
{
    return self->Self::AddRef();
}

bool __fastcall Adapters::DoMessage(Self *self, void *, void *message)
{
    return self->Self::DoMessage(message);
}

uint32_t __fastcall Adapters::LoadFile(Self *self, void *, cRZURL *url, Target *target, uint32_t mode,
                                       uint32_t userData)
{
    return self->Self::LoadFile(url, target, mode, userData);
}

uint32_t __fastcall Adapters::RequestHTTP(Self *self, void *, cRZURL *url, Target *target, uint32_t mode,
                                          uint32_t userData, bool useCache)
{
    return self->Self::RequestHTTP(url, target, mode, userData, useCache);
}

uint32_t __fastcall Adapters::RequestFTP(Self *self, void *, cRZURL *url, Target *target, uint32_t mode,
                                         uint32_t userData)
{
    return self->Self::RequestFTP(url, target, mode, userData);
}

bool __fastcall Adapters::CacheResponse(Self *self, void *, cGZWWWOperation *operation, cRZHTTPTransaction *transaction)
{
    return self->Self::CacheResponse(operation, transaction);
}

bool __fastcall Adapters::GuessMode(Self *self, void *, cRZURL *url, uint32_t *mode)
{
    return self->Self::GuessMode(url, mode);
}

bool __fastcall Adapters::StoreCookies(Self *self, void *, cRZHTTPMessage *response)
{
    return self->Self::StoreCookies(response);
}

bool __fastcall Adapters::OnHTTPProgress(Self *self, void *, cIGZMessage2Standard *message)
{
    return self->Self::OnHTTPProgress(message);
}

bool __fastcall Adapters::OnHTTPDone(Self *self, void *, cIGZMessage2Standard *message)
{
    return self->Self::OnHTTPDone(message);
}

bool __fastcall Adapters::OnFTPProgress(Self *self, void *, cIGZMessage2Standard *message)
{
    return self->Self::OnFTPProgress(message);
}

bool __fastcall Adapters::OnFTPDone(Self *self, void *, cIGZMessage2Standard *message)
{
    return self->Self::OnFTPDone(message);
}

void __fastcall Adapters::NotifyDone(Self *self, void *, Target *target, cGZWWWOperation *operation)
{
    self->Self::NotifyDone(target, operation);
}

void __fastcall Adapters::NotifyProgress(Self *self, void *, Target *target, cGZWWWOperation *operation,
                                         cGZWWWProgress *progress)
{
    self->Self::NotifyProgress(target, operation, progress);
}

bool __fastcall Adapters::Init(Face *face)
{
    return static_cast<Self *>(face)->Self::Init();
}

bool __fastcall Adapters::Shutdown(Face *face)
{
    return static_cast<Self *>(face)->Self::Shutdown();
}

bool __fastcall Adapters::Start(Face *face)
{
    return static_cast<Self *>(face)->Self::Start();
}

void __fastcall Adapters::SetTarget(Face *face, void *, Target *target)
{
    static_cast<Self *>(face)->Self::SetTarget(target);
}

void __fastcall Adapters::SetUserData(Face *face, void *, uint32_t userData)
{
    static_cast<Self *>(face)->Self::SetUserData(userData);
}

bool __fastcall Adapters::GetDirectory(Face *face, void *, cRZString *directory)
{
    return static_cast<Self *>(face)->Self::GetDirectory(directory);
}

bool __fastcall Adapters::SetDirectory(Face *face, void *, const cRZString *directory)
{
    return static_cast<Self *>(face)->Self::SetDirectory(directory);
}

void __fastcall Adapters::SetUseCache(Face *face, void *, bool use)
{
    static_cast<Self *>(face)->Self::SetUseCache(use);
}

void __fastcall Adapters::SetHeaders(Face *face, void *, Headers headers)
{
    static_cast<Self *>(face)->Self::SetHeaders(headers);
}

Adapters::Headers *__fastcall Adapters::GetHeaders(Face *face, void *, Headers *result)
{
    return ::new (result) Headers(static_cast<Self *>(face)->Self::GetHeaders());
}

uint32_t __fastcall Adapters::Request(Face *face, void *, cRZURL *url, Target *target, uint32_t mode,
                                      uint32_t userData, bool useCache)
{
    return static_cast<Self *>(face)->Self::Request(url, target, mode, userData, useCache);
}

uint32_t __fastcall Adapters::RequestText(Face *face, void *, const cRZString *url, Target *target, uint32_t mode,
                                          uint32_t userData, bool useCache)
{
    return static_cast<Self *>(face)->Self::RequestText(url, target, mode, userData, useCache);
}

uint32_t __fastcall Adapters::GetState(Face *face, void *, uint32_t id)
{
    return static_cast<Self *>(face)->Self::GetState(id);
}

cGZWWWOperation *__fastcall Adapters::FindOperation(Face *face, void *, uint32_t id)
{
    return static_cast<Self *>(face)->Self::FindOperation(id);
}

uint32_t __fastcall Adapters::GetHTTPRequestId(Face *face, void *, uint32_t id)
{
    return static_cast<Self *>(face)->Self::GetHTTPRequestId(id);
}

uint32_t __fastcall Adapters::GetFTPRequestId(Face *face, void *, uint32_t id)
{
    return static_cast<Self *>(face)->Self::GetFTPRequestId(id);
}

bool __fastcall Adapters::Cancel(Face *face, void *, uint32_t id)
{
    return static_cast<Self *>(face)->Self::Cancel(id);
}

uint32_t __fastcall Adapters::CancelAll(Face *face)
{
    return static_cast<Self *>(face)->Self::CancelAll();
}

bool __fastcall Adapters::IsCached(Face *face, void *, const cRZString *url)
{
    return static_cast<Self *>(face)->Self::IsCached(url);
}

bool __fastcall Adapters::AddHandler(Face *face, void *, cIGZWWWProtocolHandler *handler)
{
    return static_cast<Self *>(face)->Self::AddHandler(handler);
}

void __fastcall Adapters::RemoveHandler(Face *face, void *, cIGZWWWProtocolHandler *handler)
{
    static_cast<Self *>(face)->Self::RemoveHandler(handler);
}

void __fastcall Adapters::RemoveAllHandlers(Face *face)
{
    static_cast<Self *>(face)->Self::RemoveAllHandlers();
}
