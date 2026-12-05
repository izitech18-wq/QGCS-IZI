target_sources(${CMAKE_PROJECT_NAME} PRIVATE PayloadVideoStreamTest.cc PayloadVideoStreamTest.h)
target_sources(${CMAKE_PROJECT_NAME} PRIVATE GremsyPayloadAdapterTest.cc GremsyPayloadAdapterTest.h)

add_qgc_test(PayloadVideoStreamTest LABELS Unit)
add_qgc_test(GremsyPayloadAdapterTest LABELS Unit)

if(NOT IZI_BUILD_TETHERED)
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE CustomPluginTest.cc CustomPluginTest.h)
    add_qgc_test(CustomPluginTest LABELS Unit)
endif()
