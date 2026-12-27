// Differential tests of the Maya camera's event registry (lane 261127g; cTSCameraMayaControllerRegistry::RegistryFor
// 0xcc1e00, the holder's constructor 0xcc1160, and the behaviour face's GetEventCount 0xcc1d70 and GetEventAttribute
// 0xcc1740, in src/sg/cTSCameraMayaController.cpp).
//
// sg_camera_maya_registry: as tests/sg_camera_mouse_registry.cpp; the original's first-use build (0xcc1070) has its own
// test, sg_camera_registry_first_use.cpp, and here the original side starts from the state it leaves: the
// mouse registry planted as the mouse test plants it (the generic events stored by 0xb45960 run for real, the seven
// mouse records stored through 0xcc0660), then the Maya flag 0x11077fc and holder guard 0x1107804 marked done, the map
// 0x11077f0 a copy of the mouse map as it then stands (its guard 0x11077f8 marked done), and Reset stored through 0xcc1e00
// itself from a copy of the image's record 0x108840c, as 0xcc1070 does. Ours starts from nothing (ResetRegistryForTest)
// and builds it all through its first-use path. Compared after every call: the returned map's identity (stable), every
// record of the Maya, mouse and generic registries (key, id, name by content, the four words), the count and the attribute
// answered (the missing record 0x10881a0 planted).
//
// sg_camera_maya_holder: 0xcc1160 against our A::HolderConstruct with the generic events' step (0xb45960) and the mouse
// registry (0xcc0660) stood in on both sides, noting each call: the id, the record's content (name by content) and the
// order. Also the answer (the holder) and the holder's bytes (untouched). Not compared: the `this` 0xb45960 is given (the
// original's holder; ours passes none, as the mouse camera's RegisterEvents does): 0xb45960 answers it unread.
#include "code_patch.h"
#include "difftest.h"
#include "gz_registry_fx.h"

#include "gz/cGZEventReflector.h"
#include "sg/cTSCameraMayaController.h"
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

constexpr uint32_t kMayaMap = 0x11077f0, kMayaMapGuard = 0x11077f8, kMayaOnce = 0x11077fc, kMayaHolder = 0x1107800,
                   kMayaHolderGuard = 0x1107804;
constexpr uint32_t kMayaMissing = 0x10881a0, kResetRecord = 0x108840c;
constexpr uint32_t kMap = 0x11077c8, kMapGuard = 0x11077d0, kOnce = 0x11077d4, kHolder = 0x11077d8, kHolderGuard = 0x11077dc;
constexpr uint32_t kGenericMap = 0x10fb3a0, kGenericMapGuard = 0x10fb3a8, kGenericOnce = 0x10fb3bc,
                   kGenericHolder = 0x10fb3c0, kGenericHolderGuard = 0x10fb3c4;
constexpr uint32_t kMissing = 0x1087bc0;
constexpr uint32_t kBaseMap = 0x10c94f4, kBaseMapGuard = 0x10c94fc, kBaseOnce = 0x10c9510, kBaseHolderGuard = 0x10c9518;

struct ImageRecord {
    uint32_t id, rva;
};
// The mouse holder's seven calls (tests/sg_camera_mouse_registry.cpp).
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
        save(kMayaMap, 8);
        save(kMayaMapGuard, 4);
        save(kMayaOnce, 1);
        save(kMayaHolder, 4);
        save(kMayaHolderGuard, 4);
        save(kMayaMissing, 24);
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
        // Planted generic records under a mouse id and the Reset id: the later records replace them on both sides.
        (*generic_)[kHolderRecords[2].id] = {0x77, "genmouse", 9, 9, 9, 9};
        (*generic_)[cTSCameraMayaControllerRegistry::kResetId] = {0x78, "genreset", 8, 8, 8, 8};
        for (uint32_t i = 0; i < 6; ++i) GameAddress<uint32_t>(kMissing)[i] = 0x5ec0de10 + i;
        GameAddress<const char *>(kMissing)[1] = "missing";
        for (uint32_t i = 0; i < 6; ++i) GameAddress<uint32_t>(kMayaMissing)[i] = 0x5ec0de40 + i;
        GameAddress<const char *>(kMayaMissing)[1] = "mayamissing";
    }
    // The original side: the state 0xcc1070 leaves (see the file comment).
    void PlantOriginalRegistry(difftest::Context &ctx)
    {
        *GameAddress<uint8_t>(kOnce) = 1;
        *GameAddress<int32_t>(kHolderGuard) = INT_MIN;
        uint8_t scratch[0x20];
        std::memset(scratch, 0xab, sizeof scratch);
        ctx.Original<void *(__fastcall *)(void *, void *)>(0xb45960)(scratch, nullptr);
        mouse_ = ::new (GameAddress<void>(kMap)) cEventAttributeMap(*GameAddress<cEventAttributeMap>(kGenericMap));
        *GameAddress<int32_t>(kMapGuard) = INT_MIN;
        using Fn = cEventAttributeMap *(__cdecl *)(uint32_t, const cEventAttribute *);
        for (const ImageRecord &record : kHolderRecords) {
            cEventAttribute copy = *GameAddress<cEventAttribute>(record.rva);
            if (record.rva == 0x1087fac) copy.mDataSize = 4;
            ctx.Original<Fn>(0xcc0660)(record.id, &copy);
        }
        // Maya's: 0xcc1070's flag and holder done (the holder re-stores the mouse records: already there), the map.
        *GameAddress<uint8_t>(kMayaOnce) = 1;
        *GameAddress<int32_t>(kMayaHolderGuard) = INT_MIN;
        maya_ = ::new (GameAddress<void>(kMayaMap)) cEventAttributeMap(*mouse_);
        *GameAddress<int32_t>(kMayaMapGuard) = INT_MIN;
        cEventAttribute reset = *GameAddress<cEventAttribute>(kResetRecord);
        ctx.Original<Fn>(0xcc1e00)(cTSCameraMayaControllerRegistry::kResetId, &reset);
    }
    ~Scope()
    {
        if (maya_) maya_->~cEventAttributeMap();
        if (mouse_) mouse_->~cEventAttributeMap();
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
    cEventAttributeMap *base_ = nullptr, *generic_ = nullptr, *mouse_ = nullptr, *maya_ = nullptr;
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

std::string All(const cEventAttributeMap *maya, const cEventAttributeMap *mouse)
{
    return Snapshot(maya) + " | mouse " + Snapshot(mouse) + " | generic " +
           Snapshot(GameAddress<cEventAttributeMap>(kGenericMap));
}

using Fn = cEventAttributeMap *(__cdecl *)(uint32_t, const cEventAttribute *);
using CountFn = uint32_t(__fastcall *)(void *, void *);
using AttributeFn = cEventAttribute *(__fastcall *)(void *, void *, cEventAttribute *, uint32_t);

std::vector<std::string> Run(difftest::Context &ctx, uint32_t seed, bool ours, bool &stable)
{
    using R = cTSCameraMayaControllerRegistry;
    using A = cTSCameraMayaControllerAdapters;
    std::mt19937 rng(seed * 2654435761u + 977u);
    Scope scope;
    shape::StandIn baseStand{0x1485f0, &cAbstractBehaviorType::RegistryFor, &pdfx::StandRegistry<kBaseMap>};
    shape::StandIn genericStand{0xb49da0, &cTSCameraGenericControllerBehaviorTraits::RegistryFor,
                                &pdfx::StandRegistry<kGenericMap>};
    if (ours) {
        R::ResetRegistryForTest();
        R::Registry();
    } else
        scope.PlantOriginalRegistry(ctx);
    const cEventAttributeMap *mouse =
        ours ? cTSCameraMouseControllerRegistry::Registry() : GameAddress<cEventAttributeMap>(kMap);
    for (unsigned i = 0; i < 8; ++i) std::snprintf(gNames[i], sizeof gNames[i], "m%u_%u", seed % 100, i);
    std::vector<std::string> out;
    out.push_back("built " + All(ours ? R::Registry() : GameAddress<cEventAttributeMap>(kMayaMap), mouse));
    const uint32_t ids[] = {0,
                            0,
                            0x20,
                            0x22,
                            R::kResetId,
                            R::kResetId,
                            kHolderRecords[0].id,
                            kHolderRecords[2].id,
                            kHolderRecords[6].id,
                            camevents::kZoomIn.mId,
                            camevents::kViewerUpdated.mId,
                            0x1234,
                            0x78,
                            0xfffffff0u,
                            rng(),
                            rng()};
    cEventAttributeMap *first = nullptr;
    stable = true;
    uint8_t face[0x10];
    std::memset(face, 0xcd, sizeof face);
    const unsigned calls = 1 + rng() % 8;
    for (unsigned c = 0; c < calls; ++c) {
        const uint32_t id = ids[rng() % (sizeof ids / sizeof ids[0])];
        switch (rng() % 4) {
        case 0: {
            const uint32_t n = ours ? A::GetEventCount(face, nullptr) : ctx.Original<CountFn>(0xcc1d70)(face, nullptr);
            char line[32];
            std::snprintf(line, sizeof line, "count %u", n);
            out.push_back(line);
            break;
        }
        case 1: {
            cEventAttribute attribute{0xc0c0c0c0u, nullptr, 0xc0c0c0c0u, 0xc0c0c0c0u, 0xc0c0c0c0u, 0xc0c0c0c0u};
            cEventAttribute *r = ours ? A::GetEventAttribute(face, nullptr, &attribute, id)
                                      : ctx.Original<AttributeFn>(0xcc1740)(face, nullptr, &attribute, id);
            out.push_back(std::string(r == &attribute ? "attribute " : "attribute elsewhere ") + Record(id, attribute));
            break;
        }
        default: {
            cEventAttribute attribute{rng() % 5 == 0 ? id : rng(), gNames[rng() % 8], rng() % 4, rng(), rng() % 3, rng() % 16};
            cEventAttributeMap *map = ours ? R::RegistryFor(id, &attribute) : ctx.Original<Fn>(0xcc1e00)(id, &attribute);
            if (!first) first = map;
            stable = stable && map == first;
            out.push_back(All(map, mouse));
            break;
        }
        }
    }
    if (ours) R::ResetRegistryForTest();
    return out;
}

bool Compare(difftest::Context &ctx, uint32_t seed, const std::vector<std::string> &original,
             const std::vector<std::string> &ours)
{
    if (original.size() != ours.size()) {
        ctx.Fail("seed %u: the line counts differ (%zu / %zu)", seed, original.size(), ours.size());
        return false;
    }
    for (size_t i = 0; i < original.size(); ++i)
        if (original[i] != ours[i]) {
            size_t at = 0;
            while (at < original[i].size() && at < ours[i].size() && original[i][at] == ours[i][at]) ++at;
            const size_t from = at > 60 ? at - 60 : 0;
            ctx.Fail("seed %u line %zu differs at %zu of %zu / %zu:\n  original ...%.200s\n  ours     ...%.200s", seed, i, at,
                     original[i].size(), ours[i].size(), original[i].c_str() + from, ours[i].c_str() + from);
            return false;
        }
    return true;
}

// ---- the holder ----

std::vector<std::string> *gNoted = nullptr;
uint8_t gStandMap[64]; // the stood-in registry's answer (unread by the holder)

void *__fastcall StandGenericEvents(void *self, void *)
{
    gNoted->push_back("generic events");
    return self;
}

cEventAttributeMap *__cdecl StandMouseRegistryFor(uint32_t id, const cEventAttribute *a)
{
    gNoted->push_back("mouse " + Record(id, *a));
    return reinterpret_cast<cEventAttributeMap *>(gStandMap);
}

std::vector<std::string> RunHolder(difftest::Context &ctx, uint32_t seed, bool ours)
{
    std::vector<std::string> out;
    gNoted = &out;
    shape::StandIn generic{0xb45960, &cTSCameraGenericControllerAdapters::RegisterEvents, &StandGenericEvents};
    shape::StandIn mouse{0xcc0660, &cTSCameraMouseControllerRegistry::RegistryFor, &StandMouseRegistryFor};
    std::mt19937 rng(seed);
    uint8_t holder[0x20];
    for (uint8_t &b : holder) b = static_cast<uint8_t>(rng());
    uint8_t before[sizeof holder];
    std::memcpy(before, holder, sizeof holder);
    void *const answer = ours ? cTSCameraMayaControllerAdapters::HolderConstruct(holder, nullptr)
                              : ctx.Original<void *(__fastcall *)(void *, void *)>(0xcc1160)(holder, nullptr);
    out.push_back(answer == holder ? "answer holder" : "answer other");
    out.push_back(std::memcmp(before, holder, sizeof holder) == 0 ? "holder untouched" : "holder written");
    gNoted = nullptr;
    return out;
}

} // namespace

DIFF_TEST(sg_camera_maya_registry, 0xcc1e00)
{
    for (uint32_t seed = 1; seed <= 600; ++seed) {
        bool stableOriginal = false, stableOurs = false;
        const std::vector<std::string> original = Run(ctx, seed, false, stableOriginal);
        const std::vector<std::string> ours = Run(ctx, seed, true, stableOurs);
        ++ctx.cases;
        if (!stableOriginal || !stableOurs) {
            ctx.Fail("seed %u: the returned map moved (original %d, ours %d)", seed, stableOriginal, stableOurs);
            return;
        }
        if (!Compare(ctx, seed, original, ours)) return;
    }
}

DIFF_TEST(sg_camera_maya_holder, 0xcc1160)
{
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        const std::vector<std::string> original = RunHolder(ctx, seed, false);
        const std::vector<std::string> ours = RunHolder(ctx, seed, true);
        ++ctx.cases;
        if (!Compare(ctx, seed, original, ours)) return;
    }
}
