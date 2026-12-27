// Differential tests for the AddRef/Release thunks of cRZSystemService-based classes. Each original
// runs on a fabricated block holding a cRZUnknownMT whose vtable has a recording deleting destructor in
// slot 3, called with the subobject pointer the thunk expects. Ours is the same slot of the same face in
// a real class of that layout (cGZRegistry: service part at +4; cGZTimerService: service part at +0), so
// the compiler's adjustor thunks run; 0x1b9640 / 0x1b967a are qualified calls on rz::cRZSystemService.
// Result, counts and the recorded deletion are compared.
#include "difftest.h"
#include "gz/cGZRegistry.h"
#include "gz/cGZTimerService.h"
#include "rz/RZSystemServiceBase.h"

#include <cstring>
#include <random>
#include <vector>

namespace {

constexpr uint32_t kService = 0x10; // where the cRZSystemService part lies in the block

std::vector<int64_t> gLog;
unsigned char *gBase = nullptr;

void *__fastcall RecordingDelete(void *self, void * /*edx*/, uint32_t flags)
{
    gLog.push_back(static_cast<unsigned char *>(self) - gBase);
    gLog.push_back(flags);
    return self;
}

using ThunkFn = uint32_t(__thiscall *)(void *);

uint32_t __fastcall ServiceAddRef(void *self) { return static_cast<rz::cRZSystemService *>(self)->rz::cRZSystemService::AddRef(); }
uint32_t __fastcall ServiceRelease(void *self) { return static_cast<rz::cRZSystemService *>(self)->rz::cRZSystemService::Release(); }

enum class Ours { ServicePart, Registry, RegistryService, RegistryUnknown, Timer, TimerUnknown, TimerFace };

struct Thunk {
    uint32_t rva;
    bool release;
    int32_t entry; // pointer given to the thunk, relative to the service part
    Ours ours;
};

const Thunk kThunks[] = {
    {0x1b9640, false, 0, Ours::ServicePart},
    {0x145240, false, -4, Ours::Registry},
    {0x145248, false, 0, Ours::RegistryService},
    {0x145250, false, 4, Ours::RegistryUnknown},
    {0x1cc320, false, 0, Ours::Timer},
    {0x1cc325, false, 4, Ours::TimerUnknown},
    {0x1cc32d, false, 0x1c, Ours::TimerFace},
    {0x1b967a, true, 0, Ours::ServicePart},
    {0x1a85b0, true, -4, Ours::Registry},
    {0x1a85b8, true, 0, Ours::RegistryService},
    {0x1a85c0, true, 4, Ours::RegistryUnknown},
    {0x1cd7a0, true, 0, Ours::Timer},
    {0x1cd7a5, true, 4, Ours::TimerUnknown},
    {0x1cd7ad, true, 0x1c, Ours::TimerFace},
};

ThunkFn Slot(void *face, bool release) { return reinterpret_cast<ThunkFn>((*reinterpret_cast<void ***>(face))[release ? 2 : 1]); }

ThunkFn OursFor(const Thunk &t, cGZRegistry &registry, cGZTimerService &timer)
{
    rz::cRZSystemService *registryService = &registry;
    switch (t.ours) {
    case Ours::Registry: return Slot(static_cast<cIGZRegistry *>(&registry), t.release);
    case Ours::RegistryService: return Slot(static_cast<cIGZSystemService *>(registryService), t.release);
    case Ours::RegistryUnknown: return Slot(static_cast<cRZUnknownMT *>(registryService), t.release);
    case Ours::Timer: return Slot(static_cast<cIGZSystemService *>(&timer), t.release);
    case Ours::TimerUnknown: return Slot(static_cast<cRZUnknownMT *>(&timer), t.release);
    case Ours::TimerFace: return Slot(static_cast<cIGZTimerService *>(&timer), t.release);
    default: return reinterpret_cast<ThunkFn>(t.release ? &ServiceRelease : &ServiceAddRef);
    }
}

} // namespace

DIFF_TEST(RZSystemServiceThunks_AddRefRelease, 0x1cc320)
{
    void *vtable[6] = {nullptr, nullptr, nullptr, reinterpret_cast<void *>(&RecordingDelete), nullptr, nullptr};
    std::mt19937 rng(0x7407);
    cGZRegistry registry;
    cGZTimerService timer;
    for (const Thunk &t : kThunks) {
        const ThunkFn ours = OursFor(t, registry, timer);
        auto orig = ctx.Original<uint32_t(__thiscall *)(void *)>(t.rva);
        for (int run = 0; run < 60; ++run) {
            alignas(8) unsigned char a[0x40], b[0x40];
            for (int i = 0; i < 0x40; ++i) a[i] = static_cast<unsigned char>(rng());
            std::memcpy(b, a, sizeof(a));
            // The cRZUnknownMT part: vtable pointer and count, 4 bytes after the service part.
            uint32_t count = t.release ? rng() % 5 : (run % 7 == 0 ? 0xffffffffu : rng() % 6);
            for (unsigned char *block : {a, b}) {
                *reinterpret_cast<void **>(block + kService + 4) = vtable;
                *reinterpret_cast<uint32_t *>(block + kService + 8) = count;
            }
            uint32_t ra, rb;
            gLog.clear();
            gBase = a;
            ra = orig(a + kService + t.entry);
            std::vector<int64_t> logA = gLog;
            gLog.clear();
            gBase = b;
            rb = ours(b + kService + t.entry);
            ++ctx.cases;
            if (ra != rb || logA != gLog || std::memcmp(a, b, sizeof(a)) != 0) {
                ctx.Fail("0x%x count %u: result %u/%u, count %u/%u, deletions %zu/%zu", t.rva, count, ra, rb,
                         *reinterpret_cast<uint32_t *>(a + kService + 8), *reinterpret_cast<uint32_t *>(b + kService + 8), logA.size(), gLog.size());
            }
            if (t.release && count <= 1 && (logA.size() != 2 || logA[1] != 1)) ctx.Fail("0x%x count %u: no deletion with flags 1", t.rva, count);
            if (t.release && count > 1 && !logA.empty()) ctx.Fail("0x%x count %u: unexpected deletion", t.rva, count);
        }
    }
}
