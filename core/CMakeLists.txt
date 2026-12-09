add_library(clipclean_core STATIC
    src/Analysis.cpp
    src/AudioBuffer.cpp
    src/Chain.cpp
    src/Op.cpp
    src/Serialization.cpp
    src/Version.cpp
    src/dsp/Biquad.cpp
    src/dsp/Dither.cpp
    src/dsp/Loudness.cpp
    src/dsp/NoiseProfile.cpp
    src/dsp/Smoothing.cpp
    src/dsp/Stft.cpp
    src/ops/DcRemove.cpp
    src/ops/Denoise.cpp
    src/ops/Eq.cpp
    src/ops/Fade.cpp
    src/ops/Gain.cpp
    src/ops/Normalize.cpp
    src/ops/SpotFix.cpp
    src/ops/Trim.cpp)
add_library(clipclean::core ALIAS clipclean_core)

target_include_directories(clipclean_core PUBLIC include)
target_compile_features(clipclean_core PUBLIC cxx_std_20)
target_compile_definitions(clipclean_core PRIVATE CLIPCLEAN_VERSION="${PROJECT_VERSION}")
target_link_libraries(clipclean_core
    PUBLIC nlohmann_json::nlohmann_json
    PRIVATE clipclean::pocketfft clipclean::ebur128)
clipclean_set_warnings(clipclean_core ON)

get_target_property(_core_links clipclean_core LINK_LIBRARIES)
foreach(_lib IN LISTS _core_links)
    if(_lib MATCHES "juce")
        message(FATAL_ERROR "clipclean_core must not link JUCE (found ${_lib})")
    endif()
endforeach()
