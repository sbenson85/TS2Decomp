// Differential tests for the folded one-line getters/setters against the methods of the classes that
// own them (rz::cRZSystemService, cGZTimerService, cRZCallbackThread): each is run on the same random
// memory block on both sides (ours as a qualified call, so the block needs no vtable); return value
// (the byte only, where the original returns in al) and the block afterwards are compared.
#include "difftest.h"
#include "gz/cGZTimerService.h"
#include "rz/RZSystemServiceBase.h"
#include "rz/cRZThread.h"

#include <cstring>
#include <random>

namespace {

constexpr uint32_t kBlock = 0x60;
constexpr uint32_t kTimerFace = 0x1c; // the cIGZTimerService face in cGZTimerService

void Fill(unsigned char *block, std::mt19937 &rng)
{
    for (uint32_t i = 0; i < kBlock; ++i) block[i] = static_cast<unsigned char>(rng());
}

using GetFn = uint32_t(__thiscall *)(const void *);
using SetFn = void(__thiscall *)(void *, uint32_t);

// A slot of our cRZSystemService vtable (the +0 face), for the byte accessors: the game hands the raw
// dword over, which a C++ call through the bool parameter would normalise first.
void *OurServiceSlot(int slot)
{
    static rz::cRZSystemService service(0, 0);
    return (*reinterpret_cast<void ***>(static_cast<cIGZSystemService *>(&service)))[slot];
}
rz::cRZSystemService *Service(void *block) { return reinterpret_cast<rz::cRZSystemService *>(block); }
cGZTimerService *Timer(void *block) { return reinterpret_cast<cGZTimerService *>(block); }
cRZCallbackThread *Thread(void *block) { return reinterpret_cast<cRZCallbackThread *>(block); }

void CheckGetter(difftest::Context &ctx, uint32_t rva, uint32_t (*ours)(unsigned char *), uint32_t face, uint32_t offset)
{
    auto orig = ctx.Original<GetFn>(rva);
    std::mt19937 rng(rva);
    for (int run = 0; run < 200; ++run) {
        alignas(8) unsigned char a[kBlock], b[kBlock];
        Fill(a, rng);
        std::memcpy(b, a, kBlock);
        uint32_t ra = orig(a + face), rb = ours(b);
        ++ctx.cases;
        if (ra != rb || ra != *reinterpret_cast<uint32_t *>(a + face + offset) || std::memcmp(a, b, kBlock) != 0)
            ctx.Fail("0x%x run %d: %08x/%08x", rva, run, ra, rb);
    }
}

void CheckSetter(difftest::Context &ctx, uint32_t rva, void (*ours)(unsigned char *, uint32_t), uint32_t face, uint32_t offset)
{
    auto orig = ctx.Original<SetFn>(rva);
    std::mt19937 rng(rva);
    for (int run = 0; run < 200; ++run) {
        alignas(8) unsigned char a[kBlock], b[kBlock];
        Fill(a, rng);
        std::memcpy(b, a, kBlock);
        uint32_t value = static_cast<uint32_t>(rng());
        orig(a + face, value);
        ours(b, value);
        ++ctx.cases;
        if (std::memcmp(a, b, kBlock) != 0 || *reinterpret_cast<uint32_t *>(a + face + offset) != value)
            ctx.Fail("0x%x run %d: block differs", rva, run);
    }
}

} // namespace

DIFF_TEST(TrivialAccessors_Getters, 0x145770)
{
    CheckGetter(ctx, 0x46390, [](unsigned char *p) { return Timer(p)->cGZTimerService::GetDelta(); }, kTimerFace, 0x8);
    CheckGetter(ctx, 0x145770, [](unsigned char *p) { return Service(p)->rz::cRZSystemService::GetServiceID(); }, 0, 0xc);
    CheckGetter(ctx, 0x149cf0,
                [](unsigned char *p) { return static_cast<uint32_t>(Service(p)->rz::cRZSystemService::GetServicePriority()); }, 0, 0x10);
    CheckGetter(ctx, 0x149cf0, [](unsigned char *p) { return Timer(p)->cGZTimerService::GetTickCount(); }, kTimerFace, 0x10);
}

DIFF_TEST(TrivialAccessors_Setters, 0x149c60)
{
    CheckSetter(ctx, 0x149c60, [](unsigned char *p, uint32_t v) { Service(p)->rz::cRZSystemService::SetServiceID(v); }, 0, 0xc);
    CheckSetter(ctx, 0x47fc80, [](unsigned char *p, uint32_t v) { Timer(p)->cGZTimerService::SetMaxDelta(v); }, kTimerFace, 0x18);
    CheckSetter(ctx, 0x5506e0, [](unsigned char *p, uint32_t v) { Timer(p)->cGZTimerService::SetTimeOffset(v); }, 0, 0x30);
}

DIFF_TEST(TrivialAccessors_ByteField, 0x156110)
{
    auto get = ctx.Original<uint8_t(__thiscall *)(const void *)>(0x156110);
    auto set = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x1b9690);
    std::mt19937 rng(0x156110);
    auto ourGet = reinterpret_cast<uint8_t(__thiscall *)(const void *)>(OurServiceSlot(6));
    auto ourSet = reinterpret_cast<void(__thiscall *)(void *, uint32_t)>(OurServiceSlot(7));
    for (int run = 0; run < 300; ++run) {
        alignas(4) unsigned char a[kBlock], b[kBlock];
        Fill(a, rng);
        std::memcpy(b, a, kBlock);
        ++ctx.cases;
        if (get(a) != ourGet(b) || get(a) != a[0x18]) ctx.Fail("GetByte18 run %d", run);
        // The argument is a dword; only its low byte is stored, the neighbours are untouched.
        uint32_t value = static_cast<uint32_t>(rng());
        set(a, value);
        ourSet(b, value);
        if (std::memcmp(a, b, kBlock) != 0 || a[0x18] != static_cast<uint8_t>(value)) ctx.Fail("SetByte18 run %d", run);
    }
}

DIFF_TEST(TrivialAccessors_ByteField09, 0x4e9cc0)
{
    auto get = ctx.Original<uint8_t(__thiscall *)(const void *)>(0x4e9cc0);
    auto set = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x4ea470);
    std::mt19937 rng(0x4e9cc0);
    for (int run = 0; run < 300; ++run) {
        alignas(4) unsigned char a[kBlock], b[kBlock];
        Fill(a, rng);
        std::memcpy(b, a, kBlock);
        ++ctx.cases;
        if (get(a) != Thread(b)->IsOwnedByCaller() || get(a) != a[9]) ctx.Fail("GetByte09 run %d", run);
        uint32_t value = static_cast<uint32_t>(rng());
        set(a, value);
        Thread(b)->SetOwnedByCaller(static_cast<uint8_t>(value));
        if (std::memcmp(a, b, kBlock) != 0 || a[9] != static_cast<uint8_t>(value)) ctx.Fail("SetByte09 run %d", run);
    }
}

DIFF_TEST(TrivialAccessors_DoNothing, 0x140fe0)
{
    auto nothing = ctx.Original<void(__thiscall *)(void *)>(0x140fe0);
    std::mt19937 rng(0x140fe0);
    for (int run = 0; run < 50; ++run) {
        alignas(4) unsigned char a[kBlock], b[kBlock];
        Fill(a, rng);
        std::memcpy(b, a, kBlock);
        nothing(a);
        reinterpret_cast<cRZStopwatch *>(b)->~cRZStopwatch(); // ours: the empty destructor the compiler leaves out
        ++ctx.cases;
        if (std::memcmp(a, b, kBlock) != 0) ctx.Fail("DoNothing changed the block");
        Fill(b, rng);
        std::memcpy(a, b, kBlock);
        nothing(a);
        if (std::memcmp(a, b, kBlock) != 0) ctx.Fail("the original changed the block");
    }
}

DIFF_TEST(TrivialAccessors_ReturnTrue, 0x144910)
{
    auto yes = ctx.Original<uint8_t(__thiscall *)(const void *)>(0x144910);
    auto yesArg = ctx.Original<uint8_t(__thiscall *)(const void *, uint32_t)>(0x148260);
    std::mt19937 rng(0x144910);
    for (int run = 0; run < 100; ++run) {
        alignas(4) unsigned char a[kBlock], b[kBlock];
        Fill(a, rng);
        std::memcpy(b, a, kBlock);
        uint32_t arg = static_cast<uint32_t>(rng());
        ++ctx.cases;
        if (yes(a) != 1 || !Service(b)->rz::cRZSystemService::Init()) ctx.Fail("ReturnTrue run %d", run);
        if (yesArg(a, arg) != 1 || !Service(b)->rz::cRZSystemService::OnTick(arg)) ctx.Fail("ReturnTrueIgnoringArgument run %d", run);
        if (std::memcmp(a, b, kBlock) != 0) ctx.Fail("block changed");
    }
}
