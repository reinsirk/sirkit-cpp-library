# SPDX-License-Identifier: CC0-1.0
include_guard(GLOBAL)

get_filename_component(_sirkit_auto_dir "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
get_filename_component(_sirkit_root "${_sirkit_auto_dir}/.." ABSOLUTE)
# The editable sibling tree shares the template project's ACL settings.
if(SIRKIT_TEMPLATE_PARENT MATCHES "/work$" AND EXISTS "${SIRKIT_TEMPLATE_PARENT}/../template/CMakeLists.txt")
    get_filename_component(SIRKIT_TEMPLATE_PARENT "${SIRKIT_TEMPLATE_PARENT}/../template" ABSOLUTE)
endif()

# Cache only explicit overrides in a standalone template. Inherited paths
# must follow later changes to the parent, including after reconfiguration.
set(_acl_default "$ENV{ACL_ROOT}")
if(SIRKIT_TEMPLATE_PARENT)
    set(_acl_default "")
endif()
set(ACL_ROOT "${_acl_default}" CACHE PATH "Directory containing atcoder/modint.hpp")
if(SIRKIT_TEMPLATE_PARENT AND NOT ACL_ROOT)
    # Parent configuration forwards its current value before writing the cache.
    # A standalone reconfigure also works after deleting a feature's build tree.
    if(DEFINED SIRKIT_SHARED_ACL_ROOT)
        set(ACL_ROOT "${SIRKIT_SHARED_ACL_ROOT}")
    else()
        set(_parent_build "${SIRKIT_TEMPLATE_PARENT}/../work/.cmake")
        if(EXISTS "${_parent_build}/CMakeCache.txt")
            load_cache("${_parent_build}" READ_WITH_PREFIX _parent_
                       CMAKE_PROJECT_NAME CMAKE_HOME_DIRECTORY ACL_ROOT)
            if(_parent_CMAKE_PROJECT_NAME STREQUAL "SirkitSolution" AND
               _parent_CMAKE_HOME_DIRECTORY STREQUAL SIRKIT_TEMPLATE_PARENT)
                set(ACL_ROOT "${_parent_ACL_ROOT}")
            endif()
        endif()
    endif()
    if(NOT ACL_ROOT)
        set(ACL_ROOT "$ENV{ACL_ROOT}")
    endif()
endif()
if(NOT ACL_ROOT)
    set(ACL_ROOT "${_sirkit_root}/Verify/current/vendor")
endif()
if(NOT EXISTS "${ACL_ROOT}/atcoder/modint.hpp")
    message(FATAL_ERROR "Set -DACL_ROOT=/path/to/ac-library (expected ${ACL_ROOT}/atcoder/modint.hpp)")
endif()
message(STATUS "Sirkit Auto ACL: ${ACL_ROOT}")

find_package(Threads REQUIRED)
add_library(sirkit_auto INTERFACE)
target_compile_features(sirkit_auto INTERFACE cxx_std_20)
target_include_directories(sirkit_auto INTERFACE "${_sirkit_auto_dir}/include" "${_sirkit_root}")
target_include_directories(sirkit_auto SYSTEM INTERFACE "${ACL_ROOT}")
target_link_libraries(sirkit_auto INTERFACE Threads::Threads)
set_property(TARGET sirkit_auto PROPERTY SIRKIT_WRITER "${CMAKE_CURRENT_LIST_DIR}/WriteHeader.cmake")

# The generator prints a header to stdout. Keep diagnostics on stderr.
function(sirkit_auto_solution name)
    cmake_parse_arguments(PARSE_ARGV 1 input "" "GENERATOR;MAIN;HEADER;TEMPLATE" "")
    if(NOT input_GENERATOR OR NOT input_MAIN OR input_UNPARSED_ARGUMENTS OR input_KEYWORDS_MISSING_VALUES)
        message(FATAL_ERROR "Usage: sirkit_auto_solution(name GENERATOR generate.cpp MAIN solution.cpp [HEADER name.hpp] [TEMPLATE name.hpp.in])")
    endif()
    get_filename_component(input_MAIN "${input_MAIN}" ABSOLUTE)
    get_filename_component(input_GENERATOR "${input_GENERATOR}" ABSOLUTE)
    if(input_TEMPLATE)
        get_filename_component(input_TEMPLATE "${input_TEMPLATE}" ABSOLUTE)
    endif()
    add_executable(${name}_generator "${input_GENERATOR}")
    target_link_libraries(${name}_generator PRIVATE sirkit_auto)

    get_target_property(writer sirkit_auto SIRKIT_WRITER)
    if(NOT input_HEADER)
        set(input_HEADER "${name}_generated/generated.hpp")
    endif()
    set(header "${CMAKE_CURRENT_BINARY_DIR}/${input_HEADER}")
    get_filename_component(directory "${header}" DIRECTORY)
    add_custom_command(OUTPUT "${header}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${directory}"
        COMMAND "${CMAKE_COMMAND}" "-Dgenerator=$<TARGET_FILE:${name}_generator>"
                "-Dsource=${input_GENERATOR}" "-Dtarget=${name}" "-Droot=${_sirkit_root}"
                "-Dproject_dir=${CMAKE_SOURCE_DIR}"
                "-Dtemplate_file=${input_TEMPLATE}" "-Doutput=${header}" -P "${writer}"
        DEPENDS ${name}_generator "${writer}" ${input_TEMPLATE}
        VERBATIM)
    add_custom_target(${name}_header DEPENDS "${header}")

    # Compile exactly the file that will be submitted.
    set(submission "${CMAKE_CURRENT_BINARY_DIR}/${name}_submit.cpp")
    set(merge "${_sirkit_auto_dir}/cmake/WriteSubmission.cmake")
    add_custom_command(OUTPUT "${submission}"
        COMMAND "${CMAKE_COMMAND}" "-Dsolution=${input_MAIN}" "-Dheader=${header}"
                "-Doutput=${submission}" -P "${merge}"
        DEPENDS ${name}_header "${header}" "${input_MAIN}" "${merge}"
        VERBATIM)
    add_executable(${name} "${submission}")
    get_filename_component(solution_dir "${input_MAIN}" DIRECTORY)
    target_include_directories(${name} PRIVATE "${solution_dir}" "${directory}")
    target_link_libraries(${name} PRIVATE sirkit_auto)
endfunction()

function(sirkit_reset_target target_name parent name)
    add_custom_target(${target_name}
        COMMAND "${CMAKE_COMMAND}" "-Dparent=${parent}" "-Dname=${name}"
                -P "${_sirkit_auto_dir}/cmake/ResetWork.cmake"
        VERBATIM)
endfunction()

# Seed only missing files. Never refresh an edited working copy.
function(sirkit_prepare_work parent name output)
    get_filename_component(dir "${parent}/../work/${name}" ABSOLUTE)
    file(MAKE_DIRECTORY "${dir}")
    foreach(file IN ITEMS CMakeLists.txt ${name}_generate.cpp ${name}_solution.cpp ${name}.hpp.in)
        if(NOT EXISTS "${dir}/${file}" AND NOT IS_SYMLINK "${dir}/${file}")
            configure_file("${parent}/${name}/${file}" "${dir}/${file}" COPYONLY)
        endif()
    endforeach()
    set(${output} "${dir}" PARENT_SCOPE)
endfunction()

# Tests use the originals. A template build creates only missing working files.
function(sirkit_auto_template name)
    set(src "${CMAKE_CURRENT_SOURCE_DIR}")
    if(NOT SIRKIT_AUTO_TEST_ORIGINALS AND SIRKIT_TEMPLATE_PARENT MATCHES "/template$"
       AND CMAKE_CURRENT_SOURCE_DIR STREQUAL "${SIRKIT_TEMPLATE_PARENT}/${name}"
       AND EXISTS "${SIRKIT_TEMPLATE_PARENT}/CMakeLists.txt")
        sirkit_prepare_work("${SIRKIT_TEMPLATE_PARENT}" "${name}" src)
    endif()
    get_filename_component(work_dir "${SIRKIT_TEMPLATE_PARENT}/../work/${name}" ABSOLUTE)
    if(NOT SIRKIT_AUTO_TEST_ORIGINALS AND src STREQUAL work_dir AND
       EXISTS "${SIRKIT_TEMPLATE_PARENT}/${name}/CMakeLists.txt")
        sirkit_reset_target(reset_work "${SIRKIT_TEMPLATE_PARENT}" "${name}")
    endif()
    sirkit_auto_solution(${name} GENERATOR "${src}/${name}_generate.cpp"
                         MAIN "${src}/${name}_solution.cpp" HEADER "${name}.hpp"
                         TEMPLATE "${src}/${name}.hpp.in")
endfunction()
