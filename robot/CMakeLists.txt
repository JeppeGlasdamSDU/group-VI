cmake_minimum_required(VERSION 3.16)
project(robot LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find PortAudio via pkg-config
find_package(PkgConfig REQUIRED)
pkg_check_modules(PORTAUDIO REQUIRED IMPORTED_TARGET portaudio-2.0)

# speak er kun .h-filer, så det er kun mic's .cpp-filer der skal med
add_executable(robot
    main.cpp
    mic/audio/AudioInput.cpp
    mic/dsp/Goertzel.cpp
    mic/dsp/DtmfDetector.cpp
    mic/dsp/Volume.cpp
)

# Lets main.cpp write #include "mic/..." and "speak/..."
target_include_directories(robot PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(robot PRIVATE PkgConfig::PORTAUDIO)
