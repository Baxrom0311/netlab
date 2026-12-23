cmake_minimum_required(VERSION 3.25)
project(netlab_sim VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(NETLAB_SANITIZE "ASan+UBSan" ON)
option(NETLAB_TSAN "ThreadSanitizer (use with NETLAB_SANITIZE=OFF)" OFF)

add_library(netlab_warnings INTERFACE)
target_compile_options(netlab_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror)
if(NETLAB_TSAN)
  target_compile_options(netlab_warnings INTERFACE -fsanitize=thread -g)
  target_link_options(netlab_warnings INTERFACE -fsanitize=thread)
elseif(NETLAB_SANITIZE)
  target_compile_options(netlab_warnings INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
  target_link_options(netlab_warnings INTERFACE -fsanitize=address,undefined)
endif()

include(FetchContent)
# `-DFETCHCONTENT_SOURCE_DIR_CATCH2=<dir>/catch2-src` (and _FLATBUFFERS, _NLOHMANN_JSON) point a
# build tree at one shared clone, so N trees share one copy of the sources and each keeps its own
# objects. NOT defaulted to a path here: a default under $ENV{HOME} is exactly the machine-specific
# assumption this file avoids. Measured on the development machine on 2026-12-21: 29 build trees
# held 29 copies of the same three dependencies, 9577 MB, where one copy is 56 MB.
# Do NOT share with `-DFETCHCONTENT_BASE_DIR=<dir>`: that shares `<dir>/catch2-build` as well, and
# two trees of different compilers then write the same libCatch2d.a (measured 2026-12-22).
#
# FIND_PACKAGE_ARGS makes FetchContent try find_package() FIRST and clone only if that fails, so a
# machine with Catch2 installed -- or with no network at all -- configures. Without it the
# configure cannot start without reaching github.com: on 2026-12-21 a build here died after three
# clone attempts for a dependency that was already in another build directory on the same disk.
# Requires CMake 3.24; this project requires 3.25.
# Catch2's own POSIX signal handler is switched off. With it on, a crashing test is reported
# wrongly under ASan: Catch2 catches the signal first and re-raises it, so ASan prints
# `SEGV on unknown address 0x03e8<pid>` -- si_uid/si_pid of the raise -- instead of the fault
# address (measured 2026-12-22 with a test that writes to a known address; five real one-off
# crashes that day were unreadable for this reason). What is lost: on a fatal signal Catch2 no
# longer prints the name of the running test case and its totals. Under ASan the stack names the
# test's file and line; in a build with no sanitizer only ctest's "which binary" remains.
# Has no effect when find_package() supplies a prebuilt Catch2.
set(CATCH_CONFIG_NO_POSIX_SIGNALS ON CACHE BOOL "Catch2 does not install signal handlers" FORCE)
FetchContent_Declare(Catch2
  GIT_REPOSITORY https://github.com/catchorg/Catch2.git
  GIT_TAG v3.7.1
  GIT_SHALLOW ON
  FIND_PACKAGE_ARGS 3.7 NAMES Catch2)
FetchContent_MakeAvailable(Catch2)
enable_testing()

# Test-only helpers shared by more than one module's suite. Header-only and INTERFACE, so it is
# linked into test executables and never into a product library. See testing/include/netlab/
# testing/bytes.hpp for why comparing byte vectors needs one.
add_library(netlab_testing INTERFACE)
target_include_directories(netlab_testing INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/testing/include)

# Isolated third-party libraries (sim/third_party/CMakeLists.txt). Before the modules, which link them.
add_subdirectory(third_party)

# Every directory modules/<name>/ with a CMakeLists.txt is auto-added (alphabetical).
# Convention: each module defines library `netlab_<name>` and test exe `netlab_<name>_tests`.
file(GLOB NETLAB_MODULES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/modules ${CMAKE_CURRENT_SOURCE_DIR}/modules/*)
list(SORT NETLAB_MODULES)
foreach(m ${NETLAB_MODULES})
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/modules/${m}/CMakeLists.txt)
    add_subdirectory(modules/${m})
  endif()
endforeach()

# The desktop interface is a layer above the modules, not one of them, so it is added by name
# rather than swept up by the glob above: nothing under modules/ may depend on it, and it is the
# only part of the tree allowed to depend on anything outside the standard library.
add_subdirectory(ui)
