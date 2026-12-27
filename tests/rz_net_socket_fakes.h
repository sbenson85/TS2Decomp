#pragma once
// The world of the network sockets' tests (tests/rz_net_socket_fx.h): Winsock, the window functions and GDI as fakes in the image's import
// slots, which both sides call, and the globals of Connect's callback timer (each side's timer is the real one: a live set, a lock and
// a fake default callback service, as in tests/rz_callback_timer.cpp). Every fake logs its arguments; what it answers comes from one
// random sequence, the same on both sides as long as the calls are.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <windows.h>

#include "code_patch.h"
#include "difftest.h"
#include "drawfx.h"

#include "rz/RZMemory.h"
#include "rz/cRZCallbackTimer.h"
#include "rz/cRZCriticalSection.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <random>
#include <set>
#include <utility>
#include <vector>

namespace sockfx {

using drawfx::Note;
using drawfx::P;

inline constexpr uint32_t kFrameworkRva = 0x10c9378;

struct World {
    std::mt19937 rng; // the answers
    LONG windowData = 0;
    WNDPROC windowProc = nullptr;
    bool classKnown = false, windowFailed = false;
    cRZCallbackTimer::Callback timerCallback = nullptr;
    void *timerData = nullptr;
    bool inTimer = false; // the callback runs
};
inline World gWorld;

inline bool OneIn(uint32_t n) { return gWorld.rng() % n == 0; }
inline uint32_t NormWord(const void *p) { return drawfx::Norm(P(p)); }

inline const int kErrors[] = {WSAEWOULDBLOCK, WSAEINPROGRESS, WSAEMSGSIZE, WSAECONNRESET, WSAENOTCONN, WSAECONNREFUSED, WSAETIMEDOUT, WSAEACCES, WSAENOTSOCK, 12345, 0};

inline uint32_t BytesHash(const void *p, size_t size)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size; ++i) hash = (hash ^ static_cast<const uint8_t *>(p)[i]) * 16777619u;
    return hash;
}
inline uint32_t TextHash(const char *text) { return text == nullptr ? 0xffffffffu : BytesHash(text, std::strlen(text)); }

// ---- Winsock --------------------------------------------------------------------------------------------------------

inline int Result() { return OneIn(4) ? SOCKET_ERROR : 0; }

inline int WSAAPI FakeWSAGetLastError()
{
    const difftest::NotCounted nc;
    if (gWorld.inTimer) return 0;
    const int error = kErrors[gWorld.rng() % std::size(kErrors)];
    Note("WSAGetLastError", uint32_t(error));
    return error;
}
inline SOCKET WSAAPI FakeSocket(int family, int type, int protocol)
{
    const difftest::NotCounted nc;
    Note("socket", {uint32_t(family), uint32_t(type), uint32_t(protocol)});
    return OneIn(4) ? INVALID_SOCKET : 0x100 + gWorld.rng() % 0x100;
}
inline int WSAAPI FakeCloseSocket(SOCKET handle)
{
    const difftest::NotCounted nc;
    Note("closesocket", uint32_t(handle));
    return Result();
}
inline int WSAAPI FakeShutdown(SOCKET handle, int how)
{
    const difftest::NotCounted nc;
    Note("shutdown", {uint32_t(handle), uint32_t(how)});
    return Result();
}
inline int WSAAPI FakeBind(SOCKET handle, const sockaddr *address, int size)
{
    const difftest::NotCounted nc;
    Note("bind", {uint32_t(handle), BytesHash(address, 16), uint32_t(size)});
    return Result();
}
inline int WSAAPI FakeListen(SOCKET handle, int backlog)
{
    const difftest::NotCounted nc;
    Note("listen", {uint32_t(handle), uint32_t(backlog)});
    return Result();
}
inline int WSAAPI FakeConnect(SOCKET handle, const sockaddr *address, int size)
{
    const difftest::NotCounted nc;
    Note("connect", {uint32_t(handle), BytesHash(address, 16), uint32_t(size)});
    if (gWorld.timerCallback != nullptr && OneIn(2)) { // the time is over
        gWorld.inTimer = true;
        gWorld.timerCallback(gWorld.timerData);
        gWorld.inTimer = false;
    }
    return Result();
}
inline void FillAddress(sockaddr *address)
{
    for (int i = 0; i < 4; ++i) reinterpret_cast<uint32_t *>(address)[i] = gWorld.rng();
}
inline SOCKET WSAAPI FakeAccept(SOCKET handle, sockaddr *from, int *size)
{
    const difftest::NotCounted nc;
    Note("accept", {uint32_t(handle), uint32_t(*size)});
    if (OneIn(3)) return INVALID_SOCKET;
    FillAddress(from);
    return 0x200 + gWorld.rng() % 0x100;
}
inline int NameOf(const char *call, SOCKET handle, sockaddr *address, const int *size)
{
    const difftest::NotCounted nc;
    Note(call, {uint32_t(handle), uint32_t(*size)});
    const int result = Result();
    if (result == 0) FillAddress(address);
    return result;
}
inline int WSAAPI FakeGetSockName(SOCKET handle, sockaddr *address, int *size) { return NameOf("getsockname", handle, address, size); }
inline int WSAAPI FakeGetPeerName(SOCKET handle, sockaddr *address, int *size) { return NameOf("getpeername", handle, address, size); }
inline int WSAAPI FakeGetSockOpt(SOCKET handle, int level, int option, char *value, int *size)
{
    const difftest::NotCounted nc;
    Note("getsockopt", {uint32_t(handle), uint32_t(level), uint32_t(option), uint32_t(*size)});
    static const uint32_t values[] = {0, 1, 0x00050001, 0x10000, 0x12345678};
    if (Result() != 0) return SOCKET_ERROR;
    std::memcpy(value, &values[gWorld.rng() % std::size(values)], 4);
    return 0;
}
inline int WSAAPI FakeSetSockOpt(SOCKET handle, int level, int option, const char *value, int size)
{
    const difftest::NotCounted nc;
    Note("setsockopt", {uint32_t(handle), uint32_t(level), uint32_t(option), uint32_t(size), BytesHash(value, size_t(size))});
    return Result();
}
inline int WSAAPI FakeIoctlSocket(SOCKET handle, long command, u_long *value)
{
    const difftest::NotCounted nc;
    Note("ioctlsocket", {uint32_t(handle), uint32_t(command)});
    const int result = Result();
    *value = gWorld.rng() % 5000; // also when it fails
    return result;
}
inline void NoteSet(const char *name, const fd_set *set)
{
    if (set == nullptr) Note(name, 0xffffffffu);
    else Note(name, {set->fd_count, set->fd_count != 0 ? uint32_t(set->fd_array[0]) : 0u});
}
inline int WSAAPI FakeSelect(int count, fd_set *read, fd_set *write, fd_set *except, const timeval *timeout)
{
    const difftest::NotCounted nc;
    Note("select", {uint32_t(count), P(except)});
    NoteSet("read", read);
    NoteSet("write", write);
    if (timeout == nullptr) Note("timeout", 0xffffffffu);
    else Note("timeout", {uint32_t(timeout->tv_sec), uint32_t(timeout->tv_usec)});
    if (OneIn(5)) return SOCKET_ERROR;
    int ready = 0;
    for (fd_set *set : {read, write}) {
        if (set == nullptr) continue;
        if (OneIn(3)) set->fd_count = 0;
        ready += int(set->fd_count);
    }
    return ready;
}
inline int WSAAPI FakeFDIsSet(SOCKET handle, fd_set *set)
{
    const difftest::NotCounted nc;
    NoteSet("__WSAFDIsSet", set);
    return set->fd_count != 0 && set->fd_array[0] == handle ? 1 : 0;
}
inline int Receive(char *buffer, int size)
{
    if (OneIn(4)) return SOCKET_ERROR;
    if (size <= 0 || OneIn(4)) return 0;
    const int received = 1 + int(gWorld.rng() % uint32_t(size));
    for (int i = 0; i < received; ++i) buffer[i] = char(gWorld.rng());
    return received;
}
inline int WSAAPI FakeRecv(SOCKET handle, char *buffer, int size, int flags)
{
    const difftest::NotCounted nc;
    Note("recv", {uint32_t(handle), uint32_t(size), uint32_t(flags)});
    return Receive(buffer, size);
}
inline int WSAAPI FakeRecvFrom(SOCKET handle, char *buffer, int size, int flags, sockaddr *from, int *fromSize)
{
    const difftest::NotCounted nc;
    Note("recvfrom", {uint32_t(handle), uint32_t(size), uint32_t(flags), uint32_t(*fromSize)});
    const int received = Receive(buffer, size);
    if (received >= 0) FillAddress(from);
    return received;
}
inline int WSAAPI FakeSend(SOCKET handle, const char *data, int size, int flags)
{
    const difftest::NotCounted nc;
    Note("send", {uint32_t(handle), BytesHash(data, size_t(size)), uint32_t(size), uint32_t(flags)});
    return OneIn(4) ? SOCKET_ERROR : int(gWorld.rng() % uint32_t(size + 1));
}
inline int WSAAPI FakeSendTo(SOCKET handle, const char *data, int size, int flags, const sockaddr *address, int addressSize)
{
    const difftest::NotCounted nc;
    Note("sendto", {uint32_t(handle), BytesHash(data, size_t(size)), uint32_t(size), uint32_t(flags), BytesHash(address, 16), uint32_t(addressSize)});
    return OneIn(4) ? SOCKET_ERROR : int(gWorld.rng() % uint32_t(size + 1));
}
inline int WSAAPI FakeWSAAsyncSelect(SOCKET handle, HWND window, u_int message, long events)
{
    const difftest::NotCounted nc;
    Note("WSAAsyncSelect", {uint32_t(handle), P(window), message, uint32_t(events)});
    return Result();
}

// ---- the event window -----------------------------------------------------------------------------------------------

inline HMODULE WINAPI FakeGetModuleHandleA(const char *name)
{
    const difftest::NotCounted nc;
    Note("GetModuleHandleA", P(name));
    return reinterpret_cast<HMODULE>(0x33330000);
}
inline BOOL WINAPI FakeGetClassInfoA(HINSTANCE module, const char *name, WNDCLASSA *)
{
    const difftest::NotCounted nc;
    Note("GetClassInfoA", {P(module), TextHash(name), gWorld.classKnown});
    return gWorld.classKnown;
}
inline HCURSOR WINAPI FakeLoadCursorA(HINSTANCE module, const char *name)
{
    const difftest::NotCounted nc;
    Note("LoadCursorA", {P(module), P(name)});
    return reinterpret_cast<HCURSOR>(0x3333c001);
}
inline HICON WINAPI FakeLoadIconA(HINSTANCE module, const char *name)
{
    const difftest::NotCounted nc;
    Note("LoadIconA", {P(module), P(name)});
    return reinterpret_cast<HICON>(0x3333c002);
}
inline HGDIOBJ WINAPI FakeGetStockObject(int which)
{
    const difftest::NotCounted nc;
    Note("GetStockObject", uint32_t(which));
    return reinterpret_cast<HGDIOBJ>(0x3333c003);
}
inline ATOM WINAPI FakeRegisterClassA(const WNDCLASSA *c)
{
    const difftest::NotCounted nc;
    Note("RegisterClassA", {c->style, uint32_t(c->cbClsExtra), uint32_t(c->cbWndExtra), P(c->hInstance), P(c->hIcon), P(c->hCursor),
                            P(c->hbrBackground), P(c->lpszMenuName), TextHash(c->lpszClassName)});
    gWorld.windowProc = c->lpfnWndProc;
    gWorld.classKnown = true;
    return 1;
}
inline HWND WINAPI FakeCreateWindowExA(DWORD exStyle, const char *className, const char *name, DWORD style, int x, int y, int width, int height,
                                       HWND parent, HMENU menu, HINSTANCE module, void *data)
{
    const difftest::NotCounted nc;
    Note("CreateWindowExA", {exStyle, TextHash(className), TextHash(name), style, uint32_t(x), uint32_t(y), uint32_t(width), uint32_t(height),
                             P(parent), P(menu), P(module), P(data)});
    gWorld.windowFailed = OneIn(5);
    return gWorld.windowFailed ? nullptr : reinterpret_cast<HWND>(uintptr_t(0x44440000 + gWorld.rng() % 0x100));
}
inline LONG WINAPI FakeSetWindowLongA(HWND window, int index, LONG value)
{
    const difftest::NotCounted nc;
    Note("SetWindowLongA", {P(window), uint32_t(index), drawfx::Norm(uint32_t(value))});
    gWorld.windowData = value;
    return 0;
}
inline LONG WINAPI FakeGetWindowLongA(HWND window, int index)
{
    const difftest::NotCounted nc;
    Note("GetWindowLongA", {P(window), uint32_t(index)});
    return OneIn(4) ? 0 : gWorld.windowData;
}
inline BOOL WINAPI FakeDestroyWindow(HWND window)
{
    const difftest::NotCounted nc;
    Note("DestroyWindow", P(window));
    return TRUE;
}
inline LRESULT WINAPI FakeDefWindowProcA(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    const difftest::NotCounted nc;
    Note("DefWindowProcA", {P(window), message, uint32_t(wParam), uint32_t(lParam)});
    return 0x77;
}

// The fakes in the image's import slots, while this is alive.
class ImportFakes {
public:
    ImportFakes()
    {
        Set(0xd9a658, &FakeGetPeerName);
        Set(0xd9a65c, &FakeGetSockName);
        Set(0xd9a660, &FakeGetSockOpt);
        Set(0xd9a664, &FakeConnect);
        Set(0xd9a668, &FakeIoctlSocket);
        Set(0xd9a66c, &FakeListen);
        Set(0xd9a670, &FakeWSAAsyncSelect);
        Set(0xd9a678, &FakeShutdown);
        Set(0xd9a67c, &FakeSetSockOpt);
        Set(0xd9a680, &FakeSend);
        Set(0xd9a690, &FakeSelect);
        Set(0xd9a694, &FakeBind);
        Set(0xd9a698, &FakeAccept);
        Set(0xd9a69c, &FakeFDIsSet);
        Set(0xd9a6a0, &FakeWSAGetLastError);
        Set(0xd9a6ac, &FakeSocket);
        Set(0xd9a6b0, &FakeCloseSocket);
        Set(0xd9a6b8, &FakeRecvFrom);
        Set(0xd9a6bc, &FakeSendTo);
        Set(0xd9a6c0, &FakeRecv);
        Set(0xd9a114, &FakeGetModuleHandleA);
        Set(0xd9a0c4, &FakeGetStockObject);
        Set(0xd9a4b8, &FakeRegisterClassA);
        Set(0xd9a4bc, &FakeGetClassInfoA);
        Set(0xd9a4c0, &FakeLoadCursorA);
        Set(0xd9a524, &FakeDefWindowProcA);
        Set(0xd9a530, &FakeCreateWindowExA);
        Set(0xd9a534, &FakeDestroyWindow);
        Set(0xd9a5cc, &FakeLoadIconA);
        Set(0xd9a5d4, &FakeSetWindowLongA);
        Set(0xd9a5d8, &FakeGetWindowLongA);
    }
    ~ImportFakes()
    {
        for (const auto &[rva, word] : mSaved) *GameAddress<void *>(rva) = word;
    }
    ImportFakes(const ImportFakes &) = delete;
    ImportFakes &operator=(const ImportFakes &) = delete;

private:
    template <class Fn> void Set(uint32_t rva, Fn *fake)
    {
        mSaved.emplace_back(rva, *GameAddress<void *>(rva));
        *GameAddress<void *>(rva) = reinterpret_cast<void *>(fake);
    }
    std::vector<std::pair<uint32_t, void *>> mSaved;
};

// ---- the timer of Connect -------------------------------------------------------------------------------------------

inline constexpr drawfx::Slot kServiceSlots[] = {
    {2, drawfx::Ret::Int, true, "QueryInterface", "ii"}, {0, drawfx::Ret::Int, true, "AddRef", ""},
    {0, drawfx::Ret::Int, true, "Release", ""},          {5, drawfx::Ret::Int, true, "AddCallback", "iiuuu"},
    {1, drawfx::Ret::Int, true, "RemoveCallback", "u"},
};
inline constexpr drawfx::Iface kService{"CallbackService", 5, kServiceSlots};
inline drawfx::Fake gService;

inline uint32_t KeepCallback(drawfx::Fake &, const uint32_t *a)
{
    gWorld.timerCallback = reinterpret_cast<cRZCallbackTimer::Callback>(uintptr_t(a[0]));
    gWorld.timerData = reinterpret_cast<void *>(uintptr_t(a[1]));
    return 1;
}
inline uint32_t DropCallback(drawfx::Fake &, const uint32_t *)
{
    gWorld.timerCallback = nullptr;
    return 1;
}
inline void ResetService(uint32_t callbackTag)
{
    gService.Reset<kService>(0x801);
    gService.On(3, &KeepCallback);
    gService.On(4, &DropCallback);
    gService.Embed(GameAddress<void>(cRZCallbackTimer::kDefaultServiceRva));
    drawfx::AddRange(GameAddress<void>(0x9cd0ec), 1, callbackTag); // cRZCallbackTimer::OnTimer, the original's and ours
    drawfx::AddRange(reinterpret_cast<const void *>(&cRZCallbackTimer::OnTimer), 1, callbackTag);
}

// The timers' live set and lock; no framework, so the default service.
class TimerGlobals {
public:
    TimerGlobals() : mFramework(*GameAddress<void *>(kFrameworkRva))
    {
        std::memcpy(mSaved, GameAddress<uint8_t>(cRZCallbackTimer::kLiveSetRva), sizeof mSaved);
        ::new (GameAddress<void>(cRZCallbackTimer::kLiveSetRva)) Live;
        GameAddress<cRZCriticalSection>(cRZCallbackTimer::kLiveLockRva)->Construct();
        *GameAddress<void *>(kFrameworkRva) = nullptr;
    }
    ~TimerGlobals()
    {
        GameAddress<cRZCriticalSection>(cRZCallbackTimer::kLiveLockRva)->Destruct();
        std::destroy_at(GameAddress<Live>(cRZCallbackTimer::kLiveSetRva));
        std::memcpy(GameAddress<uint8_t>(cRZCallbackTimer::kLiveSetRva), mSaved, sizeof mSaved);
        *GameAddress<void *>(kFrameworkRva) = mFramework;
    }
    TimerGlobals(const TimerGlobals &) = delete;
    TimerGlobals &operator=(const TimerGlobals &) = delete;

private:
    using Live = std::set<const cRZCallbackTimer *>;
    uint8_t mSaved[0x14];
    void *mFramework;
};

// The game's allocator is not constructed here: the original's messages come from the heap, as ours do.
inline void *__cdecl StandMalloc(uint32_t bytes) { return ::operator new(bytes); }
inline void __cdecl StandFree(void *block) { ::operator delete(block); }

struct Globals {
    ImportFakes imports;
    TimerGlobals timer;
    shape::StandIn malloc{0x1be3b0, &RZMemory::Malloc, &StandMalloc};
    shape::StandIn free{0x1be3a1, &RZMemory::Free, &StandFree};
};

} // namespace sockfx
