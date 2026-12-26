# SPDX-License-Identifier: CC0-1.0
cmake_minimum_required(VERSION 3.16)
project(SirkitSolution LANGUAGES CXX)
set(CMAKE_CXX_EXTENSIONS OFF)

# 初回: cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
# 外部の ACL を使う場合だけ -DACL_ROOT=/path/to/ac-library を追加する。
# 以降: cmake --build build --target <機能名>
# コピー先では -DSIRKIT_ROOT=/path/to/sirkit-cpp-library を指定する。
set(SIRKIT_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." CACHE PATH "Sirkit library root")
include("${SIRKIT_ROOT}/Auto/cmake/SirkitAuto.cmake")

set(sirkit_templates
    weighted_automaton dfa recurrence sparse_interpolation
    interval_monoid incremental greedy oracle_batch)
foreach(name IN LISTS sirkit_templates)
    add_subdirectory(${name})
endforeach()
