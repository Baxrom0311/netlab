cmake_minimum_required(VERSION 3.25)
project(netlab_sim VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ASan+UBSan: on by default for the development build -- Debug, or no build type at all -- and off
# by default for Release, RelWithDebInfo and MinSizeRel. An explicit -DNETLAB_SANITIZE=ON or =OFF
# always wins. Until 2026-12-26 the default was ON for every build type, so a plain
# `-DCMAKE_BUILD_TYPE=Release` built ASan at -O3, which GCC 15.2 failed under -Werror on 15 objects
# in a fresh Release tree on 2026-12-26 (std::variant maybe-uninitialized in four formats.cpp,
# packet's test_pool and bench_pool, six reference C files' stringop and format-overflow warnings)
# that the intended optimised build, sanitizers off, compiles clean. Like any option(), the value is cached on the first configure:
# changing CMAKE_BUILD_TYPE in an existing tree does not change it -- pass -DNETLAB_SANITIZE= then.
string(TOUPPER "${CMAKE_BUILD_TYPE}" _netlab_build_type)
if(_netlab_build_type STREQUAL "" OR _netlab_build_type STREQUAL "DEBUG")
  set(_netlab_sanitize_default ON)
else()
  set(_netlab_sanitize_default OFF)
endif()
option(NETLAB_SANITIZE "ASan+UBSan (default: ON for Debug or no build type, OFF otherwise)" ${_netlab_sanitize_default})
message(STATUS "netlab: CMAKE_BUILD_TYPE='${CMAKE_BUILD_TYPE}', NETLAB_SANITIZE=${NETLAB_SANITIZE}")
option(NETLAB_TSAN "ThreadSanitizer (use with NETLAB_SANITIZE=OFF)" OFF)

# Floating-point contraction is off, for every target, the vendored and fetched ones included.
# Determinism is bit-identical results, and a contracted `a * b + c` is one rounding where the
# source says two. Clang contracts within an expression by default (-ffp-contract=on) and, when
# it can evaluate the operands at compile time, folds the contraction FUSED even on an x86-64
# target with no FMA instruction -- so the same expression gave a different last bit in a
# Clang -O3 build than in a Clang -O0 one, or than at a call site it could not fold. Finding T23
# (sim/docs/kernel.md, "Determinism guarantees / caveats"), measured 2026-12-24, Clang 21.1.8:
# `(sq / n) - (avg * avg)` over five constants, 0x1.528f5c28f5c27p+0 folded against
# 0x1.528f5c28f5c28p+0 at run time, which failed refport/tests/test_oms_stat_support.cpp:75-76
# in the Clang Release build alone. The five lines that show it, and how to run them, are
# sim/tools/audit/fp_contract_fold.cpp: clang++ -O3 prints DIFFER, and -O0, -O3 with this flag
# and g++ -O3 print same. GCC 15 does not fold fused and on this target has nothing to contract
# to, so for GCC this changes nothing.
add_compile_options(-ffp-contract=off)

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

# Everything `ctest -L "long|agreement"` runs. Build this target before the Release gate: the
# long gates and the build-agreement test are run from a Release tree (sim/docs/validation.md,
# section 7.3), and a tree in which only what they need is built is enough for them. Added
# 2026-12-31 with the first long gate that is not netlab-validate's, the BBR fairness sweep
# (modules/tcp/CMakeLists.txt). A new test given the label `long`, `agreement` or `extended` adds its
# binary here. `extended` (2027-01-01): the two 720 s WLAN-11e tests (modules/validate/CMakeLists.txt)
# run from netlab_wlan_11e_tests, which netlab-validate does not build, so `-L extended` in a tree
# built with only netlab-validate reported them Not Run. netlab_device_coverage_tests (2027-01-02):
# netlab_bulk_census_det_sweep (`extended`, modules/refport/CMakeLists.txt) drives bulk_import.py
# measure, which reads that executable's link line from build.ninja, runs nm over every archive on
# it and runs the executable for the registry; in a tree built with only the targets above the
# module archives were absent and the test failed in 0.2 s (`nm failed on .../libnetlab_arp.a`).
# `extended` (2027-01-02): the DCTCP determinism matrix, netlab_tcp_dctcp_determinism_extended, from
# netlab_tcp_tests.
# netlab_attr_sweep_tests (2027-01-02): netlab_validate_builder_guard (`extended`,
# modules/validate/CMakeLists.txt) runs its hidden dump of every attribute the case builders set.
add_custom_target(netlab-gates)
add_dependencies(netlab-gates netlab-validate netlab_tcp_tests netlab_wlan_11e_tests netlab_device_coverage_tests
                 netlab_attr_sweep_tests)

# START THE LONGEST TESTS FIRST (2026-12-23). A fresh build tree has no
# Testing/Temporary/CTestCostData.txt, so `ctest -j` starts tests in the order they were added, and
# several of the longest come last. MEASURED in one full run that day (GCC 15.2 Debug + ASan/UBSan,
# `ctest -j 6`, load 40-70, the QUIC staging tree): the collisions case started as test 77 of 80 and
# ran 2442.56 s largely on its own after the rest had finished; the whole run took 4668.75 s.
# COST changes only the order in which ctest STARTS tests -- never what a test runs or asserts -- and
# ctest replaces these figures with its own once a tree has run. They are that run's seconds,
# rounded. Each row names the module directory that adds the test; a test that does not exist
# in this configuration is skipped.
# ONE ROW IS FROM A LATER RUN: the collisions case, 3357 s in the full run of 2026-12-24 at
# `ed2e9ef9` (GCC 15.2 Debug + ASan/UBSan, `ctest -j 6`, load falling from 50 to 10), the first
# on the tip after the kernel's order of one instant became the reference's (finding K72).
set(NETLAB_TEST_COSTS
    tcp netlab_tcp_cc_oracle 2480
    validate netlab_validate_case_eth_coax_collisions 3360
    model netlab_device_coverage_tests 1930
    quic netlab_quic_oracle 1780
    refport netlab_refport_flow_gate_cxx 990
    validate netlab_validate_suite_eth-coax-bus-csmacd 980
    wireless netlab_wireless_tests 870
    validate netlab_validate_suite_eth-switched-lan 760
    validate netlab_validate_suite_mm1-queue 480
    validate netlab_validate_suite_ip-forward-chain 340
    validate netlab_validate_suite_aloha-bus-collisions 330)
list(LENGTH NETLAB_TEST_COSTS _netlab_cost_len)
math(EXPR _netlab_cost_last "${_netlab_cost_len} - 1")
foreach(_i RANGE 0 ${_netlab_cost_last} 3)
  math(EXPR _j "${_i} + 1")
  math(EXPR _k "${_i} + 2")
  list(GET NETLAB_TEST_COSTS ${_i} _mod)
  list(GET NETLAB_TEST_COSTS ${_j} _test)
  list(GET NETLAB_TEST_COSTS ${_k} _cost)
  set(_dir "${CMAKE_CURRENT_SOURCE_DIR}/modules/${_mod}")
  if(IS_DIRECTORY "${_dir}")
    get_property(_tests DIRECTORY "${_dir}" PROPERTY TESTS)
    if("${_test}" IN_LIST _tests)
      set_tests_properties(${_test} DIRECTORY "${_dir}" PROPERTIES COST ${_cost})
    endif()
  endif()
endforeach()
