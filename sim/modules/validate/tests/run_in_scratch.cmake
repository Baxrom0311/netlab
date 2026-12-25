# Runs one test program with its temporary directory in a scratch directory of its own, and removes
# that directory afterwards whatever the program did.
#   -DNETLAB_PROGRAM=<binary> [-DNETLAB_ARGS=<arg>|<arg>|...] [-DNETLAB_MIN_FREE_KB=<n>]
#
# WHY. netlab_validate_tests writes a run directory per simulated seed and reads it back: little
# data, many small files. On a machine whose disk is busy that is where its wall time went -
# measured 2026-12-23 with eight builds sharing one NVMe (/proc/pressure/io "some" 46 to 72 %): the
# four entries took 37.5, 159.3 and 94.2 s on the disk against 19.2, 58.9 and 46.9 s in memory for
# the same CPU time, and in memory the wall time equalled user + system time in every one. The
# figures and how they were taken are in sim/docs/validation.md.
#
# WHERE. In this order:
#   1. $NETLAB_TEST_SCRATCH, if set: the caller decides, and nothing is checked.
#   2. /dev/shm, if it is a directory that can be written and has at least NETLAB_MIN_FREE_KB free
#      (default 262144, 256 MiB). The largest any entry held at once was 24 132 kB, so the default
#      is ten times the need. Pages written there are charged to the writing process's memory,
#      which is why the need was measured before this was made the default and why the directory
#      is removed below rather than left to the tests.
#   3. Otherwise wherever the environment already points ($TMPDIR, or the system's default): the
#      behaviour before this file existed. A machine with no /dev/shm loses nothing but the speed.
# The program is told through TMPDIR, which is what std::filesystem::temp_directory_path() reads
# and the only way these tests choose a location.
#
# WHAT IT DOES NOT CHANGE. The program, its arguments and its exit status: a non-zero status, a
# signal or a failure to start fails this script with the status in the message.
if(NOT DEFINED NETLAB_PROGRAM)
  message(FATAL_ERROR "NETLAB_PROGRAM is not set")
endif()
if(NOT DEFINED NETLAB_MIN_FREE_KB)
  set(NETLAB_MIN_FREE_KB 262144)
endif()
set(args)
if(DEFINED NETLAB_ARGS)
  # Split on '|' by hand: a Catch2 specification holds brackets, which must not meet a CMake list.
  set(rest "${NETLAB_ARGS}")
  while(NOT rest STREQUAL "")
    string(FIND "${rest}" "|" bar)
    if(bar EQUAL -1)
      set(one "${rest}")
      set(rest "")
    else()
      string(SUBSTRING "${rest}" 0 ${bar} one)
      math(EXPR after "${bar} + 1")
      string(SUBSTRING "${rest}" ${after} -1 rest)
    endif()
    string(REPLACE "[" "<lb>" one "${one}")
    string(REPLACE "]" "<rb>" one "${one}")
    list(APPEND args "${one}")
  endwhile()
endif()

set(base "")
set(why "")
if(DEFINED ENV{NETLAB_TEST_SCRATCH} AND NOT "$ENV{NETLAB_TEST_SCRATCH}" STREQUAL "")
  set(base "$ENV{NETLAB_TEST_SCRATCH}")
  set(why "NETLAB_TEST_SCRATCH")
elseif(IS_DIRECTORY /dev/shm)
  execute_process(COMMAND df -Pk /dev/shm OUTPUT_VARIABLE df_out RESULT_VARIABLE df_rc ERROR_QUIET)
  set(free_kb -1)
  if(df_rc EQUAL 0 AND df_out MATCHES "\n[^\n]*[ \t]+[0-9]+[ \t]+[0-9]+[ \t]+([0-9]+)[ \t]+[0-9]+%")
    set(free_kb ${CMAKE_MATCH_1})
  endif()
  if(free_kb LESS NETLAB_MIN_FREE_KB)
    set(why "/dev/shm has ${free_kb} kB free, under the ${NETLAB_MIN_FREE_KB} kB asked for")
  else()
    set(base /dev/shm)
    set(why "/dev/shm, ${free_kb} kB free")
  endif()
else()
  set(why "no /dev/shm on this machine")
endif()

set(scratch "")
if(NOT base STREQUAL "")
  string(RANDOM LENGTH 12 token)
  set(scratch "${base}/netlab-test-scratch-${token}")
  file(MAKE_DIRECTORY "${scratch}")
  if(NOT IS_DIRECTORY "${scratch}")
    set(why "${base} could not be written")
    set(scratch "")
  else()
    # Writable is tested by writing: a read-only /dev/shm still lets a directory entry be listed.
    file(WRITE "${scratch}/.probe" "x")
    if(NOT EXISTS "${scratch}/.probe")
      file(REMOVE_RECURSE "${scratch}")
      set(why "${base} could not be written")
      set(scratch "")
    else()
      file(REMOVE "${scratch}/.probe")
    endif()
  endif()
endif()

set(run_args)
foreach(a IN LISTS args)
  string(REPLACE "<lb>" "[" a "${a}")
  string(REPLACE "<rb>" "]" a "${a}")
  list(APPEND run_args "${a}")
endforeach()

if(scratch STREQUAL "")
  message(STATUS "scratch: the environment's own temporary directory (${why})")
  execute_process(COMMAND "${NETLAB_PROGRAM}" ${run_args} RESULT_VARIABLE rc)
else()
  message(STATUS "scratch: ${scratch} (${why})")
  execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "TMPDIR=${scratch}" "${NETLAB_PROGRAM}" ${run_args}
    RESULT_VARIABLE rc)
  file(REMOVE_RECURSE "${scratch}")
  if(EXISTS "${scratch}")
    message(WARNING "scratch: ${scratch} could not be removed")
  endif()
endif()
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "${NETLAB_PROGRAM} ${NETLAB_ARGS}: ${rc}")
endif()
