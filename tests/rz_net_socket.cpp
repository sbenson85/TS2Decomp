// Differential tests for cRZNetSocket, cRZNetDatagramSocket and cRZNetStreamSocket (src/rz/cRZNetSocket.*) and for cRZSocketError. The
// fixture, its fakes and its narrowings: tests/rz_net_socket_fx.h.
//
// Narrowings:
// - the texts of the errors say the same in other words (DEVIATION(prose): 0x99a0d0, which returns them, 0x99a102): Describe (0x99a0ac)
//   compares up to the end of the error's name in brackets.
//
// The functions covered, by class:
// - cRZNetSocket: 0x93e7e0 StopEvents, 0x98f811 Init, 0x998b19 cRZSocketAddress, 0x999919 cRZNetSocket, 0x9999d2 ~cRZNetSocket,
//   0x999a20 the deleting destructor, 0x999b2a BindTo, 0x999b7f Bind, 0x999b89 Close, 0x999cb2 Open, 0x999d8b OnFinalRelease, 0x999da1
//   GetBroadcast, 0x999dfd GetDebug, 0x99a397 GetKeepAlive, 0x99a3f3 GetLinger, 0x99a462 GetLocalAddress, 0x99a472 GetRemoteAddress,
//   0x99a482 GetOutOfBandInline, 0x99a4e1 GetRemoteAddressOf, 0x99a52b GetReceiveBufferSize, 0x99a57d GetReceiveTimeout, 0x99a5cf
//   GetReuseAddress, 0x99a629 GetRoute, 0x99a685 GetSendBufferSize, 0x99a6d7 GetSendTimeout, 0x99a729 GetLocalAddressOf, 0x99a773
//   GetAvailable, 0x99a855 CreateMessageWindow, 0x99a928 Poll, 0x99aa72 IsOpen, 0x99aa7a CanReceive, 0x99aafd CanSend, 0x99ab7c
//   OnSocketEvent, 0x99adcc QueryInterface, 0x99afef Release, 0x99b007 SetMessageTarget, 0x99b035 SetBroadcast, 0x99b083 SetDebug,
//   0x99b0d1 SetKeepAlive, 0x99b11f SetLinger, 0x99b196 SetLocalAddress, 0x99b1aa SetOutOfBandInline, 0x99b1fb SetRemoteAddress,
//   0x99b20f SetReceiveBufferSize, 0x99b259 SetReceiveTimeout, 0x99b2a3 SetReuseAddress, 0x99b2f1 SetRoute, 0x99b342 SetSendBufferSize,
//   0x99b38c SetSendTimeout, 0x99b3d6 SetType, 0x99b3f0 CloseDirection, 0x99b44a Shutdown, 0x99b486 DestroyMessageWindow, 0x99b4ac the
//   event window's procedure, 0x99b4f0 WatchAccept, 0x99b4f8 SetEvents, 0x99b55f WatchConnection.
// - cRZNetDatagramSocket: 0x9998e2 cRZNetDatagramSocket, 0x9999ee deleting destructor (+4 thunk), 0x9999fe the deleting destructor,
//   0x99a45c GetMaxDatagramSize, 0x99ac95 Peek, 0x99ada2 QueryInterface, 0x99adc4 QueryInterface (+4 thunk), 0x99ae2e Receive, 0x99b188
//   SetMaxDatagramSize, 0x99b603 Send, 0x99b617 SendTo.
// - cRZNetStreamSocket: 0x999970 cRZNetStreamSocket, 0x9999f6 deleting destructor (+4 thunk), 0x999a3f the deleting destructor,
//   0x999a61 Accept, 0x999ac6 AcceptInto, 0x999b1a AddRef, 0x999b22 AddRef (+4 thunk), 0x999bcf Close, 0x999bdb Close (+4 thunk),
//   0x999be3 Connect, 0x999c90 ConnectTo, 0x999cfd Attach, 0x999d32 OnMessage, 0x99aa01 IsConnected, 0x99ad15 Peek, 0x99ae04
//   QueryInterface, 0x99ae26 QueryInterface (+4 thunk), 0x99aeb7 Receive, 0x99af52 ReceiveOutOfBand, 0x99afdf Release, 0x99afe7 Release
//   (+4 thunk), 0x99b433 CloseDirection, 0x99b442 CloseDirection (+4 thunk), 0x99b567 Listen, 0x99b5ab StopListening, 0x99b5f1
//   CloseOnTimeout, 0x99b686 Send, 0x99b6f1 SendOutOfBand.
// - cRZSocketError: 0x9999b0 cRZSocketError(system code), 0x9999d9 operator=, 0x999e59 Translate, 0x99a0ac Describe, 0x99a0d0
//   GetSystemText, 0x99a83b SetError.
#include "rz_net_socket_fx.h"

#include "rz/cRZString.h"

#include <string>

namespace {

using namespace sockfx;

const Kind kSocket{"cRZNetSocket", sizeof(cRZNetSocket), 0x999919, [](void *memory) -> void * { return ::new (memory) cRZNetSocket; },
                   {{0, cRZNetSocket::kVTable}}};
const Kind kDatagram{"cRZNetDatagramSocket", sizeof(cRZNetDatagramSocket), 0x9998e2,
                     [](void *memory) -> void * { return cRZNetSocketAdapters::ConstructDatagram(memory); },
                     {{0, cRZNetDatagramSocket::kVTable}, {4, cRZNetDatagramSocket::kSocketVTable}}};
const Kind kStream{"cRZNetStreamSocket", sizeof(cRZNetStreamSocket), 0x999970,
                   [](void *memory) -> void * { return cRZNetSocketAdapters::ConstructStream(memory); },
                   {{0, cRZNetStreamSocket::kVTable}, {4, cRZNetStreamSocket::kSocketVTable}}};

const Extras kStreamExtras{nullptr, [](void *object) { Note("state", static_cast<cRZNetStreamSocket *>(object)->mState); }, nullptr};

int32_t AnyCode(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return 10000 + int32_t(rng() % 120);
    case 1: return 10990 + int32_t(rng() % 20);
    case 2: return int32_t(rng() % 3) - 1;
    default: return int32_t(rng());
    }
}

} // namespace

DIFF_TEST(cRZNetSocket_Construct, 0x999919) { CompareConstructed(ctx, kSocket); }
DIFF_TEST(cRZNetDatagramSocket_Construct, 0x9998e2) { CompareConstructed(ctx, kDatagram); }
DIFF_TEST(cRZNetStreamSocket_Construct, 0x999970) { CompareConstructed(ctx, kStream); }

// The destructor changes nothing but the table: what is left counted or open stays so.
DIFF_TEST(cRZNetSocket_Destruct, 0x9999d2)
{
    for (uint32_t seed = 1; seed <= 4; ++seed) {
        std::mt19937 rng(seed);
        std::vector<uint32_t> before(sizeof(cRZNetSocket) / 4), memory[2];
        for (uint32_t &word : before) word = rng();
        memory[0] = memory[1] = before;
        ctx.Original<void(__thiscall *)(void *)>(0x9999d2)(memory[0].data());
        cRZNetSocketAdapters::Destruct(reinterpret_cast<cRZNetSocket *>(memory[1].data()));
        ++ctx.cases;
        for (const auto &after : memory)
            if (!std::equal(before.begin() + 1, before.end(), after.begin() + 1)) ctx.Fail("seed %u: the destructor writes past the table", seed);
    }
}

DIFF_TEST(cRZNetSocket_Sequences, 0x99ab7c)
{
    const Globals globals;
    Sequences(ctx, kSocket, {kSocketCalls}, 1500);
}
DIFF_TEST(cRZNetDatagramSocket_Sequences, 0x99ae2e)
{
    const Globals globals;
    uint32_t &size = *GameAddress<uint32_t>(0x10623f0); // one for all, so each side starts with it as the game does
    if (size != 512) ctx.Fail("the first datagram size is %u", size);
    const Extras extras{[](void *) { *GameAddress<uint32_t>(0x10623f0) = 512; }, nullptr, nullptr};
    Sequences(ctx, kDatagram, {kDatagramCalls, kSocketCalls}, 1000, extras);
    size = 512;
}
DIFF_TEST(cRZNetStreamSocket_Sequences, 0x999be3)
{
    const Globals globals;
    Sequences(ctx, kStream, {kStreamCalls, kSocketCalls}, 1500, kStreamExtras);
}

// Slot 0 (0x99a83b): the system code kept, and the framework's code for it (0x999e59). Codes across the table (10004 to 10112, 11001 to
// 11004), its edges and random ones.
DIFF_TEST(RZSocketError_SetError, 0x99a83b)
{
    const auto original = ctx.Original<void(__thiscall *)(void *, int32_t)>(0x99a83b);
    std::mt19937 rng(0x4147000a);
    for (uint32_t i = 0; i < 4000; ++i) {
        const int32_t code = AnyCode(rng);
        cRZSocketError a, b; // SetError does not read the table
        a.mCode = b.mCode = int32_t(rng());
        a.mSystemCode = b.mSystemCode = int32_t(rng());
        original(&a, code);
        if (i % 2 == 0) b.SetError(code);
        else cRZSocketErrorAdapters::SetError(&b, nullptr, code);
        ++ctx.cases;
        if (a.mCode != b.mCode || a.mSystemCode != b.mSystemCode)
            ctx.Fail("SetError %d: %d (%d), ours %d (%d)", code, a.mCode, a.mSystemCode, b.mCode, b.mSystemCode);
    }
}

// Slot 2 (0x99a0ac): the text for a string, and the string back. The texts say the same in other words (DEVIATION(prose): 0x99a0d0), so
// they compare up to the end of the error's name in brackets.
DIFF_TEST(RZSocketError_Describe, 0x99a0ac)
{
    const auto original = ctx.Original<cIGZString *(__thiscall *)(void *, cIGZString *)>(0x99a0ac);
    std::mt19937 rng(0x48580002);
    const auto start = [](const std::string &text) { return text.substr(0, text.find(')')); };
    for (int i = 0; i < 4000; ++i) {
        cRZSocketError error(AnyCode(rng));
        cRZString a, b;
        const cIGZString *const first = original(&error, &a);
        const cIGZString *const second = i % 2 == 0 ? error.Describe(&b) : cRZSocketErrorAdapters::Describe(&error, nullptr, &b);
        ++ctx.cases;
        if (first != &a || second != &b) ctx.Fail("Describe %d: another string is returned", error.mSystemCode);
        if (start(a.mString) != start(b.mString)) ctx.Fail("Describe %d: \"%s\", ours \"%s\"", error.mSystemCode, a.ToChar(), b.ToChar());
        if (a.mString.find(')') == std::string::npos) ctx.Fail("Describe %d: the original names no error", error.mSystemCode);
    }
}
