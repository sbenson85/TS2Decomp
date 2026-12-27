// Differential tests of the first use of the four camera event registries: the game's one-off functions that fill them.
//
//   0xb45510  the generic camera's holder           (ours: the first use in its RegistryFor)
//   0xb455d0  the smooth Sims 1 camera's holder     (ours: the first use in its RegistryFor)
//   0xcbf730  the mouse camera's RegisterEvents
//   0xcc1070  the Maya camera's RegisterEvents
//
// The game's run for real from the state the program starts in: the flags, guards and maps zero, the compiler's
// once-only code (0x824d4f / 0x824cfe) and the exit handler registered with a stand-in for atexit. Only the plain
// behaviour type's registry, which the generic camera's copies, is planted. Ours start from ResetRegistryForTest.
// Compared: every registry the call fills, in full (key, id, name by content, the four words). A second call must change
// nothing: one record is altered and one removed first, and both must stay so. Half of the Maya camera's runs come after
// the mouse camera's first use.
//
// The game also keeps a heap object that nothing but its own constructor uses (the holder); ours has none.
//
// The registries once built, with random calls, are in tests/sg_camera_registry.cpp, sg_camera_sims1_registry.cpp,
// sg_camera_mouse_registry.cpp and sg_camera_maya_registry.cpp.
#include "code_patch.h"
#include "difftest.h"
#include "fuzz_helpers.h"
#include "gz_registry_fx.h"
#include "test_helpers.h"

#include "gz/cGZEventReflector.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cTSCameraMayaController.h"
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

// A registry's statics in the game: the map and its guard, the once flag, the holder and its guard.
struct Statics {
    uint32_t map, mapGuard, once, holder, holderGuard;
};
constexpr Statics kGeneric{0x10fb3a0, 0x10fb3a8, 0x10fb3bc, 0x10fb3c0, 0x10fb3c4};
constexpr Statics kSims1{0x10fb3ac, 0x10fb3b4, 0x10fb3c8, 0x10fb3cc, 0x10fb3d0};
constexpr Statics kMouse{0x11077c8, 0x11077d0, 0x11077d4, 0x11077d8, 0x11077dc};
constexpr Statics kMaya{0x11077f0, 0x11077f8, 0x11077fc, 0x1107800, 0x1107804};
constexpr const Statics *kAll[] = {&kGeneric, &kSims1, &kMouse, &kMaya};
constexpr uint32_t kBaseMap = 0x10c94f4;

struct Registry {
    uint32_t firstUse; // the game's function
    const Statics &statics;
    void (*ours)(); // our first use, or our second
    cEventAttributeMap *(*oursMap)();
};

// Every registry's statics as they are before the program has used one, and put back after; the plain behaviour type's
// map planted with three records, and a stand-in for its registry function.
class Unused {
public:
    explicit Unused(difftest::Context &ctx) : atexit_(ctx)
    {
        for (const Statics *s : kAll) {
            Clear(s->map, 8);
            Clear(s->mapGuard, 4);
            Clear(s->once, 1);
            Clear(s->holder, 4);
            Clear(s->holderGuard, 4);
        }
        Clear(kBaseMap, 8);
        base_ = ::new (GameAddress<void>(kBaseMap)) cEventAttributeMap;
        for (uint32_t i = 0; i < 3; ++i) (*base_)[0x20 + i] = {0x20 + i, "base", i, 0x100 + i, 0x200 + i, 0x300 + i};
        // Under a mouse event's id: the camera's own record replaces it.
        (*base_)[0x5c17e3eb] = {0x77, "base zoom", 9, 9, 9, 9};
    }
    ~Unused()
    {
        for (const Statics *s : kAll) {
            if (*GameAddress<uint32_t>(s->map)) GameAddress<cEventAttributeMap>(s->map)->~cEventAttributeMap();
            ::operator delete(*GameAddress<void *>(s->holder));
        }
        base_->~cEventAttributeMap();
        for (auto it = saved_.rbegin(); it != saved_.rend(); ++it)
            std::memcpy(GameAddress<void>(it->rva), it->bytes, it->size);
    }

private:
    static void *__cdecl New(size_t size) { return ::operator new(size); }
    void Clear(uint32_t rva, unsigned size)
    {
        Saved s{rva, size, {}};
        std::memcpy(s.bytes, GameAddress<void>(rva), size);
        saved_.push_back(s);
        std::memset(GameAddress<void>(rva), 0, size);
    }
    struct Saved {
        uint32_t rva;
        unsigned size;
        uint8_t bytes[8];
    };
    std::vector<Saved> saved_;
    cEventAttributeMap *base_;
    testhelp::AtexitRedirect atexit_;
    shape::CodePatch new_{0x824632, reinterpret_cast<const void *>(&New)};
    shape::StandIn baseRegistry_{0x1485f0, &cAbstractBehaviorType::RegistryFor, &pdfx::StandRegistry<kBaseMap>};
};

std::string Text(const cEventAttributeMap *map)
{
    std::string out;
    for (const auto &[key, a] : *map) {
        char line[200];
        std::snprintf(line, sizeof line, "%08x:%08x:%s:%u:%x:%u:%u; ", key, a.mId, a.mName ? a.mName : "<null>", a.mCount,
                      a.mTypeId, a.mKind, a.mDataSize);
        out += line;
    }
    return out;
}

// One side: the first use, then a second after one record was altered and the next removed.
std::vector<std::string> Run(difftest::Context &ctx, const Registry &registry, bool original, uint32_t seed)
{
    Unused unused(ctx);
    using GenericTraits = cTSCameraGenericControllerBehaviorTraits;
    const auto use = [&] {
        if (original) ctx.Original<void(__cdecl *)()>(registry.firstUse)();
        else registry.ours();
    };
    const auto map = [&](const Statics &statics, cEventAttributeMap *(*ours)()) {
        return original ? GameAddress<cEventAttributeMap>(statics.map) : ours();
    };
    if (!original) {
        cTSCameraMayaControllerRegistry::ResetRegistryForTest(); // the mouse's and the generic's too
        cTSCameraSmoothSims1ControllerRegistry::ResetRegistryForTest();
    }

    std::vector<std::string> out;
    std::mt19937 rng(seed);
    if (&registry.statics == &kMaya && seed % 2) {
        // A mouse camera was here first, and its registry no longer as it was: Maya's use puts the events back in it, then
        // copies it.
        if (original) ctx.Original<void(__cdecl *)()>(0xcbf730)();
        else cTSCameraMouseControllerRegistry::RegisterEvents();
        for (auto &[key, attribute] : *map(kMouse, &cTSCameraMouseControllerRegistry::Registry)) attribute.mDataSize = rng() % 100;
    }
    use();
    cEventAttributeMap *const filled = map(registry.statics, registry.oursMap);
    out.push_back(Text(filled));
    if (&registry.statics == &kMaya) out.push_back(Text(map(kMouse, &cTSCameraMouseControllerRegistry::Registry)));
    out.push_back(Text(map(kGeneric, &GenericTraits::Registry)));

    auto altered = std::next(filled->begin(), rng() % (filled->size() - 1));
    altered->second.mDataSize ^= 1 + rng() % 0xffff;
    filled->erase(std::next(altered));
    use();
    out.push_back(Text(filled));

    if (original && !*GameAddress<uint32_t>(registry.statics.holder)) ctx.Fail("the game's first use did not run");
    if (!original) {
        cTSCameraMayaControllerRegistry::ResetRegistryForTest();
        cTSCameraSmoothSims1ControllerRegistry::ResetRegistryForTest();
    }
    return out;
}

void Compare(difftest::Context &ctx, const Registry &registry)
{
    for (const uint32_t seed : fuzz::Seeds(40)) {
        const std::vector<std::string> original = Run(ctx, registry, true, seed);
        const std::vector<std::string> ours = Run(ctx, registry, false, seed);
        ++ctx.cases;
        for (size_t i = 0; i < original.size(); ++i)
            if (original[i] != ours[i])
                return ctx.Fail("seed %u, text %u:\n  original %.900s\n  ours     %.900s", seed, unsigned(i),
                                original[i].c_str(), ours[i].c_str());
    }
}

} // namespace

DIFF_TEST(sg_camera_generic_first_use, 0xb45510)
{
    using R = cTSCameraGenericControllerBehaviorTraits;
    Compare(ctx, {0xb45510, kGeneric, [] { R::Registry(); }, &R::Registry});
}

DIFF_TEST(sg_camera_sims1_first_use, 0xb455d0)
{
    using R = cTSCameraSmoothSims1ControllerRegistry;
    Compare(ctx, {0xb455d0, kSims1, [] { R::Registry(); }, &R::Registry});
}

DIFF_TEST(sg_camera_mouse_first_use, 0xcbf730)
{
    using R = cTSCameraMouseControllerRegistry;
    Compare(ctx, {0xcbf730, kMouse, &R::RegisterEvents, &R::Registry});
}

DIFF_TEST(sg_camera_maya_first_use, 0xcc1070)
{
    using R = cTSCameraMayaControllerRegistry;
    Compare(ctx, {0xcc1070, kMaya, &R::RegisterEvents, &R::Registry});
}
