# golden_fuzz_rcol: malformed, truncated and corrupted scene graph resources, images, serial records, packages and
# compiled Lua chunks, and failing streams (docs/post-vanilla.md, Tier C): what golden_fuzz leaves open. Needs neither
# the original executable nor any game file.
# GRAPHICS: the material and texture classes reach the graphics library's statics; no device is made.
ts2_add_golden_test(golden_fuzz_rcol
    standalone/tests/golden_fuzz_rcol.cpp
    standalone/tests/fuzz_rcol/resource_tests.cpp
    standalone/tests/fuzz_rcol/image_tests.cpp
    standalone/tests/fuzz_rcol/stream_tests.cpp
    standalone/tests/fuzz_rcol/package_tests.cpp
    standalone/tests/fuzz_rcol/lua_tests.cpp
    GRAPHICS)
# The suites' shared headers name each other from this folder.
target_include_directories(golden_fuzz_rcol PRIVATE standalone/tests)
