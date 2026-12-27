// cRZHTTPClient's worker thread: takes the queued requests one after another, connects, sends, receives the answer and
// tells the client's target. A connection is kept for the next request to the same place where HTTP/1.1 allows it. With
// it, cRZNetAddress's text forms. The rest of the client is in rz/cRZHTTPClient.cpp.
#define _CRT_SECURE_NO_WARNINGS // _vsnprintf, as the original: bounded, and its result tells of a text cut off
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN // winspool.h would rename SetPort
#define _WINSOCK_DEPRECATED_NO_WARNINGS // inet_addr, as the original
#include <winsock2.h>
#include <windows.h>

#include "rz/cRZHTTPClient.h"

#include "game/import_slots.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/PathFileOps.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZHTTPFtpClient.h"
#include "rz/cRZHTTPUrl.h"
#include "rz/cRZLock.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZNetManager.h"
#include "rz/cRZNetSSLManager.h"
#include "rz/cRZThread.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

namespace {

constexpr IatSlot kIatInetAddr = &ts2_rva_d9a6b4;

constexpr const char *kLineEnd = "\r\n";
constexpr const char *kHeadersEnd = "\r\n\r\n";
constexpr size_t kLineEndSize = 2;
constexpr size_t kHeadersEndSize = 4;

constexpr uint32_t kWaitMilliseconds = 1000; // for the socket, before looking at the clock and the worker's flags again
constexpr uint32_t kHoldMicroseconds = 1000000;
constexpr uint32_t kMillisecondsPerSecond = 1000;
constexpr uint16_t kPortHTTP = 80;
constexpr uint16_t kPortHTTPS = 443;
constexpr int32_t kReceiveBufferSize = 0x20000; // asked of the socket
constexpr int32_t kSendBufferSize = 0x8000;
constexpr uint32_t kMaxRedirects = 5;
constexpr uint32_t kMaxBodyInMemory = 0x4000; // a larger one goes to a file
constexpr int32_t kSmallTransfer = 0x800;     // up to this size nobody is told of the progress
constexpr uint32_t kProgressStep = 10;        // percent

// cRZFile::Open's arguments.
constexpr uint32_t kAccessWrite = 2;
constexpr uint32_t kCreateAlways = 3;
constexpr uint32_t kShareRead = 1;

bool IsSuccess(uint32_t code) { return code >= 200 && code < 300; }
bool IsDigit(char c) { return c >= '0' && c <= '9'; }
uint16_t NetworkOrder(uint16_t value) { return static_cast<uint16_t>(value << 8 | value >> 8); }
uint32_t NetworkOrder(uint32_t value)
{
    return value << 24 | (value & 0xff00) << 8 | (value >> 8 & 0xff00) | value >> 24;
}

bool IsInterrupted(const cRZHTTPWorker &worker) { return worker.mAbort || worker.mStop; }

bool IsOverdue(const cRZHTTPClient &client, const cRZHTTPTransaction &transaction)
{
    return transaction.mStartTime + client.mTimeoutSeconds < _time64(nullptr);
}

// Whether to try to receive. OpenSSL may hold data the socket knows nothing of, so a secure connection just tries.
bool HasData(const cRZHTTPWorker &worker)
{
    return worker.mConnectionKind == cRZHTTPClient::kConnectionSecure ||
           worker.mStream->GetSocket()->CanReceive(kWaitMilliseconds);
}

// What one call of the stream's Receive brought.
struct Piece {
    char mData[0x400];
    int32_t mSize = 0;

    bool ReceiveFrom(cRZHTTPClient &client, cIGZNetStreamSocket *stream)
    {
        mSize = sizeof mData;
        if (!stream->Receive(mData, &mSize)) return false;
        if (mSize != 0) {
            client.LogReceived(mData, mSize);
            client.mBytesReceived += mSize;
        }
        return true;
    }
    void AppendTo(std::string &text) const { text.append(mData, mSize); }
};

// Asks for the size, halving it as long as the socket refuses it and it is no less than what the socket has.
template <class Set> void EnlargeBuffer(int32_t current, int32_t wanted, Set set)
{
    for (; current <= wanted; wanted /= 2) {
        if (set(wanted)) return;
    }
}

} // namespace

// ---- cRZNetAddress ----

bool __cdecl cRZNetAddress::IsAddress(const char *text)
{
    return ImportSlot<decltype(&inet_addr), kIatInetAddr>()(text) != kNoAddress;
}

uint32_t __cdecl cRZNetAddress::ParseAddress(const char *text)
{
    const char *end = text;
    while (IsDigit(*end)) ++end;
    if (*end == '\0') return NetworkOrder(static_cast<uint32_t>(std::atoi(text)));
    return *end == '.' ? ImportSlot<decltype(&inet_addr), kIatInetAddr>()(text) : kNoAddress;
}

cRZSocketAddress cRZNetAddress::GetSocketAddress() const
{
    cRZSocketAddress address;
    address.mFamily = mFamily;
    address.mPort = mPort;
    std::memcpy(address.mAddress, &mAddress, sizeof address.mAddress);
    std::memcpy(address.mPadding, mPadding, sizeof address.mPadding);
    return address;
}

void cRZNetAddress::SetSocketAddress(const cRZSocketAddress &address)
{
    mFamily = address.mFamily;
    mPort = address.mPort;
    std::memcpy(&mAddress, address.mAddress, sizeof mAddress);
    std::memcpy(mPadding, address.mPadding, sizeof mPadding);
}

// ---- The request ----

int __cdecl rzhttp::FormatText(std::string *text, const char *format, ...)
{
    char buffer[0x400];
    va_list arguments;
    va_start(arguments, format);
    const int length = _vsnprintf(buffer, sizeof buffer, format, arguments);
    va_end(arguments);
    if (length < 0 || length >= static_cast<int>(sizeof buffer)) text->erase();
    else text->assign(buffer, length);
    return length;
}

bool cRZHTTPClient::FormatRequest(cRZHTTPMessage *request)
{
    const uint32_t method = rzhttp::MethodFromString(&request->mMethod);
    if (method == rzhttp::kMethodNone) return false;

    cRZURL url(&request->mUrl);
    const std::string &host = url.GetHost()->mString;
    std::string &text = request->mHeaderText;
    text = request->mMethod.mString;
    if (!mProxyHost.mString.empty()) {
        // ORIGINAL-BUG: 0x98dd4a the request line is the one a proxy wants, but the worker (0x99159e) connects to the host
        // itself, never to the proxy.
        request->RemoveHeader(rzhttp::kHeaderHost, 0);
        text += " http://" + host;
        if (url.GetPort() != 0) {
            std::string port;
            rzhttp::FormatText(&port, ":%u", url.GetPort());
            text += port;
        }
    } else {
        text += method == rzhttp::kMethodOptions ? " *" : " ";
        // ORIGINAL-BUG: 0x98dd4a the field has no port, and after a redirection it is still the first host's.
        const std::string name = rzhttp::HeaderName(rzhttp::kHeaderHost);
        if (!request->GetHeaderByName(&name, nullptr, 0)) request->mHeaders.emplace_back(name, host);
    }
    if (method != rzhttp::kMethodOptions) {
        // ORIGINAL-BUG: 0x98dd4a the fragment ("#top") is the client's own business; it is sent all the same.
        for (const cRZString *part : {url.GetPath(), url.GetParams(), url.GetQuery(), url.GetFragment()}) {
            text += part->mString;
        }
    }
    text += " HTTP/1.1";
    text += kLineEnd;
    for (const auto &[name, value] : request->mHeaders) text += name + ": " + value + kLineEnd;
    text += kLineEnd;
    return true;
}

// ---- The connection ----

uint32_t cRZHTTPClient::ConnectionKind(cRZURL *url)
{
    switch (url->GetKind()) {
    case cRZURL::kHttps: return kConnectionSecure;
    case cRZURL::kHttp: return kConnectionPlain;
    default: return url->GetPort() == kPortHTTPS ? kConnectionSecure : kConnectionPlain;
    }
}

bool cRZHTTPClient::CreateStream(cRZURL *url, cIGZNetStreamSocket **stream)
{
    *stream = nullptr;
    if (url->GetKind() == cRZURL::kHttps) {
        cRZAutoRefCount<cIGZNetSSLManager> manager;
        QueryServiceInto<cRZNetSSLManager::kServiceId, cIGZNetSSLManager::kIidAlternate>(manager.AsPPVoid());
        cIGZNetStreamSSLSocket *socket = manager.Get() != nullptr ? manager->CreateSocket() : nullptr;
        if (socket != nullptr) {
            *stream = socket->GetStreamSocket(); // with the reference CreateSocket gave
            (*stream)->GetSocket()->Init();
        }
    } else {
        cRZAutoRefCount<cIGZNetManager> manager;
        QueryServiceInto<cRZNetManager::kServiceId, cIGZNetManager::kIidAlternate>(manager.AsPPVoid());
        cIGZNetSocket *socket = manager.Get() != nullptr ? manager->CreateSocket(cIGZNetManager::kStreamSocket) : nullptr;
        if (socket != nullptr) {
            void *face = nullptr;
            if (socket->QueryInterface(cIGZNetStreamSocket::kIid, &face)) {
                *stream = static_cast<cIGZNetStreamSocket *>(face);
                (*stream)->GetSocket()->Init();
            }
            socket->Release();
        }
    }
    return *stream != nullptr;
}

void cRZHTTPClient::CloseStream(cIGZNetStreamSocket *stream)
{
    if (stream == nullptr) return;
    DrainStream(stream);
    stream->GetSocket()->Shutdown();
    stream->Release();
}

// ---- The response ----

uint32_t cRZHTTPClient::ReadHeaders(cRZHTTPWorker *worker, cRZHTTPMessage *response, cRZHTTPTransaction *transaction,
                                    bool skipInformational)
{
    std::string &text = response->mHeaderText;
    const auto receiveHeader = [&] {
        while (text.find(kHeadersEnd) == std::string::npos) {
            if (IsInterrupted(*worker)) return false;
            if (IsOverdue(*this, *transaction)) {
                transaction->mStatus = cRZHTTPTransaction::kStatusTimedOut;
                return false;
            }
            if (!HasData(*worker) && worker->mStream->IsConnected()) continue;
            Piece piece;
            if (!piece.ReceiveFrom(*this, worker->mStream)) return false;
            piece.AppendTo(text);
        }
        return true;
    };

    uint32_t code = 0;
    bool passedOver = true;
    while (passedOver && !IsInterrupted(*worker)) {
        code = 0;
        if (!receiveHeader()) break;
        const size_t end = text.find(kHeadersEnd) + kHeadersEndSize;
        response->mBody = text.substr(end);
        text.erase(end);
        response->ParseHeaders(&text);
        code = response->GetStatusCode();
        // ORIGINAL-BUG: 0x990e09 the next header's fields join the first one's, so the code stays the 1xx.
        passedOver = skipInformational && code >= 100 && code < 200;
        if (passedOver) {
            text = response->mBody;
            response->mBody.erase();
        }
    }
    if (code != 0 && !IsInterrupted(*worker)) return code;
    if (IsInterrupted(*worker)) transaction->mStatus = cRZHTTPTransaction::kStatusAborted;
    worker->mAbort = false;
    return 0;
}

namespace {

// Receives a response's body into the message, or into a file once it gets large (the message then has the file's name).
class BodyReader {
public:
    BodyReader(cRZHTTPClient &client, cRZHTTPWorker &worker, cRZHTTPMessage &response, cRZHTTPTransaction &transaction,
               int32_t length)
        : mClient(client), mWorker(worker), mResponse(response), mTransaction(transaction), mLength(length)
    {
    }

    void ReadPlain(std::string &excess);
    void ReadChunked();
    uint32_t Finish(); // closes the file; the size

private:
    bool IsOverdue()
    {
        if (!::IsOverdue(mClient, mTransaction)) return false;
        mTransaction.mStatus = cRZHTTPTransaction::kStatusTimedOut;
        return true;
    }
    bool Receive(Piece &piece) { return piece.ReceiveFrom(mClient, mWorker.mStream); }
    void ReportProgress() { mClient.ReportProgress(&mTransaction, mSize, mLength, &mLastPercent); }

    bool Write(const char *data, uint32_t size);
    bool WriteReceived(const char *data, uint32_t size); // and goes over to a file when that makes it too large
    bool MoveToFile();
    void DropLineEnd(); // the last two bytes written
    void Discard();

    cRZHTTPClient &mClient;
    cRZHTTPWorker &mWorker;
    cRZHTTPMessage &mResponse;
    cRZHTTPTransaction &mTransaction;
    const int32_t mLength;
    cRZFile mFile;
    uint32_t mSize = 0; // 0 in the end when it failed
    uint32_t mLastPercent = 0;
};

bool BodyReader::Write(const char *data, uint32_t size)
{
    if (mResponse.mBodyIsFile) return mFile.Write(data, size);
    mResponse.mBody.append(data, size);
    return true;
}

bool BodyReader::WriteReceived(const char *data, uint32_t size)
{
    if (!Write(data, size)) return false;
    return mResponse.mBodyIsFile || mResponse.mBody.size() <= kMaxBodyInMemory || MoveToFile();
}

bool BodyReader::MoveToFile()
{
    cRZString path, extension;
    cRZURL url(&mTransaction.mRequest->mUrl);
    ExtensionOf(url.GetPath(), &extension);
    extension.mString += mClient.mTempExtension.mString;
    if (!rzhttp::MakeBodyFile(&mClient.mTempDirectory, &extension, &path)) return false;
    mResponse.mBodyIsFile = true;
    mFile.SetPath(path);
    const bool moved = mFile.Open(kAccessWrite, kCreateAlways, kShareRead) &&
                       mFile.Write(mResponse.mBody.data(), static_cast<uint32_t>(mResponse.mBody.size()));
    mResponse.mBody = path.mString;
    return moved;
}

void BodyReader::DropLineEnd()
{
    if (mResponse.mBodyIsFile) {
        mFile.SeekToPosition(mFile.Position() - static_cast<int32_t>(kLineEndSize));
        mFile.SetLength(mFile.Position());
    } else {
        mResponse.mBody.resize(mResponse.mBody.size() - kLineEndSize);
    }
}

void BodyReader::Discard()
{
    mResponse.mBodyIsFile = false;
    mResponse.mBody.erase();
    mSize = 0;
}

void BodyReader::ReadPlain(std::string &excess)
{
    // The header's last piece may have brought some of the body, or all of it.
    mSize = static_cast<uint32_t>(mResponse.mBody.size());
    ReportProgress();
    if (mLength < static_cast<int32_t>(mSize)) {
        // ORIGINAL-BUG: 0x990380 what is too much stays in the body as well.
        // DEVIATION(ub-fix): 0x990380 a negative length reads what is in memory before the body.
        excess = mResponse.mBody.substr((std::max)(mLength, 0));
        return;
    }
    uint32_t left = mLength - mSize;
    while (left != 0 && !IsInterrupted(mWorker)) {
        if (IsOverdue()) {
            mSize = 0;
            return;
        }
        if (!HasData(mWorker)) {
            if (mWorker.mStream->IsConnected()) continue;
            mSize = 0;
            return;
        }
        Piece piece;
        if (!Receive(piece)) {
            if (mLength != cRZHTTPClient::kUntilClosed) Discard();
            return;
        }
        if (piece.mSize == 0) continue;
        auto size = static_cast<uint32_t>(piece.mSize);
        if (size > left) {
            excess.assign(piece.mData + left, size - left);
            size = left;
        }
        const bool written = WriteReceived(piece.mData, size);
        mSize += size;
        left -= size;
        ReportProgress();
        if (!written) {
            Discard();
            return;
        }
    }
}

void BodyReader::ReadChunked()
{
    enum class Expect { kSizeLine, kData, kTrailer };
    Expect expected = Expect::kSizeLine;
    uint32_t left = 0; // of the chunk, with the line end after it
    std::string pending = mResponse.mBody; // received, but not looked at
    mResponse.mBody.erase();

    while (!IsInterrupted(mWorker)) {
        if (IsOverdue() || !mWorker.mStream->IsConnected()) {
            mSize = 0;
            return;
        }
        Piece piece;
        if (expected == Expect::kSizeLine) {
            const size_t end = pending.find(kLineEnd);
            if (end == std::string::npos) {
                if (HasData(mWorker) && Receive(piece)) piece.AppendTo(pending);
                continue;
            }
            const size_t digits = pending.find_first_not_of("0123456789abcdefABCDEF");
            const uint32_t size = std::strtoul(pending.substr(0, digits).c_str(), nullptr, 16);
            // DEVIATION(ub-fix): 0x990380 a chunk of 2 GB or more makes the size to receive negative.
            if (digits == 0 || size > INT32_MAX - kLineEndSize) {
                mSize = 0;
                return;
            }
            if (size == 0) {
                pending.erase(0, end); // the line end stays: with no trailer, it and the next one are the end
                expected = Expect::kTrailer;
            } else {
                pending.erase(0, end + kLineEndSize);
                left = static_cast<uint32_t>(size + kLineEndSize);
                expected = Expect::kData;
            }
        } else if (expected == Expect::kData) {
            if (!pending.empty()) {
                const auto size = (std::min)(static_cast<uint32_t>(pending.size()), left);
                Write(pending.data(), size);
                pending.erase(0, size);
                mSize += size;
                left -= size;
                if (left == 0) {
                    DropLineEnd();
                    mSize -= kLineEndSize;
                    expected = Expect::kSizeLine;
                }
                ReportProgress();
                if (left == 0) continue;
            }
            if (!HasData(mWorker)) continue;
            if (!Receive(piece)) {
                Discard();
                return;
            }
            if (piece.mSize == 0) continue;
            const auto size = (std::min)(static_cast<uint32_t>(piece.mSize), left);
            const bool written = WriteReceived(piece.mData, size);
            mSize += size;
            left -= size;
            if (left == 0) {
                // ORIGINAL-BUG: 0x990380 a body that could not be written goes unnoticed at the end of a chunk.
                DropLineEnd();
                mSize -= kLineEndSize;
                pending.assign(piece.mData + size, piece.mSize - size);
                expected = Expect::kSizeLine;
                ReportProgress();
            } else if (!written) {
                Discard();
                return;
            }
        } else {
            if (pending.find(kHeadersEnd) != std::string::npos) return;
            if (!HasData(mWorker)) continue;
            if (!Receive(piece)) {
                Discard();
                return;
            }
            piece.AppendTo(pending);
        }
    }
}

uint32_t BodyReader::Finish()
{
    if (IsInterrupted(mWorker)) {
        mWorker.mAbort = false;
        Discard();
        mTransaction.mStatus = cRZHTTPTransaction::kStatusAborted;
    }
    if (mFile.IsOpen()) {
        mFile.Close();
        if (mSize == 0) PathDelete(&mFile.mPath);
    }
    return mSize;
}

} // namespace

uint32_t cRZHTTPClient::ReadBody(cRZHTTPWorker *worker, cRZHTTPMessage *response, std::string *excess,
                                 cRZHTTPTransaction *transaction, int32_t length, bool chunked)
{
    excess->erase();
    BodyReader reader(*this, *worker, *response, *transaction, length);
    if (chunked) reader.ReadChunked();
    else if (length != 0) reader.ReadPlain(*excess);
    mBodyBytesReceived = reader.Finish();
    return mBodyBytesReceived;
}

void cRZHTTPClient::Requeue(cRZHTTPTransaction *transaction)
{
    ++transaction->mAttempts;
    transaction->mProgress = 0;
    transaction->mStatus = cRZHTTPTransaction::kStatusQueued;
    const cRZLock lock(&mLock);
    mQueue.push_front(*transaction);
}

uint32_t cRZHTTPClient::HandleAnswer(cRZHTTPWorker *, cRZHTTPTransaction *transaction, uint32_t method, uint32_t code,
                                     std::string *, bool)
{
    if (IsSuccess(code)) {
        transaction->mStatus = cRZHTTPTransaction::kStatusDone;
        return kAnswered;
    }
    const bool isGet = method == rzhttp::kMethodGet || method == rzhttp::kMethodHead;
    const bool isPost = method == rzhttp::kMethodPost;
    if (!isGet && !isPost && method != rzhttp::kMethodPut) {
        transaction->mStatus = cRZHTTPTransaction::kStatusRefused;
        return kAnswered;
    }

    cRZHTTPMessage *request = transaction->mRequest;
    const bool isRedirection = (isGet || isPost) && code >= 300 && code <= 303;
    if (isRedirection && request != nullptr && request->mRedirects < kMaxRedirects) {
        cRZString location;
        // ORIGINAL-BUG: 0x98e903 for a POST the new place is looked for in the request, where it never is, so its
        // redirections are errors.
        cRZHTTPMessage *source = isGet ? transaction->mResponse : request;
        if (source->GetHeader(rzhttp::kHeaderLocation, &location.mString, 0)) {
            if (isGet && rzurl::IsRelative(&location)) {
                cRZURL url(&request->mUrl);
                url.Resolve(&location, &request->mUrl);
                location.mString = url.mText.mString;
            }
            // ORIGINAL-BUG: 0x98e965 for a relative redirect, mOriginalUrl is saved after resolving mUrl, so it holds the resolved URL.
            if (request->mRedirects == 0) request->mOriginalUrl.mString = request->mUrl.mString;
            ++request->mRedirects;
            request->mUrl.mString = location.mString;
            if (isGet) request->mHeaderText.erase(); // to be written anew
            Requeue(transaction);
            return kRequeued;
        }
    }
    transaction->mStatus = code == 401 ? cRZHTTPTransaction::kStatusUnauthorized : cRZHTTPTransaction::kStatusRefused;
    return kAnswered;
}

// ---- What the target is told ----

namespace {

cRZAutoRefCount<cRZMessage2Standard> MakeMessage(uint32_t type, cRZHTTPClient *client, cRZHTTPTransaction *transaction)
{
    cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(type);
    message->SetVoid1(client);
    message->SetVoid3(transaction);
    return message;
}

} // namespace

bool cRZHTTPClient::Complete(cRZHTTPTransaction *transaction)
{
    cRZHTTPMessage *request = transaction->mRequest;
    cRZHTTPMessage *response = transaction->mResponse;
    if (response != nullptr) {
        response->mMethod.mString = request->mMethod.mString;
        response->mUrl.mString = request->mUrl.mString;
        response->mOriginalUrl.mString = request->mOriginalUrl.mString;
        response->mRedirects = request->mRedirects;
    }
    const std::string &method = request->mMethod.mString;
    if (method == "GET") transaction->mDownloadSize = mBodyBytesReceived;
    else if (method == "POST" || method == "PUT") transaction->mUploadSize = mBodyBytesSent;

    transaction->mProgress = 100;
    if (mTarget != nullptr) {
        const auto message = MakeMessage(kMessageDone, this, transaction);
        message->SetData2(transaction->mStatus == cRZHTTPTransaction::kStatusDone);
        mTarget->DoMessage(message.Get());
    }
    request->Release();
    if (response != nullptr) response->Release();
    return true;
}

void cRZHTTPClient::Notify(uint32_t type, cRZHTTPClient *sender, void *value, cRZHTTPTransaction *transaction)
{
    if (mTarget == nullptr) return;
    const cRZAutoRefCount<cRZHTTPClient> held(sender); // the target may let go of it
    const auto message = MakeMessage(type, sender, transaction);
    message->SetVoid2(value);
    mTarget->DoMessage(message.Get());
}

bool cRZHTTPClient::ReportProgress(cRZHTTPTransaction *transaction, uint32_t done, int32_t total, uint32_t *lastPercent)
{
    if (mTarget == nullptr || total <= kSmallTransfer) return false;
    cRZTransferProgress progress{done, static_cast<uint32_t>(total), 50};
    if (total == kUntilClosed) progress.mBytesTotal = 0; // not known: half done, all the time
    // ORIGINAL-BUG: 0x98ed2a the product overflows from 43 MB on, and the percentage starts again.
    else progress.mPercent = (std::min)(done * 100 / progress.mBytesTotal, 100u);
    if (progress.mPercent - *lastPercent < kProgressStep) return false;
    Notify(kMessageProgress, this, &progress, transaction);
    *lastPercent = progress.mPercent;
    return true;
}

// ---- The thread ----

namespace {

// What the worker keeps from one request to the next, and how it works one through.
class HTTPSession {
public:
    HTTPSession(cRZHTTPClient &client, cRZHTTPWorker &worker) : mClient(client), mWorker(worker) {}

    // Whether the transaction is over; else it is at the front of the queue again.
    bool Process(cRZHTTPTransaction &transaction);

private:
    enum class Outcome { kAnswered, kFailed, kRequeued };

    Outcome Exchange(cRZHTTPTransaction &transaction, bool &closeAfterwards);
    bool IsConnectedTo(const cRZString &host, uint16_t port, uint32_t kind) const;
    uint32_t Connect(cRZURL &url, const cRZString &host, uint16_t port, uint32_t kind); // a cRZHTTPTransaction::Status
    bool OpenConnection();
    Outcome Send(cRZHTTPTransaction &transaction);
    // How many bytes of body to read, as ReadBody takes it. True when there is one.
    bool ExpectBody(cRZHTTPMessage &response, uint32_t method, uint32_t code, int32_t &length, bool &chunked,
                    bool &closeAfterwards) const;

    // A connection kept from the request before may have been closed by the server meanwhile, so a request that fails
    // on one is tried again.
    Outcome RetryOrFail(cRZHTTPTransaction &transaction);
    static Outcome Fail(cRZHTTPTransaction &transaction, uint32_t status)
    {
        transaction.mStatus = status;
        return Outcome::kFailed;
    }
    void Disconnect()
    {
        mHost.mString.erase();
        mPort = 0;
        mClient.DrainStream(mWorker.mStream);
    }

    cRZHTTPClient &mClient;
    cRZHTTPWorker &mWorker;
    cRZString mHost; // connected to; empty: to none
    uint16_t mPort = 0;
    cRZNetAddress mAddress{0, 0};
    bool mKeepAlive = true; // the last server speaks HTTP/1.1 (so may the first)
    std::string mReceived;  // while the request was still being sent
    // ORIGINAL-BUG: 0x99159e never set back, so after a first upload the progress of the next is not told of.
    uint32_t mUploadPercent = 0;
};

HTTPSession::Outcome HTTPSession::RetryOrFail(cRZHTTPTransaction &transaction)
{
    const uint32_t status = transaction.mStatus;
    if (status == cRZHTTPTransaction::kStatusTimedOut || status == cRZHTTPTransaction::kStatusAborted) {
        return Outcome::kFailed;
    }
    if (!mKeepAlive || transaction.mAttempts >= cRZHTTPTransaction::kMaxAttempts) {
        return Fail(transaction, cRZHTTPTransaction::kStatusTransferFailed);
    }
    mClient.Requeue(&transaction);
    Disconnect();
    return Outcome::kRequeued;
}

bool HTTPSession::IsConnectedTo(const cRZString &host, uint16_t port, uint32_t kind) const
{
    cIGZNetStreamSocket *stream = mWorker.mStream;
    return mKeepAlive && stream != nullptr && stream->GetSocket()->IsOpen() && stream->IsConnected() &&
           mWorker.mConnectionKind == kind && mPort == port && _stricmp(host.ToChar(), mHost.ToChar()) == 0;
}

uint32_t HTTPSession::Connect(cRZURL &url, const cRZString &host, uint16_t port, uint32_t kind)
{
    mClient.DrainStream(mWorker.mStream);
    if (mWorker.mStream == nullptr || mWorker.mConnectionKind != kind) {
        // ORIGINAL-BUG: 0x99159e a stream of the other kind is dropped without its release.
        if (!mClient.CreateStream(&url, &mWorker.mStream)) return cRZHTTPTransaction::kStatusNoStream;
    }

    if (cRZNetAddress::IsAddress(host.ToChar())) {
        mAddress.SetAddressText(host.ToChar());
    } else {
        uint32_t address;
        if (mClient.mNameLookup->Lookup(&host, nullptr, nullptr, &address) != cRZNameLookup::kFound) {
            return cRZHTTPTransaction::kStatusUnknownHost;
        }
        mAddress.SetAddress(address);
    }
    mHost.mString = host.mString;
    mPort = port;
    mWorker.mConnectionKind = kind;
    if (port == 0) port = kind == cRZHTTPClient::kConnectionSecure ? kPortHTTPS : kPortHTTP;
    mAddress.SetPort(NetworkOrder(port));

    cRZAutoRefCount<cIGZNetStreamSSLSocket> secure;
    if (mWorker.mStream->QueryInterface(cIGZNetStreamSSLSocket::kIid, secure.AsPPVoid())) secure->SetPeerName(&mHost);
    return OpenConnection() ? cRZHTTPTransaction::kStatusDone : cRZHTTPTransaction::kStatusNotConnected;
}

bool HTTPSession::OpenConnection()
{
    cIGZNetStreamSocket *stream = mWorker.mStream;
    cIGZNetSocket *socket = stream->GetSocket();
    if (!socket->Open()) return false;

    int32_t size = 0;
    if (!socket->GetReceiveBufferSize(&size)) size = kReceiveBufferSize;
    EnlargeBuffer(size, kReceiveBufferSize, [socket](int32_t wanted) { return socket->SetReceiveBufferSize(wanted); });
    if (!socket->GetSendBufferSize(&size)) size = kSendBufferSize;
    EnlargeBuffer(size, kSendBufferSize, [socket](int32_t wanted) { return socket->SetSendBufferSize(wanted); });
    const auto timeout = static_cast<int32_t>(mClient.mTimeoutSeconds * kMillisecondsPerSecond);
    socket->SetReceiveTimeout(timeout);
    socket->SetSendTimeout(timeout);

    const cRZSocketAddress anyAddress = cRZNetAddress(0, 0).GetSocketAddress();
    if (!socket->BindTo(&anyAddress)) return false;
    mAddress.SetHostName(mHost.ToChar());
    const cRZSocketAddress address = mAddress.GetSocketAddress();
    bool connected = false;
    stream->ConnectTo(&address, &connected, 0);
    return connected;
}

HTTPSession::Outcome HTTPSession::Send(cRZHTTPTransaction &transaction)
{
    // ORIGINAL-BUG: 0x99159e of a body that is a file (mBodyIsFile), the file's name is sent.
    const std::string text = transaction.mRequest->mHeaderText + transaction.mRequest->mBody;
    cIGZNetStreamSocket *stream = mWorker.mStream;
    size_t sent = 0;
    auto size = static_cast<int32_t>(text.size());
    mClient.mBodyBytesSent = 0;
    mReceived.erase();
    while (size != 0 && !IsInterrupted(mWorker)) {
        if (IsOverdue(mClient, transaction)) return Fail(transaction, cRZHTTPTransaction::kStatusTimedOut);
        if (stream->GetSocket()->CanSend(kWaitMilliseconds) || !stream->IsConnected()) {
            // ORIGINAL-BUG: 0x99159e a socket that takes nothing for now (size 0) ends the loop: the rest is never sent.
            if (!stream->Send(text.data() + sent, &size, 0)) return RetryOrFail(transaction);
            if (size != 0) {
                mClient.LogSent(text.data() + sent, size);
                mClient.mBodyBytesSent += size;
                const size_t headerEnd = text.find(kHeadersEnd, sent);
                if (headerEnd != std::string::npos && headerEnd - sent < static_cast<size_t>(size)) {
                    mClient.mBodyBytesSent -= static_cast<uint32_t>(headerEnd + kHeadersEndSize);
                }
                sent += size;
                mClient.mBytesSent += size;
                size = static_cast<int32_t>(text.size() - sent);
                mClient.ReportProgress(&transaction, static_cast<uint32_t>(sent), static_cast<int32_t>(text.size()),
                                       &mUploadPercent);
            }
        }
        if (stream->GetSocket()->CanReceive(0)) {
            Piece piece;
            if (!piece.ReceiveFrom(mClient, stream)) return RetryOrFail(transaction);
            piece.AppendTo(mReceived);
        }
    }
    return mWorker.mAbort ? Outcome::kFailed : Outcome::kAnswered;
}

bool HTTPSession::ExpectBody(cRZHTTPMessage &response, uint32_t method, uint32_t code, int32_t &length, bool &chunked,
                             bool &closeAfterwards) const
{
    std::string value;
    length = response.GetHeader(rzhttp::kHeaderContentLength, &value, 0) ? std::atoi(value.c_str()) : 0;
    chunked = response.GetHeader(rzhttp::kHeaderTransferEncoding, &value, 0) && value == "chunked";
    // ORIGINAL-BUG: 0x99159e the answer to a HEAD has the length but no body, so that request fails.
    if (length != 0 || chunked) return true;

    // Without a length the body goes on until the server closes the connection; if it means to keep it, there is none.
    if (response.GetHeader(rzhttp::kHeaderConnection, &value, 0)) {
        if (!value.starts_with("close")) return false;
        closeAfterwards = true;
    }
    if ((method != rzhttp::kMethodGet && method != rzhttp::kMethodPost) || !IsSuccess(code)) return false;
    length = cRZHTTPClient::kUntilClosed;
    return true;
}

HTTPSession::Outcome HTTPSession::Exchange(cRZHTTPTransaction &transaction, bool &closeAfterwards)
{
    cRZHTTPMessage *request = transaction.mRequest;
    cRZURL url(&request->mUrl);
    const cRZString host(url.GetHost()->mString);
    const auto port = static_cast<uint16_t>(url.GetPort());
    const uint32_t kind = mClient.ConnectionKind(&url);

    if (request->mHeaderText.empty() && !mClient.FormatRequest(request)) {
        return Fail(transaction, cRZHTTPTransaction::kStatusBadRequest);
    }
    // DEVIATION(ub-fix): 0x99159e for a request that has its header text already, the method is what an earlier request
    // left in the variable, or nothing.
    const uint32_t method = rzhttp::MethodFromString(&request->mMethod);

    if (!IsConnectedTo(host, port, kind)) {
        const uint32_t status = Connect(url, host, port, kind);
        if (status != cRZHTTPTransaction::kStatusDone) return Fail(transaction, status);
    }
    const Outcome sending = Send(transaction);
    if (sending != Outcome::kAnswered) return sending;

    const cRZAutoRefCount<cRZHTTPMessage> response(new cRZHTTPMessage);
    response->mHeaderText = mReceived;
    const uint32_t code = mClient.ReadHeaders(&mWorker, response.Get(), &transaction, false);
    if (code == 0) return RetryOrFail(transaction);

    int32_t major, minor;
    response->GetVersion(&major, &minor);
    mKeepAlive = major > 1 || (major == 1 && minor != 0);

    int32_t length;
    bool chunked;
    if (ExpectBody(*response.Get(), method, code, length, chunked, closeAfterwards)) {
        const uint32_t size = mClient.ReadBody(&mWorker, response.Get(), &mReceived, &transaction, length, chunked);
        mReceived.erase();
        // ORIGINAL-BUG: 0x99159e a chunked body, or one until the connection closes, that is empty counts as a failure.
        if (size == 0) return RetryOrFail(transaction);
    }

    // ORIGINAL-BUG: 0x99159e the response that redirected the request is still there, and leaks.
    transaction.mResponse = response.Get();
    transaction.mResponse->AddRef();
    if (mClient.HandleAnswer(&mWorker, &transaction, method, code, &mReceived, mKeepAlive) == cRZHTTPClient::kRequeued) {
        Disconnect();
        return Outcome::kRequeued;
    }
    return Outcome::kAnswered;
}

bool HTTPSession::Process(cRZHTTPTransaction &transaction)
{
    bool closeAfterwards = false;
    Outcome outcome = Exchange(transaction, closeAfterwards);
    if (outcome == Outcome::kRequeued) return false;

    if (IsInterrupted(mWorker)) {
        mWorker.mAbort = false;
        transaction.mStatus = cRZHTTPTransaction::kStatusAborted;
        outcome = Outcome::kFailed;
    }
    if (outcome == Outcome::kFailed) Disconnect();
    else if (closeAfterwards) mClient.DrainStream(mWorker.mStream);

    if (mWorker.mStop) { // cancelled: nobody is told
        transaction.mRequest->Release();
        if (transaction.mResponse != nullptr) transaction.mResponse->Release();
    } else {
        mClient.Complete(&transaction);
    }
    return true;
}

} // namespace

uint32_t cRZHTTPClient::Run(cRZHTTPWorker *worker)
{
    HTTPSession session(*this, *worker);
    cRZHTTPTransaction transaction; // one for all requests: mCurrent points at it
    bool requeued = false;          // the request is taken up again, even by a worker that is to stop

    const cRZLock lock(&mLock); // but for the work itself, and the waiting
    while (requeued || !worker->mStop) {
        mLock.Unlock();
        const bool isOnHold = worker->mHoldCount > 0;
        if (isOnHold) cRZThread::SleepMicroseconds(kHoldMicroseconds);
        mLock.Lock();
        if (isOnHold) {
            requeued = false;
            continue;
        }
        if (mQueue.empty()) break;
        transaction = mQueue.front();
        mQueue.pop_front();
        worker->mCurrent = &transaction;
        transaction.mStartTime = static_cast<uint32_t>(_time64(nullptr));
        mLock.Unlock();
        requeued = !session.Process(transaction);
        if (!requeued) worker->mCurrent = nullptr;
        mLock.Lock();
    }
    // ORIGINAL-BUG: 0x99159e when this worker was given up (AbortWorker), mWorker may be the next one already. The client
    // then forgets it: it cannot be cancelled, and runs beside the one the next request starts.
    mWorker = nullptr;
    CloseStream(worker->mStream);
    worker->mStream = nullptr;
    delete worker;
    return 0;
}

uint32_t __stdcall cRZHTTPClient::WorkerThread(void *data)
{
    auto *worker = static_cast<cRZHTTPWorker *>(data);
    cRZHTTPClient *client = worker->mClient;
    const uint32_t result = client->Run(worker);
    client->Release();
    return result;
}
