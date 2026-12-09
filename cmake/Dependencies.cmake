include(FetchContent)

if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

# Every dependency is pinned by tag or commit and by archive hash. Bump the URL
# and the hash together, and log the bump in docs/DECISIONS.md.

FetchContent_Declare(juce
    URL https://github.com/juce-framework/JUCE/archive/refs/tags/9.0.7.tar.gz
    URL_HASH SHA256=3c05d36036cd218d4102183e202175a73560b97b083ae3b31a39e02ea012d4d9)

FetchContent_Declare(nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa)

FetchContent_Declare(pocketfft
    URL https://github.com/mreineck/pocketfft/archive/2b80f5e8f323e5c5f5aa8f4f579265d9c364728d.tar.gz
    URL_HASH SHA256=32c7add122bd69bfa6d748e324a6fd4c011742c2b79cc07cb7ac27c3d8ae2e16)

# SOURCE_SUBDIR points at a directory that does not exist so that FetchContent
# only downloads. The upstream CMake build installs and probes for sys/queue.h,
# none of which is needed to compile one C file.
FetchContent_Declare(ebur128
    URL https://github.com/jiixyj/libebur128/archive/refs/tags/v1.2.6.tar.gz
    URL_HASH SHA256=baa7fc293a3d4651e244d8022ad03ab797ca3c2ad8442c43199afe8059faa613
    SOURCE_SUBDIR do-not-configure)

FetchContent_MakeAvailable(juce nlohmann_json pocketfft ebur128)

add_library(clipclean_pocketfft INTERFACE)
add_library(clipclean::pocketfft ALIAS clipclean_pocketfft)
target_include_directories(clipclean_pocketfft SYSTEM INTERFACE ${pocketfft_SOURCE_DIR})
if(UNIX)
    find_package(Threads REQUIRED)
    target_link_libraries(clipclean_pocketfft INTERFACE Threads::Threads)
endif()

add_library(clipclean_ebur128 STATIC ${ebur128_SOURCE_DIR}/ebur128/ebur128.c)
add_library(clipclean::ebur128 ALIAS clipclean_ebur128)
target_include_directories(clipclean_ebur128
    SYSTEM PUBLIC ${ebur128_SOURCE_DIR}/ebur128
    PRIVATE ${ebur128_SOURCE_DIR}/ebur128/queue)
if(MSVC)
    target_compile_definitions(clipclean_ebur128 PRIVATE _USE_MATH_DEFINES)
endif()
if(UNIX)
    target_link_libraries(clipclean_ebur128 PRIVATE m)
endif()

# JUCE audio format code for targets built with warnings as errors (the CLI).
# Compiling the module sources in their own library keeps our warning flags
# off them, and the SYSTEM include keeps JUCE headers from tripping -Werror in
# the files that include them.
add_library(clipclean_juce_formats STATIC)
add_library(clipclean::juce_formats ALIAS clipclean_juce_formats)
target_link_libraries(clipclean_juce_formats
    PRIVATE juce::juce_audio_formats
    PUBLIC juce::juce_recommended_config_flags)
target_compile_definitions(clipclean_juce_formats PUBLIC
    JUCE_STANDALONE_APPLICATION=1
    JUCE_DISABLE_JUCE_VERSION_PRINTING=1
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0
    JUCE_USE_MP3AUDIOFORMAT=1)
target_compile_definitions(clipclean_juce_formats INTERFACE
    $<TARGET_PROPERTY:clipclean_juce_formats,COMPILE_DEFINITIONS>)
target_include_directories(clipclean_juce_formats SYSTEM INTERFACE
    $<TARGET_PROPERTY:clipclean_juce_formats,INCLUDE_DIRECTORIES>)

if(CLIPCLEAN_BUILD_TESTS)
    FetchContent_Declare(catch2
        URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.16.1.tar.gz
        URL_HASH SHA256=d16bd1b8b2364918bd472cb216394acb93bde6784890df0d91bccfb3f28d777d)
    FetchContent_MakeAvailable(catch2)
    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
endif()
