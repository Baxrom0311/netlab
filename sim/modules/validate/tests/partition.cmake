# The ctest entries that share netlab_validate_tests select every test case exactly once.
#   -DNETLAB_VALIDATE_TESTS=<binary> -DNETLAB_SPECS=<spec>|<spec>|...
# Lists the cases of the whole binary and of each specification (Catch2 `--list-tests --verbosity
# quiet` prints one name per line, hidden cases excluded in both) and fails on a case that no
# specification selects or that more than one does. See ../CMakeLists.txt for why it exists.
foreach(v NETLAB_VALIDATE_TESTS NETLAB_SPECS)
  if(NOT DEFINED ${v})
    message(FATAL_ERROR "${v} is not set")
  endif()
endforeach()

function(list_cases out)
  execute_process(
    COMMAND "${NETLAB_VALIDATE_TESTS}" ${ARGN} --list-tests --verbosity quiet
    OUTPUT_VARIABLE text
    ERROR_VARIABLE err
    RESULT_VARIABLE rc)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "listing '${ARGN}' failed (${rc}):\n${err}")
  endif()
  # A case name may hold a semicolon or a bracket; neither may split or nest a CMake list.
  string(REPLACE ";" "<semicolon>" text "${text}")
  string(REPLACE "[" "<lb>" text "${text}")
  string(REPLACE "]" "<rb>" text "${text}")
  string(REGEX REPLACE "\r?\n" ";" names "${text}")
  list(REMOVE_ITEM names "")
  set(${out} "${names}" PARENT_SCOPE)
endfunction()

list_cases(all)
list(LENGTH all n_all)
if(n_all EQUAL 0)
  message(FATAL_ERROR "the binary lists no test cases at all")
endif()
set(sorted_all "${all}")
list(SORT sorted_all)
set(unique_all "${sorted_all}")
list(REMOVE_DUPLICATES unique_all)
list(LENGTH unique_all n_unique)
if(NOT n_unique EQUAL n_all)
  message(FATAL_ERROR "two test cases share a name (${n_all} listed, ${n_unique} distinct): the partition cannot be checked by name")
endif()

string(REPLACE "|" ";" specs "${NETLAB_SPECS}")
set(selected)
set(report)
foreach(spec IN LISTS specs)
  # The specification is passed as ONE argument; the brackets in it are not a CMake list.
  string(REPLACE "[" "<lb>" key "${spec}")
  string(REPLACE "]" "<rb>" key "${key}")
  execute_process(
    COMMAND "${NETLAB_VALIDATE_TESTS}" "${spec}" --list-tests --verbosity quiet
    OUTPUT_VARIABLE text
    RESULT_VARIABLE rc)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "listing '${spec}' failed (${rc})")
  endif()
  string(REPLACE ";" "<semicolon>" text "${text}")
  string(REPLACE "[" "<lb>" text "${text}")
  string(REPLACE "]" "<rb>" text "${text}")
  string(REGEX REPLACE "\r?\n" ";" part "${text}")
  list(REMOVE_ITEM part "")
  list(LENGTH part n_part)
  if(n_part EQUAL 0)
    message(FATAL_ERROR "the specification '${spec}' selects no test case: its ctest entry would pass on nothing")
  endif()
  string(APPEND report "  ${n_part} by ${spec}\n")
  list(APPEND selected ${part})
endforeach()

set(problems)
foreach(name IN LISTS all)
  set(count 0)
  foreach(s IN LISTS selected)
    if(s STREQUAL name)
      math(EXPR count "${count} + 1")
    endif()
  endforeach()
  if(NOT count EQUAL 1)
    string(APPEND problems "  selected ${count} times: ${name}\n")
  endif()
endforeach()
list(LENGTH selected n_selected)
if(problems OR NOT n_selected EQUAL n_all)
  message(FATAL_ERROR
    "the ctest entries do not partition netlab_validate_tests: ${n_all} cases, ${n_selected} selections\n${report}${problems}")
endif()
message(STATUS "${n_all} test cases, each selected by exactly one of the specifications:\n${report}")
