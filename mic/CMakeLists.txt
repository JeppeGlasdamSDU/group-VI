cmake_minimum_required(VERSION 3.16)
project(mic LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find PortAudio via pkg-config
find_package(PkgConfig REQUIRED)
pkg_check_modules(PORTAUDIO REQUIRED IMPORTED_TARGET portaudio-2.0)

# Add new .cpp files here as you create them
add_executable(mic
    src/main.cpp
    src/audio/AudioInput.cpp
    src/dsp/Goertzel.cpp
    src/dsp/DtmfDetector.cpp
    src/dsp/Volume.cpp
    src/io/WavFile.cpp
    src/io/DataLogger.cpp
)

# Lets main.cpp write #include "audio/AudioInput.h"
target_include_directories(mic PRIVATE src)

target_link_libraries(mic PRIVATE PkgConfig::PORTAUDIO)
