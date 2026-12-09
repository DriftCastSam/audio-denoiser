cmake_minimum_required(VERSION 3.22)

project(ClipClean VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(CLIPCLEAN_BUILD_APP "Build the JUCE GUI app" ON)
option(CLIPCLEAN_BUILD_TESTS "Build the test suite" ON)
option(CLIPCLEAN_SANITIZE "Build with ASan and UBSan (GCC/Clang only)" OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(Warnings)
include(Sanitizers)
include(Dependencies)

add_subdirectory(core)
add_subdirectory(cli)

if(CLIPCLEAN_BUILD_APP)
    add_subdirectory(app)
endif()

if(CLIPCLEAN_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
