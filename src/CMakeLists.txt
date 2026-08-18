include(CadlAudioBackend)

# Platform-independent core (always built).
set(CADL_CORE_SOURCES
    core/fine_audio_buffer.cpp
    util/path_util.cpp
    util/raw_pcm_debug_writer.cpp)

# Exactly one capture backend and one playback backend must be selected.
set(CADL_CAPTURE_SOURCES "")
set(CADL_PLAYBACK_SOURCES "")

if(CADL_AUDIO_BACKEND_RESOLVED STREQUAL "STUB")
    list(APPEND CADL_CAPTURE_SOURCES core/audio_capture_stub.cpp)
    list(APPEND CADL_PLAYBACK_SOURCES core/audio_playback_stub.cpp)
elseif(CADL_AUDIO_BACKEND_RESOLVED STREQUAL "IOS")
    enable_language(OBJCXX)
    # The .mm backends are written for ARC. The Xcode generator enables ARC by
    # default; other generators (Makefiles/Ninja cross builds) do not.
    set(CMAKE_OBJCXX_FLAGS "${CMAKE_OBJCXX_FLAGS} -fobjc-arc")
    list(APPEND CADL_CAPTURE_SOURCES platform/ios/ios_audio_capture.mm)
    list(APPEND CADL_PLAYBACK_SOURCES platform/ios/ios_audio_render.mm)
elseif(CADL_AUDIO_BACKEND_RESOLVED STREQUAL "OPENSL")
    list(APPEND CADL_CAPTURE_SOURCES platform/android/opensl_audio_capture.cpp)
    list(APPEND CADL_PLAYBACK_SOURCES platform/android/opensl_audio_render.cpp)
elseif(CADL_AUDIO_BACKEND_RESOLVED STREQUAL "OHAUDIO")
    list(APPEND CADL_CAPTURE_SOURCES platform/hmos/hmos_audio_capture.cpp)
    list(APPEND CADL_PLAYBACK_SOURCES platform/hmos/hmos_audio_render.cpp)
endif()

list(LENGTH CADL_CAPTURE_SOURCES CADL_CAPTURE_SOURCE_COUNT)
list(LENGTH CADL_PLAYBACK_SOURCES CADL_PLAYBACK_SOURCE_COUNT)
if(NOT CADL_CAPTURE_SOURCE_COUNT EQUAL 1 OR NOT CADL_PLAYBACK_SOURCE_COUNT EQUAL 1)
    message(FATAL_ERROR
            "cadl backend ${CADL_AUDIO_BACKEND_RESOLVED} must provide exactly one "
            "capture and one playback implementation (got ${CADL_CAPTURE_SOURCE_COUNT} "
            "capture / ${CADL_PLAYBACK_SOURCE_COUNT} playback)")
endif()

add_library(cadl STATIC ${CADL_CORE_SOURCES} ${CADL_CAPTURE_SOURCES} ${CADL_PLAYBACK_SOURCES})
add_library(cadl::cadl ALIAS cadl)

target_include_directories(cadl
    PUBLIC $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

if(CADL_AUDIO_BACKEND_RESOLVED STREQUAL "IOS")
    find_library(CADL_AVFOUNDATION AVFoundation REQUIRED)
    find_library(CADL_AUDIOTOOLBOX AudioToolbox REQUIRED)
    target_link_libraries(cadl PUBLIC ${CADL_AVFOUNDATION} ${CADL_AUDIOTOOLBOX})
elseif(CADL_AUDIO_BACKEND_RESOLVED STREQUAL "OPENSL")
    find_library(CADL_OPENSL_ES OpenSLES REQUIRED)
    find_library(CADL_ANDROID_LOG log REQUIRED)
    target_link_libraries(cadl PUBLIC ${CADL_OPENSL_ES} ${CADL_ANDROID_LOG})
elseif(CADL_AUDIO_BACKEND_RESOLVED STREQUAL "OHAUDIO")
    target_compile_definitions(cadl PRIVATE OHOS_PLATFORM)
    target_link_libraries(cadl PUBLIC libohaudio.so libhilog_ndk.z.so)
endif()
