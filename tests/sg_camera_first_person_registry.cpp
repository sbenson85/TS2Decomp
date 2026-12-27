// Differential test of the first-person camera's event registry (lane 261124i; cTSCameraSmoothFirstPersonControllerRegistry::
// RegistryFor 0xb4f2a0, in src/sg/cTSCameraSmoothFirstPersonController.cpp).
//
// The original's first-use build cannot run in the harness (the holder 0xb4dc20 and the map's function-local static call
// the CRT's thread-safe init, operator new and atexit), so the original side starts from the state the holder leaves: its
// once byte 0x10fb428 and guard 0x10fb430 marked done, the base events stored (0x1464f0, run for real), the map 0x10fb418 a
// copy of the base registry as it then stands (its guard 0x10fb420 marked done), then the fifteen first-person records
// stored through 0xb4f2a0 itself, in the holder's order (records: ours, fpcamevents / s1camevents / camevents; names
// compared by content). Ours starts from nothing (ResetRegistryForTest) and builds it all through its first-use path. Both
// sides see the same planted base registry (0x1485f0 stood in by a map planted at its static 0x10c94f4, holding three
// records of its own, so a copy of the wrong registry shows), and a planted generic registry (0xb49da0 stood in, three
// other records) that must not appear in the copy. The template's GetEventCount 0xb4f1d0 / GetEventAttribute 0xb4e6c0 over
// this registry are tests/ts_behavior_copies.cpp's.
// Compared after every call: the returned map's identity (stable) and every record of the first-person and base registries
// (key, id, name by content, the four words).
#include "code_patch.h"
#include "difftest.h"
#include "gz_registry_fx.h"

#include "gz/cGZEventReflector.h"
#include "sg/cTSCameraSmoothFirstPersonController.h"
#include "sg/cTSCameraSmoothSims1Controller.h"

#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

using namespace nGZEvent;

namespace {

constexpr uint32_t kMap = 0x10fb418, kMapGuard = 0x10fb420, kOnce = 0x10fb428, kHolder = 0x10fb42c, kHolderGuard = 0x10fb430;
constexpr uint32_t kGenericMap = 0x10fb3a0, kGenericMapGuard = 0x10fb3a8;
constexpr uint32_t kBaseMap = 0x10c94f4, kBaseMapGuard = 0x10c94fc, kBaseOnce = 0x10c9510, kBaseHolderGuard = 0x10c9518;

const cEventAttribute *const kHolderRecords[] = {
    &fpcamevents::kMouseEvent,
    &fpcamevents::kKeyEvent,
    &fpcamevents::kCanvasEvent,
    &s1camevents::kAxis1,
    &s1camevents::kAxis2,
    &s1camevents::kAxis7,
    &s1camevents::kStartTransMovement,
    &s1camevents::kContinueTransMovement,
    &s1camevents::kStartRotMovement,
    &s1camevents::kContinueRotMovement,
    &s1camevents::kEndRotMovement,
    &s1camevents::kSavePosition,
    &s1camevents::kRestorePosition,
    &s1camevents::kRestorePositionWithoutInterpolation,
    &camevents::kViewerUpdated,
};

char gNames[8][12];
char gPlanted[6][12];

struct Saved {
    uint32_t rva;
    unsigned size;
    uint8_t bytes[24];
};

class Scope {
public:
    Scope()
    {
        save(kMap, 8);
        save(kMapGuard, 4);
        save(kOnce, 1);
        save(kHolder, 4);
        save(kHolderGuard, 4);
        save(kGenericMap, 8);
        save(kGenericMapGuard, 4);
        save(kBaseMap, 8);
        save(kBaseMapGuard, 4);
        save(kBaseOnce, 1);
        save(kBaseHolderGuard, 4);
        base_ = ::new (GameAddress<void>(kBaseMap)) cEventAttributeMap;
        *GameAddress<int32_t>(kBaseMapGuard) = INT_MIN;
        *GameAddress<uint8_t>(kBaseOnce) = 1;
        *GameAddress<int32_t>(kBaseHolderGuard) = INT_MIN;
        generic_ = ::new (GameAddress<void>(kGenericMap)) cEventAttributeMap;
        *GameAddress<int32_t>(kGenericMapGuard) = INT_MIN;
        for (unsigned i = 0; i < 3; ++i) {
            std::snprintf(gPlanted[i], sizeof gPlanted[i], "base%u", i);
            (*base_)[0x30 + i] = {0x30 + i, gPlanted[i], i, 0x110u + i, 0x210u + i, 0x310u + i};
            std::snprintf(gPlanted[3 + i], sizeof gPlanted[3 + i], "gen%u", i);
            (*generic_)[0x20 + i] = {0x20 + i, gPlanted[3 + i], i, 0x100u + i, 0x200u + i, 0x300u + i};
        }
    }
    // The original side: the state the holder leaves (see the file comment).
    void PlantOriginalRegistry(difftest::Context &ctx)
    {
        *GameAddress<uint8_t>(kOnce) = 1;
        *GameAddress<int32_t>(kHolderGuard) = INT_MIN;
        uint8_t scratch[0x20];
        std::memset(scratch, 0xab, sizeof scratch);
        ctx.Original<void *(__fastcall *)(void *, void *)>(0x1464f0)(scratch, nullptr);
        mine_ = ::new (GameAddress<void>(kMap)) cEventAttributeMap(*GameAddress<cEventAttributeMap>(kBaseMap));
        *GameAddress<int32_t>(kMapGuard) = INT_MIN;
        using Fn = cEventAttributeMap *(__cdecl *)(uint32_t, const cEventAttribute *);
        for (const cEventAttribute *record : kHolderRecords) ctx.Original<Fn>(0xb4f2a0)(record->mId, record);
    }
    ~Scope()
    {
        if (mine_) mine_->~cEventAttributeMap();
        generic_->~cEventAttributeMap();
        base_->~cEventAttributeMap();
        for (auto it = saved_.rbegin(); it != saved_.rend(); ++it) std::memcpy(GameAddress<void>(it->rva), it->bytes, it->size);
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;

private:
    void save(uint32_t rva, unsigned size)
    {
        Saved s{rva, size, {}};
        std::memcpy(s.bytes, GameAddress<void>(rva), size);
        saved_.push_back(s);
    }
    cEventAttributeMap *base_ = nullptr, *generic_ = nullptr, *mine_ = nullptr;
    std::vector<Saved> saved_;
};

std::string Record(uint32_t key, const cEventAttribute &a)
{
    char line[200];
    std::snprintf(line, sizeof line, "%08x:%08x:%s:%u:%x:%u:%u;", key, a.mId, a.mName ? a.mName : "<null>", a.mCount,
                  a.mTypeId, a.mKind, a.mDataSize);
    return line;
}

std::string Snapshot(const cEventAttributeMap *map)
{
    std::string out;
    for (const auto &[key, a] : *map) out += Record(key, a);
    return out;
}

std::string All(const cEventAttributeMap *map)
{
    return Snapshot(map) + " | base " + Snapshot(GameAddress<cEventAttributeMap>(kBaseMap)) + " | generic " +
           Snapshot(GameAddress<cEventAttributeMap>(kGenericMap));
}

using Fn = cEventAttributeMap *(__cdecl *)(uint32_t, const cEventAttribute *);

std::vector<std::string> Run(difftest::Context &ctx, uint32_t seed, bool ours, bool &stable)
{
    std::mt19937 rng(seed * 1103515245u + 12345u);
    Scope scope;
    shape::StandIn baseStand{0x1485f0, &cAbstractBehaviorType::RegistryFor, &pdfx::StandRegistry<kBaseMap>};
    shape::StandIn genericStand{0xb49da0, &cTSCameraGenericControllerBehaviorTraits::RegistryFor,
                                &pdfx::StandRegistry<kGenericMap>};
    if (ours) {
        cTSCameraSmoothFirstPersonControllerRegistry::ResetRegistryForTest();
        cTSCameraSmoothFirstPersonControllerRegistry::Registry(); // its first-use build, to the state planted on the other side
    } else
        scope.PlantOriginalRegistry(ctx);
    for (unsigned i = 0; i < 8; ++i) std::snprintf(gNames[i], sizeof gNames[i], "n%u_%u", seed % 100, i);
    std::vector<std::string> out;
    const uint32_t ids[] = {0,
                            0,
                            0x20,
                            0x30,
                            0x31,
                            fpcamevents::kMouseEvent.mId,
                            fpcamevents::kCanvasEvent.mId,
                            s1camevents::kAxis1.mId,
                            s1camevents::kRestorePositionWithoutInterpolation.mId,
                            camevents::kViewerUpdated.mId,
                            0x5b51e806, // ConnectionChanged (a base event)
                            0x1234,
                            0xfffffff0u,
                            rng(),
                            rng()};
    cEventAttributeMap *first = nullptr;
    stable = true;
    const unsigned calls = 1 + rng() % 8;
    for (unsigned c = 0; c < calls; ++c) {
        const uint32_t id = ids[rng() % (sizeof ids / sizeof ids[0])];
        cEventAttribute attribute{rng() % 5 == 0 ? id : rng(), gNames[rng() % 8], rng() % 4, rng(), rng() % 3, rng() % 16};
        cEventAttributeMap *map = ours ? cTSCameraSmoothFirstPersonControllerRegistry::RegistryFor(id, &attribute)
                                       : ctx.Original<Fn>(0xb4f2a0)(id, &attribute);
        if (!first) first = map;
        stable = stable && map == first && (ours || map == GameAddress<cEventAttributeMap>(kMap));
        out.push_back(All(map));
    }
    if (ours) cTSCameraSmoothFirstPersonControllerRegistry::ResetRegistryForTest(); // (its copy holds names from this run)
    return out;
}

} // namespace

DIFF_TEST(sg_camera_first_person_registry, 0xb4f2a0)
{
    for (uint32_t seed = 1; seed <= 600; ++seed) {
        bool stableOriginal = false, stableOurs = false;
        const std::vector<std::string> original = Run(ctx, seed, false, stableOriginal);
        const std::vector<std::string> ours = Run(ctx, seed, true, stableOurs);
        ++ctx.cases;
        if (!stableOriginal || !stableOurs || original.size() != ours.size()) {
            ctx.Fail("seed %u: the returned map moved (original %d, ours %d) or the call counts differ (%zu / %zu)", seed,
                     stableOriginal, stableOurs, original.size(), ours.size());
            return;
        }
        for (size_t i = 0; i < original.size(); ++i)
            if (original[i] != ours[i]) {
                size_t at = 0;
                while (at < original[i].size() && at < ours[i].size() && original[i][at] == ours[i][at]) ++at;
                const size_t from = at > 60 ? at - 60 : 0;
                ctx.Fail("seed %u call %zu differs at %zu of %zu / %zu:\n  original ...%.200s\n  ours     ...%.200s", seed, i,
                         at, original[i].size(), ours[i].size(), original[i].c_str() + from, ours[i].c_str() + from);
                return;
            }
    }
}
