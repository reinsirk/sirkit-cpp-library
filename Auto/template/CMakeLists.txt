# SPDX-License-Identifier: CC0-1.0
cmake_minimum_required(VERSION 3.16)
project(SirkitSolution LANGUAGES CXX)
set(CMAKE_CXX_EXTENSIONS OFF)

# 初回: cmake -S Auto/template -B Auto/work/.cmake -DCMAKE_BUILD_TYPE=Release
# 外部の ACL を使う場合だけ -DACL_ROOT=/path/to/ac-library を追加する。
# 以降: cmake --build Auto/work/<機能名>/build
# コピー先では -DSIRKIT_ROOT=/path/to/sirkit-cpp-library を指定する。
set(SIRKIT_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." CACHE PATH "Sirkit library root")
include("${SIRKIT_ROOT}/Auto/cmake/SirkitAuto.cmake")

set(sirkit_templates
    weighted_automaton array_dp dfa recurrence sparse_interpolation
    interval_monoid incremental greedy oracle_batch)
# Configure independent build trees. add_subdirectory alone cannot create a
# CMakeCache.txt usable by "cmake --build build" inside each working directory.
function(sirkit_configure_work name)
    sirkit_prepare_work("${CMAKE_CURRENT_SOURCE_DIR}" "${name}" src)
    set(build "${src}/build")
    set(args "-DSIRKIT_ROOT=${SIRKIT_ROOT}" "-DSIRKIT_SHARED_ACL_ROOT:PATH=$CACHE{ACL_ROOT}")
    if(NOT EXISTS "${build}/CMakeCache.txt")
        list(APPEND args -G "${CMAKE_GENERATOR}")
        if(CMAKE_GENERATOR_PLATFORM)
            list(APPEND args -A "${CMAKE_GENERATOR_PLATFORM}")
        endif()
        if(CMAKE_GENERATOR_TOOLSET)
            list(APPEND args -T "${CMAKE_GENERATOR_TOOLSET}")
        endif()
        if(CMAKE_TOOLCHAIN_FILE)
            list(APPEND args "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}")
        elseif(NOT CMAKE_GENERATOR MATCHES "Visual Studio|Xcode")
            list(APPEND args "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}")
        endif()
        list(APPEND args "-DCMAKE_CXX_FLAGS=${CMAKE_CXX_FLAGS}")
    endif()
    if(CMAKE_BUILD_TYPE)
        list(APPEND args "-DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}")
    endif()
    execute_process(COMMAND "${CMAKE_COMMAND}" -S "${src}" -B "${build}" ${args}
                    RESULT_VARIABLE status OUTPUT_VARIABLE log)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "Could not configure ${src}\n${log}")
    endif()
    message(STATUS "Ready: ${build}")
    set(config "")
    if(CMAKE_CONFIGURATION_TYPES)
        set(config --config "$<CONFIG>")
    endif()
    add_custom_target(${name} ALL
        COMMAND "${CMAKE_COMMAND}" --build "${build}" ${config} --target ${name}
        VERBATIM)
    add_custom_target(${name}_header
        COMMAND "${CMAKE_COMMAND}" --build "${build}" ${config} --target ${name}_header
        VERBATIM)
endfunction()

if(NOT SIRKIT_AUTO_TEST_ORIGINALS)
    add_custom_target(reset_work)
endif()
foreach(name IN LISTS sirkit_templates)
    if(SIRKIT_AUTO_TEST_ORIGINALS)
        add_subdirectory(${name})
    else()
        sirkit_configure_work(${name})
        sirkit_reset_target(reset_${name} "${CMAKE_CURRENT_SOURCE_DIR}" "${name}")
        add_dependencies(reset_work reset_${name})
    endif()
endforeach()
