cmake_minimum_required(VERSION 3.18)

project(
    cadl
    VERSION 0.1.0
    DESCRIPTION "Cross-platform Audio Device Layer: audio capture and playback for iOS, Android and HarmonyOS"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(CADL_AUDIO_BACKEND
    "AUTO"
    CACHE STRING "Audio backend selection: AUTO, STUB, IOS, OPENSL or OHAUDIO")
set_property(CACHE CADL_AUDIO_BACKEND PROPERTY STRINGS "AUTO" "STUB" "IOS" "OPENSL" "OHAUDIO")

option(CADL_BUILD_TESTS "Build cadl unit tests" ON)
option(CADL_ENABLE_ASAN "Enable AddressSanitizer" OFF)
option(CADL_ENABLE_COVERAGE "Enable gcov instrumentation" OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

if(CADL_ENABLE_ASAN)
    if(MSVC)
        add_compile_options(/fsanitize=address)
    else()
        add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address)
    endif()
endif()

if(CADL_ENABLE_COVERAGE)
    add_compile_options(--coverage -O0 -g)
    add_link_options(--coverage)
endif()

add_subdirectory(src)

if(CADL_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
