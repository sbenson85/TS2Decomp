# golden_sim: regression tests of the simulation's model on synthetic inputs (docs/post-vanilla.md, Phase 1): behavior
# trees run over many ticks, and the neighbourhood's families, lots, inventories and tables. Needs neither the original
# executable nor any game file.
ts2_add_golden_test(golden_sim
    standalone/tests/golden_sim.cpp
    standalone/tests/sim/execution_tests.cpp
    standalone/tests/sim/tree_tests.cpp
    standalone/tests/sim/family_tests.cpp
    standalone/tests/sim/inventory_tests.cpp
    standalone/tests/sim/lot_tests.cpp
    standalone/tests/sim/person_tests.cpp)
