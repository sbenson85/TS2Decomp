// Differential test of the camera controllers' event registry (lane 261123h; cTSCameraGenericControllerBehaviorTraits::
// RegistryFor 0xb49da0 and the holder's step cTSCameraGenericControllerAdapters::RegisterEvents 0xb45960, in
// src/sg/cTSCameraGenericController.cpp).
//
// The original's first-use build (the holder 0xb45510) has its own test, sg_camera_registry_first_use.cpp. Here records are
// planted in the base registry before it, so the original side starts from the state the holder's guard leaves just before
// it runs 0xb45960: the base events stored (0x1464f0, run for real), the map 0x10fb3a0 a copy of the base registry as it
// then stands, its guard 0x10fb3a8 and the holder's (once byte 0x10fb3bc, guard 0x10fb3c4) marked done. Then each side
// runs its 0xb45960 (the original's for real, on a 0xe-byte holder as 0xb45510 allocates), which stores the base events
// and the twelve camera events, and random registry calls. Ours starts from nothing (ResetRegistryForTest). Both sides see
// the same planted base registry (the base template 0x1485f0 stood in, as tests/sg_geometry_node_registry.cpp does).
// Compared after every call: the returned map's identity and every record of the camera and base registries (key, id,
// name by content, the four words).
#include "code_patch.h"
#include "difftest.h"
#include "gz_registry_fx.h"

#include "gz/cGZEventReflector.h"
#include "sg/cTSCameraGenericController.h"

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

using Traits = cTSCameraGenericControllerBehaviorTraits;

constexpr uint32_t kBaseMap = 0x10c94f4, kBaseMapGuard = 0x10c94fc, kBaseOnce = 0x10c9510, kBaseHolderGuard = 0x10c9518;
constexpr uint32_t kMap = 0x10fb3a0, kMapGuard = 0x10fb3a8, kOnce = 0x10fb3bc, kHolder = 0x10fb3c0, kHolderGuard = 0x10fb3c4;

char gNames[8][12];

struct Saved {
    uint32_t rva;
    unsigned size;
    uint8_t bytes[8];
};

class Scope {
public:
    Scope()
    {
        save(kBaseMap, 8);
        save(kBaseMapGuard, 4);
        save(kBaseOnce, 1);
        save(kBaseHolderGuard, 4);
        save(kMap, 8);
        save(kMapGuard, 4);
        save(kOnce, 1);
        save(kHolder, 4);
        save(kHolderGuard, 4);
        base_ = ::new (GameAddress<void>(kBaseMap)) cEventAttributeMap;
        *GameAddress<int32_t>(kBaseMapGuard) = INT_MIN;
        *GameAddress<uint8_t>(kBaseOnce) = 1;
        *GameAddress<int32_t>(kBaseHolderGuard) = INT_MIN;
        for (unsigned i = 0; i < 3; ++i) {
            std::snprintf(gNames[i], sizeof gNames[i], "base%u", i);
            (*base_)[0x10 + i] = {0x10 + i, gNames[i], i, 0x100u + i, 0x200u + i, 0x300u + i};
        }
    }
    // The original side: the state the holder leaves before it runs 0xb45960 (see the file comment).
    void PlantOriginalRegistry(difftest::Context &ctx)
    {
        ctx.Original<void(__cdecl *)()>(0x1464f0)();
        mine_ = ::new (GameAddress<void>(kMap)) cEventAttributeMap(*GameAddress<cEventAttributeMap>(kBaseMap));
        *GameAddress<int32_t>(kMapGuard) = INT_MIN;
        *GameAddress<uint8_t>(kOnce) = 1;
        *GameAddress<int32_t>(kHolderGuard) = INT_MIN;
    }
    ~Scope()
    {
        if (mine_) mine_->~cEventAttributeMap();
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
    cEventAttributeMap *base_ = nullptr, *mine_ = nullptr;
    std::vector<Saved> saved_;
};

std::string Snapshot(const cEventAttributeMap *map)
{
    std::string out;
    char line[200];
    for (const auto &[key, a] : *map) {
        std::snprintf(line, sizeof line, "%08x:%08x:%s:%u:%x:%u:%u;", key, a.mId, a.mName ? a.mName : "<null>", a.mCount,
                      a.mTypeId, a.mKind, a.mDataSize);
        out += line;
    }
    return out;
}

std::string All(const cEventAttributeMap *map) { return Snapshot(map) + " | base " + Snapshot(GameAddress<cEventAttributeMap>(kBaseMap)); }

using Fn = cEventAttributeMap *(__cdecl *)(uint32_t, const cEventAttribute *);
using RegisterFn = void *(__fastcall *)(void *, void *);

std::vector<std::string> Run(difftest::Context &ctx, uint32_t seed, bool ours, bool &stable)
{
    std::mt19937 rng(seed * 1103515245u + 12345u);
    Scope scope;
    shape::StandIn baseStand{0x1485f0, &cAbstractBehaviorType::RegistryFor, &pdfx::StandRegistry<kBaseMap>};
    if (ours)
        Traits::ResetRegistryForTest();
    else
        scope.PlantOriginalRegistry(ctx);
    for (unsigned i = 0; i < 8; ++i) std::snprintf(gNames[i], sizeof gNames[i], "n%u_%u", seed % 100, i);
    std::vector<std::string> out;
    // The holder's step (0xb45960, thiscall on the holder's 0xe bytes, which it leaves alone).
    uint8_t holder[0x10];
    std::memset(holder, 0xab, sizeof holder);
    const RegisterFn reg = ours ? &cTSCameraGenericControllerAdapters::RegisterEvents : ctx.Original<RegisterFn>(0xb45960);
    const bool self = reg(holder, nullptr) == holder;
    bool untouched = true;
    for (uint8_t b : holder) untouched = untouched && b == 0xab;
    out.push_back(std::string(self ? "self" : "other") + (untouched ? " untouched" : " written"));
    const uint32_t ids[] = {0,          0,          0x10,       0x11,       camevents::kZoomIn.mId, camevents::kViewerUpdated.mId,
                            camevents::kOrient.mId, 0xb0ab7a33, 0x1234,     0x77,       0xfffffff0u, rng(), rng()};
    cEventAttributeMap *first = nullptr;
    stable = true;
    const unsigned calls = 1 + rng() % 6;
    for (unsigned c = 0; c < calls; ++c) {
        const uint32_t id = ids[rng() % (sizeof ids / sizeof ids[0])];
        cEventAttribute attribute{rng() % 5 == 0 ? id : rng(), gNames[rng() % 8], rng() % 4, rng(), rng() % 3, rng() % 16};
        cEventAttributeMap *map = ours ? Traits::RegistryFor(id, &attribute) : ctx.Original<Fn>(0xb49da0)(id, &attribute);
        if (!first) first = map;
        stable = stable && map == first;
        out.push_back(All(map));
    }
    if (ours) Traits::ResetRegistryForTest(); // (its copy holds names from this run)
    return out;
}

} // namespace

DIFF_TEST(sg_camera_registry, 0xb49da0)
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
                ctx.Fail("seed %u call %zu:\n  original %s\n  ours     %s", seed, i, original[i].c_str(), ours[i].c_str());
                return;
            }
    }
}
