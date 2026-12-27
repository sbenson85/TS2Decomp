// The shared fixture for cGZWin's slot-body tests (gz_win_layer01.cpp, gz_win_layers211.cpp).
//
// Every object a function touches is a fake whose vtable slots log the call (object tag, slot, arguments) and return
// a value chosen per case: the window itself (its vtable is all fakes, so a call to another of its own slots is logged,
// not run), eight pool windows (children, parents, results), the window manager, the cursor manager, a colour
// converter, the graphics system, counted references (filters, variants, owners, draw contexts), a child filter, the
// framework and the draw system. Each case runs the original and ours on two copies of the same window, with their own
// child list and containers, and compares the result, the call log, the window body, the output area, the canaries,
// the child list (and a copy that replaced it), the containers and the pool windows' bodies.
//
// Arguments are logged normalised: a pointer into the case as its offset, a pointer into the stack as one marker (the
// two sides' frames differ), anything else as is. Fakes use __fastcall(self, edx, stack args...), which pops its stack
// arguments like a thiscall callee; byte arguments are logged as their low byte, as only that byte is passed.
#pragma once
#include "difftest.h"
#include "code_patch.h"
#include "gz/cGZWin.h"
#include "gz/cRZCursor.h"
#include "hook/hooks.h"
#include "rz/cRZString.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMessageFilter.h"
#include "ifaces/cIGZVariant.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <list>
#include <map>
#include <new>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {

// ---- the case: the window body between canaries, and an output area ----

struct Case {
    uint8_t front[32];
    uint8_t obj[0x100]; // the window body; every field is below +0xf8
    uint8_t back[32];
    uint8_t out[64];    // out[0..16] and out[48..64] are canaries; out[16..48] is the output area
};

uint8_t *OutArea(Case &c)
{
    return c.out + 16;
}

void Randomize(Case &c, std::mt19937 &rng)
{
    for (auto &b : c.obj) b = static_cast<uint8_t>(rng());
    for (auto &b : c.out) b = static_cast<uint8_t>(rng());
    std::memset(c.front, 0xA5, sizeof(c.front));
    std::memset(c.back, 0x5A, sizeof(c.back));
    std::memset(c.out, 0xC3, 16);
    std::memset(c.out + 48, 0x3C, 16);
}

bool CanariesIntact(const Case &c)
{
    for (uint8_t b : c.front)
        if (b != 0xA5) return false;
    for (uint8_t b : c.back)
        if (b != 0x5A) return false;
    for (int i = 0; i < 16; ++i)
        if (c.out[i] != 0xC3 || c.out[48 + i] != 0x3C) return false;
    return true;
}

void Set32(Case &c, uint32_t offset, uint32_t value)
{
    std::memcpy(c.obj + offset, &value, sizeof(value));
}

void SetPtr(Case &c, uint32_t offset, const void *p)
{
    std::memcpy(c.obj + offset, &p, sizeof(p));
}

uint32_t Word(const void *p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

// ---- the fakes ----

enum Kind { kWin, kMgr, kCursors, kBuffer, kGraphics, kRef, kFilter, kFramework, kDrawSystem };

// A slot result that stands for the window under test itself (the case's body, whose address differs per side).
constexpr uint32_t kSelf = 0x5E1F5E1Fu;

struct Fake {
    void *const *vt;
    int tag;
    Kind kind;
    uint32_t ret[173]; // what each slot returns
};

struct Side {
    Case c;
    cGZWin::ChildList *list = nullptr; // the window's child list
    std::vector<uint32_t> extra;       // what a test's call adds to the comparison
};

Side gSides[2];         // static, so a pointer into a case is never near the stack
Case *gCur = nullptr;   // the case running
cGZWin::ChildList *gList = nullptr; // its child list (the manager's DestroyWindow removes from it)
uint32_t gWinRet[173];  // the window's slot results
int32_t gAreaPtr[4];    // what the area-pointer slots (56, 57, 59, 112) return
int32_t gPoolArea[8][4]; // a pool window's own area (its slot 56)
uint32_t gDestroyBits;  // the manager's DestroyWindow results, one bit per call
int gDestroyN;
int gVisits, gVisitStop; // the property visitor stops after gVisitStop calls
std::vector<uint32_t> gLog;

Fake gPool[8];          // windows, tags 1..8
Fake gMgr, gCursors, gBuffer, gGraphics, gFilter, gFramework, gDrawSystem;
Fake gRefs[6];          // counted references, tags 30..35
void *gGraphicsPtr;     // what GetGraphicSystem returns

bool IsWindow(const void *self)
{
    return gCur && self == gCur->obj;
}

uint32_t TagOf(const void *p)
{
    if (!p) return 0xffffu;
    if (IsWindow(p)) return 0;
    return static_cast<uint32_t>(static_cast<const Fake *>(p)->tag);
}

uint32_t Norm(uint32_t v)
{
    const uintptr_t base = reinterpret_cast<uintptr_t>(gCur);
    if (gCur && v >= base && v < base + sizeof(Case)) return 0xC0000000u | static_cast<uint32_t>(v - base);
    uint8_t probe = 0;
    const uintptr_t sp = reinterpret_cast<uintptr_t>(&probe);
    if (v >= sp - 0x1000 && v < sp + 0x10000) return 0x57AC0000u;
    return v;
}

void LogWords(const void *p, int n)
{
    const uint32_t *w = static_cast<const uint32_t *>(p);
    for (int i = 0; i < n; ++i) gLog.push_back(w[i]);
}

void WriteRGB(uint32_t value, uint32_t red, uint32_t green, uint32_t blue)
{
    *reinterpret_cast<uint8_t *>(static_cast<uintptr_t>(red)) = static_cast<uint8_t>(value >> 16);
    *reinterpret_cast<uint8_t *>(static_cast<uintptr_t>(green)) = static_cast<uint8_t>(value >> 8);
    *reinterpret_cast<uint8_t *>(static_cast<uintptr_t>(blue)) = static_cast<uint8_t>(value);
}

// One call to a fake: logs it and returns the slot's value (with the special behaviours below).
uint32_t HitRaw(Kind kind, int slot, void *self, int argc, uint32_t *args)
{
    uint32_t r = IsWindow(self) ? gWinRet[slot] : static_cast<Fake *>(self)->ret[slot];
    if (r == kSelf && gCur) r = Word(gCur->obj);

    // Byte arguments: only the low byte is passed.
    if ((kind == kWin && slot == 120) || (kind == kBuffer && slot == 30) || (kind == kGraphics && slot == 34))
        for (int i = 0; i < 3; ++i) args[i] &= 0xffu;
    if (kind == kWin && slot == 150) args[0] &= 0xffu; // OnKeyChar's character byte
    if (kind == kWin && slot == 94) args[0] &= 0xffffu; // PackKey's low word
    // Bool arguments: the callee reads the low byte as true or false.
    auto asBool = [&](int i) { args[i] = (args[i] & 0xffu) != 0 ? 1u : 0u; };
    if (kind == kWin) {
        switch (slot) {
        case 35: asBool(1); break;
        case 36: asBool(2); break;
        case 73: asBool(0), asBool(1); break;
        case 98: asBool(1); break;
        case 113: asBool(0); break;
        }
    }

    gLog.push_back((TagOf(self) << 16) | static_cast<uint32_t>(slot));
    for (int i = 0; i < argc; ++i) gLog.push_back(Norm(args[i]));

    switch (kind) {
    case kWin:
        switch (slot) {
        case 0: // QueryInterface(iid, out)
            if (r & 1) *reinterpret_cast<void **>(static_cast<uintptr_t>(args[1])) = &gRefs[r % 6];
            return r & 1;
        case 56:
            if (!IsWindow(self)) return Word(gPoolArea[(TagOf(self) - 1) & 7]);
            return Word(gAreaPtr);
        case 57: case 59: case 112:
            return Word(gAreaPtr);
        case 74: case 75: { // ScreenToWindow / AddOffset(x*, y*)
            auto *x = reinterpret_cast<int32_t *>(static_cast<uintptr_t>(args[0]));
            auto *y = reinterpret_cast<int32_t *>(static_cast<uintptr_t>(args[1]));
            gLog.push_back(static_cast<uint32_t>(*x));
            gLog.push_back(static_cast<uint32_t>(*y));
            *x = static_cast<int32_t>(static_cast<uint32_t>(*x) + (r & 0xffff));
            *y = static_cast<int32_t>(static_cast<uint32_t>(*y) - (r >> 16));
            return 0;
        }
        case 82: // IsFlagSet(mask)
            return (r & args[0]) != 0 ? 1u : 0u;
        case 167: // SendMessageStruct(target, message)
        case 169: // PostMessageStruct(target, message)
            LogWords(reinterpret_cast<void *>(static_cast<uintptr_t>(args[1])), 4);
            return r;
        }
        return r;
    case kMgr:
        switch (slot) {
        case 13: // PostWinMessageStruct(target, message)
            LogWords(reinterpret_cast<void *>(static_cast<uintptr_t>(args[1])), 4);
            return r;
        case 21: { // DestroyWindow(window): the window leaves its parent's list
            if (gList) {
                auto &w = gList->windows;
                for (auto it = w.begin(); it != w.end(); ++it) {
                    if (Word(*it) == args[0]) {
                        w.erase(it);
                        break;
                    }
                }
            }
            const uint32_t bit = (gDestroyBits >> (gDestroyN++ & 31)) & 1u;
            return bit;
        }
        }
        return r;
    case kBuffer:
        switch (slot) {
        case 0: // QueryInterface(iid, out): a draw context's buffer face
            if (r & 1) *reinterpret_cast<void **>(static_cast<uintptr_t>(args[1])) = &gRefs[r % 6];
            return r & 1;
        case 15: { // GetNativeColorType(): the {format, bits} pair through the hidden result pointer
            auto *type = reinterpret_cast<uint32_t *>(static_cast<uintptr_t>(args[0]));
            type[0] = r % 11;
            type[1] = r >> 8;
            return args[0];
        }
        case 31: WriteRGB(r, args[1], args[2], args[3]); return r;
        }
        return r;
    case kGraphics:
        if (slot == 3) { // CreateBuffer(out)
            if (r & 1) *reinterpret_cast<void **>(static_cast<uintptr_t>(args[0])) = &gBuffer;
            return r & 1;
        }
        if (slot == 36) WriteRGB(r, args[1], args[2], args[3]);
        return r;
    case kFramework: // GetSystemService(service, iid, out): the draw system or nothing
        if (slot != 5) return r;
        if (r & 1) *reinterpret_cast<void **>(static_cast<uintptr_t>(args[2])) = &gDrawSystem;
        return r & 1;
    case kDrawSystem: // CreateBuffer(out, width, height, format)
        if (slot != 5) return r;
        if (r & 1) *reinterpret_cast<void **>(static_cast<uintptr_t>(args[0])) = &gBuffer;
        return r & 1;
    case kRef:
        if (slot == 3) gLog.push_back(gCur ? gCur->obj[0xb0] : 0u); // FilterMessage sees the calling flag
        return r;
    case kFilter: // Matches(window)
        return (r >> (TagOf(reinterpret_cast<void *>(static_cast<uintptr_t>(args[0]))) & 31)) & 1u;
    default:
        return r;
    }
}

// The slots declared bool (from the generated interfaces): a fake answers 0 or 1 there, as real code does (callers
// read only the low byte, and our code may pass a bool on where the original normalised it, or the other way).
bool ReturnsBool(Kind kind, int slot)
{
    static const int kWinBool[] = {0, 3, 4, 5, 7, 9, 12, 19, 20, 21, 22, 23, 24, 25, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36,
                                   37, 42, 43, 44, 45, 68, 71, 76, 77, 81, 82, 86, 87, 88, 90, 92, 93, 96, 101, 102, 113, 115,
                                   118, 126, 127, 128, 129, 130, 134, 135, 136, 137, 138, 139, 147, 148, 149, 150, 151, 152, 153,
                                   154, 155, 156, 157, 158, 159, 160, 161, 162, 163, 164, 165, 167, 169, 171, 172};
    static const int kMgrBool[] = {4, 5, 7, 8, 9, 10, 11, 15, 16, 18, 19, 21, 22, 24, 30, 31};
    static const int kBufferBool[] = {3, 4, 5, 6, 7, 8, 18, 24, 25, 26, 28, 29, 31, 33, 38};
    auto in = [slot](const int *b, const int *e) { return std::find(b, e, slot) != e; };
    switch (kind) {
    case kWin: return in(std::begin(kWinBool), std::end(kWinBool));
    case kMgr: return in(std::begin(kMgrBool), std::end(kMgrBool));
    case kBuffer: return in(std::begin(kBufferBool), std::end(kBufferBool));
    default: return false;
    }
}

uint32_t Hit(int slot, void *self, int argc, uint32_t *args)
{
    const Kind kind = IsWindow(self) ? kWin : static_cast<Fake *>(self)->kind;
    const uint32_t v = HitRaw(kind, slot, self, argc, args);
    return ReturnsBool(kind, slot) ? ((v & 0xffu) != 0 ? 1u : 0u) : v;
}

template <int S> uint32_t __fastcall G0(void *self, void *)
{
    uint32_t a[1] = {0};
    return Hit(S, self, 0, a);
}
template <int S> uint32_t __fastcall G1(void *self, void *, uint32_t a0)
{
    uint32_t a[] = {a0};
    return Hit(S, self, 1, a);
}
template <int S> uint32_t __fastcall G2(void *self, void *, uint32_t a0, uint32_t a1)
{
    uint32_t a[] = {a0, a1};
    return Hit(S, self, 2, a);
}
template <int S> uint32_t __fastcall G3(void *self, void *, uint32_t a0, uint32_t a1, uint32_t a2)
{
    uint32_t a[] = {a0, a1, a2};
    return Hit(S, self, 3, a);
}
template <int S> uint32_t __fastcall G4(void *self, void *, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
    uint32_t a[] = {a0, a1, a2, a3};
    return Hit(S, self, 4, a);
}
template <int S> uint32_t __fastcall G5(void *self, void *, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4)
{
    uint32_t a[] = {a0, a1, a2, a3, a4};
    return Hit(S, self, 5, a);
}

template <int S, int N> void *Pick()
{
    if constexpr (N == 0) return reinterpret_cast<void *>(&G0<S>);
    else if constexpr (N == 1) return reinterpret_cast<void *>(&G1<S>);
    else if constexpr (N == 2) return reinterpret_cast<void *>(&G2<S>);
    else if constexpr (N == 3) return reinterpret_cast<void *>(&G3<S>);
    else if constexpr (N == 4) return reinterpret_cast<void *>(&G4<S>);
    else return reinterpret_cast<void *>(&G5<S>);
}

// cIGZWin's stack-argument count per slot.
constexpr int kWinArgc[173] = {
    2, 0, 0, 1, 0, 0, 0, 1, 0, 1, 0, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 0, 1, 0, 0, 1, 1, 1, 1, 1,
    2, 3, 3, 1, 1, 1, 1, 3, 3, 3, 3, 2, 2, 2, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 1, 1, 2, 1, 4, 1, 2, 2, 2, 0,
    4, 2, 1, 2, 2, 2, 3, 2, 0, 1, 0, 1, 1, 2, 1, 0, 0, 0, 0, 0, 1, 0, 1, 2, 2, 2, 1, 0, 2, 1, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 3, 1, 1, 3, 3, 2, 2, 1, 1, 2, 2, 2, 1, 1, 1, 1, 1, 2, 2, 1, 1, 1, 0,
    1, 0, 0, 1, 1, 0, 1, 1, 1, 1, 1, 2, 2, 1, 1, 3, 3, 3, 3, 3, 4, 2, 1, 1, 1, 2, 5, 2, 5, 2, 1, 2, 2};

template <size_t... I> void FillWinVt(void **vt, std::index_sequence<I...>)
{
    ((vt[I] = Pick<static_cast<int>(I), kWinArgc[I]>()), ...);
}

// cIGZWinMgr's stack-argument count per slot.
constexpr int kMgrArgc[40] = {2, 0, 0, 0, 1, 2, 0, 3, 4, 3, 5, 2, 5, 2, 0, 1, 1, 0, 1, 1,
                              1, 1, 1, 2, 1, 0, 0, 1, 1, 0, 1, 1, 1, 0, 2, 3, 2, 0, 1, 0};

template <size_t... I> void FillMgrVt(void **vt, std::index_sequence<I...>)
{
    ((vt[I] = Pick<static_cast<int>(I), kMgrArgc[I]>()), ...);
}

void *gWinVt[173];
void *gMgrVt[40], *gCursorsVt[12], *gBufferVt[40], *gGraphicsVt[40], *gRefVt[6], *gFilterVt[1], *gFrameworkVt[8],
    *gDrawSystemVt[8];

void InitFakes()
{
    static bool done = false;
    if (done) return;
    done = true;
    gLog.reserve(1 << 16); // the log never reallocates inside a call (a delete there would be recorded)
    FillWinVt(gWinVt, std::make_index_sequence<173>{});
    FillMgrVt(gMgrVt, std::make_index_sequence<40>{});
    gCursorsVt[9] = Pick<9, 1>();
    gCursorsVt[10] = Pick<10, 1>();
    gBufferVt[0] = Pick<0, 2>();
    gBufferVt[1] = Pick<1, 0>();
    gBufferVt[2] = Pick<2, 0>();
    gBufferVt[3] = Pick<3, 4>();
    gBufferVt[4] = Pick<4, 0>();
    gBufferVt[6] = Pick<6, 1>();
    gBufferVt[7] = Pick<7, 1>();
    gBufferVt[15] = Pick<15, 1>();
    gBufferVt[21] = Pick<21, 2>();
    gBufferVt[24] = Pick<24, 0>();
    gBufferVt[25] = Pick<25, 2>();
    gBufferVt[30] = Pick<30, 3>();
    gBufferVt[31] = Pick<31, 4>();
    gGraphicsVt[2] = Pick<2, 0>();
    gGraphicsVt[3] = Pick<3, 1>();
    gGraphicsVt[8] = Pick<8, 0>();
    gGraphicsVt[34] = Pick<34, 3>();
    gGraphicsVt[36] = Pick<36, 4>();
    gRefVt[0] = Pick<0, 2>();
    gRefVt[1] = Pick<1, 0>();
    gRefVt[2] = Pick<2, 0>();
    gRefVt[3] = Pick<3, 2>();
    gRefVt[4] = Pick<4, 0>(); // a draw context buffer's GetContext
    gFrameworkVt[5] = Pick<5, 3>();
    gDrawSystemVt[2] = Pick<2, 0>();
    gDrawSystemVt[5] = Pick<5, 4>();
    gFilterVt[0] = Pick<0, 1>();
    for (int i = 0; i < 8; ++i) gPool[i] = Fake{gWinVt, i + 1, kWin, {}};
    gMgr = Fake{gMgrVt, 20, kMgr, {}};
    gCursors = Fake{gCursorsVt, 21, kCursors, {}};
    gBuffer = Fake{gBufferVt, 22, kBuffer, {}};
    gGraphics = Fake{gGraphicsVt, 23, kGraphics, {}};
    gFilter = Fake{gFilterVt, 24, kFilter, {}};
    gFramework = Fake{gFrameworkVt, 25, kFramework, {}};
    gDrawSystem = Fake{gDrawSystemVt, 26, kDrawSystem, {}};
    for (int i = 0; i < 6; ++i) gRefs[i] = Fake{gRefVt, 30 + i, kRef, {}};
}

ifaces::cIGZWin *PoolWin(int i)
{
    return reinterpret_cast<ifaces::cIGZWin *>(&gPool[i]);
}

uint32_t RandomValue(std::mt19937 &rng)
{
    switch (rng() % 5) {
    case 0: return 0;
    case 1: return 1;
    case 2: return rng() % 4;
    default: return static_cast<uint32_t>(rng());
    }
}

uint32_t PoolOrNull(std::mt19937 &rng)
{
    return (rng() % 3 == 0) ? 0u : Word(&gPool[rng() % 8]);
}

// The window slots whose result is a window (or another object the caller may call).
bool IsWindowResultSlot(int s)
{
    switch (s) {
    case 6: case 8: case 10: case 11: case 38: case 39: case 40: case 41: case 46: case 47: case 48: case 89:
    case 95: case 106: case 107: case 114: case 145: case 170:
        return true;
    }
    return false;
}

void RandomWindowRets(uint32_t *ret, std::mt19937 &rng)
{
    for (int s = 0; s < 173; ++s) ret[s] = IsWindowResultSlot(s) ? PoolOrNull(rng) : RandomValue(rng);
}

// New results for every fake. Parents (slot 11) form chains that end: the window's parent is any pool window, a
// pool window's parent a later one.
void RandomRets(std::mt19937 &rng)
{
    RandomWindowRets(gWinRet, rng);
    for (auto &p : gPool) RandomWindowRets(p.ret, rng);
    gWinRet[11] = (rng() % 4 == 0) ? 0u : Word(&gPool[rng() % 8]);
    for (int k = 0; k < 8; ++k)
        gPool[k].ret[11] = (k < 7 && rng() % 2) ? Word(&gPool[k + 1 + rng() % (7 - k)]) : 0u;
    for (Fake *f : {&gMgr, &gCursors, &gBuffer, &gGraphics, &gFilter, &gFramework, &gDrawSystem})
        for (auto &r : f->ret) r = RandomValue(rng);
    for (auto &f : gRefs)
        for (auto &r : f.ret) r = RandomValue(rng);
    gMgr.ret[3] = PoolOrNull(rng);
    gMgr.ret[23] = PoolOrNull(rng);
    gMgr.ret[33] = Word(&gCursors);
    gGraphics.ret[8] = rng() % 3 ? Word(&gBuffer) : 0u; // ActiveDrawBuffer
    gFilter.ret[0] = static_cast<uint32_t>(rng());
    for (auto &a : gAreaPtr) a = static_cast<int32_t>(rng() % 0x20000) - 0x10000;
    for (auto &area : gPoolArea) { // some empty
        area[0] = static_cast<int32_t>(rng() % 200) - 100;
        area[1] = static_cast<int32_t>(rng() % 200) - 100;
        area[2] = area[0] + static_cast<int32_t>(rng() % 120) - 20;
        area[3] = area[1] + static_cast<int32_t>(rng() % 120) - 20;
    }
    gDestroyBits = (rng() % 3 == 0) ? 0xffffffffu : static_cast<uint32_t>(rng());
    gVisitStop = static_cast<int>(rng() % 6);
}

// ---- one window, built the same on both sides ----

using PropertyMap = std::map<uint32_t, ifaces::cIGZVariant *>;
using HookList = std::list<cGZWin::MessageHook>;

struct World {
    Case base;
    std::vector<ifaces::cIGZWin *> children;
    uint32_t lockCount = 0;
    std::vector<std::pair<uint32_t, Fake *>> properties; // values may be null
    std::vector<Fake *> hooks, removed;
    const char *caption = nullptr; // constructs a cRZString at +0x60
};

cGZWin *WinOf(Side &s)
{
    return reinterpret_cast<cGZWin *>(s.c.obj);
}

void Prepare(Side &s, const World &w)
{
    s.c = w.base;
    s.extra.clear();
    SetPtr(s.c, 0x00, gWinVt);
    SetPtr(s.c, 0x04, &gMgr);
    s.list = new cGZWin::ChildList{{w.children.begin(), w.children.end()}, w.lockCount};
    SetPtr(s.c, 0x54, s.list);
    cGZWin *win = WinOf(s);
    new (&win->mProperties) PropertyMap();
    for (auto &p : w.properties) win->mProperties.insert({p.first, reinterpret_cast<ifaces::cIGZVariant *>(p.second)});
    new (&win->mMessageHooks) HookList();
    for (Fake *h : w.hooks)
        win->mMessageHooks.push_back(cGZWin::MessageHook(reinterpret_cast<ifaces::cIGZWinMessageFilter *>(h)));
    new (&win->mRemovedHooks) HookList();
    for (Fake *h : w.removed)
        win->mRemovedHooks.push_back(cGZWin::MessageHook(reinterpret_cast<ifaces::cIGZWinMessageFilter *>(h)));
    if (w.caption) new (&win->mCaption) cRZString(w.caption);
}

void Teardown(Side &s, const World &w)
{
    cGZWin *win = WinOf(s);
    win->mProperties.~PropertyMap();
    win->mMessageHooks.~HookList();
    win->mRemovedHooks.~HookList();
    if (w.caption) win->mCaption.~cRZString();
    if (Word(win->mChildren) != Word(s.list)) delete win->mChildren;
    delete s.list;
    s.list = nullptr;
}

enum Ret { kVoid, kBool, kWord, kPtr, kIsList };

struct Result {
    uint32_t ret;
    std::vector<uint32_t> log, state, extra;
    Case c;
    std::vector<uint8_t> pool; // the pool windows' bytes (MarkTreeDirty writes into them)
};

Result Capture(Side &s, uint32_t v, Ret kind)
{
    Result r;
    switch (kind) {
    case kVoid: r.ret = 0; break;
    case kBool: r.ret = v & 0xffu; break;
    case kWord: r.ret = v; break;
    case kPtr: r.ret = Norm(v); break;
    case kIsList: r.ret = v == Word(s.list) ? 1u : 0u; break;
    }
    r.log = gLog;
    r.c = s.c;
    r.pool.assign(reinterpret_cast<const uint8_t *>(gPool), reinterpret_cast<const uint8_t *>(gPool) + sizeof(gPool));
    r.extra = s.extra;
    cGZWin *win = WinOf(s);
    // The child list (still the window's), its windows and lock count; then the containers.
    r.state.push_back(Word(win->mChildren) == Word(s.list) ? 1u : 0u);
    for (auto *child : s.list->windows) r.state.push_back(Word(child));
    r.state.push_back(0xEEEEu);
    r.state.push_back(s.list->lockCount);
    if (Word(win->mChildren) != Word(s.list)) { // a copy replaced the list (WritableChildren)
        for (auto *child : win->mChildren->windows) r.state.push_back(Word(child));
        r.state.push_back(0xC0C0u);
        r.state.push_back(win->mChildren->lockCount);
    }
    for (auto &p : win->mProperties) {
        r.state.push_back(p.first);
        r.state.push_back(Word(p.second));
    }
    r.state.push_back(0xEEEEu);
    for (auto &h : win->mMessageHooks) r.state.push_back(Word(h.Get()));
    r.state.push_back(0xEEEEu);
    for (auto &h : win->mRemovedHooks) r.state.push_back(Word(h.Get()));
    return r;
}

// Compares the window bodies outside the child-list pointer (+0x54), the containers (+0x98..+0xb0) and, with a
// caption, the string (+0x60..+0x80): those hold heap addresses, compared by content above.
bool SameBody(const Result &a, const Result &b, bool caption)
{
    for (uint32_t i = 0; i < sizeof(a.c.obj); ++i) {
        if (i >= 0x54 && i < 0x58) continue;
        if (i >= 0x98 && i < 0xb0) continue;
        if (caption && i >= 0x60 && i < 0x80) continue;
        if (a.c.obj[i] != b.c.obj[i]) return false;
    }
    return std::memcmp(a.c.out, b.c.out, sizeof(a.c.out)) == 0 && std::memcmp(a.c.front, b.c.front, sizeof(a.c.front)) == 0 &&
           std::memcmp(a.c.back, b.c.back, sizeof(a.c.back)) == 0;
}

// Runs `call(fn, side)` with the original and ours on the same world and compares everything.
template <class Call>
void Run(difftest::Context &ctx, const char *name, uint32_t rva, void *ours, const World &w, Ret kind, Call call)
{
    void *const fns[2] = {ctx.image.At(rva), ours};
    Result r[2];
    static uint8_t pool[sizeof(gPool)];
    std::memcpy(pool, gPool, sizeof(gPool));
    for (int i = 0; i < 2; ++i) {
        Side &s = gSides[i];
        std::memcpy(gPool, pool, sizeof(gPool));
        Prepare(s, w);
        gCur = &s.c;
        gList = s.list;
        gDestroyN = 0;
        gVisits = 0;
        gLog.clear();
        const uint32_t v = call(fns[i], s);
        r[i] = Capture(s, v, kind);
        gCur = nullptr;
        gList = nullptr;
        Teardown(s, w);
        gLog.clear();
    }
    ++ctx.cases;
    if (r[0].ret != r[1].ret) ctx.Fail("%s: result original %x, ours %x", name, r[0].ret, r[1].ret);
    if (r[0].log != r[1].log) {
        size_t at = 0;
        while (at < r[0].log.size() && at < r[1].log.size() && r[0].log[at] == r[1].log[at]) ++at;
        auto around = [at](const std::vector<uint32_t> &log) {
            std::string t;
            for (size_t k = at > 2 ? at - 2 : 0; k < log.size() && k < at + 4; ++k) {
                char b[16];
                std::snprintf(b, sizeof(b), "%x ", log[k]);
                t += b;
            }
            return t;
        };
        ctx.Fail("%s: calls differ at word %zu (original %zu words: %s; ours %zu: %s)", name, at, r[0].log.size(),
                 around(r[0].log).c_str(), r[1].log.size(), around(r[1].log).c_str());
    }
    if (!SameBody(r[0], r[1], w.caption != nullptr)) ctx.Fail("%s: window or output state differs", name);
    if (r[0].state != r[1].state) ctx.Fail("%s: child list or containers differ", name);
    if (r[0].pool != r[1].pool) ctx.Fail("%s: a pool window's body differs", name);
    if (r[0].extra != r[1].extra) {
        std::string a, b;
        for (uint32_t v : r[0].extra) a += std::to_string(v) + " ";
        for (uint32_t v : r[1].extra) b += std::to_string(v) + " ";
        ctx.Fail("%s: test-specific state differs (original %s, ours %s)", name, a.c_str(), b.c_str());
    }
    if (!CanariesIntact(r[0].c)) ctx.Fail("%s: original overwrote a canary", name);
    if (!CanariesIntact(r[1].c)) ctx.Fail("%s: our code overwrote a canary", name);
}

// Calls a code address as thiscall with 32-bit arguments.
template <class... A> uint32_t Call(void *fn, Side &s, A... args)
{
    return reinterpret_cast<uint32_t(__thiscall *)(void *, A...)>(fn)(s.c.obj, args...);
}

uint32_t OutWord(Side &s, int i = 0)
{
    return Word(OutArea(s.c) + 4 * i);
}

// A random world: random bytes, a child list of up to five pool windows (repeats allowed) and new fake results.
World RandomWorld(std::mt19937 &rng)
{
    World w;
    Randomize(w.base, rng);
    w.base.obj[0xb0] = static_cast<uint8_t>(rng() % 2); // mCallingHooks is a bool
    for (int n = static_cast<int>(rng() % 6); n > 0; --n) w.children.push_back(PoolWin(static_cast<int>(rng() % 8)));
    w.lockCount = static_cast<uint32_t>(rng() % 3);
    RandomRets(rng);
    return w;
}

// Coordinates where the sums the functions make cannot overflow.
int32_t Coord(std::mt19937 &rng)
{
    return static_cast<int32_t>(rng() % 0x20000) - 0x10000;
}

void RandomArea(World &w, std::mt19937 &rng)
{
    for (uint32_t off = 0xc8; off < 0xd8; off += 4) Set32(w.base, off, static_cast<uint32_t>(Coord(rng)));
}

uint32_t RandomPoolArg(std::mt19937 &rng)
{
    return (rng() % 5 == 0) ? Word(&gRefs[0]) : Word(&gPool[rng() % 8]);
}

constexpr int kCases = 300;

template <class Setup, class Call>
void Each(difftest::Context &ctx, const char *name, uint32_t rva, void *ours, Ret kind, uint32_t seed, Setup setup, Call call)
{
    InitFakes();
    std::mt19937 rng(seed);
    for (int i = 0; i < kCases; ++i) {
        World w = RandomWorld(rng);
        setup(w, rng, i);
        Run(ctx, name, rva, ours, w, kind, call);
    }
}

auto NoSetup = [](World &, std::mt19937 &, int) {};

uint32_t gMessage[4] = {0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u};

void *__cdecl FakeGraphics()
{
    return gGraphicsPtr;
}

// Stands in for 0x933c9e (the buffer area): logs and writes the buffer area from the window's tag result.
void __fastcall FakeBufferArea(void *self, void *)
{
    gLog.push_back(0xBA000000u | Norm(Word(self)));
    auto *area = reinterpret_cast<int32_t *>(static_cast<uint8_t *>(self) + 0xd8);
    for (int i = 0; i < 4; ++i) area[i] = gAreaPtr[i] ^ static_cast<int32_t>(gWinRet[i]);
}

bool __cdecl FakeVisitor(void *window, uint32_t id, void *value, void *context)
{
    gLog.push_back(0x7151u);
    gLog.push_back(Norm(Word(window)));
    gLog.push_back(id);
    gLog.push_back(Word(value));
    gLog.push_back(Word(context));
    return ++gVisits < gVisitStop;
}

} // namespace
