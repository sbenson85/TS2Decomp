// Differential tests for the nine cached service getters (RVAs 0xb390c0, 0xb39110, 0xb38ea0,
// 0xb38e50, 0xb38fb0, 0xb8bcb0, 0xb9a990, 0xb9a940, 0x259c20). Each runs the original and the
// CachedServiceGetter instantiation on the same globals, with a fake service whose slot 5 records
// its identifiers and stores a chosen object, and fake objects whose slot 2 (Release) records the
// call. Compared: the return value, the cache global afterwards, and the calls made.
//
// Release exceptions: the original's temporary-holder release (0x1466e0) catches C++ exceptions
// (try/catch(...) built with /EHs) and lets SEH exceptions through; ReleaseThrows checks both, and
// that the cache global is already set when the release raises.
#include "difftest.h"
#include "rz/ServiceGetters.h"

#include <windows.h>

#include <cstring>
#include <vector>

namespace {

struct Call {
    int slot;
    const void *self;
    uint32_t a, b;
    const void *wrote; // what slot 5 stored through its output pointer
};

std::vector<Call> gCalls;
void *gServiceResult = nullptr; // what the fake service's slot 5 stores (null is a valid answer)

// Fakes are called as __thiscall: `this` in ecx, stack arguments popped by the callee. A __fastcall
// function with a dummy edx takes the same registers and stack layout.
uint32_t __fastcall RecordRelease(void *self, void * /*edx*/)
{
    gCalls.push_back({2, self, 0, 0, nullptr});
    return 0;
}

uint32_t __fastcall RecordQuery(void *self, void * /*edx*/, uint32_t a, uint32_t b, void **out)
{
    gCalls.push_back({5, self, a, b, gServiceResult});
    *out = gServiceResult;
    return 0;
}

void *gFakeVTable[8];

struct FakeObject {
    void *vtable;
    uint32_t pad;
};

FakeObject gFramework{}, gCached{}, gFromA{}, gFromB{};

void SetupFakes()
{
    std::memset(gFakeVTable, 0, sizeof(gFakeVTable));
    gFakeVTable[2] = reinterpret_cast<void *>(&RecordRelease);
    gFakeVTable[5] = reinterpret_cast<void *>(&RecordQuery);
    gFramework.vtable = gCached.vtable = gFromA.vtable = gFromB.vtable = gFakeVTable;
}

// The cache globals of the nine getters, and the service global 0x10c9378 they read through.
constexpr uint32_t kCaches[] = {0x10faf6c, 0x10faf74, 0x10faf70, 0x10faf78, 0x10faf7c, 0x10faf80, 0x10fc684, 0x10fc6c0, 0x10fc6bc, 0x10cc8ec, 0x10cc2d8};

void SetGlobals(difftest::Context &ctx, uint32_t cacheRva, void *cached, void *service)
{
    for (uint32_t rva : kCaches) *ctx.image.At<void *>(rva) = nullptr;
    *ctx.image.At<void *>(cacheRva) = cached;
    *ctx.image.At<void *>(0x10c9378) = service;
}

void ResetRun(void *result)
{
    gCalls.clear();
    gServiceResult = result;
}

bool SameCalls(const std::vector<Call> &a, const std::vector<Call> &b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        const Call &x = a[i], &y = b[i];
        if (x.slot != y.slot || x.self != y.self || x.a != y.a || x.b != y.b || x.wrote != y.wrote) return false;
    }
    return true;
}

using Getter = void *(*)();

void *gOrigGetter;
Getter gOursGetter;

void CallOriginal()
{
    reinterpret_cast<void *(__cdecl *)()>(gOrigGetter)();
}
void CallOurs()
{
    gOursGetter();
}

// Runs fn and reports whether an SEH exception escaped it (C++ exceptions escaping would also show
// up here, as code 0xE06D7363). Free of C++ objects, as __try requires.
using Thunk = void (*)();
unsigned long EscapedCode(Thunk fn)
{
    __try {
        fn();
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return GetExceptionCode();
    }
}

uint32_t __fastcall RaisingRelease(void *, void *)
{
    RaiseException(0xE0001234, 0, 0, nullptr);
    return 0;
}
uint32_t __fastcall ThrowingRelease(void *, void *)
{
    throw 42;
}

void *gRaisingVTable[8];
FakeObject gRaising{};
FakeObject gThrowing{};

// Compares the original getter with ours over the matrix of cache, service and result states.
void CheckGetter(difftest::Context &ctx, const char *name, uint32_t cacheRva, void *(*ours)(), uint32_t rva)
{
    SetupFakes();
    gOrigGetter = ctx.image.At(rva);
    gOursGetter = ours;

    void *caches[] = {nullptr, &gCached};
    void *services[] = {nullptr, &gFramework};
    void *results[] = {nullptr, &gFromA, &gFromB};
    for (void *cachedIn : caches)
        for (void *service : services)
            for (void *result : results) {
                SetGlobals(ctx, cacheRva, cachedIn, service);
                ResetRun(result);
                void *a = reinterpret_cast<void *(__cdecl *)()>(gOrigGetter)();
                void *cacheA = *ctx.image.At<void *>(cacheRva);
                std::vector<Call> callsA = gCalls;

                SetGlobals(ctx, cacheRva, cachedIn, service);
                ResetRun(result);
                void *b = ours();
                void *cacheB = *ctx.image.At<void *>(cacheRva);
                ++ctx.cases;
                if (a != b || cacheA != cacheB || !SameCalls(callsA, gCalls))
                    ctx.Fail("%s cache=%p service=%p result=%p: original %p (cache %p, %zu calls), ours %p (cache %p, %zu calls)",
                             name, cachedIn, service, result, a, cacheA, callsA.size(), b, cacheB, gCalls.size());
            }

    // Release raising an SEH exception, or a C++ exception, from the temporary: the cache is already
    // set when the release runs, and the original swallows only the C++ one.
    struct Case {
        const char *what;
        uint32_t (__fastcall *release)(void *, void *);
        FakeObject *object;
    };
    gRaising.vtable = gThrowing.vtable = gRaisingVTable;
    Case cases[] = {{"SEH", &RaisingRelease, &gRaising}, {"C++", &ThrowingRelease, &gThrowing}};
    for (Case &c : cases) {
        gRaisingVTable[2] = reinterpret_cast<void *>(c.release);
        SetGlobals(ctx, cacheRva, nullptr, &gFramework);
        ResetRun(c.object);
        unsigned long ea = EscapedCode(&CallOriginal);
        void *cacheA = *ctx.image.At<void *>(cacheRva);

        SetGlobals(ctx, cacheRva, nullptr, &gFramework);
        ResetRun(c.object);
        unsigned long eb = EscapedCode(&CallOurs);
        void *cacheB = *ctx.image.At<void *>(cacheRva);
        ++ctx.cases;
        if (ea != eb || cacheA != cacheB)
            ctx.Fail("%s release of %s: original escaped 0x%08lx, cache %p; ours escaped 0x%08lx, cache %p", name, c.what, ea, cacheA,
                     eb, cacheB);
    }
    SetGlobals(ctx, cacheRva, nullptr, nullptr);
}

} // namespace

DIFF_TEST(ServiceGetter_b390c0, 0xb390c0)
{
    CheckGetter(ctx, "b390c0", 0x10faf6c, &CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>, 0xb390c0);
}

DIFF_TEST(ServiceGetter_b39110, 0xb39110)
{
    CheckGetter(ctx, "b39110", 0x10faf74, &CachedServiceGetter<ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>, 0xb39110);
}

DIFF_TEST(ServiceGetter_b38ea0, 0xb38ea0)
{
    CheckGetter(ctx, "b38ea0", 0x10faf70, &CachedServiceGetter<ts2_rva_10faf70, 0xeb7d6513, 0xcb7d64f8>, 0xb38ea0);
}

DIFF_TEST(ServiceGetter_b38e50, 0xb38e50)
{
    CheckGetter(ctx, "b38e50", 0x10faf78, &CachedServiceGetter<ts2_rva_10faf78, 0x0c4f252f, 0x2c4f2954>, 0xb38e50);
}

DIFF_TEST(ServiceGetter_b39070, 0xb39070)
{
    CheckGetter(ctx, "b39070", 0x10faf7c, &CachedServiceGetter<ts2_rva_10faf7c, 0xac6965bc, 0x6c69658c>, 0xb39070);
}

DIFF_TEST(ServiceGetter_b38fb0, 0xb38fb0)
{
    CheckGetter(ctx, "b38fb0", 0x10faf80, &CachedServiceGetter<ts2_rva_10faf80, 0x0dc7057a, 0xcdb467ae>, 0xb38fb0);
}

DIFF_TEST(ServiceGetter_b8bcb0, 0xb8bcb0)
{
    CheckGetter(ctx, "b8bcb0", 0x10fc684, &CachedServiceGetter<ts2_rva_10fc684, 0x056b906e, 0x9af5e924>, 0xb8bcb0);
}

DIFF_TEST(ServiceGetter_b9a990, 0xb9a990)
{
    CheckGetter(ctx, "b9a990", 0x10fc6c0, &CachedServiceGetter<ts2_rva_10fc6c0, 0x4bcf1bb0, 0x0bcf1b58>, 0xb9a990);
}

DIFF_TEST(ServiceGetter_b9a940, 0xb9a940)
{
    CheckGetter(ctx, "b9a940", 0x10fc6bc, &CachedServiceGetter<ts2_rva_10fc6bc, 0x056b906e, 0x9af5e924>, 0xb9a940);
}

// 0x259c20: the getter of the service 0x4cf22ab5 (the cObject message code and the generic sim calls use it; lane 261126f).
DIFF_TEST(ServiceGetter_259c20, 0x259c20)
{
    CheckGetter(ctx, "259c20", 0x10cc8ec, &CachedServiceGetter<ts2_rva_10cc8ec, 0x4cf22ab5, 0x2cf22a9b>, 0x259c20);
}

// Lane 261201n: the persist resource manager's cached getter 0x20deb5 (its original fills the cell through 0x20db69).
DIFF_TEST(ServiceGetter_20deb5, 0x20deb5)
{
    CheckGetter(ctx, "20deb5", 0x10cc2d8, &GetCachedPersistResourceManager, 0x20deb5);
}

// Lane 261201n: 0x20db69, the uncached fetch into a holder (__thiscall on the holder; called here as __fastcall, the same
// registers). The holder starts null, holding a fake or holding a fill pattern; the service object is there or not; its
// slot 5 answers null, A or B. Compared: the returned pointer (the holder), what the holder holds, the calls (no release:
// the caller owns the reference).
DIFF_TEST(ServiceGetter_20db69, 0x20db69)
{
    SetupFakes();
    using Fetch = void **(__fastcall *)(void **);
    auto *const original = reinterpret_cast<Fetch>(ctx.image.At(0x20db69));
    Fetch ours = &QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>;
    void *holderIn[] = {nullptr, &gCached, reinterpret_cast<void *>(0x5e5e5e5e)};
    void *services[] = {nullptr, &gFramework};
    void *results[] = {nullptr, &gFromA, &gFromB};
    for (void *start : holderIn)
        for (void *service : services)
            for (void *result : results) {
                void *holder[2][2] = {}; // the holder and a guard word after it
                void **returned[2] = {};
                std::vector<Call> calls[2];
                for (int side = 0; side < 2; ++side) {
                    SetGlobals(ctx, kPersistResourceManagerCell, nullptr, service);
                    ResetRun(result);
                    holder[side][0] = start;
                    holder[side][1] = reinterpret_cast<void *>(0x6b6b6b6b);
                    returned[side] = (side == 0 ? original : ours)(&holder[side][0]);
                    calls[side] = gCalls;
                }
                ++ctx.cases;
                bool sameReturn = (returned[0] == &holder[0][0]) == (returned[1] == &holder[1][0]);
                if (!sameReturn || std::memcmp(holder[0], holder[1], sizeof(holder[0])) != 0 || !SameCalls(calls[0], calls[1]))
                    ctx.Fail("20db69 holder=%p service=%p result=%p: original returned %s, holds %p (%zu calls); ours returned %s, holds %p (%zu calls)",
                             start, service, result, returned[0] == &holder[0][0] ? "the holder" : "other", holder[0][0], calls[0].size(),
                             returned[1] == &holder[1][0] ? "the holder" : "other", holder[1][0], calls[1].size());
            }
    SetGlobals(ctx, kPersistResourceManagerCell, nullptr, nullptr);
}

// Lane 261126e: the common system getter 0xb38f60 (the holder released by 0x1cbd79 in the original, by ours here: both let
// C++ and SEH exceptions from Release through) on the same matrix, and the effects manager getter 0xb39000.
namespace {
void *OursCommonSystem()
{
    return GetCachedCommonSystem();
}

// The common system fakes: slot 2 Release (as above), slot 4 GetEffectsManager (no arguments: 0x145770 is `ret`), which
// records its receiver and answers gEffectsResult.
void *gEffectsResult = nullptr;
uint32_t __fastcall RecordGetEffects(void *self, void * /*edx*/)
{
    gCalls.push_back({4, self, 0, 0, gEffectsResult});
    return reinterpret_cast<uint32_t>(gEffectsResult);
}
void *gCommonVTable[8];
FakeObject gCommonA{}, gCommonB{}, gEffectsCached{}, gEffectsA{};

constexpr uint32_t kCommonCell = 0x10faf64, kEffectsCell = 0x10faf84;

unsigned long EscapedGet(void *(__cdecl *get)(), void **out)
{
    __try {
        *out = get();
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return GetExceptionCode();
    }
}

void *__cdecl OursEffectsManager() { return GetCachedEffectsManager(); }
} // namespace

DIFF_TEST(ServiceGetter_CommonSystem, 0xb38f60)
{
    SetupFakes();
    gCommonVTable[2] = reinterpret_cast<void *>(&RecordRelease);
    gCommonVTable[4] = reinterpret_cast<void *>(&RecordGetEffects);
    gFromA.vtable = gFromB.vtable = gCached.vtable = gCommonVTable; // the service hands out common systems
    CheckGetter(ctx, "b38f60", kCommonCell, &OursCommonSystem, 0xb38f60);
}

// The effects cell starts null or holding a fake; the common system cell holds fake A, B or null (then the framework is
// asked: a fake handing out B, or none). Common system slot 4 answers a fake or null (asked again the next time). Run
// once or twice. Without a common system both sides fault (an access violation; the code compared). Compared: the
// result, both cells, the calls (receivers, what slot 4 and slot 5 handed out, releases).
DIFF_TEST(ServiceGetter_EffectsManager, 0xb39000)
{
    SetupFakes();
    gCommonVTable[2] = reinterpret_cast<void *>(&RecordRelease);
    gCommonVTable[4] = reinterpret_cast<void *>(&RecordGetEffects);
    gCommonA.vtable = gCommonB.vtable = gCommonVTable;
    gEffectsCached.vtable = gEffectsA.vtable = gFakeVTable;
    auto *const original = reinterpret_cast<void *(__cdecl *)()>(ctx.image.At(0xb39000));
    void *effectsIn[] = {nullptr, &gEffectsCached};
    void *commonIn[] = {&gCommonA, nullptr};
    void *services[] = {&gFramework, nullptr};
    void *answers[] = {&gEffectsA, nullptr};
    for (void *effects : effectsIn)
        for (void *common : commonIn)
            for (void *service : services)
                for (void *answer : answers)
                    for (int runs = 1; runs <= 2; ++runs) {
                        void *results[2][2] = {};
                        unsigned long faults[2][2] = {};
                        void *cells[2][2] = {};
                        std::vector<Call> calls[2];
                        for (int side = 0; side < 2; ++side) {
                            SetGlobals(ctx, kEffectsCell, effects, service);
                            *ctx.image.At<void *>(kCommonCell) = common;
                            ResetRun(&gCommonB);
                            gEffectsResult = answer;
                            for (int k = 0; k < runs; ++k) {
                                results[side][k] = reinterpret_cast<void *>(0x5e5e5e5e);
                                faults[side][k] = EscapedGet(side == 0 ? original : &OursEffectsManager, &results[side][k]);
                                if (faults[side][k]) break;
                            }
                            cells[side][0] = *ctx.image.At<void *>(kEffectsCell);
                            cells[side][1] = *ctx.image.At<void *>(kCommonCell);
                            calls[side] = gCalls;
                        }
                        ++ctx.cases;
                        if (std::memcmp(results[0], results[1], sizeof(results[0])) != 0 ||
                            std::memcmp(faults[0], faults[1], sizeof(faults[0])) != 0 ||
                            std::memcmp(cells[0], cells[1], sizeof(cells[0])) != 0 || !SameCalls(calls[0], calls[1]))
                            ctx.Fail("effects=%p common=%p service=%p answer=%p runs=%d: original %p/%p fault %08lx cells %p %p (%zu "
                                     "calls); ours %p/%p fault %08lx cells %p %p (%zu calls)",
                                     effects, common, service, answer, runs, results[0][0], results[0][1], faults[0][0], cells[0][0],
                                     cells[0][1], calls[0].size(), results[1][0], results[1][1], faults[1][0], cells[1][0], cells[1][1],
                                     calls[1].size());
                    }
    SetGlobals(ctx, kEffectsCell, nullptr, nullptr);
    *ctx.image.At<void *>(kCommonCell) = nullptr;
}

// 0x2365be (__thiscall on a ScopedRef, ret 0): AcquireAudioMusicManager (service 0x4bb90be0, iid 0xabb90bdb).
// Tests holder start values (null, cached fake, fill pattern) x framework presence x slot-5 answers (null, A, B),
// verifying returned pointer, holder contents, untouched guard word, call log, and zero heap allocations.
DIFF_TEST(ServiceGetter_2365be, 0x2365be)
{
    SetupFakes();
    gCalls.reserve(16); // pre-reserve fake storage so AllocationCounter measures only the getter
    using Fetch = ScopedRef *(__fastcall *)(ScopedRef *);
    auto *const original = reinterpret_cast<Fetch>(ctx.image.At(0x2365be));
    Fetch ours = &AcquireAudioMusicManager;
    void *holderIn[] = {nullptr, &gCached, reinterpret_cast<void *>(0x5e5e5e5e)};
    void *services[] = {nullptr, &gFramework};
    void *results[] = {nullptr, &gFromA, &gFromB};
    for (void *start : holderIn)
        for (void *service : services)
            for (void *result : results) {
                ScopedRef holder[2][2] = {}; // holder + guard word
                ScopedRef *returned[2] = {};
                std::vector<Call> calls[2];
                for (int side = 0; side < 2; ++side) {
                    SetGlobals(ctx, kPersistResourceManagerCell, nullptr, service);
                    ResetRun(result);
                    holder[side][0].mObject = start;
                    holder[side][1].mObject = reinterpret_cast<void *>(0x6b6b6b6b);
                    difftest::AllocationCounter allocs;
                    returned[side] = (side == 0 ? original : ours)(&holder[side][0]);
                    if (allocs.Blocks() != 0)
                        ctx.Fail("2365be side=%d allocated %u blocks", side, allocs.Blocks());
                    calls[side] = gCalls;
                }
                ++ctx.cases;
                bool sameReturn = (returned[0] == &holder[0][0]) == (returned[1] == &holder[1][0]);
                if (!sameReturn || std::memcmp(holder[0], holder[1], sizeof(holder[0])) != 0 || !SameCalls(calls[0], calls[1]))
                    ctx.Fail("2365be holder=%p service=%p result=%p: original returned %s, holds %p (%zu calls); ours returned %s, holds %p (%zu calls)",
                             start, service, result, returned[0] == &holder[0][0] ? "the holder" : "other", holder[0][0].mObject, calls[0].size(),
                             returned[1] == &holder[1][0] ? "the holder" : "other", holder[1][0].mObject, calls[1].size());
            }
    SetGlobals(ctx, kPersistResourceManagerCell, nullptr, nullptr);
}
