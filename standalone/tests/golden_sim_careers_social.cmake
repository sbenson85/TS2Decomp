# golden_sim_careers_social: regression tests of the simulation behind careers and school, skills, aspiration and
# influence, and relationships (docs/post-vanilla.md, Phase 1), on synthetic inputs, with records read back. Complements
# golden_sim and golden_lot_sim. Needs neither the original executable nor any game file.
ts2_add_golden_test(golden_sim_careers_social
    standalone/tests/golden_sim_careers_social.cpp
    standalone/tests/sim_careers_social/career_tests.cpp
    standalone/tests/sim_careers_social/skill_tests.cpp
    standalone/tests/sim_careers_social/aspiration_tests.cpp
    standalone/tests/sim_careers_social/relationship_tests.cpp
    standalone/tests/sim_careers_social/record_tests.cpp)
