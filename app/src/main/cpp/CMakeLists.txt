cmake_minimum_required(VERSION 3.22.1)
project(homekara_tone LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(ST third_party/soundtouch)
add_library(soundtouch SHARED
    ${ST}/source/SoundTouch/AAFilter.cpp
    ${ST}/source/SoundTouch/FIFOSampleBuffer.cpp
    ${ST}/source/SoundTouch/FIRFilter.cpp
    ${ST}/source/SoundTouch/InterpolateCubic.cpp
    ${ST}/source/SoundTouch/InterpolateLinear.cpp
    ${ST}/source/SoundTouch/InterpolateShannon.cpp
    ${ST}/source/SoundTouch/RateTransposer.cpp
    ${ST}/source/SoundTouch/SoundTouch.cpp
    ${ST}/source/SoundTouch/TDStretch.cpp
    ${ST}/source/SoundTouch/cpu_detect_x86.cpp
    ${ST}/source/SoundTouch/mmx_optimized.cpp
    ${ST}/source/SoundTouch/sse_optimized.cpp)
target_include_directories(soundtouch PUBLIC ${ST}/include)
# Do not define SOUNDTOUCH_PREVENT_CLICK_AT_RATE_CROSSOVER: upstream disables
# anti-alias filtering in that mode. Keep the high-quality resampler instead.
target_compile_definitions(soundtouch PUBLIC SOUNDTOUCH_FLOAT_SAMPLES=1 HOMEKARA_FLOAT_AUDIO=1)
target_compile_options(soundtouch PRIVATE -O3)

add_library(homekara_tone SHARED ToneEngine.cpp tone_jni.cpp)
target_link_libraries(homekara_tone PRIVATE soundtouch)
target_compile_options(homekara_tone PRIVATE -O3 -Wall -Wextra)

