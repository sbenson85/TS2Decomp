// golden_audio_mixer: binary-independent regression tests of EA's iSND software mixer (audio/EaSoundMixer*) and of the
// MadCow movie codecs and player (gz/MadCowCodec, gz/cGZMadCowPlayer). docs/post-vanilla.md, Phase 1. Every input is made
// here; it needs no game files, no sound device and no game image. Takes no arguments. Exit code 0 when every case passed.
#include "audio_mixer/harness.h"

#include "game/owned.h"

#include <exception>

namespace ifaces {
class cIGZGraphicSystem;
}

// The cached graphics system (gz/cRZCursor.size.cpp): the movie player asks it for the screen's colour type, and the
// player's case puts a stand-in here.
TS2_OWNED_STATIC(ifaces::cIGZGraphicSystem *, 10f51a4){};

int main()
{
    using namespace golden;
    size_t passed = 0, failed = 0, checks = 0;
    for (const auto &cases : {DecoderCases(), DspCases(), LibraryCases(), MixCases(), MadCowCases()}) {
        for (const Case &testCase : cases) {
            Test test;
            try {
                testCase.run(test);
            } catch (const std::exception &error) {
                ++test.failures;
                std::printf("    threw: %s\n", error.what());
            } catch (...) {
                ++test.failures;
                std::printf("    threw something that is no std::exception\n");
            }
            if (test.checks == 0) {
                ++test.failures;
                std::printf("    made no check\n");
            }
            std::printf("[%s] %s (%zu checks)\n", test.failures ? "FAIL" : "PASS", testCase.name, test.checks);
            std::fflush(stdout);
            test.failures ? ++failed : ++passed;
            checks += test.checks;
        }
    }
    std::printf("golden_audio_mixer: %zu passed, %zu failed (%zu checks)\n", passed, failed, checks);
    return failed ? 1 : 0;
}
