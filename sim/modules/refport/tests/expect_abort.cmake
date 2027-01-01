# PROVENANCE: ours. Runs one hidden test case that is meant to abort and requires the abort to
# name the procedure that refused. The same shape as oma_ot_refusal.cmake, with the case and the
# message as arguments: -DNETLAB_REFPORT_TESTS=<binary> -DNETLAB_CASE=<tag> -DNETLAB_MESSAGE=<text>.
foreach(v NETLAB_REFPORT_TESTS NETLAB_CASE NETLAB_MESSAGE)
  if(NOT DEFINED ${v})
    message(FATAL_ERROR "${v} is not set")
  endif()
endforeach()

execute_process(
  COMMAND "${NETLAB_REFPORT_TESTS}" "${NETLAB_CASE}"
  OUTPUT_VARIABLE out
  ERROR_VARIABLE err
  RESULT_VARIABLE result)
set(all "${out}${err}")

# -DNETLAB_MESSAGE_IS_PREFIX=1: the message is the start of the refusal's text (for a reason that
# holds a `;`, which a ctest argument cannot carry intact, or one that goes on to name the modules
# of a particular layout, as the refusal of a confined model in two partitions does since
# 2026-12-31; sim/docs/process.md 8.3c).
if(NETLAB_MESSAGE_IS_PREFIX)
  string(FIND "${all}" "reference code called ${NETLAB_MESSAGE}" at)
else()
  string(FIND "${all}" "reference code called ${NETLAB_MESSAGE}, which this product has no analogue for" at)
endif()
if(at EQUAL -1)
  message(FATAL_ERROR
    "the refusal did not name '${NETLAB_MESSAGE}'.\nresult: ${result}\noutput:\n${all}")
endif()
if(result STREQUAL "0")
  message(FATAL_ERROR "the process exited 0; the refusal printed but did not abort.\n${all}")
endif()
message(STATUS "'${NETLAB_MESSAGE}' aborted in its own name; result: ${result}")
