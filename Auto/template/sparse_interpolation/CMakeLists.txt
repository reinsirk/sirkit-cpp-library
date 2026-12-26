# SPDX-License-Identifier: CC0-1.0
cmake_minimum_required(VERSION 3.16)
project(sparse_interpolation LANGUAGES CXX)
set(CMAKE_CXX_EXTENSIONS OFF)

# Auto/template で初回設定し、Auto/work/ 内の各機能フォルダで作業する。
# cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
# cmake --build build
# コピー先では -DSIRKIT_ROOT=/path/to/sirkit-cpp-library を指定する。
set(SIRKIT_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." CACHE PATH "Sirkit library root")
get_filename_component(SIRKIT_TEMPLATE_PARENT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
include("${SIRKIT_ROOT}/Auto/cmake/SirkitAuto.cmake")

sirkit_auto_template(sparse_interpolation)
