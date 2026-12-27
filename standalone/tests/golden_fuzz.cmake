# golden_fuzz: how the engine's parsers, decoders and serializers take malformed, truncated and corrupted input and failing
# streams (docs/post-vanilla.md, Tier C). Needs neither the original executable nor any game file. The services that some
# classes ask for are golden_ui's runtime.
ts2_add_golden_test(golden_fuzz
    standalone/tests/golden_fuzz.cpp
    standalone/tests/fuzz/compression_tests.cpp
    standalone/tests/fuzz/package_tests.cpp
    standalone/tests/fuzz/text_tests.cpp
    standalone/tests/fuzz/script_tests.cpp
    standalone/tests/fuzz/media_tests.cpp
    standalone/tests/fuzz/format_tests.cpp
    standalone/tests/ui/runtime.cpp)
