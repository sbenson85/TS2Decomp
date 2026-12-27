// hood_load: loads a saved neighbourhood from its package with our sources only, and asks it what the game asks:
// its information, terrain, lots, families, people and their relationships, weather, and the flora, props and roads.
//
//   hood_load <newest product folder> <neighbourhood folder> [--answers]
//
// e.g. hood_load local/game/Base local/game/Base/TSData/Res/UserData/Neighborhoods/N001. It prints one summary line (a
// count and a hash of the answers per section, and one of them all), and every answer with --answers. The same driver
// (hood_load_world.h, hood_load_summary.h) runs on the game's own classes in tests/hood_load_acceptance.cpp.
//
// Built from our sources with no game image: CMakeLists.txt's gate (tools/noimage.py --check) keeps the exe only when no
// live code reaches an image address.

#include "hood_load_summary.h"

#include "game/import_slots.h"
#include "game/owned.h"
#include "gz/cRZCursor.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZRandom.h"

#include <cfloat>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// The statics the linked classes keep in the game's data section.
TS2_OWNED_STATIC(void *, 10f51c8){};                                 // the language service, as the string sets keep it
TS2_OWNED_STATIC(uint32_t, 10cadd8)[0x11]{};                         // the event system's connection manager ...
TS2_OWNED_STATIC(int, 10cae1c){};                                    // ... and whether it is built
TS2_OWNED_STATIC(ifaces::cIGZGraphicSystem *, 10f51a4){};            // the graphic system
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x54>, 105f82c){};       // cGZBuffer's pool
TS2_OWNED_STATIC(void *, d9a204) = reinterpret_cast<void *>(::GetFileAttributesA);
TS2_OWNED_STATIC(void *, 10faf74){};                                 // services the neighbourhood classes keep once found
TS2_OWNED_STATIC(void *, 10faf78){};
TS2_OWNED_STATIC(void *, 10cc290){};

namespace {
constexpr uint32_t kClockSeed = 0x12345678;

bool MakeClass(uint32_t classId, uint32_t iid, void **out)
{
    return GetCOMDirector()->GetClassObject(classId, iid, out);
}

uint32_t FixedClockSeed(int, uint32_t) { return kClockSeed; }

int Run(const std::string &game, const std::string &folder, bool printAnswers)
{
    hoodload::HoodWorld hood(game, folder, &MakeClass);
    const lotworld::FrameworkGlobals globals(hood.GetFramework());
    gRZRandomClockSeedOverride = &FixedClockSeed;
    lotworld::RegisterClasses(hoodload::SharedClasses());
    lotworld::RegisterClasses(hoodload::HoodClasses());
    if (!hood.Start() || !hood.Load()) {
        std::fprintf(stderr, "hood_load: %s\n", hood.Error());
        return 1;
    }
    {
        const std::vector<hoodload::Answer> answers = hoodload::HoodSuite(hood).Run();
        if (printAnswers)
            for (const hoodload::Answer &answer : answers) std::puts(answer.Line().c_str());
        std::printf("%s: summary %s\n", hood.Prefix().c_str(), hoodload::SummaryLine(answers).c_str());
    }
    if (hood.Shutdown()) return 0;
    std::fprintf(stderr, "hood_load: a service did not stop\n");
    return 1;
}
} // namespace

int main(int argc, char **argv)
{
    const bool answers = argc == 4 && std::strcmp(argv[3], "--answers") == 0;
    if (argc != 3 && !answers) {
        std::fprintf(stderr, "usage: hood_load <newest product folder> <neighbourhood folder> [--answers]\n");
        return 2;
    }
#ifdef __SANITIZE_ADDRESS__
    // With AddressSanitizer, cl ends cTSNHoodTerrain::GetInterpolatedHeight on the x87 stack, which rounds once where the
    // normal build's SSE code (and the game's) rounds after every step: some heights differ in the last bit. 24-bit
    // precision makes x87 round each step too. The normal build keeps its own arithmetic.
    _controlfp(_PC_24, _MCW_PC);
#endif
    return Run(argv[1], argv[2], answers);
}
