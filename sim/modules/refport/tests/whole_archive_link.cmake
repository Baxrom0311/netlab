# PROVENANCE: ours. Requires every object in libnetlab_refport to resolve, not just the ones some
# test happens to pull in.
#
# Why this exists. A static archive contributes an object only when a symbol in it is wanted, so a
# reference file can be compiled into this library, carry an undefined symbol, and never make the
# link fail -- the linker simply leaves it out. That happened on 2026-12-21 with
# ref/src/oms_pkt_analyzer.ex.c and inet_address_to_nodename: every test binary linked, and `nm`
# found the symbol nowhere at all. "It links" is therefore not evidence about a ported file, and
# this turns the measurement that IS evidence into a gate.
foreach(var NETLAB_CXX NETLAB_ARCHIVE NETLAB_LIBS)
  if(NOT DEFINED ${var})
    message(FATAL_ERROR "${var} is not set")
  endif()
endforeach()

string(REPLACE "|" ";" libs "${NETLAB_LIBS}")

execute_process(
  COMMAND "${NETLAB_CXX}" -o /dev/null
          -Wl,--whole-archive "${NETLAB_ARCHIVE}" -Wl,--no-whole-archive
          ${libs} -fsanitize=address,undefined
  OUTPUT_VARIABLE out
  ERROR_VARIABLE err
  RESULT_VARIABLE result)
set(all "${out}${err}")

# There is no main in any of these, so exactly that one symbol is expected and nothing else.
string(REGEX MATCHALL "undefined reference to [`']([A-Za-z0-9_:]+)" refs "${all}")
set(unexpected "")
foreach(r ${refs})
  string(REGEX REPLACE "^undefined reference to [`']" "" sym "${r}")
  if(NOT sym STREQUAL "main")
    list(APPEND unexpected "${sym}")
  endif()
endforeach()
list(REMOVE_DUPLICATES unexpected)

if(unexpected)
  message(FATAL_ERROR
    "every object of the refport archive must resolve; these do not:\n  ${unexpected}\n\n${all}")
endif()

# And the check must not pass by the link having succeeded for some other reason: with no main
# there is always an error, so a zero result means the command did not do what this test thinks.
if(result STREQUAL "0")
  message(FATAL_ERROR "the link returned 0 with no main; this gate is not measuring what it thinks.\n${all}")
endif()

# The missing main must be the ONLY thing wrong. Reading just the undefined references and then
# accepting any non-zero result is how the first version of this gate passed on 2026-12-21 while the
# link was failing for a different reason entirely: ref/src/oms_pr.ex.c and src/ref_ip_support.cpp
# defined the same five oms_pr_* procedures, and the full build -- not this gate, and not
# netlab_refport_tests, which linked and passed with both present -- is what reported it. Any
# diagnostic line that is not about main fails here now.
string(REPLACE "\n" ";" lines "${all}")
set(noise "")
foreach(line ${lines})
  # The driver's own summary line is not noise: the missing main always produces one, and the two
  # compilers word it differently -- GCC's is `collect2: error: ld returned 1 exit status` and
  # Clang's is `clang++: error: linker command failed with exit code 1`. Matching only GCC's made
  # this gate FAIL under Clang on 2026-12-21, in the first Clang run it ever had, with its own
  # message quoting that line as the only thing it had to complain about. That is finding K45's
  # class one level up: a check written against one toolchain's wording. Anything else that says
  # error, warning, multiple definition or undefined and does not name main is noise.
  if(line MATCHES "(error|warning|multiple definition|undefined)"
     AND NOT line MATCHES "main"
     AND NOT line MATCHES "collect2: error: ld returned"
     AND NOT line MATCHES "error: linker command failed")
    list(APPEND noise "${line}")
  endif()
endforeach()
if(noise)
  message(FATAL_ERROR
    "the link of the whole refport archive must report nothing but the missing main; it reported:\n"
    "  ${noise}")
endif()

message(STATUS "every object in the refport archive resolves; only `main` is undefined")
