#pragma once
// The fixture of the network sockets' tests (tests/rz_net_socket.cpp, tests/rz_net_stream_ssl_socket.cpp).
//
// Both sides build a real socket with their constructor (the game's at its RVA; ours through the constructor hook's adapter) and are
// driven through their own vtables, every face and slot, by one random script. A slot is described by its argument kinds (SlotCall); its
// result, what it left behind its pointers and the object's fields are logged after each call, among the calls of the fakes
// (tests/rz_net_socket_fakes.h), and the two logs are compared.
//
// Narrowings:
// - the original's constructor leaves the word +0x14 and the last 14 bytes of the two addresses unset (0x999938 calls 0x998b19, which
//   writes two bytes): the constructor test leaves them out, and the sequences set them first;
// - when CreateWindowExA fails (0x99a90a), the original's window cell keeps what the heap had: the test clears it on both sides (ours does);
// - when the timer of Connect cannot close the socket, the original asks for the error and drops it (0x99b5fc); ours does not ask. The
//   question is not logged.
#include "rz_net_socket_fakes.h"

#include "free_scope.h"
#include "service_shape.h"
#include "vt_pairs.h"

#include "gz/cIGZMessage2Standard.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZNetSocket.h"

namespace sockfx {

inline constexpr uint32_t kObjectTag = 0x50c00000, kCallbackTag = 0x50d00000, kTargetTag = 0x50e00000;

// ---- what the sockets are given -------------------------------------------------------------------------------------

class Target : public cIGZMessageTarget2 {
public:
    explicit Target(uint32_t id) : mId(id) {}
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return Count("target.AddRef", ++mRefCount); }
    uint32_t Release() override { return Count("target.Release", --mRefCount); }
    bool DoMessage(void *data) override
    {
        auto *const message = static_cast<cIGZMessage2Standard *>(data);
        Note("target.DoMessage", {mId, message->GetType(), NormWord(message->GetVoid1()), message->GetData2()});
        return true;
    }
    int mRefCount = 0;

private:
    uint32_t Count(const char *name, int count)
    {
        Note(name, {mId, uint32_t(count)});
        return uint32_t(count);
    }
    uint32_t mId;
};
inline Target gTargets[2] = {Target(1), Target(2)};

// What AcceptInto gives the connection to.
class AcceptingStream : public cRZNetStreamSocket {
public:
    bool Attach(NetSocketHandle handle, const cRZSocketAddress *remote, StreamState state, int32_t family, int32_t type, int32_t protocol) override
    {
        Note("Attach", {uint32_t(handle), BytesHash(remote, 16), state, uint32_t(family), uint32_t(type), uint32_t(protocol)});
        return false;
    }
};

// ---- the classes ----------------------------------------------------------------------------------------------------

struct Face {
    uint32_t offset, vtable;
};
struct Kind {
    const char *name;
    uint32_t size;
    uint32_t constructor; // the game's
    void *(*construct)(void *memory);
    std::vector<Face> faces; // the last one is the cIGZNetSocket
    uint32_t SocketFace() const { return faces.back().offset; }
};

inline cRZNetSocket *SocketOf(void *object, const Kind &kind)
{
    return reinterpret_cast<cRZNetSocket *>(static_cast<uint8_t *>(object) + kind.SocketFace());
}

// ---- the calls ------------------------------------------------------------------------------------------------------

// The arguments' kinds:
//   b a flag                 v a number below 0x10000   T a socket type or family     t a timeout          w Poll's bits
//   d a direction            e events (some)            E one event                   r an error           f send's flags
//   S a stream state         H a handle                 h a pointer to one            i an interface id    l a small count
//   a an address             A room for an address      O room for a bool             I room for a word    p room for a pointer
//   s a size, in and out     B a buffer                 D data to send                m a message target   M a message
//   x a stream to accept into; others: gExtraArgument (tests/rz_net_stream_ssl_socket.cpp)
// The results: b a bool, w a word, v nothing, p a pointer.
struct SlotCall {
    uint8_t slot;
    const char *args;
    char result;
};

inline const std::vector<SlotCall> kSocketCalls = {
    {0, "ip", 'b'}, {1, "", 'w'}, {3, "", 'b'}, {4, "", 'b'}, {5, "", 'w'}, {6, "v", 'v'}, {7, "", 'b'}, {8, "", 'w'}, {9, "H", 'b'},
    {10, "", 'b'}, {11, "d", 'b'}, {12, "", 'b'}, {13, "", 'b'}, {14, "a", 'b'}, {15, "TTT", 'b'}, {16, "b", 'v'}, {17, "Ah", 'b'},
    {18, "A", 'b'}, {19, "a", 'b'}, {20, "Ah", 'b'}, {21, "A", 'b'}, {22, "a", 'b'}, {23, "", 'p'}, {24, "m", 'b'}, {25, "", 'b'},
    {26, "", 'b'}, {27, "e", 'b'}, {28, "", 'b'}, {29, "", 'w'}, {30, "v", 'v'}, {31, "", 'w'}, {32, "It", 'b'}, {33, "t", 'b'},
    {34, "t", 'b'}, {35, "wt", 'w'}, {36, "O", 'b'}, {37, "O", 'b'}, {38, "OI", 'b'}, {39, "O", 'b'}, {40, "O", 'b'}, {41, "O", 'b'},
    {42, "I", 'b'}, {43, "I", 'b'}, {44, "O", 'b'}, {45, "O", 'b'}, {46, "I", 'b'}, {47, "I", 'b'}, {48, "b", 'b'}, {49, "b", 'b'},
    {50, "bv", 'b'}, {51, "b", 'b'}, {52, "b", 'b'}, {53, "b", 'b'}, {54, "v", 'b'}, {55, "v", 'b'}, {56, "b", 'b'}, {57, "b", 'b'},
    {58, "v", 'b'}, {59, "v", 'b'}, {60, "HEr", 'b'}, {61, "M", 'b'}, {64, "", 'b'}, {65, "", 'b'},
};
inline const std::vector<SlotCall> kDatagramCalls = {
    {0, "ip", 'b'}, {1, "", 'w'}, {3, "", 'p'}, {4, "", 'w'}, {5, "v", 'b'}, {6, "BsA", 'b'}, {7, "BsA", 'b'}, {8, "Ds", 'b'}, {9, "Dsa", 'b'},
};
inline const std::vector<SlotCall> kStreamCalls = {
    {0, "ip", 'b'}, {1, "", 'w'}, {3, "", 'p'}, {4, "", 'b'}, {5, "", 'b'}, {6, "d", 'b'}, {7, "l", 'b'}, {8, "", 'b'}, {9, "aOt", 'b'},
    {10, "Ot", 'b'}, {11, "", 'w'}, {12, "S", 'b'}, {13, "pAO", 'b'}, {14, "xO", 'b'}, {15, "HaSTTT", 'b'}, {16, "Bs", 'b'}, {17, "Bs", 'b'},
    {18, "Dsf", 'b'}, {19, "Bs", 'b'}, {20, "Dsf", 'b'},
};

inline const uint32_t kIids[] = {1, cIGZNetSocket::kIid, cIGZNetDatagramSocket::kIid, cIGZNetStreamSocket::kIid, cIGZNetStreamSSLSocket::kIid,
                                 0x12345678};

struct Step {
    uint32_t face;
    const SlotCall *call; // null: a message to the event window, or Extras::special
    uint32_t seed;
};

// The room behind one call's pointers, filled from the step's seed, and logged afterwards.
struct Room {
    uint32_t handle;
    cRZSocketAddress address, addressOut;
    alignas(4) uint8_t flag[4];
    uint32_t word, pointer;
    int32_t size;
    alignas(4) uint8_t buffer[64], data[64];
};

// An argument of a kind this header does not know: the SSL test's.
inline uint32_t (*gExtraArgument)(char kind, uint32_t random) = nullptr;

inline uint32_t Argument(char kind, uint32_t random, Room &room, const cRZNetSocket &socket)
{
    static const uint32_t timeouts[] = {0, 1, 999, 2500, cIGZNetSocket::kWaitForever};
    static const uint32_t events[] = {0, 0x37, 8, 0x3f};
    switch (kind) {
    case 'b': return random & 1;
    case 'v': return random & 0xffff;
    case 'l': return random % 10;
    case 'T': return random % 5;
    case 't': return timeouts[random % std::size(timeouts)];
    case 'w': return random % 4;
    case 'd': return random % 3;
    case 'e': return events[random % std::size(events)];
    case 'E': return random % 8 == 0 ? 3u : 1u << (random >> 8) % 6;
    case 'r': return random % 2 == 0 ? 0u : uint32_t(kErrors[(random >> 8) % std::size(kErrors)]);
    case 'f': return random % 8;
    case 'S': return random % 5;
    case 'H': return random % 3 == 0 ? 0x300 + random % 7 : random % 3 == 1 ? uint32_t(socket.mHandle) : 0xffffffffu;
    case 'h': return P(&room.handle);
    case 'i': return kIids[random % std::size(kIids)];
    case 'a': return P(&room.address);
    case 'A': return P(&room.addressOut);
    case 'O': return P(room.flag);
    case 'I': return P(&room.word);
    case 'p': return P(&room.pointer);
    case 's': return P(&room.size);
    case 'B': return P(room.buffer);
    case 'D': return P(room.data);
    case 'm': return random % 3 == 0 ? 0u : P(static_cast<cIGZMessageTarget2 *>(&gTargets[random % 2]));
    default: return gExtraArgument(kind, random);
    }
}

inline uint32_t CallSlot(void *object, uint32_t face, uint32_t slot, std::initializer_list<uint32_t> args = {})
{
    return svc::CallWords(svc::VTableAt(object, face)[slot], static_cast<uint8_t *>(object) + face, unsigned(args.size()), args.begin());
}

inline void PostToWindow(const cRZNetSocket &socket, std::mt19937 &rng)
{
    if (gWorld.windowProc == nullptr) return;
    static const UINT messages[] = {0x52d, 0x52d, 0x52d, 0x52c, WM_TIMER};
    const UINT message = messages[rng() % std::size(messages)];
    const WPARAM handle = rng() % 4 == 0 ? 0x999 : socket.mHandle;
    const int event = 1 << rng() % 6, error = rng() % 3 == 0 ? kErrors[rng() % std::size(kErrors)] : 0;
    Note("window procedure", uint32_t(gWorld.windowProc(reinterpret_cast<HWND>(0x44440000), message, handle, MAKELONG(event, error))));
}

inline void Run(void *object, const Kind &kind, const Step &step)
{
    std::mt19937 rng(step.seed);
    cRZNetSocket &socket = *SocketOf(object, kind);
    Room room;
    for (size_t i = 0; i < sizeof room / 4; ++i) reinterpret_cast<uint32_t *>(&room)[i] = rng();
    static const int32_t sizes[] = {-5, 0, 1, 16, 40, 64};
    room.size = sizes[rng() % std::size(sizes)];
    room.flag[0] &= 1;
    cRZMessage2Standard message;
    AcceptingStream accepting;

    uint32_t words[8] = {};
    unsigned count = 0;
    for (const char *k = step.call->args; *k != 0; ++k) {
        const uint32_t random = rng();
        if (*k == 'x') {
            words[count++] = P(static_cast<cIGZNetStreamSocket *>(&accepting));
        } else if (*k == 'M') {
            static const uint32_t types[] = {cIGZNetSocket::kEventConnect, cIGZNetSocket::kEventClose, cIGZNetSocket::kEventRead,
                                             cIGZNetSocket::kMessageEvents + cIGZNetSocket::kEventConnect};
            message.SetType(types[random % std::size(types)]);
            message.SetData2(random % 3 == 0 ? 0u : uint32_t(kErrors[(random >> 8) % std::size(kErrors)]));
            words[count++] = P(static_cast<cIGZMessage2Standard *>(&message));
        } else {
            words[count++] = Argument(*k, random, room, socket);
        }
    }
    void *const self = static_cast<uint8_t *>(object) + step.face;
    const void *const method = svc::VTableAt(object, step.face)[step.call->slot];
    using SixWords = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t); // Attach
    const uint32_t result = count == 6 ? reinterpret_cast<SixWords>(const_cast<void *>(method))(self, words[0], words[1], words[2], words[3], words[4], words[5])
                                       : svc::CallWords(method, self, count, words);
    switch (step.call->result) {
    case 'b': Note("=", result & 0xff); break;
    case 'w': Note("=", result); break;
    case 'p': Note("=", drawfx::Norm(result)); break;
    default: break;
    }
    if (step.call->slot == 0) room.pointer = drawfx::Norm(room.pointer);
    Note("room", {BytesHash(&room.address, 16), BytesHash(&room.addressOut, 16), *reinterpret_cast<const uint32_t *>(room.flag), room.word,
                  room.pointer, uint32_t(room.size), BytesHash(room.buffer, sizeof room.buffer), room.handle});
}

inline void NoteFields(const cRZNetSocket &socket)
{
    Note("socket", {socket.mInitialized, socket.mRefCount, socket.mUnidentifiedC, uint32_t(socket.mHandle), socket.mUnidentified14, socket.mBound,
                    BytesHash(&socket.mLocalAddress, 16), BytesHash(&socket.mRemoteAddress, 16), uint32_t(socket.mFamily), uint32_t(socket.mType),
                    uint32_t(socket.mProtocol), uint32_t(socket.mError.mCode), uint32_t(socket.mError.mSystemCode), socket.mKeepOpen,
                    NormWord(socket.mTarget), uint32_t(socket.mEvents), socket.mWindow != nullptr ? P(*socket.mWindow) : 0xffffffffu});
}

// ---- the sides ------------------------------------------------------------------------------------------------------

inline void *Build(difftest::Context &ctx, const Kind &kind, bool original, void *memory)
{
    return original ? ctx.Original<void *(__thiscall *)(void *)>(kind.constructor)(memory) : kind.construct(memory);
}

// How a sequence ends: the last Release through the first or the last face, slot 63, or the destructor with and without the delete.
enum End { kRelease, kReleaseSocketFace, kFinalRelease, kDelete, kDestroy, kEnds };

struct Extras { // what a class adds to the sequences
    void (*begin)(void *object) = nullptr;                      // the object is built
    void (*fields)(void *object) = nullptr;                     // logs more of its fields
    bool (*mayCall)(void *object, const SlotCall &call, uint32_t face) = nullptr; // whether the original can take the call
    bool (*mayClose)(void *object) = nullptr;                   // whether the original can close it
    void (*special)(void *object, std::mt19937 &rng) = nullptr; // now and then, instead of a call
};

struct Balance {
    bool freed = false;
    long long blocks = 0, bytes = 0;
    bool operator==(const Balance &) const = default;
};

// One side of a sequence, logged.
inline Balance RunSide(difftest::Context &ctx, const Kind &kind, bool original, const std::vector<Step> &steps, End end, const Extras &extras)
{
    Balance balance;
    difftest::AllocationCounter counter;
    void *const object = ::operator new(kind.size);
    std::memset(object, 0xcd, kind.size);
    Build(ctx, kind, original, object);
    drawfx::AddRange(object, kind.size, kObjectTag);
    cRZNetSocket &socket = *SocketOf(object, kind);
    socket.mUnidentified14 = 0x1414;
    socket.mLocalAddress = {2, 0x5000, {1, 2}, {}};
    socket.mRemoteAddress = {2, 0x5100, {3, 4}, {}};
    if (extras.begin != nullptr) extras.begin(object);
    CallSlot(object, 0, 1);
    for (const Step &step : steps) {
        if (step.call == nullptr) {
            std::mt19937 rng(step.seed);
            if (extras.special != nullptr && rng() % 2 == 0) extras.special(object, rng);
            else PostToWindow(socket, rng);
        } else {
            if (extras.mayCall != nullptr && !extras.mayCall(object, *step.call, step.face)) continue;
            Note("slot", {step.face, step.call->slot});
            Run(object, kind, step);
        }
        if (gWorld.windowFailed && socket.mWindow != nullptr) *socket.mWindow = nullptr;
        gWorld.windowFailed = false;
        NoteFields(socket);
        if (extras.fields != nullptr) extras.fields(object);
    }
    if (extras.mayClose != nullptr && !extras.mayClose(object) && end <= kFinalRelease) end = kDelete;
    Note("end", end);
    difftest::BeginFrees();
    switch (end) {
    case kRelease:
    case kReleaseSocketFace:
        while (const uint32_t left = CallSlot(object, end == kRelease ? 0 : kind.SocketFace(), 2)) Note("Release", left);
        break;
    case kFinalRelease: CallSlot(object, kind.SocketFace(), 63); break;
    default: Note("destructor", drawfx::Norm(CallSlot(object, kind.SocketFace(), 62, {end == kDelete ? 1u : 0u}))); break;
    }
    balance.freed = difftest::FreedSinceBegin(object);
    if (!balance.freed) ::operator delete(object);
    counter.Stop();
    balance.blocks = counter.Blocks();
    balance.bytes = counter.Bytes();
    return balance;
}

// Random calls on every face of `kind` (`calls`: each face's), on both sides; at the end the object goes. What is freed and the heap's
// balance compare too.
inline void Sequences(difftest::Context &ctx, const Kind &kind, const std::vector<std::vector<SlotCall>> &calls, uint32_t cases,
                      const Extras &extras = {})
{
    for (uint32_t seed = 1; seed <= cases; ++seed) {
        std::mt19937 rng(seed * 7919);
        std::vector<Step> steps(10 + rng() % 50);
        for (Step &step : steps) {
            const size_t face = std::min<size_t>(rng() % (kind.faces.size() + 1), kind.faces.size() - 1); // the socket's, with the most, twice
            step = {kind.faces[face].offset, &calls[face][rng() % calls[face].size()], uint32_t(rng())};
            if (rng() % 8 == 0) step.call = nullptr;
        }
        const End end = End(rng() % kEnds);
        Balance balance[2];
        const auto side = [&](int which) {
            return drawfx::Side(
                [&] {
                    gWorld = World{};
                    gWorld.rng.seed(seed * 104729);
                    ResetService(kCallbackTag);
                    for (uint32_t i = 0; i < 2; ++i) {
                        gTargets[i].mRefCount = 0;
                        drawfx::AddRange(&gTargets[i], sizeof gTargets[i], kTargetTag + 0x100 * i);
                    }
                    drawfx::gLog.reserve(1 << 12);
                },
                [&] { balance[which] = RunSide(ctx, kind, which == 0, steps, end, extras); });
        };
        const auto a = side(0), b = side(1);
        if (!drawfx::Same(ctx, a.first, b.first, kind.name, seed, a.second.empty() ? b.second : a.second)) return;
        ++ctx.cases;
        if (!(balance[0] == balance[1]))
            ctx.Fail("%s %u: freed %d, %lld blocks, %lld bytes; ours %d, %lld, %lld", kind.name, seed, balance[0].freed, balance[0].blocks,
                     balance[0].bytes, balance[1].freed, balance[1].blocks, balance[1].bytes);
    }
}

// Every byte the constructor leaves: the vtables by face, ours not the game's; the padding holds what was there. `own`: words that are
// pointers of each side's own, which the caller compares.
inline void CompareConstructed(difftest::Context &ctx, const Kind &kind, const std::vector<uint32_t> &own = {})
{
    constexpr uint32_t kTail = 16;
    const uint32_t socket = kind.SocketFace(), error = socket + offsetof(cRZNetSocket, mError);
    const auto unset = [&](uint32_t offset) {
        const auto in = [&](uint32_t first, uint32_t size) { return offset >= socket + first && offset < socket + first + size; };
        return in(0x14, 4) || in(0x1c, 14) || in(0x2c, 14);
    };
    for (uint32_t seed = 1; seed <= 6; ++seed) {
        std::vector<uint32_t> memory[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            memory[side].resize((kind.size + kTail) / 4);
            for (uint32_t &word : memory[side]) word = seed <= 3 ? 0x55555555u * (seed - 1) : uint32_t(rng());
            if (Build(ctx, kind, side == 0, memory[side].data()) != memory[side].data()) ctx.Fail("%s: the result is not the object", kind.name);
        }
        ++ctx.cases;
        const auto wordAt = [&](int side, uint32_t offset) { return memory[side][offset / 4]; };
        for (const Face &face : kind.faces) {
            const uint32_t game = P(GameAddress<void>(face.vtable));
            if (wordAt(0, face.offset) != game) ctx.Fail("%s: the original's face %#x is not %#x", kind.name, face.offset, face.vtable);
            if (wordAt(1, face.offset) == game) ctx.Fail("%s: our face %#x has the game's table", kind.name, face.offset);
        }
        if (!vtpair::IsTableOf(wordAt(0, error), vtpair::Side::Original, cRZSocketError::kVTable) ||
            !vtpair::IsTableOf(wordAt(1, error), vtpair::Side::Ours, cRZSocketError::kVTable))
            ctx.Fail("%s: the error's table", kind.name);
        for (uint32_t offset = 0; offset < kind.size + kTail; ++offset) {
            const uint32_t word = offset & ~3u;
            const bool table = std::any_of(kind.faces.begin(), kind.faces.end(), [&](const Face &face) { return face.offset == word; });
            if (table || word == error || unset(offset) || std::find(own.begin(), own.end(), word) != own.end()) continue;
            const uint8_t x = reinterpret_cast<const uint8_t *>(memory[0].data())[offset], y = reinterpret_cast<const uint8_t *>(memory[1].data())[offset];
            if (x != y) ctx.Fail("%s seed %u: +%#x is %02x, ours %02x", kind.name, seed, offset, x, y);
        }
        for (int side = 0; side < 2; ++side) CallSlot(memory[side].data(), socket, 62, {0});
    }
}

} // namespace sockfx
