// Differential tests for cTSWinNotification and its ramp (src/ui/cTSWinNotification.h / .cpp):
//   - cTSWinNotification: cGZWin +0 (0xdfee68, 173 slots), cITSWinNotification +0xF8 (0xdff120, 14 slots), sizeof 0x14c.
//   - cTSNotificationRamp: vtable 0xe02c94, sizeof 0x14.
//
// Covered RVAs (verified through our vtables):
//   0x7acdd4 ctor, 0x7acea7 dtor, 0x7aced8 deleting dtor (slot 170), 0x7ad0af QI (thunk 0x7ad0ef), 0x7ad01d Activate,
//   0x7ad1bb Teardown, 0x7ad013 OnTick (folded over 0x18a7a0), 0x7acf22 UpdatePosition, 0x7ad1d3 StartNext,
//   0x7acefa Enqueue, 0x7ad098 CheckTimeout, 0x6edfad SetTimedOut, 0x7ad1a6 SetPair, 0x3326e0 SetUserValue,
//   0x1e4d40 SetTimeout, 0x145520 GetTimeout, 0x1674d0 GetUserValue, 0x156110 IsMoving, 0x5b8509 AsIGZWin,
//   0x5c222a QueryServiceInto (the timer service getter, reached through the constructor),
//   the ramp 0x7d86c7 ctor, 0x7d8773 Start, 0x7d8715 Value, 0x7d8765 IsDone (all through the window's moves).
//
// The timer service is a recording fake the framework fake (game global 0x10c9378, slot 5) answers; the cGZWin base
// methods the class reaches (Activate, Teardown, MoveTo, SetFlag) are recording stand-ins on both sides.
//
// Narrowings (documented per docs/verification.md):
//   - The constructor test skips the fields the original leaves uninitialised (the move's start and end points: they are
//     written before use by StartNext); ours zero-initialises them (DEVIATION(init)).
//   - The std::deque of moves is compared through behaviour (the moves come back out in order, the heap blocks balance),
//     not its internal layout (the original's is the game's MSVC deque, ours the compiler's).
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/cGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ui/cTSWinNotification.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

constexpr uint32_t kRampVT = 0xe02c94;
constexpr uint32_t kWinVT = 0xdfee68;
constexpr uint32_t kFaceVT = 0xdff120;
constexpr uint32_t kFrameworkCell = 0x10c9378;

const vtpair::Entry kNotificationVtPairs[] = {
    {"cTSNotificationRamp", kRampVT, &cTSNotificationRamp::OwnVTable},
    {"cTSWinNotification", kWinVT, &cTSWinNotification::OwnVTable},
    {"cTSWinNotification+0xF8", kFaceVT, &cTSWinNotification::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kNotificationVtPairs);

using Word = uint32_t;
using Log = std::vector<Word>;

Log gLog;

void Emit(Word tag, Word a = 0, Word b = 0, Word c = 0)
{
    gLog.push_back(tag);
    gLog.push_back(a);
    gLog.push_back(b);
    gLog.push_back(c);
}

void *__cdecl TestGameNew(uint32_t size)
{
    void *p = ::operator new(size);
    std::memset(p, 0xc5, size);
    return p;
}
void __cdecl TestGameDelete(void *p, uint32_t size) { ::operator delete(p, size); }

template <typename R, typename... Args> R CallSlot(void *face, size_t slot, Args... args)
{
    using Fn = R(__thiscall *)(void *, Args...);
    void **vt = nullptr;
    std::memcpy(&vt, face, sizeof(vt));
    return reinterpret_cast<Fn>(vt[slot])(face, args...);
}

uint32_t ReadWord(const void *p, size_t off)
{
    uint32_t v = 0;
    std::memcpy(&v, static_cast<const uint8_t *>(p) + off, sizeof(v));
    return v;
}

bool SameLogs(difftest::Context &ctx, const Log &a, const Log &b, const char *label, int seed)
{
    if (a == b) return true;
    const size_t n = a.size() < b.size() ? a.size() : b.size();
    size_t first = n;
    for (size_t i = 0; i < n; ++i) {
        if (a[i] != b[i]) {
            first = i;
            break;
        }
    }
    ctx.Fail("%s (seed=%d): log mismatch at %zu (orig len=%zu ours len=%zu; orig=0x%x ours=0x%x)", label, seed, first,
             a.size(), b.size(), first < a.size() ? a[first] : 0u, first < b.size() ? b[first] : 0u);
    return false;
}

// ---- The timer service fake and the framework that hands it out ----

uint32_t gClock = 0;
int gTimerRefs = 0;
int gMode = 0; // 0: answers the timer service, 1: answers nothing (out null)
uint32_t gTimerAnswers = 0;

uint32_t __fastcall TimerQI(void *, void *, uint32_t, void **out)
{
    if (out) *out = nullptr;
    return 0;
}
uint32_t __fastcall TimerAddRef(void *, void *) { return static_cast<uint32_t>(++gTimerRefs); }
uint32_t __fastcall TimerRelease(void *, void *) { return static_cast<uint32_t>(--gTimerRefs); }
uint32_t __fastcall TimerGetTime(void *, void *)
{
    Emit(0x10, gClock);
    return gClock;
}
void *gTimerVT[8] = {reinterpret_cast<void *>(&TimerQI), reinterpret_cast<void *>(&TimerAddRef),
                     reinterpret_cast<void *>(&TimerRelease), reinterpret_cast<void *>(&TimerGetTime)};
void *gTimerObj[1] = {gTimerVT};

uint32_t __fastcall FrameworkGetService(void *, void *, uint32_t first, uint32_t second, void **out)
{
    Emit(0x20, first, second, static_cast<Word>(gMode));
    ++gTimerAnswers;
    if (!out) return 0;
    *out = nullptr;
    if (gMode == 0 && first == 0x68e9565a && second == 0x48e9562e) {
        ++gTimerRefs;
        *out = gTimerObj;
        return 1;
    }
    return 0;
}
void *gFrameworkVT[16] = {};
void *gFrameworkObj[1] = {gFrameworkVT};

// Sets the framework global for the scope of a test and restores it.
constexpr uint32_t kWinMgrCell = 0x10f51ac;

struct FrameworkScope {
    uint32_t saved;
    uint32_t savedWinMgr; // a cached window manager left by an earlier test would be called by RegisterWindow
    FrameworkScope()
        : saved(*GameAddress<uint32_t>(kFrameworkCell)), savedWinMgr(*GameAddress<uint32_t>(kWinMgrCell))
    {
        *GameAddress<uint32_t>(kWinMgrCell) = 0;
        gFrameworkVT[5] = reinterpret_cast<void *>(&FrameworkGetService);
        *GameAddress<uint32_t>(kFrameworkCell) = reinterpret_cast<uint32_t>(gFrameworkObj);
    }
    ~FrameworkScope()
    {
        *GameAddress<uint32_t>(kFrameworkCell) = saved;
        *GameAddress<uint32_t>(kWinMgrCell) = savedWinMgr;
    }
};

// ---- Stand-ins for the cGZWin base methods ----

bool gBaseActivateOk = true;
bool gBaseTeardownOk = true;

bool __fastcall FakeBaseActivate(cGZWin *self, void *)
{
    if (gBaseActivateOk) self->mFlags |= cGZWin::kFlagActivated;
    Emit(0x504, self->mFlags, gBaseActivateOk);
    return gBaseActivateOk;
}
bool __fastcall FakeBaseTeardown(cGZWin *self, void *)
{
    if (gBaseTeardownOk) self->mFlags &= ~cGZWin::kFlagActivated;
    Emit(0x505, self->mFlags, gBaseTeardownOk);
    return gBaseTeardownOk;
}
void __fastcall FakeMoveTo(cGZWin *self, void *, int32_t x, int32_t y)
{
    self->mArea[2] += x - self->mArea[0];
    self->mArea[3] += y - self->mArea[1];
    self->mArea[0] = x;
    self->mArea[1] = y;
    Emit(0x542, static_cast<Word>(x), static_cast<Word>(y));
}
uint32_t __fastcall FakeSetFlag(cGZWin *self, void *, uint32_t mask, uint32_t value)
{
    if (value)
        self->mFlags |= mask;
    else
        self->mFlags &= ~mask;
    Emit(0x553, mask, value, self->mFlags);
    return 0;
}

struct Stands {
    shape::StandIn act{0x9317d9, shape::OurVirtualBody<cGZWin>(&cGZWin::Activate), &FakeBaseActivate};
    shape::StandIn tear{0x9330c1, shape::OurVirtualBody<cGZWin>(&cGZWin::Teardown), &FakeBaseTeardown};
    shape::StandIn move{0x930f79, shape::OurVirtualBody<cGZWin>(&cGZWin::MoveTo), &FakeMoveTo};
    shape::StandIn flag{0x932c88, shape::OurVirtualBody<cGZWin>(&cGZWin::SetFlag), &FakeSetFlag};
};

// The words of the window's own state the constructor test compares (the uninitialised move points aside).
void DumpState(Log &out, void *obj)
{
    const auto *p = static_cast<const uint8_t *>(obj);
    out.push_back(p[0x110]);                                          // mMoving
    out.push_back(ReadWord(p, 0x114 + 4));                            // ramp end
    out.push_back(ReadWord(p, 0x114 + 8));                            // ramp speed
    out.push_back(ReadWord(p, 0x114 + 0xc));                          // ramp rate
    out.push_back(ReadWord(p, 0x114 + 0x10));                         // ramp deadline
    out.push_back(ReadWord(p, 0x128) == reinterpret_cast<uint32_t>(gTimerObj) ? 1u : ReadWord(p, 0x128)); // mTimer
    out.push_back(ReadWord(p, 0x13c));                                // user value
    out.push_back(ReadWord(p, 0x140));                                // timeout
    out.push_back(p[0x144]);                                          // timed out
    out.push_back(*reinterpret_cast<const uint16_t *>(p + 0x146));
    out.push_back(*reinterpret_cast<const uint16_t *>(p + 0x148));
    out.push_back(ReadWord(p, 0x20)); // a word of cGZWin (flags)
}

// Ours side of a run goes through the hook adapters (the game's derived constructor and vtables reach the class that way).
bool gAdapt = false;
void DoEnqueue(void *face, uint32_t a, uint32_t b, uint32_t c)
{
    if (gAdapt) cTSWinNotificationAdapters::Enqueue(face, nullptr, a, b, c);
    else CallSlot<void>(face, 6, a, b, c);
}
bool DoStartNext(void *face)
{
    return gAdapt ? cTSWinNotificationAdapters::StartNext(face, nullptr) : CallSlot<bool>(face, 5);
}
bool DoCheck(void *face, uint32_t t)
{
    return gAdapt ? cTSWinNotificationAdapters::CheckTimeout(face, nullptr, t) : CallSlot<bool>(face, 7, t);
}
void DoPair(void *face, uint32_t a, uint32_t b)
{
    if (gAdapt) cTSWinNotificationAdapters::SetPair(face, nullptr, a, b);
    else CallSlot<void>(face, 13, a, b);
}
bool DoTick(void *obj, uint32_t t)
{
    return gAdapt ? cTSWinNotificationAdapters::OnTick(obj, nullptr, t) : CallSlot<bool>(obj, 164, t);
}
bool DoActivate(void *obj) { return gAdapt ? cTSWinNotificationAdapters::Activate(obj, nullptr) : CallSlot<bool>(obj, 4); }
bool DoTeardown(void *obj) { return gAdapt ? cTSWinNotificationAdapters::Teardown(obj, nullptr) : CallSlot<bool>(obj, 5); }
bool DoQI(void *obj, uint32_t iid, void **out)
{
    return gAdapt ? cTSWinNotificationAdapters::QueryInterface(obj, nullptr, iid, out) : CallSlot<bool>(obj, 0, iid, out);
}

constexpr uint32_t kIids[] = {0x00000001u, cIGZWin::kIid, cITSWinNotification::kIid, 0x12345678u, 0x48e9562eu, 0u};

} // namespace

// The constructor (the timer lookup in each framework mode), QI on both faces, a queue grown over many deque blocks,
// then destroyed through the deleting-destructor slot with the queue full, empty, or never used.
DIFF_TEST(WinNotification_LifecycleAndQI, 0x7acdd4)
{
    svcfx::Globals globals;
    FrameworkScope framework;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    Stands stands;
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x7acdd4);

    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        for (int iter = 0; iter < 36; ++iter) {
            std::mt19937 rng(iter * 7 + 3);
            gLog.clear();
            gLog.reserve(1u << 20);
            gTimerRefs = 1;
            gMode = iter % 3 == 2 ? 1 : 0;
            gAdapt = side == 1 && iter % 4 >= 2;
            gClock = rng();
            difftest::AllocationCounter heap;

            void *mem = TestGameNew(cTSWinNotification::kSize);
            svcfx::AddRange(mem, cTSWinNotification::kSize, 0x7a000000); // the window registers itself with the window manager
            void *obj = side == 0 ? origCtor(mem)
                         : gAdapt ? cTSWinNotificationAdapters::Construct(mem, nullptr)
                                  : static_cast<void *>(::new (mem) cTSWinNotification());
            void *face = static_cast<uint8_t *>(obj) + cTSWinNotification::kFaceOffset;
            DumpState(logs[side], obj);
            logs[side].push_back(static_cast<Word>(gTimerRefs));

            for (int f = 0; f < 2; ++f) {
                void *at = f == 0 ? obj : face;
                for (uint32_t iid : kIids) {
                    void *out = reinterpret_cast<void *>(0xdeadbeefu);
                    const bool ok = f == 0 ? DoQI(at, iid, &out) : CallSlot<bool>(at, 0, iid, &out);
                    logs[side].push_back(ok);
                    logs[side].push_back(ok ? static_cast<Word>(static_cast<uint8_t *>(out) - static_cast<uint8_t *>(obj)) : 0u);
                }
                logs[side].push_back(CallSlot<bool>(at, 0, cITSWinNotification::kIid, nullptr));
            }
            logs[side].push_back(CallSlot<uint32_t>(obj, 1));
            logs[side].push_back(CallSlot<uint32_t>(face, 1));
            logs[side].push_back(CallSlot<uint32_t>(face, 2));

            // The queue: many moves (one deque block holds one 12-byte move), drained part way, refilled.
            const unsigned moves = iter % 4 == 0 ? 0 : (iter % 4 == 1 ? 3 : 40 + rng() % 80);
            for (unsigned i = 0; i < moves; ++i) {
                const uint32_t a = rng(), b = rng(), d = rng() % 5000;
                DoEnqueue(face, a, b, d);
            }
            for (unsigned i = 0; i < moves / 3; ++i) logs[side].push_back(DoStartNext(face));
            for (unsigned i = 0; i < moves / 2; ++i) CallSlot<void>(face, 6, i, i * 2, i * 3);
            logs[side].push_back(CallSlot<bool>(face, 4));
            if (iter % 5 == 4) {
                for (unsigned i = 0; i < moves * 2; ++i) logs[side].push_back(CallSlot<bool>(face, 5)); // drained and clear
                logs[side].push_back(CallSlot<bool>(face, 4));
            }
            logs[side].push_back(CallSlot<void *>(face, 3) == obj ? 1u : 0u);

            const bool deleting = iter % 2 == 0;
            if (gAdapt && !deleting) {
                cTSWinNotificationAdapters::Destruct(obj, nullptr);
                TestGameDelete(mem, cTSWinNotification::kSize);
            } else {
                CallSlot<void *>(obj, 170, static_cast<uint32_t>(deleting));
                if (!deleting) TestGameDelete(mem, cTSWinNotification::kSize);
            }
            gAdapt = false;
            logs[side].push_back(static_cast<Word>(gTimerRefs));
            logs[side].push_back(static_cast<Word>(heap.Blocks()));
            logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
        }
    }
    SameLogs(ctx, logs[0], logs[1], "WinNotification_LifecycleAndQI", 0);
}

// Activate, Teardown, the folded accessors, the timeout and the pair setters, and the moves themselves: a random run of
// queued moves driven by a clock that steps, stalls, jumps and wraps.
DIFF_TEST(WinNotification_MovesAndState, 0x7acf22)
{
    svcfx::Globals globals;
    FrameworkScope framework;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    Stands stands;
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x7acdd4);

    for (int seed = 0; seed < 240; ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed * 31 + 5);
            gLog.clear();
            gLog.reserve(1u << 20);
            gTimerRefs = 1;
            gMode = seed % 8 == 7 ? 1 : 0; // some without a timer service
            gClock = seed % 5 == 0 ? 0xfffffff0u - rng() % 64 : rng() % 100000;
            gAdapt = side == 1 && seed % 2 == 1;
            gBaseActivateOk = seed % 4 != 3;
            gBaseTeardownOk = seed % 6 != 5;
            difftest::AllocationCounter heap;

            void *mem = TestGameNew(cTSWinNotification::kSize);
            svcfx::AddRange(mem, cTSWinNotification::kSize, 0x7a000000); // the window registers itself with the window manager
            void *obj = side == 0 ? origCtor(mem)
                         : gAdapt ? cTSWinNotificationAdapters::Construct(mem, nullptr)
                                  : static_cast<void *>(::new (mem) cTSWinNotification());
            void *face = static_cast<uint8_t *>(obj) + cTSWinNotification::kFaceOffset;
            auto *win = static_cast<cGZWin *>(obj);
            win->mArea[0] = static_cast<int32_t>(rng() % 2000) - 500;
            win->mArea[1] = static_cast<int32_t>(rng() % 2000) - 500;
            win->mArea[2] = win->mArea[0] + 100;
            win->mArea[3] = win->mArea[1] + 60;

            const unsigned steps = 40 + rng() % 60;
            for (unsigned s = 0; s < steps; ++s) {
                logs[side].push_back(0x1000 + s);
                switch (rng() % 14) {
                case 0:
                case 1:
                case 2: {
                    const uint32_t durs[] = {0, 1, 2, 50, 1000, 7777, 0x7fffffff, 0xfffffff0u};
                    const uint32_t dur = rng() % 3 ? rng() % 3000 : durs[rng() % 8];
                    const int32_t ox = rng() % 4 ? static_cast<int32_t>(rng() % 801) - 400 : static_cast<int32_t>(rng());
                    const int32_t oy = rng() % 4 ? static_cast<int32_t>(rng() % 801) - 400 : 0;
                    DoEnqueue(face, static_cast<uint32_t>(ox), static_cast<uint32_t>(oy), dur);
                    break;
                }
                case 3:
                    logs[side].push_back(DoStartNext(face));
                    break;
                case 4:
                case 5:
                case 6:
                    gClock += rng() % 4 == 0 ? 0 : rng() % 700;
                    logs[side].push_back(DoTick(obj, gClock));
                    break;
                case 7:
                    gClock += rng() % 20000;
                    logs[side].push_back(DoTick(obj, gClock));
                    break;
                case 8:
                    CallSlot<void>(face, 11, rng() % 3 ? rng() % 1000 : 0u);
                    logs[side].push_back(CallSlot<uint32_t>(face, 12));
                    break;
                case 9: {
                    // Now and then exactly the timeout itself (the boundary where it counts as timed out).
                    const uint32_t t = rng() % 3 == 0 ? CallSlot<uint32_t>(face, 12) : rng() % 4 == 0 ? 0u : rng() % 1200;
                    logs[side].push_back(DoCheck(face, t));
                    break;
                }
                case 10:
                    CallSlot<void>(face, 8, static_cast<uint32_t>(rng() % 2));
                    logs[side].push_back(DoCheck(face, 0u));
                    break;
                case 11:
                    { const uint32_t a = rng(), b = rng(); DoPair(face, a, b); }
                    CallSlot<void>(face, 10, rng());
                    logs[side].push_back(CallSlot<uint32_t>(face, 9));
                    break;
                case 12:
                    logs[side].push_back(DoActivate(obj));
                    logs[side].push_back(DoActivate(obj));
                    break;
                default:
                    logs[side].push_back(DoTeardown(obj));
                    logs[side].push_back(CallSlot<bool>(face, 4));
                    break;
                }
                logs[side].push_back(static_cast<Word>(win->mArea[0]));
                logs[side].push_back(static_cast<Word>(win->mArea[1]));
                logs[side].push_back(win->mFlags);
                const auto *p = static_cast<const uint8_t *>(obj);
                logs[side].push_back(p[0x110] | (p[0x144] << 8));
                logs[side].push_back(ReadWord(p, 0x13c));
                logs[side].push_back(ReadWord(p, 0x140));
                logs[side].push_back(*reinterpret_cast<const uint16_t *>(p + 0x146));
                logs[side].push_back(*reinterpret_cast<const uint16_t *>(p + 0x148));
                for (uint32_t off = 0x118; off <= 0x124; off += 4) logs[side].push_back(ReadWord(p, off)); // the ramp
                logs[side].push_back(CallSlot<bool>(face, 4));
            }

            if (gAdapt && seed % 4 == 1) {
                cTSWinNotificationAdapters::Destruct(obj, nullptr);
                TestGameDelete(mem, cTSWinNotification::kSize);
            } else {
                CallSlot<void *>(obj, 170, 1u);
            }
            gAdapt = false;
            logs[side].push_back(static_cast<Word>(gTimerRefs));
            logs[side].push_back(static_cast<Word>(heap.Blocks()));
            logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
        }
        if (!SameLogs(ctx, logs[0], logs[1], "WinNotification_MovesAndState", seed)) return;
    }
}
