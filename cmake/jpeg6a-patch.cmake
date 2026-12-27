# Makes the pristine libjpeg 6a source the one the game was built from (CMakeLists.txt, "libjpeg 6a"): run by FetchContent in
# the unpacked archive, once per download and harmless to run again.
#   cmake -P jpeg6a-patch.cmake
# The game's output_message (0x88d7c9) formats the message and drops it: it does not print to stderr.
set(print "  /* Send it to stderr, adding a newline */\n  fprintf(stderr, \"%s\\n\", buffer);\n")
file(READ jerror.c text)
string(FIND "${text}" "${print}" first)
if(first EQUAL -1)
    if(text MATCHES "fprintf")
        message(FATAL_ERROR "jpeg6a-patch: jerror.c does not hold the expected\n${print}")
    endif()
    return() # patched before
endif()
string(REPLACE "${print}" "" text "${text}")
file(WRITE jerror.c "${text}")
