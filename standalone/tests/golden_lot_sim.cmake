# golden_lot_sim: regression tests of the deeper gameplay simulation on synthetic inputs (docs/post-vanilla.md, Phase 1):
# motives and autonomy scoring, interactions, wants, fears and memories, weather and seasons, businesses, inventory
# tokens and attraction, with save records read back and the simulation continued. Needs neither the original executable
# nor any game file.
ts2_add_golden_test(golden_lot_sim
    standalone/tests/golden_lot_sim.cpp
    standalone/tests/lot_sim/autonomy_tests.cpp
    standalone/tests/lot_sim/interaction_tests.cpp
    standalone/tests/lot_sim/wants_tests.cpp
    standalone/tests/lot_sim/weather_tests.cpp
    standalone/tests/lot_sim/business_tests.cpp
    standalone/tests/lot_sim/social_tests.cpp)
