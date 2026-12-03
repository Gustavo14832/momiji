
cmake_minimum_required(VERSION 3.2)

set(CMAKE_CXX_STANDARD 14)

add_library(chiaki-jni SHARED
        src/main/cpp/chiaki-jni.c
        src/main/cpp/log.h
        src/main/cpp/log.c
        src/main/cpp/video-decoder.h
        src/main/cpp/video-decoder.c
        src/main/cpp/audio-decoder.h
        src/main/cpp/audio-decoder.c
        src/main/cpp/audio-output.h
        src/main/cpp/audio-output.cpp
        src/main/cpp/haptics-output.h
        src/main/cpp/haptics-output.cpp
        src/main/cpp/circular-fifo.hpp)
target_link_libraries(chiaki-jni chiaki-lib)

find_library(ANDROID_LIB_LOG log)
find_library(ANDROID_LIB_MEDIANDK mediandk)
find_library(ANDROID_LIB_ANDROID android)
find_library(ANDROID_LIB_DL dl)
target_link_libraries(chiaki-jni "${ANDROID_LIB_LOG}" "${ANDROID_LIB_MEDIANDK}" "${ANDROID_LIB_ANDROID}" "${ANDROID_LIB_DL}")

set(vulkan_dir src/main/cpp/vulkan)
add_library(twilight-vulkan SHARED
        ${vulkan_dir}/frame_pacer.cpp
        ${vulkan_dir}/ndk_api.cpp
        ${vulkan_dir}/pacer_trace.cpp
        ${vulkan_dir}/present_scheduler.cpp
        ${vulkan_dir}/vk_api.cpp
        ${vulkan_dir}/vulkan_renderer.cpp
        ${vulkan_dir}/bridge.cpp)
set_property(TARGET twilight-vulkan PROPERTY CXX_STANDARD 17)
target_link_libraries(twilight-vulkan "${ANDROID_LIB_LOG}" "${ANDROID_LIB_ANDROID}" "${ANDROID_LIB_DL}")

add_subdirectory(src/main/cpp/oboe)
# The pinned oboe version uses assert() in its resampler without including <cassert>, which newer NDKs reject
target_compile_options(oboe PRIVATE -include cassert)
target_link_libraries(chiaki-jni oboe)