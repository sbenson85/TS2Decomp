# Makes the pristine OpenSSL 0.9.7d source the one the game was built from (CMakeLists.txt, "OpenSSL 0.9.7d"), as OpenSSL's own
# Windows build does with Perl (Configure VC-WIN32 no-idea no-mdc2 no-rc5, then util/mk1mf.pl no-asm): the public headers in one
# folder, ts2/openssl, opensslconf.h with the options, and buildinf.h. Run by FetchContent in the unpacked archive, once per
# download and harmless to run again.
#   cmake -P openssl097d-patch.cmake

# From the makefiles: the public headers (EXHEADER; the archive's include/openssl holds only symbolic links to them) and the
# library's sources (LIBSRC), less the three ciphers left out, which CMakeLists.txt reads from ts2/sources.txt.
file(COPY e_os2.h DESTINATION ts2/openssl)
set(sources "")
file(GLOB makefiles RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} crypto/Makefile.ssl crypto/*/Makefile.ssl ssl/Makefile.ssl)
foreach(makefile ${makefiles})
    file(READ ${makefile} text)
    string(REGEX REPLACE "\\\\\r?\n" " " text "${text}")
    get_filename_component(folder ${makefile} DIRECTORY)

    string(REGEX MATCH "\nEXHEADER *=([^\n]*)" list "${text}")
    string(REGEX MATCHALL "[a-z0-9_]+\\.h" files "${CMAKE_MATCH_1}")
    list(TRANSFORM files PREPEND ${folder}/)
    file(COPY ${files} DESTINATION ts2/openssl)

    string(REGEX MATCH "\nLIBSRC *=([^\n]*)" list "${text}")
    string(REGEX MATCHALL "[A-Za-z0-9_]+\\.c" files "${CMAKE_MATCH_1}")
    list(TRANSFORM files PREPEND ${folder}/)
    list(APPEND sources ${files})
endforeach()
list(FILTER sources EXCLUDE REGEX "^crypto/(idea|mdc2|rc5)/|^crypto/evp/m_mdc2\\.c$")
list(REMOVE_DUPLICATES sources)
list(JOIN sources "\n" sources)
file(WRITE ts2/sources.txt "${sources}\n")

# The archive's opensslconf.h is configured for no system. These are Configure's changes for VC-WIN32 and the options.
file(READ crypto/opensslconf.h text)
function(replace from to)
    string(FIND "${text}" "${from}" first)
    if(first EQUAL -1)
        message(FATAL_ERROR "openssl097d-patch: crypto/opensslconf.h does not hold the expected\n${from}")
    endif()
    string(REPLACE "${from}" "${to}" text "${text}")
    set(text "${text}" PARENT_SCOPE)
endfunction()
set(options "")
foreach(option SYSNAME_WIN32 THREADS NO_IDEA NO_MDC2 NO_RC5)
    string(APPEND options "#ifndef OPENSSL_${option}\n# define OPENSSL_${option}\n#endif\n")
endforeach()
replace("#ifndef OPENSSL_DOING_MAKEDEPEND\n" "${options}#ifndef OPENSSL_DOING_MAKEDEPEND\n")
replace("#undef OPENSSL_EXPORT_VAR_AS_FUNCTION\n" "#define OPENSSL_EXPORT_VAR_AS_FUNCTION\n")
replace("#undef BN_LLONG\n" "#define BN_LLONG\n")
replace("#undef RC4_INDEX\n" "#define RC4_INDEX\n")
file(WRITE ts2/openssl/opensslconf.h "${text}")

# What SSLeay_version tells of the build. mk1mf.pl also writes the compiler's flags and the date there; ours are left out.
file(WRITE ts2/buildinf.h "#define PLATFORM \"VC-WIN32\"\n")
