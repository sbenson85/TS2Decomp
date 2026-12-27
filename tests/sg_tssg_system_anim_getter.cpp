// Differential tests for the animation system's cached getter (src/sg/cTSSGSystemLifecycle.cpp): 0x20dc47
// AcquireAnimSystemRef (the holder's acquire) and 0x20dd94 GetCachedAnimSystem (cache 0x10cc2c4).
//
// The service object (cell 0x10c9378) and the animation systems are small fakes logging every slot call (slot, receiver,
// arguments, out pointer); the release (slot 2) logs the cache cell's word as it finds it, so the store-before-release
// order is compared. Both sides start from the same cells and holder words.
#include "difftest.h"

#include "game/game.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/cTSSGSystem.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace {

constexpr uint32_t kServiceCell = 0x10c9378;
constexpr uint32_t kAnimCell = 0x10cc2c4;

struct Logged {
    uint32_t slot;
    const void *self;
    uint32_t a, b;
    const void *out;
};
std::vector<Logged> gCalls;
void *gAnswer; // what the service's slot 5 writes through its out pointer
void *gVtService[8], *gVtAnim[8];
struct Fake {
    void **vtable;
    uint32_t tag;
};
Fake gService{gVtService, 1}, gAnim{gVtAnim, 2}, gOtherAnim{gVtAnim, 3};

uint32_t __fastcall ServiceQuery(void *self, void *, uint32_t a, uint32_t b, void **out)
{
    gCalls.push_back({5, self, a, b, out});
    *out = gAnswer;
    return 0x55;
}
uint32_t __fastcall AnimRelease(void *self, void *)
{
    gCalls.push_back({2, self, uint32_t(uintptr_t(*GameAddress<void *>(kAnimCell))), 0, nullptr});
    return 0x22;
}

void Setup()
{
    std::memset(gVtService, 0, sizeof(gVtService));
    std::memset(gVtAnim, 0, sizeof(gVtAnim));
    gVtService[5] = reinterpret_cast<void *>(&ServiceQuery);
    gVtAnim[2] = reinterpret_cast<void *>(&AnimRelease);
}

struct Cells {
    void *service, *anim;
};
void Put(const Cells &c)
{
    *GameAddress<void *>(kServiceCell) = c.service;
    *GameAddress<void *>(kAnimCell) = c.anim;
}
Cells Get() { return {*GameAddress<void *>(kServiceCell), *GameAddress<void *>(kAnimCell)}; }
bool Same(const Cells &a, const Cells &b) { return a.service == b.service && a.anim == b.anim; }
bool Same(const std::vector<Logged> &a, const std::vector<Logged> &b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].slot != b[i].slot || a[i].self != b[i].self || a[i].a != b[i].a || a[i].b != b[i].b) return false;
    return true;
}

struct Saved {
    Cells cells = Get();
    ~Saved() { Put(cells); }
};

void *const kNull = nullptr;

} // namespace

DIFF_TEST(sg_tssg_acquire_anim_system_ref, 0x20dc47)
{
    Setup();
    Saved saved;
    auto orig = ctx.Original<ScopedRef *(__thiscall *)(ScopedRef *)>(0x20dc47);
    for (void *service : {kNull, static_cast<void *>(&gService)})
        for (void *answer : {kNull, static_cast<void *>(&gAnim)})
            for (void *prior : {kNull, static_cast<void *>(&gOtherAnim)}) {
                ScopedRef holder[2] = {{prior}, {prior}};
                ScopedRef *result[2];
                std::vector<Logged> calls[2];
                Cells after[2];
                for (int side = 0; side < 2; ++side) {
                    Put({service, &gOtherAnim});
                    gCalls.clear();
                    gAnswer = answer;
                    result[side] = side ? nTSSG::AcquireAnimSystemRef(&holder[1]) : orig(&holder[0]);
                    calls[side] = gCalls;
                    after[side] = Get();
                }
                ++ctx.cases;
                // the out pointer is the holder's own word on each side
                bool outOk = true;
                for (int side = 0; side < 2; ++side)
                    for (const Logged &c : calls[side]) outOk = outOk && c.out == &holder[side];
                if (result[0] != &holder[0] || result[1] != &holder[1] || holder[0].mObject != holder[1].mObject ||
                    !Same(calls[0], calls[1]) || !Same(after[0], after[1]) || !outOk)
                    ctx.Fail("AcquireAnimSystemRef service=%p answer=%p prior=%p: original %p (%zu calls), ours %p (%zu calls)",
                             service, answer, prior, holder[0].mObject, calls[0].size(), holder[1].mObject, calls[1].size());
            }
    // The holder is the service cell itself: the holder is cleared before the service is read, so the read finds null
    // and nothing is asked. A read before the clear would ask the service and leave its answer in the cell.
    for (void *answer : {kNull, static_cast<void *>(&gAnim)}) {
        ScopedRef *const cell = GameAddress<ScopedRef>(kServiceCell);
        ScopedRef *result[2];
        std::vector<Logged> calls[2];
        void *after[2];
        for (int side = 0; side < 2; ++side) {
            Put({&gService, nullptr});
            gCalls.clear();
            gAnswer = answer;
            result[side] = side ? nTSSG::AcquireAnimSystemRef(cell) : orig(cell);
            calls[side] = gCalls;
            after[side] = cell->mObject;
        }
        ++ctx.cases;
        if (result[0] != cell || result[1] != cell || after[0] != after[1] || !Same(calls[0], calls[1]))
            ctx.Fail("AcquireAnimSystemRef holder = the service cell, answer=%p: original %p (%zu calls), ours %p (%zu calls)",
                     answer, after[0], calls[0].size(), after[1], calls[1].size());
    }
}

DIFF_TEST(sg_tssg_get_cached_anim_system, 0x20dd94)
{
    Setup();
    Saved saved;
    auto orig = ctx.Original<void *(__cdecl *)()>(0x20dd94);
    for (void *cached : {kNull, static_cast<void *>(&gOtherAnim)})
        for (void *service : {kNull, static_cast<void *>(&gService)})
            for (void *answer : {kNull, static_cast<void *>(&gAnim)}) {
                void *result[2];
                std::vector<Logged> calls[2];
                Cells after[2];
                for (int side = 0; side < 2; ++side) {
                    Put({service, cached});
                    gCalls.clear();
                    gAnswer = answer;
                    result[side] = side ? nTSSG::GetCachedAnimSystem() : orig();
                    calls[side] = gCalls;
                    after[side] = Get();
                }
                ++ctx.cases;
                if (result[0] != result[1] || !Same(after[0], after[1]) || !Same(calls[0], calls[1]))
                    ctx.Fail("GetCachedAnimSystem cached=%p service=%p answer=%p: original %p (%zu calls), ours %p (%zu calls)",
                             cached, service, answer, result[0], calls[0].size(), result[1], calls[1].size());
            }
}
