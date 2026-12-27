#include "rz/cRZHTTPFtpClient.h"

#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZLock.h"
#include "rz/cRZMessage2Standard.h"

#pragma comment(linker, "/alternatename:_cRZFTPClient_Constructor=??0cRZFTPClient@rzftp@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZFTPClient_Destructor=??1cRZFTPClient@rzftp@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cRZFTPClient_vftable=??_7cRZFTPClient@rzftp@@6B@")

namespace rzftp {

namespace {

// `to` becomes the directory, closed with a backslash unless it already ends with a separator.
void AssignDirectory(const cRZString &directory, cRZString &to)
{
    std::string &text = to.mString;
    text = directory.mString;
    if (!text.empty() && text.back() != '\\' && text.back() != '/') text.push_back('\\');
}

} // namespace

cRZFTPClient::cRZFTPClient() { mNameLookup = new cRZNameLookup; }

cRZFTPClient::~cRZFTPClient()
{
    Shutdown();
    delete mNameLookup;
}

bool cRZFTPClient::QueryInterface(uint32_t iid, void **out)
{
    if (iid != kIid && iid != 1) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cRZFTPClient::AddRef() { return ++mRefCount; }

uint32_t cRZFTPClient::Release()
{
    if (mRefCount > 1) return --mRefCount;
    Destroy();
    return 0;
}

void cRZFTPClient::Destroy()
{
    Shutdown();
    delete this;
}

bool cRZFTPClient::DoMessage(void *message)
{
    auto *standard = static_cast<cIGZMessage2Standard *>(message);
    if (standard->GetType() != kMessageBytes || mTarget == nullptr) return true;
    if (mWorker == nullptr || mWorker->mCurrent == nullptr) return true;
    cRZTransferProgress progress;
    progress.mBytesDone = standard->GetData2();
    progress.mBytesTotal = standard->GetData3();
    // ORIGINAL-BUG: 0x99580e the percentage is not worked out: 1 throughout, or 50 when the size is not known.
    progress.mPercent = progress.mBytesTotal != 0 ? 1 : 50;
    ReportProgress(mWorker->mCurrent, &progress);
    return true;
}

void cRZFTPClient::ReportProgress(cRZFTPTransfer *transfer, cRZTransferProgress *progress)
{
    if (mTarget == nullptr) return;
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kMessageProgress);
    message->SetVoid1(this);
    message->SetVoid2(progress);
    message->SetVoid3(transfer);
    mTarget->DoMessage(message.Get());
}

bool cRZFTPClient::Start()
{
    mStarted = true;
    return true;
}

bool cRZFTPClient::Shutdown()
{
    if (!mStarted) return true;
    mStarted = false;
    SetTarget(nullptr);
    return true;
}

void cRZFTPClient::SetTarget(cIGZMessageTarget2 *target)
{
    if (target == mTarget) return;
    if (target != nullptr) target->AddRef();
    if (mTarget != nullptr) mTarget->Release();
    mTarget = target;
}

void cRZFTPClient::SetDirectory(const cRZString *directory) { AssignDirectory(*directory, mDirectory); }

uint32_t cRZFTPClient::Download(const cRZString *url, const cRZString *directory, uint32_t userData)
{
    if (url->mString.empty()) return 0;
    cRZFTPTransfer transfer;
    const bool ownDirectory = directory == nullptr || directory->mString.empty();
    AssignDirectory(ownDirectory ? mDirectory : *directory, transfer.mFile);
    transfer.mUrl.mString = url->mString;
    transfer.mUserData = userData;
    {
        const cRZLock lock(&mLock);
        transfer.mId = ++mLastTransferId;
        mQueue.push_back(transfer);
    }
    StartWorker();
    return transfer.mId;
}

void cRZFTPClient::StartWorker()
{
    const cRZLock lock(&mLock);
    if (mWorker == nullptr) {
        mWorker = new cRZFTPWorker;
        mWorker->mClient = this;
    }
    mWorker->mStop = false;
    if (!mWorker->mRunning) {
        mWorker->mRunning = true;
        AddRef(); // the thread's
        mThread.StartRoutine(&WorkerThread, mWorker);
    }
}

} // namespace rzftp

bool __fastcall cRZFTPClientAdapters::DoMessage(rzftp::cRZFTPClient *self, void *, void *message)
{
    return self->rzftp::cRZFTPClient::DoMessage(message);
}

__declspec(noinline) void __fastcall cRZFTPClientAdapters::Destruct(rzftp::cRZFTPClient *self, void *)
{
    self->rzftp::cRZFTPClient::~cRZFTPClient();
}

__declspec(noinline) bool __fastcall cRZFTPClientAdapters::Shutdown(rzftp::cRZFTPClient *self, void *)
{
    return self->rzftp::cRZFTPClient::Shutdown();
}
