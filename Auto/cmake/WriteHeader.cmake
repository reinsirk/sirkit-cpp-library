# SPDX-License-Identifier: CC0-1.0
# Publish only a complete header, even if recovery fails after printing part of it.
set(temp "${output}.tmp")
execute_process(COMMAND "${generator}" OUTPUT_FILE "${temp}" RESULT_VARIABLE status)
if(NOT status STREQUAL "0")
    file(REMOVE "${temp}")
    message(FATAL_ERROR "${generator} failed (${status})")
endif()
file(SIZE "${temp}" bytes)
if(bytes EQUAL 0)
    file(REMOVE "${temp}")
    message(FATAL_ERROR "${generator} produced an empty header")
endif()
file(RENAME "${temp}" "${output}")
