# golden_audio_mixer: regression tests of EA's iSND software mixer and the MadCow movie codecs on synthetic inputs
# (docs/post-vanilla.md, Phase 1). Needs neither the original executable nor any game file or sound device.
ts2_add_golden_test(golden_audio_mixer
    standalone/tests/golden_audio_mixer.cpp
    standalone/tests/audio_mixer/decoder_tests.cpp
    standalone/tests/audio_mixer/dsp_tests.cpp
    standalone/tests/audio_mixer/library_tests.cpp
    standalone/tests/audio_mixer/mix_tests.cpp
    standalone/tests/audio_mixer/madcow_tests.cpp)
