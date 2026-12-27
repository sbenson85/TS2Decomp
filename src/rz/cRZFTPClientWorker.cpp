// cRZFTPClient's worker thread: takes the queued transfers one after another, brings each file over a connection of its own and
// tells the client's target. The rest of the client is in rz/cRZHTTPFtpClient.cpp.
#include "rz/cRZHTTPFtpClient.h"

#include "gz/cRZAutoRefCount.h"
#include "rz/cRZFTPClientLowLevel.h"
#include "rz/cRZHTTPUrl.h"
#include "rz/cRZLock.h"
#include "rz/cRZMessage2Standard.h"

#include <ctime>
#include <string>

namespace rzftp {

namespace {

constexpr uint32_t kHoldMicroseconds = 1000000;

bool IsInterrupted(const cRZFTPWorker &worker) { return worker.mAbort || worker.mStop; }

bool FindHost(cRZNameLookup &names, const cRZString &host, cRZNetAddress &address)
{
    if (cRZNetAddress::IsAddress(host.ToChar())) {
        address.SetAddressText(host.ToChar());
        return true;
    }
    uint32_t found;
    if (names.Lookup(&host, nullptr, nullptr, &found) != cRZNameLookup::kFound) return false;
    address.SetAddress(found);
    return true;
}

// Brings the file; how that went is in the transfer's status.
void Fetch(cRZFTPClient &client, const cRZFTPWorker &worker, cRZURL &url, cRZFTPTransfer &transfer)
{
    cRZNetAddress address(0, 0);
    if (!FindHost(*client.mNameLookup, *url.GetHost(), address)) {
        transfer.mStatus = cRZFTPTransfer::kStatusUnknownHost;
        return;
    }
    address.SetPort(NetworkOrder(static_cast<uint16_t>(url.GetPort())));

    // ORIGINAL-BUG: 0x998616 the user and the password of "ftp://user:password@host/file" are not used: it is always anonymous.
    cRZFTPClientLowLevel connection;
    connection.Init();
    connection.SetTarget(&client);
    connection.mAsync = false;
    connection.SetTimeout(client.mTimeoutSeconds);
    connection.SetMode(cRZFTPClientLowLevel::kModeImage);
    connection.SetAddress(address.mAddress, address.GetPort());
    if (!IsInterrupted(worker) && connection.Connect() && !IsInterrupted(worker)) {
        const cRZString *path = url.GetPath();
        std::string name;
        FileNameOf(&path->mString, &name);
        std::string &file = transfer.mFile.mString;
        if (file.empty()) file = client.mDirectory.mString;
        file += name;
        const bool received = connection.GetFile(path, &transfer.mFile);
        connection.Disconnect();
        if (received) transfer.mStatus = cRZFTPTransfer::kStatusDone;
    }
    connection.Shutdown();
}

} // namespace

cRZFTPTransfer::~cRZFTPTransfer() = default;

cRZFTPTransfer &cRZFTPTransfer::operator=(const cRZFTPTransfer &other)
{
    mId = other.mId;
    mStatus = other.mStatus;
    mUrl.mString = other.mUrl.mString;
    mFile.mString = other.mFile.mString;
    mStartTime = other.mStartTime;
    mProgress = other.mProgress;
    mUserData = other.mUserData;
    return *this;
}

uint32_t cRZFTPClient::Run(cRZFTPWorker *worker)
{
    cRZFTPTransfer transfer; // one for all: mCurrent points at it
    for (;;) {
        while (!worker->mStop && worker->mHoldCount > 0) cRZThread::SleepMicroseconds(kHoldMicroseconds);
        mLock.Lock();
        if (worker->mStop || mQueue.empty()) break;
        transfer = mQueue.front();
        mQueue.pop_front();
        worker->mCurrent = &transfer;
        transfer.mStartTime = static_cast<uint32_t>(_time64(nullptr));
        mLock.Unlock();

        cRZURL url(&transfer.mUrl);
        if (url.GetKind() == cRZURL::kFtp) Fetch(*this, *worker, url, transfer);
        if (IsInterrupted(*worker)) {
            worker->mAbort = false;
            transfer.mStatus = cRZFTPTransfer::kStatusAborted;
        }
        if (!worker->mStop) Complete(&transfer);
        worker->mCurrent = nullptr;
    }
    // DEVIATION(ub-fix): 0x998616 lets the lock go between finding the queue empty and deleting the worker. A Download at that
    // moment starts a second thread on it, which then reads freed memory. Here both ways out hold the lock, so mStop is
    // tested again after Lock (the original only tests it before, 0x99893e), and mRunning = false (0x99894a), which nobody could
    // see any more, is left out.
    mWorker = nullptr;
    delete worker;
    mLock.Unlock();
    return 0;
}

bool cRZFTPClient::Complete(cRZFTPTransfer *transfer)
{
    transfer->mProgress = 100;
    ReportDone(transfer);
    return true;
}

void cRZFTPClient::ReportDone(cRZFTPTransfer *transfer)
{
    if (mTarget == nullptr) return;
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kMessageDone);
    message->SetVoid1(this);
    message->SetData2(transfer->mStatus == cRZFTPTransfer::kStatusDone);
    message->SetVoid3(transfer);
    mTarget->DoMessage(message.Get());
}

uint32_t __stdcall cRZFTPClient::WorkerThread(void *data)
{
    auto *worker = static_cast<cRZFTPWorker *>(data);
    cRZFTPClient *client = worker->mClient;
    const uint32_t result = client->Run(worker);
    client->Release();
    return result;
}

} // namespace rzftp
