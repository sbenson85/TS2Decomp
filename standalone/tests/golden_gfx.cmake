# golden_gfx: regression tests of the engine's graphics maths, lighting, software pixels and command parsers on synthetic
# inputs (docs/post-vanilla.md, Phase 1). Needs neither the original executable nor any game file, and makes no Direct3D
# device and no window.
ts2_add_golden_test(golden_gfx
    standalone/tests/golden_gfx.cpp
    standalone/tests/gfx/support.cpp
    standalone/tests/gfx/math_tests.cpp
    standalone/tests/gfx/lighting_tests.cpp
    standalone/tests/gfx/pixel_tests.cpp
    standalone/tests/gfx/canvas_tests.cpp
    standalone/tests/gfx/parser_tests.cpp)
