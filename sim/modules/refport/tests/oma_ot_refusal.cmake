# PROVENANCE: ours. Runs the one test case in this module that is meant to abort, and requires the
# abort to name the procedure it refused.
#
# It cannot be an ordinary add_test with PASS_REGULAR_EXPRESSION: a process that dies from SIGABRT
# is reported by ctest as "Subprocess aborted" whatever its output says, so the regular expression
# never gets to decide. Here the death is expected and the MESSAGE is the verdict.
if(NOT DEFINED NETLAB_REFPORT_TESTS)
  message(FATAL_ERROR "NETLAB_REFPORT_TESTS is not set")
endif()

execute_process(
  COMMAND "${NETLAB_REFPORT_TESTS}" "[.ot_abort]"
  OUTPUT_VARIABLE out
  ERROR_VARIABLE err
  RESULT_VARIABLE result)
set(all "${out}${err}")

if(NOT all MATCHES "reference code called Oma_Ot_Writer_Open, which this product has no analogue for")
  message(FATAL_ERROR
    "the Oma_Ot_* refusal did not name itself.\nresult: ${result}\noutput:\n${all}")
endif()

# A refusal that returned rather than stopped would be the silent no-op sim/AGENTS.md section 7
# forbids, so the test also requires that the process did NOT exit normally.
if(result STREQUAL "0")
  message(FATAL_ERROR "the process exited 0; the refusal printed but did not abort.\n${all}")
endif()

message(STATUS "Oma_Ot_Writer_Open aborted in its own name; result: ${result}")
