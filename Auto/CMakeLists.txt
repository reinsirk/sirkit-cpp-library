# SPDX-License-Identifier: CC0-1.0
cmake_minimum_required(VERSION 3.16)
project(SirkitAuto LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)

include(cmake/SirkitAuto.cmake)
sirkit_auto_solution(abc104_d GENERATOR examples/abc104_d.cpp MAIN examples/abc104_d_main.cpp)

add_executable(auto_demo examples/demo.cpp)
target_link_libraries(auto_demo PRIVATE sirkit_auto)
add_executable(auto_dfa_dot examples/dfa.cpp)
target_link_libraries(auto_dfa_dot PRIVATE sirkit_auto)
add_executable(auto_synthesis examples/synthesis.cpp)
target_link_libraries(auto_synthesis PRIVATE sirkit_auto)

include(CTest)
if(BUILD_TESTING)
    foreach(name IN ITEMS dfa array_dp weighted_automaton weighted_coefficients recurrence sparse_interpolation monoid incremental greedy oracle_batch)
        add_executable(auto_test_${name} tests/${name}.cpp)
        target_link_libraries(auto_test_${name} PRIVATE sirkit_auto)
        if(MSVC)
            target_compile_options(auto_test_${name} PRIVATE /UNDEBUG)
        else()
            target_compile_options(auto_test_${name} PRIVATE -UNDEBUG)
        endif()
        add_test(NAME auto_${name} COMMAND auto_test_${name})
    endforeach()
    # The test binaries must never compile local solutions.
    set(SIRKIT_AUTO_TEST_ORIGINALS ON)
    add_subdirectory(template)
    get_directory_property(templates DIRECTORY template DEFINITION sirkit_templates)
    add_test(NAME auto_template_acl
             COMMAND "${CMAKE_COMMAND}" "-Dtemplates=${templates}" "-Droot=${_sirkit_root}" "-Dgenerator=${CMAKE_GENERATOR}"
                     "-Dcompiler=${CMAKE_CXX_COMPILER}" "-Dflags=${CMAKE_CXX_FLAGS}"
                     -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/template_acl.cmake")
    foreach(name IN ITEMS abc104_d ${templates})
        set(case_name "${name}")
        if(name STREQUAL "sparse_interpolation")
            set(case_name sparse)
        endif()
        add_test(NAME auto_template_${name}
                 COMMAND "${CMAKE_COMMAND}" "-Drunner=$<TARGET_FILE:${name}>" "-Dname=${case_name}"
                         -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_case.cmake")
    endforeach()
    set_tests_properties(auto_oracle_batch PROPERTIES TIMEOUT 30)
    add_executable(auto_cases tests/cases.cpp)
    target_link_libraries(auto_cases PRIVATE sirkit_auto)
    foreach(name IN ITEMS weighted dfa recurrence sparse monoid incremental greedy)
        add_test(NAME auto_case_${name}
                 COMMAND "${CMAKE_COMMAND}" "-Drunner=$<TARGET_FILE:auto_cases>" "-Drunner_arg=${name}" "-Dname=${name}"
                         -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_case.cmake")
    endforeach()

    add_test(NAME auto_recovery_demo COMMAND auto_demo)
    add_test(NAME auto_dfa_demo COMMAND auto_dfa_dot)
    add_test(NAME auto_synthesis_demo COMMAND auto_synthesis)
endif()

option(SIRKIT_AUTO_BENCHMARKS "Build the Auto benchmark programs" OFF)
if(SIRKIT_AUTO_BENCHMARKS)
    add_executable(auto_bench_dfa benchmarks/dfa.cpp)
    target_link_libraries(auto_bench_dfa PRIVATE sirkit_auto)
    add_executable(auto_bench_recovery benchmarks/recovery.cpp)
    target_link_libraries(auto_bench_recovery PRIVATE sirkit_auto)
    add_executable(auto_bench_oracles benchmarks/oracle_batch.cpp)
    target_link_libraries(auto_bench_oracles PRIVATE sirkit_auto)
endif()
