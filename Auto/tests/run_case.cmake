# SPDX-License-Identifier: CC0-1.0
set(base "${CMAKE_CURRENT_LIST_DIR}/cases/${name}")
file(READ "${base}.out" expected)
execute_process(COMMAND "${runner}" "${name}" INPUT_FILE "${base}.in"
                OUTPUT_VARIABLE actual RESULT_VARIABLE status)
if(NOT status STREQUAL "0")
    message(FATAL_ERROR "${name}.in: runner exited with ${status}")
endif()
string(REPLACE "\r\n" "\n" expected "${expected}")
string(REPLACE "\r\n" "\n" actual "${actual}")
if(expected STREQUAL "" OR NOT actual STREQUAL expected)
    message(FATAL_ERROR "${name}.in\nExpected:\n${expected}\nActual:\n${actual}")
endif()
