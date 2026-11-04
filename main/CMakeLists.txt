cmake_minimum_required(VERSION 3.16)
project(main LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find PortAudio via pkg-config
find_package(PkgConfig REQUIRED)
pkg_check_modules(PORTAUDIO REQUIRED IMPORTED_TARGET portaudio-2.0)

# speaker og controls er kun .h-filer, så det er kun mic's .cpp-filer der skal med
add_executable(main
    main.cpp
    ../mic/src/audio/AudioInput.cpp
    ../mic/src/dsp/Goertzel.cpp
    ../mic/src/dsp/DtmfDetector.cpp
    ../mic/src/dsp/Volume.cpp
)

target_link_libraries(main PRIVATE PkgConfig::PORTAUDIO)
