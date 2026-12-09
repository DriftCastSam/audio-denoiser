add_library(clipclean_core STATIC
    src/Version.cpp)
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
