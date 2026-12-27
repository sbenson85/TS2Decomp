# golden_simantics: regression tests of the SimAntics primitives, the interpreter's recording and tracing, and the
# language that describes trees, on synthetic inputs (docs/post-vanilla.md, Phase 1). Needs neither the original
# executable nor any game file.
ts2_add_golden_test(golden_simantics
    standalone/tests/golden_simantics.cpp
    standalone/tests/simantics/expression_tests.cpp
    standalone/tests/simantics/value_tests.cpp
    standalone/tests/simantics/geometry_tests.cpp
    standalone/tests/simantics/set_to_next_tests.cpp
    standalone/tests/simantics/relation_tests.cpp
    standalone/tests/simantics/control_tests.cpp
    standalone/tests/simantics/replay_tests.cpp
    standalone/tests/simantics/trace_tests.cpp
    standalone/tests/simantics/edith_tests.cpp
    standalone/tests/simantics/edith_operand_tests.cpp)
