// Differential tests for cGZWin's last slot bodies and their helpers (src/gz/cGZWinSlots.size.cpp, cGZWinSlots.cpp):
// placement and alignment (slots 70..72), the active chain and its buffer (slot 113), drawing a window and its buffer
// (slots 136, 137), the draw state, and fades.
//
// The fixture (fakes, worlds, the comparison) is in gz_win_fixture.h; this file adds fakes for the draw contexts, the
// buffer's shader and draw-context faces, variants and the UI defaults, and gives the window's property, area and delay
// slots behaviour (the fixture's answer only a word). cGZWin callees that the function under test calls directly are
// stood in for on both sides (shape::StandIn); the image's heap calls go to ours, so that both sides' blocks are ours.
#include "gz_win_fixture.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZDrawContextAsBuffer.h"
#include "gz/cGZLegacyHandlers.h"
#include "gz/cIGZBuffer.h"
#include "rz/GameAllocator.h"
#include "rz/MiscHelpersB.h"
#include "rz/cRZVariant.h"

#include <ctime>

// Our cGZFadeTmpWin constructor, by its decorated name.
#pragma comment(linker, "/alternatename:_GZWF_FadeTmpWin_Construct=??0cGZFadeTmpWin@@QAE@XZ")
extern "C" void GZWF_FadeTmpWin_Construct();

namespace {

// ---- the image's heap as ours ----

void *__cdecl GameNew(size_t n)
{
    return ::operator new(n);
}

void __cdecl GameDelete(void *p, size_t)
{
    ::operator delete(p);
}

void __cdecl GameDeleteUnsized(void *p)
{
    ::operator delete(p);
}

struct GameHeap {
    shape::CodePatch allocate{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch free{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch freeUnsized{0x82540fu, shape::CodeOf(&GameDeleteUnsized)};
};

// The allocator service the draw queue's vector allocates through (the original's growth asks the cached service
// itself, not through 0x1bf795): the sizes logged, the blocks from the process heap.
struct FakeAllocatorService {
    virtual void Slot0() {}
    virtual void Slot1() {}
    virtual void Slot2() {}
    virtual void *Allocate(uint32_t size)
    {
        gLog.push_back(0xA110Cu);
        gLog.push_back(size);
        return std::malloc(size ? size : 1);
    }
    virtual void Free(void *block)
    {
        gLog.push_back(0xF4EEu);
        gLog.push_back(block != nullptr);
        std::free(block);
    }
};

// The service cached in the image's function-local static (cache 0x10c95d4, guard 0x10c95d8, set as after a first
// use), which ours reads too; put back afterwards.
struct ServiceHeap {
    static constexpr uint32_t kCacheRva = 0x10c95d4u, kGuardRva = 0x10c95d8u;
    explicit ServiceHeap(difftest::Context &c) : ctx(c)
    {
        cache = *ctx.image.At<void *>(kCacheRva);
        guard = *ctx.image.At<int32_t>(kGuardRva);
        *ctx.image.At<void *>(kCacheRva) = &service;
        *ctx.image.At<int32_t>(kGuardRva) = INT32_MIN;
    }
    ~ServiceHeap()
    {
        *ctx.image.At<void *>(kCacheRva) = cache;
        *ctx.image.At<int32_t>(kGuardRva) = guard;
    }
    difftest::Context &ctx;
    FakeAllocatorService service;
    void *cache;
    int32_t guard;
};

// ---- more fakes ----

constexpr Kind kContext = static_cast<Kind>(40), kShader = static_cast<Kind>(41), kAsBuffer = static_cast<Kind>(42),
               kVariant = static_cast<Kind>(43), kDefaults = static_cast<Kind>(44);

// The fade properties.
constexpr uint32_t kFadeAlpha = 0xe6e998fbu;

Fake gContext, gContext2, gShader, gAsBuffer, gDefaults;
Fake gVars[4];             // the fade properties' values (alpha, start, duration, no fade-out), tags 50..53
uint32_t gVarValue[4];     // what their As*Ref slots point at
int32_t gScreenArea[4];    // the window's screen area (its slot 59); a pool window's is its gPoolArea
int32_t gBounds[4];        // the buffer's bounds (slot 12)
uint8_t gShaderColour[4];  // the shader's colour (slot 4)
uint32_t gTransparent;     // the buffer's transparent colour (slot 26)
uint32_t gDelays[2];       // the window's delays (slot 123)
long gClockNow;            // clock()
void *gDefaultsPtr;        // what GetCachedServiceObjectB returns
uint32_t gStand;           // the stand-ins' results, one bit each
cGZWin::ChildList *gPoolLists[8];

void *gContextVt[45], *gShaderVt[5], *gAsBufferVt[7], *gVarVt[81], *gDefaultsVt[33];

uint32_t RetOf(void *self, int slot)
{
    return IsWindow(self) ? gWinRet[slot] : static_cast<Fake *>(self)->ret[slot];
}

void Logged(void *self, int slot)
{
    gLog.push_back((TagOf(self) << 16) | static_cast<uint32_t>(slot));
}

// Draw context slots with pointer or byte arguments: their contents logged.
void __fastcall ContextSetOrigin(void *self, void *, const int32_t *origin)
{
    Logged(self, 8);
    LogWords(origin, 2);
}

void __fastcall ContextFillRect(void *self, void *, const int32_t *rect)
{
    Logged(self, 36);
    LogWords(rect, 4);
}

void __fastcall ContextDrawStretched(void *self, void *, void *texture, const int32_t *source, const int32_t *target)
{
    Logged(self, 39);
    gLog.push_back(TagOf(texture));
    LogWords(source, 4);
    LogWords(target, 4);
}

template <int S> void __fastcall ContextByte(void *self, void *, uint32_t value)
{
    Logged(self, S);
    gLog.push_back(value & 0xffu);
}

// The buffer's shader face.
uint32_t __fastcall ShaderSetColor(void *self, void *, uint32_t r, uint32_t g, uint32_t b, uint32_t a)
{
    Logged(self, 3);
    for (uint32_t v : {r, g, b, a}) gLog.push_back(v & 0xffu);
    return gShader.ret[3] & 1;
}

uint32_t __fastcall ShaderGetColor(void *self, void *, uint8_t *r, uint8_t *g, uint8_t *b, uint8_t *a)
{
    Logged(self, 4);
    for (uint8_t *p : {r, g, b, a}) gLog.push_back(Norm(Word(p)));
    if (!(gShader.ret[4] & 1)) return 0;
    *r = gShaderColour[0];
    *g = gShaderColour[1];
    *b = gShaderColour[2];
    *a = gShaderColour[3];
    return 1;
}

// The buffer: its faces by interface id, a fill logged with its rectangle, its transparent colour.
uint32_t __fastcall BufferQuery(void *self, void *, uint32_t iid, void **out)
{
    Logged(self, 0);
    gLog.push_back(iid);
    gLog.push_back(Norm(Word(out)));
    if (!(gBuffer.ret[0] & 1)) return 0;
    if (iid == cIGZBufferShader::kIid)
        *out = &gShader;
    else if (iid == cIGZDrawContextAsBuffer::kIid)
        *out = &gAsBuffer;
    else
        *out = &gRefs[0];
    return 1;
}

uint32_t __fastcall BufferFillRect(void *self, void *, uint32_t value, const int32_t *rect, uint32_t clip)
{
    Logged(self, 20);
    gLog.push_back(value);
    LogWords(rect, 4);
    gLog.push_back(Norm(clip));
    return gBuffer.ret[20] & 1;
}

uint32_t __fastcall BufferTransparentColor(void *self, void *, uint32_t *colour)
{
    Logged(self, 26);
    gLog.push_back(Norm(Word(colour)));
    if (!(gBuffer.ret[26] & 1)) return 0;
    *colour = gTransparent;
    return 1;
}

// The window's slots with behaviour: the screen area per window, the area set (logged by content), the delays, and
// the fade properties (one result bit per property says it is there; a variant set is logged by type and value).
uint32_t __fastcall WinScreenArea(void *self, void *)
{
    Logged(self, 59);
    return IsWindow(self) ? Word(gScreenArea) : Word(gPoolArea[(TagOf(self) - 1) & 7]);
}

void __fastcall WinSetAreaRect(void *self, void *, const int32_t *rect)
{
    Logged(self, 63);
    gLog.push_back(Norm(Word(rect)));
    LogWords(rect, 4);
}

void __fastcall WinGetDelays(void *self, void *, uint32_t *first, uint32_t *second)
{
    Logged(self, 123);
    gLog.push_back(Norm(Word(first)));
    gLog.push_back(Norm(Word(second)));
    *first = gDelays[0];
    *second = gDelays[1];
}

uint32_t __fastcall WinGetProperty(void *self, void *, uint32_t id, void **out)
{
    Logged(self, 126);
    gLog.push_back(id);
    gLog.push_back(Norm(Word(out)));
    const uint32_t k = id - kFadeAlpha;
    if (k >= 4 || !((RetOf(self, 126) >> k) & 1)) return 0;
    *out = &gVars[k];
    return 1;
}

// The variants FadeTo makes: logged, then freed (the fake holds no reference).
uint32_t __fastcall WinSetProperty(void *self, void *, uint32_t id, cRZVariant *value)
{
    Logged(self, 127);
    gLog.push_back(id);
    if (value) {
        gLog.push_back(value->mType);
        gLog.push_back(value->mRefCount);
        gLog.push_back(value->mType == cRZVariant::kTypeUint8 ? value->mUint8 : value->mUint32);
        ::operator delete(value);
    }
    return RetOf(self, 127) & 1;
}

// A vtable entry replaced while it lives.
struct SlotOverride {
    void **vt;
    int slot;
    void *saved;
    SlotOverride(void **table, int s, void *fn) : vt(table), slot(s), saved(table[s]) { vt[slot] = fn; }
    SlotOverride(const SlotOverride &) = delete;
    SlotOverride &operator=(const SlotOverride &) = delete;
    ~SlotOverride() { vt[slot] = saved; }
};

void InitFinalFakes()
{
    InitFakes();
    static bool done = false;
    if (done) return;
    done = true;
    gContextVt[1] = Pick<1, 0>();
    gContextVt[2] = Pick<2, 0>();
    gContextVt[3] = Pick<3, 0>();
    gContextVt[4] = Pick<4, 0>();
    gContextVt[8] = reinterpret_cast<void *>(&ContextSetOrigin);
    gContextVt[9] = Pick<9, 0>();
    gContextVt[10] = Pick<10, 0>();
    gContextVt[11] = Pick<11, 0>();
    gContextVt[15] = Pick<15, 0>();
    gContextVt[19] = Pick<19, 0>();
    gContextVt[21] = Pick<21, 1>();
    gContextVt[22] = Pick<22, 1>();
    gContextVt[23] = reinterpret_cast<void *>(&ContextByte<23>);
    gContextVt[24] = reinterpret_cast<void *>(&ContextByte<24>);
    gContextVt[29] = Pick<29, 0>();
    gContextVt[36] = reinterpret_cast<void *>(&ContextFillRect);
    gContextVt[39] = reinterpret_cast<void *>(&ContextDrawStretched);
    gContextVt[43] = Pick<43, 0>();
    gContextVt[44] = Pick<44, 0>();
    gShaderVt[1] = Pick<1, 0>();
    gShaderVt[2] = Pick<2, 0>();
    gShaderVt[3] = reinterpret_cast<void *>(&ShaderSetColor);
    gShaderVt[4] = reinterpret_cast<void *>(&ShaderGetColor);
    gAsBufferVt[1] = Pick<1, 0>();
    gAsBufferVt[2] = Pick<2, 0>();
    gAsBufferVt[5] = Pick<5, 0>();
    gAsBufferVt[6] = Pick<6, 0>();
    gVarVt[1] = Pick<1, 0>();
    gVarVt[2] = Pick<2, 0>();
    gVarVt[30] = Pick<30, 1>();
    gVarVt[70] = Pick<70, 0>();
    gVarVt[78] = Pick<78, 0>();
    gVarVt[80] = Pick<80, 0>();
    gDefaultsVt[32] = Pick<32, 1>();
    gBufferVt[12] = Pick<12, 0>();
    gBufferVt[20] = reinterpret_cast<void *>(&BufferFillRect);
    gBufferVt[23] = Pick<23, 1>();
    gBufferVt[26] = reinterpret_cast<void *>(&BufferTransparentColor);
    gBufferVt[27] = Pick<27, 0>();
    gBufferVt[39] = Pick<39, 0>();
    gContext = Fake{gContextVt, 41, kContext, {}};
    gContext2 = Fake{gContextVt, 42, kContext, {}};
    gShader = Fake{gShaderVt, 43, kShader, {}};
    gAsBuffer = Fake{gAsBufferVt, 44, kAsBuffer, {}};
    gDefaults = Fake{gDefaultsVt, 45, kDefaults, {}};
    for (int k = 0; k < 4; ++k) gVars[k] = Fake{gVarVt, 50 + k, kVariant, {}};
    // The pool windows' child lists (their +0x54): each holds only later pool windows, so walks down them end.
    std::mt19937 rng(0x5eed);
    for (int k = 0; k < 8; ++k) {
        gPoolLists[k] = new cGZWin::ChildList{};
        for (int n = static_cast<int>(rng() % 3); k < 7 && n > 0; --n)
            gPoolLists[k]->windows.push_back(PoolWin(k + 1 + static_cast<int>(rng() % (7 - k))));
    }
}

// The fakes this file adds, and the window's and buffer's slots with behaviour, for one test.
struct FinalFakes {
    bool ready = (InitFinalFakes(), true);
    SlotOverride screenArea{gWinVt, 59, reinterpret_cast<void *>(&WinScreenArea)};
    SlotOverride setAreaRect{gWinVt, 63, reinterpret_cast<void *>(&WinSetAreaRect)};
    SlotOverride delays{gWinVt, 123, reinterpret_cast<void *>(&WinGetDelays)};
    SlotOverride getProperty{gWinVt, 126, reinterpret_cast<void *>(&WinGetProperty)};
    SlotOverride setProperty{gWinVt, 127, reinterpret_cast<void *>(&WinSetProperty)};
    SlotOverride query{gBufferVt, 0, reinterpret_cast<void *>(&BufferQuery)};
};

int32_t Small(std::mt19937 &rng)
{
    static const int32_t kValues[] = {-7, -6, -1, 0, 3, 4, 5, 10, 11};
    return kValues[rng() % 9];
}

// New results for this file's fakes, and the pool windows' child lists, flags (+0xe8) and draw flags (+0x8c).
void RandomFinal(std::mt19937 &rng)
{
    for (Fake *f : {&gContext, &gContext2, &gShader, &gAsBuffer, &gDefaults, &gVars[0], &gVars[1], &gVars[2], &gVars[3]})
        for (auto &r : f->ret) r = RandomValue(rng);
    gAsBuffer.ret[5] = Word(&gContext);
    for (int k = 0; k < 4; ++k) {
        gVars[k].ret[70] = gVars[k].ret[78] = gVars[k].ret[80] = Word(&gVarValue[k]);
        gVarValue[k] = RandomValue(rng);
    }
    for (auto &v : gScreenArea) v = Small(rng);
    for (auto &area : gPoolArea)
        for (auto &v : area) v = Small(rng);
    for (auto &b : gShaderColour) b = static_cast<uint8_t>(rng());
    gTransparent = static_cast<uint32_t>(rng());
    gDelays[0] = RandomValue(rng);
    gDelays[1] = RandomValue(rng);
    gClockNow = static_cast<long>(RandomValue(rng));
    gStand = static_cast<uint32_t>(rng());
    static const uint32_t kBits[] = {1, 4, 8, 0x20, 0x40, 0x10000, 0x8000000};
    for (int k = 0; k < 8; ++k) {
        gPool[k].ret[18] = Word(gPoolLists[k]);
        uint32_t flags = 0;
        for (uint32_t bit : kBits)
            if (rng() % 2) flags |= bit;
        gPool[k].ret[55] = flags;
        gPool[k].ret[32] = (rng() % 2 ? 0x10000u : 0u) | (rng() % 2 ? 0x100u : 0u) | rng() % 2;
        gPool[k].ret[82] = static_cast<uint32_t>(rng());
    }
    gWinRet[82] = static_cast<uint32_t>(rng());
}

// mFlags (+0xe8) from the bits these bodies test, with the rest random on some cases.
uint32_t RandomFlags(std::mt19937 &rng)
{
    static const uint32_t kBits[] = {1, 4, 8, 0x20, 0x40, 0x80, 0x10000, 0x20000, 0x40000, 0x100000, 0x400000, 0x8000000};
    uint32_t flags = rng() % 4 == 0 ? static_cast<uint32_t>(rng()) : 0u;
    for (uint32_t bit : kBits)
        if (rng() % 2) flags |= bit;
    return flags;
}

uint32_t BufferOrNull(std::mt19937 &rng)
{
    return rng() % 4 ? Word(&gBuffer) : 0u;
}

uint32_t ContextOrNull(std::mt19937 &rng)
{
    return rng() % 4 ? Word(&gContext) : 0u;
}

// The world's draw state (in the output area): `target` and an empty queue.
void SetState(World &w, uint32_t target, uint32_t count)
{
    const uint32_t words[5] = {target, 0, 0, 0, count};
    std::memcpy(OutArea(w.base), words, sizeof(words));
}

uint32_t *StateWords(Side &s)
{
    return reinterpret_cast<uint32_t *>(OutArea(s.c));
}

// The state's queue after a call: its windows to the comparison, the block freed and the words cleared (the block's
// address differs per side).
void TakeQueue(Side &s)
{
    uint32_t *state = StateWords(s);
    auto *first = reinterpret_cast<uint32_t *>(static_cast<uintptr_t>(state[1]));
    auto *last = reinterpret_cast<uint32_t *>(static_cast<uintptr_t>(state[2]));
    s.extra.push_back(static_cast<uint32_t>(last - first));
    for (uint32_t *p = first; p != last; ++p) s.extra.push_back(Norm(*p));
    std::free(first);
    state[1] = state[2] = state[3] = 0;
}

// ---- stand-ins for the direct cGZWin callees ----

uint32_t __fastcall StandActiveInChildren(void *self, void *, uint32_t on) // 0x9335b5
{
    gLog.push_back(0x9335b5u);
    gLog.push_back(Norm(Word(self)));
    gLog.push_back((on & 0xffu) != 0);
    return gStand & 1;
}

uint32_t __fastcall StandTransparency(void *self, void *, uint32_t on) // 0x933f60
{
    gLog.push_back(0x933f60u);
    gLog.push_back(Norm(Word(self)));
    gLog.push_back((on & 0xffu) != 0);
    return (gStand >> 1) & 1;
}

uint32_t __fastcall StandClearBuffer(void *self, void *) // 0x933a37
{
    gLog.push_back(0x933a37u);
    gLog.push_back(Norm(Word(self)));
    return (gStand >> 2) & 1;
}

uint32_t __fastcall StandBeginFade(void *self, void *, void *source) // 0x933184
{
    gLog.push_back(0x933184u);
    gLog.push_back(Norm(Word(self)));
    gLog.push_back(Norm(Word(source)));
    return 1;
}

// cGZFadeTmpWin's constructor (0x92fda9; ours by its symbol, as a constructor's address cannot be taken), stood in for
// on both sides (its own test is cGZFadeTmpWin_Construct): the block freed, a pool window returned for it.
void *__fastcall StandFadeWinCtor(void *memory, void *)
{
    gLog.push_back(0x92fda9u);
    ::operator delete(memory);
    return &gPool[7];
}

uint32_t __fastcall StandIsFading(void *self, void *) // 0x9339e8
{
    gLog.push_back(0x9339e8u);
    gLog.push_back(Norm(Word(self)));
    return (gStand >> 3) & 1;
}

void __fastcall StandStepFade(void *self, void *) // 0x933806
{
    gLog.push_back(0x933806u);
    gLog.push_back(Norm(Word(self)));
}

uint32_t __fastcall StandQueueDirty(void *self, void *, void *state) // 0x9333ca
{
    gLog.push_back(0x9333cau);
    gLog.push_back(Norm(Word(self)));
    gLog.push_back(Norm(Word(state)));
    return (gStand >> 4) & 1;
}

void __fastcall StandSetTarget(void *state, void *, void *context) // 0x93285b
{
    gLog.push_back(0x93285bu);
    gLog.push_back(Norm(Word(state)));
    gLog.push_back(TagOf(context));
}

void __fastcall StandQueue(void *state, void *, void *window) // 0x9301dc
{
    gLog.push_back(0x9301dcu);
    gLog.push_back(Norm(Word(state)));
    gLog.push_back(TagOf(window));
}

void __fastcall StandFadeTo(void *self, void *, uint32_t alpha, uint32_t duration) // 0x933e31
{
    gLog.push_back(0x933e31u);
    gLog.push_back(Norm(Word(self)));
    gLog.push_back(alpha & 0xffu);
    gLog.push_back(duration);
}

void *__cdecl StandDefaults() // 0x9c5baa
{
    gLog.push_back(0xDEFu);
    return gDefaultsPtr;
}

long __cdecl FakeClock() // clock(), the image's 0x83a46e
{
    gLog.push_back(0xC10Cu);
    return gClockNow;
}

struct DrawStands {
    shape::StandIn setTarget{0x93285bu, &cGZWin::WinDrawState::SetTarget, &StandSetTarget};
    shape::StandIn queue{0x9301dcu, &cGZWin::WinDrawState::Queue, &StandQueue};
};

void __fastcall OurDestroyState(cGZWin::WinDrawState *state, void *)
{
    state->~WinDrawState();
}

int32_t SmallCoord(std::mt19937 &rng)
{
    return static_cast<int32_t>(rng() % 200) - 100;
}

void RandomRect(World &w, uint32_t offset, std::mt19937 &rng)
{
    for (uint32_t i = 0; i < 4; ++i) Set32(w.base, offset + 4 * i, static_cast<uint32_t>(SmallCoord(rng)));
}

} // namespace

// ---- placement and alignment (slots 70..72) ----

// 0x9301f3: areas from a few values, so that edges and centres line up (odd sums of negatives test the halving);
// the window's area equal to the result on some cases (no SetAreaRect).
DIFF_TEST(cGZWin_PlaceRelativeTo, 0x9301f3)
{
    static uint32_t a[4];
    FinalFakes fakes;
    Each(ctx, "PlaceRelativeTo", 0x9301f3, reinterpret_cast<void *>(&cGZWinAdapters::PlaceRelativeTo), kVoid, 9301,
         [](World &w, std::mt19937 &rng, int i) {
             RandomFinal(rng);
             Set32(w.base, 0x58, PoolOrNull(rng));
             a[0] = rng() % 10 == 0 ? 0u : Word(&gPool[rng() % 8]);
             a[1] = i % 9 == 0 ? 0u : static_cast<uint32_t>(rng() % 0x200);
             if (rng() % 8 == 0) a[1] |= rng() & ~0x1ffu;
             a[2] = rng() % 2 ? 0u : static_cast<uint32_t>(Small(rng));
             a[3] = rng() % 2 ? 0u : static_cast<uint32_t>(Small(rng));
             if (rng() % 4 == 0) { // no parent and no offset: the area set only if it differs
                 Set32(w.base, 0x58, 0);
                 a[2] = a[3] = 0;
                 std::memcpy(gAreaPtr, gScreenArea, sizeof(gAreaPtr));
                 if (a[0] && rng() % 2) std::memcpy(gAreaPtr, gPoolArea[(TagOf(reinterpret_cast<void *>(a[0])) - 1) & 7], sizeof(gAreaPtr));
             }
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1], a[2], a[3]); });
}

DIFF_TEST(cGZWin_IsAlignedWith, 0x931892)
{
    static uint32_t a[2];
    FinalFakes fakes;
    Each(ctx, "IsAlignedWith", 0x931892, reinterpret_cast<void *>(&cGZWinAdapters::IsAlignedWith), kBool, 9302,
         [](World &, std::mt19937 &rng, int i) {
             RandomFinal(rng);
             a[0] = rng() % 10 == 0 ? 0u : Word(&gPool[rng() % 8]);
             static const uint32_t kMasks[] = {0, 1, 2, 0x10, 0x100, 0x101, 0x110, 0x111, 0x1ff, 0x103, 0x130};
             a[1] = i % 2 ? kMasks[rng() % 11] : static_cast<uint32_t>(rng() % 0x200);
             if (rng() % 8 == 0) a[1] |= rng() & ~0x1ffu;
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1]); });
}

DIFF_TEST(cGZWin_GetAlignment, 0x930fe5)
{
    static uint32_t a[1];
    FinalFakes fakes;
    Each(ctx, "GetAlignment", 0x930fe5, reinterpret_cast<void *>(&cGZWinAdapters::GetAlignment), kWord, 9303,
         [](World &, std::mt19937 &rng, int) {
             RandomFinal(rng);
             a[0] = rng() % 10 == 0 ? 0u : Word(&gPool[rng() % 8]);
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0]); });
}

// ---- the active chain (slot 113) ----

// 0x932231: on with every parent visible or not; the buffer of the window's size or not, made or not; off with a
// ready buffer fading out (a fade window: the image's constructor stood in for) or shut down.
DIFF_TEST(cGZWin_SetActiveChain, 0x932231)
{
    static uint32_t a[1];
    FinalFakes fakes;
    GameHeap heap;
    shape::CodePatch fadeWin{0x92fda9u, shape::CodeOf(&StandFadeWinCtor)};
    shape::CodePatch ourFadeWin{reinterpret_cast<void *>(&GZWF_FadeTmpWin_Construct), shape::CodeOf(&StandFadeWinCtor)};
    shape::StandIn children{0x9335b5u, &cGZWin::SetActiveInChildren, &StandActiveInChildren};
    shape::StandIn transparency{0x933f60u, &cGZWin::ApplyBufferTransparency, &StandTransparency};
    shape::StandIn clear{0x933a37u, &cGZWin::ClearBuffer, &StandClearBuffer};
    shape::StandIn fade{0x933184u, &cGZWin::BeginFadeFrom, &StandBeginFade};
    Each(ctx, "SetActiveChain", 0x932231, reinterpret_cast<void *>(&cGZWinAdapters::SetActiveChain), kBool, 9304,
         [](World &w, std::mt19937 &rng, int i) {
             RandomFinal(rng);
             Set32(w.base, 0xe8, RandomFlags(rng));
             Set32(w.base, 0x80, BufferOrNull(rng));
             RandomRect(w, 0xc8, rng);
             const int32_t *area = reinterpret_cast<const int32_t *>(w.base.obj + 0xc8);
             gBounds[0] = SmallCoord(rng);
             gBounds[1] = SmallCoord(rng);
             gBounds[2] = gBounds[0] + (rng() % 2 ? area[2] - area[0] : SmallCoord(rng));
             gBounds[3] = gBounds[1] + (rng() % 2 ? area[3] - area[1] : SmallCoord(rng));
             gBuffer.ret[12] = Word(gBounds);
             gBuffer.ret[39] = rng() % 4 != 0;
             gWinRet[172] = rng() % 4 != 0;
             gWinRet[126] = rng() % 2 ? 0u : 8u;
             for (auto &p : gPool) p.ret[86] = rng() % 5 != 0;
             if (rng() % 2) gWinRet[82] |= 0x400020u;
             a[0] = i % 2 ? 1u : (rng() % 4 == 0 ? 0x100u : 0u);
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0]); });
}

// 0x9335b5: the children's flags 0x10000 and visibility, their chains set or not, walked down the pool windows' own
// child lists.
DIFF_TEST(cGZWin_SetActiveInChildren, 0x9335b5)
{
    static uint32_t a[1];
    FinalFakes fakes;
    Each(ctx, "SetActiveInChildren", 0x9335b5, MemberAddress(&cGZWin::SetActiveInChildren), kBool, 9305,
         [](World &, std::mt19937 &rng, int i) {
             RandomFinal(rng);
             for (auto &p : gPool) {
                 p.ret[86] = rng() % 3 != 0;
                 p.ret[113] = rng() % 4 != 0;
                 p.ret[82] = rng() % 2 ? 0x10000u : 0u;
             }
             a[0] = i % 2 ? 1u : (rng() % 4 == 0 ? 0x100u : 0u);
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0]); });
}

// 0x933f60: the UI defaults service there or not.
DIFF_TEST(cGZWin_ApplyBufferTransparency, 0x933f60)
{
    static uint32_t a[1];
    FinalFakes fakes;
    shape::StandIn defaults{0x9c5baau, &GetCachedServiceObjectB, &StandDefaults};
    Each(ctx, "ApplyBufferTransparency", 0x933f60, MemberAddress(&cGZWin::ApplyBufferTransparency), kBool, 9306,
         [](World &w, std::mt19937 &rng, int i) {
             RandomFinal(rng);
             Set32(w.base, 0x80, BufferOrNull(rng));
             gDefaultsPtr = rng() % 4 ? &gDefaults : nullptr;
             a[0] = i % 2 ? 1u : (rng() % 4 == 0 ? 0x100u : 0u);
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0]); });
}

// ---- drawing (slots 136, 137) ----

// 0x931d2c: hidden, fading or not; hooks that take the draw or not (some removed meanwhile, the call nested or
// not); a redraw needed or not; the draw context there or not, with each state bit; the children's flags.
DIFF_TEST(cGZWin_DrawWindow, 0x931d2c)
{
    FinalFakes fakes;
    GameHeap heap;
    DrawStands stands;
    shape::StandIn fading{0x9339e8u, &cGZWin::IsFading, &StandIsFading};
    shape::StandIn step{0x933806u, &cGZWin::StepFade, &StandStepFade};
    shape::StandIn clear{0x933a37u, &cGZWin::ClearBuffer, &StandClearBuffer};
    shape::StandIn dirty{0x9333cau, &cGZWin::QueueDirtyDescendants, &StandQueueDirty};
    Each(ctx, "DrawWindow", 0x931d2c, reinterpret_cast<void *>(&cGZWinAdapters::DrawWindow), kBool, 9307,
         [](World &w, std::mt19937 &rng, int) {
             RandomFinal(rng);
             uint32_t flags = RandomFlags(rng);
             if (rng() % 3) flags |= 1;
             Set32(w.base, 0xe8, flags);
             Set32(w.base, 0x58, PoolOrNull(rng));
             Set32(w.base, 0x80, BufferOrNull(rng));
             Set32(w.base, 0x88, ContextOrNull(rng));
             w.base.obj[0x8c] = static_cast<uint8_t>(rng() % 3 != 0);
             w.base.obj[0x8e] = static_cast<uint8_t>(rng() % 2);
             w.base.obj[0xb0] = static_cast<uint8_t>(rng() % 4 == 0);
             // Hooks removed during a call are still hooked (RemoveMessageHook only defers those): the original
             // erases what it finds without checking it found one.
             for (int n = static_cast<int>(rng() % 4); n > 0; --n) w.hooks.push_back(&gRefs[rng() % 3]);
             std::vector<Fake *> left = w.hooks;
             for (int n = static_cast<int>(rng() % 3); n > 0 && !left.empty(); --n) {
                 const size_t k = rng() % left.size();
                 w.removed.push_back(left[k]);
                 left.erase(left.begin() + static_cast<std::ptrdiff_t>(k));
             }
             for (auto &r : gRefs) r.ret[3] = rng() % 4 == 0;
         },
         [](void *fn, Side &s) { return Call(fn, s, OutWord(s)); });
}

// 0x932041: the buffer and parent there or not, the parent's draw context there or not, each state bit, the shader
// face there or not, with a colour or not.
DIFF_TEST(cGZWin_DrawBuffer, 0x932041)
{
    FinalFakes fakes;
    DrawStands stands;
    Each(ctx, "DrawBuffer", 0x932041, reinterpret_cast<void *>(&cGZWinAdapters::DrawBuffer), kBool, 9308,
         [](World &w, std::mt19937 &rng, int) {
             RandomFinal(rng);
             Set32(w.base, 0xe8, RandomFlags(rng));
             Set32(w.base, 0x58, rng() % 6 ? Word(&gPool[rng() % 8]) : 0u);
             Set32(w.base, 0x80, BufferOrNull(rng));
             for (auto &p : gPool) p.ret[106] = ContextOrNull(rng);
         },
         [](void *fn, Side &s) { return Call(fn, s, OutWord(s)); });
}

// 0x9333ca: the children's flags and changed marks, walked down the pool windows' own child lists (whose marks it
// clears).
DIFF_TEST(cGZWin_QueueDirtyDescendants, 0x9333ca)
{
    FinalFakes fakes;
    DrawStands stands;
    Each(ctx, "QueueDirtyDescendants", 0x9333ca, MemberAddress(&cGZWin::QueueDirtyDescendants), kBool, 9309,
         [](World &w, std::mt19937 &rng, int) {
             RandomFinal(rng);
             w.base.obj[0x8e] = static_cast<uint8_t>(rng() % 3 != 0);
         },
         [](void *fn, Side &s) { return Call(fn, s, OutWord(s)); });
}

// 0x933a37: the buffer there or not, locked or not; its transparent colour, else its draw-context face or neither.
DIFF_TEST(cGZWin_ClearBuffer, 0x933a37)
{
    FinalFakes fakes;
    Each(ctx, "ClearBuffer", 0x933a37, MemberAddress(&cGZWin::ClearBuffer), kBool, 9310,
         [](World &w, std::mt19937 &rng, int) {
             RandomFinal(rng);
             Set32(w.base, 0x80, BufferOrNull(rng));
             gBuffer.ret[6] = rng() % 4 != 0;
             gBuffer.ret[26] = rng() % 2;
         },
         [](void *fn, Side &s) { return Call(fn, s); });
}

// ---- the draw state ----

// 0x930121: the target there or not (popped and released), the queue empty or not (freed).
DIFF_TEST(cGZWin_WinDrawState_Destructor, 0x930121)
{
    static int n;
    FinalFakes fakes;
    ServiceHeap heap(ctx);
    Each(ctx, "~WinDrawState", 0x930121, reinterpret_cast<void *>(&OurDestroyState), kVoid, 9311,
         [](World &w, std::mt19937 &rng, int) {
             RandomFinal(rng);
             SetState(w, rng() % 3 ? (rng() % 2 ? Word(&gContext) : Word(&gContext2)) : 0u, static_cast<uint32_t>(rng() % 4));
             n = static_cast<int>(rng() % 3);
         },
         [](void *fn, Side &s) {
             if (n) { // a queue block (its contents are not read)
                 uint32_t *state = StateWords(s);
                 auto *block = static_cast<uint32_t *>(std::calloc(4, 4));
                 state[1] = Word(block);
                 state[2] = Word(block + n);
                 state[3] = Word(block + 4);
             }
             return reinterpret_cast<uint32_t(__thiscall *)(void *)>(fn)(OutArea(s.c));
         });
}

// 0x93285b: the same target, another or none, from each.
DIFF_TEST(cGZWin_WinDrawState_SetTarget, 0x93285b)
{
    static uint32_t a[1];
    FinalFakes fakes;
    Each(ctx, "WinDrawState::SetTarget", 0x93285b, MemberAddress(&cGZWin::WinDrawState::SetTarget), kVoid, 9312,
         [](World &w, std::mt19937 &rng, int) {
             RandomFinal(rng);
             const uint32_t targets[3] = {0u, Word(&gContext), Word(&gContext2)};
             SetState(w, targets[rng() % 3], static_cast<uint32_t>(rng() % 4));
             a[0] = targets[rng() % 3];
         },
         [](void *fn, Side &s) {
             return reinterpret_cast<uint32_t(__thiscall *)(void *, uint32_t)>(fn)(OutArea(s.c), a[0]);
         });
}

// 0x9301dc: one to four windows queued onto an empty queue (the vector grows).
DIFF_TEST(cGZWin_WinDrawState_Queue, 0x9301dc)
{
    static uint32_t a[4];
    static int n;
    FinalFakes fakes;
    ServiceHeap heap(ctx);
    Each(ctx, "WinDrawState::Queue", 0x9301dc, MemberAddress(&cGZWin::WinDrawState::Queue), kVoid, 9313,
         [](World &w, std::mt19937 &rng, int) {
             RandomFinal(rng);
             SetState(w, 0, static_cast<uint32_t>(rng() % 4));
             n = 1 + static_cast<int>(rng() % 4);
             for (auto &v : a) v = Word(&gPool[rng() % 8]);
         },
         [](void *fn, Side &s) {
             for (int k = 0; k < n; ++k) reinterpret_cast<void(__thiscall *)(void *, uint32_t)>(fn)(OutArea(s.c), a[k]);
             TakeQueue(s);
             return 0u;
         });
}

// 0x930e20: up to four queued windows, a count no more than them and a first no more than the count.
DIFF_TEST(cGZWin_WinDrawState_DrawQueuedFrom, 0x930e20)
{
    static uint32_t a[4], first, count;
    static int n;
    FinalFakes fakes;
    Each(ctx, "WinDrawState::DrawQueuedFrom", 0x930e20, MemberAddress(&cGZWin::WinDrawState::DrawQueuedFrom), kVoid,
         9314,
         [](World &w, std::mt19937 &rng, int) {
             RandomFinal(rng);
             n = static_cast<int>(rng() % 5);
             count = static_cast<uint32_t>(rng() % (n + 1));
             first = static_cast<uint32_t>(rng() % (count + 1));
             SetState(w, 0, count);
             for (auto &v : a) v = Word(&gPool[rng() % 8]);
         },
         [](void *fn, Side &s) {
             uint32_t *state = StateWords(s);
             auto *block = static_cast<uint32_t *>(std::malloc(4 * (n + 1)));
             std::memcpy(block, a, 4 * n);
             state[1] = Word(block);
             state[2] = state[3] = Word(block + n);
             reinterpret_cast<void(__thiscall *)(void *, uint32_t)>(fn)(OutArea(s.c), first);
             s.extra.push_back(state[3] == Word(block + n));
             TakeQueue(s);
             return 0u;
         });
}

// ---- fades ----

// 0x9339e8: the flags; the duration there or not, a multiple of 256 or not.
DIFF_TEST(cGZWin_IsFading, 0x9339e8)
{
    FinalFakes fakes;
    Each(ctx, "IsFading", 0x9339e8, MemberAddress(&cGZWin::IsFading), kBool, 9315,
         [](World &w, std::mt19937 &rng, int) {
             RandomFinal(rng);
             Set32(w.base, 0xe8, RandomFlags(rng));
             gWinRet[126] = static_cast<uint32_t>(rng());
             if (rng() % 3 == 0) gVarValue[2] &= ~0xffu;
         },
         [](void *fn, Side &s) { return Call(fn, s); });
}

// 0x933806: the properties there or not; durations of each sign; clocks before, inside and past the fade; the
// buffer and its shader there or not.
DIFF_TEST(cGZWin_StepFade, 0x933806)
{
    FinalFakes fakes;
    shape::StandIn clock{0x83a46eu, &std::clock, &FakeClock};
    Each(ctx, "StepFade", 0x933806, MemberAddress(&cGZWin::StepFade), kVoid, 9316,
         [](World &w, std::mt19937 &rng, int) {
             RandomFinal(rng);
             uint32_t flags = RandomFlags(rng);
             if (rng() % 3) flags |= 0x10020;
             Set32(w.base, 0xe8, flags);
             Set32(w.base, 0x80, BufferOrNull(rng));
             gWinRet[126] = rng() % 3 ? 7u : static_cast<uint32_t>(rng());
             gVarValue[0] = static_cast<uint32_t>(rng());
             gVarValue[1] = static_cast<uint32_t>(rng() % 3 ? rng() % 10000 : rng());
             const int32_t durations[] = {0, 1, -1, 255, -255, 1000, -1000, static_cast<int32_t>(rng())};
             gVarValue[2] = static_cast<uint32_t>(durations[rng() % 8]);
             gClockNow = static_cast<long>(gVarValue[1] + (rng() % 4 ? rng() % 2000 : rng()));
         },
         [](void *fn, Side &s) { return Call(fn, s); });
}

// 0x933e31: the flags, the buffer and its shader there or not; the variants made are logged by the property fake.
DIFF_TEST(cGZWin_FadeTo, 0x933e31)
{
    static uint32_t a[2];
    FinalFakes fakes;
    GameHeap heap;
    shape::StandIn clock{0x83a46eu, &std::clock, &FakeClock};
    Each(ctx, "FadeTo", 0x933e31, MemberAddress(&cGZWin::FadeTo), kVoid, 9317,
         [](World &w, std::mt19937 &rng, int) {
             RandomFinal(rng);
             Set32(w.base, 0xe8, RandomFlags(rng));
             Set32(w.base, 0x80, BufferOrNull(rng));
             a[0] = static_cast<uint32_t>(rng());
             a[1] = RandomValue(rng);
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1]); });
}

// 0x933184: a source with a parent or not (then the main window), with a buffer or not.
DIFF_TEST(cGZWin_BeginFadeFrom, 0x933184)
{
    static uint32_t a[1];
    FinalFakes fakes;
    shape::StandIn fadeTo{0x933e31u, &cGZWin::FadeTo, &StandFadeTo};
    Each(ctx, "BeginFadeFrom", 0x933184, MemberAddress(&cGZWin::BeginFadeFrom), kBool, 9318,
         [](World &w, std::mt19937 &rng, int) {
             RandomFinal(rng);
             Set32(w.base, 0xe8, static_cast<uint32_t>(rng()));
             Set32(w.base, 0x80, BufferOrNull(rng));
             const int k = static_cast<int>(rng() % 8);
             a[0] = Word(&gPool[k]);
             gPool[k].ret[114] = BufferOrNull(rng);
             gWinRet[10] = Word(&gPool[rng() % 8]);
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0]); });
}
