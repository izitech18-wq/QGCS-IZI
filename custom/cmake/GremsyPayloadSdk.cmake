set(IZI_GREMSY_SDK_PACKAGE_DIR
    "${IZI_GREMSY_SDK_DIR}/build"
    CACHE PATH "Directory containing the built PayloadSDKConfig.cmake"
)

# CMake requires the case-sensitive package variable name.
# cmake-lint: disable=C0103
set(PayloadSDK_DIR "${IZI_GREMSY_SDK_PACKAGE_DIR}")
find_package(PayloadSDK 3.2 CONFIG REQUIRED GLOBAL NO_DEFAULT_PATH)

if(NOT PayloadSDK_INTEGRATION_ABI STREQUAL "1")
    message(FATAL_ERROR "Rebuild the Gremsy SDK with the current integration fixes (ABI 1 required)")
endif()
if(NOT PayloadSDK_SYSTEM_NAME STREQUAL CMAKE_SYSTEM_NAME)
    message(FATAL_ERROR "Gremsy SDK platform ${PayloadSDK_SYSTEM_NAME} does not match ${CMAKE_SYSTEM_NAME}")
endif()

if(APPLE AND CMAKE_OSX_DEPLOYMENT_TARGET)
    if(NOT PayloadSDK_OSX_DEPLOYMENT_TARGET OR PayloadSDK_OSX_DEPLOYMENT_TARGET VERSION_GREATER
                                               CMAKE_OSX_DEPLOYMENT_TARGET
    )
        message(FATAL_ERROR "Rebuild Gremsy SDK with -DCMAKE_OSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}")
    endif()
endif()

include(CMakePushCheckState)
include(CheckCXXSourceCompiles)
cmake_push_check_state(RESET)
set(CMAKE_REQUIRED_LIBRARIES PayloadSDK::PayloadSDK)
# Check the selected archive on every configure; cached success can hide a replaced/stale library.
unset(IZI_GREMSY_SDK_LINKS CACHE)
check_cxx_source_compiles(
    [[
#include <payloadSdkInterface.h>
int main()
{
    PayloadSdkInterface sdk;
    sdk.setAutomaticTelemetryRequests(false);
    sdk.regPayloadVideoStreamInfoChanged([](PayloadVideoStreamInfo) {});
    sdk.requestStop();
    sdk.sdkQuit();
    return 0;
}
]]
    IZI_GREMSY_SDK_LINKS
)
cmake_pop_check_state()
if(NOT IZI_GREMSY_SDK_LINKS)
    message(FATAL_ERROR "Gremsy SDK compile/link check failed; rebuild the SDK for this architecture and toolchain")
endif()

add_library(GremsyPayloadSDK ALIAS PayloadSDK::PayloadSDK)
message(STATUS "QGC: Gremsy SDK package verified (model '${PayloadSDK_MODEL}')")
