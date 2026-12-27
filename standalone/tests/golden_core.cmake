# golden_core: regression tests of the engine's core classes on synthetic inputs (docs/post-vanilla.md, Phase 1). Needs
# neither the original executable nor any game file.
ts2_add_golden_test(golden_core
    standalone/tests/golden_core.cpp
    standalone/tests/core/text_tests.cpp
    standalone/tests/core/storage_tests.cpp
    standalone/tests/core/value_tests.cpp
    standalone/tests/core/lua_tests.cpp
    standalone/tests/core/simantics_tests.cpp
    standalone/tests/core/game_files_tests.cpp)
