#include "rz/cRZHTTPClient.h"

#include "gz/cRZAutoRefCount.h"
#include "rz/cRZLock.h"
#include "rz/cRZStd.h"

#include <cstring>

#pragma comment(linker, "/alternatename:_cRZNetAddress_Constructor=??0cRZNetAddress@@QAE@GI@Z")
#pragma comment(linker, "/alternatename:_cRZHTTPClient_Constructor=??0cRZHTTPClient@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZHTTPClient_Destructor=??1cRZHTTPClient@@UAE@XZ")
#pragma comment(linker, "/alternatename:_cRZHTTPPing_Constructor=??0cRZHTTPPing@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZHTTPPing_Destructor=??1cRZHTTPPing@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cRZHTTPClient_vftable=??_7cRZHTTPClient@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZHTTPPing_vftable=??_7cRZHTTPPing@@6B@")

namespace {

constexpr uint32_t kUnknownIid = 1;
constexpr const char *kDefaultTempExtension = ".tmp";
constexpr const char *kSourceFile = "C:\\dev\\sims2remaster\\DL\\GZFrame\\Net\\RZNetwork\\source\\RZHTTPClient.cpp";
constexpr uint32_t kLogReceivedLine = 0x70b;
constexpr uint32_t kLogSentLine = 0x71d;
constexpr uint32_t kLogMode = 8;
constexpr int32_t kLogLevel = 5;

// Data on the connection, to the log file (null when that is off) and the report service. `size` -1: a C string.
void LogTransfer(cRZFile *file, uint32_t line, const char *data, uint32_t size)
{
    if (size == 0xffffffff) size = static_cast<uint32_t>(std::strlen(data));
    if (file != nullptr) file->Write(data, size);
    cRZString text;
    text.Append(data, size);
    cRZStd(kLogMode, kSourceFile, line).Report("RZHTTPClient", kLogLevel, "%s", text.ToChar());
}

void CloseLog(cRZFile *log)
{
    if (log == nullptr) return;
    if (log->IsOpen()) log->Close();
    delete log;
}

} // namespace

cRZNetAddress::cRZNetAddress(uint16_t port, uint32_t address)
{
    mFamily = kFamilyInternet;
    Set(port, address);
}

void cRZNetAddress::Set(uint16_t port, uint32_t address)
{
    SetPort(port);
    SetAddress(address);
    ClearPadding();
}

void cRZNetAddress::SetPort(uint16_t port) { mPort = port; }
void cRZNetAddress::SetAddress(uint32_t address) { mAddress = address; }

void cRZNetAddress::SetAddressText(const char *text) { SetAddress(ParseAddress(text)); }
void cRZNetAddress::SetHostName(const char *name) { mHostName.mString = name; }

uint16_t cRZNetAddress::GetPort() const { return mPort; }

uint8_t cRZNetAddress::GetPortByte(int32_t index) const
{
    const uint32_t port = GetPort();
    return reinterpret_cast<const uint8_t *>(&port)[index];
}

uint8_t cRZNetAddress::GetAddressByte(int32_t index) const { return reinterpret_cast<const uint8_t *>(&mAddress)[index]; }

void cRZNetAddress::ClearPadding()
{
    mPadding[0] = 0;
    mPadding[1] = 0;
}

cRZHTTPClient::cRZHTTPClient() : mTempExtension(kDefaultTempExtension) { mNameLookup = new cRZNameLookup; }

cRZHTTPClient::~cRZHTTPClient()
{
    cRZHTTPClient::Shutdown();
    if (mTarget != nullptr) {
        mTarget->Release();
        mTarget = nullptr;
    }
    CloseLog(mReceivedLog);
    CloseLog(mSentLog);
    delete mNameLookup;
}

bool cRZHTTPClient::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cRZHTTPClient::AddRef() { return ++mRefCount; }

uint32_t cRZHTTPClient::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

bool cRZHTTPClient::Init()
{
    mStarted = true;
    return true;
}

bool cRZHTTPClient::Shutdown()
{
    if (!mStarted) return true;
    const cRZLock lock(&mLock);
    if (mWorker != nullptr && mWorker->mRunning) {
        // The worker may let go of the stream as soon as it sees the abort.
        const cRZAutoRefCount<cIGZNetStreamSocket> stream(mWorker->mStream);
        CancelAll();
        DrainStream(stream.Get());
    }
    mStarted = false;
    return true;
}

void cRZHTTPClient::SetTarget(cIGZMessageTarget2 *target)
{
    if (target != nullptr) target->AddRef();
    if (mTarget != nullptr) mTarget->Release();
    mTarget = target;
}

void cRZHTTPClient::SetTempDirectory(const cRZString *directory)
{
    std::string &text = mTempDirectory.mString;
    text = directory->mString;
    if (!text.empty() && text.back() != '\\' && text.back() != '/') text.push_back('\\');
}

void cRZHTTPClient::SetTempExtension(const cRZString *extension) { mTempExtension.mString = extension->mString; }

void cRZHTTPClient::SetTimeout(uint32_t seconds) { mTimeoutSeconds = seconds; }

uint32_t cRZHTTPClient::Request(uint32_t method, const cRZString *url, const cRZString *body, bool bodyIsFile,
                                const rzhttp::HeaderField *headers, uint32_t headerCount, void *userData)
{
    if (method == rzhttp::kMethodPatch || method == rzhttp::kMethodLink || method == rzhttp::kMethodUnlink) return 0;

    auto *message = new cRZHTTPMessage;
    message->AddRef();
    message->mMethod.mString = rzhttp::MethodName(method);
    message->mUrl.mString = url->mString;
    if (method == rzhttp::kMethodPut) {
        if (body == nullptr) {
            message->Release();
            return 0;
        }
        message->mBody = body->mString;
        message->mBodyIsFile = bodyIsFile;
    }
    message->mHeaders.insert(message->mHeaders.end(), headers, headers + headerCount);
    const uint32_t id = Send(message, userData);
    message->Release();
    return id;
}

uint32_t cRZHTTPClient::Send(cRZHTTPMessage *message, void *userData)
{
    if (message == nullptr || message->mMethod.mString.empty() || message->mUrl.mString.empty()) return 0;

    std::vector<rzhttp::HeaderField> &headers = message->mHeaders;
    if (!message->mHeaderText.empty() && headers.empty()) {
        message->ParseHeaders(&message->mHeaderText);
        message->mHeaderText.erase();
    }
    // A first line without a value is the request line of a pasted request; the worker writes its own.
    const uint32_t method = rzhttp::MethodFromString(&message->mMethod);
    if (method != rzhttp::kMethodNone && method != rzhttp::kMethodOptions && !headers.empty() &&
        headers.front().second.empty()) {
        headers.erase(headers.begin());
    }

    message->AddRef(); // for the queue
    cRZHTTPTransaction transaction;
    transaction.mRequest = message;
    transaction.mUserData = userData;
    {
        const cRZLock lock(&mLock);
        transaction.mId = ++mLastRequestId;
        mQueue.push_back(transaction);
    }
    StartWorker();
    return transaction.mId;
}

bool cRZHTTPClient::FindTransaction(uint32_t id, cRZHTTPTransaction **transaction)
{
    const cRZLock lock(&mLock);
    *transaction = nullptr;
    for (cRZHTTPTransaction &waiting : mQueue) {
        if (waiting.mId == id) {
            *transaction = &waiting;
            return true;
        }
    }
    if (mWorker == nullptr || mWorker->mCurrent == nullptr || mWorker->mCurrent->mId != id) return false;
    *transaction = mWorker->mCurrent;
    return true;
}

bool cRZHTTPClient::GetTransaction(uint32_t id, cRZHTTPTransaction *copy)
{
    const cRZLock lock(&mLock);
    cRZHTTPTransaction *transaction = nullptr;
    if (!FindTransaction(id, &transaction)) return false;
    *copy = *transaction;
    return true;
}

bool cRZHTTPClient::Cancel(uint32_t id)
{
    const cRZLock lock(&mLock);
    for (auto it = mQueue.begin(); it != mQueue.end(); ++it) {
        if (it->mId == id) {
            // ORIGINAL-BUG: 0x98e35d the queue's reference to the request is not released, so the message leaks (CancelAll
            // 0x98e28b likewise).
            mQueue.erase(it);
            return true;
        }
    }
    if (mWorker == nullptr || mWorker->mCurrent == nullptr || mWorker->mCurrent->mId != id) return false;
    AbortWorker();
    return true;
}

bool cRZHTTPClient::CancelAll()
{
    const cRZLock lock(&mLock);
    AbortWorker();
    mQueue.clear();
    return true;
}

bool cRZHTTPClient::AbortWorker()
{
    const cRZLock lock(&mLock);
    if (mWorker != nullptr) {
        mWorker->mAbort = true;
        mWorker->mStop = true;
        mWorker = nullptr; // the thread frees it
        if (!mQueue.empty()) StartWorker();
    }
    return true;
}

int32_t cRZHTTPClient::HoldWorker(bool hold)
{
    const cRZLock lock(&mLock);
    if (mWorker == nullptr) return 0;
    mWorker->mHoldCount += hold ? 1 : -1;
    return mWorker->mHoldCount;
}

void cRZHTTPClient::StartWorker()
{
    const cRZLock lock(&mLock);
    if (mWorker == nullptr) {
        mWorker = new cRZHTTPWorker;
        mWorker->mClient = this;
    }
    mWorker->mStop = false;
    if (!mWorker->mRunning) {
        mWorker->mRunning = true;
        AddRef(); // the thread's
        mWorker->mThread.StartRoutine(&WorkerThread, mWorker);
    }
}

void cRZHTTPClient::DrainStream(cIGZNetStreamSocket *stream)
{
    if (stream == nullptr || !stream->GetSocket()->IsOpen()) return;
    stream->CloseDirection(cIGZNetSocket::kSending);
    char buffer[0x400];
    while (stream->IsConnected() && stream->GetSocket()->CanReceive(0)) {
        int32_t size = sizeof buffer;
        if (!stream->Receive(buffer, &size) || size == 0) break;
        LogReceived(buffer, size);
        mBytesReceived += size;
    }
    stream->Close();
}

void cRZHTTPClient::LogReceived(const char *data, uint32_t size)
{
    LogTransfer(mLogToFiles ? mReceivedLog : nullptr, kLogReceivedLine, data, size);
}

void cRZHTTPClient::LogSent(const char *data, uint32_t size)
{
    LogTransfer(mLogToFiles ? mSentLog : nullptr, kLogSentLine, data, size);
}

cRZHTTPPing::cRZHTTPPing() {}
cRZHTTPPing::~cRZHTTPPing() {}

bool cRZHTTPPing::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cRZHTTPPing::AddRef() { return ++mRefCount; }

uint32_t cRZHTTPPing::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

bool cRZHTTPPing::Init()
{
    mStarted = true;
    return true;
}

bool cRZHTTPPing::Shutdown()
{
    if (mStarted) mStarted = false;
    return true;
}

uint32_t cRZHTTPPing::GetValue() { return mValue; }
void cRZHTTPPing::SetValue(uint32_t value) { mValue = value; }

uint32_t __fastcall cRZHTTPClientAdapters::Release(cRZHTTPClient *self) { return self->cRZHTTPClient::Release(); }

cRZHTTPClient *__fastcall cRZHTTPClientAdapters::DeletingDestructor(cRZHTTPClient *self, void *, uint32_t flags)
{
    self->cRZHTTPClient::~cRZHTTPClient();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cRZHTTPClient));
    return self;
}

bool __fastcall cRZHTTPClientAdapters::Shutdown(cRZHTTPClient *self) { return self->cRZHTTPClient::Shutdown(); }

uint32_t __fastcall cRZHTTPPingAdapters::Release(cRZHTTPPing *self) { return self->cRZHTTPPing::Release(); }
