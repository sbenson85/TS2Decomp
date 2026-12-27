// golden_audio: binary-independent regression tests of the audio classes (docs/post-vanilla.md, Phase 1). Built from our
// sources with no game image (CMakeLists.txt, ts2_add_golden_test); takes no arguments and needs no game files. Every
// input is made here. Exit code 0 when every case passed.
#include "audio/harness.h"
#include "audio/hit.h"
#include "audio/math.h"
#include "audio/mp3.h"
#include "audio/speex.h"

// The cached sound renderer (rz/ServiceGetters.h): an image static that none of standalone/owned_statics.cpp's programs
// reaches, so it is defined here.
TS2_OWNED_STATIC(void *, 10f51b4){};

int main()
{
    golden::speex::RunAll();
    golden::mp3::RunAll();
    golden::hit::RunAll();
    golden::math::RunAll();
    std::printf("golden_audio: %d passed, %d failed\n", golden::gPassed, golden::gFailed);
    return golden::gFailed ? 1 : 0;
}
