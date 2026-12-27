// cGZWin's constructor (0x92ff2a), destructor (0x930094) and deleting destructor (0x93016d) against the original,
// through drawfx recording fakes (tests/drawfx.h). The window is built in a block of random bytes. Its window
// manager comes from the cache cell 0x10f51ac or, when that is empty, from the framework (game global 0x10c9378, slot 5
// answers the manager or nothing); it is the gWm fake or absent. Between construction and destruction the window gets
// at random: child windows (fakes; the manager's DestroyWindow takes the first one off the list, as the real manager
// does through RemoveChild), an owner, a property, a message hook and the activated (0x4000) and timer (0x2000)
// flags, so the destructor's DestroyChildren, Teardown and unregistering all run. Each case builds the same world
// twice, runs the original on one and ours on the other, and compares the logs (calls, arguments, notes of the
// result and the fakes' reference counts) and the window's bytes after construction and after destruction.
#include "difftest.h"
#include "code_patch.h"
#include "drawfx.h"
#include "game/game.h"
#include "gz/cGZFadeTmpWin.h"
#include "gz/cGZWin.h"
#include "ifaces/cIGZWinMessageFilter.h"
#include "vt_pairs.h" // our cGZWin and cRZString tables (vtable pairs) in the byte compares

#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {

using drawfx::Fake;
using drawfx::Iface;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;

constexpr Slot kUnknown{0, Ret::Int, false, "", ""};

// A counted object (the owner, the property value, the message hook): only its reference counting is called.
constexpr Slot kCountedSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"}, {0, Ret::Int, true, "AddRef", ""}, {0, Ret::Int, true, "Release", ""},
};
constexpr Iface kCounted{"Counted", 3, kCountedSlots};

// The framework (game global 0x10c9378): slot 5 (id, iid, out) hands out a service.
constexpr Slot kFrameworkSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"}, {0, Ret::Int, true, "AddRef", ""}, {0, Ret::Int, true, "Release", ""},
    kUnknown, kUnknown, {3, Ret::Int, true, "GetService", "iia"},
};
constexpr Iface kFramework{"Framework", 6, kFrameworkSlots};

constexpr uint32_t kMgrCell = 0x10f51ac;   // GetCachedServiceObjectD's cache
constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr size_t kBlock = sizeof(cGZWin);
constexpr uint32_t kBlockTag = 0x7b000000;
alignas(16) uint8_t gBlock[kBlock];

Fake gWm, gFw, gKeyboard, gOwner, gVariant, gHook;
Fake gChild[3];

cGZWin *Win() { return reinterpret_cast<cGZWin *>(gBlock); }
cGZWin *gTarget = nullptr; // the window whose children the manager's DestroyWindow takes

// The framework's slot 5: the window manager (counted) for the manager's ids when value[0] is set, else nothing.
uint32_t GetService(Fake &f, const uint32_t *a)
{
    auto *out = reinterpret_cast<void **>(uintptr_t(a[2]));
    if (!f.value[0] || a[0] != 0xa417445e || a[1] != 0x5a4) return 0;
    ++gWm.refs;
    *out = &gWm;
    return 1;
}
// The manager's DestroyWindow (slot 21): the window leaves its parent's list (released), as the manager's
// RemoveChild does; answers value[0].
uint32_t DestroyWindow(Fake &f, const uint32_t *a)
{
    if (gTarget) {
        auto &windows = gTarget->mChildren->windows;
        for (auto it = windows.begin(); it != windows.end(); ++it)
            if (P(*it) == a[0]) {
                windows.erase(it);
                reinterpret_cast<Fake *>(uintptr_t(a[0]))->refs--;
                break;
            }
    }
    return f.value[0] & 1;
}

// The game's operator new (0x824632) and sized delete (0x824624), redirected to ours for the scope of a test: the
// image's CRT heap is not initialised in the harness.
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
struct GameHeap {
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch deletes{0x824624, shape::CodeOf(&GameDelete)};
};

class Services {
public:
    Services()
    {
        cells_.Set(kMgrCell, 0u);
        cells_.Set(kFrameworkCell, 0u);
    }

private:
    drawfx::Cells cells_;
};

// The world for a seed: the fakes and the service cells (the manager cached, offered by the framework, or absent).
void Build(uint32_t seed)
{
    std::mt19937 rng(seed * 7919u + 13);
    for (uint8_t &b : gBlock) b = uint8_t(rng());
    gWm.Reset<fx_slots::cIGZWinMgr>(10);
    gFw.Reset<kFramework>(11);
    gKeyboard.Reset<kCounted>(12);
    gOwner.Reset<kCounted>(13);
    gVariant.Reset<kCounted>(14);
    gHook.Reset<kCounted>(15);
    for (int i = 0; i < 3; ++i) gChild[i].Reset<fx_slots::cIGZWin>(20 + i);
    drawfx::AddRange(gBlock, kBlock, kBlockTag);
    gWm.Returns(39, P(&gKeyboard));
    gWm.Returns(18, rng());
    gWm.value[0] = rng();
    gWm.On(21, DestroyWindow);
    gFw.value[0] = rng() % 3 != 0;
    gFw.On(5, GetService);
    const uint32_t where = rng() % 3; // 0: cached, 1: from the framework, 2: none
    *GameAddress<uint32_t>(kMgrCell) = where == 0 ? P(&gWm) : 0;
    *GameAddress<uint32_t>(kFrameworkCell) = where == 1 ? P(&gFw) : rng() % 2 ? P(&gFw) : 0;
    if (where == 2) gFw.value[0] = 0;
    gTarget = nullptr;
}

// What the destructor will meet, drawn from rng: children (only with a manager: with none the original calls
// through null), an owner, a property, a message hook and the activated / timer flags. The framework answers the
// destructor's query at random.
void Furnish(std::mt19937 &rng)
{
    cGZWin *w = Win();
    gTarget = w;
    if (w->mWinMgr) {
        const uint32_t children = rng() % 4;
        for (uint32_t i = 0; i < children; ++i) w->mChildren->windows.push_back(reinterpret_cast<ifaces::cIGZWin *>(&gChild[i]));
    }
    if (rng() % 2) w->mOwner = reinterpret_cast<cIGZUnknown *>(&gOwner);
    if (rng() % 2) w->mProperties[rng()] = reinterpret_cast<ifaces::cIGZVariant *>(&gVariant);
    if (rng() % 2) w->mMessageHooks.emplace_back(reinterpret_cast<ifaces::cIGZWinMessageFilter *>(&gHook));
    // Activated (Teardown runs Hide, which asks the manager for the focus) and timer windows only with a manager.
    if (w->mWinMgr && rng() % 2) w->mFlags |= 0x4000;
    if (w->mWinMgr && rng() % 3 == 0) w->mFlags |= 0x2000;
    gFw.value[0] = rng() % 3 != 0;
    if (rng() % 4 == 0) *GameAddress<uint32_t>(kFrameworkCell) = 0;
}

void NoteRefs()
{
    drawfx::Note("wm.refs", uint32_t(gWm.refs));
    drawfx::Note("owner.refs", uint32_t(gOwner.refs));
    drawfx::Note("variant.refs", uint32_t(gVariant.refs));
    drawfx::Note("hook.refs", uint32_t(gHook.refs));
    for (const Fake &c : gChild) drawfx::Note("child.refs", uint32_t(c.refs));
    drawfx::Note("mgr cell", drawfx::Norm(*GameAddress<uint32_t>(kMgrCell)));
}

// The words that hold heap blocks the sides allocate apart: the child block (+0x54) and the containers' heads
// (+0x98, +0xa0, +0xa8). Everything else is compared.
constexpr uint32_t kHeapWords[] = {0x54, 0x98, 0xa0, 0xa8};
bool HeapWord(uint32_t offset)
{
    for (uint32_t w : kHeapWords)
        if (offset >= w && offset < w + 4) return true;
    return false;
}

uint32_t OrigCtor(difftest::Context &ctx, void *self) { return ctx.Original<uint32_t(__thiscall *)(void *)>(0x92ff2a)(self); }
void OrigDtor(difftest::Context &ctx, void *self) { ctx.Original<void(__thiscall *)(void *)>(0x930094)(self); }

// Side 0 runs the original constructor / destructor when ctor0 / dtor0, side 1 when ctor1 / dtor1 (else ours).
void Lifetime(difftest::Context &ctx, const char *what, bool ctor0, bool ctor1, bool dtor0, bool dtor1)
{
    Services services;
    GameHeap heap;
    static uint8_t afterCtor[2][kBlock];
    static uint8_t afterDtor[2][kBlock];
    for (uint32_t seed = 0; seed < 400; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            const bool origCtor = side == 0 ? ctor0 : ctor1;
            const bool origDtor = side == 0 ? dtor0 : dtor1;
            auto out = drawfx::Side([&] { Build(seed); },
                                    [&] {
                                        std::mt19937 rng(seed * 2654435761u + 7);
                                        const uint32_t result = origCtor ? OrigCtor(ctx, gBlock)
                                                                         : P(cGZWinAdapters::Construct(gBlock, nullptr));
                                        drawfx::Note("result", drawfx::Norm(result));
                                        NoteRefs();
                                        std::memcpy(afterCtor[side], gBlock, kBlock);
                                        Furnish(rng);
                                        if (origDtor) OrigDtor(ctx, gBlock);
                                        else cGZWinAdapters::Destruct(Win(), nullptr);
                                        gTarget = nullptr;
                                        NoteRefs();
                                        std::memcpy(afterDtor[side], gBlock, kBlock);
                                    });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], what, seed, errors)) break;
        bool failed = false;
        for (int pass = 0; pass < 2 && !failed; ++pass) {
            const uint8_t(*a)[kBlock] = pass == 0 ? afterCtor : afterDtor;
            for (uint32_t i = 0; i < kBlock; ++i)
                if (!HeapWord(i) && a[0][i] != a[1][i] &&
                    !vtpair::Same(vtpair::WordAt(a[0], i & ~3u), vtpair::WordAt(a[1], i & ~3u))) {
                    ctx.Fail("%s seed %u: after the %s, window byte +%#x differs: orig %02x ours %02x", what, seed,
                             pass == 0 ? "constructor" : "destructor", i, a[0][i], a[1][i]);
                    failed = true;
                    break;
                }
        }
        if (failed) break;
    }
}

} // namespace

DIFF_TEST(cGZWin_Construct, 0x92ff2a) { Lifetime(ctx, "Construct", true, false, true, true); }
DIFF_TEST(cGZWin_Destruct, 0x930094) { Lifetime(ctx, "Destruct", true, true, true, false); }

// The deleting destructor (slot 170) on a heap window (flag 1 frees it with the game's operator delete; both CRTs
// share the process heap) and on the block (flag clear): the calls it makes and its result.
DIFF_TEST(cGZWin_DeletingDestructor, 0x93016d)
{
    Services services;
    GameHeap heap;
    for (uint32_t seed = 0; seed < 300; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side([&] { Build(seed); },
                                    [&] {
                                        std::mt19937 rng(seed + 99);
                                        const uint32_t flags = (rng() & ~1u) | (seed % 2);
                                        void *memory = gBlock;
                                        if (flags & 1) {
                                            memory = ::operator new(kBlock);
                                            drawfx::AddRange(memory, kBlock, kBlockTag + 0x10000);
                                        }
                                        cGZWin *w = cGZWinAdapters::Construct(memory, nullptr);
                                        gTarget = w;
                                        if (w->mWinMgr && rng() % 2)
                                            w->mChildren->windows.push_back(reinterpret_cast<ifaces::cIGZWin *>(&gChild[0]));
                                        if (w->mWinMgr && rng() % 2) w->mFlags |= 0x4000;
                                        const uint32_t result =
                                            side == 0 ? ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(0x93016d)(w, flags)
                                                      : P(cGZWinAdapters::DeletingDestructor(w, nullptr, flags));
                                        gTarget = nullptr;
                                        drawfx::Note("result is this", result == P(w));
                                        NoteRefs();
                                    });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "DeletingDestructor", seed, errors)) break;
    }
}

// ---- cGZFadeTmpWin (src/gz/cGZFadeTmpWin.size.cpp) ----

namespace {

// The fade window's constructor needs a manager: SetFlag's timer registration calls it without a check.
void BuildWithManager(uint32_t seed)
{
    Build(seed);
    *GameAddress<uint32_t>(kMgrCell) = P(&gWm);
}

// What the constructor leaves for the comparison besides the bytes: the result, the flags and the properties' ids
// (the no-fade-out property only needs to be present).
void NoteFadeWin(uint32_t result)
{
    drawfx::Note("result", drawfx::Norm(result));
    drawfx::Note("flags", Win()->mFlags);
    drawfx::Note("properties", uint32_t(Win()->mProperties.size()));
    for (const auto &property : Win()->mProperties) drawfx::Note("property", property.first);
    NoteRefs();
}

bool gFading;
uint32_t __fastcall StandIsFading(void *self, void *) // 0x9339e8
{
    drawfx::Note("IsFading", drawfx::Norm(self));
    return gFading;
}

} // namespace

// 0x92fda9: the original against ours in the random block (the original destructor after both), the bytes compared
// after construction as in cGZWin_Construct.
DIFF_TEST(cGZFadeTmpWin_Construct, 0x92fda9)
{
    Services services;
    GameHeap heap;
    static uint8_t afterCtor[2][kBlock];
    for (uint32_t seed = 0; seed < 300; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side([&] { BuildWithManager(seed); },
                                    [&] {
                                        const uint32_t result =
                                            side == 0 ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x92fda9)(gBlock)
                                                      : P(cGZFadeTmpWinAdapters::Construct(gBlock, nullptr));
                                        NoteFadeWin(result);
                                        std::memcpy(afterCtor[side], gBlock, kBlock);
                                        OrigDtor(ctx, gBlock);
                                        NoteRefs();
                                    });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "FadeTmpWin_Construct", seed, errors)) break;
        bool failed = false;
        for (uint32_t i = 0; i < kBlock && !failed; ++i)
            if (!HeapWord(i) && afterCtor[0][i] != afterCtor[1][i] &&
                !vtpair::Same(vtpair::WordAt(afterCtor[0], i & ~3u), vtpair::WordAt(afterCtor[1], i & ~3u))) {
                ctx.Fail("FadeTmpWin_Construct seed %u: window byte +%#x differs: orig %02x ours %02x", seed, i,
                         afterCtor[0][i], afterCtor[1][i]);
                failed = true;
            }
        if (failed) break;
    }
}

// 0x930f46 (slot 164): a fade window still fading or done (IsFading stood in for on both sides), the manager's
// DestroyWindow answering at random; the calls and the result compared.
DIFF_TEST(cGZFadeTmpWin_OnTick, 0x930f46)
{
    Services services;
    GameHeap heap;
    shape::StandIn fading{0x9339e8u, &cGZWin::IsFading, &StandIsFading};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side([&] { BuildWithManager(seed); },
                                    [&] {
                                        std::mt19937 rng(seed + 31);
                                        cGZFadeTmpWin *w = cGZFadeTmpWinAdapters::Construct(gBlock, nullptr);
                                        gFading = rng() % 2 != 0;
                                        const uint32_t time = rng();
                                        const bool result =
                                            side == 0 ? ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x930f46)(w, time)
                                                      : cGZFadeTmpWinAdapters::OnTick(w, nullptr, time);
                                        drawfx::Note("result", result);
                                        cGZWinAdapters::Destruct(w, nullptr);
                                        NoteRefs();
                                    });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "FadeTmpWin_OnTick", seed, errors)) break;
    }
}

// Slot 170 through each side's own table: the game's (0xe5320c, cGZWin's shared 0x93016d) on an original-built fade
// window, ours (the compiler's deleting destructor) on one we built. On the heap (flag 1, a cGZFadeTmpWin-sized block
// freed by operator delete) or in the block (flag clear): the calls, the timer-window removal and the result.
DIFF_TEST(cGZFadeTmpWin_DeletingDestructor, 0x93016d)
{
    Services services;
    GameHeap heap;
    using DeletingDestructor = void *(__thiscall *)(void *, uint32_t);
    for (uint32_t seed = 0; seed < 200; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side([&] { BuildWithManager(seed); },
                                    [&] {
                                        const uint32_t flags = seed % 2;
                                        void *memory = gBlock;
                                        if (flags & 1) {
                                            memory = ::operator new(sizeof(cGZFadeTmpWin));
                                            drawfx::AddRange(memory, sizeof(cGZFadeTmpWin), kBlockTag + 0x10000);
                                        }
                                        void *w = side == 0
                                                      ? reinterpret_cast<void *>(ctx.Original<uint32_t(__thiscall *)(void *)>(0x92fda9)(memory))
                                                      : static_cast<void *>(cGZFadeTmpWinAdapters::Construct(memory, nullptr));
                                        const DeletingDestructor destroy = (*static_cast<DeletingDestructor *const *>(w))[170];
                                        drawfx::Note("result is this", destroy(w, flags) == w);
                                        NoteRefs();
                                    });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "FadeTmpWin_DeletingDestructor", seed, errors)) break;
    }
}

// 0x92fded: two-argument constructor cGZWin(winMgr, keyboard). Original 0x92fded leaves mAnchorArea (+0x14..+0x23)
// and mClipArea (+0x44..+0x53) uninitialized; ours zero-initializes them, so those two 16-byte ranges are skipped
// when comparing the constructed object bytes.
DIFF_TEST(cGZWin_ConstructWithMgr, 0x92fded)
{
    Services services;
    GameHeap heap;
    using Ctor2Fn = cGZWin *(__thiscall *)(void *, ifaces::cIGZWinMgr *, cIGZKeyboard *);
    const auto origCtor = ctx.Original<Ctor2Fn>(0x92fded);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        drawfx::Log logs[2];
        uint8_t snap[2][kBlock];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side([&] { Build(seed); },
                                    [&] {
                                        std::mt19937 rng(seed * 4099u + 7);
                                        ifaces::cIGZWinMgr *const wm =
                                            (rng() % 3 != 0) ? reinterpret_cast<ifaces::cIGZWinMgr *>(&gWm) : nullptr;
                                        cIGZKeyboard *const kb =
                                            (rng() % 2 != 0) ? reinterpret_cast<cIGZKeyboard *>(&gKeyboard) : nullptr;
                                        cGZWin *const w =
                                            side == 0 ? origCtor(gBlock, wm, kb)
                                                      : cGZWinAdapters::ConstructWithMgr(gBlock, nullptr, wm, kb);
                                        drawfx::Note("result is this", w == Win());
                                        drawfx::Note("children empty", w->mChildren && w->mChildren->windows.empty());
                                        drawfx::Note("children lockCount", w->mChildren ? w->mChildren->lockCount : 99u);
                                        std::memcpy(snap[side], gBlock, kBlock);
                                        cGZWinAdapters::Destruct(w, nullptr);
                                        NoteRefs();
                                    });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWin_ConstructWithMgr", seed, errors)) break;
        // Compare every initialized byte (skipping vtable pairs, heap pointers, and uninitialized mAnchorArea/mClipArea).
        auto skipRange = [](size_t off) {
            return (off >= 0x14 && off < 0x24) || (off >= 0x44 && off < 0x54) || // uninitialized in original 0x92fded
                   (off >= 0x54 && off < 0x58) ||                                // mChildren heap pointer
                   (off >= 0x60 && off < 0x80) ||                                // mCaption (vtable + std::string)
                   (off >= 0x98 && off < 0xb0) ||                                // STL map/list head pointers
                   (off == 0x8f) || (off >= 0xb1 && off < 0xb4);                 // struct padding
        };
        if (!vtpair::IsTableOf(*reinterpret_cast<const uint32_t *>(snap[0]), vtpair::Side::Original, cGZWin::kVTable) ||
            !vtpair::IsTableOf(*reinterpret_cast<const uint32_t *>(snap[1]), vtpair::Side::Ours, cGZWin::kVTable)) {
            ctx.Fail("cGZWin_ConstructWithMgr seed %u: vtable mismatch", seed);
            break;
        }
        bool diff = false;
        for (size_t off = 4; off < kBlock; ++off) {
            if (skipRange(off)) continue;
            if (snap[0][off] != snap[1][off]) {
                ctx.Fail("cGZWin_ConstructWithMgr seed %u: byte +0x%zx orig 0x%02x ours 0x%02x", seed, off,
                         snap[0][off], snap[1][off]);
                diff = true;
                break;
            }
        }
        if (diff) break;
    }
}

// 0x933f49: cGZWin::SetDragOrigin(x, y) stores x at +0xc0 and y at +0xc4.
DIFF_TEST(cGZWin_SetDragOrigin, 0x933f49)
{
    using SetOriginFn = void(__thiscall *)(cGZWin *, int32_t, int32_t);
    const auto orig = ctx.Original<SetOriginFn>(0x933f49);
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed * 6151u + 3);
        uint8_t a[kBlock], b[kBlock];
        for (size_t i = 0; i < kBlock; ++i) a[i] = b[i] = static_cast<uint8_t>(rng());
        const int32_t x = static_cast<int32_t>(rng());
        const int32_t y = static_cast<int32_t>(rng());
        orig(reinterpret_cast<cGZWin *>(a), x, y);
        reinterpret_cast<cGZWin *>(b)->SetDragOrigin(x, y);
        ++ctx.cases;
        if (std::memcmp(a, b, kBlock) != 0) {
            ctx.Fail("cGZWin_SetDragOrigin seed %u: state mismatch for (%d, %d)", seed, x, y);
            break;
        }
    }
}
