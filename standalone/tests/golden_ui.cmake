# golden_ui: regression tests of the engine's windows, controls and UI scripts on synthetic inputs (docs/post-vanilla.md,
# Phase 1). Needs neither the original executable nor any game file, and makes no window of the system's.
ts2_add_golden_test(golden_ui
    standalone/tests/golden_ui.cpp
    standalone/tests/ui/runtime.cpp
    standalone/tests/ui/window_tests.cpp
    standalone/tests/ui/manager_tests.cpp
    standalone/tests/ui/script_tests.cpp
    standalone/tests/ui/button_tests.cpp
    standalone/tests/ui/range_tests.cpp
    standalone/tests/ui/list_tests.cpp
    standalone/tests/ui/text_edit_tests.cpp
    standalone/tests/ui/grid_tests.cpp
    standalone/tests/ui/text_and_pixel_tests.cpp)
