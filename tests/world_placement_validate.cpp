// Differential test for ObjectPlacement::Validate 0x7e8c60 (lane 261211k): it asks the object for the tracker interface
// 0x5a6216f6; an object that answers goes to the multi-tile validator 0x7e84b0 (given the tracker), any other to the
// single-tile one 0x7e8d10 (given the object); the tracker is released afterwards. Both validators (ours since lane
// 261214za) are stood in on both sides (shape::StandIn), each logging its arguments and answering from a hash.
// The answer of QueryInterface is read from al alone (0x7e8cc1 test al, al), so the fake's slot 0 leaves junk above al.
// The object is a worldfx fake whose slot 0 answers (with junk above al) or not, and slot 2 of the tracker counts the release.
#include "difftest.h"
#include "code_patch.h"
#include "worldfx.h"

#include "world/ObjectPlacement.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

using worldfx::Fake;
using worldfx::gLog;

namespace {

Fake gObject, gTracker;
bool gAnswers;
uint32_t gJunk, gAnswer;

uint32_t ObjQi(Fake *, const uint32_t *a)
{
    gLog.push_back(a[0]);
    if (gAnswers) *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = uint32_t(reinterpret_cast<uintptr_t>(&gTracker));
    return (gAnswers ? 1u : 0u) | gJunk;
}
uint32_t Release(Fake *self, const uint32_t *)
{
    gLog.insert(gLog.end(), {self->id, 2u});
    return 0;
}

uint32_t Stand(uint32_t rva, const void *first, const float *position, const int32_t *facing, float size, float size2,
               uint32_t word, uint32_t flags)
{
    uint32_t bits[2];
    std::memcpy(&bits[0], &size, 4);
    std::memcpy(&bits[1], &size2, 4);
    gLog.insert(gLog.end(), {rva, uint32_t(reinterpret_cast<uintptr_t>(first)), uint32_t(facing[0]), bits[0], bits[1], word, flags});
    for (int i = 0; i < 3; ++i) {
        uint32_t w;
        std::memcpy(&w, &position[i], 4);
        gLog.push_back(w);
    }
    return gAnswer;
}
uint8_t __cdecl StandMulti(const void *tracker, const float *position, const int32_t *facing, float size, float size2,
                           uint32_t word, uint32_t flags)
{
    return uint8_t(Stand(0x7e84b0, tracker, position, facing, size, size2, word, flags));
}
uint8_t __cdecl StandSingle(const void *object, const float *position, const int32_t *facing, float size, float size2,
                            uint32_t word, uint32_t flags)
{
    return uint8_t(Stand(0x7e8d10, object, position, facing, size, size2, word, flags));
}

} // namespace

DIFF_TEST(WorldObjectPlacement_Validate, 0x7e8c60)
{
    shape::StandIn multi{0x7e84b0u, &ObjectPlacement::ValidateMultiTile, &StandMulti};
    shape::StandIn single{0x7e8d10u, &ObjectPlacement::ValidateSingle, &StandSingle};
    gObject.Reset(900);
    gTracker.Reset(901);
    gObject.Set(0, 2, 0, &ObjQi);
    gTracker.Set(2, 0, 0, &Release);
    worldfx::gLogging = false;
    using Fn = bool(__cdecl *)(ifaces::cTSObject *, const float *, const int32_t *, float, float, uint32_t, uint32_t);
    const Fn orig = ctx.Original<Fn>(0x7e8c60);
    auto *subject = reinterpret_cast<ifaces::cTSObject *>(&gObject);
    std::mt19937 g(3);
    for (int i = 0; i < 2000; ++i) {
        gAnswers = g() & 1;
        gJunk = g() % 3 == 0 ? 0xffffff00u : (g() % 3 == 0 ? 0x5a5a5a00u : 0u);
        gAnswer = g() & 1; // the validators answer a bool; 0x7e8c60 returns their al as it is
        const float position[3] = {float(g() % 100) * 0.5f, float(g() % 100) * 0.5f, float(g() % 4)};
        const int32_t facing = int32_t(g() % 8);
        const float size = float(g() % 5) * 0.25f, size2 = float(g() % 3) * 0.5f;
        const uint32_t word = g() % 3 ? 0u : g(), flags = g() % 3 ? 0u : g();
        gLog.clear();
        const uint32_t a = orig(subject, position, &facing, size, size2, word, flags) & 0xff;
        const std::vector<uint32_t> la = gLog;
        gLog.clear();
        // Ours takes the word as a SnapState *; Validate hands it to the stood-in validators, which only log it.
        const uint32_t b = ObjectPlacement::Validate(subject, position, &facing, size, size2, word,
                                                       reinterpret_cast<ObjectPlacement::SnapState *>(uintptr_t(flags))) & 0xff;
        ++ctx.cases;
        if (a != b || la != gLog) ctx.Fail("Validate case %d: result %u / %u, log %zu / %zu words", i, a, b, la.size(), gLog.size());
    }
    worldfx::gLogging = true;
}
