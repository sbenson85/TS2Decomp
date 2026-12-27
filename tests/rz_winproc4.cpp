// Differential tests for cRZWinProc4 (src/rz/cRZWinProc4.cpp), a real class: its table and the game's are a vtable
// pair (tests/vt_pairs.h).
// - Lifetime: each side builds the object with its own constructor, then runs AddRef / Release (to a delete at 0), the
//   destructor or the deleting destructor; the table words, counts, results and frees are compared.
// - Dispatch: slot 3 (0xb6dbc0, ours through cRZWinProc4Adapters) on an object whose table is a recording fake (every
//   handler slot logs its arguments and gives a random answer) and fake windows (DoMessage, GetParent, AddOffset,
//   GetID, IsFlagSet logged); the call logs and results are compared.
// - DefaultSlots: each side's own object (the game's table, ours) through its table: slot 3 on the messages, and the
//   handler slots and slot 4 called directly (slot 21 and slot 4 are never reached from slot 3).
// - SendToWindow: 0xb6e1d0 with no window and with a fake one.
#include "difftest.h"
#include "free_recorder.h"
#include "rz/cRZWinProc4.h"
#include "vt_pairs.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <utility>
#include <vector>

namespace {

using Self = cRZWinProc4;
constexpr uint32_t kCtor = 0xb6d920, kDtor = 0xb6d930, kDeleting = 0xb6d940, kRelease = 0xb6e050,
                   kDispatch = 0xb6dbc0, kSend = 0xb6e1d0;

using U0 = uint32_t(__thiscall *)(void *);
using U1 = uint32_t(__thiscall *)(void *, uint32_t);
using U2 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
using U4 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t);
using U5 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
using SendFn = uint32_t(__cdecl *)(void *, void *);

std::vector<uint32_t> gLog;
void Log(std::initializer_list<uint32_t> words) { gLog.insert(gLog.end(), words); }

// The fakes the words name: the two windows and the message under test map to tags, so both sides log the same words.
struct FakeWindow {
    const void *const *vt;
    uint32_t tag;      // 0x57000001 / 0x57000002
    uint32_t id;       // GetID's answer
    int32_t dx, dy;    // AddOffset adds these
    uint32_t doAnswer; // DoMessage's
    uint32_t flagAnswer; // IsFlagSet's
    FakeWindow *parent;
};
FakeWindow gWindow, gParent;
WindowMessage gMessage;
void *gObject = nullptr; // the object slot 3 runs on

uint32_t Tag(uint32_t word)
{
    if (word == uint32_t(uintptr_t(&gWindow))) return gWindow.tag;
    if (word == uint32_t(uintptr_t(&gParent))) return gParent.tag;
    if (word == uint32_t(uintptr_t(&gMessage))) return 0x4d000000;
    if (word == uint32_t(uintptr_t(gObject))) return 0x4f000000;
    return word;
}
uint32_t Tag(const void *p) { return Tag(uint32_t(uintptr_t(p))); }

// The window's slots (thiscall, as __fastcall with the unused edx).
uint32_t __fastcall WinDoMessage(FakeWindow *w, void *, WindowMessage *m)
{
    if (m == &gMessage)
        Log({0xd0, w->tag, Tag(m)});
    else
        Log({0xd1, w->tag, m->id, uint32_t(m->param1), uint32_t(m->param2), m->param3});
    return w->doAnswer;
}
void *__fastcall WinGetParent(FakeWindow *w)
{
    Log({0xd2, w->tag});
    return w->parent;
}
void __fastcall WinAddOffset(FakeWindow *w, void *, int32_t *x, int32_t *y)
{
    Log({0xd3, w->tag, uint32_t(*x), uint32_t(*y)});
    *x += w->dx;
    *y += w->dy;
}
uint32_t __fastcall WinGetID(FakeWindow *w)
{
    Log({0xd4, w->tag});
    return w->id;
}
uint32_t __fastcall WinIsFlagSet(FakeWindow *w, void *, uint32_t mask)
{
    Log({0xd5, w->tag, mask});
    return w->flagAnswer;
}
template <int S> uint32_t __fastcall WinTrap(FakeWindow *w)
{
    Log({0xdead, w->tag, uint32_t(S)});
    return 0;
}
template <size_t... I> std::array<const void *, 90> WinTable(std::index_sequence<I...>)
{
    std::array<const void *, 90> t{reinterpret_cast<const void *>(&WinTrap<int(I)>)...};
    t[3] = reinterpret_cast<const void *>(&WinDoMessage);
    t[11] = reinterpret_cast<const void *>(&WinGetParent);
    t[75] = reinterpret_cast<const void *>(&WinAddOffset);
    t[78] = reinterpret_cast<const void *>(&WinGetID);
    t[82] = reinterpret_cast<const void *>(&WinIsFlagSet);
    return t;
}
const std::array<const void *, 90> kWinTable = WinTable(std::make_index_sequence<90>{});

// The handler object's table: every slot logs its arguments (pointers as tags) and answers from gAnswers.
std::array<uint32_t, 25> gAnswers;
template <int S> uint32_t __fastcall H0(void *self)
{
    Log({0x100u + S, Tag(self)});
    return gAnswers[S];
}
template <int S> uint32_t __fastcall H1(void *self, void *, uint32_t a)
{
    Log({0x100u + S, Tag(self), Tag(a)});
    return gAnswers[S];
}
template <int S> uint32_t __fastcall H2(void *self, void *, uint32_t a, uint32_t b)
{
    Log({0x100u + S, Tag(self), Tag(a), Tag(b)});
    return gAnswers[S];
}
template <int S> uint32_t __fastcall H4(void *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    Log({0x100u + S, Tag(self), Tag(a), Tag(b), Tag(c), Tag(d)});
    return gAnswers[S];
}
template <int S> uint32_t __fastcall H5(void *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e)
{
    Log({0x100u + S, Tag(self), Tag(a), Tag(b), Tag(c), Tag(d), Tag(e)});
    return gAnswers[S];
}
template <class F> const void *P(F f) { return reinterpret_cast<const void *>(f); }
const void *const kHandlerTable[25] = {
    P(&H0<0>),  P(&H0<1>),  P(&H0<2>),  P(&H0<3>),  P(&H5<4>),  P(&H1<5>),  P(&H2<6>),  P(&H2<7>),  P(&H2<8>),
    P(&H2<9>),  P(&H2<10>), P(&H2<11>), P(&H2<12>), P(&H2<13>), P(&H2<14>), P(&H2<15>), P(&H2<16>), P(&H4<17>),
    P(&H4<18>), P(&H4<19>), P(&H4<20>), P(&H4<21>), P(&H2<22>), P(&H2<23>), P(&H1<24>),
};
// The handler slots' arities after `this` (slot 3 and the unknown slots 0 to 2 and 5 are not called directly).
constexpr int kArity[25] = {-1, -1, -1, -1, 5, -1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 4, 4, 4, 4, 4, 2, 2, 1};

// The ids slot 3 knows, the gaps between them and a few beyond.
constexpr uint32_t kIds[] = {
    1,          2,          3,          4,          5,          6,          7,          8,          9,
    0xa,        0xb,        0xc,        0xd,        0xe,        0xf,        0x10,       0x11,       0x12,
    0x13,       0x14,       0x15,       0x1b,       0x1c,       0x1d,       0x67d46194, 0x67d46195, 0x67d46196,
    0xa2bf8acd, 0xa2bf8ace, 0xa2bf8acf, 0xa2bf8ad0, 0xa2bf8ad1, 0xa2bf8ad2, 0xa2bf8ad3, 0xa2bf8ad4, 0xa2bf8ad5,
    0xa2bf8ad6, 0xa2bf8ad7, 0xffffffff,
};

void RandomScene(std::mt19937 &rng)
{
    gMessage.id = rng() % 8 == 0 ? rng() : kIds[rng() % (sizeof(kIds) / sizeof(kIds[0]))];
    gMessage.param1 = rng() % 4 == 0 ? 0 : int32_t(rng());
    gMessage.param2 = int32_t(rng());
    gMessage.param3 = rng();
    for (auto &a : gAnswers) a = rng() % 2;
    for (FakeWindow *w : {&gWindow, &gParent}) {
        w->vt = kWinTable.data();
        w->id = rng();
        w->dx = int32_t(rng() % 200) - 100;
        w->dy = int32_t(rng() % 200) - 100;
        w->doAnswer = rng() % 2;
        w->flagAnswer = rng() % 2;
        w->parent = nullptr;
    }
    gWindow.tag = 0x57000001;
    gParent.tag = 0x57000002;
    gWindow.parent = rng() % 3 == 0 ? nullptr : &gParent;
}

// Our side's object built with its own constructor or the game's (the table word compared as a vtable pair).
Self *Build(difftest::Context &ctx, bool original)
{
    auto *self = static_cast<Self *>(::operator new(sizeof(Self)));
    std::memset(self, 0xcd, sizeof(Self));
    if (original)
        ctx.Original<U0>(kCtor)(self);
    else
        new (self) Self();
    return self;
}
uint32_t TableOk(const void *object, bool original)
{
    return vtpair::IsTableOf(vtpair::WordAt(object), original ? vtpair::Side::Original : vtpair::Side::Ours,
                             Self::kVTable);
}
template <class R, class... A> R TableCall(void *object, unsigned slot, A... a)
{
    void *const *table = *reinterpret_cast<void *const *const *>(object);
    return reinterpret_cast<R(__thiscall *)(void *, A...)>(table[slot])(object, a...);
}

} // namespace

// Construction, the count (slot 1, AddRef, through the object's table; slot 2, Release), and every ending: the
// destructor (by its C name on our side in odd cases), the deleting destructor with flags 0 and 1 (the adapter, or our
// table's `delete`), and Release to 0 (the delete through slot 5).
DIFF_TEST(RZWinProc4_Lifetime, 0xb6d920)
{
    std::mt19937 rng(0x261204);
    for (int i = 0; i < 400; ++i) {
        const unsigned refs = rng() % 4, ending = rng() % 4;
        const bool adapters = i % 2 != 0;
        std::vector<uint32_t> logs[2];
        for (int side = 0; side < 2; ++side) {
            const bool original = side == 0;
            Self *self = Build(ctx, original);
            auto &log = logs[side];
            log.push_back(TableOk(self, original));
            log.push_back(self->mRefCount);
            for (unsigned r = 0; r < refs + 1; ++r) log.push_back(TableCall<uint32_t>(self, 1));
            auto release = [&] {
                if (original) return ctx.Original<U0>(kRelease)(self);
                return adapters ? cRZWinProc4Adapters::Release(self) : TableCall<uint32_t>(self, 2);
            };
            for (unsigned r = 0; r < refs; ++r) log.push_back(release());
            log.push_back(self->mRefCount);
            difftest::FreeRecorder recorder;
            uint32_t returned = 0;
            if (ending == 0) {
                returned = release(); // the last reference: deletes
            } else if (ending == 1) {
                if (original)
                    ctx.Original<U0>(kDtor)(self);
                else if (adapters)
                    reinterpret_cast<void(__thiscall *)(void *)>(const_cast<uint8_t *>(&cRZWinProc4_Destructor))(self);
                else
                    self->Self::~Self();
            } else {
                const uint32_t flags = ending - 2;
                void *r = nullptr;
                if (original)
                    r = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(ctx.image.At(kDeleting))(self, flags);
                else if (adapters || flags == 0)
                    r = cRZWinProc4Adapters::DeletingDestructor(self, nullptr, flags);
                else
                    delete self; // our table's deleting destructor
                // `delete self` gives no pointer back; 1 stands for the original returning this in eax.
                returned = (r == self || (!original && !adapters && flags == 1)) ? 1 : 0;
            }
            recorder.Stop();
            const bool freed = recorder.Freed(self);
            log.push_back(returned);
            log.push_back(freed ? 1 : 0);
            if (!freed) {
                log.push_back(TableOk(self, original));
                log.push_back(self->mRefCount);
                ::operator delete(self);
            }
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) ctx.Fail("cRZWinProc4 lifetime differs (case %d, refs %u, ending %u)", i, refs, ending);
    }
}

// Slot 3 on a recording handler table: which handler runs with which arguments, the right press's context request
// (AddOffset before GetID, the request's words, its DoMessage), the context request's way to the parent, and the
// result's low byte (what callers test).
DIFF_TEST(RZWinProc4_Dispatch, 0xb6dbc0)
{
    struct Fake {
        const void *const *vt;
        uint32_t refs;
    } object{kHandlerTable, 0};
    gObject = &object;
    std::mt19937 rng(0xb6dbc0);
    for (int i = 0; i < 20000; ++i) {
        RandomScene(rng);
        const WindowMessage saved = gMessage;
        std::vector<uint32_t> logs[2];
        for (int side = 0; side < 2; ++side) {
            gMessage = saved;
            gLog.clear();
            uint32_t r;
            if (side == 0)
                r = ctx.Original<U2>(kDispatch)(&object, uint32_t(uintptr_t(&gWindow)), uint32_t(uintptr_t(&gMessage)));
            else
                r = cRZWinProc4Adapters::DoWinProcMessage(reinterpret_cast<Self *>(&object), nullptr,
                                                         reinterpret_cast<ifaces::cIGZWin *>(&gWindow), &gMessage);
            gLog.push_back(r & 0xff);
            gLog.push_back(uint32_t(std::memcmp(&gMessage, &saved, sizeof(saved)) == 0));
            logs[side] = gLog;
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) ctx.Fail("cRZWinProc4 slot 3 differs (case %d, id %08x)", i, saved.id);
    }
    gObject = nullptr;
}

// Each side's own object through its own table: slot 3 reaching the default handler bodies, and the handler slots (and
// slot 4) called directly with random words; results' low bytes compared. Slot 0 (QueryInterface) through the table
// too.
DIFF_TEST(RZWinProc4_DefaultSlots, 0xb6dbc0)
{
    std::mt19937 rng(0xe89534);
    Self *objects[2] = {Build(ctx, true), Build(ctx, false)};
    for (int i = 0; i < 4000; ++i) {
        RandomScene(rng);
        const WindowMessage saved = gMessage;
        const unsigned slot = 4 + rng() % 21;
        uint32_t words[5];
        for (auto &w : words) w = rng() % 3 == 0 ? 0 : rng();
        const uint32_t riid = rng() % 3 == 0 ? 1 : rng() % 2 ? cIGZWinProc::kIid : rng();
        std::vector<uint32_t> logs[2];
        for (int side = 0; side < 2; ++side) {
            Self *self = objects[side];
            gObject = self;
            gMessage = saved;
            gLog.clear();
            const uint32_t r3 = TableCall<uint32_t>(self, 3, &gWindow, &gMessage);
            gLog.push_back(r3 & 0xff);
            uint32_t r = 0;
            switch (slot == 5 ? -1 : kArity[slot]) {
            case 1: r = TableCall<uint32_t>(self, slot, words[0]); break;
            case 2: r = TableCall<uint32_t>(self, slot, words[0], words[1]); break;
            case 4: r = TableCall<uint32_t>(self, slot, words[0], words[1], words[2], words[3]); break;
            case 5: r = TableCall<uint32_t>(self, slot, words[0], words[1], words[2], words[3], words[4]); break;
            default: break;
            }
            gLog.push_back(slot);
            gLog.push_back(r & 0xff);
            void *out = &gMessage;
            const uint32_t q = TableCall<uint32_t>(self, 0, riid, &out);
            gLog.push_back(q & 0xff);
            gLog.push_back(Tag(out));
            gLog.push_back(self->mRefCount);
            logs[side] = gLog;
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) ctx.Fail("cRZWinProc4 default slots differ (case %d, slot %u, id %08x)", i, slot,
                                         saved.id);
    }
    for (Self *self : objects) ::operator delete(self);
    gObject = nullptr;
}

DIFF_TEST(RZWinProc4_SendToWindow, 0xb6e1d0)
{
    std::mt19937 rng(0xb6e1d0);
    for (int i = 0; i < 1000; ++i) {
        RandomScene(rng);
        FakeWindow *window = rng() % 4 == 0 ? nullptr : &gWindow;
        std::vector<uint32_t> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            const uint32_t r = side == 0 ? ctx.Original<SendFn>(kSend)(window, &gMessage)
                                         : SendMessageToWindow(reinterpret_cast<ifaces::cIGZWin *>(window), &gMessage);
            gLog.push_back(r & 0xff);
            logs[side] = gLog;
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) ctx.Fail("SendMessageToWindow differs (case %d)", i);
    }
}
