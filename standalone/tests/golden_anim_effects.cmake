# golden_anim_effects: regression tests of animation resources, channel blending, animation clocks, event tracks and the
# particle effects (curves, descriptions, parser, emitters, simulation) on synthetic inputs
# (standalone/tests/golden_anim_effects.cpp). Needs neither the original executable nor any game file.
ts2_add_golden_test(golden_anim_effects
    standalone/tests/golden_anim_effects.cpp
    standalone/tests/anim_effects/anim_tests.cpp
    standalone/tests/anim_effects/blend_tests.cpp
    standalone/tests/anim_effects/timer_event_tests.cpp
    standalone/tests/anim_effects/effect_tests.cpp
    standalone/tests/anim_effects/particle_tests.cpp
    GRAPHICS)
