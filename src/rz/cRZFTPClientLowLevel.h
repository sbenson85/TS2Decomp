#pragma once
// cRZFTPClientLowLevel (0xb1c bytes; RVAs 1.18.0.187): one FTP connection. It logs in, brings files and leaves again, telling a
// target of each. cRZFTPClient's worker thread makes one for every transfer.
//
// The class can do more than the game asks of it: with mAsync set, a call only starts a thread that makes the same call again,
// and further commands (upload, directories, renaming and so on: 0x996ed5, 0x995d9c, 0x99666a, 0x995f1d, 0x9974aa, 0x9958fd,
// 0x996125, 0x995a48, 0x995bf2) are reached from that thread's routine alone. Nothing sets mAsync, so those are left out.
//
// misc/ClassesRound3.h has slots 2 to 4 under the same name with a partial layout, and their hooks; the namespace keeps the two
// apart until that one is dropped for this class.
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZHTTPClient.h" // cRZNetAddress
#include "rz/cRZNetSocket.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace rzftp {

constexpr uint16_t NetworkOrder(uint16_t value) { return static_cast<uint16_t>(value << 8 | value >> 8); }

// 0x995881 (__cdecl): the file name in `path`, with its extension.
void __cdecl FileNameOf(const std::string *path, std::string *name);

class cRZFTPClientLowLevel : public cIGZUnknown {
public:
    static constexpr uint32_t kVTable = 0xe5d720; // the game's
    static const void *OwnVTable();

    // To the target: void 1 is this connection.
    static constexpr uint32_t kMessageFileDone = 0x5738692e;     // data 3: whether it is all there
    static constexpr uint32_t kMessageBytes = 0x5738692f;        // data 2: the bytes so far, in steps of kProgressStep
    static constexpr uint32_t kMessageConnected = 0x57386938;    // data 3: whether it worked
    static constexpr uint32_t kMessageDisconnected = 0x57386939; // data 3: 1
    static constexpr uint32_t kProgressStep = 0x4000;

    enum State : uint32_t { kDisconnected = 0, kConnecting = 1, kIdle = 2, kDisconnecting = 3, kBusy = 4 };
    enum Command : uint32_t { kCommandNone = 100, kCommandConnect = 101, kCommandDisconnect = 102, kCommandGetFile = 104 };
    // How far Connect and GetFile have got. Nothing reads them.
    enum ConnectStep : uint32_t {
        kConnectNone = 400,
        kConnectOpening = 401,
        kConnectLookup = 402,
        kConnectSocket = 403,
        kConnectGreeting = 404,
        kConnectUser = 405,
        kConnectPassword = 406,
        kConnectAccount = 407,
        kConnectSystem = 408,
    };
    enum TransferStep : uint32_t {
        kTransferNone = 500,
        kTransferOpening = 501,
        kTransferMode = 502,
        kTransferPort = 503,
        kTransferFile = 504,
        kTransferReply = 507,
    };
    enum Mode : uint32_t { kModeDefault = 200, kModeText = 201, kModeEBCDIC = 202, kModeImage = 203 };
    // What the server runs on, by its answer to SYST.
    enum ServerSystem : uint32_t {
        kSystemUnix = 310,
        kSystemMultiNet = 311,
        kSystemVMS = 312,
        kSystemWindowsNT = 314,
        kSystemWindowsNTTypeL8 = 315,
        kSystemPC = 317,
    };
    // The first digit of a reply's code.
    enum ReplyCategory : int32_t { kReplyStarted = 1, kReplyDone = 2, kReplyMoreWanted = 3, kReplyFailed = 4 };

    static constexpr uint16_t kPortFTP = 21;

    cRZFTPClientLowLevel(); // 0x994814
    cRZFTPClientLowLevel(const cRZFTPClientLowLevel &) = delete;
    cRZFTPClientLowLevel &operator=(const cRZFTPClientLowLevel &) = delete;

    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, folded 0x1b945c
    uint32_t AddRef() override;                             // slot 1, folded 0x148fb0
    uint32_t Release() override;                            // slot 2, 0x997ea6
    virtual ~cRZFTPClientLowLevel();                        // slot 3, 0x994c3e (the body 0x994ad5)
    virtual void Destroy();                                 // slot 4, 0x99766b

    bool Init();     // 0x997847: always true
    bool Shutdown(); // 0x998514: lets the target go, then disconnects. Always true

    void SetTarget(cIGZMessageTarget2 *target);          // 0x9981fc
    void SetTimeout(uint32_t seconds);                   // 0x998336: for each wait on the server
    void SetMode(uint32_t mode) { mWantedMode = mode; }  // folded 0x1eeb80 (not hooked)
    void SetAddress(uint32_t address, uint16_t port);    // 0x998238: network order; port 0: mPort. Forgets mHost

    // 0x99785a: connects to mHost (or mAddress when that is empty) and logs in.
    bool Connect();
    // 0x994d55: also with a transfer under way, or when the server does not answer. `force`: here and now, even with mAsync.
    // Always true.
    bool Disconnect(bool force);
    bool Disconnect(); // 0x994d4d: not forced
    // 0x9968a4: brings a file from the server. A null `localPath`: to its name in the current directory; without a file name: to
    // its name there.
    bool GetFile(const cRZString *remotePath, const cRZString *localPath);

    // The control connection.
    bool SendCommand(const cRZString *command); // 0x997ebb: the text with its line end
    // 0x997e63: skips the lines that announce another reply. The code, and its first digit (ReplyCategory).
    bool ReadReply(int32_t *category, int32_t *code);
    bool ReadReplyLine(int32_t *category, int32_t *code, bool *isLast); // 0x997cd6: into mReply
    bool ParseSystem(const cRZString *reply); // 0x998277: into mServerSystem. Whether it is one of those above

    // Open and bound; true too when it is open already.
    bool OpenControl();  // 0x998344
    bool OpenListener(); // 0x998440: to the address the control connection has
    bool OpenData();     // 0x9983c2
    bool CloseControl();  // 0x998593: always true, as the other two
    bool CloseListener(); // 0x9985d5
    bool CloseData();     // 0x9985b4

    void NoteStartTime(); // 0x998228
    // 0x998021: tells the target, if there is one. A pointer goes in the place of the number, unless it is null.
    void Notify(uint32_t type, uint32_t data1, void *void1, uint32_t data2, void *void2, uint32_t data3, void *void3);

    void StartAsync();                                    // 0x99571a: RunCommand on a thread of its own
    static uint32_t __stdcall RunCommand(void *connection); // 0x9989a1: mCommand, with the arguments kept

private:
    enum class Login { kBroken, kRefused, kAccepted };

    bool GoesToThread() const { return mAsync && !mAsyncRunning && mTarget != nullptr; }
    bool FindHost();       // opens the control socket and has the address in mAddress
    bool ConnectControl();
    Login LogIn();
    bool SendCommandText(); // mCommandText
    bool EnterWantedMode();
    bool RequestFile(); // has the server connect to mListener and send mRemotePath
    bool ReceiveFile(); // into mLocalPath

public:
    uint32_t mRefCount = 0; // +0x004
    // +0x008, unused: the constructor (0x994814) clears it and nothing reads it.
    uint32_t mUnused8 = 0;
    uint32_t mServerSystem = kSystemUnix;  // +0x00c
    uint32_t mWantedMode = kModeImage;     // +0x010
    uint32_t mMode = kModeText;            // +0x014 the server's
    // +0x018, unused: the constructor (0x994814) clears it and nothing reads it.
    bool mUnused18 = false;
    uint32_t mStartTime = 0;               // +0x01c of the transfer, seconds since 1970
    uint32_t mTimeout = 15000;             // +0x020 milliseconds
    uint32_t mBytesTransferred = 0;        // +0x024
    cIGZMessageTarget2 *mTarget = nullptr; // +0x028 counted
    cRZString mUser;                       // +0x02c
    cRZString mPassword;                   // +0x04c
    cRZString mAccount;                    // +0x06c
    uint16_t mPort = NetworkOrder(kPortFTP); // +0x08c
    cRZString mHost;                       // +0x090 a name, or an address in numbers; empty once it is in mAddress
    cRZNetAddress mAddress{0, 0};          // +0x0b0
    cRZNetStreamSocket mControl;           // +0x0e0
    cRZNetStreamSocket mListener;          // +0x14c the server connects to it to send a file
    cRZNetStreamSocket mData;              // +0x1b8
    bool mInitialized = false;             // +0x224
    // +0x228, unused: the constructor and Shutdown (0x998514) clear it and nothing reads it.
    uint32_t mUnused228 = 0;
    uint32_t mState = kDisconnected;       // +0x22c
    uint32_t mCommand = kCommandNone;      // +0x230
    uint32_t mConnectStep = kConnectNone;  // +0x234
    uint32_t mTransferStep = kTransferNone; // +0x238
    std::string mCommandText;              // +0x23c
    std::string mLocalPath;                // +0x254
    std::string mRemotePath;               // +0x26c
    std::string mBuffer = std::string(0x800, '\0'); // +0x284 of the data connection
    std::string mReply;                    // +0x29c the last line
    char mReceived[0x800] = {};            // +0x2b4 from the control connection, not yet read as lines
    uint32_t mReceivedSize = 0;            // +0xab4
    // +0xab8 the server's current directory, from the quoted path of its answer to PWD (0x995f1d, one of the commands
    // left out); Connect (0x99785a) empties it.
    std::string mCurrentDirectory;
    bool mAsync = false;                   // +0xad0 Connect, Disconnect and GetFile leave the work to a thread
    bool mAsyncRunning = false;            // +0xad1
    // What the thread is to work with.
    cRZString mArgument;                   // +0xad4
    cRZString mSecondArgument;             // +0xaf4 of the commands left out
    const cRZString *mLocalArgument = nullptr; // +0xb14
    // +0xb18 the list the directory listing goes to (0x996125, the command 0x6f, one of those left out), kept for the
    // thread.
    uint32_t mListingArgument = 0;
};
static_assert(sizeof(cRZFTPClientLowLevel) == 0xb1c, "cRZFTPClientLowLevel size");
static_assert(offsetof(cRZFTPClientLowLevel, mServerSystem) == 0xc && offsetof(cRZFTPClientLowLevel, mTarget) == 0x28 &&
                  offsetof(cRZFTPClientLowLevel, mPort) == 0x8c && offsetof(cRZFTPClientLowLevel, mAddress) == 0xb0 &&
                  offsetof(cRZFTPClientLowLevel, mControl) == 0xe0 && offsetof(cRZFTPClientLowLevel, mListener) == 0x14c &&
                  offsetof(cRZFTPClientLowLevel, mData) == 0x1b8 && offsetof(cRZFTPClientLowLevel, mInitialized) == 0x224 &&
                  offsetof(cRZFTPClientLowLevel, mState) == 0x22c && offsetof(cRZFTPClientLowLevel, mCommandText) == 0x23c &&
                  offsetof(cRZFTPClientLowLevel, mBuffer) == 0x284 && offsetof(cRZFTPClientLowLevel, mReceived) == 0x2b4 &&
                  offsetof(cRZFTPClientLowLevel, mReceivedSize) == 0xab4 && offsetof(cRZFTPClientLowLevel, mAsync) == 0xad0 &&
                  offsetof(cRZFTPClientLowLevel, mArgument) == 0xad4 && offsetof(cRZFTPClientLowLevel, mLocalArgument) == 0xb14,
              "cRZFTPClientLowLevel layout");

} // namespace rzftp

extern "C" const uint8_t cRZFTPClientLowLevel_Constructor; // 0x994814
extern "C" const OwnedVTable ts2_cRZFTPClientLowLevel_vftable;
inline const void *rzftp::cRZFTPClientLowLevel::OwnVTable() { return &ts2_cRZFTPClientLowLevel_vftable; }

struct cRZFTPClientLowLevelAdapters {
    static __declspec(noinline) void __fastcall Destruct(rzftp::cRZFTPClientLowLevel *self, void *); // 0x994ad5
    static __declspec(noinline) bool __fastcall Shutdown(rzftp::cRZFTPClientLowLevel *self, void *); // 0x998514
};
