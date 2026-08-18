# Resolves CADL_AUDIO_BACKEND into CADL_AUDIO_BACKEND_RESOLVED.
#
# AUTO picks the backend from the target platform:
#   Android -> OPENSL, iOS -> IOS, HarmonyOS -> OHAUDIO, anything else -> STUB.
#
# The stub backend exists for host builds and unit tests only; device
# backends and stubs are mutually exclusive by construction (src/CMakeLists.txt
# selects exactly one capture source and one playback source).

set(CADL_VALID_BACKENDS AUTO STUB IOS OPENSL OHAUDIO)
if(NOT CADL_AUDIO_BACKEND IN_LIST CADL_VALID_BACKENDS)
    message(FATAL_ERROR "CADL_AUDIO_BACKEND must be one of ${CADL_VALID_BACKENDS}, got '${CADL_AUDIO_BACKEND}'")
endif()

if(CADL_AUDIO_BACKEND STREQUAL "AUTO")
    if(ANDROID)
        set(CADL_AUDIO_BACKEND_RESOLVED "OPENSL")
    elseif(CMAKE_SYSTEM_NAME STREQUAL "iOS")
        set(CADL_AUDIO_BACKEND_RESOLVED "IOS")
    elseif(OHOS OR CMAKE_SYSTEM_NAME STREQUAL "OHOS" OR DEFINED CMAKE_OHOS_ARCH_ABI)
        set(CADL_AUDIO_BACKEND_RESOLVED "OHAUDIO")
    else()
        set(CADL_AUDIO_BACKEND_RESOLVED "STUB")
    endif()
else()
    set(CADL_AUDIO_BACKEND_RESOLVED "${CADL_AUDIO_BACKEND}")
endif()

message(STATUS "cadl audio backend: ${CADL_AUDIO_BACKEND_RESOLVED} (requested: ${CADL_AUDIO_BACKEND})")
