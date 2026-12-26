# SPDX-License-Identifier: CC0-1.0
cmake_minimum_required(VERSION 3.16)

# Only expand the generated header. Keep the user's other includes intact.
file(READ "${solution}" main)
file(READ "${header}" body)
get_filename_component(filename "${header}" NAME)
string(REPLACE "." "[.]" pattern "${filename}")
set(directive "(^|\n)[ \t]*#[ \t]*include[ \t]*\"${pattern}\"[ \t]*(//[^\n]*)?(\n|$)")
string(REGEX MATCH "${directive}" include_line "${main}")
if(NOT include_line)
    message(FATAL_ERROR "Expected #include \"${filename}\" in ${solution}")
endif()
# Do not pass generated C++ as a regex replacement: it can contain backslashes.
string(REGEX REPLACE "(^|\n)[ \t]*#[ \t]*pragma[ \t]+once[ \t]*(\n|$)" "\n" body "${body}")
string(REPLACE "${include_line}" "\n${body}\n" combined "${main}")
file(WRITE "${output}.tmp" "${combined}")
file(RENAME "${output}.tmp" "${output}")
