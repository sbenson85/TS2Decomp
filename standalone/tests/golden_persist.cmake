# golden_persist: regression tests of what the engine keeps in files and reads from text, on synthetic inputs
# (docs/post-vanilla.md, Phase 1): packages through their whole life, directories of loose files, property sets, change
# records, paths and numbers, file buffering, and the script interpreter behind its C interface. Goes on where golden_core
# stops. Needs neither the original executable nor any game file.
ts2_add_golden_test(golden_persist
    standalone/tests/golden_persist.cpp
    standalone/tests/persist/services.cpp
    standalone/tests/persist/package_tests.cpp
    standalone/tests/persist/record_tests.cpp
    standalone/tests/persist/segment_tests.cpp
    standalone/tests/persist/property_tests.cpp
    standalone/tests/persist/text_tests.cpp
    standalone/tests/persist/file_tests.cpp
    standalone/tests/persist/lua_tests.cpp)
