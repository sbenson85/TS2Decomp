cmake_minimum_required(VERSION 3.24)
project(TS2Reimpl C CXX ASM_MASM)

# RelWithDebInfo is Release's code plus debug info (tools/pdbfacts.ps1, line coverage), not CMake's default /Ob1: without
# Release's inlining an OriginalFunction<> passed as an argument is an absolute address of a rel32-only symbol, which
# checkgamebase rejects (ParticleCommands.cpp's helpers). /Z7 keeps the debug info in the objects, so compiles stay
# independent; /OPT:NOICF keeps folded bodies apart, which line data needs.
# [ts2-cov-flags] A selective coverage build that names the files it measures (TS2_COV_SOURCES, below) has /Z7 on those
# alone: every other object is then compiled with Release's very command line, so it comes from the compile cache (/Z7
# objects are 20 times larger, and nobody else's builds put them there) and the PDB stays small.
set(ts2_debug_info " /Z7")
if(TS2_COV_BUILD AND NOT "${TS2_COV_SOURCES}" STREQUAL "")
    set(ts2_debug_info "")
endif()
foreach(lang C CXX)
    set(CMAKE_${lang}_FLAGS_RELWITHDEBINFO "${CMAKE_${lang}_FLAGS_RELEASE}${ts2_debug_info}")
endforeach()
# [/ts2-cov-flags]
set(CMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO "/DEBUG:FULL /INCREMENTAL:NO /OPT:REF /OPT:NOICF")

# The game is 32-bit; tools/common.ps1 (Invoke-Build) configures it: Ninja Multi-Config on MSVC 14.40's x86 tools. The
# Visual Studio generator (-G "Visual Studio 17 2022" -A Win32 -T v143,version=14.40) gives the same objects.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "Configure for Win32 (tools/common.ps1, Invoke-Build): the game is a 32-bit executable.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# /MP: compile each target's sources in parallel (the Visual Studio generator otherwise runs one cl.exe per project).
add_compile_options(/W4 /permissive- /utf-8 /MP)
if(CMAKE_GENERATOR MATCHES "^Ninja")
    # What MSBuild adds to every cl line by itself (Visual Studio generator) and bare cl.exe doesn't do; the rest of its
    # line (/Zc:wchar_t, /Zc:forScope, /fp:precise, /Gd...) is cl's default. Without them the objects differ.
    add_compile_definitions($<$<COMPILE_LANGUAGE:C,CXX>:_MBCS>)
    add_compile_options($<$<COMPILE_LANGUAGE:C,CXX>:/Zc:inline> $<$<COMPILE_LANGUAGE:C,CXX>:/Oy->)
    # Objects named as MSBuild names them (<stem>.obj): the linker map and the library's members carry these names.
    set(CMAKE_C_OUTPUT_EXTENSION_REPLACE 1)
    set(CMAKE_CXX_OUTPUT_EXTENSION_REPLACE 1)
    set(CMAKE_ASM_MASM_OUTPUT_EXTENSION_REPLACE 1)
    set(TS2_OBJECT_ROOT ${CMAKE_BINARY_DIR}/CMakeFiles)
    set(TS2_GAMEBASE_MEMBERS "/REMOVE:CMakeFiles\\ts2core.dir\\$<CONFIG>\\tools\\gamebase.obj"
                             "/REMOVE:CMakeFiles\\ts2core.dir\\$<CONFIG>\\generated\\origsyms.obj")
else()
    set(TS2_OBJECT_ROOT ${CMAKE_BINARY_DIR})
    set(TS2_GAMEBASE_MEMBERS "/REMOVE:ts2core.dir\\$<CONFIG>\\gamebase.obj" "/REMOVE:ts2core.dir\\$<CONFIG>\\origsyms.obj")
endif()

# Reimplemented game code, shared by the hook DLL and the tests. Sources are globbed so parallel
# pieces of work (each in its own files) never edit this list.
file(GLOB_RECURSE TS2CORE_SOURCES CONFIGURE_DEPENDS src/*.cpp)
list(FILTER TS2CORE_SOURCES EXCLUDE REGEX "/src/hook/")
# tools/gamebase.asm defines the absolute symbol ts2_rva_0 (the game image base) that GameAddress compiles to;
# the generated origsyms.asm (below) defines one absolute symbol per OriginalFunction<Fn, 0xRVA>() callee.
set(TS2_GENERATED ${CMAKE_BINARY_DIR}/generated)
file(MAKE_DIRECTORY ${TS2_GENERATED}) # ts2core_noimage's imported include path must exist at generate time (fresh build dirs)
set_source_files_properties(${TS2_GENERATED}/origsyms.asm PROPERTIES GENERATED TRUE)
add_library(ts2core STATIC ${TS2CORE_SOURCES} tools/gamebase.asm ${TS2_GENERATED}/origsyms.asm)
target_include_directories(ts2core PUBLIC src)
# No frame pointers, like the original (byte matching, tools/matchcheck.py). Our calls into original code
# must then pop exactly what the callee pops: tools/stackcheck.py checks that statically, TS2_ESPCHECK at
# run time.
# TS2_ESPCHECK (diagnostic build, in its own build folder): our code at /Od with the compiler's esp checks
# (/RTCs) after every call through a pointer and at every function's end; each failure is logged with its
# call stack (src/game/espcheck.h) and the program continues. The linker map (ts2host.map, difftest.map)
# names the functions. E.g. cmake -S . -B build-espcheck -A Win32 -T v143,version=14.40 -DTS2_ESPCHECK=ON
option(TS2_ESPCHECK "our code at /Od with run-time esp checks (diagnostic)" OFF)
if(TS2_ESPCHECK)
    target_compile_options(ts2core PRIVATE $<$<CONFIG:Release>:/Od /Ob0 /RTCs>)
    target_compile_definitions(ts2core PUBLIC TS2_ESPCHECK)
else()
    # /GS-: the original's objects mostly lack stack cookies (VC_FEATURE: 448 of 2058 with /GS; 11 of ~8000 EH
    # functions have one), and a cookie changes every frame that has one (matchcheck v5 can't match EH frames with it).
    target_compile_options(ts2core PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/Oy;/GS->)
    # EA built some modules optimised for size (their functions are packed, not 16-byte aligned): our files for
    # those are named <name>.size.cpp and get the same flags (tools/flagprofile.py; matchcheck applies them too).
    file(GLOB_RECURSE TS2CORE_SIZE_SOURCES CONFIGURE_DEPENDS src/*.size.cpp)
    set_source_files_properties(${TS2CORE_SIZE_SOURCES} PROPERTIES COMPILE_OPTIONS "$<$<CONFIG:Release,RelWithDebInfo>:/O1;/Oi>")
endif()

# TS2_SLOTTRACE (diagnostic build, in its own build folder build-slottrace: tools/common.ps1 picks it when the environment
# variable TS2_SLOTTRACE is set): every slot call of our code (src/game/vtable.h's helpers) records which class its
# receiver had, by source place (src/hook/slottrace.h, tools/slotrecv.py, docs/coverage.md). Off, nothing of it is built.
option(TS2_SLOTTRACE "record the receiver class of every slot call by source place (diagnostic)" OFF)
if(TS2_SLOTTRACE)
    target_compile_definitions(ts2core PUBLIC TS2_SLOTTRACE=1)
    target_sources(ts2core PRIVATE src/hook/slottrace.cpp) # the recorder: in ts2core, so the difftest runner has it too
endif()

# TS2_ENTRYTRACE (diagnostic build, in its own build folder build-entrytrace: tools/common.ps1 picks it when the environment
# variable TS2_ENTRYTRACE is set): every function of ts2core and the hook tables starts with a call that records that it
# ran (/Gh; src/hook/entrytrace.h, tools/entrycov.py, docs/coverage.md). Off, nothing of it is built.
option(TS2_ENTRYTRACE "record every own function entered at run time via /Gh (diagnostic)" OFF)
if(TS2_ENTRYTRACE)
    # The recorder, compiled without /Gh (cl has no switch to undo it for one file) and put in ts2core.lib, so that every
    # program that links instrumented code has it. The stub is ts2core's own source (two objects of one name can't share a
    # folder); the assembler gets no /Gh.
    add_library(ts2entrytrace OBJECT src/hook/entrytrace.cpp)
    target_include_directories(ts2entrytrace PRIVATE src)
    target_sources(ts2core PRIVATE src/hook/entrytrace.asm $<TARGET_OBJECTS:ts2entrytrace>)
    set_source_files_properties(src/hook/entrytrace.asm PROPERTIES COMPILE_OPTIONS /safeseh)
    target_compile_definitions(ts2core PUBLIC TS2_ENTRYTRACE=1)
    set(TS2_ENTRYTRACE_FLAGS $<$<COMPILE_LANGUAGE:C,CXX>:/Gh>)
    target_compile_options(ts2core PRIVATE ${TS2_ENTRYTRACE_FLAGS})
    # One address per function: folded bodies (hundreds of empty and return-0 methods) would all count as entered.
    # For the programs, all created below.
    add_link_options(/OPT:REF /OPT:NOICF)
endif()

# Named interfaces for the game's vtables (`#include "ifaces/<Name>.h"`), generated from the method
# facts in db/methods/*.jsonl by tools/ifacegen.py (not committed, so parallel lanes never conflict).
# The venv (and local/) is the main checkout's, also when building in a worktree. A checkout without one (a public clone:
# the build's scripts need only the standard library) takes the Python CMake finds.
set(TS2_MAIN_CHECKOUT "${CMAKE_SOURCE_DIR}")
set(TS2_PYTHON "${CMAKE_SOURCE_DIR}/.venv/Scripts/python.exe")
if(NOT EXISTS "${TS2_PYTHON}")
  execute_process(COMMAND git rev-parse --path-format=absolute --git-common-dir
                  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} OUTPUT_VARIABLE TS2_GIT_COMMON OUTPUT_STRIP_TRAILING_WHITESPACE
                  ERROR_QUIET)
  if(TS2_GIT_COMMON)
    get_filename_component(TS2_MAIN_CHECKOUT "${TS2_GIT_COMMON}" DIRECTORY)
  endif()
  set(TS2_PYTHON "${TS2_MAIN_CHECKOUT}/.venv/Scripts/python.exe")
endif()
if(NOT EXISTS "${TS2_PYTHON}")
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  set(TS2_PYTHON "${Python3_EXECUTABLE}")
endif()
file(GLOB METHOD_FACTS CONFIGURE_DEPENDS db/methods/*.jsonl)
add_custom_command(OUTPUT ${TS2_GENERATED}/ifaces/ifaces.stamp
                   COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/ifacegen.py --db ${CMAKE_SOURCE_DIR}/db
                           --out ${TS2_GENERATED}/ifaces
                   DEPENDS ${METHOD_FACTS} ${CMAKE_SOURCE_DIR}/tools/ifacegen.py ${CMAKE_SOURCE_DIR}/db/classes.jsonl
                   COMMENT "Generating vtable interfaces (tools/ifacegen.py)")
add_custom_target(ts2ifaces DEPENDS ${TS2_GENERATED}/ifaces/ifaces.stamp)
add_dependencies(ts2core ts2ifaces)
# One absolute symbol per original function our code calls (src/game/original.h): tools/origsyms.py scans the
# sources for OriginalFunction uses on every build (an always-run target; it rewrites the file only when the
# set of callees changes), so each call is a direct `call rel32` to game base + RVA. Not committed.
# The executables' preferred base: a rel32 reference to an absolute symbol lands at its value + the image base,
# so the symbols are valued (game base + RVA) - TS2_EXE_BASE (tools/origsyms.py). origsyms_lld.asm holds the same
# symbols for difftest.exe's lld-link (TS2_DIFFTEST_LINKER below), which resolves them at their value.
set(TS2_EXE_BASE 0x400000)
add_custom_target(ts2origsyms
                  COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/origsyms.py --root ${CMAKE_SOURCE_DIR}
                          --out ${TS2_GENERATED}/origsyms.asm --exe-base ${TS2_EXE_BASE}
                          --out-lld ${TS2_GENERATED}/origsyms_lld.asm
                  BYPRODUCTS ${TS2_GENERATED}/origsyms.asm ${TS2_GENERATED}/origsyms_lld.asm
                  COMMENT "Generating original-function symbols (tools/origsyms.py)")
add_dependencies(ts2core ts2origsyms)
target_include_directories(ts2core PUBLIC ${TS2_GENERATED})

# The hook tables and installer, linked into the host. Hook tables (src/hook/tables/*.cpp) register
# themselves, so they're linked as objects (an object library), not a static library.
# The tables and the registry are a separate object library: the test runner links them too, to
# replay captured calls on the replacements (docs/record-replay.md).
file(GLOB HOOK_TABLE_SOURCES CONFIGURE_DEPENDS src/hook/tables/*.cpp)
add_library(ts2hooktables OBJECT ${HOOK_TABLE_SOURCES} src/hook/registry.cpp)
target_link_libraries(ts2hooktables PUBLIC ts2core)
target_compile_options(ts2hooktables PRIVATE ${TS2_ENTRYTRACE_FLAGS}) # empty but in a TS2_ENTRYTRACE build
if(TS2_ESPCHECK)
    target_compile_options(ts2hooktables PRIVATE $<$<CONFIG:Release>:/Od /Ob0 /RTCs>) # header-defined replacements
else()
    # Header-defined replacements (templates such as VtordispThunks, tsglobals::AssignSlot) are instantiated here, so
    # the tables build with ts2core's flags: they are shipped replacement code like the rest.
    target_compile_options(ts2hooktables PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/Oy;/GS->)
endif()
file(GLOB HOOK_SOURCES CONFIGURE_DEPENDS src/hook/*.cpp)
list(FILTER HOOK_SOURCES EXCLUDE REGEX "/(registry|slottrace|entrytrace)\.cpp$") # slottrace, entrytrace: in ts2core, their builds only
add_library(ts2hooks OBJECT ${HOOK_SOURCES})
target_link_libraries(ts2hooks PUBLIC ts2core)

# Zydis (MIT), the x86 decoder the record-and-replay tracer uses (docs/record-replay.md): the
# pinned amalgamated release, fetched at configure time (not vendored; it's 12 MB of tables).
include(FetchContent)
FetchContent_Declare(zydis
    URL https://github.com/zyantific/zydis/releases/download/v4.1.0/zydis-amalgamated.zip
    URL_HASH SHA256=6ce26e5bf812aa9384af4a514fe81afa53f3fd00d579ba9d80a710e2218f48ff
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(zydis)
add_library(zydis STATIC ${zydis_SOURCE_DIR}/Zydis.c)
target_include_directories(zydis PUBLIC ${zydis_SOURCE_DIR})
target_compile_definitions(zydis PUBLIC ZYDIS_STATIC_BUILD ZYCORE_STATIC_BUILD)
target_compile_options(zydis PRIVATE /W0)

# FreeType (FreeType License, FTL: credit in src/font/FontFusion.h), the font engine behind the Font Fusion shim (src/font/; docs/subsystems/rendering.md):
# the pinned release, fetched at configure time (not vendored), built static with only the modules the game's fonts and the
# Windows fonts folder need (TrueType, Type 1, CFF; the smooth and mono renderers; the hinters). The module list and the
# options are ours (src/font/freetype/), so FreeType's own CMakeLists is not used (SOURCE_SUBDIR names no CMakeLists).
FetchContent_Declare(freetype
    URL https://download.savannah.gnu.org/releases/freetype/freetype-2.14.3.tar.xz
    URL_HASH SHA256=36bc4f1cc413335368ee656c42afca65c5a3987e8768cc28cf11ba775e785a5f
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR no-cmake)
FetchContent_MakeAvailable(freetype)
add_library(ts2freetype STATIC
    ${freetype_SOURCE_DIR}/src/base/ftsystem.c ${freetype_SOURCE_DIR}/src/base/ftinit.c
    ${freetype_SOURCE_DIR}/src/base/ftdebug.c ${freetype_SOURCE_DIR}/src/base/ftbase.c
    ${freetype_SOURCE_DIR}/src/base/ftbitmap.c ${freetype_SOURCE_DIR}/src/base/fttype1.c
    ${freetype_SOURCE_DIR}/src/sfnt/sfnt.c ${freetype_SOURCE_DIR}/src/truetype/truetype.c
    ${freetype_SOURCE_DIR}/src/type1/type1.c ${freetype_SOURCE_DIR}/src/cff/cff.c
    ${freetype_SOURCE_DIR}/src/psaux/psaux.c ${freetype_SOURCE_DIR}/src/pshinter/pshinter.c
    ${freetype_SOURCE_DIR}/src/psnames/psnames.c ${freetype_SOURCE_DIR}/src/smooth/smooth.c
    ${freetype_SOURCE_DIR}/src/raster/raster.c ${freetype_SOURCE_DIR}/src/autofit/autofit.c)
target_include_directories(ts2freetype PUBLIC src/font/freetype ${freetype_SOURCE_DIR}/include)
target_compile_definitions(ts2freetype PUBLIC "FT_CONFIG_MODULES_H=<ts2_ftmodule.h>" "FT_CONFIG_OPTIONS_H=<ts2_ftoption.h>")
target_compile_definitions(ts2freetype PRIVATE FT2_BUILD_LIBRARY _CRT_SECURE_NO_WARNINGS)
target_compile_options(ts2freetype PRIVATE /W0)
target_link_libraries(ts2core PUBLIC ts2freetype)

# Lua 5.0 (MIT License: credit in src/gz/cGZLua5Api.h), the script library behind cGZLua5 (docs/subsystems/lua-scripting.md): the
# pinned release, fetched at configure time (not vendored), made the game's version by cmake/lua50-patch.cmake (four official bug
# patches; db/third-party.jsonl) and by its own configuration header (LUA_USER_H: src/gz/lua50/ts2_luauser.h). The archive
# tools/thirdparty_build.py reads from local/ is used when it is there, so a new worktree configures without a download.
set(TS2_LUA50_URL https://www.lua.org/ftp/lua-5.0.tar.gz)
if(EXISTS "${TS2_MAIN_CHECKOUT}/local/thirdparty/dl-lua-5.0/lua-5.0.tar.gz")
    set(TS2_LUA50_URL "${TS2_MAIN_CHECKOUT}/local/thirdparty/dl-lua-5.0/lua-5.0.tar.gz")
endif()
file(SHA256 ${CMAKE_SOURCE_DIR}/cmake/lua50-patch.cmake ts2_lua50_patch) # in the command, so an edited script runs again
FetchContent_Declare(lua50
    URL "${TS2_LUA50_URL}"
    URL_HASH SHA256=4a23b3bcb812538c653033cd39fe9c9bd8030286b945c56eff280d452e4e244e
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    PATCH_COMMAND ${CMAKE_COMMAND} -D REVISION=${ts2_lua50_patch} -P ${CMAKE_SOURCE_DIR}/cmake/lua50-patch.cmake
    SOURCE_SUBDIR no-cmake)
FetchContent_MakeAvailable(lua50)
set(ts2_lua50_sources src/gz/lua50/ts2_lualayout.c ${lua50_SOURCE_DIR}/etc/compat_text.c)
foreach(file lapi lcode ldebug ldo ldump lfunc lgc llex lmem lobject lopcodes lparser lstate lstring ltable ltm lundump lvm lzio
             lib/lauxlib lib/lbaselib lib/ldblib lib/liolib lib/lmathlib lib/lstrlib lib/ltablib)
    list(APPEND ts2_lua50_sources ${lua50_SOURCE_DIR}/src/${file}.c)
endforeach()
add_library(ts2lua50 STATIC ${ts2_lua50_sources})
target_include_directories(ts2lua50 PUBLIC ${lua50_SOURCE_DIR}/include PRIVATE src src/gz/lua50 ${lua50_SOURCE_DIR}/src)
target_compile_definitions(ts2lua50 PRIVATE "LUA_USER_H=<ts2_luauser.h>" _CRT_SECURE_NO_WARNINGS)
target_compile_options(ts2lua50 PRIVATE /W0)
set_source_files_properties(src/gz/lua50/ts2_lualayout.c PROPERTIES COMPILE_OPTIONS /std:c11)
target_link_libraries(ts2core PUBLIC ts2lua50)

# The old image and XML libraries the game links: each is the version the game has (db/third-party.jsonl), fetched at configure
# time (not vendored) or taken from the archive tools/thirdparty_build.py keeps in local/, checked by its hash either way.
# Sets <name>_SOURCE_DIR. Further arguments go to FetchContent_Declare.
macro(ts2_fetch_library name archive url sha256)
    set(ts2_library_url ${url})
    if(EXISTS "${TS2_MAIN_CHECKOUT}/local/thirdparty/${archive}")
        set(ts2_library_url "${TS2_MAIN_CHECKOUT}/local/thirdparty/${archive}")
    endif()
    FetchContent_Declare(${name} URL ${ts2_library_url} URL_HASH SHA256=${sha256} DOWNLOAD_EXTRACT_TIMESTAMP TRUE
                         SOURCE_SUBDIR no-cmake ${ARGN})
    FetchContent_MakeAvailable(${name})
endmacro()

# Expat 1.2 (MIT License: credit in src/gz/cGZExpatXmlParser.h), the parser behind cGZExpatXmlParser, with namespaces and parameter
# entities, as the game's has them.
# The URL is the Internet Archive's capture of ftp.jclark.com's expat.zip, which then was 1.2: the same bytes as expat1_2.zip,
# which no HTTPS site we tried serves.
ts2_fetch_library(expat12 dl-expat-1.x/expat1_2.zip
                  https://web.archive.org/web/20240625150103id_/ftp://ftp.jclark.com/pub/xml/expat.zip
                  49b9f33e45a8e8fb34bfa06d5aaf167ee61caf7de040f17f2241bb8ee9348451)
add_library(ts2expat12 STATIC ${expat12_SOURCE_DIR}/xmlparse/xmlparse.c ${expat12_SOURCE_DIR}/xmltok/xmlrole.c
    ${expat12_SOURCE_DIR}/xmltok/xmltok.c)
target_include_directories(ts2expat12 PUBLIC ${expat12_SOURCE_DIR}/xmlparse PRIVATE ${expat12_SOURCE_DIR}/xmltok)
target_compile_definitions(ts2expat12 PRIVATE XML_NS XML_DTD XMLTOKAPI= XMLPARSEAPI=)

# The libraries behind Gimex's JPEG and PNG codecs (src/gz/GimexJpeg*.cpp, src/gz/GimexPng.size.cpp), compiled with the game's
# flags for them (/O1 /Oi /GS-), which give the image's code for nearly every function.
# zlib 1.1.3 (zlib License) without its file functions, which the game does not have.
ts2_fetch_library(zlib113 dl-zlib-1.1.3/zlib-1.1.3.tar.gz https://zlib.net/fossils/zlib-1.1.3.tar.gz
                  cae5847bc0e1cf113d3f70d037400da3e47c2e2b7b1c96b0b08447a5fbb906f4)
set(ts2_zlib_sources "")
foreach(file adler32 crc32 deflate infblock infcodes inffast inflate inftrees infutil trees zutil)
    list(APPEND ts2_zlib_sources ${zlib113_SOURCE_DIR}/${file}.c)
endforeach()
add_library(ts2zlib STATIC ${ts2_zlib_sources})
target_include_directories(ts2zlib PUBLIC ${zlib113_SOURCE_DIR})

# libpng 1.0.5 (libpng License). PNG_USER_MEM_SUPPORTED changes png_struct, so its users need it too.
ts2_fetch_library(libpng105 dl-libpng/libpng-1.0.5.tar.gz
                  "https://ftp-osl.osuosl.org/pub/libpng/src/archive/gz/libpng10/libpng-1.0.5.tar.gz;https://sourceforge.net/projects/libpng/files/libpng10/older-releases/1.0.5/libpng-1.0.5.tar.gz/download"
                  b253ab276870c43f9e0e3cb1084f92fd4d11d9d8d250be48504e04336974de63)
set(ts2_libpng_sources "")
foreach(file png pngerror pngget pngmem pngpread pngread pngrio pngrtran pngrutil pngset pngtrans pngwio pngwrite pngwtran
             pngwutil)
    list(APPEND ts2_libpng_sources ${libpng105_SOURCE_DIR}/${file}.c)
endforeach()
add_library(ts2libpng STATIC ${ts2_libpng_sources})
target_include_directories(ts2libpng PUBLIC ${libpng105_SOURCE_DIR})
target_compile_definitions(ts2libpng PUBLIC PNG_USER_MEM_SUPPORTED)
target_link_libraries(ts2libpng PUBLIC ts2zlib)

# libjpeg 6a (IJG License: credit in src/gz/GimexJpeg.size.cpp), configured by cmake/jpeg6a/jconfig.h and with the one change the
# game's copy has outside its stream source and destination (cmake/jpeg6a-patch.cmake). Those two (jdatasrc.c, jdatadst.c) are
# ours: src/gz/GimexJpegStream.size.cpp. The memory manager may use 10 MB before it turns to temporary files, as in the game.
file(SHA256 ${CMAKE_SOURCE_DIR}/cmake/jpeg6a-patch.cmake ts2_jpeg6a_patch) # in the command, so an edited script runs again
ts2_fetch_library(jpeg6a dl-jpegsrc.v6a/jpegsrc.v6a.tar.gz https://www.ijg.org/files/jpegsrc.v6a.tar.gz
                  0e963fdd29d5049f61f3dc137bdc9437473a0ad505dbcfc8925f0fcad46c5929
                  PATCH_COMMAND ${CMAKE_COMMAND} -D REVISION=${ts2_jpeg6a_patch} -P ${CMAKE_SOURCE_DIR}/cmake/jpeg6a-patch.cmake)
set(ts2_libjpeg_sources "")
foreach(file jcapimin jcapistd jccoefct jccolor jcdctmgr jchuff jcinit jcmainct jcmarker jcmaster jcomapi jcparam jcphuff
             jcprepct jcsample jdapimin jdapistd jdcoefct jdcolor jddctmgr jdhuff jdinput jdmainct jdmarker jdmaster jdmerge
             jdphuff jdpostct jdsample jerror jfdctflt jfdctfst jfdctint jidctflt jidctfst jidctint jidctred jmemansi jmemmgr
             jquant1 jquant2 jutils)
    list(APPEND ts2_libjpeg_sources ${jpeg6a_SOURCE_DIR}/${file}.c)
endforeach()
add_library(ts2libjpeg STATIC ${ts2_libjpeg_sources})
target_include_directories(ts2libjpeg PUBLIC cmake/jpeg6a ${jpeg6a_SOURCE_DIR})
target_compile_definitions(ts2libjpeg PRIVATE DEFAULT_MAX_MEM=10000000L)

# OpenSSL 0.9.7d (OpenSSL License and SSLeay License: credit in src/rz/cRZNetSSLManager.h) behind the game's SSL sockets, set up
# by cmake/openssl097d-patch.cmake as OpenSSL's Windows build with no-asm, no-idea, no-mdc2 and no-rc5, the options of the
# game's copy, which also give its structure layouts (asserted in src/hook/tables/OpenSSL097dRedirect.cpp).
file(SHA256 ${CMAKE_SOURCE_DIR}/cmake/openssl097d-patch.cmake ts2_openssl097d_patch) # in the command, so an edited script runs again
ts2_fetch_library(openssl097d dl-openssl-0.9.7d/openssl-0.9.7d.tar.gz
                  https://www.openssl.org/source/old/0.9.x/openssl-0.9.7d.tar.gz
                  05fdfd07e881cfeb584e77919eddc74dac3f95ace23acbea008c2af94b76c147
                  PATCH_COMMAND ${CMAKE_COMMAND} -D REVISION=${ts2_openssl097d_patch}
                                -P ${CMAKE_SOURCE_DIR}/cmake/openssl097d-patch.cmake)
file(STRINGS ${openssl097d_SOURCE_DIR}/ts2/sources.txt ts2_openssl_sources)
list(TRANSFORM ts2_openssl_sources PREPEND ${openssl097d_SOURCE_DIR}/)
add_library(ts2openssl STATIC ${ts2_openssl_sources})
target_include_directories(ts2openssl PUBLIC ${openssl097d_SOURCE_DIR}/ts2
                           PRIVATE ${openssl097d_SOURCE_DIR} ${openssl097d_SOURCE_DIR}/crypto)
target_compile_definitions(ts2openssl PRIVATE WIN32_LEAN_AND_MEAN L_ENDIAN DSO_WIN32 OPENSSL_NO_IDEA OPENSSL_NO_MDC2
                           OPENSSL_NO_RC5 _WINSOCK_DEPRECATED_NO_WARNINGS)
target_link_libraries(ts2openssl PUBLIC ws2_32)

# minimp3 (CC0 1.0, public domain: credit in src/audio/CMpegBase.h), the decoder behind CMpegBase, in place of the game's own MPEG
# library (docs/contracts/mpeg-decoder.md). One header: the file that compiles it is written here. Of the layers, the game's
# library decodes only III. The commit is upstream's of 2026-12-25; the releases before 2026-11 read uninitialised memory and past
# the main data of a damaged frame. Its archive has the ISO conformance streams, which tests/audio_mpeg_decoder.cpp plays.
ts2_fetch_library(minimp3 dl-minimp3/minimp3-43ca0d8.tar.gz
                  https://github.com/lieff/minimp3/archive/43ca0d8b20ff6a03c69de11f355364fc290c0cb7.tar.gz
                  f6d7b1d1864263409180976edcc1859810f14b7a687a54d0b1acfc8c5e5ae7a6)
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/minimp3/minimp3.c
     CONTENT "#define MINIMP3_ONLY_MP3\n#define MINIMP3_IMPLEMENTATION\n#include <minimp3.h>\n" @ONLY)
add_library(ts2minimp3 STATIC ${CMAKE_BINARY_DIR}/minimp3/minimp3.c)
target_include_directories(ts2minimp3 PUBLIC ${minimp3_SOURCE_DIR})

# Speex 1.0.3 (BSD License: credit in src/audio/cGZSpeexCodec.h), the speech codec behind cGZSpeexCodec, without its test programs.
ts2_fetch_library(speex103 dl-speex/speex-1.0.3.tar.gz https://downloads.xiph.org/releases/speex/speex-1.0.3.tar.gz
                  6fae7dba252b660999cab4b43952dae9910103b982d2588efeada57af4e4e1a6)
set(ts2_speex_sources "")
foreach(file bits cb_search exc_10_16_table exc_10_32_table exc_20_32_table exc_5_256_table exc_5_64_table exc_8_128_table filters
             gain_table gain_table_lbr hexc_10_32_table hexc_table high_lsp_tables lpc lsp lsp_tables_nb ltp math_approx misc modes
             nb_celp quant_lsp sb_celp speex_callbacks speex_header stereo vbr vq)
    list(APPEND ts2_speex_sources ${speex103_SOURCE_DIR}/libspeex/${file}.c)
endforeach()
add_library(ts2speex STATIC ${ts2_speex_sources})
target_include_directories(ts2speex PUBLIC ${speex103_SOURCE_DIR}/libspeex)

foreach(library ts2expat12 ts2zlib ts2libpng ts2libjpeg ts2openssl ts2minimp3 ts2speex)
    target_compile_definitions(${library} PRIVATE _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
    target_compile_options(${library} PRIVATE /W0)
endforeach()
foreach(library ts2zlib ts2libpng ts2libjpeg ts2speex)
    target_compile_options(${library} PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/O1;/Oi;/Oy;/GS->)
endforeach()
# Every program links them, but only the files that call them see their headers, so that the compile commands of the other
# files (and with them everyone's object files) do not depend on them.
target_link_libraries(ts2core INTERFACE $<LINK_ONLY:ts2expat12> $<LINK_ONLY:ts2libpng> $<LINK_ONLY:ts2libjpeg>
                      $<LINK_ONLY:ts2openssl> $<LINK_ONLY:ts2minimp3> $<LINK_ONLY:ts2speex>)
set_source_files_properties(src/gz/cGZExpatXmlParser.size.cpp src/hook/tables/Expat12Redirect.cpp tests/gz_expat12_library.cpp
    PROPERTIES INCLUDE_DIRECTORIES "$<TARGET_PROPERTY:ts2expat12,INTERFACE_INCLUDE_DIRECTORIES>")
set_source_files_properties(src/gz/GimexJpeg.size.cpp src/gz/GimexJpegStream.size.cpp src/gz/GimexPng.size.cpp
    src/hook/tables/GimexLibrariesRedirect.cpp tests/gz_gimex_jpeg.cpp tests/gz_gimex_libraries.cpp tests/gz_gimex_png.cpp
    PROPERTIES INCLUDE_DIRECTORIES
    "$<TARGET_PROPERTY:ts2libjpeg,INTERFACE_INCLUDE_DIRECTORIES>;$<TARGET_PROPERTY:ts2libpng,INTERFACE_INCLUDE_DIRECTORIES>;$<TARGET_PROPERTY:ts2zlib,INTERFACE_INCLUDE_DIRECTORIES>"
    COMPILE_DEFINITIONS "$<TARGET_PROPERTY:ts2libpng,INTERFACE_COMPILE_DEFINITIONS>")

set_source_files_properties(src/rz/cRZNetSSLManager.cpp src/rz/cRZNetStreamSSLSocket.size.cpp
    src/hook/tables/OpenSSL097dRedirect.cpp tests/rz_net_ssl_manager.cpp tests/rz_net_stream_ssl_socket.cpp
    tests/rz_openssl097d_library.cpp
    PROPERTIES INCLUDE_DIRECTORIES "$<TARGET_PROPERTY:ts2openssl,INTERFACE_INCLUDE_DIRECTORIES>")
set_source_files_properties(src/audio/CMpegBase.cpp
    PROPERTIES INCLUDE_DIRECTORIES "$<TARGET_PROPERTY:ts2minimp3,INTERFACE_INCLUDE_DIRECTORIES>")
set_source_files_properties(src/audio/cGZSpeexCodec.size.cpp
    PROPERTIES INCLUDE_DIRECTORIES "$<TARGET_PROPERTY:ts2speex,INTERFACE_INCLUDE_DIRECTORIES>")
set_source_files_properties(tests/audio_mpeg_decoder.cpp
    PROPERTIES COMPILE_DEFINITIONS "TS2_MPEG_STREAMS=\"${minimp3_SOURCE_DIR}/vectors\";TS2_GAME_COPY=\"${TS2_MAIN_CHECKOUT}/local/game\"")

# Record and replay: the instruction tracer (record/), used by the harness and later the host.
add_library(ts2record STATIC record/tracer.cpp record/replay.cpp)
target_include_directories(ts2record PUBLIC record)
target_link_libraries(ts2record PUBLIC zydis)

# Host mechanisms the difftest runner unit-tests too (the frame clock, the device call log; docs/ui-testing.md).
file(GLOB TS2HOST_SHARED_SOURCES CONFIGURE_DEPENDS host/shared/*.cpp)

# Object libraries go on the link line after the target's own objects, as MSBuild orders them. Ninja would put them first
# as sources: link order picks which COMDAT copy survives (.size objects are /O1) and the static initialisers' order.
function(ts2_link_objects target)
    foreach(lib ${ARGN})
        if(CMAKE_GENERATOR MATCHES "^Ninja")
            target_link_libraries(${target} PRIVATE $<TARGET_OBJECTS:${lib}>)
        else()
            target_sources(${target} PRIVATE $<TARGET_OBJECTS:${lib}>)
        endif()
    endforeach()
endfunction()

# The shared compile cache (Invoke-Build passes both for a new Ninja tree; set up at the end of this file).
set(TS2_COMPILE_CACHE "" CACHE FILEPATH "ccache.exe, for new Ninja trees (empty: none)")
set(TS2_COMPILE_CACHE_DIR "" CACHE PATH "where it keeps objects")

# Differential test runner: maps the original exe and compares it against ts2core.
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp)
# [ts2-cov-tests] Selective builds: build-cov/ (coverage, tools/coverage_lines.py --selective) and build-sel/ (filtered
# test and mutation runs in a lane, tools/difftest.ps1 -Selective, tools/mutate.py) alone may build difftest from some of
# the test files. Anywhere else it is an error, so the ordinary difftest is never a partial suite.
option(TS2_COV_BUILD "build-cov/ only: difftest from the test files of TS2_COV_TESTS" OFF)
set(TS2_COV_TESTS "" CACHE STRING "build-cov/ only: the tests/*.cpp difftest is built from (repo-relative, ;-separated)")
set(TS2_COV_SOURCES "" CACHE STRING "build-cov/ only: the measured .cpp files, alone compiled with /Z7 (empty: every file)")
option(TS2_SEL_BUILD "build-sel/ only: difftest from the test files of TS2_SEL_TESTS" OFF)
set(TS2_SEL_TESTS "" CACHE STRING "build-sel/ only: the tests/*.cpp difftest is built from (repo-relative, ;-separated)")
get_filename_component(ts2_build_name "${CMAKE_BINARY_DIR}" NAME)
if(NOT TS2_COV_SOURCES STREQUAL "" AND NOT TS2_COV_BUILD)
    message(FATAL_ERROR "TS2_COV_SOURCES needs TS2_COV_BUILD=ON and TS2_COV_TESTS: tools/coverage_lines.py --selective")
endif()
foreach(ts2_kind COV SEL)
    if(NOT TS2_${ts2_kind}_BUILD AND TS2_${ts2_kind}_TESTS STREQUAL "")
        continue()
    endif()
    string(TOLOWER "build-${ts2_kind}" ts2_tree)
    if(NOT TS2_${ts2_kind}_BUILD OR NOT ts2_build_name STREQUAL ts2_tree OR TS2_${ts2_kind}_TESTS STREQUAL "")
        message(FATAL_ERROR "TS2_${ts2_kind}_TESTS needs TS2_${ts2_kind}_BUILD=ON and the ${ts2_tree}/ tree (and the reverse): "
            "tools/coverage_lines.py --selective (build-cov), tools/difftest.ps1 -Selective (build-sel)")
    endif()
    set(ts2_selected "")
    set(ts2_found "")
    # in the glob's order: the registry order of the full runner
    foreach(source ${TEST_SOURCES})
        string(REPLACE "${CMAKE_SOURCE_DIR}/" "" relative "${source}")
        if(relative IN_LIST TS2_${ts2_kind}_TESTS)
            list(APPEND ts2_selected "${source}")
            list(APPEND ts2_found "${relative}")
        endif()
    endforeach()
    foreach(wanted ${TS2_${ts2_kind}_TESTS})
        if(NOT wanted IN_LIST ts2_found)
            message(FATAL_ERROR "TS2_${ts2_kind}_TESTS: no test file ${wanted}")
        endif()
    endforeach()
    set(TEST_SOURCES ${ts2_selected})
endforeach()
foreach(source ${TS2_COV_SOURCES})
    # APPEND: a .size.cpp keeps its /O1 /Oi. (A name that is no source has no line data, and coverage_lines.py says so.)
    set_property(SOURCE "${CMAKE_SOURCE_DIR}/${source}" APPEND PROPERTY COMPILE_OPTIONS "$<$<CONFIG:RelWithDebInfo>:/Z7>")
endforeach()
# [/ts2-cov-tests]
add_executable(difftest harness/image.cpp harness/main.cpp harness/sandbox.cpp ${TEST_SOURCES} ${TS2HOST_SHARED_SOURCES})
ts2_link_objects(difftest ts2hooktables)
target_include_directories(difftest PRIVATE harness src)
target_link_libraries(difftest PRIVATE ts2core ts2record ole32 uuid)
# The checkout's tests/ folder, for the one test that opens a committed file beside its source (the pixel format
# reference): __FILE__ is relative in a tree with the compile cache (/d1trimfile, the end of this file). Only this
# source's command line holds the path, so only its object is compiled anew in each checkout.
set_source_files_properties(tests/pixel_format_report.cpp PROPERTIES COMPILE_DEFINITIONS "TS2_TESTS_DIR=\"${CMAKE_SOURCE_DIR}/tests\"")
# The test runner's precompiled header (cold builds: lane SO, 2026-11-01): tests/difftest_pch.h, the STL and C runtime
# headers only (why: its comment). It is force-included first, so a source that #defines a configuration macro those
# headers read is built without it and no file's macro environment changes. Shipped code (ts2core, ts2hooktables) has
# no PCH: one holding <string> changes MSVC's inlining of std::string members in the files using them (lane SO's object
# comparison), and matchcheck recompiles those targets' files from their logged command lines, which it can't do with
# PCH flags (another cl host, and the quoted /Fp path).
# Only in a tree without the compile cache: ccache 4.14.2 does not cache an MSVC object built with /Yu ("could not use
# precompiled header" unless sloppiness=pch_defines,time_macros, which would trade away correctness), and with a PCH it
# turns base_dir off, so the checkout's /Fp and /FI paths are in every key and no other checkout could take the object
# anyway (lane 261130j's ccache log). A cache hit saves far more than the PCH's 18% of a cold build.
set(TS2_PCH_CONFIG_MACROS
    "^[ \t]*#[ \t]*define[ \t]+(_CRT_[A-Z_]+|_USE_MATH_DEFINES|WIN32_LEAN_AND_MEAN|_HAS_[A-Z_]+|_SILENCE_[A-Z_]+|__STDC_WANT_[A-Z_]+)")
if(NOT TS2_COMPILE_CACHE)
    target_precompile_headers(difftest PRIVATE ${CMAKE_SOURCE_DIR}/tests/difftest_pch.h)
    foreach(f ${TEST_SOURCES} ${TS2HOST_SHARED_SOURCES} harness/image.cpp harness/main.cpp harness/sandbox.cpp)
        file(STRINGS ${f} hit REGEX "${TS2_PCH_CONFIG_MACROS}" LIMIT_COUNT 1)
        if(hit)
            set_source_files_properties(${f} PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
        endif()
    endforeach()
endif()
# The original code is mapped as private executable memory; SafeSEH/CFG don't apply to it.
# Exception handlers inside the mapped original live in private (non-image) memory; Windows only
# dispatches to such handlers with DEP off, so the runner opts out of NX (main.cpp also turns DEP
# off at runtime). This lets the original's try/catch frames work as they do in-game.
target_link_options(difftest PRIVATE /SAFESEH:NO /NXCOMPAT:NO /LARGEADDRESSAWARE /BASE:${TS2_EXE_BASE} /DYNAMICBASE:NO /FIXED) # as the game (and ts2host): addresses above 2 GB

# difftest.exe's linker (lane 261205a): lld-link links it several times faster than link.exe, and every mutant and
# test edit relinks it. Only the test runner: ts2host, ts2tls and the standalone programs stay on link.exe, and so
# does RelWithDebInfo (OpenCppCoverage and the line tools read link.exe's PDB). auto: lld-link when the main
# checkout's local/tools/lld/lld-link.exe exists (docs/lane/build.md); lld: required; msvc: link.exe.
# Invoke-Build (tools/common.ps1) passes TS2_DIFFTEST_LINKER from the environment (tools/difftest.ps1 -Linker).
# lld-link resolves a rel32 reference to an absolute symbol at its value, not value + image base, so the linked
# OriginalEntry symbols come from origsyms_lld.asm (game base + RVA), linked into the runner itself: it defines every
# symbol ts2core's origsyms.obj does, so that library member is never pulled in. checkgamebase.py knows the map.
set(TS2_DIFFTEST_LINKER "auto" CACHE STRING "difftest.exe's linker: auto, lld or msvc")
set_property(CACHE TS2_DIFFTEST_LINKER PROPERTY STRINGS auto lld msvc)
set(TS2_LLD_LINK "${TS2_MAIN_CHECKOUT}/local/tools/lld/lld-link.exe")
if(TS2_DIFFTEST_LINKER STREQUAL "lld" AND NOT EXISTS "${TS2_LLD_LINK}")
    message(FATAL_ERROR "TS2_DIFFTEST_LINKER=lld, but there is no ${TS2_LLD_LINK} (docs/lane/build.md)")
endif()
if(NOT TS2_DIFFTEST_LINKER MATCHES "^(auto|lld|msvc)$")
    message(FATAL_ERROR "TS2_DIFFTEST_LINKER is auto, lld or msvc, not '${TS2_DIFFTEST_LINKER}'")
endif()
if(NOT TS2_DIFFTEST_LINKER STREQUAL "msvc" AND EXISTS "${TS2_LLD_LINK}")
    if(CMAKE_VERSION VERSION_LESS 3.29)  # LINKER_TYPE; older CMake would link origsyms_lld.asm with link.exe
        message(FATAL_ERROR "difftest.exe's lld-link needs CMake 3.29 or later; set TS2_DIFFTEST_LINKER=msvc")
    endif()
    # Windows-MSVC.cmake took CMAKE_LINKER_LLD (unset: no lld-link on PATH) at project(); name ours for LINKER_TYPE.
    foreach(lang C CXX)
        set(CMAKE_${lang}_USING_LINKER_LLD "${TS2_LLD_LINK}")
    endforeach()
    set(TS2_LLD_CONFIG "$<NOT:$<CONFIG:RelWithDebInfo>>")
    set_property(TARGET difftest PROPERTY LINKER_TYPE "$<IF:${TS2_LLD_CONFIG},LLD,MSVC>")
    set_source_files_properties(${TS2_GENERATED}/origsyms_lld.asm PROPERTIES GENERATED TRUE)
    target_sources(difftest PRIVATE "$<${TS2_LLD_CONFIG}:${TS2_GENERATED}/origsyms_lld.asm>")
    message(STATUS "difftest.exe links with ${TS2_LLD_LINK} (RelWithDebInfo: link.exe)")
endif()

# Host (docs/roadmap.md, stage 2): runs the game image in our own exe instead of the original.
# ts2tls.dll gives the hand-mapped image implicit TLS on every thread (host/tls_slot.c).
add_library(ts2tls SHARED host/tls_slot.c)
if(CMAKE_GENERATOR MATCHES "^Ninja")
    target_compile_definitions(ts2tls PRIVATE _WINDLL) # MSBuild's, for a DLL project
    target_link_options(ts2tls PRIVATE /SUBSYSTEM:CONSOLE) # also its default
endif()
file(GLOB TS2HOST_SOURCES CONFIGURE_DEPENDS host/*.cpp)
add_executable(ts2host WIN32 ${TS2HOST_SOURCES} ${TS2HOST_SHARED_SOURCES} harness/image.cpp harness/sandbox.cpp)
ts2_link_objects(ts2host ts2hooks ts2hooktables)
target_include_directories(ts2host PRIVATE harness src)
target_link_libraries(ts2host PRIVATE ts2tls ts2core ole32)
# Same stack as the original (1 MB) and large-address-aware like it; DEP off for the reason above.
target_link_options(ts2host PRIVATE /SAFESEH:NO /NXCOMPAT:NO /LARGEADDRESSAWARE /STACK:0x100000,0x1000 /BASE:${TS2_EXE_BASE} /DYNAMICBASE:NO /FIXED)
# The map names our functions in crash stacks and espcheck reports (tools/stackcheck.py --symbolize).
target_link_options(ts2host PRIVATE /MAP)
target_link_options(difftest PRIVATE /MAP)
if(TS2_COV_BUILD)
    # build-cov/ refers to less than the whole suite does: /OPT:REF would drop the functions no selected test refers to,
    # and their lines would be left out of the coverage report instead of counted as missed
    target_link_options(difftest PRIVATE /OPT:NOREF)
endif()
if(TS2_SEL_BUILD AND TS2_LLD_CONFIG)
    # every missing symbol, not the first 20: they name the test files the selection lacks (tools/covselect.py)
    target_link_options(difftest PRIVATE "$<${TS2_LLD_CONFIG}:/errorlimit:0>")
endif()

# Calls to original code are `call rel32` to absolute addresses (src/game/original.h), so both executables are linked
# fixed (/FIXED /DYNAMICBASE:NO: no relocation, they load at their preferred base or not at all).
# The linked game-base symbols must resolve to kGameBase + rva (the linker map is the evidence), the executable must
# be fixed, and no object may take the address of an original function (only rel32 calls are right, see
# tools/checkgamebase.py); the build fails otherwise.
foreach(t ts2host difftest)
    add_custom_command(TARGET ${t} POST_BUILD
        COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/checkgamebase.py $<TARGET_FILE_DIR:${t}>/${t}.map $<TARGET_FILE:${t}>
                ${TS2_OBJECT_ROOT}/ts2core.dir/$<CONFIG> ${TS2_OBJECT_ROOT}/ts2hooktables.dir/$<CONFIG>
                $<$<STREQUAL:${t},ts2host>:${TS2_OBJECT_ROOT}/ts2hooks.dir/$<CONFIG>> ${TS2_OBJECT_ROOT}/${t}.dir/$<CONFIG>
        COMMENT "Checking the linked game base (tools/checkgamebase.py)")
endforeach()

# The runner tools/mutate.py builds and runs (tools/difftest.ps1 -BuildOnly -MutantLink), and nothing else does: difftest's
# own objects and link options, without the 170 MB linker map and so without checkgamebase's map check, which together are
# most of a mutant's relink. Its exe check and object check stay. Built as mut/<config>/difftest.exe, so a mutant is never
# in the real runner; without a map, a crash report in it names no symbol of ours. Every other build is `difftest`.
if(CMAKE_GENERATOR MATCHES "^Ninja" AND NOT TS2_COV_BUILD)
    # difftest's inputs, in its order, come from a response file and are plain file dependencies (LINK_DEPENDS): named as
    # sources or link libraries, $<TARGET_OBJECTS:difftest> would have CMake link difftest.exe first, every time.
    set(ts2_mut_libs ts2core ts2record ts2freetype ts2lua50 ts2expat12 ts2libpng ts2zlib ts2libjpeg ts2openssl ts2minimp3 ts2speex
                     zydis)
    set(ts2_mut_inputs "$<TARGET_OBJECTS:difftest>;$<TARGET_OBJECTS:ts2hooktables>")
    foreach(lib ${ts2_mut_libs})
        string(APPEND ts2_mut_inputs ";$<TARGET_FILE:${lib}>")
    endforeach()
    # Relative, under CMakeFiles: `cmake -E vs_link_exe` expands any other @file into a command line that is too long.
    set(ts2_mut_rsp CMakeFiles/difftest_mut.inputs.$<CONFIG>.rsp)
    file(GENERATE OUTPUT ${CMAKE_BINARY_DIR}/${ts2_mut_rsp} CONTENT "\"$<JOIN:${ts2_mut_inputs},\"\n\">\"\n")
    file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/mut/empty.c CONTENT "/* difftest_mut needs a source of its own. */\n")
    add_executable(difftest_mut EXCLUDE_FROM_ALL ${CMAKE_BINARY_DIR}/mut/empty.c)
    add_dependencies(difftest_mut ts2hooktables ${ts2_mut_libs})
    target_link_libraries(difftest_mut PRIVATE ole32 uuid ws2_32)
    target_link_options(difftest_mut PRIVATE "@${ts2_mut_rsp}"
                        /SAFESEH:NO /NXCOMPAT:NO /LARGEADDRESSAWARE /BASE:${TS2_EXE_BASE} /DYNAMICBASE:NO /FIXED)
    set_target_properties(difftest_mut PROPERTIES LINKER_LANGUAGE CXX OUTPUT_NAME difftest
                          RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/mut LINK_DEPENDS "${ts2_mut_inputs}")
    if(TS2_SEL_BUILD AND TS2_LLD_CONFIG)
        # as difftest's: tools/covselect.py reads every missing symbol, also when the first link is a mutant's
        target_link_options(difftest_mut PRIVATE "$<${TS2_LLD_CONFIG}:/errorlimit:0>")
    endif()
    get_target_property(ts2_difftest_linker_type difftest LINKER_TYPE)
    if(ts2_difftest_linker_type)
        set_property(TARGET difftest_mut PROPERTY LINKER_TYPE "${ts2_difftest_linker_type}")
    endif()
    add_custom_command(TARGET difftest_mut POST_BUILD
        COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/checkgamebase.py $<TARGET_FILE:difftest_mut>
                ${TS2_OBJECT_ROOT}/ts2core.dir/$<CONFIG> ${TS2_OBJECT_ROOT}/ts2hooktables.dir/$<CONFIG>
                ${TS2_OBJECT_ROOT}/difftest.dir/$<CONFIG>
        COMMENT "Checking the mutant runner (tools/checkgamebase.py, no map)")
endif()

# Standalone pixel format check (docs/roadmap.md, milestone A): the nGZGraphic4 pixel formats with no game image.
# Image-free library (milestone N on): a copy of ts2core.lib without its two members gamebase.obj and origsyms.obj
# (lib /REMOVE; /WX makes a missing member an error), so nothing is compiled twice and ts2core itself is unchanged. A
# standalone exe links it like any static library: only the objects it reaches are pulled in, and every GameAddress
# (_ts2_rva_0) or OriginalFunction (OriginalEntry<RVA>) left on that path is an unresolved external, so the link fails
# until the image is no longer needed. (A filtered $<TARGET_OBJECTS:ts2core> keeps the .asm objects under the VS
# generator.) Not built by default.
set(TS2_NOIMAGE_LIB ${CMAKE_BINARY_DIR}/$<CONFIG>/ts2core_noimage.lib)
add_custom_command(OUTPUT ${TS2_NOIMAGE_LIB}
                   COMMAND ${CMAKE_AR} /nologo /WX /OUT:${TS2_NOIMAGE_LIB} ${TS2_GAMEBASE_MEMBERS} $<TARGET_FILE:ts2core>
                   DEPENDS ts2core $<TARGET_FILE:ts2core>
                   WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
                   COMMENT "ts2core without the game-base providers (ts2core_noimage.lib)" VERBATIM)
add_custom_target(ts2core_noimage_lib DEPENDS ${TS2_NOIMAGE_LIB})
add_library(ts2core_noimage STATIC IMPORTED)
foreach(config ${CMAKE_CONFIGURATION_TYPES})
    string(TOUPPER ${config} CONFIG_UPPER)
    set_target_properties(ts2core_noimage PROPERTIES IMPORTED_LOCATION_${CONFIG_UPPER}
                          ${CMAKE_BINARY_DIR}/${config}/ts2core_noimage.lib)
endforeach()
set_target_properties(ts2core_noimage PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/src;${TS2_GENERATED}"
                      INTERFACE_LINK_LIBRARIES "ts2freetype;ts2lua50;ts2expat12;ts2libpng;ts2libjpeg;ts2openssl;ts2minimp3;ts2speex;imm32;vfw32;ws2_32")
# imm32, vfw32 and ws2_32 hold functions of the import slots in standalone/owned_statics/ImportSlots.cpp, which every
# program links; the game calls the deprecated inet_addr, inet_ntoa and gethostbyname.
set_source_files_properties(standalone/owned_statics/ImportSlots.cpp PROPERTIES
                            COMPILE_DEFINITIONS _WINSOCK_DEPRECATED_NO_WARNINGS)

# Owned statics of one lane or class each (standalone/owned_statics/README.md), linked into every image-free program beside
# standalone/owned_statics.cpp: parallel lanes add a file of their own instead of all editing that one.
file(GLOB OWNED_STATICS_EXTRA CONFIGURE_DEPENDS "standalone/owned_statics/*.cpp")

# pixelformat_check (milestone A): the nGZGraphic4 pixel formats running with no game image (standalone/pixelformat_check.cpp).
add_executable(pixelformat_check EXCLUDE_FROM_ALL standalone/pixelformat_check.cpp standalone/owned_statics.cpp
    ${OWNED_STATICS_EXTRA} standalone/noimage_trap.cpp standalone/crash_report.cpp)
target_include_directories(pixelformat_check PRIVATE src standalone ${TS2_GENERATED})
target_compile_options(pixelformat_check PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/Oy;/GS->)
target_compile_definitions(pixelformat_check PRIVATE PIXELFORMAT_REFERENCE="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/pixelformat_report.txt")
target_link_libraries(pixelformat_check PRIVATE ts2core_noimage)
add_dependencies(pixelformat_check ts2ifaces ts2core_noimage_lib)
set(TS2_PIXELFORMAT_CHECK_ALIASES ${CMAKE_BINARY_DIR}/$<CONFIG>/pixelformat_check_noimage_aliases.obj)
add_custom_command(TARGET pixelformat_check PRE_LINK
                   COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py --write-aliases ${TS2_PIXELFORMAT_CHECK_ALIASES}
                           ${TS2_NOIMAGE_LIB} ${TS2_OBJECT_ROOT}/pixelformat_check.dir/$<CONFIG>
                   WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
target_link_options(pixelformat_check PRIVATE /MAP /OPT:REF /INCREMENTAL:NO ${TS2_PIXELFORMAT_CHECK_ALIASES}
                    $<$<BOOL:${TS2_NOIMAGE_FORCE}>:/FORCE:UNRESOLVED>)
if(NOT TS2_NOIMAGE_FORCE)
    add_custom_command(TARGET pixelformat_check POST_BUILD
                       COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py
                               $<TARGET_FILE_DIR:pixelformat_check>/pixelformat_check.map ${TS2_OBJECT_ROOT}/ts2core.dir/$<CONFIG>
                               ${TS2_OBJECT_ROOT}/pixelformat_check.dir/$<CONFIG> --check --no-save
                               --delete $<TARGET_FILE:pixelformat_check>
                       WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
endif()

# Milestone N (docs/roadmap.md): a GMDC resource decoded from a .package with no game image (standalone/gmdc_decode.cpp).
add_executable(gmdc_decode EXCLUDE_FROM_ALL standalone/gmdc_decode.cpp standalone/owned_statics.cpp ${OWNED_STATICS_EXTRA}
    standalone/noimage_trap.cpp standalone/crash_report.cpp)
target_include_directories(gmdc_decode PRIVATE src standalone ${TS2_GENERATED})
target_compile_options(gmdc_decode PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/Oy;/GS->)
# The trap in a COMDAT of its own (/Gy, also in Debug), so /OPT:REF drops it when nothing live refers to it.
set_source_files_properties(standalone/noimage_trap.cpp PROPERTIES COMPILE_OPTIONS /Gy)
target_link_libraries(gmdc_decode PRIVATE ts2core_noimage)
add_dependencies(gmdc_decode ts2ifaces ts2core_noimage_lib)
# The normal link (N-e; docs/subsystems/scenegraph.md, "Milestone N", the CMake decision). MSVC resolves every symbol a
# pulled-in object refers to, also in sections /OPT:REF later drops as dead, so an image symbol only dead code names
# still fails the link. Before the link, tools/noimage.py --write-aliases lists every image symbol (GameAddress's
# _ts2_rva_0, OriginalEntry<RVA>, an owned static _ts2_rva_<hex>) the image-free library and the program's objects leave
# undefined, as /alternatename directives that send it to ts2_noimage_trap (standalone/noimage_trap.cpp), written as
# the .drectve of an object the link takes as an input (MSBuild's link response file cannot hold a nested @file; the
# object sits outside the directories the tool scans). After the link the gate (noimage.py --check) reads the map: the exe is kept only when the trap was
# dropped (no live code reaches an image symbol) and no image reference is left, else the build fails and the exe is
# deleted, so no exe that could reach the trap exists.
set(TS2_NOIMAGE_ALIASES ${CMAKE_BINARY_DIR}/$<CONFIG>/gmdc_decode_noimage_aliases.obj)
add_custom_command(TARGET gmdc_decode PRE_LINK
                   COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py --write-aliases ${TS2_NOIMAGE_ALIASES}
                           ${TS2_NOIMAGE_LIB} ${TS2_OBJECT_ROOT}/gmdc_decode.dir/$<CONFIG>
                   WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
# The map names what the program links; tools/noimage.py turns map + objects into the list of image references left.
# TS2_NOIMAGE_FORCE (diagnostic; turn it off again after measuring, never run the forced exe) links with /FORCE:UNRESOLVED so the map exists while the link
# would still fail; that exe must not be run.
option(TS2_NOIMAGE_FORCE "link gmdc_decode with /FORCE:UNRESOLVED for tools/noimage.py (diagnostic)" OFF)
target_link_options(gmdc_decode PRIVATE /MAP /OPT:REF /INCREMENTAL:NO ${TS2_NOIMAGE_ALIASES}
                    $<$<BOOL:${TS2_NOIMAGE_FORCE}>:/FORCE:UNRESOLVED>)
if(NOT TS2_NOIMAGE_FORCE)
    add_custom_command(TARGET gmdc_decode POST_BUILD
                       COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py
                               $<TARGET_FILE_DIR:gmdc_decode>/gmdc_decode.map ${TS2_OBJECT_ROOT}/ts2core.dir/$<CONFIG>
                               ${TS2_OBJECT_ROOT}/gmdc_decode.dir/$<CONFIG> --check --no-save
                               --delete $<TARGET_FILE:gmdc_decode>
                       WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
endif()

# Milestone O (docs/roadmap.md): one static object rendered from the packages to a BMP with no game image
# (standalone/render_object.cpp; docs/subsystems/scenegraph.md, "Milestone O"). The same link and gate as gmdc_decode.
# It does not link yet (live code still reaches image symbols, so the gate fails and deletes the exe); build it with
# `cmake --build build --config Release --target render_object`, and measure what it still needs with
# -DTS2_NOIMAGE_FORCE=ON and tools/noimage.py on build/Release/render_object.map (never run the forced exe).
add_executable(render_object EXCLUDE_FROM_ALL standalone/render_object.cpp standalone/owned_statics.cpp ${OWNED_STATICS_EXTRA}
    standalone/owned_graphics.cpp standalone/noimage_trap.cpp standalone/crash_report.cpp)
target_include_directories(render_object PRIVATE src standalone ${TS2_GENERATED})
target_compile_options(render_object PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/Oy;/GS->)
# D3DX9 and DxErr9 are library code the game links statically: the image-free program links the same SDK's libraries
# (DirectX 9.0 SDK Update, Summer 2004; tools/thirdparty_build.py --fetch-dxsdk puts them in local/thirdparty/), and
# standalone/owned_graphics.cpp sends the OriginalFunction entries of those functions to them.
set(TS2_DXSDK_DIR "${CMAKE_SOURCE_DIR}/local/thirdparty/dxsdk-sum2004")
if(NOT EXISTS "${TS2_DXSDK_DIR}/d3dx9.lib" AND DEFINED TS2_MAIN_CHECKOUT)
    set(TS2_DXSDK_DIR "${TS2_MAIN_CHECKOUT}/local/thirdparty/dxsdk-sum2004")
endif()
target_link_libraries(render_object PRIVATE ts2core_noimage d3d9 "${TS2_DXSDK_DIR}/d3dx9.lib" "${TS2_DXSDK_DIR}/DxErr9.lib"
                      legacy_stdio_definitions)
add_dependencies(render_object ts2ifaces ts2core_noimage_lib)
set(TS2_RENDER_OBJECT_ALIASES ${CMAKE_BINARY_DIR}/$<CONFIG>/render_object_noimage_aliases.obj)
add_custom_command(TARGET render_object PRE_LINK
                   COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py --write-aliases ${TS2_RENDER_OBJECT_ALIASES}
                           ${TS2_NOIMAGE_LIB} ${TS2_OBJECT_ROOT}/render_object.dir/$<CONFIG>
                   WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
# The 2004 library's objects carry no SAFESEH table and name VC 7.1's single-threaded libraries as defaults.
target_link_options(render_object PRIVATE /SAFESEH:NO /NODEFAULTLIB:libcp.lib /NODEFAULTLIB:libc.lib)
target_link_options(render_object PRIVATE /MAP /OPT:REF /INCREMENTAL:NO ${TS2_RENDER_OBJECT_ALIASES}
                    $<$<BOOL:${TS2_NOIMAGE_FORCE}>:/FORCE:UNRESOLVED>)
if(NOT TS2_NOIMAGE_FORCE)
    add_custom_command(TARGET render_object POST_BUILD
                       COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py
                               $<TARGET_FILE_DIR:render_object>/render_object.map ${TS2_OBJECT_ROOT}/ts2core.dir/$<CONFIG>
                               ${TS2_OBJECT_ROOT}/render_object.dir/$<CONFIG> --check --no-save
                               --delete $<TARGET_FILE:render_object>
                       WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
endif()

# Milestone L (docs/roadmap.md): one saved lot's geometry (terrain, floors, walls, fences) built by the TS scene-graph
# system and rendered to a BMP with no game image (standalone/lot_geometry.cpp; docs/subsystems/world-lot.md,
# "Milestone L"). render_object's link, aliases and gate: the gate deletes the exe if it ever needs the image again, and
# tools/noimage_gates.py holds it to 0 references.
add_executable(lot_geometry EXCLUDE_FROM_ALL standalone/lot_geometry.cpp standalone/owned_statics.cpp ${OWNED_STATICS_EXTRA}
    standalone/owned_graphics.cpp standalone/noimage_trap.cpp standalone/crash_report.cpp)
target_include_directories(lot_geometry PRIVATE src standalone ${TS2_GENERATED})
target_compile_options(lot_geometry PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/Oy;/GS->)
target_link_libraries(lot_geometry PRIVATE ts2core_noimage d3d9 "${TS2_DXSDK_DIR}/d3dx9.lib" "${TS2_DXSDK_DIR}/DxErr9.lib"
                      legacy_stdio_definitions)
add_dependencies(lot_geometry ts2ifaces ts2core_noimage_lib)
set(TS2_LOT_GEOMETRY_ALIASES ${CMAKE_BINARY_DIR}/$<CONFIG>/lot_geometry_noimage_aliases.obj)
add_custom_command(TARGET lot_geometry PRE_LINK
                   COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py --write-aliases ${TS2_LOT_GEOMETRY_ALIASES}
                           ${TS2_NOIMAGE_LIB} ${TS2_OBJECT_ROOT}/lot_geometry.dir/$<CONFIG>
                   WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
target_link_options(lot_geometry PRIVATE /SAFESEH:NO /NODEFAULTLIB:libcp.lib /NODEFAULTLIB:libc.lib)
target_link_options(lot_geometry PRIVATE /MAP /OPT:REF /INCREMENTAL:NO ${TS2_LOT_GEOMETRY_ALIASES}
                    $<$<BOOL:${TS2_NOIMAGE_FORCE}>:/FORCE:UNRESOLVED>)
if(NOT TS2_NOIMAGE_FORCE)
    add_custom_command(TARGET lot_geometry POST_BUILD
                       COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py
                               $<TARGET_FILE_DIR:lot_geometry>/lot_geometry.map ${TS2_OBJECT_ROOT}/ts2core.dir/$<CONFIG>
                               ${TS2_OBJECT_ROOT}/lot_geometry.dir/$<CONFIG> --check --no-save
                               --delete $<TARGET_FILE:lot_geometry>
                       WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
endif()

# The animation subsystem's proof (docs/subsystems/animation.md, "Lane 261215x"): animation resources decoded from a
# .package and every channel evaluated with no game image (standalone/anim_eval.cpp). gmdc_decode's link, aliases and gate.
add_executable(anim_eval EXCLUDE_FROM_ALL standalone/anim_eval.cpp standalone/owned_statics.cpp ${OWNED_STATICS_EXTRA}
    standalone/noimage_trap.cpp standalone/crash_report.cpp)
target_include_directories(anim_eval PRIVATE src standalone ${TS2_GENERATED})
target_compile_options(anim_eval PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/Oy;/GS->)
target_link_libraries(anim_eval PRIVATE ts2core_noimage)
add_dependencies(anim_eval ts2ifaces ts2core_noimage_lib)
set(TS2_ANIM_EVAL_ALIASES ${CMAKE_BINARY_DIR}/$<CONFIG>/anim_eval_noimage_aliases.obj)
add_custom_command(TARGET anim_eval PRE_LINK
                   COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py --write-aliases ${TS2_ANIM_EVAL_ALIASES}
                           ${TS2_NOIMAGE_LIB} ${TS2_OBJECT_ROOT}/anim_eval.dir/$<CONFIG>
                   WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
target_link_options(anim_eval PRIVATE /MAP /OPT:REF /INCREMENTAL:NO ${TS2_ANIM_EVAL_ALIASES}
                    $<$<BOOL:${TS2_NOIMAGE_FORCE}>:/FORCE:UNRESOLVED>)
if(NOT TS2_NOIMAGE_FORCE)
    add_custom_command(TARGET anim_eval POST_BUILD
                       COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py
                               $<TARGET_FILE_DIR:anim_eval>/anim_eval.map ${TS2_OBJECT_ROOT}/ts2core.dir/$<CONFIG>
                               ${TS2_OBJECT_ROOT}/anim_eval.dir/$<CONFIG> --check --no-save
                               --delete $<TARGET_FILE:anim_eval>
                       WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
endif()

# A saved lot's world and the routing on it (docs/subsystems/world-lot.md), without the image.
add_executable(lot_route EXCLUDE_FROM_ALL standalone/lot_route.cpp standalone/owned_statics.cpp ${OWNED_STATICS_EXTRA}
    standalone/noimage_trap.cpp standalone/crash_report.cpp)
target_include_directories(lot_route PRIVATE src standalone ${TS2_GENERATED})
target_compile_options(lot_route PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/Oy;/GS->)
target_link_libraries(lot_route PRIVATE ts2core_noimage)
add_dependencies(lot_route ts2ifaces ts2core_noimage_lib)
set(TS2_LOT_ROUTE_ALIASES ${CMAKE_BINARY_DIR}/$<CONFIG>/lot_route_noimage_aliases.obj)
add_custom_command(TARGET lot_route PRE_LINK
                   COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py --write-aliases ${TS2_LOT_ROUTE_ALIASES}
                           ${TS2_NOIMAGE_LIB} ${TS2_OBJECT_ROOT}/lot_route.dir/$<CONFIG>
                   WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
target_link_options(lot_route PRIVATE /MAP /OPT:REF /INCREMENTAL:NO ${TS2_LOT_ROUTE_ALIASES}
                    $<$<BOOL:${TS2_NOIMAGE_FORCE}>:/FORCE:UNRESOLVED>)
if(NOT TS2_NOIMAGE_FORCE)
    add_custom_command(TARGET lot_route POST_BUILD
                       COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py
                               $<TARGET_FILE_DIR:lot_route>/lot_route.map ${TS2_OBJECT_ROOT}/ts2core.dir/$<CONFIG>
                               ${TS2_OBJECT_ROOT}/lot_route.dir/$<CONFIG> --check --no-save
                               --delete $<TARGET_FILE:lot_route>
                       WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
endif()

# hood_load: a saved neighbourhood loaded and asked with our sources only (standalone/hood_load.cpp).
add_executable(hood_load EXCLUDE_FROM_ALL standalone/hood_load.cpp standalone/owned_statics.cpp ${OWNED_STATICS_EXTRA}
    standalone/noimage_trap.cpp standalone/crash_report.cpp)
target_include_directories(hood_load PRIVATE src standalone ${TS2_GENERATED})
# /Oy;/GS-: the flags ts2core's own Release objects have (above), so that the program is built in one way throughout.
target_compile_options(hood_load PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/Oy;/GS->)
target_link_libraries(hood_load PRIVATE ts2core_noimage)
add_dependencies(hood_load ts2ifaces ts2core_noimage_lib)
set(TS2_HOOD_LOAD_ALIASES ${CMAKE_BINARY_DIR}/$<CONFIG>/hood_load_noimage_aliases.obj)
add_custom_command(TARGET hood_load PRE_LINK
                   COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py --write-aliases ${TS2_HOOD_LOAD_ALIASES}
                           ${TS2_NOIMAGE_LIB} ${TS2_OBJECT_ROOT}/hood_load.dir/$<CONFIG>
                   WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
target_link_options(hood_load PRIVATE /MAP /OPT:REF /INCREMENTAL:NO ${TS2_HOOD_LOAD_ALIASES}
                    $<$<BOOL:${TS2_NOIMAGE_FORCE}>:/FORCE:UNRESOLVED>)
if(NOT TS2_NOIMAGE_FORCE)
    add_custom_command(TARGET hood_load POST_BUILD
                       COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py
                               $<TARGET_FILE_DIR:hood_load>/hood_load.map ${TS2_OBJECT_ROOT}/ts2core.dir/$<CONFIG>
                               ${TS2_OBJECT_ROOT}/hood_load.dir/$<CONFIG> --check --no-save
                               --delete $<TARGET_FILE:hood_load>
                       WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
endif()

# ui_tree: shipped .ui scripts loaded into a real cGZWinMgrW32 tree with our sources only (standalone/ui_tree.cpp).
add_executable(ui_tree EXCLUDE_FROM_ALL standalone/ui_tree.cpp standalone/owned_statics.cpp ${OWNED_STATICS_EXTRA}
    standalone/noimage_trap.cpp standalone/crash_report.cpp)
target_include_directories(ui_tree PRIVATE src standalone ${TS2_GENERATED})
target_compile_options(ui_tree PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/Oy;/GS->)
target_link_libraries(ui_tree PRIVATE ts2core_noimage)
add_dependencies(ui_tree ts2ifaces ts2core_noimage_lib)
set(TS2_UI_TREE_ALIASES ${CMAKE_BINARY_DIR}/$<CONFIG>/ui_tree_noimage_aliases.obj)
add_custom_command(TARGET ui_tree PRE_LINK
                   COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py --write-aliases ${TS2_UI_TREE_ALIASES}
                           ${TS2_NOIMAGE_LIB} ${TS2_OBJECT_ROOT}/ui_tree.dir/$<CONFIG>
                   WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
target_link_options(ui_tree PRIVATE /MAP /OPT:REF /INCREMENTAL:NO ${TS2_UI_TREE_ALIASES}
                    $<$<BOOL:${TS2_NOIMAGE_FORCE}>:/FORCE:UNRESOLVED>)
if(NOT TS2_NOIMAGE_FORCE)
    add_custom_command(TARGET ui_tree POST_BUILD
                       COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py
                               $<TARGET_FILE_DIR:ui_tree>/ui_tree.map ${TS2_OBJECT_ROOT}/ts2core.dir/$<CONFIG>
                               ${TS2_OBJECT_ROOT}/ui_tree.dir/$<CONFIG> --check --no-save
                               --delete $<TARGET_FILE:ui_tree>
                       WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
endif()

# bhav_run: shipped BHAV & BCON resources loaded and executed through our SimAntics interpreter with no game image
# (standalone/bhav_run.cpp). Same link, aliases and zero-image-ref gate as ui_tree / hood_load.
add_executable(bhav_run EXCLUDE_FROM_ALL standalone/bhav_run.cpp standalone/owned_statics.cpp ${OWNED_STATICS_EXTRA}
    standalone/noimage_trap.cpp standalone/crash_report.cpp)
target_include_directories(bhav_run PRIVATE src standalone ${TS2_GENERATED})
target_compile_options(bhav_run PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/Oy;/GS->)
target_link_libraries(bhav_run PRIVATE ts2core_noimage)
add_dependencies(bhav_run ts2ifaces ts2core_noimage_lib)
set(TS2_BHAV_RUN_ALIASES ${CMAKE_BINARY_DIR}/$<CONFIG>/bhav_run_noimage_aliases.obj)
add_custom_command(TARGET bhav_run PRE_LINK
                   COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py --write-aliases ${TS2_BHAV_RUN_ALIASES}
                           ${TS2_NOIMAGE_LIB} ${TS2_OBJECT_ROOT}/bhav_run.dir/$<CONFIG>
                   WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
target_link_options(bhav_run PRIVATE /MAP /OPT:REF /INCREMENTAL:NO ${TS2_BHAV_RUN_ALIASES}
                    $<$<BOOL:${TS2_NOIMAGE_FORCE}>:/FORCE:UNRESOLVED>)
if(NOT TS2_NOIMAGE_FORCE)
    add_custom_command(TARGET bhav_run POST_BUILD
                       COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py
                               $<TARGET_FILE_DIR:bhav_run>/bhav_run.map ${TS2_OBJECT_ROOT}/ts2core.dir/$<CONFIG>
                               ${TS2_OBJECT_ROOT}/bhav_run.dir/$<CONFIG> --check --no-save
                               --delete $<TARGET_FILE:bhav_run>
                       WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
endif()

# lot_tick: a shipped lot with real cTSObject and cTSPerson objects on it, ticked and asked for an autonomy choice with no
# game image (standalone/lot_tick.cpp). Same link, aliases and zero-image-ref gate as bhav_run.
add_executable(lot_tick EXCLUDE_FROM_ALL standalone/lot_tick.cpp standalone/owned_statics.cpp ${OWNED_STATICS_EXTRA}
    standalone/noimage_trap.cpp standalone/crash_report.cpp)
target_include_directories(lot_tick PRIVATE src standalone ${TS2_GENERATED})
target_compile_options(lot_tick PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/Oy;/GS->)
target_link_libraries(lot_tick PRIVATE ts2core_noimage)
add_dependencies(lot_tick ts2ifaces ts2core_noimage_lib)
set(TS2_LOT_TICK_ALIASES ${CMAKE_BINARY_DIR}/$<CONFIG>/lot_tick_noimage_aliases.obj)
add_custom_command(TARGET lot_tick PRE_LINK
                   COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py --write-aliases ${TS2_LOT_TICK_ALIASES}
                           ${TS2_NOIMAGE_LIB} ${TS2_OBJECT_ROOT}/lot_tick.dir/$<CONFIG>
                   WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
target_link_options(lot_tick PRIVATE /MAP /OPT:REF /INCREMENTAL:NO ${TS2_LOT_TICK_ALIASES}
                    $<$<BOOL:${TS2_NOIMAGE_FORCE}>:/FORCE:UNRESOLVED>)
if(NOT TS2_NOIMAGE_FORCE)
    add_custom_command(TARGET lot_tick POST_BUILD
                       COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py
                               $<TARGET_FILE_DIR:lot_tick>/lot_tick.map ${TS2_OBJECT_ROOT}/ts2core.dir/$<CONFIG>
                               ${TS2_OBJECT_ROOT}/lot_tick.dir/$<CONFIG> --check --no-save
                               --delete $<TARGET_FILE:lot_tick>
                       WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
endif()

# lua_run: scripts run by our Lua interpreter classes on ts2lua50 with no game image (standalone/lua_run.cpp). Same link, aliases
# and zero-image-ref gate as bhav_run.
add_executable(lua_run EXCLUDE_FROM_ALL standalone/lua_run.cpp standalone/owned_statics.cpp ${OWNED_STATICS_EXTRA}
    standalone/noimage_trap.cpp standalone/crash_report.cpp)
target_include_directories(lua_run PRIVATE src standalone ${TS2_GENERATED})
target_compile_options(lua_run PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/Oy;/GS->)
target_link_libraries(lua_run PRIVATE ts2core_noimage)
add_dependencies(lua_run ts2ifaces ts2core_noimage_lib)
set(TS2_LUA_RUN_ALIASES ${CMAKE_BINARY_DIR}/$<CONFIG>/lua_run_noimage_aliases.obj)
add_custom_command(TARGET lua_run PRE_LINK
                   COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py --write-aliases ${TS2_LUA_RUN_ALIASES}
                           ${TS2_NOIMAGE_LIB} ${TS2_OBJECT_ROOT}/lua_run.dir/$<CONFIG>
                   WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
target_link_options(lua_run PRIVATE /MAP /OPT:REF /INCREMENTAL:NO ${TS2_LUA_RUN_ALIASES}
                    $<$<BOOL:${TS2_NOIMAGE_FORCE}>:/FORCE:UNRESOLVED>)
if(NOT TS2_NOIMAGE_FORCE)
    add_custom_command(TARGET lua_run POST_BUILD
                       COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py
                               $<TARGET_FILE_DIR:lua_run>/lua_run.map ${TS2_OBJECT_ROOT}/ts2core.dir/$<CONFIG>
                               ${TS2_OBJECT_ROOT}/lua_run.dir/$<CONFIG> --check --no-save
                               --delete $<TARGET_FILE:lua_run>
                       WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
endif()

# boot_check: the game's own start (WinMain, RunApp, cTSAppFW, the COM directors, cCTGFramework) linked with no game
# image (standalone/boot_check.cpp; docs/subsystems/startup.md, "The boot gate"). Same link, aliases and zero-image-ref
# gate as lot_tick, plus the graphics libraries render_object links, since the start reaches the whole game.
add_executable(boot_check EXCLUDE_FROM_ALL standalone/boot_check.cpp standalone/unbuilt_factories.cpp
    standalone/owned_statics.cpp ${OWNED_STATICS_EXTRA} standalone/owned_graphics.cpp standalone/noimage_trap.cpp
    standalone/crash_report.cpp)
target_include_directories(boot_check PRIVATE src standalone ${TS2_GENERATED})
target_compile_options(boot_check PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/Oy;/GS->)
target_link_libraries(boot_check PRIVATE ts2core_noimage d3d9 "${TS2_DXSDK_DIR}/d3dx9.lib" "${TS2_DXSDK_DIR}/DxErr9.lib"
                      legacy_stdio_definitions)
add_dependencies(boot_check ts2ifaces ts2core_noimage_lib)
set(TS2_BOOT_CHECK_ALIASES ${CMAKE_BINARY_DIR}/$<CONFIG>/boot_check_noimage_aliases.obj)
add_custom_command(TARGET boot_check PRE_LINK
                   COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py --write-aliases ${TS2_BOOT_CHECK_ALIASES}
                           ${TS2_NOIMAGE_LIB} ${TS2_OBJECT_ROOT}/boot_check.dir/$<CONFIG>
                   WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
target_link_options(boot_check PRIVATE /SAFESEH:NO /NODEFAULTLIB:libcp.lib /NODEFAULTLIB:libc.lib)
target_link_options(boot_check PRIVATE /MAP /OPT:REF /INCREMENTAL:NO ${TS2_BOOT_CHECK_ALIASES}
                    $<$<BOOL:${TS2_NOIMAGE_FORCE}>:/FORCE:UNRESOLVED>)
if(NOT TS2_NOIMAGE_FORCE)
    add_custom_command(TARGET boot_check POST_BUILD
                       COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py
                               $<TARGET_FILE_DIR:boot_check>/boot_check.map ${TS2_OBJECT_ROOT}/ts2core.dir/$<CONFIG>
                               ${TS2_OBJECT_ROOT}/boot_check.dir/$<CONFIG> --check --no-save
                               --delete $<TARGET_FILE:boot_check>
                       WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
endif()

# boot_window: the start itself, with its window, in a game instance under local/ (standalone/boot_window.cpp; it refuses to
# run anywhere else, and tools/boot_window.ps1 starts it). Linked with /LARGEADDRESSAWARE + ASLR and checked at 0 image refs.
add_executable(boot_window EXCLUDE_FROM_ALL standalone/boot_window.cpp standalone/unbuilt_factories.cpp
    standalone/owned_statics.cpp ${OWNED_STATICS_EXTRA} standalone/owned_graphics.cpp standalone/noimage_trap.cpp
    standalone/crash_report.cpp)
target_include_directories(boot_window PRIVATE src standalone ${TS2_GENERATED})
target_compile_options(boot_window PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/Oy;/GS->)
target_link_libraries(boot_window PRIVATE ts2core_noimage d3d9 "${TS2_DXSDK_DIR}/d3dx9.lib" "${TS2_DXSDK_DIR}/DxErr9.lib"
                      legacy_stdio_definitions shell32 ole32)
add_dependencies(boot_window ts2ifaces ts2core_noimage_lib)
set(TS2_BOOT_WINDOW_ALIASES ${CMAKE_BINARY_DIR}/$<CONFIG>/boot_window_noimage_aliases.obj)
add_custom_command(TARGET boot_window PRE_LINK
                   COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py --write-aliases ${TS2_BOOT_WINDOW_ALIASES}
                           ${TS2_NOIMAGE_LIB} ${TS2_OBJECT_ROOT}/boot_window.dir/$<CONFIG>
                   WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
target_link_options(boot_window PRIVATE /LARGEADDRESSAWARE /SAFESEH:NO /NODEFAULTLIB:libcp.lib /NODEFAULTLIB:libc.lib)
target_link_options(boot_window PRIVATE /MAP /OPT:REF /INCREMENTAL:NO ${TS2_BOOT_WINDOW_ALIASES}
                    $<$<BOOL:${TS2_NOIMAGE_FORCE}>:/FORCE:UNRESOLVED>)
if(NOT TS2_NOIMAGE_FORCE)
    add_custom_command(TARGET boot_window POST_BUILD
                       COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py
                               $<TARGET_FILE_DIR:boot_window>/boot_window.map ${TS2_OBJECT_ROOT}/ts2core.dir/$<CONFIG>
                               ${TS2_OBJECT_ROOT}/boot_window.dir/$<CONFIG> --check --no-save
                               --delete $<TARGET_FILE:boot_window>
                       WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
endif()

# TS2Decomp: the game as a player runs it (standalone/ts2decomp.cpp; tools/snapshot/BUILDING.md), a windowed Win32 GUI
# executable linked with /LARGEADDRESSAWARE (4 GB address space, matching the original Sims2EP9.exe), normal ASLR and NX,
# and zero references to the original game image (enforced by noimage.py --check --delete, which deletes the exe if any
# image reference or the trap ever links in).
add_executable(TS2Decomp WIN32 EXCLUDE_FROM_ALL standalone/ts2decomp.cpp standalone/unbuilt_factories.cpp
    standalone/owned_statics.cpp ${OWNED_STATICS_EXTRA} standalone/owned_graphics.cpp standalone/noimage_trap.cpp
    standalone/crash_report.cpp)
target_include_directories(TS2Decomp PRIVATE src standalone ${TS2_GENERATED})
target_compile_options(TS2Decomp PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/Oy;/GS->)
target_link_libraries(TS2Decomp PRIVATE ts2core_noimage d3d9 "${TS2_DXSDK_DIR}/d3dx9.lib" "${TS2_DXSDK_DIR}/DxErr9.lib"
                      legacy_stdio_definitions shell32 ole32)
add_dependencies(TS2Decomp ts2ifaces ts2core_noimage_lib)
set(TS2_TS2DECOMP_ALIASES ${CMAKE_BINARY_DIR}/$<CONFIG>/TS2Decomp_noimage_aliases.obj)
add_custom_command(TARGET TS2Decomp PRE_LINK
                   COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py --write-aliases ${TS2_TS2DECOMP_ALIASES}
                           ${TS2_NOIMAGE_LIB} ${TS2_OBJECT_ROOT}/TS2Decomp.dir/$<CONFIG>
                   WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
target_link_options(TS2Decomp PRIVATE /LARGEADDRESSAWARE /SAFESEH:NO /NODEFAULTLIB:libcp.lib /NODEFAULTLIB:libc.lib
                    /MAP /OPT:REF /INCREMENTAL:NO ${TS2_TS2DECOMP_ALIASES}
                    $<$<BOOL:${TS2_NOIMAGE_FORCE}>:/FORCE:UNRESOLVED>)
if(NOT TS2_NOIMAGE_FORCE)
    add_custom_command(TARGET TS2Decomp POST_BUILD
                       COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py
                               $<TARGET_FILE_DIR:TS2Decomp>/TS2Decomp.map ${TS2_OBJECT_ROOT}/ts2core.dir/$<CONFIG>
                               ${TS2_OBJECT_ROOT}/TS2Decomp.dir/$<CONFIG> --check --no-save
                               --delete $<TARGET_FILE:TS2Decomp>
                       WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
endif()

# noimage_gates_all: every program above that links ts2core_noimage, for tools/noimage_gates.py to build in one ninja
# run. Each keeps its own alias step and post-build map check. Two links at a time: a link reads all of ts2core, and the
# steps before and after it (tools/noimage.py) run in its slot. The file lists what the target covers, so the tool can
# tell a program that is not part of it from one that is up to date.
set_property(GLOBAL APPEND PROPERTY JOB_POOLS noimage_link=2)
add_custom_target(noimage_gates_all)
get_property(targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
set(gates "")
foreach(t ${targets})
    get_target_property(libraries ${t} LINK_LIBRARIES)
    if("ts2core_noimage" IN_LIST libraries)
        add_dependencies(noimage_gates_all ${t})
        set_target_properties(${t} PROPERTIES JOB_POOL_LINK noimage_link)
        string(APPEND gates "${t}\n")
    endif()
endforeach()
file(WRITE ${CMAKE_BINARY_DIR}/noimage_gates_all.txt "${gates}")

# <program>_unmapped: the same program for finding out what a start still needs (diagnostic; no gate counts it, and it is made
# after the loop above so that noimage_gates_all doesn't build it). Where the program sends the image's symbols to the trap,
# which ends the process without a word, this one has them at the addresses they have in a hosted game, where here nothing is
# mapped: using one is an access violation that standalone/crash_report.cpp reports with its RVA. Hence the fixed base, which
# the calls' values depend on (tools/noimage.py, --write-absolutes), and no /LARGEADDRESSAWARE: with it, the process could be
# given memory at 0xa0000000.
# Links `target`, a program with the sources already on it, with `program`'s settings and with the image's symbols at those
# addresses instead of the trap.
function(ts2_link_unmapped target program)
    foreach(property INCLUDE_DIRECTORIES COMPILE_OPTIONS LINK_LIBRARIES)
        get_target_property(value ${program} ${property})
        set_target_properties(${target} PROPERTIES ${property} "${value}")
    endforeach()
    set_target_properties(${target} PROPERTIES JOB_POOL_LINK noimage_link)
    add_dependencies(${target} ts2ifaces ts2core_noimage_lib)
    set(absolutes ${CMAKE_BINARY_DIR}/$<CONFIG>/${target}_absolutes.obj)
    add_custom_command(TARGET ${target} PRE_LINK
                       COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py --write-absolutes ${absolutes}
                               --exe-base ${TS2_EXE_BASE} ${TS2_NOIMAGE_LIB} ${TS2_OBJECT_ROOT}/${target}.dir/$<CONFIG>
                       WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
    target_link_options(${target} PRIVATE /SAFESEH:NO /NODEFAULTLIB:libcp.lib /NODEFAULTLIB:libc.lib
                        /BASE:${TS2_EXE_BASE} /DYNAMICBASE:NO /FIXED /MAP /OPT:REF /INCREMENTAL:NO ${absolutes})
endfunction()
function(ts2_unmapped_twin program)
    set(twin ${program}_unmapped)
    get_target_property(sources ${program} SOURCES)
    list(REMOVE_ITEM sources standalone/noimage_trap.cpp)
    add_executable(${twin} EXCLUDE_FROM_ALL ${sources})
    ts2_link_unmapped(${twin} ${program})
endfunction()
ts2_unmapped_twin(boot_check)
ts2_unmapped_twin(boot_window)

# Binary-independent standalone golden test suites (Phase 1, docs/post-vanilla.md). Placed after noimage_gates_all so
# noimage_gates.py's fixed program list stays unchanged, and before TS2_COMPILE_CACHE so they share the compile cache.
# Each suite drops a standalone/tests/golden_<name>.cmake file calling ts2_add_golden_test(...), avoiding CMakeLists.txt
# merge conflicts across parallel lanes. Every golden test binary enforces 0 live image refs via noimage.py --check.
function(ts2_add_golden_test name)
    cmake_parse_arguments(GT "GRAPHICS" "" "" ${ARGN})
    set(extra_srcs "")
    if(GT_GRAPHICS)
        list(APPEND extra_srcs standalone/owned_graphics.cpp)
    endif()
    add_executable(${name} EXCLUDE_FROM_ALL ${GT_UNPARSED_ARGUMENTS} standalone/owned_statics.cpp ${OWNED_STATICS_EXTRA}
                   ${extra_srcs} standalone/noimage_trap.cpp standalone/crash_report.cpp)
    target_include_directories(${name} PRIVATE src standalone ${TS2_GENERATED})
    target_compile_options(${name} PRIVATE $<$<CONFIG:Release,RelWithDebInfo>:/Oy;/GS->)
    target_link_libraries(${name} PRIVATE ts2core_noimage)
    if(GT_GRAPHICS)
        target_link_libraries(${name} PRIVATE d3d9 "${TS2_DXSDK_DIR}/d3dx9.lib" "${TS2_DXSDK_DIR}/DxErr9.lib"
                              legacy_stdio_definitions)
        target_link_options(${name} PRIVATE /SAFESEH:NO /NODEFAULTLIB:libcp.lib /NODEFAULTLIB:libc.lib)
    endif()
    set_target_properties(${name} PROPERTIES JOB_POOL_LINK noimage_link)
    add_dependencies(${name} ts2ifaces ts2core_noimage_lib)
    set(aliases ${CMAKE_BINARY_DIR}/$<CONFIG>/${name}_noimage_aliases.obj)
    add_custom_command(TARGET ${name} PRE_LINK
                       COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py --write-aliases ${aliases}
                               ${TS2_NOIMAGE_LIB} ${TS2_OBJECT_ROOT}/${name}.dir/$<CONFIG>
                       WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
    target_link_options(${name} PRIVATE /MAP /OPT:REF /INCREMENTAL:NO ${aliases})
    add_custom_command(TARGET ${name} POST_BUILD
                       COMMAND ${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/noimage.py
                               $<TARGET_FILE_DIR:${name}>/${name}.map ${TS2_OBJECT_ROOT}/ts2core.dir/$<CONFIG>
                               ${TS2_OBJECT_ROOT}/${name}.dir/$<CONFIG> --check --no-save
                               --delete $<TARGET_FILE:${name}>
                       WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
endfunction()
file(GLOB TS2_GOLDEN_TESTS CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/standalone/tests/*.cmake")
foreach(_gt ${TS2_GOLDEN_TESTS})
    include("${_gt}")
endforeach()

# Shared compile cache for new Ninja trees (docs/lane/brief.md; Invoke-Build passes both variables). A fresh worktree
# takes the objects another checkout already compiled, with everything that is in an object's content in the key
# (compiler, flags, every header, the source). ccache's hash_dir=false and base_dir leave the checkout's path out of
# the key, so what is compiled must not depend on that path, and two things do:
# - cl hashes the source's full path into anonymous-namespace names (?A0x12345678), which reach the image through RTTI.
#   /d1trimfile takes the checkout off that path (in such a tree only); ignore_options keeps the root itself out of the
#   key.
# - __FILE__, __builtin_FILE() and std::source_location hold the path too (the test runner's messages and file filter,
#   slot traces). /d1trimfile makes them relative to the checkout as well, so the difftest runner is cached like the
#   rest: its messages name tests\<file>.cpp, its -Filter takes the file's stem as before, and the one test that opens a
#   file by its source's path gets the folder from a definition of its own (TS2_TESTS_DIR, above). Without its PCH in
#   such a tree (above), since ccache can't share PCH objects.
# - CMake defines CMAKE_INTDIR as the configuration's name for every file; no source of ours reads it
#   (tools/tests/test_compile_cache.py). Out of the key, a coverage build's RelWithDebInfo object without /Z7 is a direct
#   hit on the Release one; in it, ccache had to preprocess each file to see that they are the same (lane 261224zr).
# max_size: the command line's value is the one ccache keeps the cache to (`ccache -s` shows the conf file's or the 5 GiB
# default, not this). Keep this matched with local/compile-cache/ccache.conf (64G): raised from 24G on 2026-12-25 after
# 10 concurrent worktrees + build-cov /Z7 objects filled 24G to 99.93% (12k+ cleanups, 14.2% miss rate) with 251 GB free.
if(TS2_COMPILE_CACHE)
    set(launcher ${TS2_COMPILE_CACHE} cache_dir=${TS2_COMPILE_CACHE_DIR} base_dir=${CMAKE_SOURCE_DIR} hash_dir=false
                 max_size=64G "ignore_options=/d1trimfile:${CMAKE_SOURCE_DIR}/ -DCMAKE_INTDIR=*")
    get_property(targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
    foreach(t ${targets})
        get_target_property(type ${t} TYPE)
        if(type MATCHES "^(EXECUTABLE|STATIC_LIBRARY|SHARED_LIBRARY|OBJECT_LIBRARY)$")
            set_target_properties(${t} PROPERTIES CXX_COMPILER_LAUNCHER "${launcher}" C_COMPILER_LAUNCHER "${launcher}")
            target_compile_options(${t} PRIVATE $<$<COMPILE_LANGUAGE:C,CXX>:/d1trimfile:${CMAKE_SOURCE_DIR}/>)
        endif()
    endforeach()
    # ccache hands cl the source as ..\tests\x.cpp (base_dir), CCACHE_DISABLE=1 as the full path: trimming ..\ too gives
    # the runner's __FILE__ strings as tests\x.cpp both ways, so a bypassed compile makes the cached object (the
    # objects compared equal, lane 261130j). This trim is in the key (ignore_options names only the root's).
    target_compile_options(difftest PRIVATE $<$<COMPILE_LANGUAGE:C,CXX>:/d1trimfile:../>)
endif()
