# ts2drtrace: the DynamoRIO client (drtrace.c) and its self-test program (selftest.cpp). Not part of the main build:
# tools/drtrace/build.ps1 configures it into build-drtrace/ with DynamoRIO's cmake package (local/tools/dynamorio) and
# our MSVC 14.40 Win32 toolchain.
cmake_minimum_required(VERSION 3.14)
project(ts2drtrace C CXX)

find_package(DynamoRIO REQUIRED)
add_library(ts2drtrace SHARED drtrace.c)
configure_DynamoRIO_client(ts2drtrace)

# A small 32-bit program with known virtual and function-pointer calls (tools/drtrace/selftest.ps1).
add_executable(drtrace_selftest selftest.cpp)
target_compile_options(drtrace_selftest PRIVATE /O2 /GR-)
