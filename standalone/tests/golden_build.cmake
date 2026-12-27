# golden_build: regression tests of what the build tools do to a lot: the rules for walls, floors, stairs, decks,
# pools and roofs, the rooms they make, undoing them and saving them, on lots built here (docs/post-vanilla.md, Phase
# 1). Needs neither the original executable nor any game file.
ts2_add_golden_test(golden_build
    standalone/tests/golden_build.cpp
    standalone/tests/build_lot/lot.cpp
    standalone/tests/build_lot/shape_tests.cpp
    standalone/tests/build_lot/wall_tests.cpp
    standalone/tests/build_lot/floor_tests.cpp
    standalone/tests/build_lot/room_tests.cpp
    standalone/tests/build_lot/stairs_tests.cpp
    standalone/tests/build_lot/deck_tests.cpp
    standalone/tests/build_lot/roof_tests.cpp
    standalone/tests/build_lot/undo_tests.cpp
    standalone/tests/build_lot/saving_tests.cpp)
