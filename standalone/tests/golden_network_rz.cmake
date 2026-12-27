# golden_network_rz: regression tests of HTTP, URL and cookie text handling, the framework's messages and message servers,
# strings and text conversion, and dates, timers, the registry, the command line and the UI script parser, on synthetic
# inputs (docs/post-vanilla.md, Phase 1). Needs neither the original executable nor any game file, and uses no network
# and no Windows registry.
ts2_add_golden_test(golden_network_rz
    standalone/tests/golden_network_rz.cpp
    standalone/tests/network_rz/http_tests.cpp
    standalone/tests/network_rz/message_tests.cpp
    standalone/tests/network_rz/text_tests.cpp
    standalone/tests/network_rz/system_tests.cpp)
