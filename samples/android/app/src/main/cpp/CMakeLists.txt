# Sample JNI bridge. Pulls in the cadl library from the repository root.

cmake_minimum_required(VERSION 3.18)
project(cadl_sample_jni LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(CADL_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../.." ABSOLUTE)

set(CADL_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory("${CADL_REPO_ROOT}" "${CMAKE_BINARY_DIR}/cadl")

add_library(cadl_sample_jni SHARED
    cadl_sample_jni.cpp
    "${CADL_REPO_ROOT}/samples/common/sample_engine.cpp")

target_include_directories(cadl_sample_jni PRIVATE
    "${CADL_REPO_ROOT}"
    "${CADL_REPO_ROOT}/src")

target_link_libraries(cadl_sample_jni PRIVATE cadl::cadl log)
