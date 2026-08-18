# Sample NAPI bridge. Pulls in the cadl library from the repository root.
#
# entry/src/main/cpp -> repository root is six directory levels up.

cmake_minimum_required(VERSION 3.22.1)
project(cadl_sample_hmos)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(CADL_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../.." ABSOLUTE)

set(CADL_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory("${CADL_REPO_ROOT}" "${CMAKE_BINARY_DIR}/cadl")

add_library(cadlsample SHARED
    cadl_sample_napi.cpp
    "${CADL_REPO_ROOT}/samples/common/sample_engine.cpp")

target_include_directories(cadlsample PRIVATE
    "${CADL_REPO_ROOT}"
    "${CADL_REPO_ROOT}/src")

target_link_libraries(cadlsample PUBLIC cadl::cadl libace_napi.z.so)
