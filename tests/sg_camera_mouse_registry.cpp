// Differential test of the mouse camera's event registry (lane 261127d; cTSCameraMouseControllerRegistry::RegistryFor
// 0xcc0660 and the behaviour face's GetEventCount 0xcc0570 and GetEventAttribute 0xcbfe40, in
// src/sg/cTSCameraMouseController.cpp).
//
// The original's first-use build (0xcbf730) has its own test, sg_camera_registry_first_use.cpp. Here it runs over a
// planted generic registry instead, so the original side starts from the state the holder leaves:
// its once byte 0x11077d4 and guard 0x11077dc marked done, the generic controller's events stored (0xb45960, run for real),
// the map 0x11077c8 a copy of the generic registry as it then stands (its guard 0x11077d0 marked done), then the seven
// mouse records stored through 0xcc0660 itself, in the holder's order, from the image's own records (so ours are compared
// with the image's content; names by content). Ours starts from nothing (ResetRegistryForTest) and builds it all through
// its first-use path (RegisterEvents, 0xcbf730's body) before the program. Both sides see the same planted generic registry
// (0xb49da0 stood in by a map planted at its static 0x10fb3a0, gz_registry_fx.h) and the same planted missing record
// 0x1087bc0. Compared after every call: the returned map's identity (stable), every record of the mouse and generic
// registries (key, id, name by content, the four words), the count and the attribute answered.
#include "code_patch.h"
#include "difftest.h"
#include "gz_registry_fx.h"

#include "gz/cGZEventReflector.h"
#include "sg/cTSCameraMouseController.h"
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

constexpr uint32_t kMap = 0x11077c8, kMapGuard = 0x11077d0, kOnce = 0x11077d4, kHolder = 0x11077d8, kHolderGuard = 0x11077dc;
constexpr uint32_t kGenericMap = 0x10fb3a0, kGenericMapGuard = 0x10fb3a8, kGenericOnce = 0x10fb3bc,
                   kGenericHolder = 0x10fb3c0, kGenericHolderGuard = 0x10fb3c4;
constexpr uint32_t kMissing = 0x1087bc0;
// The base events' registry and holder (as tests/sg_camera_registry.cpp plants them): marked done and empty on both sides,
// the base template 0x1485f0 stood in, so 0xb45960's base step stores nothing on either side.
constexpr uint32_t kBaseMap = 0x10c94f4, kBaseMapGuard = 0x10c94fc, kBaseOnce = 0x10c9510, kBaseHolderGuard = 0x10c9518;

// The holder's seven calls: the id it passes and the image's record it copies.
struct ImageRecord {
    uint32_t id, rva;
};
constexpr ImageRecord kHolderRecords[] = {
    {0x9c17e418, 0x1087d54}, {0xbc17e41c, 0x1087d6c}, {0x5c17e3eb, 0x1087d9c}, {0x1c17e40e, 0x1087db4},
    {0xbc17e412, 0x1087dcc}, {0x9c17e415, 0x1087de4}, {0x1b637482, 0x1087fac},
};

char gNames[8][12];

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
        save(kGenericOnce, 1);
        save(kGenericHolder, 4);
        save(kGenericHolderGuard, 4);
        save(kMissing, 24);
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
            std::snprintf(gNames[i], sizeof gNames[i], "gen%u", i);
            (*generic_)[0x20 + i] = {0x20 + i, gNames[i], i, 0x100u + i, 0x200u + i, 0x300u + i};
        }
        // A planted generic record under one of the mouse ids: the mouse record replaces it on both sides.
        (*generic_)[kHolderRecords[2].id] = {0x77, "genmouse", 9, 9, 9, 9};
        for (uint32_t i = 0; i < 6; ++i) GameAddress<uint32_t>(kMissing)[i] = 0x5ec0de10 + i;
        GameAddress<const char *>(kMissing)[1] = "missing"; // (the name word: compared by content)
    }
    // The original side: the state the holder leaves (see the file comment).
    void PlantOriginalRegistry(difftest::Context &ctx)
    {
        *GameAddress<uint8_t>(kOnce) = 1;
        *GameAddress<int32_t>(kHolderGuard) = INT_MIN;
        uint8_t scratch[0x20];
        std::memset(scratch, 0xab, sizeof scratch);
        ctx.Original<void *(__fastcall *)(void *, void *)>(0xb45960)(scratch, nullptr);
        mine_ = ::new (GameAddress<void>(kMap)) cEventAttributeMap(*GameAddress<cEventAttributeMap>(kGenericMap));
        *GameAddress<int32_t>(kMapGuard) = INT_MIN;
        using Fn = cEventAttributeMap *(__cdecl *)(uint32_t, const cEventAttribute *);
        for (const ImageRecord &record : kHolderRecords) {
            cEventAttribute copy = *GameAddress<cEventAttribute>(record.rva);
            // The holder copies the MouseEvent record with its last word an immediate 4 (the image's cell holds 8).
            if (record.rva == 0x1087fac) copy.mDataSize = 4;
            ctx.Original<Fn>(0xcc0660)(record.id, &copy);
        }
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
    return Snapshot(map) + " | generic " + Snapshot(GameAddress<cEventAttributeMap>(kGenericMap));
}

using Fn = cEventAttributeMap *(__cdecl *)(uint32_t, const cEventAttribute *);
using CountFn = uint32_t(__fastcall *)(void *, void *);
using AttributeFn = cEventAttribute *(__fastcall *)(void *, void *, cEventAttribute *, uint32_t);

std::vector<std::string> Run(difftest::Context &ctx, uint32_t seed, bool ours, bool &stable)
{
    using R = cTSCameraMouseControllerRegistry;
    using A = cTSCameraMouseControllerAdapters;
    std::mt19937 rng(seed * 1103515245u + 12345u);
    Scope scope;
    shape::StandIn baseStand{0x1485f0, &cAbstractBehaviorType::RegistryFor, &pdfx::StandRegistry<kBaseMap>};
    shape::StandIn genericStand{0xb49da0, &cTSCameraGenericControllerBehaviorTraits::RegistryFor,
                                &pdfx::StandRegistry<kGenericMap>};
    if (ours) {
        R::ResetRegistryForTest();
        R::Registry(); // its first-use build, to the state planted on the other side
    } else
        scope.PlantOriginalRegistry(ctx);
    for (unsigned i = 0; i < 8; ++i) std::snprintf(gNames[i], sizeof gNames[i], "n%u_%u", seed % 100, i);
    std::vector<std::string> out;
    out.push_back("built " + All(GameAddress<cEventAttributeMap>(kGenericMap)) +
                  (ours ? Snapshot(R::Registry()) : Snapshot(GameAddress<cEventAttributeMap>(kMap))));
    const uint32_t ids[] = {0,
                            0,
                            0x20,
                            0x21,
                            0x22,
                            0x23,
                            kHolderRecords[0].id,
                            kHolderRecords[2].id,
                            kHolderRecords[6].id,
                            camevents::kZoomIn.mId,
                            camevents::kViewerUpdated.mId,
                            0x1234,
                            0x77,
                            0xfffffff0u,
                            rng(),
                            rng()};
    cEventAttributeMap *first = nullptr;
    stable = true;
    uint8_t face[0x10]; // the behaviour face's object (unread)
    std::memset(face, 0xcd, sizeof face);
    const unsigned calls = 1 + rng() % 8;
    for (unsigned c = 0; c < calls; ++c) {
        const uint32_t id = ids[rng() % (sizeof ids / sizeof ids[0])];
        switch (rng() % 4) {
        case 0: { // the count
            const uint32_t n = ours ? A::GetEventCount(face, nullptr) : ctx.Original<CountFn>(0xcc0570)(face, nullptr);
            char line[32];
            std::snprintf(line, sizeof line, "count %u", n);
            out.push_back(line);
            break;
        }
        case 1: { // the attribute, the missing record for an unknown id
            cEventAttribute attribute{0xc0c0c0c0u, nullptr, 0xc0c0c0c0u, 0xc0c0c0c0u, 0xc0c0c0c0u, 0xc0c0c0c0u};
            cEventAttribute *r = ours ? A::GetEventAttribute(face, nullptr, &attribute, id)
                                      : ctx.Original<AttributeFn>(0xcbfe40)(face, nullptr, &attribute, id);
            out.push_back(std::string(r == &attribute ? "attribute " : "attribute elsewhere ") + Record(id, attribute));
            break;
        }
        default: {
            cEventAttribute attribute{rng() % 5 == 0 ? id : rng(), gNames[rng() % 8], rng() % 4, rng(), rng() % 3, rng() % 16};
            cEventAttributeMap *map = ours ? R::RegistryFor(id, &attribute) : ctx.Original<Fn>(0xcc0660)(id, &attribute);
            if (!first) first = map;
            stable = stable && map == first;
            out.push_back(All(map));
            break;
        }
        }
    }
    if (ours) R::ResetRegistryForTest(); // (its copy holds names from this run)
    return out;
}

} // namespace

DIFF_TEST(sg_camera_mouse_registry, 0xcc0660)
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
