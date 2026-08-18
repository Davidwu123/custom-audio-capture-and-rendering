# cadl unit tests (host, GoogleTest).
#
# GoogleTest is fetched by default (pinned to v1.14.0); for offline builds use
# -DCADL_FETCH_GTEST=OFF with a system-installed GTest (find_package).

option(CADL_FETCH_GTEST "Fetch GoogleTest from GitHub instead of find_package" ON)

if(CADL_FETCH_GTEST)
    include(FetchContent)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
        URL_HASH SHA256=1f357c27ca988c3f7c6b4bf68a9395005ac6761f034046e9dde0896e3aba00e4)
    # For Windows: Prevent overriding the parent project's compiler/linker settings.
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
else()
    find_package(GTest REQUIRED)
endif()

set(CADL_TEST_SOURCES
    audio_capture_test.cpp
    audio_playback_test.cpp
    fine_audio_buffer_test.cpp)

# POSIX-only test (dirent/unistd); excluded from Windows builds.
if(NOT WIN32)
    list(APPEND CADL_TEST_SOURCES raw_pcm_debug_writer_test.cpp)
endif()

add_executable(cadl_ut ${CADL_TEST_SOURCES})

target_include_directories(cadl_ut PRIVATE ${PROJECT_SOURCE_DIR}/src)

target_link_libraries(cadl_ut
    PRIVATE cadl::cadl
            GTest::gtest
            GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(cadl_ut)
