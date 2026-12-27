#include "rz/cRZFTPClientLowLevel.h"

#include "app/SplitPath.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZFile.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZNameLookup.h"
#include "rz/cRZThread.h"

#include <cstdlib>
#include <cstring>
#include <ctime>
#include <utility>

#pragma comment(linker, "/alternatename:_cRZFTPClientLowLevel_Constructor=??0cRZFTPClientLowLevel@rzftp@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cRZFTPClientLowLevel_vftable=??_7cRZFTPClientLowLevel@rzftp@@6B@")

namespace rzftp {

namespace {

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kMillisecondsPerSecond = 1000;
constexpr int32_t kListenBacklog = 5;
constexpr size_t kPathPartSize = 260; // of SplitPath's results

// The commands' texts.
constexpr const char *kUserFormat = "USER %s\r\n";
constexpr const char *kPasswordFormat = "PASS %s\r\n";
constexpr const char *kAccountFormat = "ACCT %s\r\n";
constexpr const char *kSystemText = "SYST\r\n";
constexpr const char *kQuitText = "QUIT\r\n";
constexpr const char *kPortFormat = "PORT %d,%d,%d,%d,%d,%d\r\n";
constexpr const char *kRetrieveFormat = "RETR %s\r\n";

// Who logs in when nobody else is named.
constexpr const char *kDefaultUser = "anonymous";
constexpr const char *kDefaultPassword = "user";

constexpr uint32_t kCodeDigits = 3; // of a reply. A '-' after them: more lines follow

// cRZFile::Open's arguments.
constexpr uint32_t kAccessWrite = 2;
constexpr uint32_t kOpenOrCreate = 3; // an old file keeps its content
constexpr uint32_t kShareRead = 1;

bool IsLineEndOrSpace(char c) { return c == '\n' || c == '\r' || c == ' '; }

bool OpenAndBind(cRZNetStreamSocket &socket)
{
    if (socket.IsOpen()) return true;
    if (!socket.Open()) return false;
    const cRZSocketAddress anyAddress = cRZNetAddress(0, 0).GetSocketAddress();
    if (socket.BindTo(&anyAddress)) return true;
    socket.Close();
    return false;
}

bool CloseIfOpen(cRZNetStreamSocket &socket)
{
    if (socket.IsOpen()) socket.Close();
    return true;
}

} // namespace

void __cdecl FileNameOf(const std::string *path, std::string *name)
{
    char base[kPathPartSize];
    char extension[kPathPartSize];
    appbase::SplitPath(path->c_str(), nullptr, nullptr, base, extension);
    *name = base;
    *name += extension;
}

cRZFTPClientLowLevel::cRZFTPClientLowLevel() : mUser(kDefaultUser), mPassword(kDefaultPassword) {}

cRZFTPClientLowLevel::~cRZFTPClientLowLevel() { Shutdown(); }

bool cRZFTPClientLowLevel::QueryInterface(uint32_t iid, void **out)
{
    if (iid != kUnknownIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cRZFTPClientLowLevel::AddRef() { return ++mRefCount; }

uint32_t cRZFTPClientLowLevel::Release()
{
    if (mRefCount > 1) return --mRefCount;
    Destroy();
    return 0;
}

void cRZFTPClientLowLevel::Destroy()
{
    Shutdown();
    delete this;
}

bool cRZFTPClientLowLevel::Init()
{
    mInitialized = true;
    return true;
}

bool cRZFTPClientLowLevel::Shutdown()
{
    if (!mInitialized) return true;
    mInitialized = false;
    SetTarget(nullptr);
    if (mState != kDisconnected) Disconnect(true);
    CloseControl();
    CloseListener();
    CloseData();
    mState = kDisconnected;
    mUnused228 = 0;
    mReceivedSize = 0;
    mCommand = kCommandNone;
    mConnectStep = kConnectNone;
    mTransferStep = kTransferNone;
    return true;
}

void cRZFTPClientLowLevel::SetTarget(cIGZMessageTarget2 *target)
{
    if (target == mTarget) return;
    if (target != nullptr) target->AddRef();
    if (mTarget != nullptr) mTarget->Release();
    mTarget = target;
}

void cRZFTPClientLowLevel::SetTimeout(uint32_t seconds) { mTimeout = seconds * kMillisecondsPerSecond; }

void cRZFTPClientLowLevel::SetAddress(uint32_t address, uint16_t port)
{
    mHost.mString.erase();
    mAddress.SetPort(port != 0 ? port : mPort);
    mAddress.SetAddress(address);
}

void cRZFTPClientLowLevel::NoteStartTime() { mStartTime = static_cast<uint32_t>(_time64(nullptr)); }

void cRZFTPClientLowLevel::Notify(uint32_t type, uint32_t data1, void *void1, uint32_t data2, void *void2, uint32_t data3,
                                  void *void3)
{
    if (mTarget == nullptr) return;
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(type);
    message->SetData1(data1);
    message->SetData2(data2);
    message->SetData3(data3);
    if (void1 != nullptr) message->SetVoid1(void1);
    if (void2 != nullptr) message->SetVoid2(void2);
    if (void3 != nullptr) message->SetVoid3(void3);
    mTarget->DoMessage(message.Get());
}

// ---- The sockets ----

bool cRZFTPClientLowLevel::OpenControl() { return OpenAndBind(mControl); }
bool cRZFTPClientLowLevel::OpenData() { return OpenAndBind(mData); }

bool cRZFTPClientLowLevel::OpenListener()
{
    if (mListener.IsOpen()) return true;
    if (!mListener.Open()) return false;
    cRZSocketAddress address = cRZNetAddress(0, 0).GetSocketAddress();
    mControl.GetLocalAddress(&address);
    address.mPort = 0; // any
    if (mListener.BindTo(&address) && mListener.Listen(kListenBacklog)) return true;
    mListener.Close();
    return false;
}

bool cRZFTPClientLowLevel::CloseControl() { return CloseIfOpen(mControl); }
bool cRZFTPClientLowLevel::CloseListener() { return CloseIfOpen(mListener); }
bool cRZFTPClientLowLevel::CloseData() { return CloseIfOpen(mData); }

// ---- Commands and replies ----

bool cRZFTPClientLowLevel::SendCommand(const cRZString *command)
{
    if (mState == kDisconnected) return false;
    const std::string &text = command->mString;
    uint32_t sent = 0;
    while (sent < text.size()) {
        // ORIGINAL-BUG: 0x997ebb what a socket did not take at first is not what is sent next: that is the whole text again.
        auto size = static_cast<int32_t>(text.size());
        if (!mControl.Send(text.data(), &size, 0)) return false;
        sent += size;
    }
    return true;
}

bool cRZFTPClientLowLevel::SendCommandText()
{
    const cRZString command(mCommandText);
    return SendCommand(&command);
}

bool cRZFTPClientLowLevel::ReadReplyLine(int32_t *category, int32_t *code, bool *isLast)
{
    *isLast = false;
    const void *lineFeed;
    while ((lineFeed = std::memchr(mReceived, '\n', mReceivedSize)) == nullptr) {
        // ORIGINAL-BUG: 0x997cd6 a line that fills the buffer never ends, and neither does this loop: it receives 0 bytes.
        auto size = static_cast<int32_t>(sizeof mReceived - mReceivedSize);
        if (!mControl.CanReceive(mTimeout) || !mControl.Receive(mReceived + mReceivedSize, &size)) return false;
        mReceivedSize += size;
    }

    const auto length = static_cast<uint32_t>(static_cast<const char *>(lineFeed) - mReceived);
    uint32_t trimmed = length + 1;
    while (trimmed != 0 && IsLineEndOrSpace(mReceived[trimmed - 1])) mReceived[--trimmed] = '\0';
    // What is cleared here, but for the line feed, stays part of the text.
    if (trimmed == 0) mReply.erase();
    else mReply.assign(mReceived, length);
    mReceivedSize -= length + 1;
    std::memmove(mReceived, mReceived + length + 1, mReceivedSize);

    // ORIGINAL-BUG: 0x997cd6 in the lines between those the text may be anything, but each counts as a reply of its own, and as
    // the last when it has no '-' there. In a line of fewer than three characters that place still has an earlier line's.
    // With fewer than kCodeDigits characters text[kCodeDigits] is past size(), but within the string's own buffer of 16.
    char *const text = mReply.data();
    const char separator = std::exchange(text[kCodeDigits], '\0');
    *code = std::atoi(text);
    text[kCodeDigits] = separator;
    *category = *code / 100;
    *isLast = separator != '-';
    return true;
}

bool cRZFTPClientLowLevel::ReadReply(int32_t *category, int32_t *code)
{
    bool isLast;
    do {
        if (!ReadReplyLine(category, code, &isLast)) return false;
    } while (*category == kReplyStarted || !isLast);
    return true;
}

bool cRZFTPClientLowLevel::ParseSystem(const cRZString *reply)
{
    static constexpr struct {
        const char *mText;
        ServerSystem mSystem;
    } kSystems[] = {
        {"Windows_NT", kSystemWindowsNT}, {"WINDOWS NT Type: L8", kSystemWindowsNTTypeL8},
        {"UNIX", kSystemUnix},            {"MultiNet", kSystemMultiNet},
        {"VMS", kSystemVMS},              {"PC Type: L8", kSystemPC},
    };
    for (const auto &system : kSystems) {
        if (reply->mString.find(system.mText) == std::string::npos) continue;
        mServerSystem = system.mSystem;
        return true;
    }
    return false;
}

// ---- Connecting ----

bool cRZFTPClientLowLevel::FindHost()
{
    if (!OpenControl()) return false;
    if (mHost.mString.empty()) {
        if (mAddress.mAddress == 0) return false;
    } else {
        if (cRZNetAddress::IsAddress(mHost.ToChar())) {
            mAddress.SetAddress(cRZNetAddress::ParseAddress(mHost.ToChar()));
        } else {
            cRZNameLookup lookup;
            mConnectStep = kConnectLookup;
            uint32_t address;
            if (lookup.Lookup(mHost.ToChar(), nullptr, nullptr, &address) == cRZNameLookup::kNotFound) return false;
            mAddress.SetAddress(address);
        }
        mHost.mString.erase();
    }
    if (mAddress.GetPort() == 0) mAddress.SetPort(mPort);
    return true;
}

bool cRZFTPClientLowLevel::ConnectControl()
{
    mConnectStep = kConnectSocket;
    const cRZSocketAddress address = mAddress.GetSocketAddress();
    bool connected = false;
    return mControl.ConnectTo(&address, &connected, mTimeout) && connected;
}

cRZFTPClientLowLevel::Login cRZFTPClientLowLevel::LogIn()
{
    int32_t category = 0;
    int32_t code = 0;
    cRZString command;
    const auto exchange = [&](ConnectStep step) {
        mConnectStep = step;
        return SendCommand(&command) && ReadReply(&category, &code);
    };

    // ORIGINAL-BUG: 0x99785a a server that greets with a refusal (421: too many users) is taken at its word only at USER.
    mConnectStep = kConnectGreeting;
    if (!ReadReply(&category, &code)) return Login::kBroken;

    command.Sprintf(kUserFormat, mUser.ToChar());
    if (!exchange(kConnectUser)) return Login::kBroken;
    if (category >= kReplyFailed) return Login::kRefused;
    if (category == kReplyMoreWanted) {
        command.Sprintf(kPasswordFormat, mPassword.ToChar());
        if (!exchange(kConnectPassword)) return Login::kBroken;
        if (category >= kReplyFailed) return Login::kRefused;
        if (category == kReplyMoreWanted) {
            command.Sprintf(kAccountFormat, mAccount.ToChar());
            if (!exchange(kConnectAccount)) return Login::kBroken;
            if (category != kReplyDone) return Login::kRefused;
        }
    }

    // ORIGINAL-BUG: 0x99785a a server need not know SYST, but one that does not is left.
    command.mString = kSystemText;
    if (!exchange(kConnectSystem)) return Login::kBroken;
    if (category != kReplyDone) return Login::kRefused;
    const cRZString reply(mReply);
    ParseSystem(&reply);
    return Login::kAccepted;
}

bool cRZFTPClientLowLevel::Connect()
{
    bool connected = false;
    if (mState == kDisconnected && !mUser.mString.empty()) {
        if (GoesToThread()) {
            // ORIGINAL-BUG: 0x99785a in this state the thread's own call refuses to connect. GetFile's thread fares no better.
            mState = kBusy;
            mCommand = kCommandConnect;
            mAsyncRunning = true;
            StartAsync();
            return true;
        }
        mState = kConnecting;
        mConnectStep = kConnectOpening;
        if (!FindHost()) {
            mState = kDisconnected;
            mConnectStep = kConnectNone;
        } else if (ConnectControl()) {
            // ORIGINAL-BUG: 0x99785a a login the server refuses counts as connected, though the connection is closed.
            const Login login = LogIn();
            connected = login != Login::kBroken;
            if (login == Login::kAccepted) {
                mState = kIdle;
                mConnectStep = kConnectNone;
                mCurrentDirectory.erase();
                mMode = kModeText;
            } else {
                Disconnect(true);
            }
        }
        // ORIGINAL-BUG: 0x99785a when the server cannot be reached, the state stays kConnecting: only Disconnect or Shutdown
        // makes another attempt possible.
    }
    Notify(kMessageConnected, 0, this, 0, nullptr, connected, nullptr);
    mAsyncRunning = false;
    return connected;
}

bool cRZFTPClientLowLevel::Disconnect(bool force)
{
    if (mState == kDisconnected) return true;
    if (GoesToThread() && !force) {
        mAsyncRunning = true;
        mState = kBusy;
        mCommand = kCommandConnect; // ORIGINAL-BUG: 0x994d55 not kCommandDisconnect
        StartAsync();
        return true;
    }
    mState = kDisconnecting;
    mCommandText = kQuitText;
    int32_t category;
    int32_t code;
    if (SendCommandText()) ReadReply(&category, &code);
    CloseData();
    CloseListener();
    CloseControl();
    mState = kDisconnected;
    Notify(kMessageDisconnected, 0, this, 0, nullptr, 1, nullptr);
    if (!force) mAsyncRunning = false;
    return true;
}

bool cRZFTPClientLowLevel::Disconnect() { return Disconnect(false); }

// ---- Files ----

bool cRZFTPClientLowLevel::EnterWantedMode()
{
    if (mMode == mWantedMode) return true;
    mTransferStep = kTransferMode;
    const uint32_t mode = mWantedMode == kModeDefault ? kModeImage : mWantedMode;
    if (mode == kModeText) mCommandText = "TYPE A\r\n";
    else if (mode == kModeEBCDIC) mCommandText = "TYPE E\r\n";
    else mCommandText = "TYPE I\r\n";
    if (!SendCommandText()) return false;
    mTransferStep = kTransferReply;
    int32_t category;
    int32_t code;
    if (!ReadReply(&category, &code) || category != kReplyDone) return false;
    mMode = mode;
    return true;
}

bool cRZFTPClientLowLevel::RequestFile()
{
    mTransferStep = kTransferPort;
    cRZSocketAddress listening = cRZNetAddress(0, 0).GetSocketAddress();
    mListener.GetLocalAddress(&listening);
    cRZNetAddress address;
    address.SetSocketAddress(listening);
    rzhttp::FormatText(&mCommandText, kPortFormat, address.GetAddressByte(0), address.GetAddressByte(1),
                       address.GetAddressByte(2), address.GetAddressByte(3), address.GetPortByte(0), address.GetPortByte(1));
    if (!SendCommandText()) return false;
    mTransferStep = kTransferReply;
    int32_t category;
    int32_t code;
    if (!ReadReply(&category, &code) || category != kReplyDone) return false;

    mTransferStep = kTransferFile;
    rzhttp::FormatText(&mCommandText, kRetrieveFormat, mRemotePath.c_str());
    if (!SendCommandText()) return false;
    mTransferStep = kTransferReply;
    bool isLast;
    do {
        if (!ReadReplyLine(&category, &code, &isLast)) return false;
    } while (!isLast);
    // ORIGINAL-BUG: 0x9968a4 the server's connection is waited for without a limit: a server that announces the file and never
    // connects keeps the thread for good.
    // ORIGINAL-BUG: 0x9968a4 the socket that OpenData opened is never closed: mData forgets it for the accepted one.
    bool accepted = false;
    return category == kReplyStarted && mListener.AcceptInto(&mData, &accepted) && accepted;
}

bool cRZFTPClientLowLevel::ReceiveFile()
{
    CloseListener();
    const cRZString path(mLocalPath);
    cRZFile file;
    file.SetPath(path);
    if (!file.Open(kAccessWrite, kOpenOrCreate, kShareRead)) {
        CloseData();
        return false;
    }
    file.SeekToPosition(0);
    file.SetLength(0);

    // ORIGINAL-BUG: 0x9968a4 the file counts as complete when the server falls silent or the connection breaks, too.
    bool written = true;
    uint32_t total = 0;
    uint32_t lastReported = 0;
    while (mData.CanReceive(mTimeout)) {
        auto size = static_cast<int32_t>(mBuffer.size());
        if (!mData.Receive(mBuffer.data(), &size) || size == 0) break;
        written = file.Write(mBuffer.data(), size);
        if (!written) break;
        mBytesTransferred += size;
        total += size;
        if (mTarget != nullptr && total >= lastReported + kProgressStep) {
            lastReported = total - total % kProgressStep;
            Notify(kMessageBytes, 0, this, lastReported, nullptr, 0, nullptr);
        }
    }
    file.Close();
    if (!written) return false;

    CloseData();
    mTransferStep = kTransferReply;
    int32_t category;
    int32_t code;
    return ReadReply(&category, &code) && category == kReplyDone;
}

bool cRZFTPClientLowLevel::GetFile(const cRZString *remotePath, const cRZString *localPath)
{
    if (mState != kIdle) {
        mAsyncRunning = false;
        return false;
    }
    if (GoesToThread()) {
        mAsyncRunning = true;
        mState = kBusy;
        mCommand = kCommandGetFile;
        mArgument.mString = remotePath->mString;
        mLocalArgument = localPath;
        StartAsync();
        return true;
    }
    mState = kBusy;
    mCommand = kCommandGetFile;
    mTransferStep = kTransferOpening;
    mBytesTransferred = 0;
    NoteStartTime();
    mRemotePath = remotePath->mString;
    if (localPath == nullptr) {
        FileNameOf(&mRemotePath, &mLocalPath);
    } else {
        mLocalPath = localPath->mString;
        std::string name;
        FileNameOf(&mLocalPath, &name);
        if (name.empty()) {
            FileNameOf(&mRemotePath, &name);
            mLocalPath += name;
        }
    }

    const bool received = OpenListener() && OpenData() && EnterWantedMode() && RequestFile() && ReceiveFile();
    mAsyncRunning = false;
    mState = kIdle;
    mCommand = kCommandNone;
    mTransferStep = kTransferNone;
    CloseListener();
    CloseData();
    Notify(kMessageFileDone, 0, this, 0, nullptr, received, nullptr);
    return received;
}

// ---- The thread of mAsync ----

void cRZFTPClientLowLevel::StartAsync()
{
    cRZThread thread; // the running one goes on without it
    thread.StartRoutine(&RunCommand, this);
}

uint32_t __stdcall cRZFTPClientLowLevel::RunCommand(void *connection)
{
    auto *self = static_cast<cRZFTPClientLowLevel *>(connection);
    switch (self->mCommand) {
    case kCommandConnect: self->Connect(); break;
    case kCommandDisconnect: self->Disconnect(); break;
    case kCommandGetFile: self->GetFile(&self->mArgument, self->mLocalArgument); break;
    }
    return 0;
}

} // namespace rzftp

__declspec(noinline) void __fastcall cRZFTPClientLowLevelAdapters::Destruct(rzftp::cRZFTPClientLowLevel *self, void *)
{
    self->rzftp::cRZFTPClientLowLevel::~cRZFTPClientLowLevel();
}

__declspec(noinline) bool __fastcall cRZFTPClientLowLevelAdapters::Shutdown(rzftp::cRZFTPClientLowLevel *self, void *)
{
    return self->rzftp::cRZFTPClientLowLevel::Shutdown();
}
