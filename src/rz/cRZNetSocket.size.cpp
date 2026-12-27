// The network sockets over Winsock (src/rz/cRZNetSocket.h). The original is size-built (/O1) code.
#include "rz/cRZNetSocket.h"

#include "game/import_slots.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/cRZCallbackTimer.h"
#include "rz/cRZMessage2Standard.h"

#include <algorithm>
#include <new>

#include <winsock2.h>
#include <windows.h>

namespace {

constexpr uint32_t kUnknownIid = 1; // cIGZUnknown's

// The import slots the original calls through.
constexpr IatSlot kIatGetPeerName = &ts2_rva_d9a658;
constexpr IatSlot kIatGetSockName = &ts2_rva_d9a65c;
constexpr IatSlot kIatGetSockOpt = &ts2_rva_d9a660;
constexpr IatSlot kIatConnect = &ts2_rva_d9a664;
constexpr IatSlot kIatIoctlSocket = &ts2_rva_d9a668;
constexpr IatSlot kIatListen = &ts2_rva_d9a66c;
constexpr IatSlot kIatWSAAsyncSelect = &ts2_rva_d9a670;
constexpr IatSlot kIatShutdown = &ts2_rva_d9a678;
constexpr IatSlot kIatSetSockOpt = &ts2_rva_d9a67c;
constexpr IatSlot kIatSend = &ts2_rva_d9a680;
constexpr IatSlot kIatSelect = &ts2_rva_d9a690;
constexpr IatSlot kIatBind = &ts2_rva_d9a694;
constexpr IatSlot kIatAccept = &ts2_rva_d9a698;
constexpr IatSlot kIatFDIsSet = &ts2_rva_d9a69c;
constexpr IatSlot kIatWSAGetLastError = &ts2_rva_d9a6a0;
constexpr IatSlot kIatSocket = &ts2_rva_d9a6ac;
constexpr IatSlot kIatCloseSocket = &ts2_rva_d9a6b0;
constexpr IatSlot kIatRecvFrom = &ts2_rva_d9a6b8;
constexpr IatSlot kIatSendTo = &ts2_rva_d9a6bc;
constexpr IatSlot kIatRecv = &ts2_rva_d9a6c0;
constexpr IatSlot kIatGetModuleHandleA = &ts2_rva_d9a114;
constexpr IatSlot kIatGetStockObject = &ts2_rva_d9a0c4;
constexpr IatSlot kIatRegisterClassA = &ts2_rva_d9a4b8;
constexpr IatSlot kIatGetClassInfoA = &ts2_rva_d9a4bc;
constexpr IatSlot kIatLoadCursorA = &ts2_rva_d9a4c0;
constexpr IatSlot kIatDefWindowProcA = &ts2_rva_d9a524;
constexpr IatSlot kIatCreateWindowExA = &ts2_rva_d9a530;
constexpr IatSlot kIatDestroyWindow = &ts2_rva_d9a534;
constexpr IatSlot kIatLoadIconA = &ts2_rva_d9a5cc;
constexpr IatSlot kIatSetWindowLongA = &ts2_rva_d9a5d4;
constexpr IatSlot kIatGetWindowLongA = &ts2_rva_d9a5d8;

int LastError() { return ImportSlot<decltype(&::WSAGetLastError), kIatWSAGetLastError>()(); }

// The errors that mean "not yet": of a socket with events, which does not wait.
bool MustWait(int error) { return error == WSAEWOULDBLOCK || error == WSAEINPROGRESS; }

sockaddr *Sockaddr(cRZSocketAddress *address) { return reinterpret_cast<sockaddr *>(address); }
const sockaddr *Sockaddr(const cRZSocketAddress *address) { return reinterpret_cast<const sockaddr *>(address); }

// select's timeout, from milliseconds.
class Timeout {
public:
    explicit Timeout(uint32_t milliseconds)
        : mForever(milliseconds == cIGZNetSocket::kWaitForever),
          mTime{static_cast<long>(milliseconds / 1000), static_cast<long>(milliseconds % 1000 * 1000)}
    {
    }
    const timeval *Get() const { return mForever ? nullptr : &mTime; }

private:
    bool mForever;
    timeval mTime;
};

// A set of one socket, or of none.
struct SocketSet : fd_set {
    SocketSet() { fd_count = 0; }
    explicit SocketSet(SOCKET handle)
    {
        fd_count = 1;
        fd_array[0] = handle;
    }
    bool Has(SOCKET handle) { return ImportSlot<decltype(&::__WSAFDIsSet), kIatFDIsSet>()(handle, this) != 0; }
};

int Select(int count, fd_set *read, fd_set *write, const timeval *timeout)
{
    return ImportSlot<decltype(&::select), kIatSelect>()(count, read, write, nullptr, timeout);
}

constexpr char kWindowClass[] = "SocketWindowClass";
constexpr UINT kEventWindowMessage = 0x52d; // what WSAAsyncSelect posts

// 0x99b4ac: the event windows' procedure
LRESULT CALLBACK EventWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == kEventWindowMessage) {
        const LONG data = ImportSlot<decltype(&::GetWindowLongA), kIatGetWindowLongA>()(window, GWL_USERDATA);
        if (auto *const socket = reinterpret_cast<cRZNetSocket *>(data)) {
            socket->OnSocketEvent(wParam, WSAGETSELECTEVENT(lParam), WSAGETSELECTERROR(lParam));
            return 0;
        }
    }
    return ImportSlot<decltype(&::DefWindowProcA), kIatDefWindowProcA>()(window, message, wParam, lParam);
}

} // namespace

// ---- cRZNetSocket ---------------------------------------------------------------------------------------------------

// 0x999919, with the addresses' 0x998b19
cRZNetSocket::cRZNetSocket() {}

int32_t cRZNetSocket::RecordLastError()
{
    const int error = LastError();
    mError = cRZSocketError(error);
    return error;
}

bool cRZNetSocket::Check(int result)
{
    if (result == 0) return true;
    RecordLastError();
    return false;
}

bool cRZNetSocket::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownIid && riid != cIGZNetSocket::kIid) return false;
    *out = static_cast<cIGZNetSocket *>(this);
    AddRef();
    return true;
}

uint32_t cRZNetSocket::AddRef() { return ++mRefCount; }

uint32_t cRZNetSocket::Release()
{
    if (mRefCount > 1) return --mRefCount;
    OnFinalRelease();
    return 0;
}

void cRZNetSocket::OnFinalRelease()
{
    Shutdown();
    delete this;
}

bool cRZNetSocket::Init()
{
    mInitialized = true;
    return true;
}

bool cRZNetSocket::Shutdown()
{
    // ORIGINAL-BUG: a socket that was never initialised (cIGZNetManager::CreateSocket's callers must do it) keeps its handle, window and
    // target when it is released (0x99b44a).
    if (!mInitialized) return true;
    mInitialized = false;
    if (mHandle != kNoNetSocket && !mKeepOpen) Close();
    DestroyMessageWindow();
    if (mTarget != nullptr) {
        mTarget->Release();
        mTarget = nullptr;
    }
    return true;
}

uint32_t cRZNetSocket::GetUnidentified14() { return mUnidentified14; }
void cRZNetSocket::SetUnidentified14(uint32_t value) { mUnidentified14 = value; }
uint32_t cRZNetSocket::GetUnidentifiedC() { return mUnidentifiedC; }
void cRZNetSocket::SetUnidentifiedC(uint32_t value) { mUnidentifiedC = value; }

bool cRZNetSocket::IsOpen() { return mHandle != kNoNetSocket; }
NetSocketHandle cRZNetSocket::GetHandle() { return mHandle; }

bool cRZNetSocket::SetHandle(NetSocketHandle handle)
{
    mHandle = handle;
    return true;
}

bool cRZNetSocket::Close()
{
    bool closed = true;
    if (mHandle != kNoNetSocket) {
        const int result = ImportSlot<decltype(&::closesocket), kIatCloseSocket>()(mHandle);
        mHandle = kNoNetSocket;
        closed = Check(result);
    }
    mBound = false;
    return closed;
}

bool cRZNetSocket::CloseDirection(int32_t which)
{
    return mHandle == kNoNetSocket || Check(ImportSlot<decltype(&::shutdown), kIatShutdown>()(mHandle, which));
}

bool cRZNetSocket::Open()
{
    if (IsOpen()) return false;
    mHandle = ImportSlot<decltype(&::socket), kIatSocket>()(mFamily, mType, mProtocol);
    if (mHandle != kNoNetSocket) return true;
    RecordLastError();
    return false;
}

bool cRZNetSocket::Bind() { return BindTo(&mLocalAddress); }

bool cRZNetSocket::BindTo(const cRZSocketAddress *address)
{
    mLocalAddress = *address;
    mBound = Check(ImportSlot<decltype(&::bind), kIatBind>()(mHandle, Sockaddr(&mLocalAddress), sizeof mLocalAddress));
    return mBound;
}

bool cRZNetSocket::SetType(int32_t family, int32_t type, int32_t protocol)
{
    mFamily = family;
    mType = type;
    mProtocol = protocol;
    return true;
}

void cRZNetSocket::SetKeepOpen(bool keep) { mKeepOpen = keep; }

bool cRZNetSocket::GetLocalAddressOf(cRZSocketAddress *out, const NetSocketHandle *handle)
{
    int size = sizeof *out;
    return Check(ImportSlot<decltype(&::getsockname), kIatGetSockName>()(*handle, Sockaddr(out), &size));
}
bool cRZNetSocket::GetLocalAddress(cRZSocketAddress *out) { return GetLocalAddressOf(out, &mHandle); }

bool cRZNetSocket::SetLocalAddress(const cRZSocketAddress *address)
{
    mLocalAddress = *address;
    return true;
}

bool cRZNetSocket::GetRemoteAddressOf(cRZSocketAddress *out, const NetSocketHandle *handle)
{
    int size = sizeof *out;
    return Check(ImportSlot<decltype(&::getpeername), kIatGetPeerName>()(*handle, Sockaddr(out), &size));
}
bool cRZNetSocket::GetRemoteAddress(cRZSocketAddress *out) { return GetRemoteAddressOf(out, &mHandle); }

bool cRZNetSocket::SetRemoteAddress(const cRZSocketAddress *address)
{
    mRemoteAddress = *address;
    return true;
}

cIGZMessageTarget2 *cRZNetSocket::GetMessageTarget() { return mTarget; }

bool cRZNetSocket::SetMessageTarget(cIGZMessageTarget2 *target)
{
    if (target == mTarget) return true;
    if (target != nullptr) target->AddRef();
    if (mTarget != nullptr) mTarget->Release();
    mTarget = target;
    return true;
}

bool cRZNetSocket::WatchConnection()
{
    return SetEvents(kEventRead | kEventWrite | kEventOutOfBand | kEventConnect | kEventClose);
}
bool cRZNetSocket::WatchAccept() { return SetEvents(kEventAccept); }
bool cRZNetSocket::StopEvents() { return SetEvents(0); }

bool cRZNetSocket::SetEvents(int32_t events)
{
    if (!CreateMessageWindow()) return false;
    mEvents = events;
    if (ImportSlot<decltype(&::WSAAsyncSelect), kIatWSAAsyncSelect>()(mHandle, *mWindow, kEventWindowMessage, events) != 0) {
        RecordLastError();
        return false;
    }
    if (mEvents == 0) DestroyMessageWindow();
    return true;
}

int32_t cRZNetSocket::GetError() { return mError.mCode; }

bool cRZNetSocket::GetAvailable(uint32_t *size, uint32_t timeout)
{
    if (timeout != 0) {
        SocketSet read(mHandle);
        const int ready = Select(1, &read, nullptr, Timeout(timeout).Get());
        if (ready == SOCKET_ERROR) {
            RecordLastError();
            return false;
        }
        if (ready == 0) {
            *size = 0;
            return true;
        }
    }
    u_long available = 0;
    const int result = ImportSlot<decltype(&::ioctlsocket), kIatIoctlSocket>()(mHandle, FIONREAD, &available);
    *size = result == 0 ? available : 0;
    return Check(result);
}

bool cRZNetSocket::CanReceive(uint32_t timeout)
{
    SocketSet read(mHandle);
    const int ready = Select(1, &read, nullptr, Timeout(timeout).Get());
    if (ready == SOCKET_ERROR) {
        RecordLastError();
        mHandle = kNoNetSocket;
        return false;
    }
    return ready != 0;
}

bool cRZNetSocket::CanSend(uint32_t timeout)
{
    SocketSet write(mHandle);
    const int ready = Select(1, nullptr, &write, Timeout(timeout).Get());
    if (ready == SOCKET_ERROR) {
        RecordLastError();
        return false;
    }
    return ready != 0;
}

int32_t cRZNetSocket::Poll(uint32_t which, uint32_t timeout)
{
    const bool receive = (which & kPollReceive) != 0, send = (which & kPollSend) != 0;
    SocketSet read = receive ? SocketSet(mHandle) : SocketSet();
    SocketSet write = send ? SocketSet(mHandle) : SocketSet();
    if (Select(0, receive ? &read : nullptr, send ? &write : nullptr, Timeout(timeout).Get()) == SOCKET_ERROR) return kPollError;
    return (read.Has(mHandle) ? kPollReceive : 0) | (write.Has(mHandle) ? kPollSend : 0);
}

// ---- the options ----

template <class T> bool cRZNetSocket::GetOption(int option, T *value)
{
    static_assert(sizeof(T) == 4);
    int size = sizeof(T);
    return Check(ImportSlot<decltype(&::getsockopt), kIatGetSockOpt>()(mHandle, SOL_SOCKET, option, reinterpret_cast<char *>(value), &size));
}
template <class T> bool cRZNetSocket::SetOption(int option, const T &value)
{
    static_assert(sizeof(T) == 4);
    return Check(ImportSlot<decltype(&::setsockopt), kIatSetSockOpt>()(mHandle, SOL_SOCKET, option,
                                                                       reinterpret_cast<const char *>(&value), sizeof(T)));
}
bool cRZNetSocket::GetFlag(int option, bool *on)
{
    BOOL value = FALSE;
    if (!GetOption(option, &value)) return false;
    *on = value != FALSE;
    return true;
}
bool cRZNetSocket::SetFlag(int option, bool on) { return SetOption<BOOL>(option, on); }

bool cRZNetSocket::GetBroadcast(bool *on) { return GetFlag(SO_BROADCAST, on); }
bool cRZNetSocket::GetDebug(bool *on) { return GetFlag(SO_DEBUG, on); }
bool cRZNetSocket::GetLinger(bool *on, uint32_t *seconds)
{
    linger value{};
    if (!GetOption(SO_LINGER, &value)) return false;
    *on = value.l_onoff != 0;
    *seconds = value.l_linger;
    return true;
}
bool cRZNetSocket::GetRoute(bool *on)
{
    bool dontRoute = false;
    if (!GetFlag(SO_DONTROUTE, &dontRoute)) return false;
    *on = !dontRoute;
    return true;
}
bool cRZNetSocket::GetKeepAlive(bool *on) { return GetFlag(SO_KEEPALIVE, on); }
bool cRZNetSocket::GetOutOfBandInline(bool *on) { return GetFlag(SO_OOBINLINE, on); }
bool cRZNetSocket::GetReceiveBufferSize(int32_t *size) { return GetOption(SO_RCVBUF, size); }
bool cRZNetSocket::GetSendBufferSize(int32_t *size) { return GetOption(SO_SNDBUF, size); }
bool cRZNetSocket::GetReuseAddress(bool *on) { return GetFlag(SO_REUSEADDR, on); }
bool cRZNetSocket::GetDebugToo(bool *on) { return GetFlag(SO_DEBUG, on); }
bool cRZNetSocket::GetSendTimeout(int32_t *milliseconds) { return GetOption(SO_SNDTIMEO, milliseconds); }
bool cRZNetSocket::GetReceiveTimeout(int32_t *milliseconds) { return GetOption(SO_RCVTIMEO, milliseconds); }

bool cRZNetSocket::SetBroadcast(bool on) { return SetFlag(SO_BROADCAST, on); }
bool cRZNetSocket::SetDebug(bool on) { return SetFlag(SO_DEBUG, on); }
bool cRZNetSocket::SetLinger(bool on, uint16_t seconds)
{
    const linger value{static_cast<u_short>(on), seconds};
    return SetOption(SO_LINGER, value);
}
bool cRZNetSocket::SetRoute(bool on) { return SetFlag(SO_DONTROUTE, !on); }
bool cRZNetSocket::SetKeepAlive(bool on) { return SetFlag(SO_KEEPALIVE, on); }
bool cRZNetSocket::SetOutOfBandInline(bool on) { return SetFlag(SO_OOBINLINE, on); }
bool cRZNetSocket::SetReceiveBufferSize(int32_t size) { return SetOption(SO_RCVBUF, size); }
bool cRZNetSocket::SetSendBufferSize(int32_t size) { return SetOption(SO_SNDBUF, size); }
bool cRZNetSocket::SetReuseAddress(bool on) { return SetFlag(SO_REUSEADDR, on); }
bool cRZNetSocket::SetDebugToo(bool on) { return SetFlag(SO_DEBUG, on); }
bool cRZNetSocket::SetSendTimeout(int32_t milliseconds) { return SetOption(SO_SNDTIMEO, milliseconds); }
bool cRZNetSocket::SetReceiveTimeout(int32_t milliseconds) { return SetOption(SO_RCVTIMEO, milliseconds); }

// ---- the events ----

bool cRZNetSocket::OnSocketEvent(NetSocketHandle handle, int32_t event, int32_t error)
{
    if (error != 0) mError = cRZSocketError(error);
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetVoid1(static_cast<cIGZNetSocket *>(this));
    message->SetData2(error != 0);
    if (handle != mHandle) return false;
    switch (event) {
    case kEventRead:
    case kEventWrite:
    case kEventOutOfBand:
    case kEventAccept:
    case kEventConnect:
    case kEventClose: message->SetType(kMessageEvents + event); break;
    }
    OnMessage(message.Get());
    if (mTarget != nullptr) mTarget->DoMessage(message.Get());
    return true;
}

bool cRZNetSocket::OnMessage(cIGZMessage2Standard *) { return true; }

bool cRZNetSocket::CreateMessageWindow()
{
    if (mWindow != nullptr) return true;
    // ORIGINAL-BUG: without a window the cell stays, so the next call says there is one (0x99a855). DEVIATION(init): 0x99a855 leaves the
    // cell unset then, and Winsock and DestroyWindow got what was in it.
    mWindow = new HWND(nullptr);
    const HINSTANCE module = ImportSlot<decltype(&::GetModuleHandleA), kIatGetModuleHandleA>()(nullptr);
    WNDCLASSA windowClass;
    if (!ImportSlot<decltype(&::GetClassInfoA), kIatGetClassInfoA>()(module, kWindowClass, &windowClass)) {
        windowClass = {};
        windowClass.lpfnWndProc = &EventWindowProc;
        windowClass.cbWndExtra = 4;
        windowClass.hInstance = module;
        windowClass.hCursor = ImportSlot<decltype(&::LoadCursorA), kIatLoadCursorA>()(nullptr, MAKEINTRESOURCEA(32512)); // IDC_ARROW
        windowClass.hIcon = ImportSlot<decltype(&::LoadIconA), kIatLoadIconA>()(nullptr, MAKEINTRESOURCEA(32515));      // IDI_WARNING
        windowClass.hbrBackground = static_cast<HBRUSH>(ImportSlot<decltype(&::GetStockObject), kIatGetStockObject>()(WHITE_BRUSH));
        windowClass.lpszClassName = kWindowClass;
        ImportSlot<decltype(&::RegisterClassA), kIatRegisterClassA>()(&windowClass);
    }
    const HWND window = ImportSlot<decltype(&::CreateWindowExA), kIatCreateWindowExA>()(
        0, kWindowClass, "SocketWindow", 0, 0, 0, 16, 16, nullptr, nullptr, module, nullptr);
    if (window == nullptr) return false;
    ImportSlot<decltype(&::SetWindowLongA), kIatSetWindowLongA>()(window, GWL_USERDATA, reinterpret_cast<LONG>(this));
    *mWindow = window;
    return true;
}

bool cRZNetSocket::DestroyMessageWindow()
{
    if (mWindow == nullptr) return true;
    ImportSlot<decltype(&::DestroyWindow), kIatDestroyWindow>()(*mWindow);
    delete mWindow;
    mWindow = nullptr;
    return true;
}

// ---- cRZNetDatagramSocket -------------------------------------------------------------------------------------------

cRZNetDatagramSocket::cRZNetDatagramSocket() { SetType(AF_INET, SOCK_DGRAM, 0); }

bool cRZNetDatagramSocket::QueryInterface(uint32_t riid, void **out)
{
    if (riid != cIGZNetDatagramSocket::kIid) return cRZNetSocket::QueryInterface(riid, out);
    *out = static_cast<cIGZNetDatagramSocket *>(this);
    AddRef();
    return true;
}
uint32_t cRZNetDatagramSocket::AddRef() { return cRZNetSocket::AddRef(); }
uint32_t cRZNetDatagramSocket::Release() { return cRZNetSocket::Release(); }

cIGZNetSocket *cRZNetDatagramSocket::GetSocket() { return this; }

namespace {
uint32_t &MaxDatagramSize() { return ts2_rva_10623f0; }
} // namespace

uint32_t cRZNetDatagramSocket::GetMaxDatagramSize() { return MaxDatagramSize(); }

bool cRZNetDatagramSocket::SetMaxDatagramSize(uint32_t size)
{
    MaxDatagramSize() = size;
    return true;
}

bool cRZNetDatagramSocket::Receive(void *buffer, int32_t *size, cRZSocketAddress *from)
{
    if (*size <= 0) return *size == 0;
    int addressSize = sizeof *from;
    const int received = ImportSlot<decltype(&::recvfrom), kIatRecvFrom>()(mHandle, static_cast<char *>(buffer), *size, 0,
                                                                           Sockaddr(from), &addressSize);
    if (received == SOCKET_ERROR) {
        *size = 0;
        const int error = RecordLastError();
        return MustWait(error) || error == WSAEMSGSIZE; // ORIGINAL-BUG: a datagram that was too long says nothing came (0x99ae2e)
    }
    *size = received;
    return true;
}

bool cRZNetDatagramSocket::Peek(void *buffer, int32_t *size, cRZSocketAddress *from)
{
    if (*size <= 0) return *size == 0;
    int addressSize = sizeof *from;
    const int received = ImportSlot<decltype(&::recvfrom), kIatRecvFrom>()(mHandle, static_cast<char *>(buffer), *size, MSG_PEEK,
                                                                           Sockaddr(from), &addressSize);
    if (received == SOCKET_ERROR) {
        *size = 0;
        const int error = RecordLastError();
        return MustWait(error) || error == WSAEMSGSIZE;
    }
    *size = received;
    return true;
}

bool cRZNetDatagramSocket::Send(const void *data, int32_t *size) { return SendTo(data, size, &mRemoteAddress); }

bool cRZNetDatagramSocket::SendTo(const void *data, int32_t *size, const cRZSocketAddress *address)
{
    if (*size <= 0) return *size == 0;
    const int sent = ImportSlot<decltype(&::sendto), kIatSendTo>()(mHandle, static_cast<const char *>(data), *size, 0,
                                                                   Sockaddr(address), sizeof *address);
    if (sent == SOCKET_ERROR) {
        *size = 0;
        return MustWait(RecordLastError());
    }
    *size = sent;
    return true;
}

// ---- cRZNetStreamSocket ---------------------------------------------------------------------------------------------

cRZNetStreamSocket::cRZNetStreamSocket() { SetType(AF_INET, SOCK_STREAM, 0); }

bool cRZNetStreamSocket::QueryInterface(uint32_t riid, void **out)
{
    if (riid != cIGZNetStreamSocket::kIid) return cRZNetSocket::QueryInterface(riid, out);
    *out = static_cast<cIGZNetStreamSocket *>(this);
    AddRef();
    return true;
}
uint32_t cRZNetStreamSocket::AddRef() { return cRZNetSocket::AddRef(); }
uint32_t cRZNetStreamSocket::Release() { return cRZNetSocket::Release(); }

cIGZNetSocket *cRZNetStreamSocket::GetSocket() { return this; }

bool cRZNetStreamSocket::IsConnected()
{
    if (mHandle == kNoNetSocket) return false;
    SocketSet read(mHandle);
    if (Select(1, &read, nullptr, Timeout(0).Get()) != SOCKET_ERROR) return true;
    RecordLastError();
    mHandle = kNoNetSocket;
    mState = kStateIdle;
    return false;
}

bool cRZNetStreamSocket::Close()
{
    mState = kStateIdle;
    return cRZNetSocket::Close();
}

bool cRZNetStreamSocket::CloseDirection(int32_t which)
{
    mState = kStateClosing;
    return cRZNetSocket::CloseDirection(which);
}

bool cRZNetStreamSocket::Listen(int32_t backlog)
{
    if (!Check(ImportSlot<decltype(&::listen), kIatListen>()(mHandle, backlog))) return false;
    mState = kStateListening;
    return true;
}

bool cRZNetStreamSocket::StopListening()
{
    if (mHandle == kNoNetSocket) return true;
    const int result = ImportSlot<decltype(&::closesocket), kIatCloseSocket>()(mHandle);
    mHandle = kNoNetSocket;
    if (!Check(result)) return false;
    mState = kStateIdle;
    return true;
}

bool cRZNetStreamSocket::ConnectTo(const cRZSocketAddress *address, bool *connected, uint32_t timeout)
{
    SetRemoteAddress(address);
    return Connect(connected, timeout);
}

void __cdecl cRZNetStreamSocket::CloseOnTimeout(void *handle)
{
    ImportSlot<decltype(&::closesocket), kIatCloseSocket>()(reinterpret_cast<SOCKET>(handle));
}

bool cRZNetStreamSocket::Connect(bool *connected, uint32_t timeout)
{
    cRZCallbackTimer timer;
    if (timeout != 0 && mEvents == 0) {
        // ORIGINAL-BUG: the socket still has the handle that the timer closed, and closes it again, or whoever got its number since
        // (0x999be3).
        timer.SetCallback(&CloseOnTimeout, reinterpret_cast<void *>(mHandle));
        timer.StartOnce(timeout, nullptr);
    }
    if (ImportSlot<decltype(&::connect), kIatConnect>()(mHandle, Sockaddr(&mRemoteAddress), sizeof mRemoteAddress) != 0) {
        *connected = false;
        return RecordLastError() == WSAEWOULDBLOCK;
    }
    *connected = true;
    mState = kStateConnected;
    return true;
}

cIGZNetStreamSocket::StreamState cRZNetStreamSocket::GetState() { return mState; }

bool cRZNetStreamSocket::SetState(StreamState state)
{
    mState = state;
    return true;
}

bool cRZNetStreamSocket::Accept(NetSocketHandle *handle, cRZSocketAddress *from, bool *accepted)
{
    int addressSize = sizeof *from;
    *handle = ImportSlot<decltype(&::accept), kIatAccept>()(mHandle, Sockaddr(from), &addressSize);
    *accepted = *handle != kNoNetSocket;
    return *accepted || RecordLastError() == WSAEWOULDBLOCK;
}

bool cRZNetStreamSocket::AcceptInto(cIGZNetStreamSocket *socket, bool *accepted)
{
    NetSocketHandle handle = kNoNetSocket;
    cRZSocketAddress from;
    const bool result = Accept(&handle, &from, accepted);
    if (result && *accepted) socket->Attach(handle, &from, kStateConnected, mFamily, mType, mProtocol);
    return result;
}

bool cRZNetStreamSocket::Attach(NetSocketHandle handle, const cRZSocketAddress *remote, StreamState state, int32_t family, int32_t type,
                                int32_t protocol)
{
    mHandle = handle;
    mRemoteAddress = *remote;
    mState = state;
    mFamily = family;
    mType = type;
    mProtocol = protocol;
    return true;
}

bool cRZNetStreamSocket::ReceiveBytes(void *buffer, int32_t *size, int flags)
{
    const int received = ImportSlot<decltype(&::recv), kIatRecv>()(mHandle, static_cast<char *>(buffer), *size, flags);
    if (received == SOCKET_ERROR) {
        *size = 0;
        return MustWait(RecordLastError());
    }
    *size = received;
    if (received != 0) return true;
    mError = cRZSocketError(WSAENOTCONN);
    Close();
    return false;
}

bool cRZNetStreamSocket::Receive(void *buffer, int32_t *size)
{
    if (*size <= 0) return *size == 0;
    return ReceiveBytes(buffer, size, 0);
}

bool cRZNetStreamSocket::Peek(void *buffer, int32_t *size)
{
    if (*size == 0) return true;
    return ReceiveBytes(buffer, size, MSG_PEEK);
}

bool cRZNetStreamSocket::ReceiveOutOfBand(void *buffer, int32_t *size)
{
    if (*size <= 0) return true;
    return ReceiveBytes(buffer, size, MSG_OOB);
}

bool cRZNetStreamSocket::Send(const void *data, int32_t *size, int32_t flags)
{
    if (*size <= 0) return *size == 0;
    const int sent = ImportSlot<decltype(&::send), kIatSend>()(mHandle, static_cast<const char *>(data), *size, flags);
    if (sent == SOCKET_ERROR) {
        *size = 0;
        return MustWait(RecordLastError());
    }
    *size = sent;
    return true;
}

bool cRZNetStreamSocket::SendOutOfBand(const void *data, int32_t *size, int32_t flags)
{
    return cRZNetStreamSocket::Send(data, size, flags | MSG_OOB);
}

bool cRZNetStreamSocket::OnMessage(cIGZMessage2Standard *message)
{
    // ORIGINAL-BUG: the types are kMessageEvents + event, never the bare event, so a socket with events is told of its connection and
    // still says it is idle (0x999d32).
    switch (message->GetType()) {
    case kEventConnect:
        if (const auto error = static_cast<int32_t>(message->GetData2())) {
            mState = kStateIdle;
            mError = cRZSocketError(error);
        } else {
            mState = kStateConnected;
        }
        break;
    case kEventClose: mState = kStateIdle; break;
    }
    return true;
}

// ---- adapters -------------------------------------------------------------------------------------------------------

cRZNetDatagramSocket *__fastcall cRZNetSocketAdapters::ConstructDatagram(void *memory) { return ::new (memory) cRZNetDatagramSocket; }
cRZNetStreamSocket *__fastcall cRZNetSocketAdapters::ConstructStream(void *memory) { return ::new (memory) cRZNetStreamSocket; }
void __fastcall cRZNetSocketAdapters::Destruct(cRZNetSocket *self) { self->cRZNetSocket::~cRZNetSocket(); }
